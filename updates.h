#pragma once
#include "windows_store.h"
#include "update_public.h"
#include "version.h"
#include <bcrypt.h>
#include <cstring>
#include <map>
#include <array>
namespace relay::updates {
constexpr DWORD cap=8*1024*1024;
constexpr wchar_t url[]=L"https://github.com/huassaf/Relay/raw/refs/heads/main/updates/Relay.relayupdate";
inline W version(unsigned n=releaseNumber){
    return L"v"+std::to_wstring(n/1000000)+L"."+std::to_wstring(n/1000%1000)+L"."+std::to_wstring(n%1000);
}
using Digest=std::array<unsigned char,32>;
inline bool digest(const unsigned char* ptr,DWORD len,Digest& out){
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE h=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    bool ok=BCryptCreateHash(alg,&h,nullptr,0,nullptr,0,0)>=0&&
         BCryptHashData(h,const_cast<PUCHAR>(ptr),len,0)>=0&&BCryptFinishHash(h,out.data(),32,0)>=0;
    if(h)BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(alg,0);return ok;
}
inline W fingerprint(const Bytes& b){
    Digest d{};if(!digest(b.data(),DWORD(b.size()),d))return {};
    W hex;for(auto n:d){hex+=L"0123456789abcdef"[n>>4];hex+=L"0123456789abcdef"[n&15];}
    return hex;
}
inline bool validHash(const W& h){
    return h.size()==64&&h.find_first_not_of(L"0123456789abcdef")==W::npos;
}
inline unsigned verify(const Bytes& b){
    if(b.size()<65536+80||b.size()>cap+80||memcmp(b.data(),"RLYWIN01",8))return 0;
    uint32_t n=0,ver=0,pe=0;
    std::memcpy(&n,b.data()+12,4);std::memcpy(&ver,b.data()+8,4);
    if(!ver||ver>999999999||n!=b.size()-80||b[16]!='M'||b[17]!='Z')return 0;
    std::memcpy(&pe,b.data()+16+60,4);
    if(pe>n-128||memcmp(b.data()+16+pe,"PE\0\0\x64\x86",6))return 0;
    Digest d{};if(!digest(b.data(),DWORD(b.size()-64),d))return 0;
    struct Pub {BCRYPT_ECCKEY_BLOB head;unsigned char xy[64];} pub{};
    pub.head.dwMagic=BCRYPT_ECDSA_PUBLIC_P256_MAGIC;pub.head.cbKey=32;
    std::memcpy(pub.xy,updatePublic,64);
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)<0)return 0;
    BCRYPT_KEY_HANDLE key=nullptr;
    bool ok=BCryptImportKeyPair(alg,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,reinterpret_cast<PUCHAR>(&pub),sizeof(pub),0)>=0&&
        BCryptVerifySignature(key,nullptr,d.data(),32,const_cast<PUCHAR>(b.data()+b.size()-64),64,0)==0;
    if(key)BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg,0);return ok?ver:0;
}
inline bool readBounded(HANDLE h,Bytes& out){
    BY_HANDLE_FILE_INFORMATION file{};
    if(!GetFileInformationByHandle(h,&file)||file.nFileSizeHigh||!file.nFileSizeLow||
        file.nFileSizeLow>cap+80||(file.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)))return false;
    out.resize(file.nFileSizeLow);DWORD read=0;
    return ReadFile(h,out.data(),file.nFileSizeLow,&read,nullptr)&&read==file.nFileSizeLow;
}
inline bool load(const W& path,Bytes& out){
    Handle h(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    return h&&readBounded(h.h,out);
}
inline W self(){
    wchar_t file[MAX_PATH]{};DWORD n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    return n&&n<MAX_PATH?W(file):W();
}
inline bool writeNew(const W& file,const Bytes& data){
    Handle f(CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!f)return false;
    DWORD n=0;
    bool ok=WriteFile(f.h,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&FlushFileBuffers(f.h);
    f.reset();if(!ok)DeleteFileW(file.c_str());
    return ok;
}
// By-handle deletion for files created during the approved operation only.
// Do not traverse a reparse point or remove a different file at the same name.
inline bool removeExact(const W& path,const W& expected){
    if(!validHash(expected))return false;
    Handle h(CreateFileW(path.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    Bytes content;BY_HANDLE_FILE_INFORMATION s{};
    if(!h||!GetFileInformationByHandle(h.h,&s)||s.nNumberOfLinks!=1||!readBounded(h.h,content)
       ||fingerprint(content)!=expected)return false;
    FILE_DISPOSITION_INFO del{TRUE};
    return SetFileInformationByHandle(h.h,FileDispositionInfo,&del,sizeof(del))!=FALSE;
}
inline bool packageName(const W& name){
    const W suffix=L".relayupdate";
    if(name.size()<5+suffix.size()||name.size()>58||_wcsnicmp(name.c_str(),L"Relay",5)||
       _wcsicmp(name.c_str()+name.size()-suffix.size(),suffix.c_str()))return false;
    return name.substr(5,name.size()-5-suffix.size()).find_first_not_of(L" ()0123456789.-_")==W::npos;
}
struct Download {
    W dir;
    std::map<W,uint64_t> before;
    ULONGLONG deadline=0;
    bool active()const{return deadline!=0;}
    void stop(){deadline=0;before.clear();dir.clear();}
    W find(bool snapshot=false){
        if(dir.empty())return {};
        WIN32_FIND_DATAW x{};
        HANDLE f=FindFirstFileW((dir+L"\\Relay*.relayupdate").c_str(),&x);if(f==INVALID_HANDLE_VALUE)return {};
        W candidate;uint64_t newest=0;
        do{
            if(!packageName(x.cFileName)||x.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
            uint64_t time=(uint64_t(x.ftLastWriteTime.dwHighDateTime)<<32)|x.ftLastWriteTime.dwLowDateTime;
            if(snapshot){before[x.cFileName]=time;continue;}
            auto it=before.find(x.cFileName);if(it!=before.end()&&it->second==time)continue;
            if(time>=newest){candidate=dir+L"\\"+x.cFileName;newest=time;}
        }while(FindNextFileW(f,&x));
        FindClose(f);return candidate;
    }
    bool start(HWND owner){
        stop();PWSTR p=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_Downloads,0,nullptr,&p)))return false;
        dir=p;CoTaskMemFree(p);
        if(dir.size()>210||directory(dir).kind!=Kind::directory){stop();return false;}
        find(true);deadline=GetTickCount64()+90000;
        auto result=ShellExecuteW(owner,L"open",url,nullptr,nullptr,SW_SHOWNORMAL);
        if(reinterpret_cast<INT_PTR>(result)<=32){stop();return false;}return true;
    }
};
inline W beside(const W& name){return folderOf(self())+L"\\"+name;}
inline W backup(const W& h){return beside(L"Relay.previous-"+h.substr(0,16)+L".exe");}
inline W packet(const W& h){return beside(L"Relay.pending-"+h.substr(0,16)+L".relayupdate");}
inline bool launch(const W& path,const W& args,const Bytes& expected){
    Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    Bytes image;if(!f||!readBounded(f.h,image)||image!=expected)return false;
    W command=L"\""+path+L"\" "+args;
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(path.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,folderOf(path).c_str(),&si,&pi))return false;
    CloseHandle(pi.hProcess);CloseHandle(pi.hThread);return true;
}
// A copy of the currently running app is also our rollback copy. It waits
// until the main window has exited before replacing the installed image.
inline bool stage(const Bytes& bundle){
    const W exe=self();Bytes old;
    if(verify(bundle)<=releaseNumber||exe.size()>210||!localExecutable(exe)||
         _wcsicmp(filename(exe).c_str(),L"Relay.exe")||!load(exe,old))return false;
    auto h=fingerprint(old),p=fingerprint(bundle);
    if(!validHash(h)||!validHash(p))return false;
    if(!writeNew(packet(p),bundle))return false;
    if(!writeNew(backup(h),old)){removeExact(packet(p),p);return false;}
    if(launch(backup(h),L"--apply="+std::to_wstring(GetCurrentProcessId())+L"-"+p,old))return true;
    removeExact(packet(p),p);removeExact(backup(h),h);return false;
}
inline bool apply(const W& arg){
    const W exe=beside(L"Relay.exe");
    auto sep=arg.find(L'-');if(sep==0||sep>10||sep==W::npos)return false;
    auto number=arg.substr(0,sep),sig=arg.substr(sep+1);
    if(!validHash(sig)||number.find_first_not_of(L"0123456789")!=W::npos)return false;
    DWORD pid=wcstoul(number.c_str(),nullptr,10);if(!pid||pid==GetCurrentProcessId())return false;
    Handle proc(OpenProcess(SYNCHRONIZE,FALSE,pid));
    if(proc&&WaitForSingleObject(proc.h,30000)!=WAIT_OBJECT_0)return false;
    Bytes old,target,bundle;
    if(!load(self(),old)||!load(exe,target)||target!=old)return false;
    W h=fingerprint(old);
    if(!validHash(h)||_wcsicmp(self().c_str(),backup(h).c_str()))return false;
    W restart=L"--cleanup="+h;
    auto rollback=[&](){return launch(exe,restart,old);};
    if(!load(packet(sig),bundle)||fingerprint(bundle)!=sig||verify(bundle)<=releaseNumber){
        rollback();return false;
    }
    auto removePacket=[&](){removeExact(packet(sig),sig);};
    W temp=beside(L"Relay.install-"+sig.substr(0,16)+L".tmp");
    Bytes image(bundle.begin()+16,bundle.end()-64);
    if(!writeNew(temp,image)){removePacket();rollback();return false;}
    if(!load(exe,target)||target!=old||!MoveFileExW(temp.c_str(),exe.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING)){
        removeExact(temp,fingerprint(image));removePacket();rollback();return false;
    }
    removePacket();
    if(launch(exe,restart,image))return true;
    if(load(exe,target)&&target==image&&writeNew(temp,old)){
        if(MoveFileExW(temp.c_str(),exe.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))rollback();
        else removeExact(temp,h);
    }
    return false;
}
inline bool cleanup(const W& hash){
    if(!validHash(hash)||_wcsicmp(filename(self()).c_str(),L"Relay.exe"))return true;
    const W path=backup(hash);
    if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES){
        auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
    }
    return removeExact(path,hash);
}
// If the previous process is still exiting or a file is locked, remember
// exactly which backup to retry. Never scan Downloads or old executables.
struct Cleanup {
    W oldHash,receiptHash;
    W receipt()const{return beside(L"Relay.cleanup");}
    bool active()const{return validHash(oldHash);}
    bool attempt(){
        if(!active())return true;
        if(!cleanup(oldHash))return false;
        if(!receiptHash.empty()&&fileExists(receipt())&&!removeExact(receipt(),receiptHash))return false;
        oldHash.clear();receiptHash.clear();return true;
    }
    void begin(const W& requested){
        oldHash.clear();receiptHash.clear();
        if(_wcsicmp(filename(self()).c_str(),L"Relay.exe"))return;
        const bool exists=fileExists(receipt());
        if(!requested.empty()&&!validHash(requested))return;
        if(requested.empty()&&!exists)return;
        oldHash=requested;
        Bytes image;if(!load(self(),image))return;
        auto current=fingerprint(image);if(!validHash(current))return;
        W prefix=L"RLYC01"+current;
        if(exists){
            Bytes b;
            if(!load(receipt(),b)||b.size()!=prefix.size()+64)return;
            W text(b.begin(),b.end()),found=text.substr(prefix.size());
            if(text.rfind(prefix,0)!=0||!validHash(found)||(!requested.empty()&&requested!=found))return;
            oldHash=found;receiptHash=fingerprint(b);
        }else if(active()){
            W text=prefix+oldHash;
            Bytes b(text.begin(),text.end());
            if(writeNew(receipt(),b))receiptHash=fingerprint(b);
        }
        attempt();
    }
};
}
