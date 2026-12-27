#pragma once
#include "windows_store.h"
namespace relay {
// Exercise the same platform adapter in a fresh, private directory. There
// is no launch call here and no path into the actual Riot folder.
struct Probe:WindowsStore {
    Result quiet()override{return Result::ok;}
};
inline bool diskTest(const W& base){
    if(base.empty()||base.size()>168||directory(base).kind!=Kind::directory)return false;
    W sandbox=base+L"\\Relay-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    if(!CreateDirectoryW(sandbox.c_str(),nullptr))return false;
    Probe p;
    bool okay=false;
    if(p.setup(sandbox)){
        Engine e(p);Account a;a.name=L"North";Id n=0;
        bool first=p.read(e.c)&&e.addAccount(a,n)==Result::ok&&n==1;
        a.name=L"West";
        if(first&&e.addAccount(a,n)==Result::ok&&n==2&&e.select(2)==Result::ok&&
              e.select(1)==Result::ok&&e.healthy(1)&&e.healthy(2)){
            Catalog journal=e.c;journal.pending=2;
            if(e.write(journal)==Result::ok&&e.rename(0,1,journal.get(1)->key)==Result::ok){
                Engine restart(p);
                okay=p.read(restart.c)&&restart.recover()==Result::ok&&restart.c.current==1&&
                    !restart.c.pending&&restart.healthy(1)&&restart.healthy(2);
            }
        }
        p.lock.reset();
        if(p.safeBase()){
            for(Id i:{0u,1u,2u})RemoveDirectoryW(p.path(i).c_str());
            DeleteFileW(p.db.c_str());DeleteFileW((p.storage+L"\\instance.lock").c_str());
            RemoveDirectoryW(p.profiles.c_str());RemoveDirectoryW(p.storage.c_str());
            RemoveDirectoryW(p.clientParent.c_str());
        }
    }
    RemoveDirectoryW(sandbox.c_str());return okay;
}
}
