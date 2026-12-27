#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>
#include "switching.h"

namespace relay {
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE initial=INVALID_HANDLE_VALUE):h(initial){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    explicit operator bool()const{return h&&h!=INVALID_HANDLE_VALUE;}
    void reset(){if(*this)CloseHandle(h);h=INVALID_HANDLE_VALUE;}
    ~Handle(){reset();}
};
inline Info directory(const W& path){
    Handle f(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!f){
        DWORD err=GetLastError();
        if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)return {};
        return {Kind::unsafe,{}};
    }
    BY_HANDLE_FILE_INFORMATION a{};
    if(!GetFileInformationByHandle(f.h,&a)||!(a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
         ||(a.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return {Kind::unsafe,{}};
    Key k{a.dwVolumeSerialNumber,(uint64_t(a.nFileIndexHigh)<<32)|a.nFileIndexLow};
    return {k.file?Kind::directory:Kind::unsafe,k};
}
inline bool ensureFolder(const W& p){
    auto a=directory(p);
    if(a.absent()){
        if(!CreateDirectoryW(p.c_str(),nullptr))return false;
        a=directory(p);
    }
    return a.kind==Kind::directory;
}
inline W localData(){
    PWSTR p=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p)))return {};
    W result(p);CoTaskMemFree(p);return result;
}
inline bool fileExists(const W& p){
    auto a=GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline Result checkRunning(RunningRiot* report=nullptr){
    if(report)*report={};
    Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    if(!snap)return Result::scanError;
    PROCESSENTRY32W item{};item.dwSize=sizeof(item);
    if(!Process32FirstW(snap.h,&item))return Result::scanError;
    do{
        if(report)report->add(item.szExeFile,Id(item.th32ProcessID));
        else if(riotProcess(item.szExeFile))return Result::busy;
    }while(Process32NextW(snap.h,&item));
    if(GetLastError()!=ERROR_NO_MORE_FILES)return Result::scanError;
    return report&&report->busy?Result::busy:Result::ok;
}
struct WindowsStore:Store {
    W root,storage,profiles,clientParent,client,db;
    Key rootKey{},storageKey{},profilesKey{};
    Handle lock;
    bool setup(W base){
        if(base.empty()||base.size()>195||base.size()<3||base[1]!=L':'||base[2]!=L'\\')return false;
        if(GetDriveTypeW(base.substr(0,3).c_str())!=DRIVE_FIXED)return false;
        root=base;storage=root+L"\\RelaySwitcher";profiles=storage+L"\\Profiles";
        clientParent=root+L"\\Riot Games";client=clientParent+L"\\Riot Client";
        db=storage+L"\\accounts.rly";
        auto a=directory(root);if(a.kind!=Kind::directory)return false;rootKey=a.key;
        if(!ensureFolder(storage)||!ensureFolder(profiles))return false;
        storageKey=directory(storage).key;profilesKey=directory(profiles).key;
        if(!safeBase())return false;
        lock.h=CreateFileW((storage+L"\\instance.lock").c_str(),GENERIC_READ|GENERIC_WRITE,
            0,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        return bool(lock);
    }
    bool safeBase()const{
        return directory(root).is(rootKey)&&directory(storage).is(storageKey)
            &&directory(profiles).is(profilesKey)&&rootKey.volume==storageKey.volume
            &&storageKey.volume==profilesKey.volume;
    }
    W path(Id n)const{return n?profiles+L"\\slot-"+std::to_wstring(n):client;}
    Info inspect(Id n) override{
        if(!safeBase())return {Kind::unsafe,{}};
        if(!n){
            auto a=directory(clientParent);
            if(a.absent())return {};
            if(a.kind!=Kind::directory||a.key.volume!=rootKey.volume)return {Kind::unsafe,{}};
        }
        auto a=directory(path(n));
        if(a.kind==Kind::directory&&a.key.volume!=rootKey.volume)return {Kind::unsafe,{}};
        return a;
    }
    Result quiet()override{return checkRunning();}
    bool create(Id n)override{
        if(!safeBase()||(!n&&!ensureFolder(clientParent)))return false;
        return inspect(n).absent()&&CreateDirectoryW(path(n).c_str(),nullptr);
    }
    bool move(Id a,Id b,Key k)override{
        if(!inspect(a).is(k)||!inspect(b).absent())return false;
        // No REPLACE_EXISTING or COPY_ALLOWED for any client directory.
        return MoveFileExW(path(a).c_str(),path(b).c_str(),MOVEFILE_WRITE_THROUGH)!=FALSE;
    }
    bool read(Catalog& out){
        if(!safeBase()||!lock)return false;
        Handle f(CreateFileW(db.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!f){
            if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
            // An existing set of parked folders with no catalog needs review.
            WIN32_FIND_DATAW ent{};
            HANDLE list=FindFirstFileW((profiles+L"\\slot-*").c_str(),&ent);
            if(list!=INVALID_HANDLE_VALUE){FindClose(list);return false;}
            if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
            out={};return true;
        }
        LARGE_INTEGER size{};
        if(!fileExists(db)||!GetFileSizeEx(f.h,&size)||size.QuadPart<40||size.QuadPart>maxCatalogBytes)return false;
        Bytes b(size.LowPart);DWORD used=0;
        return ReadFile(f.h,b.data(),size.LowPart,&used,nullptr)&&used==size.LowPart&&decode(b,out);
    }
    W optionsPath()const{return storage+L"\\switching.bin";}
    bool readPrefs(SwitchPrefs& out)const{
        out={};
        if(!lock||!safeBase())return false;
        const W file=optionsPath();
        Handle f(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!f)return GetLastError()==ERROR_FILE_NOT_FOUND;
        LARGE_INTEGER size{};
        if(!fileExists(file)||!GetFileSizeEx(f.h,&size)||size.QuadPart!=12)return false;
        Bytes b(12);DWORD used=0;
        return ReadFile(f.h,b.data(),12,&used,nullptr)&&used==12&&SwitchPrefs::read(b,out);
    }
    bool savePrefs(const SwitchPrefs& opts){return publish(optionsPath(),opts.encode());}
    bool commit(const Catalog& next)override{
        return valid(next)&&publish(db,encode(next));
    }
private:
    bool publish(const W& target,const Bytes& b){
        if(!lock||!safeBase())return false;
        auto a=GetFileAttributesW(target.c_str());
        if(a!=INVALID_FILE_ATTRIBUTES&&(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
        W temp=storage+L"\\write-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".tmp";
        Handle f(CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(!f)return false;
        DWORD nw=0;
        bool okay=WriteFile(f.h,b.data(),DWORD(b.size()),&nw,nullptr)&&nw==b.size()&&FlushFileBuffers(f.h);
        f.reset();
        if(okay&&MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return true;
        DeleteFileW(temp.c_str()); // only Relay's own unpublished temporary file
        return false;
    }
};
inline W folderOf(const W& p){return p.substr(0,p.find_last_of(L"\\"));}
inline W filename(const W& p){return p.substr(p.find_last_of(L"\\")+1);}
inline bool localExecutable(const W& p){
    if(p.size()<6||p.size()>=MAX_PATH||!iswalpha(p[0])||p[1]!=L':'||p[2]!=L'\\'||
       p.find_first_of(L"\"/:",2)!=W::npos||GetDriveTypeW(p.substr(0,3).c_str())!=DRIVE_FIXED)return false;
    wchar_t full[MAX_PATH]{};
    DWORD n=GetFullPathNameW(p.c_str(),MAX_PATH,full,nullptr);
    return n&&n<MAX_PATH&&!_wcsicmp(full,p.c_str())&&fileExists(p);
}
inline W autoPath(){
    DWORD drives=GetLogicalDrives();
    for(int i=2;i<26;i++){
        if(!(drives&(1u<<i)))continue;
        W path=W(1,wchar_t(L'A'+i))+L":\\Riot Games\\Riot Client\\RiotClientServices.exe";
        if(localExecutable(path))return path;
    }
    return {};
}
inline bool riotPublisher(const W& file,HANDLE guard){
    WINTRUST_FILE_INFO fi{};fi.cbStruct=sizeof(fi);fi.pcwszFilePath=file.c_str();fi.hFile=guard;
    WINTRUST_DATA td{};td.cbStruct=sizeof(td);
    td.dwUIChoice=WTD_UI_NONE;td.fdwRevocationChecks=WTD_REVOKE_NONE;
    td.dwUnionChoice=WTD_CHOICE_FILE;td.pFile=&fi;
    td.dwStateAction=WTD_STATEACTION_VERIFY;td.dwProvFlags=WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID action=WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG rc=WinVerifyTrust(reinterpret_cast<HWND>(INVALID_HANDLE_VALUE),&action,&td);
    bool verified=false;
    if(rc==ERROR_SUCCESS){
        auto* data=WTHelperProvDataFromStateData(td.hWVTStateData);
        auto* signer=data?WTHelperGetProvSignerFromChain(data,0,FALSE,0):nullptr;
        if(signer&&signer->csCertChain&&signer->pasCertChain&&signer->pasCertChain[0].pCert){
            wchar_t org[260]{};
            auto cert=signer->pasCertChain[0].pCert;
            CertGetNameStringW(cert,CERT_NAME_ATTR_TYPE,0,(void*)szOID_ORGANIZATION_NAME,org,260);
            W norm;
            for(wchar_t c:org){
                if(!c)break;
                if(c!=L','&&c!=L'.'&&c!=L' ')norm+=wchar_t(towlower(c));
            }
            verified=norm==L"riotgamesinc"||norm==L"riotgamesltd"||norm==L"riotgames";
        }
    }
    td.dwStateAction=WTD_STATEACTION_CLOSE;
    WinVerifyTrust(reinterpret_cast<HWND>(INVALID_HANDLE_VALUE),&action,&td);
    return verified;
}
struct RiotLaunch {
    W path;
    Handle guard;
    bool verify(const W& p){
        if(!localExecutable(p)||_wcsicmp(filename(p).c_str(),L"RiotClientServices.exe"))return false;
        guard.h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(!guard||!riotPublisher(p,guard.h))return false;
        path=p;return true;
    }
    bool start(){
        if(!guard||path.empty())return false;
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        W command=L"\""+path+L"\"";
        if(!CreateProcessW(path.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,
             folderOf(path).c_str(),&si,&pi))return false;
        CloseHandle(pi.hProcess);CloseHandle(pi.hThread);return true;
    }
};
}
