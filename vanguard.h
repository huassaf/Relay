#pragma once
#include "windows_store.h"
#include <winsvc.h>

namespace relay {
// Read-only snapshots while switching and on demand in Check setup.
// No service configuration, start/stop operations, files or logs.
inline VgState queryVg(SC_HANDLE manager,const wchar_t* name){
    SC_HANDLE service=OpenServiceW(manager,name,SERVICE_QUERY_STATUS);
    if(!service)return GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST?VgState::missing:VgState::unknown;
    DWORD bytes=0;
    SERVICE_STATUS_PROCESS state{};
    auto ok=QueryServiceStatusEx(service,SC_STATUS_PROCESS_INFO,
        reinterpret_cast<BYTE*>(&state),sizeof(state),&bytes);
    CloseServiceHandle(service);
    if(!ok)return VgState::unknown;
    switch(state.dwCurrentState){
        case SERVICE_RUNNING:return VgState::running;
        case SERVICE_STOPPED:return VgState::stopped;
        case SERVICE_START_PENDING:case SERVICE_STOP_PENDING:
        case SERVICE_CONTINUE_PENDING:case SERVICE_PAUSE_PENDING:return VgState::changing;
        default:return VgState::unknown;
    }
}
inline VgSnapshot readVanguard(){
    SC_HANDLE manager=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);
    if(!manager)return {};
    VgSnapshot s{queryVg(manager,L"vgc"),queryVg(manager,L"vgk")};
    CloseServiceHandle(manager);return s;
}
inline const wchar_t* vgLabel(VgState st){
    switch(st){
        case VgState::running:return L"running";
        case VgState::changing:return L"changing";
        case VgState::missing:return L"not installed";
        case VgState::stopped:return L"stopped";
        default:return L"unknown";
    }
}
inline W vgSummary(VgSnapshot s){
    return W(L"vgc ")+vgLabel(s.service)+L"  /  vgk "+vgLabel(s.driver);
}
inline W vgDetails(VgSnapshot current,bool haveLast,VgSnapshot before,VgSnapshot after){
    W info=L"\n\nVanguard now   —   "+vgSummary(current);
    if(haveLast){
        info+=L"\nBefore last exit   —   "+vgSummary(before);
        info+=L"\nBefore relaunch   —   "+vgSummary(after);
    }
    info+=L"\nA stopped component can be normal with Pre-Check.";
    info+=L"\nFor VAN 59, open Switching options and choose Restart Riot.";
    return info;
}
}
