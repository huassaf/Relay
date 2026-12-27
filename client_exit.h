#pragma once
#include "windows_store.h"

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
    bool verify(const W& path,DWORD pid){
        if(!launcher.verify(path))return false;
        process.h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
        if(!process||!sameUser(process.h,pid))return false;
        wchar_t file[MAX_PATH]{};DWORD size=MAX_PATH;
        if(!QueryFullProcessImageNameW(process.h,0,file,&size)||
            !installedClient(file,path)||!localExecutable(file))return false;
        if(sameName(file,path))return true; // launcher.verify already holds the executable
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
inline CloseResult request(const RunningRiot& snapshot,const W& path,GameOpen* lateGame=nullptr){
    Identity guard;
    return requestUsing(snapshot,path,guard,checkRunning,lateGame);
}
}

