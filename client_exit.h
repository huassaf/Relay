#pragma once
#include "windows_store.h"
#include <restartmanager.h>
#include <atomic>
#include <memory>
#include <process.h>

namespace relay::clientExit {
inline bool sameUser(HANDLE process, DWORD pid){
    DWORD here=0,there=0;
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&here)||!ProcessIdToSessionId(pid,&there)||here!=there)
        return false;
    Handle ourToken(nullptr),theirToken(nullptr);
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&ourToken.h)||
       !OpenProcessToken(process,TOKEN_QUERY,&theirToken.h))return false;
    alignas(TOKEN_USER) unsigned char a[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    alignas(TOKEN_USER) unsigned char b[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    DWORD got=0;
    return GetTokenInformation(ourToken.h,TokenUser,a,sizeof(a),&got)&&
           GetTokenInformation(theirToken.h,TokenUser,b,sizeof(b),&got)&&
           EqualSid(reinterpret_cast<TOKEN_USER*>(a)->User.Sid,reinterpret_cast<TOKEN_USER*>(b)->User.Sid);
}
inline bool installedClient(const W& image,const W& launcher){
    if(image.empty()||launcher.empty()||roleOf(filename(image))!=RiotRole::client)return false;
    if(sameName(filename(image),L"RiotClientServices.exe"))return sameName(image,launcher);
    W base=folderOf(launcher);
    return sameName(folderOf(image),base)||sameName(folderOf(image),base+L"\\UX");
}
inline bool isMain(HWND window,DWORD pid){
    DWORD actual=0;
    if(!pid||!GetWindowThreadProcessId(window,&actual)||actual!=pid||
       GetWindow(window,GW_OWNER)||!IsWindowEnabled(window)||
       (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return false;
    wchar_t caption[96]{},kind[96]{};
    if(!GetClassNameW(window,kind,96)||!wcscmp(kind,L"#32770"))return false;
    GetWindowTextW(window,caption,96);
    // Ignore utility windows, overlays and sign-out dialogs. A minimized
    // main window can be closed normally. Never address a tray helper.
    if(!sameName(caption,L"Riot Client")&&!sameName(kind,L"RCLIENT"))return false;
    RECT r{};
    return IsIconic(window)||(GetWindowRect(window,&r)&&r.right-r.left>=300&&r.bottom-r.top>=180);
}
struct Target {
    const RunningRiot& snapshot;
    HWND window=nullptr;
    DWORD pid=0;
    bool ambiguous=false;
    static BOOL CALLBACK examine(HWND h,LPARAM param){
        auto& self=*reinterpret_cast<Target*>(param);
        DWORD id=0;GetWindowThreadProcessId(h,&id);
        if(!self.snapshot.has(id)||!isMain(h,id))return TRUE;
        if(self.window){self.ambiguous=true;return FALSE;}
        self.window=h;self.pid=id;return TRUE;
    }
};
// Retain the process and image handles until the last ownership and game
// checks. Request the same close action as X. No termination rights or hooks.
struct Identity {
    RiotLaunch launcher;
    Handle process,image;
    ClientStamp stamp{};
    bool primary=false;
    bool verify(const W& path,DWORD pid,bool ending=false){
        if(!pid||pid==GetCurrentProcessId()||!launcher.verify(path))return false;
        DWORD access=PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE;
        if(ending)access|=PROCESS_TERMINATE;
        process.h=OpenProcess(access,FALSE,pid);
        if(!process||!sameUser(process.h,pid))return false;
        wchar_t file[MAX_PATH]{};DWORD size=MAX_PATH;
        if(!QueryFullProcessImageNameW(process.h,0,file,&size)||
            !installedClient(file,path)||!localExecutable(file))return false;
        FILETIME born{},exit{},kernel{},user{};
        if(!GetProcessTimes(process.h,&born,&exit,&kernel,&user))return false;
        stamp={Id(pid),Time(born.dwHighDateTime)<<32|born.dwLowDateTime};
        if(!stamp.born)return false;
        primary=sameName(file,path);
        if(primary)return true; // launcher.verify already holds the executable
        image.h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        return image&&riotPublisher(file,image.h);
    }
    bool live()const{return process&&WaitForSingleObject(process.h,0)==WAIT_TIMEOUT;}
};
template<class Guard,class Scan>
CloseResult requestUsing(const RunningRiot& snapshot,const W& path,Guard& guard,Scan scan,GameOpen* lateGame=nullptr){
    if(!snapshot.canRequest())return CloseResult::blocked;
    Target target{snapshot};
    if(!EnumWindows(Target::examine,reinterpret_cast<LPARAM>(&target))||target.ambiguous)return CloseResult::unsafe;
    if(!target.window)return CloseResult::noWindow;
    if(!guard.verify(path,target.pid))return CloseResult::unsafe;
    RunningRiot latest;
    if(scan(&latest)==Result::scanError)return CloseResult::unsafe;
    if(latest.blocked){
        if(lateGame)*lateGame=latest.game;
        return CloseResult::blocked;
    }
    if(!latest.has(target.pid)||!guard.live()||!isMain(target.window,target.pid))return CloseResult::unsafe;
    return PostMessageW(target.window,WM_CLOSE,0,0)?CloseResult::sent:CloseResult::unsafe;
}

// Each handle is bound to the verified image, user, session and creation
// time. Keep the handles open until Windows receives the exact request.
constexpr unsigned maxClients=8;
struct Group {
    Stamps stamps;
    std::vector<std::unique_ptr<Identity>> members;
    bool open(const W& path,const RunningRiot& r,const Stamps* approved=nullptr){
        if(!r.canRequest()||r.clients.size()>maxClients||!members.empty())return false;
        unsigned primaries=0;
        for(auto pid:r.clients){
            auto p=std::make_unique<Identity>();
            if(!p->verify(path,pid,approved!=nullptr)||!p->live()||includes(stamps,p->stamp)||
               (approved&&!includes(*approved,p->stamp)))return false;
            stamps.push_back(p->stamp);
            if(p->primary){
                if(++primaries>1)return false;
                members.insert(members.begin(),std::move(p));
            }else members.push_back(std::move(p));
        }
        return true;
    }
    bool live()const{
        for(auto& p:members)if(!p->live())return false;
        return !members.empty();
    }
    bool verify(const W&,DWORD pid)const{
        for(auto& p:members)if(p->stamp.pid==pid)return p->live();
        return false;
    }
};
inline RM_UNIQUE_PROCESS uniqueProcess(ClientStamp s){
    return {s.pid,{DWORD(s.born),DWORD(s.born>>32)}};
}
inline ClientStamp stampOf(const RM_UNIQUE_PROCESS& r){
    return {Id(r.dwProcessId),Time(r.ProcessStartTime.dwHighDateTime)<<32|r.ProcessStartTime.dwLowDateTime};
}
inline bool exactList(const Stamps& targets,const RM_PROCESS_INFO* rows,UINT count,DWORD session){
    if(!count||count!=targets.size()||count>maxClients||!rows)return false;
    Stamps seen;
    for(UINT i=0;i<count;i++){
        const auto& r=rows[i];
        auto stamp=stampOf(r.Process);
        if(!includes(targets,stamp)||includes(seen,stamp)||r.TSSessionId!=session||
           r.strServiceShortName[0]||(r.ApplicationType!=RmMainWindow&&r.ApplicationType!=RmOtherWindow&&
           r.ApplicationType!=RmUnknownApp&&r.ApplicationType!=RmConsole))return false;
        seen.push_back(stamp);
    }
    return true;
}
// No DLL search in the app folder. Only register verified application
// identities. Registering a path could include unrelated programs using it.
struct Manager {
    HMODULE module=nullptr;
    DWORD session=0;
    bool started=false;
    decltype(&RmEndSession) end=nullptr;
    decltype(&RmShutdown) shutdown=nullptr;
    template<class F>bool load(F& slot,const char* name){
        auto address=GetProcAddress(module,name);
        static_assert(sizeof(slot)==sizeof(address));
        memcpy(&slot,&address,sizeof(slot));
        return slot!=nullptr;
    }
    Manager()=default;
    Manager(const Manager&)=delete;
    ~Manager(){
        if(started)end(session);
        if(module)FreeLibrary(module);
    }
    bool setup(const Stamps& stamps){
        if(stamps.empty()||stamps.size()>maxClients)return false;
        module=LoadLibraryExW(L"rstrtmgr.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        decltype(&RmStartSession) start=nullptr;
        decltype(&RmRegisterResources) reg=nullptr;
        decltype(&RmGetList) list=nullptr;
        if(!module||!load(start,"RmStartSession")||!load(end,"RmEndSession")||
           !load(reg,"RmRegisterResources")||!load(list,"RmGetList")||!load(shutdown,"RmShutdown"))return false;
        wchar_t key[CCH_RM_SESSION_KEY+1]{};
        if(start(&session,0,key)!=ERROR_SUCCESS)return false;
        started=true;
        RM_UNIQUE_PROCESS apps[maxClients]{};
        for(unsigned i=0;i<stamps.size();++i)apps[i]=uniqueProcess(stamps[i]);
        if(reg(session,0,nullptr,UINT(stamps.size()),apps,0,nullptr)!=ERROR_SUCCESS)return false;
        RM_PROCESS_INFO rows[maxClients]{};
        UINT needed=0,count=maxClients;DWORD reason=0,current=0;
        return ProcessIdToSessionId(GetCurrentProcessId(),&current)&&
               list(session,&needed,&count,rows,&reason)==ERROR_SUCCESS&&reason==RmRebootReasonNone&&
               exactList(stamps,rows,count,current);
    }
    // Zero flags. A refusal never escalates to a forced shutdown.
    void ask(){shutdown(session,0,nullptr);}
};

// A single, short-lived worker per request. Windows may wait on a busy
// client. The UI can still cancel or notice a game starting in the meantime.
// The worker retains no reference to App or profile storage.
struct NormalJob {
    RunningRiot snapshot;
    W path;
    std::atomic<bool> canceled{false};
    std::atomic<CloseResult> result{CloseResult::pending};
    Stamps stamps;
    GameOpen late=GameOpen::none;
    template<class Verified,class Windows,class Scan>
    void send(Verified& group,Windows& manager,Scan scan){
        if(canceled||!snapshot.canRequest()){result=CloseResult::blocked;return;}
        if(!group.open(path,snapshot)){result=CloseResult::unsafe;return;}
        stamps=group.stamps;
        bool managed=manager.setup(stamps);
        RunningRiot latest;
        auto rc=scan(&latest);
        if(rc==Result::scanError){result=CloseResult::unsafe;return;}
        if(latest.blocked||canceled){
            late=latest.game;result=CloseResult::blocked;return;
        }
        if(!covered(stamps,latest)||stamps.size()!=latest.clients.size()||!group.live()){
            result=CloseResult::unsafe;return;
        }
        if(managed){
            // Publish only immutable state before potentially blocking.
            if(canceled){result=CloseResult::blocked;return;}
            result=CloseResult::sent;
            manager.ask();
            return;
        }
        // Older shells may not expose a usable Restart Manager session.
        // Keep a normal window close as a secondary, non-forcing route.
        auto rescan=[&](RunningRiot* out){
            auto q=scan(out);
            if(canceled)out->blocked=true;
            return q;
        };
        auto state=requestUsing(latest,path,group,rescan,&late);
        result=state;
    }
    static unsigned __stdcall worker(void* data){
        std::unique_ptr<std::shared_ptr<NormalJob>> own(static_cast<std::shared_ptr<NormalJob>*>(data));
        Group group;Manager manager;
        (*own)->send(group,manager,checkRunning);
        return 0;
    }
    static std::shared_ptr<NormalJob> begin(const W& file,const RunningRiot& report){
        auto job=std::make_shared<NormalJob>();
        job->path=file;job->snapshot=report;
        auto* p=new std::shared_ptr<NormalJob>(job);
        auto thread=_beginthreadex(nullptr,0,worker,p,0,nullptr);
        if(!thread){delete p;return {};}
        CloseHandle(reinterpret_cast<HANDLE>(thread));
        return job;
    }
};

enum class EndResult { sent,blocked,unsafe,denied };
// Called only on an explicit second click. Re-open ALL targets before
// acting, then rescan games and process membership before each operation.
template<class Verified,class Scan,class End>
EndResult endUsing(const W& path,const Stamps& approved,Verified& targets,Scan scan,End end,GameOpen& late){
    RunningRiot r;
    auto check=[&](){
        r={};
        if(scan(&r)==Result::scanError)return EndResult::unsafe;
        if(r.blocked){late=r.game;return EndResult::blocked;}
        if(!r.clients.empty()&&!covered(approved,r))return EndResult::unsafe;
        return EndResult::sent;
    };
    auto status=check();
    if(status!=EndResult::sent||r.clients.empty())return status;
    if(!targets.open(path,r,&approved))return EndResult::denied;
    for(auto& target:targets.members){
        if(!includes(approved,target->stamp))return EndResult::unsafe;
        status=check();
        if(status!=EndResult::sent)return status;
        if(!target->live())continue;
        if(!r.has(target->stamp.pid)||!covered(targets.stamps,r))return EndResult::unsafe;
        if(!end(target->process.h)&&target->live())return EndResult::denied;
    }
    return EndResult::sent;
}
inline EndResult endConfirmed(const W& path,const Stamps& approved,GameOpen& late){
    Group group;
    return endUsing(path,approved,group,checkRunning,
        [](HANDLE client){return TerminateProcess(client,1)!=FALSE;},late);
}
}
