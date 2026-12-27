// Keep the checks active with optimizing toolchains that define NDEBUG.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "design.h"
#include <iostream>
#include <cassert>
#include <random>
using namespace relay;
struct Audit final:Canvas{
    int clips=0,w=0,h=0;
    Audit(int width,int height):w(width),h(height){}
    void box(float x,float y,float a,float b,float,C,C)override{assert(x>=0&&y>=0&&a>0&&b>0&&x+a<=w&&y+b<=h);}
    bool image(const Art& a,int x,int y,int d)override{
        assert(a.length&&x>=0&&y>=0&&d>0&&x+d<=w&&y+d<=h);return true;
    }
    void clip(float,float,float,float,float)override{assert(clips==0);++clips;}
    void unclip()override{assert(clips==1);--clips;}
    void grad(float,float,float,float,C,C)override{assert(clips);}
    void disk(float,float,float r,C)override{assert(r>0);}
    void path(Path pts,C,float)override{assert(pts.size()<=32);}
    void label(int x,int y,int len,const W& text,int size,bool,C,bool)override{
        assert(x>=0&&x+len<=w&&y-size>=0&&y+size<=h);
        if(text==L"Open Riot")assert(len>=94);
    }
    void check(const View& v){
        assert(!clips&&!v.hits.empty());
        for(auto a:v.hits){
            assert(a.x>=0&&a.y>=0&&a.x+a.w<=w&&a.y+a.h<=h);
            int used=0;for(auto b:v.hits)if(b.has(a.x+a.w/2,a.y+a.h/2))++used;
            assert(used==1);
        }
    }
};
int main(){
    std::mt19937 rng(123);int pages=0;
    for(unsigned mode=0;mode<3;mode++){
        for(int i=0;i<1000;i++){
            setTheme(mode,rng()&0xffffff);
            assert(ratio(deep,accent)>=4.5&&ratio(deep,accentOver)>=4.5);
            assert(ratio(mint,accentBtnHot)>=4.5&&ratio(mint,selected)>=4.5&&ratio(mint,panel)>=4.5);
            assert(ratio(hi,panel)>=4.5&&ratio(sub,panel)>=4.5&&ratio(warning,selected)>=4.5);
        }
        std::vector<Row> rows;
        for(int i=1;i<=int(limit);i++){
            rows.push_back({L"Profile",L"EUNE",i%6,i==1,i%3==2?L"2FA may be due":L""});
            if(i%4)rows.back().tags=Tags{Id(i%4),{L"Main",L"Ranked",L"Names too long for one row",L"Next",L"Overflow"}};
            for(int off=0;off<i;off+=visibleRows){
                Audit m(width,View::homeH(i));View mv(m,add,pickBase+off);mv.home(rows,off,true);m.check(mv);
                Audit f(trayW,View::popupH(rows));View fv(f,pickBase+off,quit);fv.popup(rows,off);f.check(fv);
                Audit a(width,546);View av(a,back,editBase+off);av.archived(rows,off);a.check(av);
                pages+=3;
            }
        }
        for(Id mask=0;mask<=allGames;++mask)for(Id n=0;n<=maxTags;++n){
            Row row{L"Name",L"Other",3,true,L"2FA may be due",{mask,{}}};
            for(Id j=0;j<n;++j)row.tags.custom.push_back(W(j%2?maxTagChars:1,L'W'));
            std::vector<Row> cases(5,row);
            Audit m(width,View::homeH(5));View mv(m);mv.home(cases,0,false,L"Ranked");m.check(mv);
            Audit f(trayW,View::popupH(cases));View fv(f);fv.popup(cases,0);f.check(fv);
            pages+=2;
        }
        for(Id game:{league,valorant}){
            Gallery data;data.open(0,game);
            auto render=[&](Id selected,bool typing){
                Audit a(width,View::galleryHeight);View v(a);
                v.gallery(data,selected,typing);a.check(v);++pages;
            };
            for(int n=0;n<data.pages();++n){
                render(data.slot(0)->id,true);data.turn(1);
            }
            data.search(game==league?L"kaisa":L"kayo");render(0,true);
            data.search(L"missing portrait");render(5,false);
        }
        Audit s(width,640);View sv(s);sv.settings(Catalog{},L"C:\\Riot",0,false,L"v1.3.1");s.check(sv);pages++;
        for(auto& hit:sv.hits)assert(hit.id!=trayToggle);
        for(int i=0;i<4;i++){
            Account a;a.id=i>1?1u:0u;a.tags.games=i;a.iconId=(i%2)?28169796:65639;
            Audit b(width,View::formH(a.id));View bv(b,save,colorBase);bv.form(a,i==0,i==2,false,L"",tagField);
            b.check(bv);pages++;
        }
        for(bool au:{false,true})for(bool quitAfter:{false,true})for(bool tray:{false,true}){
            Audit m(width,View::optionsHeight);View mv(m,automaticMode,stayMode);
            mv.switching(SwitchPrefs{au,quitAfter},tray);m.check(mv);++pages;
        }
        for(auto game:{GameOpen::val,GameOpen::leagueLobby,GameOpen::leagueGame,GameOpen::both,GameOpen::other})
        for(bool known:{false,true})for(bool automatic:{false,true})for(bool confirm:{false,true}){
            Account target;target.name=L"Afterglow";target.id=known?2:0;target.region=1;
            GamePause pause;pause.observe(game);pause.confirming=confirm;
            Audit u(width,399);View uv(u);
            uv.waiting(target,automatic?ExitStatus::preparing:ExitStatus::manual,known,pause);
            u.check(uv);int yes=0,no=0;
            for(auto hit:uv.hits){
                assert(hit.id!=askOnce);
                if(hit.id==confirmSwitch)++yes;
                if(hit.id==cancelWait)++no;
            }
            assert(yes==int(confirm)&&no==1);++pages;
        }
        for(bool canAsk:{false,true})for(auto reason:{ExitStatus::manual,ExitStatus::preparing,
                ExitStatus::blocked,ExitStatus::requested,ExitStatus::fallback,ExitStatus::confirmEnd,
                ExitStatus::ending,ExitStatus::unverified,ExitStatus::denied,ExitStatus::helpers}){
            Audit u(width,399);View uv(u);uv.waiting(Account{},reason,canAsk);u.check(uv);
            int count=0,ask=0,confirm=0;
            for(auto hit:uv.hits){
                if(hit.id==askOnce)++count;
                if(hit.id==endClient){assert(hit.x>244);++ask;}
                if(hit.id==endClientYes){assert(hit.x+hit.w<244);++confirm;}
            }
            assert(count==int(canAsk&&reason==ExitStatus::manual));
            assert(ask==int(canAsk&&reason==ExitStatus::fallback));
            assert(confirm==int(canAsk&&reason==ExitStatus::confirmEnd));++pages;
        }
    }
    std::cout<<pages<<" page layouts and 3,000 custom color combinations passed.\n";
}
