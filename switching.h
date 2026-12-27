#pragma once
#include "profiles.h"

namespace relay {
// Independent preferences keep the profile catalog byte-compatible with 1.2.0.
// Only user-initiated switches between two existing profiles use these options.
struct SwitchPrefs {
    bool autoClose=false,quitAfter=false;
    Bytes encode()const{
        Bytes b={'R','S','W','1',static_cast<unsigned char>(autoClose),static_cast<unsigned char>(quitAfter),0,0};
        auto check=crc(b,b.size());
        for(int i=0;i<4;++i)b.push_back((check>>(8*i))&255);
        return b;
    }
    static bool read(const Bytes& b,SwitchPrefs& out){
        if(b.size()!=12||b[4]>1||b[5]>1)return false;
        SwitchPrefs next{b[4]!=0,b[5]!=0};
        if(next.encode()!=b)return false;
        out=next;return true;
    }
};
inline bool switchingProfile(Id current,Id target){
    return current&&target&&current!=target;
}
enum class AfterLaunch { normal,hide,quit };
inline AfterLaunch afterLaunch(const SwitchPrefs& pref,bool isSwitch,bool tray,bool waited,bool started){
    if(!started)return AfterLaunch::normal;
    if(isSwitch&&pref.quitAfter)return AfterLaunch::quit;
    return tray&&(isSwitch||waited)?AfterLaunch::hide:AfterLaunch::normal;
}

// Distinguish the client from games, lobbies, patchers and unknown Riot helpers.
// Only a client process from this short allowlist can own a close target.
enum class RiotRole { unrelated,client,helper,blocker };
inline RiotRole roleOf(const W& name){
    if(!riotProcess(name))return RiotRole::unrelated;
    for(auto s:{L"RiotClientServices.exe",L"RiotClientUx.exe",L"Riot Client.exe"})
        if(sameName(s,name))return RiotRole::client;
    for(auto s:{L"RiotClientUxRender.exe",L"RiotClientCrashHandler.exe",L"RiotCrashHandler.exe"})
        if(sameName(s,name))return RiotRole::helper;
    return RiotRole::blocker;
}
enum class GameOpen { none,leagueGame,leagueLobby,val,both,other };
inline GameOpen identifyGame(const W& name){
    W key=name;for(auto& c:key)c=wchar_t(towlower(c));
    if(key.rfind(L"league of legends",0)==0)return GameOpen::leagueGame;
    if(key.rfind(L"leagueclient",0)==0)return GameOpen::leagueLobby;
    if(key.rfind(L"valorant",0)==0)return GameOpen::val;
    if(key.rfind(L"riot",0)!=0&&riotProcess(key))return GameOpen::other;
    return GameOpen::none;
}
inline GameOpen combineGames(GameOpen a,GameOpen b){
    if(a==GameOpen::none||a==GameOpen::other)return b==GameOpen::none?a:b;
    if(b==GameOpen::none||b==GameOpen::other||a==b)return a;
    if(a==GameOpen::both||b==GameOpen::both||a==GameOpen::val||b==GameOpen::val)
        return GameOpen::both;
    return GameOpen::leagueGame;
}
// A detected game latches a confirmation requirement for this request.
// Require two observations without a game, including when Riot also closed.
// A new game after approval arms the latch again.
struct GamePause {
    GameOpen game=GameOpen::none;
    unsigned clear=0;
    bool confirming=false;
    bool observe(GameOpen now){
        if(confirming)return true;
        if(now!=GameOpen::none){game=now;clear=0;return true;}
        if(game==GameOpen::none)return false;
        if(++clear>=2)confirming=true;
        return true;
    }
    bool approve(){
        if(!confirming)return false;
        *this={};return true;
    }
};
struct RunningRiot {
    GameOpen game=GameOpen::none;
    std::vector<Id> clients;
    bool blocked=false,busy=false;
    void add(const W& name,Id pid){
        auto role=roleOf(name);
        if(role==RiotRole::unrelated)return;
        busy=true;
        if(role==RiotRole::client)clients.push_back(pid);
        if(role==RiotRole::blocker){
            blocked=true;game=combineGames(game,identifyGame(name));
        }
    }
    bool has(Id pid)const{
        return pid&&std::find(clients.begin(),clients.end(),pid)!=clients.end();
    }
    bool canRequest()const{return busy&&!blocked&&!clients.empty();}
};
// A PID alone may be recycled. A later manual action must refer to the
// very same processes as the ordinary shutdown attempt.
struct ClientStamp {
    Id pid=0;
    Time born=0;
    bool operator==(const ClientStamp& b)const{return pid==b.pid&&born==b.born;}
};
using Stamps=std::vector<ClientStamp>;
inline bool includes(const Stamps& known,const ClientStamp& next){
    return next.pid&&next.born&&std::find(known.begin(),known.end(),next)!=known.end();
}
inline bool covered(const Stamps& known,const RunningRiot& r){
    if(!r.canRequest())return false;
    for(Id pid:r.clients)
        if(!pid||std::none_of(known.begin(),known.end(),[&](const ClientStamp& s){return s.pid==pid&&s.born;}))
            return false;
    return true;
}

enum class ExitStatus { manual,preparing,blocked,requested,fallback,confirmEnd,ending,unverified,denied,helpers };
enum class CloseResult { pending,sent,noWindow,blocked,unsafe };
struct ExitPlan {
    ExitStatus status=ExitStatus::manual;
    unsigned ready=0,probes=0;
    Time sentAt=0;
    bool attempted=false;
    void begin(bool automatic){
        *this={};
        if(automatic)status=ExitStatus::preparing;
    }
    // Ordinary requests and confirmed process termination are separate.
    // A timer never authorizes termination. Two quiet scans are required
    // before asking for a graceful exit, even after a game pause.
    bool due(const RunningRiot& r,Time ms){
        if(status==ExitStatus::manual||status==ExitStatus::unverified||
           status==ExitStatus::denied||status==ExitStatus::confirmEnd)return false;
        if(!r.busy){ready=0;return false;}
        if(status==ExitStatus::ending){
            if(ms-sentAt>=6000)status=ExitStatus::denied;
            return false;
        }
        if(r.blocked){ready=0;status=ExitStatus::blocked;return false;}
        if(r.clients.empty()){
            ready=0;
            if(++probes>=6||status==ExitStatus::fallback)status=ExitStatus::helpers;
            return false;
        }
        probes=0;
        if(attempted){
            if(status==ExitStatus::fallback||++ready<2)return false;
            status=ms-sentAt>=5600?ExitStatus::fallback:ExitStatus::requested;
            return false;
        }
        status=ExitStatus::preparing;
        return ++ready>=2;
    }
    void record(CloseResult result,Time ms){
        if(attempted||status==ExitStatus::manual||result==CloseResult::pending)return;
        if(result==CloseResult::blocked){ready=0;status=ExitStatus::blocked;return;}
        if(result==CloseResult::unsafe){status=ExitStatus::unverified;return;}
        // Even if the OS could not find a window, the verified process
        // identities are retained. The user may choose the explicit fallback.
        attempted=true;sentAt=ms;
        status=result==CloseResult::sent?ExitStatus::requested:ExitStatus::fallback;
    }
    bool confirmEnding(){
        if(status!=ExitStatus::fallback||!attempted)return false;
        status=ExitStatus::confirmEnd;return true;
    }
    bool authorizeOnce(Time ms){
        if(status!=ExitStatus::confirmEnd||!attempted)return false;
        status=ExitStatus::ending;sentAt=ms;return true;
    }
    void interrupt(){
        ready=0;
        if(status==ExitStatus::confirmEnd||status==ExitStatus::fallback)status=ExitStatus::blocked;
    }
};
}
