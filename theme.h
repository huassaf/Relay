#pragma once
#include "profiles.h"
#include <cmath>
namespace relay {
using C=unsigned;
inline C mix(C a,C b,unsigned pct){
    C v=0;
    for(int shift:{0,8,16})v|=((((a>>shift)&255)*(100-pct)+((b>>shift)&255)*pct)/100)<<shift;
    return v;
}
inline double luminance(C c){
    auto linear=[](unsigned byte){double x=byte/255.;return x<=0.04045?x/12.92:std::pow((x+.055)/1.055,2.4);};
    return .2126*linear(c>>16)+.7152*linear((c>>8)&255)+.0722*linear(c&255);
}
inline double ratio(C a,C b){
    double x=luminance(a),y=luminance(b);
    return (std::max(x,y)+.05)/(std::min(x,y)+.05);
}
inline C inkOn(C c){return luminance(c)>.1791288?0x000000:0xffffff;}
constexpr C none=0x1000000;
constexpr C swatches[]={defaultAccent,0x59baff,0x9183ff,0xd891ff,0xff779b,0xff735e,0xffba56,0xb2e55a};
inline C bg,edge,hi,sub,mint,deep,panel,hot,dim,selected,selectedHot,selBorder,
    border,neutral,neutralHot,accent,accentOver,muted,accentBtn,accentBtnHot,warning,ring;
inline void setTheme(unsigned mode,C color){
    bool light=mode==1,black=mode==2;
    bg=light?0xf5f7fb:black?0:0x101317;
    hi=light?0x161c25:0xf5f7fa;
    sub=light?0x525f72:0xa2aab7;
    edge=light?0xd9dfe8:black?0x262626:0x292e36;
    panel=light?0xffffff:black?0x080808:0x191e25;
    hot=light?0xedf1f7:black?0x151515:0x222933;
    border=light?0xced7e2:black?0x353535:0x363e49;
    neutral=light?0xf1f4f9:black?0x161616:0x262d36;
    neutralHot=light?0xe0e7f0:black?0x242424:0x34414c;
    dim=light?0x637288:0x8993a3;
    muted=light?0x9aa5b3:0x424b58;
    warning=light?0x92450d:0xffc578;
    accent=color; deep=inkOn(color);
    accentOver=mix(color,deep?0:0xffffff,14);
    ring=ratio(accent,bg)<1.6?muted:none;
    C pole=light?0:0xffffff;
    mint=color;
    for(unsigned pc=0;pc<=100;pc+=4){
        mint=mix(color,pole,pc);
        selected=mix(bg,mint,light?7:10);
        selectedHot=mix(bg,mint,light?10:13);
        accentBtn=mix(bg,mint,light?12:16);
        accentBtnHot=mix(bg,mint,light?15:20);
        if(ratio(mint,accentBtnHot)>=4.5&&ratio(mint,panel)>=4.5)break;
    }
    selBorder=mix(bg,mint,40);
}
inline W statusText(Notice s){
    switch(s){
        case Notice::signIn:return L"Sign-in prompt";
        case Notice::verify:return L"Check 2FA";
        case Notice::soon:return L"2FA due soon";
        case Notice::due:return L"2FA may be due";
        case Notice::invalid:return L"Check folder";
        default:return {};
    }
}
}
