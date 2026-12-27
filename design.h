#pragma once
#include "theme.h"
#include "switching.h"
#include "version.h"
#include <initializer_list>
namespace relay {
constexpr int width=510,trayW=274,visibleRows=5;
struct P{float x,y;};
using Path=std::initializer_list<P>;
struct Canvas{
    virtual bool image(const Art&,int,int,int){return false;}
    virtual void box(float,float,float,float,float,C,C=none)=0;
    virtual void clip(float,float,float,float,float)=0;
    virtual void unclip()=0;
    virtual void grad(float,float,float,float,C,C)=0;
    virtual void path(Path,C,float=0)=0;
    virtual void disk(float,float,float,C)=0;
    virtual void label(int,int,int,const W&,int,bool,C,bool=false)=0;
    virtual int textWidth(const W& text,int size,bool){return int(text.size())*size*2/3+5;}
    virtual ~Canvas()=default;
};
struct Row{W name,region;int art=0;bool current=false;W alert{};Tags tags{};};
inline bool anyTags(const std::vector<Row>& rows){
    return std::any_of(rows.begin(),rows.end(),[](const Row& r){return r.tags.any();});
}
struct Hit{
    int x,y,w,h,id;
    bool has(int a,int b)const{return a>=x&&b>=y&&a<x+w&&b<y+h;}
};
enum Action{
    noAction,prefs,minimize,closeApp,add,trayToggle,quit,openApp,back,prev,next,
    save,archive,browse,cancelWait,showArchive,shield,field,openGlyph,
    runCheck,detectToggle,markMfa,clearMark,customColor,selfTest,updateNow,updateFile,
    tagField,filterTags,switchOptions,
    themeBase=30,swatchBase=35,colorBase=50,regionBase=75,gameBase=82,chooseIcon=84,championTab,agentTab,searchField,clearSearch,
    manualMode=90,automaticMode,stayMode,quitMode,askOnce,confirmSwitch,endClient,endClientYes,
    pickBase=100,editBase=200,tileBase=300
};
struct View{
    Canvas& g;int hover=0,focus=0;
    std::vector<Hit> hits;
    explicit View(Canvas& draw,int hotID=0,int focusID=0):g(draw),hover(hotID),focus(focusID){}
    bool hit(int id,int x,int y,int w,int h,int radius=7){
        hits.push_back({x,y,w,h,id});
        if(id==focus)g.box(x-2,y-2,w+4,h+4,radius+2,none,hi);
        return id==hover;
    }
    void logo(float x,float y,float s){
        auto p=[=](float a,float b){return P{x+s*a/24,y+s*b/24};};
        g.path({p(0,10.5),p(5,4),p(16,4),p(16,0),p(24,7.3),p(16,14.4),p(16,10.5)},mint);
        g.path({p(24,13.5),p(19,20),p(8,20),p(8,24),p(0,16.7),p(8,9.6),p(8,13.5)},mix(mint,bg,17));
    }
    void gameLogo(Id game,int x,int y,int size){
        int index=(hi==0xf5f7fa?0:2)+(game==valorant?1:0);
        if(!g.image(artwork::marks[index],x,y,size))
            g.label(x,y+size/2,size,game==league?L"L":L"V",size-2,true,gameInk(game),true);
    }
    void art(int n,int x,int y,int d){
        if(n>=6){
            auto entry=portrait(unsigned(n));
            if(entry){
                g.clip(x,y,d,d,11*d/52.f);
                bool shown=g.image(*entry,x,y,d);
                g.unclip();
                if(shown)return;
            }
            n=0;
        }
        struct Palette{C top,sky,sun,distant,mid,front;};
        static const Palette themes[]={
            {0x164965,0x70f3cf,0xf5ffe3,0x378e96,0x155268,0x0a2c44},
            {0x493597,0xff9eb9,0xffe7bd,0x905daf,0x553688,0x271d52},
            {0xbc4b58,0xffce87,0xfff1c6,0xd67659,0x973f4f,0x51203c},
            {0x1b3896,0x95deff,0xf2fcff,0x5789de,0x234da0,0x14275c},
            {0x43546c,0xebf4fc,0xffffff,0x86a1af,0x425f72,0x253b4f},
            {0x37644d,0xe4f292,0xfffee3,0x80ac5a,0x32654a,0x123333}};
        const Palette& a=themes[n%6];float s=d/52.f;
        auto p=[=](float i,float j){return P{x+i*s,y+j*s};};
        g.clip(x,y,d,d,11*s);g.grad(x,y,d,d,a.top,a.sky);
        for(P q:{p(10,12),p(23,8),p(45,10),p(17,17),p(5,20),p(29,14)})g.disk(q.x,q.y,.75f*s,a.sun);
        g.disk(x+(n%2==0?35:17)*s,y+19*s,7.3f*s,a.sun);
        g.path({p(0,29),p(12,23),p(27,32),p(44,21),p(53,28),p(53,53),p(0,53)},a.distant);
        if(n%2==0){
            g.path({p(-1,37),p(16,17),p(40,40),p(53,31),p(53,54),p(-1,54)},a.mid);
            g.path({p(9,25),p(16,17),p(25,25.6),p(18,22),p(16,24),p(14,23)},a.sun);
            g.path({p(0,33),p(20,42),p(42,29),p(54,36),p(54,53),p(-1,53)},a.front);
        }else{
            g.path({p(-1,32),p(12,27),p(23,34),p(39,24),p(53,32),p(53,53),p(-1,53)},a.mid);
            g.path({p(0,34),p(18,42),p(34,37),p(53,29),p(53,53),p(-1,53)},a.front);
        }
        for(float i:{4.f,9.f,42.f,48.f}){
            float j=(i==9||i==48)?26.f:31.f;
            g.path({p(i-3,j+13),p(i,j),p(i+3,j+13)},a.front);
        }
        g.unclip();
    }
    void icon(int id,float x,float y,C c){
        auto p=[=](float a,float b){return P{x+a,y+b};};
        auto ln=[&](Path q){g.path(q,c,1.6f);};
        if(id==closeApp){ln({p(-5,-5),p(5,5)});ln({p(5,-5),p(-5,5)});}
        if(id==minimize)ln({p(-6,0),p(6,0)});
        if(id==add){ln({p(0,-5.5),p(0,5.5)});ln({p(-5.5,0),p(5.5,0)});}
        if(id==pickBase){ln({p(-7,-3.5),p(7,-3.5),p(3.5,-7)});ln({p(7,3.5),p(-7,3.5),p(-3.5,7)});}
        if(id==openGlyph){ln({p(-5,5),p(5,-5)});ln({p(-3,-5),p(5,-5),p(5,3)});}
        if(id==editBase)for(int i:{-5,0,5})g.disk(x+i,y,1.38f,c);
        if(id==prefs){
            for(int i=0;i<8;i++){float a=i*.785398f,u=std::cos(a),v=std::sin(a);
                g.path({p(6*u,6*v),p(8*u,8*v)},c,3);}
            g.disk(x,y,7.1f,c);g.disk(x,y,5.6f,bg);g.disk(x,y,3.1f,c);g.disk(x,y,1.7f,bg);
        }
        if(id==shield){
            ln({p(0,-8),p(7,-5),p(6.4,2),p(4,5.4),p(0,8),p(-4,5.4),p(-6.4,2),p(-7,-5),p(0,-8)});
            ln({p(-3,0),p(-.7,2),p(3,-2)});
        }
        if(id==back||id==prev)ln({p(3,-5),p(-2,0),p(3,5)});
        if(id==next)ln({p(-3,-5),p(2,0),p(-3,5)});
        if(id==save)ln({p(-5,0),p(-1,4),p(6,-4)});
    }
    void tool(int id,int x,int y,int glyph=0){
        bool h=hit(id,x-16,y-16,32,32);
        if(h)g.box(x-16,y-16,32,32,7,id==closeApp?0xb63249:hot);
        icon(glyph?glyph:id,x,y,h?(id==closeApp?0xffffff:hi):sub);
    }
    void btn(int id,int x,int y,int w,int h,const W& s,bool primary=false,int glyph=0){
        bool over=hit(id,x,y,w,h,8);
        C ink=primary?deep:hi;
        g.box(x,y,w,h,8,primary?(over?accentOver:accent):(over?neutralHot:neutral),primary?ring:border);
        if(glyph)icon(glyph,x+19,y+h/2,ink);
        g.label(x+(glyph?15:0),y+h/2,w-(glyph?11:0),s,14,true,ink,true);
    }
    void heading(bool settings=true){
        logo(24,16,24);g.label(58,28,65,L"Relay",19,true,hi);
        g.box(122,19,1,18,0,border);g.label(136,29,145,L"Riot Client",14,false,sub);
        if(settings)tool(prefs,395,28);
        tool(minimize,440,28);tool(closeApp,482,28);
        g.box(0,56,width,1,0,edge);
    }
    void toggle(int id,int x,int cy,bool on){
        bool over=hit(id,x-6,cy-16,50,32);
        g.box(x,cy-10,38,20,10,on?(over?accentOver:accent):(over?dim:muted),on?ring:none);
        g.disk(x+(on?28:10),cy,7,on?deep:0xffffff);
    }
    static C gameInk(Id bit){
        return bit==league?(hi==0xf5f7fa?0x96d9ff:0x135a84):(hi==0xf5f7fa?0xffa7b2:0x98203a);
    }
    W fitTag(const W& text,int space,int size,int measured){
        if(measured<=space)return text;
        // Leave the full value in the editor and filter menu.
        size_t lo=0,hi=text.size();
        auto prefix=[&](size_t n){
            if(n&&text[n-1]>=0xd800&&text[n-1]<=0xdbff)--n;
            return text.substr(0,n)+L"…";
        };
        while(lo+1<hi){
            size_t mid=(lo+hi)/2;
            if(g.textWidth(prefix(mid),size,true)<=space)lo=mid;else hi=mid;
        }
        return prefix(lo);
    }
    void tagStrip(const Tags& tags,int x,int cy,int end,bool compact){
        const int size=compact?11:12,height=compact?17:20,gap=compact?4:5;
        const int count=int(tags.custom.size())+int(bool(tags.games&league))+int(bool(tags.games&valorant));
        int left=count;
        auto badge=[&](const W& name,Id game){
            int reserve=left>1?gap+36:0;
            int room=end-x-reserve;
            if(room<38&&!game)return false;
            int measured=g.textWidth(name,size,true);
            int mark=game?(compact?12:14):0,indent=mark?mark+4:0;
            int w=std::min(room,std::min(compact?112:153,measured+12+indent));
            if(w<24)return false;
            C ink=game?gameInk(game):hi;
            g.box(x,cy-height/2,w,height,6,game?mix(bg,ink,14):neutral);
            if(mark)gameLogo(game,x+5,cy-mark/2,mark);
            g.label(x+2+indent,cy,w-4-indent,fitTag(name,w-8-indent,size,measured),size,true,ink,true);
            x+=w+gap;--left;return true;
        };
        if(tags.games&league)badge(compact?L"LoL":L"League",league);
        if(tags.games&valorant)badge(compact?L"VAL":L"VALORANT",valorant);
        for(const auto& name:tags.custom)if(!badge(name,0))break;
        if(left&&x+34<=end){
            g.box(x,cy-height/2,34,height,6,neutral);
            g.label(x,cy,34,L"+"+std::to_wstring(left),size,true,sub,true);
        }
    }
    static int homeH(int count){return 194+std::min(count,visibleRows)*92;}
    void home(const std::vector<Row>& rows,int offset,bool trayOn,const W& filter={}){
        int h=homeH(int(rows.size()));heading();
        g.label(24,98,160,L"Accounts",25,true,hi);
        btn(add,350,80,136,36,L"Add account",true,add);
        if(anyTags(rows)){
            bool active=!filter.empty(),over=hit(filterTags,196,80,143,36);
            C ink=active?mint:hi;
            g.box(196,80,143,36,8,active?selected:(over?neutralHot:neutral),active?mint:border);
            if(Id game=gameBit(filter))gameLogo(game,208,90,16);
            else g.path({{210,93},{222,93},{217,99},{217,103},{215,105},{215,99},{210,93}},ink,1.5f);
            W caption=active?(filter==gameNames[0]?L"League":filter):L"Filter tags";
            g.label(228,98,87,fitTag(caption,85,13,g.textWidth(caption,13,true)),13,true,ink,true);
            g.path({{318,96},{322,100},{326,96}},ink,1.5f);
        }
        if(rows.size()>visibleRows){
            tool(prev,207,h-28);tool(next,298,h-28);
            g.label(224,h-28,57,std::to_wstring(offset/visibleRows+1)+L" / "+std::to_wstring((rows.size()+visibleRows-1)/visibleRows),13,false,sub,true);
        }
        for(int i=offset;i<std::min(int(rows.size()),offset+visibleRows);++i){
            const Row& r=rows[i];int y=135+92*(i-offset);bool on=r.current;
            bool over=hit(pickBase+i,24,y,412,82,13);
            g.box(24,y,462,82,13,on?(over?selectedHot:selected):(over?hot:panel),on?selBorder:edge);
            bool tagged=r.tags.any();
            int info=y+(tagged?39:54),action=y+(tagged?29:41);
            art(r.art,40,y+15,52);g.label(108,y+(tagged?18:29),189,r.name,17,true,hi);
            g.label(108,info,90,r.region,13,false,sub);
            if(on||!r.alert.empty()){
                int pos=108+int(r.region.size())*9+16;C mark=r.alert.empty()?mint:warning;
                g.disk(pos,info,3.1f,mark);g.label(pos+10,info,128,r.alert.empty()?L"Selected":r.alert,13,false,mark);
            }
            int bx=306;
            g.box(bx,action-18,124,36,8,on?(over?accentBtnHot:accentBtn):(over?neutralHot:neutral),on?selBorder:border);
            C ink=on?mint:hi;g.label(bx+3,action,94,on?L"Open Riot":L"Switch",14,true,ink,true);
            icon(on?openGlyph:pickBase,bx+103,action,ink);
            tool(editBase+i,458,action,editBase);
            if(tagged)tagStrip(r.tags,108,y+62,470,false);
        }
        rule(h-56);icon(shield,33,h-28,sub);g.label(50,h-28,165,L"Local profiles",13,false,sub);
        g.label(353,h-28,94,L"Close to tray",13,false,sub);toggle(trayToggle,447,h-28,trayOn);
    }
    static int popupH(const std::vector<Row>& rows){
        return 118+std::min(int(rows.size()),visibleRows)*(anyTags(rows)?62:44);
    }
    void popup(const std::vector<Row>& rows,int offset){
        int h=popupH(rows),step=anyTags(rows)?62:44;logo(17,17,19);g.label(46,26,130,L"Quick switch",15,true,hi);
        if(rows.size()>visibleRows){tool(prev,211,26);tool(next,246,26);}
        g.box(16,51,trayW-32,1,0,edge);
        for(int i=offset;i<std::min(int(rows.size()),offset+visibleRows);i++){
            auto& r=rows[i];int y=59+(i-offset)*step;
            bool over=hit(pickBase+i,8,y,trayW-16,step-2);
            if(over||r.current)g.box(8,y,trayW-16,step-2,7,over?hot:selected);
            int mid=y+step/2-1,info=r.tags.any()?y+18:mid;
            art(r.art,18,mid-13,26);g.label(55,info,115,r.name,14,true,hi);
            g.label(176,info,49,r.region,12,false,sub,true);
            if(r.alert.empty())icon(r.current?save:pickBase,242,info,r.current?mint:sub);
            else{g.disk(242,info,9,warning);g.label(233,info,18,L"!",13,true,inkOn(warning),true);}
            if(r.tags.any())tagStrip(r.tags,55,y+41,254,true);
        }
        g.box(16,h-49,trayW-32,1,0,edge);
        bool a=hit(openApp,10,h-42,135,34);
        g.label(18,h-25,127,L"Open Relay",14,true,a?mint:hi);
        bool b=hit(quit,191,h-42,72,34);g.label(214,h-25,56,L"Quit",14,false,b?hi:sub,true);
    }
    void title(const W& s,bool canBack=true,bool gear=false){
        heading(gear);if(canBack)tool(back,34,94);
        g.label(canBack?62:24,94,405,s,24,true,hi);
    }
    void rule(int y){g.box(24,y,462,1,0,edge);}
    void option(int id,int x,int y,int w,const W& s,bool chosen){
        bool over=hit(id,x,y,w,36,8);
        g.box(x,y,w,36,8,chosen?selected:(over?hot:panel),chosen?mint:border);
        g.label(x,y+18,w,s,14,true,chosen?mint:hi,true);
    }
    void settings(const Catalog& c,const W& path,int count,bool checking,const W& ver){
        title(L"Settings");g.label(24,139,300,L"Appearance",16,true,hi);
        for(int i=0;i<3;i++)option(themeBase+i,24+157*i,160,148,i==0?L"Dark":i==1?L"Light":L"OLED Black",c.theme==Id(i));
        g.label(24,223,200,L"Accent color",14,false,sub);
        for(int i=0;i<8;i++){
            int x=40+i*42;
            bool over=hit(swatchBase+i,x-17,235,34,36,17);
            if(over||c.accent==swatches[i])g.disk(x,253,16,over?sub:hi);
            g.disk(x,253,14,bg);g.disk(x,253,12,swatches[i]);
            if(c.accent==swatches[i])icon(save,x,253,inkOn(swatches[i]));
        }
        btn(customColor,365,235,121,36,L"Custom");g.disk(380,253,6,accent);
        rule(285);g.label(24,314,310,L"Check for sign-in prompts",15,true,hi);
        toggle(detectToggle,447,314,c.detect);
        g.label(24,338,464,L"Briefly check Riot’s visible window after each launch.",13,false,sub);
        btn(switchOptions,24,352,462,37,L"Switching options");
        icon(next,460,370,sub);
        rule(399);g.label(24,425,310,L"Riot Client location",15,true,hi);
        g.label(24,449,338,path.empty()?L"Choose RiotClientServices.exe":path,13,false,sub);
        btn(browse,380,414,106,37,L"Browse");rule(475);
        g.label(24,503,155,L"Relay "+ver,15,true,hi);
        btn(updateNow,193,486,187,36,checking?L"Cancel check":L"Check for updates");
        btn(updateFile,389,486,97,36,L"From file");
        g.label(24,541,465,checking?L"Waiting for a signed package in Downloads…":L"Updates open your private GitHub repo in your browser.",13,false,sub);
        rule(565);
        btn(showArchive,24,583,151,37,L"Archived ("+std::to_wstring(count)+L")");
        btn(selfTest,186,583,137,37,L"Check setup");btn(back,364,583,122,37,L"Done",true);
    }
    static constexpr int optionsHeight=615;
    void switching(const SwitchPrefs& p,bool tray){
        title(L"Switching options");
        auto choice=[&](int id,int y,const W& name,const W& detail,bool on){
            bool over=hit(id,24,y,462,69,10);
            g.box(24,y,462,69,10,on?selected:(over?hot:panel),on?selBorder:edge);
            g.disk(48,y+34,9,on?mint:sub);g.disk(48,y+34,7,on?selected:(over?hot:panel));
            if(on)g.disk(48,y+34,4,mint);
            g.label(68,y+22,402,name,15,true,on?mint:hi);
            g.label(68,y+46,404,detail,13,false,sub);
        };
        g.label(24,139,460,L"Before switching accounts",16,true,hi);
        choice(manualMode,160,L"Wait for me",L"Exit Riot yourself when you’re ready.",!p.autoClose);
        choice(automaticMode,237,L"Ask Riot to exit",L"After a game closes, confirm before Relay acts.",p.autoClose);
        g.label(24,327,464,L"If Riot stays open, you can confirm a manual stop.",13,false,sub);
        rule(351);
        g.label(24,379,460,L"After a successful switch",16,true,hi);
        choice(stayMode,400,tray?L"Stay in tray":L"Keep Relay open",
               tray?L"Keep quick switching and release cached icons.":L"Enable Close to tray on the accounts screen to hide.",!p.quitAfter);
        choice(quitMode,477,L"Quit Relay",L"Exit completely. No tray icon or sign-in checks.",p.quitAfter);
        g.label(24,577,300,L"Applies to saved accounts only.",13,false,sub);
        btn(back,364,559,122,36,L"Done",true);
    }
    static int formH(bool editing){return editing?652:608;}
    static int formTop(bool editing){return editing?128:192;}
    static int inputTop(bool editing,bool tags){return formTop(editing)+(tags?232:14);}
    void form(const Account& a,bool first,bool active,bool checking,const W& detail,int fieldFocus){
        bool editing=a.id!=0;title(editing?L"Edit account":first?L"Your first account":L"Add account",!first,first);
        if(!editing){
            g.label(24,131,462,first?L"Name the Riot profile already on this PC.":L"Relay will open Riot with a fresh local profile.",15,false,hi);
            g.label(24,154,462,L"Sign in inside Riot and select “Stay signed in”.",14,false,sub);
        }
        int y=formTop(editing);
        g.label(24,y,460,L"Nickname",14,true,hi);
        g.box(24,inputTop(editing,false),462,38,8,panel,fieldFocus==field?mint:border);
        g.label(24,y+74,462,L"Region label",14,true,hi);
        for(int i=0;i<5;i++)option(regionBase+i,24+i*94,y+88,86,regions[i],unsigned(i)==a.region);
        g.label(24,y+146,84,L"Games",14,true,hi);
        g.label(88,y+146,390,L"Optional   ·   Choose either or both",13,false,sub);
        for(int i=0;i<2;++i){
            int x=24+235*i;Id bit=1u<<i;bool on=(a.tags.games&bit)!=0;
            bool over=hit(gameBase+i,x,y+160,227,36,8);
            C ink=gameInk(bit);
            g.box(x,y+160,227,36,8,on?mix(bg,ink,over?19:12):(over?hot:panel),on?ink:border);
            g.box(x+13,y+170,16,16,4,on?ink:none,on?none:sub);
            if(on)icon(save,x+21,y+178,inkOn(ink));
            gameLogo(bit,x+(i?59:40),y+169,18);
            g.label(x+(i?82:62),y+178,i?137:161,gameNames[i],14,true,on?ink:hi,false);
        }
        g.label(24,y+218,118,L"Custom tags",14,true,hi);
        g.label(142,y+218,344,L"Separate with commas   ·   Up to 8",13,false,sub);
        g.box(24,inputTop(editing,true),462,38,8,panel,fieldFocus==tagField?mint:border);
        bool overIcon=hit(chooseIcon,24,y+278,462,54);
        art(a.iconId,24,y+282,46);
        g.label(84,y+294,220,L"Account icon",13,false,sub);
        g.label(84,y+315,235,iconTitle(a.iconId),15,true,hi);
        g.box(336,y+286,150,38,8,overIcon?neutralHot:neutral,border);
        g.label(336,y+305,150,L"Choose icon",14,true,hi,true);
        rule(y+342);
        if(editing){
            g.label(24,y+364,440,L"Sign-in & verification",15,true,hi);
            g.label(24,y+387,462,detail,13,false,sub);
            if(active)btn(runCheck,24,y+407,126,35,checking?L"Checking…":L"Check now");
            btn(markMfa,active?161:24,y+407,181,35,L"Verified 2FA today");
            btn(clearMark,active?353:216,y+407,133,35,L"Clear alert");rule(y+455);
            if(!active)btn(archive,24,y+470,114,38,L"Archive");
            btn(back,247,y+470,98,38,L"Cancel");btn(save,356,y+470,130,38,L"Save",true);
        }else{
            if(!first)btn(back,24,y+360,108,36,L"Cancel");
            else g.label(24,y+378,230,L"No passwords needed here.",13,false,sub);
            btn(save,308,y+360,178,36,first?L"Save & open Riot":L"Add & open Riot",true);
        }
    }
    static constexpr int galleryHeight=652,queryX=119,queryY=179,queryW=320;
    void gallery(const Gallery& data,Id chosen,bool typing){
        title(L"Choose icon");
        bool champions=data.game==league;
        int count=int(data.results.size());
        W summary=std::to_wstring(count)+(champions?(count==1?L" champion":L" champions"):(count==1?L" agent":L" agents"));
        g.label(336,95,150,summary,14,false,sub,true);
        for(int i=0;i<2;i++){
            int x=24+235*i;Id group=i+1;
            bool on=data.game==group,over=hit(championTab+i,x,121,227,38,8);
            g.box(x,121,227,38,8,on?selected:(over?hot:panel),on?mint:border);
            gameLogo(group,x+19,131,18);
            g.label(x+40,140,178,i?L"VALORANT agents":L"League champions",14,true,on?hi:sub,true);
        }
        g.box(24,170,462,38,8,panel,typing?mint:border);
        g.disk(43,187,6.5f,sub);g.disk(43,187,4.7f,panel);
        g.path({{47,191},{52,196}},sub,1.9f);
        g.label(56,189,55,L"Search",13,false,sub);
        g.box(109,180,1,18,0,border);
        hit(searchField,25,171,419,36,8);
        if(!data.current().query.empty())tool(clearSearch,464,189,closeApp);
        if(!count){
            g.label(24,343,462,champions?L"No matching champions":L"No matching agents",19,true,hi,true);
            g.label(24,373,462,L"Try a shorter name or clear the search.",14,false,sub,true);
        }
        for(int i=0;i<Gallery::pageSize;i++){
            auto* result=data.slot(i);if(!result)break;
            int x=24+118*(i%4),y=219+82*(i/4);
            bool over=hit(tileBase+i,x,y,108,78,9),on=chosen==result->id;
            g.box(x,y,108,78,9,on?selected:(over?hot:panel),on?mint:(over?sub:edge));
            art(result->id,x+28,y+4,52);
            W name=result->name;int size=g.textWidth(name,12,true)>104?11:12;
            g.label(x+1,y+66,106,fitTag(name,104,size,g.textWidth(name,size,true)),size,true,on?mint:hi,true);
            if(on){g.disk(x+93,y+14,9,accent);icon(save,x+93,y+14,deep);}
        }
        if(data.pages()>1){
            tool(prev,187,566);tool(next,323,566);
            g.label(205,566,100,std::to_wstring(data.page()+1)+L" / "+std::to_wstring(data.pages()),14,true,hi,true);
        }else if(count)g.label(24,566,462,L"Pick a portrait or press Enter in search.",13,false,sub,true);
        rule(591);
        g.label(24,620,96,L"Originals",14,true,sub);
        for(int i=0;i<6;i++){
            int x=129+i*61;
            bool over=hit(colorBase+i,x-4,598,44,44,10),active=Id(i)==chosen;
            if(over||active)g.box(x-4,598,44,44,10,bg,active?mint:sub);
            art(i,x,602,36);
        }
    }
    void waiting(const Account& dest,ExitStatus status=ExitStatus::manual,bool canAsk=false,
                 const GamePause& pause={}){
        heading(false);art(dest.iconId,229,86,52);
        if(pause.confirming||pause.game!=GameOpen::none){
            const wchar_t* title=L"Game is still open";
            switch(pause.game){
                case GameOpen::leagueGame:title=L"League of Legends is open";break;
                case GameOpen::leagueLobby:title=L"League Client is open";break;
                case GameOpen::val:title=L"VALORANT is open";break;
                case GameOpen::both:title=L"League and VALORANT are open";break;
                default:break;
            }
            bool add=!dest.id;
            if(pause.confirming)title=add?L"Still want to add this account?":L"Still want to switch?";
            g.label(24,170,462,title,23,true,hi,true);
            g.label(24,204,462,dest.name+L"   /   "+regions[dest.region],16,true,mint,true);
            if(pause.confirming){
                g.label(24,246,462,L"The game is closed. Your current profile is unchanged.",14,false,sub,true);
                const wchar_t* info=status==ExitStatus::manual?
                    L"If Riot is still open, exit it after confirming.":
                    L"Relay will check for games again before continuing.";
                g.label(24,273,462,info,14,false,sub,true);
                btn(cancelWait,63,335,180,38,L"Cancel");
                btn(confirmSwitch,255,335,192,38,add?L"Continue setup":L"Yes, switch",true);
            }else{
                g.label(24,246,462,L"Finish playing and close the game and its lobby.",14,false,sub,true);
                g.label(24,273,462,L"Relay will ask you to confirm before continuing.",14,false,hi,true);
                btn(cancelWait,169,335,172,38,L"Cancel switch");
            }
            return;
        }
        const wchar_t* title=L"Waiting for Riot to exit";
        const wchar_t* top=L"Finish your game. Right-click Riot’s tray icon and";
        const wchar_t* bottom=L"choose Exit. Stay signed in to keep this profile.";
        if(status==ExitStatus::preparing){
            title=L"Checking the Riot Client";
            top=L"Relay will ask the client to exit if it’s safe.";
            bottom=L"Your game will stay open.";
        }else if(status==ExitStatus::blocked){
            title=L"Waiting for a game or update";
            top=L"A game or an update may still be active.";
            bottom=L"Relay will wait before asking Riot to exit.";
        }else if(status==ExitStatus::requested){
            title=L"Asked Riot to exit";
            top=L"Waiting for Riot to finish closing, even in the tray.";
            bottom=L"Cancel stops the switch. Riot may still close.";
        }else if(status==ExitStatus::fallback){
            title=L"Riot is still running";
            top=L"Right-click Riot’s tray icon and choose Exit.";
            bottom=L"Or choose End Riot Client to review a forced stop.";
        }else if(status==ExitStatus::confirmEnd){
            title=L"End Riot Client?";
            top=L"This will force the Riot Client to stop.";
            bottom=L"Downloads may stop and unsaved changes may be lost.";
        }else if(status==ExitStatus::ending){
            title=L"Waiting for Riot to stop";
            top=L"Windows is closing the verified client processes.";
            bottom=L"Your profile stays in place until they exit.";
        }else if(status==ExitStatus::unverified){
            title=L"Couldn’t verify the client";
            top=L"Riot changed or Windows couldn’t verify it.";
            bottom=L"Right-click Riot’s tray icon and choose Exit.";
        }else if(status==ExitStatus::denied){
            title=L"Windows couldn’t stop Riot";
            top=L"Relay won’t try to end it again on its own.";
            bottom=L"Right-click Riot’s tray icon and choose Exit.";
        }else if(status==ExitStatus::helpers){
            title=L"Waiting for Riot to finish";
            top=L"A Riot background process is still running.";
            bottom=L"If Riot’s tray icon is visible, choose Exit.";
        }
        g.label(24,170,462,title,23,true,hi,true);
        g.label(24,204,462,dest.name+L"   /   "+regions[dest.region],16,true,mint,true);
        g.label(24,249,462,top,14,false,sub,true);
        bool confirm=canAsk&&status==ExitStatus::confirmEnd;
        g.label(24,270,462,bottom,14,confirm,confirm?warning:sub,true);
        if(confirm){
            g.label(24,302,462,L"Relay will check for games again first.",14,false,hi,true);
            // The second action is on the opposite side, so a double-click
            // on the first prompt cannot confirm an abrupt termination.
            btn(endClientYes,65,335,172,38,L"Yes, end client");
            btn(cancelWait,247,335,198,38,L"Cancel switch",true);
            return;
        }
        g.label(24,302,462,L"Relay will switch and reopen the client for you.",14,false,hi,true);
        if(canAsk&&status==ExitStatus::fallback){
            btn(cancelWait,65,335,172,38,L"Cancel switch");
            btn(endClient,247,335,198,38,L"End Riot Client…");
            return;
        }
        bool offer=canAsk&&status==ExitStatus::manual;
        btn(cancelWait,offer?65:169,335,172,38,L"Cancel switch");
        if(offer)btn(askOnce,247,335,198,38,L"Ask Riot to exit",true);
    }
    void archived(const std::vector<Row>& rows,int offset){
        title(L"Archived accounts");
        g.label(24,134,462,L"Restoring an account adds it back without opening Riot.",14,false,sub);
        if(rows.empty())g.label(24,207,462,L"No archived accounts.",16,true,sub,true);
        for(int i=offset;i<std::min(int(rows.size()),offset+visibleRows);++i){
            auto& a=rows[i];int y=162+(i-offset)*63;
            g.box(24,y,462,54,10,panel,edge);
            art(a.art,36,y+9,36);g.label(86,y+27,196,a.name,15,true,hi);
            g.label(291,y+27,65,a.region,13,false,sub,true);btn(editBase+i,367,y+10,108,34,L"Restore");
        }
        if(rows.size()>visibleRows){tool(prev,38,507);tool(next,90,507);}
        btn(back,374,490,112,36,L"Done",true);
    }
};
}
