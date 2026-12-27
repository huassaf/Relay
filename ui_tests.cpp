// Run only in a disposable test environment, with Riot fully closed.
// The account operations in this program use a new, separate temp root.
#include "relay.cpp"
#include <cstdio>
using namespace relay;
#define TEST(x) do{ if(!(x)){printf("TEST_FAIL_%d\n",__LINE__);fflush(stdout);return 1;}}while(0)
void render(App& a){
    InvalidateRect(a.main.h,nullptr,FALSE);UpdateWindow(a.main.h);
}
int main(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    Gdiplus::GdiplusStartupInput in;ULONG_PTR token=0;
    TEST(Gdiplus::GdiplusStartup(&token,&in,nullptr)==Gdiplus::Ok);
    auto fake=localData()+L"\\Relay-UI-test-"+std::to_wstring(GetTickCount64());
    TEST(CreateDirectoryW(fake.c_str(),nullptr));
    TEST(diskTest(fake));
    puts("TEMP_TEST_OK");fflush(stdout);
    {
        App a;
        TEST(a.init(GetModuleHandle(nullptr),fake));
        TEST(a.page==Page::form);
        render(a);TEST(a.main.at(a.main.px(395),a.main.px(28))==prefs);
        a.act(a.main,prefs);render(a);TEST(a.page==Page::settings);
        TEST(a.main.at(a.main.px(260),a.main.px(500))==updateNow);
        a.act(a.main,themeBase+1);a.act(a.main,swatchBase+4);render(a);
        TEST(a.c.theme==1&&a.c.accent==swatches[4]);
        a.act(a.main,themeBase+2);render(a);TEST(bg==0);
        a.act(a.main,detectToggle);TEST(!a.c.detect);
        a.act(a.main,back);TEST(a.page==Page::form);
        Account temp;temp.name=L"Test";Id id=0;
        TEST(a.engine.addAccount(temp,id)==Result::ok);
        temp.name=L"Second";TEST(a.engine.addAccount(temp,id)==Result::ok);
        TEST(a.engine.select(id)==Result::ok);
        a.collect();a.home();render(a);
        TEST(a.page==Page::home&&a.ids.size()==2);
        TEST(a.main.at(a.main.px(458),a.main.px(268))==editBase+1);
        a.act(a.main,editBase+1);render(a);TEST(a.editing.id==2);
        a.act(a.main,markMfa);TEST(a.c.get(2)->verified>0);
        SetWindowTextW(a.edit,L"Renamed");a.act(a.main,save);TEST(a.c.get(2)->name==L"Renamed");
        a.request=*a.c.get(1);a.waitForExit();render(a);TEST(a.page==Page::waiting);
        a.act(a.main,cancelWait);TEST(a.page==Page::home&&a.c.current==2);
        a.popup();UpdateWindow(a.fly.h);TEST(a.fly.at(a.fly.px(40),a.fly.px(80))==pickBase);
        a.act(a.fly,openApp);TEST(IsWindowVisible(a.main.h));
        Catalog saved;TEST(a.disk.read(saved)&&saved.theme==2&&saved.current==2&&saved.get(2)->verified);
        a.act(a.main,quit);
        a.disk.lock.reset();
        if(a.disk.safeBase()){
            for(Id i:{0u,1u,2u})RemoveDirectoryW(a.disk.path(i).c_str());
            DeleteFileW(a.disk.db.c_str());DeleteFileW((a.disk.storage+L"\\instance.lock").c_str());
            RemoveDirectoryW(a.disk.profiles.c_str());RemoveDirectoryW(a.disk.storage.c_str());
            RemoveDirectoryW(a.disk.clientParent.c_str());
        }
    }
    RemoveDirectoryW(fake.c_str());
    Gdiplus::GdiplusShutdown(token);CoUninitialize();
    puts("TEST_PASSED");fflush(stdout);return 0;
}
