// Local test only. The enumerator sees only THIS program's PID. No Riot
// process, launcher, install, session or account folders are used.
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
int main(){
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
    TEST(request(snapshot,L"C:\\Missing\\RiotClientServices.exe")==CloseResult::unsafe);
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
    DestroyWindow(h);
    puts("ONE_CLOSE_REQUEST_OK");puts("TEST_PASSED");fflush(stdout);return 0;
}
