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
        SetWindowTextW(a.edit,L"Initial");
        SetWindowTextW(a.tagEdit,L"Duo, Ranked");a.act(a.main,gameBase);
        a.act(a.main,prefs);render(a);TEST(a.page==Page::settings);
        TEST(a.main.at(a.main.px(260),a.main.px(500))==updateNow);
        TEST(!a.options.autoClose&&!a.options.quitAfter);
        TEST(a.main.at(a.main.px(458),a.main.px(370))==switchOptions);
        for(const auto& h:a.main.hits)TEST(h.id!=trayToggle);
        TEST(a.main.at(a.main.px(130),a.main.px(370))==switchOptions);
        a.act(a.main,switchOptions);render(a);
        TEST(a.page==Page::switching);
        TEST(a.main.at(a.main.px(120),a.main.px(265))==automaticMode);
        TEST(a.main.at(a.main.px(120),a.main.px(502))==quitMode);
        a.act(a.main,automaticMode);a.act(a.main,quitMode);render(a);
        SwitchPrefs savedOptions;
        TEST(a.disk.readPrefs(savedOptions)&&savedOptions.autoClose&&savedOptions.quitAfter);
        TEST(a.options.quitAfter&&a.options.autoClose);
        a.act(a.main,stayMode);a.act(a.main,manualMode);render(a);
        TEST(a.disk.readPrefs(savedOptions)&&!savedOptions.autoClose&&!savedOptions.quitAfter);
        a.keys(a.main,VK_ESCAPE,noAction);render(a);TEST(a.page==Page::settings);
        a.act(a.main,themeBase+1);a.act(a.main,swatchBase+4);render(a);
        TEST(a.c.theme==1&&a.c.accent==swatches[4]);
        a.act(a.main,themeBase+2);render(a);TEST(bg==0);
        a.act(a.main,detectToggle);TEST(!a.c.detect);
        a.act(a.main,back);TEST(a.page==Page::form);
        wchar_t draft[100]{};
        GetWindowTextW(a.tagEdit,draft,100);
        TEST(W(draft)==L"Duo, Ranked"&&a.nameField()==L"Initial"&&a.editing.tags.games==league);
        a.act(a.main,chooseIcon);
        TEST(a.page==Page::gallery&&a.picker.game==league);
        SetWindowTextW(a.queryEdit,L"kaisa");render(a);
        TEST(a.picker.results.size()==1&&W(a.picker.slot(0)->name)==L"Kai'Sa");
        a.act(a.main,agentTab);TEST(a.picker.game==valorant&&a.picker.current().query.empty());
        SetWindowTextW(a.queryEdit,L"kAyO");
        TEST(a.picker.results.size()==1&&W(a.picker.slot(0)->name)==L"KAY/O");
        a.act(a.main,championTab);TEST(a.picker.current().query==L"kaisa"&&a.picker.results.size()==1);
        a.act(a.main,agentTab);TEST(a.picker.current().query==L"kAyO"&&a.picker.results.size()==1);
        a.act(a.main,clearSearch);TEST(a.picker.pages()>=2);
        a.act(a.main,next);TEST(a.picker.page()==1);
        SetWindowTextW(a.queryEdit,L"zzzznoresult");
        a.keys(a.main,VK_RETURN,searchField);
        TEST(a.page==Page::gallery&&a.picker.results.empty()&&a.picker.page()==0);
        a.act(a.main,back);TEST(a.page==Page::form&&a.editing.iconId==0);
        GetWindowTextW(a.tagEdit,draft,100);
        TEST(W(draft)==L"Duo, Ranked"&&a.nameField()==L"Initial"&&a.editing.tags.games==league);
        puts("GROUP_SEARCH_OK");fflush(stdout);
        Account temp;temp.name=L"Test";temp.tags={league,{L"Main"}};Id id=0;
        TEST(a.engine.addAccount(temp,id)==Result::ok);
        temp.name=L"Second";temp.tags={};TEST(a.engine.addAccount(temp,id)==Result::ok);
        TEST(a.engine.select(id)==Result::ok);
        a.collect();a.home();render(a);
        TEST(a.page==Page::home&&a.ids.size()==2);
        TEST(a.main.at(a.main.px(458),a.main.px(268))==editBase+1);
        a.act(a.main,editBase+1);render(a);TEST(a.editing.id==2);
        a.act(a.main,markMfa);TEST(a.c.get(2)->verified>0);
        TEST(a.main.at(a.main.px(100),a.main.px(300))==gameBase);
        TEST(a.main.at(a.main.px(362),a.main.px(305))==gameBase+1);
        a.act(a.main,gameBase);a.act(a.main,gameBase+1);
        TEST(a.editing.tags.games==allGames&&!a.c.get(2)->tags.any());
        a.act(a.main,back);render(a);
        TEST(!a.c.get(2)->tags.any());
        a.act(a.main,editBase+1);render(a);
        a.act(a.main,gameBase);a.act(a.main,gameBase+1);
        SetWindowTextW(a.tagEdit,L" Ranked, Duo , ranked, , R&D ");
        SetWindowTextW(a.edit,L"Renamed");
        a.act(a.main,chooseIcon);
        SetWindowTextW(a.queryEdit,L"Ahri");render(a);
        TEST(a.main.at(a.main.px(72),a.main.px(251))==tileBase);
        a.keys(a.main,VK_RETURN,searchField);render(a);
        TEST(a.page==Page::form&&a.editing.iconId==65639&&a.c.get(2)->iconId==0);
        TEST(a.nameField()==L"Renamed");
        a.act(a.main,save);render(a);TEST(a.c.get(2)->name==L"Renamed");
        TEST(a.c.get(2)->tags.games==allGames&&a.c.get(2)->tags.joined()==L"Ranked, Duo, R&D");
        TEST(a.main.at(a.main.px(220),a.main.px(98))==filterTags);
        TEST(a.c.get(2)->iconId==65639&&a.rows[1].art==65639&&a.trayRows[1].art==65639);
        a.setFilter(L"VALORANT");render(a);
        TEST(a.ids.size()==1&&a.ids.front()==2&&a.trayIds.size()==2&&a.trayIds.front()==1);
        a.act(a.main,editBase);render(a);TEST(a.editing.id==2);
        GetWindowTextW(a.tagEdit,draft,100);TEST(W(draft)==L"Ranked, Duo, R&D");
        a.act(a.main,gameBase+1);SetWindowTextW(a.tagEdit,L"");
        a.act(a.main,save);render(a);
        TEST(a.c.get(2)->tags.games==league&&a.c.get(2)->tags.custom.empty()&&a.filter.empty());
        a.setFilter(L"main");render(a);
        TEST(a.ids.size()==1&&a.ids.front()==1&&a.trayRows.size()==2);
        TEST(a.engine.select(1)==Result::ok&&a.engine.select(2)==Result::ok);
        a.setFilter(L"");render(a);
        a.act(a.main,add);render(a);
        TEST(a.editing.id==0&&!a.editing.tags.any()&&GetWindowTextLengthW(a.tagEdit)==0);
        a.act(a.main,gameBase+1);SetWindowTextW(a.tagEdit,L"Friends");
        a.act(a.main,chooseIcon);TEST(a.picker.game==valorant);
        SetWindowTextW(a.queryEdit,L"Jett");a.act(a.main,tileBase);
        TEST(a.page==Page::form&&a.editing.iconId==28169796);
        Account queued=a.editing;queued.name=L"Third";
        TEST(parseTags(L"Friends",queued.tags.games,queued.tags)==TagError::none);
        a.options.autoClose=true;
        a.request=queued;a.waitForExit();render(a);
        TEST(a.exitPlan.status==ExitStatus::manual&&!a.changing());
        a.act(a.main,endClient);TEST(a.exitPlan.status==ExitStatus::manual&&!a.exitPlan.forced);
        a.act(a.main,cancelWait);render(a);
        GetWindowTextW(a.tagEdit,draft,100);
        TEST(a.page==Page::form&&a.editing.tags.games==valorant&&W(draft)==L"Friends");
        a.act(a.main,back);render(a);
        a.request=*a.c.get(1);a.waitForExit();render(a);TEST(a.page==Page::waiting);
        TEST(a.exitPlan.status==ExitStatus::preparing&&a.changing());
        a.act(a.main,cancelWait);TEST(a.page==Page::home&&a.c.current==2&&!a.gate.waiting);
        a.options.autoClose=false;
        a.request=*a.c.get(1);a.waitForExit();render(a);
        TEST(a.main.at(a.main.px(340),a.main.px(350))==noAction);
        a.act(a.main,endClient);TEST(!a.exitPlan.forced&&!a.options.autoClose);
        a.keys(a.main,VK_ESCAPE,noAction);a.onTimer(waitTimer);
        TEST(!a.gate.waiting&&a.exitPlan.status==ExitStatus::manual&&a.page==Page::home&&a.c.current==2);
        puts("SWITCH_OPTIONS_OK");fflush(stdout);
        // A refused race or an entire game played after the switch was queued
        // must never bypass the user's decision, even if Riot closes as well.
        for(bool automatic:{false,true}){
            a.options.autoClose=automatic;
            a.request=*a.c.get(1);a.waitForExit(GameOpen::val);render(a);
            TEST(a.gamePause.game==GameOpen::val);
            a.act(a.main,endClient);a.act(a.main,confirmSwitch);
            TEST(!a.gamePause.confirming&&!a.exitPlan.attempted&&a.c.current==2);
            RunningRiot leagueOpen;leagueOpen.add(L"LeagueClient.exe",12);
            RunningRiot onlyClient;onlyClient.add(L"RiotClientServices.exe",13);
            a.waitObservation(Result::ok,{});TEST(!a.gamePause.confirming);
            a.waitObservation(Result::busy,leagueOpen);
            TEST(a.gamePause.game==GameOpen::leagueLobby&&a.gamePause.clear==0);
            a.waitObservation(Result::busy,onlyClient);TEST(!a.gamePause.confirming);
            a.waitObservation(Result::busy,onlyClient);render(a);
            TEST(a.gamePause.confirming&&!a.exitPlan.attempted&&a.main.focus==cancelWait);
            TEST(a.main.at(a.main.px(329),a.main.px(355))==confirmSwitch);
            for(int n=0;n<6;++n){a.onTimer(waitTimer);a.waitObservation(Result::ok,{});}
            TEST(a.gamePause.confirming&&a.c.current==2&&a.page==Page::waiting);
            a.act(a.main,confirmSwitch);
            TEST(!a.gamePause.confirming&&a.page==Page::waiting&&a.c.current==2);
            a.waitObservation(Result::busy,leagueOpen);
            a.waitObservation(Result::ok,{});a.waitObservation(Result::ok,{});render(a);
            TEST(a.gamePause.confirming&&a.page==Page::waiting&&a.c.current==2);
            a.keys(a.main,VK_ESCAPE,noAction);a.onTimer(waitTimer);render(a);
            TEST(a.page==Page::home&&a.c.current==2&&!a.gate.waiting&&!a.request.id);
        }
        puts("POST_GAME_APPROVAL_OK");fflush(stdout);
        // Synthetic process identities are never passed to a real stop.
        // The operating-system tests cover the disposable child separately.
        RunningRiot active;active.add(L"RiotClientServices.exe",1234);
        for(bool automatic:{false,true}){
            a.options.autoClose=automatic;
            a.request=*a.c.get(1);a.waitForExit();a.askedClients={{1234,30000}};render(a);
            TEST(a.canForce()&&a.main.focus==cancelWait);
            TEST(a.main.at(a.main.px(345),a.main.px(355))==endClient);
            TEST(a.main.at(a.main.px(115),a.main.px(355))==cancelWait);
            int choices=0;for(auto h:a.main.hits)if(h.y>100)++choices;
            TEST(choices==2);
            a.route(a.main.h,WM_LBUTTONDBLCLK,0,MAKELPARAM(a.main.px(345),a.main.px(355)));
            TEST(!a.main.pressed&&!a.exitPlan.forced);
            a.keys(a.main,VK_RETURN,noAction);
            TEST(a.page==Page::home&&a.askedClients.empty()&&a.c.current==2);
            a.request=*a.c.get(1);a.waitForExit();a.askedClients={{1234,30000}};
            auto playing=active;playing.add(L"VALORANT-Win64-Shipping.exe",43);
            a.waitObservation(Result::busy,playing);render(a);
            TEST(!a.canForce()&&a.askedClients.empty());
            TEST(a.main.at(a.main.px(345),a.main.px(355))==noAction);
            a.act(a.main,endClient);TEST(!a.exitPlan.forced);
            a.waitObservation(Result::busy,active);a.waitObservation(Result::busy,active);
            TEST(a.gamePause.confirming);
            a.askedClients={{1234,30000}};a.exitPlan.begin(automatic);render(a);
            TEST(a.canForce()&&a.gamePause.confirming&&a.main.focus==cancelWait);
            TEST(a.main.at(a.main.px(345),a.main.px(355))==endClient);
            a.act(a.main,confirmSwitch);TEST(a.gamePause.confirming&&!a.exitPlan.forced);
            a.act(a.main,cancelWait);TEST(a.page==Page::home);
        }
        a.request=*a.c.get(1);a.waitForExit();a.askedClients={{1234,30000}};
        RunningRiot other;other.add(L"RiotClientServices.exe",999);
        a.waitObservation(Result::busy,other);a.act(a.main,endClient);
        TEST(a.exitPlan.status==ExitStatus::unverified&&!a.canForce()&&!a.exitPlan.forced);
        a.act(a.main,cancelWait);
        a.request=*a.c.get(2);a.restartOnly=true;a.waitForExit();a.askedClients={{1234,30000}};render(a);
        TEST(!a.changing()&&a.canClose()&&a.safeToClose()&&a.canForce());
        a.waitObservation(Result::ok,{});render(a);
        TEST(!a.canForce()&&a.exitPlan.status==ExitStatus::settling&&a.c.current==2);
        TEST(a.relaunch.samples==1);
        a.waitObservation(Result::busy,active);TEST(!a.relaunch.samples);
        a.act(a.main,cancelWait);
        TEST(a.page==Page::home&&!a.restartOnly&&a.c.current==2);
        a.act(a.main,prefs);a.act(a.main,switchOptions);render(a);
        TEST(a.main.at(a.main.px(181),a.main.px(575))==restartRiot);
        a.act(a.main,back);a.act(a.main,back);render(a);
        puts("DIRECT_FORCE_AND_RESTART_OK");fflush(stdout);
        a.popup();UpdateWindow(a.fly.h);TEST(a.fly.at(a.fly.px(40),a.fly.px(80))==pickBase);
        a.act(a.fly,openApp);TEST(IsWindowVisible(a.main.h));
        Catalog saved;TEST(a.disk.read(saved)&&saved.theme==2&&saved.current==2&&saved.get(2)->verified);
        TEST(saved.get(2)->iconId==65639);
        TEST(saved.get(1)->tags.joined()==L"Main"&&saved.get(2)->tags.games==league);
        // Feed a successful launch notification without launching any game.
        a.c.detect=true;
        const bool realTray=a.trayAdded;
        a.trayAdded=true;
        a.launched(true,true);TEST(!IsWindowVisible(a.main.h)&&a.scansLeft==3);
        for(auto& slot:a.artCache.slots)TEST(!slot.image&&!slot.stream);
        a.stopChecks();a.trayAdded=realTray;a.restore();render(a);
        a.options.quitAfter=true;
        a.launched(false,false);TEST(IsWindow(a.main.h));
        a.launched(true,false);
        TEST(!IsWindow(a.main.h)&&!a.trayAdded&&!a.scansLeft&&a.closing);
        puts("RELAY_HIDE_AND_QUIT_OK");fflush(stdout);
        a.disk.lock.reset();
        if(a.disk.safeBase()){
            for(Id i:{0u,1u,2u})RemoveDirectoryW(a.disk.path(i).c_str());
            DeleteFileW(a.disk.optionsPath().c_str());
            DeleteFileW(a.disk.db.c_str());DeleteFileW((a.disk.storage+L"\\instance.lock").c_str());
            RemoveDirectoryW(a.disk.profiles.c_str());RemoveDirectoryW(a.disk.storage.c_str());
            RemoveDirectoryW(a.disk.clientParent.c_str());
        }
    }
    RemoveDirectoryW(fake.c_str());
    Gdiplus::GdiplusShutdown(token);CoUninitialize();
    puts("TEST_PASSED");fflush(stdout);return 0;
}
