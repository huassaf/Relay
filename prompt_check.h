#pragma once
#include "windows_store.h"
#include <initguid.h>
#include <uiautomationclient.h>
#include <memory>
#include <process.h>
namespace relay {
constexpr UINT PromptResult=WM_APP+4;
// Accessibility queries use only equality tests on fixed markers in a
// signed Riot window. No value patterns, screenshots, input events or logs.
template<typename T>struct Com {
    T* p=nullptr;
    Com()=default;
    Com(const Com&)=delete;
    ~Com(){if(p)p->Release();}
    T* operator->()const{return p;}
    explicit operator bool()const{return p!=nullptr;}
};
struct PromptJob {
    HWND dest;WPARAM serial;W base;
    std::vector<DWORD> pids;
    IUIAutomation* ui=nullptr;
    Prompt result=Prompt::unknown;
    bool matches(IUIAutomationElement* root,bool mfa){
        Com<IUIAutomationCondition> marker,visible,both;
        VARIANT prop{};prop.vt=VT_BOOL;prop.boolVal=VARIANT_FALSE;
        if(FAILED(ui->CreatePropertyCondition(UIA_IsOffscreenPropertyId,prop,&visible.p)))return false;
        if(mfa){
            std::vector<IUIAutomationCondition*> items;
            for(auto text:{L"Remember this app for 30 days",L"Remember me for 30 days",
                L"Enter your code",L"Enter your verification code",L"Verify your identity",
                L"Multi-factor authentication",L"Verification required",L"Check your email",
                L"Enter the code",L"Two-factor authentication",L"Enter code"}){
                VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(text);
                IUIAutomationCondition* item=nullptr;
                if(v.bstrVal&&SUCCEEDED(ui->CreatePropertyConditionEx(UIA_NamePropertyId,v,
                    PropertyConditionFlags_IgnoreCase,&item))&&item)items.push_back(item);
                VariantClear(&v);
            }
            if(items.size()>=2)ui->CreateOrConditionFromNativeArray(items.data(),int(items.size()),&marker.p);
            for(auto p:items)p->Release();
        }else{
            prop.boolVal=VARIANT_TRUE;
            ui->CreatePropertyCondition(UIA_IsPasswordPropertyId,prop,&marker.p);
        }
        if(!marker||!visible||FAILED(ui->CreateAndCondition(marker.p,visible.p,&both.p))||!both)return false;
        Com<IUIAutomationElement> found;
        return SUCCEEDED(root->FindFirst(TreeScope_Descendants,both.p,&found.p))&&bool(found);
    }
    static BOOL CALLBACK inspectWindow(HWND h,LPARAM raw){
        auto& job=*reinterpret_cast<PromptJob*>(raw);
        DWORD pid=0;GetWindowThreadProcessId(h,&pid);
        if(std::find(job.pids.begin(),job.pids.end(),pid)==job.pids.end()||
           !IsWindowVisible(h)||IsIconic(h))return TRUE;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
        wchar_t buf[MAX_PATH]{};DWORD count=MAX_PATH;
        if(!process||!QueryFullProcessImageNameW(process.h,0,buf,&count))return TRUE;
        W path(buf);
        if(!localExecutable(path)||_wcsnicmp(path.c_str(),job.base.c_str(),job.base.size()))return TRUE;
        auto name=filename(path);
        if(_wcsicmp(name.c_str(),L"RiotClientUx.exe")&&_wcsicmp(name.c_str(),L"RiotClientServices.exe"))return TRUE;
        Handle image(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!image||!riotPublisher(path,image.h))return TRUE;
        DWORD again=0;GetWindowThreadProcessId(h,&again);if(again!=pid)return TRUE;
        Com<IUIAutomationElement> root;
        if(FAILED(job.ui->ElementFromHandle(h,&root.p))||!root)return TRUE;
        if(job.matches(root.p,true)){job.result=Prompt::mfa;return FALSE;}
        if(job.matches(root.p,false))job.result=Prompt::login;
        return TRUE;
    }
    void scan(){
        Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));if(!snap)return;
        PROCESSENTRY32W pe{};pe.dwSize=sizeof(pe);
        if(!Process32FirstW(snap.h,&pe))return;
        do{
            if(!_wcsicmp(pe.szExeFile,L"RiotClientUx.exe")||!_wcsicmp(pe.szExeFile,L"RiotClientServices.exe"))
                pids.push_back(pe.th32ProcessID);
        }while(Process32NextW(snap.h,&pe));
        if(pids.empty())return;
        Com<IUIAutomation2> api;
        if(FAILED(CoCreateInstance(CLSID_CUIAutomation8,nullptr,CLSCTX_INPROC_SERVER,
               IID_IUIAutomation2,reinterpret_cast<void**>(&api.p)))||!api)return;
        api->put_ConnectionTimeout(1000);api->put_TransactionTimeout(1600);
        ui=api.p;EnumWindows(inspectWindow,reinterpret_cast<LPARAM>(this));ui=nullptr;
    }
    static unsigned __stdcall worker(void* p){
        std::unique_ptr<PromptJob> job(static_cast<PromptJob*>(p));
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            job->scan();CoUninitialize();
        }
        PostMessageW(job->dest,PromptResult,job->serial,LPARAM(job->result));
        return 0;
    }
    static bool begin(HWND dest,WPARAM serial,const W& launcher){
        if(!localExecutable(launcher))return false;
        auto* p=new PromptJob{dest,serial,folderOf(launcher)+L"\\",{}};
        auto thread=_beginthreadex(nullptr,0,worker,p,0,nullptr);
        if(!thread){delete p;return false;}
        CloseHandle(reinterpret_cast<HANDLE>(thread));return true;
    }
};
}
