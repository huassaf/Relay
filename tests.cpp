// Keep the checks active with optimizing toolchains that define NDEBUG.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <map>
#include <iostream>
#include <random>
#include <string>
#include <filesystem>
#include <fstream>
#include "switching.h"
using namespace relay;
namespace fs=std::filesystem;
struct Mem:Store {
    std::map<Id,Key> disk;
    Catalog saved;
    int commits=0,moves=0,guardCalls=0;
    int failCommit=0,failMove=0,busyAt=0;
    bool failAll=false,open=false,failCreate=false,badInspect=false;
    uint64_t sequence=10;
    Info inspect(Id i)override{
        if(badInspect)return {Kind::unsafe,{}};
        if(!disk.count(i))return {};
        return {Kind::directory,disk.at(i)};
    }
    Result quiet() override{
        if(++guardCalls==busyAt)open=true;
        return open?Result::busy:Result::ok;
    }
    bool create(Id n)override{
        if(failCreate||disk.count(n))return false;
        disk[n]=Key{17,++sequence};return true;
    }
    bool move(Id a,Id b,Key key)override{
        assert(!open);
        if(++moves==failMove||failAll)return false;
        if(disk.count(b)||!disk.count(a)||!(disk[a]==key))return false;
        disk[b]=disk[a];disk.erase(a);return true;
    }
    bool commit(const Catalog& c)override{
        if(++commits==failCommit)return false;
        Bytes b=encode(c);assert(decode(b,saved));assert(encode(saved)==b);
        return true;
    }
};
Account acc(W label){Account a;a.name=std::move(label);return a;}
void defaults(Engine& e){
    Id n;
    assert(e.addAccount(acc(L"Main"),n)==Result::ok&&n==1);
    assert(e.addAccount(acc(L"West"),n)==Result::ok&&n==2);
}
void verify(Engine& e){
    assert(valid(e.c)&&!e.c.pending);
    for(auto& a:e.c.items)assert(e.healthy(a.id));
}
void basic(){
    Mem st;Engine en(st);defaults(en);verify(en);
    assert(en.select(0)==Result::invalid);
    assert(en.select(1)==Result::ok&&st.moves==0);
    auto first=st.disk[0];assert(en.select(2)==Result::ok);verify(en);
    assert(st.disk[1]==first);assert(en.select(1)==Result::ok);verify(en);
    assert(st.disk[0]==first);
    Id n;
    for(auto label:{L"",L" Main",L"mAiN",L"West",L"\n",L"wrong\t",L"\u202ebad"})
        assert(en.addAccount(acc(label),n)==Result::invalid);
    assert(en.addAccount(acc(W(31,L'a')),n)==Result::invalid);
    assert(en.addAccount(acc(L"../custom \\ label"),n)==Result::ok&&n==3);
    auto a=en.c;a.find(3)->hidden=true;assert(en.write(a)==Result::ok);
    assert(en.select(3)==Result::invalid);a.find(1)->hidden=true;assert(!valid(a));
    a=en.c;a.pending=3;assert(!valid(a));
    a=en.c;a.items[0].key=a.items[1].key;assert(!valid(a));
    a=en.c;a.items[0].id=3;assert(!valid(a));
    a=en.c;a.theme=3;assert(!valid(a));
    st.open=true;auto before=st.disk;assert(en.select(2)==Result::busy);
    assert(en.addAccount(acc(L"new"),n)==Result::busy);assert(st.disk==before);
    st.open=false;st.failCreate=true;assert(en.addAccount(acc(L"New"),n)==Result::blocked);
    st.failCreate=false;st.badInspect=true;assert(en.select(2)==Result::wrongFolder);
    st.badInspect=false;st.disk[1]={7,222};assert(en.select(2)==Result::wrongFolder);
    st.disk.erase(1);st.disk[2]={9,27};assert(en.select(2)==Result::wrongFolder);
    st.disk.erase(2);assert(en.select(2)==Result::wrongFolder);
    assert(st.disk[0]==first);
}
void faults(){
    for(int error=0;error<9;error++){
        Mem st;Engine e(st);defaults(e);
        if(error==0)st.failCommit=3;
        if(error==1)st.failCommit=4;
        if(error==2)st.failMove=1;
        if(error==3)st.failMove=2;
        if(error==4)st.busyAt=st.guardCalls+2;
        if(error==5)st.busyAt=st.guardCalls+3;
        if(error==6)st.failAll=true;
        if(error==7){st.failMove=2;st.failCommit=4;}
        if(error==8)st.busyAt=st.guardCalls+1;
        assert(e.select(2)!=Result::ok);
        assert(st.disk.size()==2);
        st.failAll=st.open=false;st.busyAt=0;
        Engine restarted(st);restarted.c=st.saved;
        assert(restarted.recover()==Result::ok);verify(restarted);
        assert(restarted.c.current==(error==1?2:1));assert(restarted.select(2)==Result::ok);
        verify(restarted);
    }
    for(int step=0;step<=3;step++){
        Mem st;Engine e(st);defaults(e);
        auto journal=e.c;journal.pending=2;assert(e.write(journal)==Result::ok);
        if(step>0)assert(st.move(0,1,e.c.get(1)->key));
        if(step==2)assert(st.move(2,0,e.c.get(2)->key));
        if(step==3)st.disk[0]={88,888};
        Engine fresh(st);fresh.c=st.saved;
        if(step==3){
            auto intact=st.disk;
            assert(fresh.recover()==Result::recovery&&intact==st.disk);continue;
        }
        if(step==1){
            st.open=true;assert(fresh.recover()==Result::busy);st.open=false;
            st.failAll=true;assert(fresh.recover()==Result::blocked);st.failAll=false;
        }
        assert(fresh.recover()==Result::ok&&fresh.c.current==(step==2?2:1));verify(fresh);
        assert(fresh.recover()==Result::ok);
    }
}
void fuzz(){
    Mem st;Engine e(st);defaults(e);
    for(int i=3;i<=int(limit);i++){
        Id n;assert(e.addAccount(acc(L"Profile "+std::to_wstring(i)),n)==Result::ok);
    }
    Id n;assert(e.addAccount(acc(L"overflow"),n)==Result::invalid);
    auto c=e.c;c.tray=false;c.detect=false;c.launcher=L"D:\\Games\\RiotClientServices.exe";
    c.theme=2;c.accent=0xaacfbb;c.items[4].name=L"\u0645\u0631\u062d\u0628\u0627";
    c.items[1].seen=Prompt::mfa;c.items[1].verified=1777123456;
    Bytes b=encode(c);Catalog result;
    assert(decode(b,result));assert(encode(result)==b);
    auto orig=encode(result);
    for(size_t i=0;i<b.size();++i){
        auto bad=b;bad[i]^=0x10;assert(!decode(bad,result));
        assert(!decode(Bytes(b.begin(),b.begin()+i),result));
    }
    assert(encode(result)==orig);
    std::mt19937 rng(1507);
    for(int i=0;i<4000;i++){
        auto bytes=Bytes(rng()%500);for(auto& ch:bytes)ch=static_cast<unsigned char>(rng());
        if(bytes.size()>40){std::copy_n(b.begin(),4,bytes.begin());auto sum=crc(bytes,bytes.size()-4);
            for(int j=0;j<4;j++)bytes[bytes.size()-4+j]=(sum>>(j*8))&255;}
        assert(!decode(bytes,result));
    }
    std::cout<<"Corrupted and truncated catalogs rejected at all "<<b.size()<<" byte positions.\n";
}
void switchOptions(){
    assert(!switchingProfile(0,3)&&!switchingProfile(3,3)&&!switchingProfile(3,0)&&switchingProfile(3,2));
    for(bool enabled:{false,true})for(bool exit:{false,true}){
        SwitchPrefs p{enabled,exit},back;
        auto raw=p.encode();assert(raw.size()==12&&SwitchPrefs::read(raw,back));
        assert(back.autoClose==enabled&&back.quitAfter==exit);
        for(size_t i=0;i<raw.size();i++){
            auto bad=raw;bad[i]^=1;
            assert(!SwitchPrefs::read(bad,back)&&!SwitchPrefs::read(Bytes(raw.begin(),raw.begin()+i),back));
        }
        assert(afterLaunch(p,true,true,false,true)==(exit?AfterLaunch::quit:AfterLaunch::hide));
        assert(afterLaunch(p,true,false,true,true)==(exit?AfterLaunch::quit:AfterLaunch::normal));
        assert(afterLaunch(p,false,true,false,true)==AfterLaunch::normal);
        assert(afterLaunch(p,false,true,true,true)==AfterLaunch::hide);
        assert(afterLaunch(p,true,true,true,false)==AfterLaunch::normal);
    }
    GamePause pause;
    assert(!pause.approve()&&!pause.observe(GameOpen::none));
    assert(pause.observe(GameOpen::leagueGame)&&!pause.approve());
    assert(pause.observe(GameOpen::none)&&!pause.confirming);
    assert(pause.observe(GameOpen::leagueLobby)&&pause.clear==0);
    assert(pause.observe(GameOpen::none)&&!pause.confirming);
    assert(pause.observe(GameOpen::val)&&!pause.confirming);
    assert(pause.observe(GameOpen::none)&&!pause.confirming);
    assert(pause.observe(GameOpen::none)&&pause.confirming);
    for(unsigned n=0;n<1000;n++)assert(pause.observe(GameOpen::none)&&pause.confirming);
    assert(pause.approve()&&!pause.approve());
    assert(!pause.observe(GameOpen::none));
    assert(pause.observe(GameOpen::val)&&pause.observe(GameOpen::none)&&pause.observe(GameOpen::none));
    assert(pause.confirming&&pause.approve());
    RunningRiot simultaneous;
    simultaneous.add(L"LeagueClientUx.exe",2);
    assert(simultaneous.game==GameOpen::leagueLobby);
    simultaneous.add(L"League of Legends.exe",4);
    assert(simultaneous.game==GameOpen::leagueGame);
    simultaneous.add(L"VALORANT-Win64-Shipping.exe",3);
    assert(simultaneous.game==GameOpen::both);
    simultaneous.add(L"RiotClientUpdate.exe",5);assert(simultaneous.game==GameOpen::both);
    assert(identifyGame(L"VALORANT.exe")==GameOpen::val);
    assert(identifyGame(L"RiotGamesPatcher.exe")==GameOpen::none);
    assert(identifyGame(L"LeagueClient.exe")==GameOpen::leagueLobby);
    assert(identifyGame(L"RiotClientUx.exe")==GameOpen::none);
    assert(identifyGame(L"2XKO.exe")==GameOpen::other);
    RunningRiot r;r.add(L"RiotClientServices.exe",1);r.add(L"RiotClientUx.exe",2);
    r.add(L"RiotClientUxRender.exe",3);r.add(L"vgtray.exe",4);
    assert(r.canRequest()&&r.has(1)&&r.has(2)&&!r.has(3)&&!r.has(4)&&!r.has(0));
    ExitPlan p;p.begin(false);
    for(Time n=0;n<=10000;n+=800)assert(!p.due(r,n));
    for(const auto* name:{L"LeagueClient.exe",L"LeagueClientUx.exe",L"League of Legends.exe",
            L"VALORANT.exe",L"VALORANT-Win64-Shipping.exe",L"Legends of Runeterra.exe",
            L"2XKO.exe",L"RiotGamesPatcher.exe",L"RiotClientUpdate.exe",L"RiotClientUx.exe.fake"}){
        auto blocked=r;blocked.add(name,42);p.begin(true);
        assert(blocked.blocked&&!blocked.canRequest()&&!p.due(r,0));
        for(Time t=800;t<20000;t+=800)assert(!p.due(blocked,t));
        assert(p.status==ExitStatus::blocked&&!p.due(r,20000)&&p.due(r,20800));
        p.record(CloseResult::blocked,20800);assert(!p.due(r,21600)&&p.due(r,22400));
        p.record(CloseResult::sent,22400);assert(!p.due(r,24000)&&p.status==ExitStatus::requested);
        assert(!p.due(r,28000)&&p.status==ExitStatus::fallback&&!p.due(r,50000));
    }
    for(auto name:{L"vgtray.exe",L"vgc.exe",L"vgk.exe",L"vgk.sys",L"Riot Vanguard.exe",L"VGC.EXE"}){
        RunningRiot v;v.add(name,42);
        assert(!v.busy&&!v.canRequest()&&!v.blocked&&v.game==GameOpen::none);
    }
    for(bool automatic:{true,false}){
        p.begin(automatic);assert(p.available()&&p.authorizeOnce(1));
        assert(!p.authorizeOnce(2)&&!p.due(r,3)&&p.status==ExitStatus::ending);
        assert(!p.due(r,6600)&&p.status==ExitStatus::denied&&!p.available());
        p.interrupt();assert(p.available()&&!p.forced);
        auto blocked=r;blocked.add(L"RiotGamesPatcher.exe",42);
        assert(!p.due(blocked,6800)&&!p.authorizeOnce(6900));
        assert(!p.due(r,7100)&&p.available());
        assert(!p.due({},7400)&&!p.available());
    }
    for(auto outcome:{CloseResult::noWindow,CloseResult::unsafe,CloseResult::sent}){
        int attempts=0;p.begin(true);
        for(Time t=0;t<60000;t+=500)if(p.due(r,t)){++attempts;p.record(outcome,t);}
        assert(attempts==1&&p.status==ExitStatus::fallback&&p.available()&&!p.forced);
        assert(p.authorizeOnce(61000)&&!p.authorizeOnce(62000));
    }
    RelaunchGate gate;
    VgSnapshot running{VgState::running,VgState::running};
    VgSnapshot stopping{VgState::changing,VgState::running};
    VgSnapshot silent{VgState::stopped,VgState::stopped};
    for(auto value:{running,silent,VgSnapshot{}}){
        for(bool force:{true,false}){
            gate.reset();
            Time delay=force?2500:1500;
            for(Time t=0;t<delay;t+=500)assert(gate.observe(t,force,value,value)==Relaunch::wait);
            assert(gate.observe(delay,force,value,value)==Relaunch::ready);
        }
    }
    gate.reset();
    for(Time t=0;t<15000;t+=500)assert(gate.observe(t,false,running,stopping)==Relaunch::wait);
    assert(gate.observe(15000,false,running,stopping)==Relaunch::timeout);
    gate.reset();
    for(Time t=0;t<4000;t+=500)assert(gate.observe(t,false,running,silent)==Relaunch::wait);
    assert(gate.observe(4000,false,running,silent)==Relaunch::ready);
    gate.reset();
    for(Time t=0;t<2500;t+=500)assert(gate.observe(t,false,running,stopping)==Relaunch::wait);
    assert(gate.observe(2500,false,running,running)==Relaunch::wait);
    assert(gate.observe(3000,false,running,running)==Relaunch::wait);
    assert(gate.observe(3500,false,running,running)==Relaunch::ready);
    gate.reset();assert(gate.observe(5000,false,running,running)==Relaunch::wait);
    std::cout<<"Vanguard exclusion, state transitions and restart delays passed.\n";
    Stamps known={{1,101},{2,102}};
    assert(covered(known,r)&&includes(known,{1,101})&&!includes(known,{1,103}));
    assert(!includes({{0,10}},{0,10})&&!includes({{1,0}},{1,0}));
    auto altered=r;altered.add(L"RiotClientUx.exe",88);assert(!covered(known,altered));
    auto updater=r;updater.add(L"RiotClientUpdate.exe",17);assert(!covered(known,updater));
    assert(!covered({},r));
    p.begin(true);RunningRiot helper;helper.add(L"RiotClientUxRender.exe",20);
    for(Time t=0;t<60000;t+=800)assert(!p.due(helper,t));
    assert(p.status==ExitStatus::helpers&&!p.available());
    p.begin(true);assert(!p.due(r,0));p.begin(false);
    assert(!p.due(r,800)&&!p.attempted&&p.status==ExitStatus::manual);
    std::cout<<"Switch preferences, shutdown guards, cancellation, refusal and timeout passed.\n";
}
void health(){
    auto p=acc(L"NA");
    assert(notice(p,5000)==Notice::none);
    p.verified=90000;
    for(int d:{0,10,26})assert(notice(p,90000+86400*d)==Notice::none);
    assert(notice(p,89999+86400*27)==Notice::none);
    assert(notice(p,90000+86400*27)==Notice::soon);
    assert(notice(p,90000+86400*30)==Notice::due);
    assert(notice(p,6000)==Notice::none);
    p.seen=Prompt::login;assert(notice(p,6000)==Notice::signIn);
    p.seen=Prompt::mfa;assert(notice(p,6000)==Notice::verify);
    assert(notice(p,6000,false)==Notice::invalid);
    for(auto s:{L"RiotClientServices.exe",L"RiotClientUxRender.exe",L"LEAGUECLIENT.EXE",
      L"VALORANT-Win64-Shipping.exe",L"League of Legends.exe",L"2XKO.exe"})assert(riotProcess(s));
    for(auto s:{L"vgc.exe",L"vgtray.exe",L"Relay.exe",L"explorer.exe"})assert(!riotProcess(s));
    WaitGate w;assert(w.consume(Result::ok));assert(!w.consume(Result::busy));
    assert(!w.consume(Result::ok));assert(!w.consume(Result::busy));assert(!w.consume(Result::ok));
    assert(w.consume(Result::ok));assert(!w.consume(Result::scanError));w.cancel();assert(!w.waiting);
}
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
struct Temp:Mem {
    fs::path base;
    Temp(){char pattern[]="/tmp/relay-check-XXXXXX";auto p=mkdtemp(pattern);assert(p);base=p;}
    ~Temp(){fs::remove_all(base);}
    fs::path folder(Id n){return base/(n?std::to_string(n):"Riot Client");}
    bool create(Id n)override{return fs::create_directory(folder(n));}
    Info inspect(Id n)override{
        struct stat st{};
        if(lstat(folder(n).c_str(),&st)!=0)return {};
        return {S_ISDIR(st.st_mode)?Kind::directory:Kind::unsafe,Key{Id(st.st_dev),st.st_ino}};
    }
    bool move(Id a,Id b,Key k)override{
        if(!inspect(b).absent()||!inspect(a).is(k))return false;
        std::error_code ec;fs::rename(folder(a),folder(b),ec);return !ec;
    }
};
void realDirs(){
    Temp t;Engine e(t);assert(t.create(0));
    auto original=t.inspect(0);defaults(e);assert(e.c.get(1)->key==original.key);
    for(Id i=1;i<=2;i++)std::ofstream(t.folder(i==1?0:2)/"sample.txt")<<i;
    fs::create_symlink(t.folder(2),t.folder(1));assert(e.select(2)==Result::wrongFolder);
    fs::remove(t.folder(1));
    for(int i=0;i<1000;i++){
        Id n=i%2?1:2;assert(e.select(n)==Result::ok);
        Id check=0;std::ifstream(t.folder(0)/"sample.txt")>>check;assert(n==check);
        verify(e);
    }
    std::cout<<"1,000 real temporary directory exchanges preserved identities and contents.\n";
}
#endif
void icons(){
    std::map<Id,bool> ids;unsigned length=0;
    auto check=[&](const Art& a){
        assert(a.offset==length&&a.length>0&&a.id>5&&ids.emplace(a.id,true).second);
        assert(a.game==league||a.game==valorant);
        assert(searchKey(a.name)==a.key);
        length+=a.length;
    };
    for(const auto& a:artwork::marks){check(a);assert(!validIcon(a.id));}
    Gallery picker;int counts[3]{};
    for(const auto& a:artwork::characters){
        check(a);assert(portrait(a.id)==&a&&validIcon(a.id));++counts[a.game];
        picker.open(a.id,a.game==league?valorant:league);
        assert(picker.game==a.game&&picker.current().query.empty());
        bool visible=false;
        for(int i=0;i<Gallery::pageSize;++i)if(picker.slot(i)==&a)visible=true;
        assert(visible);
        picker.search(a.name);assert(picker.slot(0)==&a&&picker.page()==0);
        picker.search(a.key);assert(picker.slot(0)==&a);
    }
    assert(length==artwork::bytes&&counts[league]>=173&&counts[valorant]>=30);
    for(Id id=0;id<6;++id)assert(validIcon(id)&&!portrait(id));
    for(auto game:{league,valorant}){
        picker.open(2,game);
        assert(picker.game==game&&int(picker.results.size())==counts[game]);
        assert(!picker.slot(-1)&&!picker.slot(Gallery::pageSize));
        picker.turn(-1);assert(picker.page()==picker.pages()-1);
        assert(!picker.slot(counts[game]-picker.current().first));
        picker.group(allGames^game);picker.group(game);assert(picker.page()==picker.pages()-1);
        picker.turn(1);assert(picker.page()==0);
        picker.search(L"!!!");assert(picker.results.empty());
        picker.search(L"no such character");picker.turn(1);
        assert(picker.results.empty()&&!picker.slot(0)&&!picker.pages());
    }
    picker.open(3,allGames);
    for(auto s:{L"Dr Mundo",L"belveth",L"  CHO'GATH",L"nunu and willump",L"kAi  Sa"}){
        picker.search(s);assert(picker.results.size()==1);
    }
    assert(picker.slot(0)->id==65681);
    picker.group(valorant);picker.search(L"kay/o");assert(picker.slot(0)->id==23076283);
    picker.search(L"kayo");picker.group(league);
    assert(picker.slot(0)->id==65681&&picker.current().query==L"kAi  Sa");
    picker.group(valorant);assert(picker.slot(0)->id==23076283&&picker.current().query==L"kayo");
    picker.search(L"ett");assert(picker.slot(0)->id==28169796);
    picker.open(1,0);assert(picker.game==league&&picker.groups[1].query.empty());

    Mem st;Engine e(st);defaults(e);Catalog c=e.c;
    auto orig=encode(c);c.find(1)->iconId=65639;
    assert(encode(c)[3]=='3'&&decode(encode(c),c)&&c.get(1)->iconId==65639&&!c.get(1)->tags.any());
    c.find(1)->iconId=0;assert(encode(c)==orig);
    c.find(1)->tags={allGames,{L"Main"}};auto tagged=encode(c);
    c.find(1)->iconId=65639;c.find(2)->iconId=28169796;
    auto bytes=encode(c);assert(bytes[3]=='3'&&e.write(c)==Result::ok);
    assert(e.select(2)==Result::ok&&e.select(1)==Result::ok&&encode(st.saved)==bytes);
    Catalog pending=c;pending.pending=2;
    assert(e.write(pending)==Result::ok&&e.rename(0,1,pending.get(1)->key)==Result::ok);
    Engine restart(st);restart.c=st.saved;
    assert(restart.recover()==Result::ok&&encode(restart.c)==bytes);
    c.find(2)->hidden=true;Catalog archived;
    assert(decode(encode(c),archived)&&archived.get(2)->hidden&&archived.get(2)->iconId==28169796);
    for(auto badId:{6u,artwork::marks[1].id,0xffffffffu}){
        auto bad=c;bad.find(1)->iconId=badId;
        assert(!validIcon(badId)&&!valid(bad)&&!decode(encode(bad),archived));
    }
    for(auto& a:c.items)a.iconId=0;
    c.find(2)->hidden=false;assert(encode(c)==tagged);
    std::cout<<counts[league]+counts[valorant]<<" searchable portraits, paging, saved icons and recovery passed.\n";
}
void tagging(){
    Tags tags;
    assert(parseTags(L" Main , Mid lane,  main, , R&D,Ranked,",allGames,tags)==TagError::none);
    assert(tags.joined()==L"Main, Mid lane, R&D, Ranked");
    assert(matchesTag(tags,L"")&&matchesTag(tags,L"mid LANE")&&matchesTag(tags,L"League of Legends")&&matchesTag(tags,L"VALORANT"));
    assert(!matchesTag(tags,L"Mid")&&!matchesTag(tags,L"Other"));
    assert(parseTags(L"VALORANT, league of legends,Friends",0,tags)==TagError::none);
    assert(tags.games==allGames&&tags.joined()==L"Friends");
    assert(parseTags(L"a,b,c,d,e,f,g,h,i",0,tags)==TagError::tooMany);
    assert(parseTags(W(25,L'x'),0,tags)==TagError::tooLong);
    assert(parseTags(L"x\ny",0,tags)==TagError::invalid);
    assert(tags.games==allGames&&tags.joined()==L"Friends");
    assert(parseTags(L",  ,",0,tags)==TagError::none&&!tags.any());
    assert(!validTags(Tags{8,{}})&&!validTags(Tags{0,{L"ONE",L"one"}}));
    assert(!validTags(Tags{0,{L"a,b"}})&&!validTags(Tags{0,{L""}}));
    assert(!validTags(Tags{0,{L"\u202eunsafe"}}));
    Mem st;Engine e(st);defaults(e);
    Bytes legacy=encode(e.c);
    assert(legacy[3]=='1');
    Catalog c;assert(decode(legacy,c)&&!c.items.front().tags.any()&&encode(c)==legacy);
    c.find(1)->tags=Tags{league,{L"Mid",L"Ranked"}};
    c.find(2)->tags=Tags{valorant,{L"Duo",L"\u0645\u0646\u0641\u0631\u062f"}};
    assert(e.write(c)==Result::ok);
    auto bytes=encode(c);assert(bytes[3]=='2');
    assert(e.select(2)==Result::ok&&e.select(1)==Result::ok);
    assert(encode(st.saved)==bytes&&st.saved.get(1)->tags.joined()==L"Mid, Ranked");
    Catalog bad=c;bad.find(1)->tags.games=4;
    assert(!decode(encode(bad),c));bad=e.c;bad.find(1)->tags.custom.assign(maxTags+1,L"too many");
    assert(!decode(encode(bad),c));
    for(size_t i=0;i<bytes.size();++i){
        auto b=bytes;b[i]^=0x80;assert(!decode(b,c));
        assert(!decode(Bytes(bytes.begin(),bytes.begin()+i),c));
    }
    assert(encode(c)==bytes);
    for(auto& a:c.items)a.tags={};
    assert(encode(c)==legacy);
    auto pending=e.c;pending.pending=2;
    assert(e.write(pending)==Result::ok&&e.rename(0,1,pending.get(1)->key)==Result::ok);
    Engine restart(st);restart.c=st.saved;
    assert(restart.recover()==Result::ok&&encode(restart.c)==bytes);
    for(Id i=3;i<=limit;++i){
        auto a=acc(L"Name "+std::to_wstring(i));a.tags={allGames,{L"New"}};
        Id n;assert(restart.addAccount(a,n)==Result::ok&&restart.c.get(n)->tags.games==allGames);
    }
    auto full=restart.c;full.launcher=W(1024,L'x');
    for(auto& a:full.items){
        a.name=std::to_wstring(a.id);a.name.resize(30,L'M');
        a.tags={allGames,{}};
        for(Id j=0;j<maxTags;++j)a.tags.custom.push_back(W(maxTagChars,wchar_t(L'A'+j)));
    }
    full.items.back().hidden=true;
    auto b=encode(full);
    assert(b.size()<=maxCatalogBytes&&decode(b,c)&&encode(c)==b&&c.items.back().hidden);
    std::cout<<"Tag validation, filtering, migration, recovery and "<<b.size()<<"-byte full catalog passed.\n";
}
int main(){
    switchOptions();icons();tagging();basic();faults();health();fuzz();
    Mem st;Engine en(st);defaults(en);
    for(int i=0;i<10000;i++){assert(en.select(i%2?1:2)==Result::ok);verify(en);}
    std::cout<<"10,000 simulated switches passed.\n";
#ifndef _WIN32
    realDirs();
#endif
    std::cout<<"Core tests passed.\n";
}
