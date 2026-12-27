// The test uses its own window, simulated processes and a disposable
// copy of itself. It never looks for or operates on a live Riot installation.
#include "client_exit.h"
#include <cstdio>
using namespace relay;
using namespace relay::clientExit;
#define TEST(x) do{if(!(x)){printf("TEST_FAIL_%d_%lu\n",__LINE__,GetLastError());fflush(stdout);return 1;}}while(0)
struct TestGuard {
    bool allow=true,active=true;
    unsigned verifies=0;
    bool verify(const W&,DWORD pid){++verifies;return allow&&pid==GetCurrentProcessId();}
    bool live(){return active;}
};
static int received=0;
static LRESULT CALLBACK hold(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_CLOSE){++received;return 0;} // Pretend to minimize or refuse a close.
    return DefWindowProcW(h,msg,w,l);
}
struct FakeManager {
    bool available=true;
    unsigned calls=0,setups=0;
    bool setup(const Stamps& s){++setups;return available&&!s.empty();}
    void ask(){++calls;}
};
struct FakeEntry{
    Handle process;
    ClientStamp stamp;
    bool live(){return true;}
};
struct FakeGroup {
    bool valid=true;
    Stamps stamps;
    HANDLE child=nullptr;
    std::vector<std::unique_ptr<FakeEntry>> members;
    bool open(const W&,const RunningRiot& r,const Stamps* =nullptr){
        for(auto id:r.clients){
            auto p=std::make_unique<FakeEntry>();
            p->stamp={id,Time(id)+1};stamps.push_back(p->stamp);
            if(child)p->process.h=child;
            members.push_back(std::move(p));
        }
        return valid;
    }
    bool verify(const W&,DWORD){return valid;}
    bool live(){return valid;}
};
int main(int argc,char** argv){
    if(argc==2&&!strcmp(argv[1],"--dummy-child")){Sleep(20000);return 0;}
    W base=L"C:\\Riot Games\\Riot Client\\",launcher=base+L"RiotClientServices.exe";
    TEST(installedClient(launcher,launcher));
    TEST(installedClient(base+L"UX\\RiotClientUx.exe",launcher));
    TEST(!installedClient(base+L"UX\\RiotClientUxRender.exe",launcher));
    TEST(!installedClient(base+L"backup\\RiotClientUx.exe",launcher));
    TEST(!installedClient(L"D:\\Other\\RiotClientServices.exe",launcher));
    TEST(!installedClient(base+L"LeagueClient.exe",launcher));
    DWORD pid=GetCurrentProcessId();
    TEST(sameUser(GetCurrentProcess(),pid));
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=hold;
    cls.lpszClassName=L"Relay.Test.Close";TEST(RegisterClassW(&cls));
    auto create=[&](const wchar_t* name){
        return CreateWindowW(cls.lpszClassName,name,WS_OVERLAPPEDWINDOW,10,10,680,455,
                             nullptr,nullptr,cls.hInstance,nullptr);
    };
    HWND h=create(L"Riot Client");TEST(h);
    RunningRiot snapshot;snapshot.add(L"RiotClientUx.exe",pid);
    TestGuard guard;
    auto clean=[&](RunningRiot* out){*out=snapshot;return Result::busy;};
    auto invoke=[&](){return requestUsing(snapshot,launcher,guard,clean);};
    auto pump=[](){
        MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
    };
    TEST(isMain(h,pid)&&!isMain(h,pid+1));
    Group invalid;
    TEST(!invalid.open(L"C:\\Missing\\RiotClientServices.exe",snapshot));
    SetWindowTextW(h,L"Other");TEST(invoke()==CloseResult::noWindow);
    SetWindowTextW(h,L"Riot Client");EnableWindow(h,FALSE);TEST(invoke()==CloseResult::noWindow);
    EnableWindow(h,TRUE);
    HWND extra=create(L"Riot Client");TEST(extra&&invoke()==CloseResult::unsafe);DestroyWindow(extra);
    TEST(!guard.verifies);
    guard.allow=false;TEST(invoke()==CloseResult::unsafe);
    guard.allow=true;guard.active=false;TEST(invoke()==CloseResult::unsafe);
    guard.active=true;
    auto race=[&](RunningRiot* out){*out=snapshot;out->add(L"VALORANT.exe",42);return Result::busy;};
    GameOpen late=GameOpen::none;
    TEST(requestUsing(snapshot,launcher,guard,race,&late)==CloseResult::blocked);
    TEST(late==GameOpen::val);
    auto lost=[](RunningRiot*){return Result::ok;};
    TEST(requestUsing(snapshot,launcher,guard,lost)==CloseResult::unsafe);
    auto failed=[](RunningRiot*){return Result::scanError;};
    TEST(requestUsing(snapshot,launcher,guard,failed)==CloseResult::unsafe);
    pump();TEST(received==0);
    ExitPlan plan;plan.begin(true);
    for(Time clock=0;clock<20000;clock+=800){
        if(plan.due(snapshot,clock))plan.record(invoke(),clock);
        pump();
    }
    TEST(received==1&&plan.status==ExitStatus::fallback&&IsWindow(h));
    puts("ONE_CLOSE_REQUEST_OK");fflush(stdout);
    // An open window and a tray-only process take the same no-force path.
    FakeManager api;
    for(int i=0;i<2;i++){
        NormalJob job;job.snapshot=snapshot;
        FakeGroup group;
        job.send(group,api,clean);pump();
        TEST(job.result==CloseResult::sent&&api.calls==unsigned(i+1)&&received==1);
        if(!i)DestroyWindow(h);
    }
    NormalJob lostWindow;lostWindow.snapshot=snapshot;
    FakeGroup noWindow;api.available=false;
    lostWindow.send(noWindow,api,clean);
    TEST(lostWindow.result==CloseResult::noWindow&&api.calls==2);
    api.available=true;
    NormalJob game;game.snapshot=snapshot;
    FakeGroup busy;
    game.send(busy,api,race);
    TEST(game.result==CloseResult::blocked&&game.late==GameOpen::val&&api.calls==2);
    NormalJob stale;stale.snapshot=snapshot;stale.canceled=true;
    FakeGroup canceled;
    stale.send(canceled,api,clean);
    TEST(stale.result==CloseResult::blocked&&api.calls==2);
    NormalJob untrusted;untrusted.snapshot=snapshot;
    FakeGroup unknown;unknown.valid=false;
    untrusted.send(unknown,api,clean);TEST(untrusted.result==CloseResult::unsafe&&api.calls==2);
    puts("BACKGROUND_AND_VISIBLE_OK");fflush(stdout);

    Stamps stamps={{pid,Time(pid)+1},{453,0x7ee078453fe803a1ULL}};
    RM_PROCESS_INFO rows[2]{};
    for(int n=0;n<2;n++){
        rows[n].Process=uniqueProcess(stamps[n]);rows[n].TSSessionId=9;
        rows[n].ApplicationType=n?RmMainWindow:RmOtherWindow;
    }
    TEST(exactList(stamps,rows,2,9)&&!exactList(stamps,rows,2,10)&&!exactList(stamps,rows,1,9));
    rows[0].Process.ProcessStartTime.dwLowDateTime^=1;
    TEST(!exactList(stamps,rows,2,9));
    rows[0].Process=rows[1].Process;TEST(!exactList(stamps,rows,2,9));
    rows[0].Process=uniqueProcess(stamps[0]);rows[0].ApplicationType=RmService;
    TEST(!exactList(stamps,rows,2,9));
    rows[0].ApplicationType=RmMainWindow;rows[0].strServiceShortName[0]='A';
    TEST(!exactList(stamps,rows,2,9));
    puts("EXACT_RESTART_LIST_OK");fflush(stdout);

    unsigned ends=0;
    auto countEnd=[&](HANDLE){++ends;return true;};
    FakeGroup before,after,bad,replaced,permission,interrupted;
    TEST(endUsing(launcher,stamps,before,race,countEnd,late)==EndResult::blocked);
    TEST(endUsing(launcher,stamps,after,failed,countEnd,late)==EndResult::unsafe);
    permission.valid=false;
    TEST(endUsing(launcher,stamps,permission,clean,countEnd,late)==EndResult::denied);
    TEST(endUsing(launcher,{{pid,Time(pid)+2}},replaced,clean,countEnd,late)==EndResult::unsafe);
    TEST(endUsing(launcher,{{pid+1,Time(pid)+1}},bad,clean,countEnd,late)==EndResult::unsafe);
    unsigned scans=0;
    auto openLate=[&](RunningRiot* out){return ++scans>1?race(out):clean(out);};
    TEST(endUsing(launcher,stamps,interrupted,openLate,countEnd,late)==EndResult::blocked);
    TEST(!ends&&late==GameOpen::val);
    for(auto name:{L"LeagueClient.exe",L"League of Legends.exe",L"VALORANT-Win64-Shipping.exe",L"RiotGamesPatcher.exe"}){
        auto block=[&](RunningRiot* out){*out=snapshot;out->add(name,10);return Result::busy;};
        FakeGroup denied;
        TEST(endUsing(launcher,stamps,denied,block,countEnd,late)==EndResult::blocked&&!ends);
    }
    RunningRiot dual=snapshot;dual.add(L"RiotClientServices.exe",pid+100);
    auto partial=[&](RunningRiot* out){
        *out=dual;if(ends)out->add(L"LeagueClientUx.exe",11);return Result::busy;
    };
    FakeGroup second;
    TEST(endUsing(launcher,{{pid,Time(pid)+1},{pid+100,Time(pid)+101}},second,partial,countEnd,late)==EndResult::blocked);
    TEST(ends==1&&late==GameOpen::leagueLobby);
    puts("END_RACE_GUARDS_OK");fflush(stdout);
    // This is the only real stop in this test. No live PID lookup.
    wchar_t path[MAX_PATH]{};TEST(GetModuleFileNameW(nullptr,path,MAX_PATH)>0);
    W cmd=L"\""+W(path)+L"\" --dummy-child";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION info{};
    TEST(CreateProcessW(path,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&info));
    CloseHandle(info.hThread);
    FakeGroup disposable;disposable.child=info.hProcess;
    RunningRiot dummy;dummy.add(L"RiotClientServices.exe",info.dwProcessId);
    auto preview=[&](RunningRiot* out){*out=dummy;return Result::busy;};
    TEST(WaitForSingleObject(info.hProcess,200)==WAIT_TIMEOUT);
    auto stop=[&](HANDLE handle){
        return handle==info.hProcess&&GetProcessId(handle)==info.dwProcessId&&TerminateProcess(handle,43);
    };
    TEST(endUsing(launcher,{{info.dwProcessId,Time(info.dwProcessId)+1}},disposable,preview,stop,late)==EndResult::sent);
    TEST(WaitForSingleObject(info.hProcess,5000)==WAIT_OBJECT_0);
    DWORD code=0;TEST(GetExitCodeProcess(info.hProcess,&code)&&code==43);
    puts("DISPOSABLE_CHILD_EXIT_OK");puts("TEST_PASSED");fflush(stdout);return 0;
}
