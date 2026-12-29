#include "selftest.h"
#include "updates.h"
#include "win_canvas.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <commdlg.h>
#include <ctime>
#include "prompt_check.h"
#include "client_exit.h"
#include "vanguard.h"

namespace relay {
constexpr wchar_t winClass[]=L"Relay.ProfileSwitcher.9B15448D";
constexpr wchar_t titleText[]=L"Relay";
constexpr UINT trayCallback=WM_APP+2,showExisting=WM_APP+3;
constexpr UINT_PTR waitTimer=1,scanTimer=2,scanLimit=3,updateTimer=4,cleanupTimer=5;
enum class Page { home, form, settings, archived, waiting, gallery, switching };
inline Time now(){return static_cast<Time>(std::time(nullptr));}
inline W explain(Result r){
    switch(r){
    case Result::busy:return L"Riot started during the switch. Exit Riot from its tray icon and try again.";
    case Result::scanError:return L"Windows could not check running programs. Relay stopped the switch. Try again after closing Riot.";
    case Result::wrongFolder:return L"A profile folder is missing, in use, or has changed identity. No unexpected folder was overwritten. Exit Riot, then use Settings → Check setup.";
    case Result::blocked:return L"Windows blocked a folder move or creation. Exit Riot completely and close open profile folders, then try again.";
    case Result::metadata:return L"Relay could not save the account list. Check free disk space and permissions in Local AppData.";
    case Result::recovery:return L"A switch was interrupted. Keep Riot closed and restart Relay to recover. Leave all profile folders in place.";
    case Result::invalid:return L"Check the nickname and account settings. Each profile needs a unique name.";
    default:return L"";
    }
}
struct Surface {
    HWND h=nullptr;
    float scale=1;
    int hover=0,focus=0,pressed=0,offset=0;
    std::vector<Hit> hits;
    int px(float n)const{return int(std::lround(n*scale));}
    int at(int x,int y)const{
        for(auto it=hits.rbegin();it!=hits.rend();++it)
            if(it->has(int(std::floor(x/scale)),int(std::floor(y/scale))))return it->id;
        return 0;
    }
    void refresh(){if(h)InvalidateRect(h,nullptr,FALSE);}
    void clear(){hover=focus=pressed=0;hits.clear();}
};
struct Busy {
    bool& b;
    explicit Busy(bool& busy):b(busy){b=true;}
    ~Busy(){b=false;}
};
struct App {
    WindowsStore disk;
    Engine engine{disk};
    Catalog& c=engine.c;
    Surface main,fly;
    ArtCache artCache;
    Gallery picker;
    HWND edit=nullptr,tagEdit=nullptr,queryEdit=nullptr;
    HFONT editFont=nullptr;
    HBRUSH editBg=nullptr;
    HICON small=nullptr,large=nullptr;
    NOTIFYICONDATAW tray{};
    UINT explorerRestart=0;
    bool trayAdded=false,performing=false,manual=false,scanning=false,ready=false,closing=false;
    Page page=Page::home;
    Account editing,request;
    W automaticPath,detail,filter;
    WaitGate gate;
    SwitchPrefs options;
    ExitPlan exitPlan;
    Stamps askedClients;
    RelaunchGate relaunch;
    VgSnapshot vgStart{},vgBefore{},vgAfter{};
    bool vgHistory=false,restartOnly=false;
    GamePause gamePause;
    bool changing()const{return switchingProfile(c.current,request.id);}
    bool canClose()const{return changing()||(restartOnly&&c.current&&request.id==c.current);}
    bool canForce()const{return canClose()&&!askedClients.empty()&&exitPlan.available()&&
        (gamePause.game==GameOpen::none||gamePause.confirming);}
    std::vector<Row> rows,trayRows,hiddenRows;
    std::vector<Id> ids,trayIds,hiddenIds;
    WPARAM generation=0;
    Id scannedId=0,justLaunched=0;
    int scansLeft=0,cleanupTries=0,incomplete=0;
    updates::Cleanup cleanup;
    updates::Download download;
    ULONGLONG launchedAt=0;
    COLORREF custom[16]{};
    W launcher()const{return c.launcher.empty()?automaticPath:c.launcher;}
    void note(const W& s,bool warn=false){
        MessageBoxW(main.h,s.c_str(),titleText,MB_OK|(warn?MB_ICONWARNING:MB_ICONINFORMATION)|MB_SETFOREGROUND);
    }
    bool confirm(const W& s,bool defNo=true){
        return MessageBoxW(main.h,s.c_str(),titleText,MB_YESNO|MB_ICONQUESTION|MB_SETFOREGROUND|(defNo?MB_DEFBUTTON2:0))==IDYES;
    }
    void applyTheme(){
        setTheme(c.theme,c.accent);
        if(editBg)DeleteObject(editBg);
        editBg=CreateSolidBrush(native(panel));
        BOOL dark=c.theme!=1;
        for(HWND h:{main.h,fly.h})if(h)DwmSetWindowAttribute(h,20,&dark,sizeof dark);
        main.refresh();fly.refresh();
        if(edit)InvalidateRect(edit,nullptr,TRUE);
        if(tagEdit)InvalidateRect(tagEdit,nullptr,TRUE);
        if(queryEdit)InvalidateRect(queryEdit,nullptr,TRUE);
    }
    int height()const{
        if(page==Page::waiting)return 399;
        if(page==Page::form)return View::formH(editing.id!=0);
        if(page==Page::gallery)return View::galleryHeight;
        if(page==Page::archived)return 546;
        if(page==Page::settings)return 640;
        if(page==Page::switching)return View::optionsHeight;
        return View::homeH(int(rows.size()));
    }
    void resize(bool first=false){
        if(!main.h)return;
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        GetMonitorInfoW(MonitorFromWindow(main.h,MONITOR_DEFAULTTONEAREST),&mi);
        RECT r=mi.rcWork,orig{};GetWindowRect(main.h,&orig);
        float dpi=GetDpiForWindow(main.h)/96.f;
        main.scale=std::max(.5f,std::min({dpi,(r.bottom-r.top-14)/654.f,(r.right-r.left-12)/float(width)}));
        int w=main.px(width),h=main.px(height());
        int x=first?(r.left+r.right-w)/2:orig.left;
        int y=first?(r.top+r.bottom-h)/2:orig.top;
        x=std::max<int>(r.left,std::min<int>(r.right-w,x));y=std::max<int>(r.top,std::min<int>(r.bottom-h,y));
        if(!IsIconic(main.h))SetWindowPos(main.h,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        if(page==Page::form||page==Page::gallery){
            HFONT old=editFont;
            editFont=CreateFontW(-main.px(16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            for(HWND input:{edit,tagEdit,queryEdit}){
                bool search=input==queryEdit;
                SendMessageW(input,WM_SETFONT,reinterpret_cast<WPARAM>(editFont),TRUE);
                if(search!=(page==Page::gallery)){ShowWindow(input,SW_HIDE);continue;}
                int y=search?View::queryY:View::inputTop(editing.id!=0,input==tagEdit)+9;
                SetWindowPos(input,HWND_TOP,main.px(search?View::queryX:36),main.px(y),
                    main.px(search?View::queryW:438),main.px(23),SWP_NOACTIVATE|SWP_SHOWWINDOW);
            }
            if(old)DeleteObject(old);
        }else for(HWND input:{edit,tagEdit,queryEdit})ShowWindow(input,SW_HIDE);
        main.refresh();
    }
    void collect(){
        rows.clear();ids.clear();trayRows.clear();trayIds.clear();hiddenRows.clear();hiddenIds.clear();
        for(auto& a:c.items){
            auto n=notice(a,now(),engine.healthy(a.id));
            Row row{a.name,regions[a.region],int(a.iconId),a.id==c.current,statusText(n),a.tags};
            if(a.hidden){hiddenRows.push_back(std::move(row));hiddenIds.push_back(a.id);continue;}
            if(matchesTag(a.tags,filter)){rows.push_back(row);ids.push_back(a.id);}
            trayRows.push_back(std::move(row));trayIds.push_back(a.id);
        }
        if(rows.empty()&&!filter.empty()){filter.clear();rows=trayRows;ids=trayIds;}
        int count=page==Page::archived?int(hiddenRows.size()):int(rows.size());
        if(main.offset>=count)main.offset=0;
        if(fly.offset>=int(trayRows.size()))fly.offset=0;
        main.refresh();fly.refresh();
    }
    void setFilter(W value){
        filter=std::move(value);collect();home();
    }
    void chooseFilter(){
        std::vector<W> options{L""};
        for(auto name:gameNames){
            if(std::any_of(trayRows.begin(),trayRows.end(),[&](const Row& r){return matchesTag(r.tags,name);}))
                options.emplace_back(name);
        }
        size_t firstCustom=options.size();
        for(const auto& r:trayRows)for(const auto& t:r.tags.custom)
            if(!containsTag(options,t))options.push_back(t);
        std::sort(options.begin()+firstCustom,options.end(),[](const W& a,const W& b){
            return _wcsicmp(a.c_str(),b.c_str())<0;
        });
        HMENU menu=CreatePopupMenu();if(!menu)return;
        HBITMAP marks[2]{};
        for(size_t i=0;i<options.size();i++){
            if(i==1||i==firstCustom)AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            W label;
            if(!i)label=L"All accounts";
            else{
                if(i>=firstCustom)label=L"# ";
                for(auto ch:options[i]){if(ch==L'&')label+=L'&';label+=ch;}
            }
            AppendMenuW(menu,MF_STRING|(sameName(filter,options[i])?MF_CHECKED:0),i+1,label.c_str());
            if(i>0&&i<firstCustom){
                HBITMAP icon=marks[i-1]=artCache.menuIcon(gameBit(options[i]),main.px(16));
                if(icon){
                    MENUITEMINFOW item{};item.cbSize=sizeof(item);item.fMask=MIIM_BITMAP;item.hbmpItem=icon;
                    SetMenuItemInfoW(menu,UINT(i+1),FALSE,&item);
                }
            }
        }
        POINT pt{main.px(196),main.px(120)};ClientToScreen(main.h,&pt);
        UINT pick=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_LEFTALIGN,pt.x,pt.y,main.h,nullptr);
        DestroyMenu(menu);for(auto bmp:marks)if(bmp)DeleteObject(bmp);
        if(pick&&pick<=options.size())setFilter(options[pick-1]);
    }
    W describe(const Account& a){
        if(a.seen==Prompt::mfa)return L"Possible 2FA prompt. Check Riot, then mark verified.";
        if(a.seen==Prompt::login)return L"Sign-in screen seen. Sign in through Riot, then clear the alert.";
        if(a.verified&&now()>=a.verified){
            auto days=(now()-a.verified)/86400;
            if(days>=30)return L"30 days have passed. Riot may ask for a new code.";
            return L"2FA reminder in "+std::to_wstring(30-days)+L" days, based on your last confirmation.";
        }
        return a.id==c.current?L"Open Riot to check for a visible sign-in or 2FA prompt.":L"Switch to this profile to check for a sign-in prompt.";
    }
    void paint(Surface& s){
        PAINTSTRUCT ps{};HDC out=BeginPaint(s.h,&ps);
        RECT rc{};GetClientRect(s.h,&rc);int w=rc.right,h=rc.bottom;
        if(w&&h){
            HDC buffer=CreateCompatibleDC(out);HBITMAP bitmap=CreateCompatibleBitmap(out,w,h);
            HGDIOBJ old=SelectObject(buffer,bitmap);
            {
                WinCanvas canvas(buffer,s.scale,artCache);View v(canvas,s.hover,s.focus);
                if(&s==&fly)v.popup(trayRows,s.offset);
                else if(page==Page::gallery)v.gallery(picker,editing.iconId,GetFocus()==queryEdit);
                else if(page==Page::form){
                    auto a=c.get(editing.id);
                    v.form(editing,c.items.empty(),a&&a->id==c.current,scanning,
                        detail.empty()&&a?describe(*a):detail,GetFocus()==edit?field:GetFocus()==tagEdit?tagField:noAction);
                }else if(page==Page::settings)v.settings(c,launcher(),int(hiddenRows.size()),download.active(),updates::version());
                else if(page==Page::switching)v.switching(options,c.tray,c.current!=0);
                else if(page==Page::waiting)v.waiting(request,exitPlan.status,canClose(),gamePause,canForce(),restartOnly,
                    relaunch.samples?vgSummary(relaunch.last):W{});
                else if(page==Page::archived)v.archived(hiddenRows,s.offset);
                else v.home(rows,s.offset,c.tray,filter);
                s.hits=std::move(v.hits);
            }
            BitBlt(out,0,0,w,h,buffer,0,0,SRCCOPY);SelectObject(buffer,old);DeleteObject(bitmap);DeleteDC(buffer);
        }
        EndPaint(s.h,&ps);
    }
    void view(Page target,bool keepInput=false){
        if(target!=Page::settings)stopDownload();
        if(page==Page::gallery&&target!=page){
            picker=Gallery{};artCache.release();
        }
        page=target;main.clear();main.offset=0;detail.clear();
        if((target!=Page::form&&(GetFocus()==edit||GetFocus()==tagEdit))||
           (target!=Page::gallery&&GetFocus()==queryEdit))SetFocus(main.h);
        resize();
        if(target==Page::form){
            if(!keepInput){
                SetWindowTextW(edit,editing.name.c_str());
                SetWindowTextW(tagEdit,editing.tags.joined().c_str());
            }
            SetFocus(edit);SendMessageW(edit,EM_SETSEL,0,-1);
        }
        if(target==Page::gallery)focusSearch();
        if(target==Page::home)for(int i=0;i<int(ids.size());i++)if(ids[i]==c.current)main.offset=(i/visibleRows)*visibleRows;
        main.refresh();
    }
    void focusSearch(){
        main.clear();
        SetWindowTextW(queryEdit,picker.current().query.c_str());
        SetFocus(queryEdit);SendMessageW(queryEdit,EM_SETSEL,0,-1);
        main.refresh();
    }
    void leavePicker(){
        view(Page::form,true);SetFocus(main.h);main.focus=chooseIcon;main.refresh();
    }
    void home(){if(c.items.empty()){editing={};view(Page::form);}else view(Page::home);}
    void restore(){
        ShowWindow(fly.h,SW_HIDE);
        if(!IsWindowVisible(main.h)||IsIconic(main.h))ShowWindow(main.h,SW_RESTORE);
        ShowWindow(main.h,SW_SHOW);resize();SetForegroundWindow(main.h);
        if(page==Page::form)SetFocus(edit);
        if(page==Page::gallery)SetFocus(queryEdit);
        collect();
    }
    bool store(Catalog next){
        if(c.pending)return false;
        Result r=engine.write(std::move(next));
        if(r!=Result::ok){note(explain(r),true);return false;}
        collect();return true;
    }
    void ensureTray(){
        if(!c.tray){
            if(trayAdded)Shell_NotifyIconW(NIM_DELETE,&tray);
            trayAdded=false;return;
        }
        if(trayAdded)return;
        tray={};tray.cbSize=sizeof(tray);tray.hWnd=main.h;tray.uID=1;tray.uCallbackMessage=trayCallback;tray.hIcon=small;
        tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;
        lstrcpynW(tray.szTip,L"Relay  •  Quick switch",128);
        trayAdded=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
        if(trayAdded){tray.uVersion=NOTIFYICON_VERSION_4;if(!Shell_NotifyIconW(NIM_SETVERSION,&tray))tray.uVersion=0;}
        else if(!IsWindowVisible(main.h)&&ready)restore();
    }
    void popup(){
        if(!ready||performing)return;
        if(page==Page::waiting||ids.empty()||((page==Page::form||page==Page::gallery)&&IsWindowVisible(main.h))){restore();return;}
        if(IsWindowVisible(fly.h)){ShowWindow(fly.h,SW_HIDE);return;}
        collect();fly.clear();fly.offset=0;
        RECT anchor{};NOTIFYICONIDENTIFIER ref{};ref.cbSize=sizeof(ref);ref.hWnd=main.h;ref.uID=1;
        if(FAILED(Shell_NotifyIconGetRect(&ref,&anchor))){
            POINT p{};GetCursorPos(&p);anchor={p.x,p.y,p.x,p.y};
        }
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&mi);
        RECT r=mi.rcWork;
        SetWindowPos(fly.h,nullptr,anchor.left,anchor.top,1,1,SWP_NOZORDER|SWP_NOACTIVATE);
        int popupHeight=View::popupH(trayRows);
        fly.scale=std::min(GetDpiForWindow(fly.h)/96.f,(r.bottom-r.top-18)/float(popupHeight));
        int w=fly.px(trayW),h=fly.px(popupHeight);
        int x=(anchor.left+anchor.right-w)/2,y=anchor.top-h-9;
        if(y<r.top+6)y=anchor.bottom+9;
        x=std::max<int>(r.left+6,std::min<int>(r.right-w-6,x));
        y=std::max<int>(r.top+6,std::min<int>(r.bottom-h-6,y));
        SetWindowPos(fly.h,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW);SetForegroundWindow(fly.h);SetFocus(fly.h);fly.refresh();
    }
    void stopChecks(){
        ++generation;scansLeft=0;manual=scanning=false;scannedId=0;
        KillTimer(main.h,scanTimer);KillTimer(main.h,scanLimit);
    }
    void check(bool byHand){
        KillTimer(main.h,scanTimer);
        if(scanning||!c.current||page==Page::waiting||(!c.detect&&!byHand))return;
        if(byHand){stopChecks();detail=L"Looking for a visible prompt in the Riot window…";}
        scannedId=c.current;manual=byHand;
        scanning=PromptJob::begin(main.h,++generation,launcher());
        if(scanning)SetTimer(main.h,scanLimit,6500,nullptr);
        else if(byHand)detail=L"Could not check. Confirm the Riot Client location in Settings.";
        main.refresh();
    }
    void checked(WPARAM serial,Prompt p,bool timeout=false){
        if(!scanning||serial!=generation||scannedId!=c.current||c.pending)return;
        KillTimer(main.h,scanLimit);scanning=false;
        bool inEdit=page==Page::form&&editing.id==scannedId;
        if(p==Prompt::login||p==Prompt::mfa){
            Catalog next=c;Account* a=next.find(scannedId);
            if(a&&a->seen!=p){
                a->seen=p;
                if(engine.write(next)==Result::ok)collect();
                else if(inEdit)detail=L"Prompt seen. Could not save the alert.";
            }
            if(inEdit&&c.get(scannedId)->seen==p)detail=describe(*c.get(scannedId));
        }else if(manual&&inEdit)detail=timeout?L"Check timed out. Verify directly in Riot.":L"No prompt detected. Sign-in status is unknown.";
        if(!manual&&c.detect&&scansLeft>0&&!timeout)SetTimer(main.h,scanTimer,scansLeft==2?6500:11000,nullptr);
        manual=false;main.refresh();
    }
    W pickFile(const wchar_t* title,const wchar_t* filter){
        wchar_t file[MAX_PATH]{};OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=main.h;
        d.lpstrTitle=title;d.lpstrFilter=filter;d.lpstrFile=file;d.nMaxFile=MAX_PATH;
        d.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
        return GetOpenFileNameW(&d)?W(file):W();
    }
    bool browseForClient(){
        if(!IsWindowVisible(main.h))restore();
        W file=pickFile(L"Choose RiotClientServices.exe in the Riot installation",L"Riot Client\0RiotClientServices.exe\0\0");
        if(file.empty())return false;
        RiotLaunch candidate;
        if(!candidate.verify(file)){
            note(L"Windows could not verify the Riot Games signature. Select the official RiotClientServices.exe or repair the Riot installation. No profile was switched.",true);return false;
        }
        Catalog next=c;next.launcher=file;
        if(!store(next))return false;
        stopChecks();return true;
    }
    void diagnostics(){
        bool test=diskTest(disk.root);
        RiotLaunch client;bool signedClient=client.verify(launcher());auto state=checkRunning();
        W message=L"Profile exchange and recovery test  —  ";
        message+=test?L"Passed":L"Failed";message+=L"\nRiot Client signature  —  ";
        message+=signedClient?L"Verified":L"Check location or signature";message+=L"\nRiot processes  —  ";
        message+=state==Result::busy?L"Running":state==Result::ok?L"Closed":L"Unknown";
        int issues=0;
        for(auto& a:c.items)if(!engine.healthy(a.id)){message+=L"\nCheck folder for "+a.name+L" (slot "+std::to_wstring(a.id)+L")";issues++;}
        if(!issues)message+=L"\nProfile folders  —  "+std::to_wstring(c.items.size())+L" checked";
        message+=L"\n\nThis uses temporary folders. It cannot confirm your sign-in. For login prompts, open Riot and choose Check now in the selected account.";
        message+=vgDetails(readVanguard(),vgHistory,vgBefore,vgAfter);
        note(message,!test||!signedClient||issues);
    }
    void stopDownload(){
        download.stop();KillTimer(main.h,updateTimer);main.refresh();incomplete=0;
    }
    void startDownload(){
        if(download.active()){stopDownload();return;}
        if(!download.start(main.h)||!SetTimer(main.h,updateTimer,750,nullptr)){
            stopDownload();note(L"Could not open GitHub or watch Downloads. Use From file to select a signed Relay update.",true);
        }
        main.refresh();
    }
    void useDownload(const W& path,const Bytes& data,bool automatic){
        stopDownload();auto n=updates::verify(data);restore();
        if(!n){note(L"This is not a valid signed Relay update. Nothing was installed or removed.",true);return;}
        W hash=automatic?updates::fingerprint(data):W();
        auto cleanup=[&](){if(automatic)updates::removeExact(path,hash);};
        if(n<=releaseNumber){
            cleanup();
            if(n==releaseNumber)note(L"Relay "+updates::version()+L" is up to date.");
            else note(L"Relay "+updates::version()+L" is newer than this package. No change was made.");
            return;
        }
        if(!confirm(L"Install Relay "+updates::version(n)+L" and restart now?\n\nThe signature is verified. Your profiles and preferences will stay in place.",false)){
            cleanup();return;
        }
        stopChecks();
        if(updates::stage(data)){cleanup();DestroyWindow(main.h);return;}
        note(L"Could not prepare the update. Keep the app named Relay.exe in a writable local folder, outside the ZIP. The update file is still available.",true);
    }
    void updateTick(){
        if(!download.active())return;
        W path=download.find();
        if(!path.empty()){
            Bytes data;
            if(updates::load(path,data)){
                if(incomplete<4&&!updates::verify(data)){++incomplete;return;}
                bool owned=!download.before.count(filename(path));
                Busy lock(performing);useDownload(path,data,owned);return;
            }
        }
        if(GetTickCount64()>download.deadline){
            Busy lock(performing);stopDownload();restore();
            note(L"No completed Relay download was found. Sign in to GitHub in your browser or choose From file if you saved the update somewhere else.");
        }
    }
    void openDownload(){
        stopDownload();W file=pickFile(L"Choose a signed Relay package",L"Relay updates\0*.relayupdate\0\0");
        if(file.empty())return;
        Bytes data;
        if(updates::load(file,data))useDownload(file,data,false);
        else note(L"Could not read a complete local update file.",true);
    }
    void beginCleanup(const W& cmd){
        cleanup.begin(cmd.rfind(L"--cleanup=",0)==0?cmd.substr(10):W());
        if(cleanup.active()){cleanupTries=12;SetTimer(main.h,cleanupTimer,750,nullptr);}
    }
    void showFailure(Result r,bool created=false){
        if(c.pending){
            stopChecks();KillTimer(main.h,waitTimer);restore();
            note(L"Relay stopped during a switch. Exit Riot and restart Relay before opening the client again. See the recovery guide if Relay cannot restore your folders.",true);
            DestroyWindow(main.h);return;
        }
        collect();if(page==Page::waiting||created||!IsWindowVisible(main.h))home();
        restore();W why=explain(r);
        if(created)why+=L"\n\nThe new profile is saved. Choose it again to finish setup.";
        note(why,true);
    }
    void clearExit(){
        askedClients.clear();exitPlan.begin(false);relaunch.reset();
    }
    void cancelRequest(){
        KillTimer(main.h,waitTimer);gate.cancel();clearExit();gamePause={};restartOnly=false;
        if(!request.id){editing=request;view(Page::form);}else home();
        request={};
    }
    bool safeToClose(){
        return canClose()&&engine.healthy(c.current)&&engine.healthy(request.id)&&!c.pending;
    }
    void identifyClients(const RunningRiot& report){
        if(!canClose()||!report.canRequest()||exitPlan.forced)return;
        if(!askedClients.empty()){
            if(!covered(askedClients,report))exitPlan.status=ExitStatus::unverified;
            return;
        }
        if(exitPlan.status==ExitStatus::unverified)return;
        if(safeToClose())askedClients=clientExit::inspect(launcher(),report);
        if(askedClients.empty())exitPlan.status=ExitStatus::unverified;
    }
    void focusCancel(){
        main.clear();main.focus=cancelWait;main.refresh();
    }
    bool pausedForGame(GameOpen current,const RunningRiot* report=nullptr){
        if(gamePause.confirming)return true;
        GameOpen prior=gamePause.game;
        if(!gamePause.observe(current))return false;
        gate.clear=0;relaunch.reset();askedClients.clear();exitPlan.interrupt();
        if(gamePause.confirming){
            // The post-game question has no countdown. If Riot is still
            // open the explicit Force button doubles as the confirmation.
            KillTimer(main.h,waitTimer);
            if(report)identifyClients(*report);
            focusCancel();restore();
        }else if(gamePause.game!=prior)focusCancel();
        return true;
    }
    bool startWaitTimer(){
        if(SetTimer(main.h,waitTimer,500,nullptr))return true;
        cancelRequest();note(L"Could not start a wait. Exit Riot and try again.",true);return false;
    }
    void waitForExit(GameOpen game=GameOpen::none,const RunningRiot* first=nullptr){
        gate.waiting=true;gate.clear=0;
        if(page!=Page::waiting){
            gamePause={};clearExit();exitPlan.begin(canClose()&&(restartOnly||options.autoClose));
            vgStart=readVanguard();
            if(first&&game==GameOpen::none){
                if(!first->busy)exitPlan.status=ExitStatus::settling;
                else if(first->blocked)exitPlan.status=ExitStatus::blocked;
                else if(first->clients.empty())exitPlan.status=ExitStatus::helpers;
                else identifyClients(*first);
            }
            view(Page::waiting);restore();focusCancel();
        }
        if(game!=GameOpen::none)pausedForGame(game);
        if(!gamePause.confirming)startWaitTimer();
    }
    void forceOnce(){
        if(!canForce())return;
        if(gamePause.confirming){
            if(!gamePause.approve()||!startWaitTimer())return;
        }
        if(!exitPlan.authorizeOnce(GetTickCount64()))return;
        GameOpen late=GameOpen::none;
        auto result=safeToClose()?clientExit::forceClient(launcher(),askedClients,late)
                                 :clientExit::EndResult::unsafe;
        if(result==clientExit::EndResult::blocked){
            askedClients.clear();exitPlan.interrupt();exitPlan.status=ExitStatus::blocked;
        }
        if(result==clientExit::EndResult::unsafe)exitPlan.status=ExitStatus::unverified;
        if(result==clientExit::EndResult::denied)exitPlan.status=ExitStatus::denied;
        gate.clear=0;relaunch.reset();focusCancel();
        if(late!=GameOpen::none)pausedForGame(late);
    }
    void waitObservation(Result q,const RunningRiot& report){
        if(page!=Page::waiting||gamePause.confirming)return;
        if(q==Result::scanError){cancelRequest();restore();note(explain(q),true);return;}
        if(pausedForGame(report.game,&report))return;
        const auto prior=exitPlan.status;
        const bool hadButton=canForce();
        const auto ms=GetTickCount64();
        if(q==Result::ok){
            // Wait for every client/helper to vanish. Only query Vanguard
            // during this short settling period, never as a background poll.
            exitPlan.status=ExitStatus::settling;
            auto state=readVanguard();
            if(!relaunch.samples||state.service!=relaunch.last.service||state.driver!=relaunch.last.driver)
                main.refresh();
            auto next=relaunch.observe(ms,exitPlan.forced,vgStart,state);
            if(next==Relaunch::timeout){
                cancelRequest();restore();
                note(L"Vanguard is still changing state. Relay left your profile in place. Let Windows finish, then try again.",true);return;
            }
            if(gate.consume(q)&&next==Relaunch::ready){
                vgBefore=vgStart;vgAfter=state;vgHistory=true;finishRequest();return;
            }
        }else{
            gate.consume(q);relaunch.reset();
            if(canClose()){
                identifyClients(report);
                if(exitPlan.due(report,ms)){
                    GameOpen late=GameOpen::none;
                    auto result=safeToClose()?clientExit::askWindow(report,launcher(),askedClients,late)
                                             :CloseResult::unsafe;
                    exitPlan.record(result,ms);
                    if(late!=GameOpen::none){pausedForGame(late);return;}
                }
            }
        }
        if(hadButton!=canForce())focusCancel();
        else if(prior!=exitPlan.status)main.refresh();
    }
    void waitTick(){
        if(page!=Page::waiting||gamePause.confirming)return;
        RunningRiot report;auto q=checkRunning(&report);
        waitObservation(q,report);
    }
    void approveSwitch(){
        if(page!=Page::waiting||canForce()||!gamePause.approve())return;
        focusCancel();
        waitForExit();
        waitTick();
    }
    void launched(bool switched,bool wasWaiting){
        auto action=afterLaunch(options,switched,c.tray&&trayAdded,wasWaiting,true);
        request={};clearExit();gamePause={};restartOnly=false;
        if(action==AfterLaunch::quit){
            stopChecks();
            DestroyWindow(main.h);
            return;
        }
        if(c.detect){scansLeft=3;SetTimer(main.h,scanTimer,4000,nullptr);}
        if(action==AfterLaunch::hide)ShowWindow(main.h,SW_HIDE);
        if(!IsWindowVisible(main.h)&&!IsWindowVisible(fly.h))artCache.release();
    }
    void finishRequest(){
        if(gamePause.confirming||gamePause.game!=GameOpen::none)return;
        KillTimer(main.h,waitTimer);gate.cancel();clearExit();
        if(launcher().empty()||!localExecutable(launcher())){
            if(!browseForClient()){cancelRequest();restore();return;}
        }
        RiotLaunch start;
        if(!start.verify(launcher())){
            cancelRequest();restore();
            note(L"Relay could not confirm the Riot Games signature on RiotClientServices.exe. Check the location in Settings. Your profile was left in place.",true);return;
        }
        if(!request.id||request.id!=c.current||restartOnly){
            RunningRiot latest;auto status=checkRunning(&latest);
            if(status==Result::busy){waitForExit(latest.game,&latest);return;}
            if(status!=Result::ok){showFailure(status);return;}
            // Also handle manually closed clients. A service can still be
            // starting or stopping after the last client process has gone.
            if(canClose()&&readVanguard().transitioning()){
                waitForExit(GameOpen::none,&latest);return;
            }
        }
        const bool switchedProfile=changing();
        bool wasWaiting=page==Page::waiting,created=false;
        if(!request.id){
            if(c.items.empty()&&!diskTest(disk.root)){
                cancelRequest();restore();note(L"The temporary folder exchange failed. Check local disk access. Relay has not moved your Riot profile.",true);return;
            }
            Id newId=0;auto a=engine.addAccount(request,newId);
            if(a==Result::busy){waitForExit();return;}
            if(a!=Result::ok){showFailure(a);return;}
            request.id=newId;created=true;
        }
        Result switched=engine.select(request.id);
        if(switched!=Result::ok){showFailure(switched,created);return;}
        if(!matchesTag(c.get(c.current)->tags,filter))filter.clear();
        collect();home();
        if(!start.start()){
            restore();note(L"The profile is selected, but Windows could not start Riot. Use Open Riot to retry or check the location in Settings.",true);return;
        }
        launchedAt=GetTickCount64();justLaunched=c.current;
        launched(switchedProfile,wasWaiting);
    }
    void startRequest(Account a,bool restart=false){
        if(c.pending||page==Page::waiting)return;
        if(launchedAt&&GetTickCount64()-launchedAt<3200){
            if(a.id==justLaunched)return;
            restore();note(L"Riot is still starting. Give it a moment before switching again.");return;
        }
        stopChecks();stopDownload();gamePause={};request=std::move(a);
        restartOnly=restart&&request.id&&request.id==c.current;
        if(request.id&&request.id==c.current&&!restartOnly){finishRequest();return;}
        RunningRiot first;Result q=checkRunning(&first);
        if(q==Result::busy){waitForExit(first.game,&first);return;}
        if(q!=Result::ok){showFailure(q);return;}
        finishRequest();
    }
    W nameField(){
        wchar_t text[64]{};GetWindowTextW(edit,text,64);return trim(text);
    }
    void saveForm(){
        editing.name=nameField();
        if(!goodName(editing.name)){note(L"Enter a nickname using 1 to 30 characters. Keep passwords and codes in Riot.",true);SetFocus(edit);return;}
        if(!unique(c,editing.name,editing.id)){note(L"That nickname is already in use. Check archived accounts or choose another name.",true);SetFocus(edit);return;}
        wchar_t text[513]{};GetWindowTextW(tagEdit,text,513);
        auto error=parseTags(text,editing.tags.games,editing.tags);
        if(error!=TagError::none){
            note(error==TagError::tooMany?L"Use up to 8 custom tags per account. Game labels are separate.":
                 error==TagError::tooLong?L"Keep each tag to 24 characters or fewer. Separate tags with commas.":
                 L"Use plain text for custom tags. Separate them with commas.",true);
            SetFocus(tagEdit);return;
        }
        if(!editing.id){startRequest(editing);return;}
        Catalog next=c;auto a=next.find(editing.id);if(!a)return;
        a->name=editing.name;a->iconId=editing.iconId;a->region=editing.region;a->tags=editing.tags;
        if(store(next))home();
    }
    void setMark(bool verified){
        if(!editing.id)return;
        stopChecks();Catalog next=c;auto a=next.find(editing.id);if(!a)return;
        a->seen=Prompt::unknown;
        if(verified)a->verified=now();
        else if(notice(*a,now())!=Notice::none)a->verified=0;
        if(store(next)){
            detail=verified?L"Reminder set for 30 days from today.":L"Alert cleared. Relay has not verified your sign-in.";
            main.refresh();
        }
    }
    void turnPage(Surface& s,int amount){
        if(&s==&main&&page==Page::gallery){
            picker.turn(amount);s.clear();s.refresh();return;
        }
        int count=int(&s==&fly?trayRows.size():page==Page::archived?hiddenRows.size():rows.size());
        int num=(count+visibleRows-1)/visibleRows;
        if(num<2)return;
        s.offset=visibleRows*((num+amount+s.offset/visibleRows)%num);s.clear();s.refresh();
    }
    void act(Surface& s,int id){
        if(!id||performing||closing)return;
        Busy lock(performing);
        if(id==prev||id==next){turnPage(s,id==prev?-1:1);return;}
        if(&s==&fly)ShowWindow(fly.h,SW_HIDE);
        if(id==quit){DestroyWindow(main.h);return;}
        if(id==openApp){restore();return;}
        if(id==minimize){ShowWindow(main.h,SW_MINIMIZE);return;}
        if(id==closeApp){close();return;}
        if(id==cancelWait&&page==Page::waiting){cancelRequest();return;}
        if(page==Page::waiting){
            if(id==endClient){forceOnce();return;}
            if(id==confirmSwitch){approveSwitch();return;}
            return;
        }
        if(page==Page::gallery && &s==&main){
            if(id==back){leavePicker();return;}
            if(id==championTab||id==agentTab){
                picker.group(id==championTab?league:valorant);focusSearch();return;
            }
            if(id==searchField){SetFocus(queryEdit);return;}
            if(id==clearSearch){picker.search(L"");focusSearch();return;}
            if(id>=tileBase&&id<tileBase+Gallery::pageSize){
                if(auto* image=picker.slot(id-tileBase)){editing.iconId=image->id;leavePicker();}
            }else if(id>=colorBase&&id<colorBase+6){
                editing.iconId=Id(id-colorBase);leavePicker();
            }
            return;
        }
        if(id==filterTags&&page==Page::home){chooseFilter();return;}
        const auto& choices=&s==&fly?trayIds:ids;
        if(id>=pickBase&&id<pickBase+int(choices.size())){
            if(auto a=c.get(choices[id-pickBase]))startRequest(*a);
            return;
        }
        if(id>=editBase){
            int index=id-editBase;
            if(page==Page::archived&&index<int(hiddenIds.size())){
                Catalog next=c;next.find(hiddenIds[index])->hidden=false;
                if(store(next))view(Page::archived);
            }else if(page==Page::home&&index<int(ids.size())){
                editing=*c.get(ids[index]);view(Page::form);
                if(!engine.healthy(editing.id))detail=L"Profile folder unavailable. Use Check setup in Settings.";
            }
            return;
        }
        if(id==prefs){
            if(page==Page::form)editing.name=nameField();
            view(Page::settings);return;
        }
        if(id==back){
            if(page==Page::archived||page==Page::switching)view(Page::settings);
            else if(page==Page::settings&&c.items.empty())view(Page::form,true);
            else home();
            return;
        }
        if(id==trayToggle&&page==Page::home){
            Catalog next=c;next.tray=!next.tray;
            if(store(next)){
                ensureTray();
                if(c.tray&&!trayAdded)note(L"The notification area is unavailable. Relay will stay accessible on the taskbar.",true);
            }
            return;
        }
        if(id==add){
            if(c.items.size()>=limit){note(L"This version supports 50 local profiles, including archived ones.");return;}
            editing={};editing.iconId=Id(c.items.size()%6);
            editing.region=c.items.size()==1&&c.items.front().region==0?1:0;
            view(Page::form);return;
        }
        if(page==Page::form){
            if(id==save){saveForm();return;}
            if(id==field||id==tagField){SetFocus(id==field?edit:tagEdit);return;}
            if(id==gameBase||id==gameBase+1)editing.tags.games^=1u<<(id-gameBase);
            if(id==chooseIcon){
                picker.open(editing.iconId,editing.tags.games);view(Page::gallery);return;
            }
            if(id>=regionBase&&id<regionBase+5)editing.region=id-regionBase;
            if(id==runCheck&&editing.id==c.current&&!scanning)check(true);
            if(id==markMfa||id==clearMark)setMark(id==markMfa);
            if(id==archive&&editing.id&&editing.id!=c.current&&
                confirm(L"Archive "+editing.name+L"? Your profile folder stays on this PC. Restore it from Settings.")){
                Catalog next=c;next.find(editing.id)->hidden=true;
                if(store(next))home();
            }
            main.refresh();return;
        }
        if(page==Page::switching){
            if(id==restartRiot){
                if(auto* current=c.get(c.current))startRequest(*current,true);
                return;
            }
            SwitchPrefs next=options;
            if(id==manualMode||id==automaticMode)next.autoClose=id==automaticMode;
            else if(id==stayMode||id==quitMode)next.quitAfter=id==quitMode;
            else return;
            if(next.autoClose==options.autoClose&&next.quitAfter==options.quitAfter)return;
            if(!disk.savePrefs(next)){note(L"Could not save switching options. The previous choices are still active.",true);return;}
            options=next;main.refresh();return;
        }
        if(page!=Page::settings)return;
        if(id==switchOptions){view(Page::switching);return;}
        if(id==updateNow){startDownload();return;}
        if(id==updateFile){openDownload();return;}
        if(id==browse){browseForClient();return;}
        if(id==selfTest){diagnostics();return;}
        if(id==showArchive){view(Page::archived);return;}
        if(id==detectToggle){
            auto next=c;next.detect=!next.detect;
            if(store(next)&&!c.detect)stopChecks();
            return;
        }
        Catalog next=c;
        if(id>=themeBase&&id<themeBase+3)next.theme=id-themeBase;
        else if(id>=swatchBase&&id<swatchBase+8)next.accent=swatches[id-swatchBase];
        else if(id==customColor){
            CHOOSECOLORW d{};d.lStructSize=sizeof(d);d.hwndOwner=main.h;
            d.Flags=CC_FULLOPEN|CC_RGBINIT;d.lpCustColors=custom;d.rgbResult=native(c.accent);
            if(!ChooseColorW(&d))return;
            next.accent=fromNative(d.rgbResult);
        }else return;
        if(store(next))applyTheme();
    }
    void close(){
        if(page==Page::waiting)cancelRequest();
        if(trayAdded&&c.tray){ShowWindow(fly.h,SW_HIDE);ShowWindow(main.h,SW_HIDE);}
        else DestroyWindow(main.h);
    }
    void keys(Surface& s,WPARAM key,int input){
        if(performing)return;
        if(key==VK_ESCAPE){
            if(&s==&fly)ShowWindow(fly.h,SW_HIDE);
            else if(page==Page::waiting)act(s,cancelWait);
            else if(page==Page::home||(page==Page::form&&c.items.empty()))close();
            else act(s,back);
            return;
        }
        if(key==VK_RETURN||key==VK_SPACE){
            if(input==searchField){
                if(picker.slot(0))act(s,tileBase);
            }else if(input)act(s,save);
            else if(s.focus)act(s,s.focus);
            else if(&s==&main&&page==Page::form)act(s,save);
            return;
        }
        bool reverse=key==VK_UP||key==VK_LEFT||(key==VK_TAB&&GetKeyState(VK_SHIFT)<0);
        std::vector<int> order;
        for(auto& h:s.hits){
            if(&s==&main&&page==Page::form){
                if(h.id==regionBase)order.push_back(field);
                if(h.id==chooseIcon)order.push_back(tagField);
            }
            order.push_back(h.id);
        }
        if(order.empty())return;
        auto it=std::find(order.begin(),order.end(),input?input:s.focus);
        int n=int(order.size());int i=it==order.end()?(reverse?n-1:0):(int(it-order.begin())+(reverse?-1:1)+n)%n;
        s.focus=order[i];SetFocus(s.focus==field?edit:s.focus==tagField?tagEdit:s.focus==searchField?queryEdit:s.h);s.refresh();
    }
    bool pretranslate(const MSG& m){
        if(m.message!=WM_KEYDOWN||!ready||performing)return false;
        if(m.hwnd!=edit&&m.hwnd!=tagEdit&&m.hwnd!=queryEdit&&m.hwnd!=main.h&&m.hwnd!=fly.h)return false;
        int text=m.hwnd==edit?field:m.hwnd==tagEdit?tagField:m.hwnd==queryEdit?searchField:noAction;WPARAM k=m.wParam;
        if(page==Page::gallery&&m.hwnd!=fly.h){
            if(k==VK_PRIOR||k==VK_NEXT){turnPage(main,k==VK_PRIOR?-1:1);return true;}
            if(k=='F'&&(GetKeyState(VK_CONTROL)&0x8000)){focusSearch();return true;}
        }
        if(k==VK_TAB||k==VK_RETURN||k==VK_ESCAPE||(!text&&(k==VK_SPACE||k==VK_UP||k==VK_DOWN||k==VK_LEFT||k==VK_RIGHT))){
            if(!(m.lParam&(1<<30))||k==VK_TAB)keys(m.hwnd==fly.h?fly:main,k,text);
            return true;
        }
        if(text&&k=='A'&&(GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(m.hwnd,EM_SETSEL,0,-1);return true;}
        return false;
    }
    void onTimer(UINT_PTR timer){
        if(performing||closing)return;
        if(timer==waitTimer&&page==Page::waiting){
            Busy lock(performing);waitTick();
        }else if(timer==scanTimer){
            KillTimer(main.h,timer);if(scansLeft>0){--scansLeft;check(false);}
        }else if(timer==scanLimit)checked(generation,Prompt::unknown,true);
        else if(timer==updateTimer)updateTick();
        else if(timer==cleanupTimer){
            if(cleanup.attempt()||--cleanupTries<=0)KillTimer(main.h,timer);
        }
    }
    LRESULT route(HWND h,UINT msg,WPARAM w,LPARAM l){
        bool isFly=h==fly.h;Surface& s=isFly?fly:main;
        if(explorerRestart&&msg==explorerRestart&&!isFly){trayAdded=false;ensureTray();return 0;}
        switch(msg){
        case WM_ERASEBKGND:return 1;
        case WM_SHOWWINDOW:
            if(!w&&ready&&!IsWindowVisible(isFly?main.h:fly.h))artCache.release();
            break;
        case WM_PAINT:if(ready){paint(s);return 0;}break;
        case WM_ACTIVATE:
            if(isFly&&LOWORD(w)==WA_INACTIVE)ShowWindow(h,SW_HIDE);
            if(!isFly&&ready&&LOWORD(w)!=WA_INACTIVE&&!performing)collect();
            break;
        case WM_DPICHANGED:
            if(ready&&!isFly){
                auto r=reinterpret_cast<RECT*>(l);
                SetWindowPos(h,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
                resize();
            }
            return 0;
        case WM_DISPLAYCHANGE:if(ready&&!isFly&&!IsIconic(h))resize();break;
        case WM_NCHITTEST:
            if(!isFly&&ready){
                POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
                if(pt.y>=0&&pt.y<s.px(56)&&pt.x>=0&&pt.x<s.px(371))return HTCAPTION;
            }
            break;
        case WM_NCLBUTTONDBLCLK:if(w==HTCAPTION)return 0;break;
        case WM_MOUSEMOVE:{
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);
            int id=s.at(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(s.hover!=id){s.hover=id;s.refresh();}
            return 0;
        }
        case WM_SETCURSOR:
            if(LOWORD(l)==HTCLIENT){SetCursor(LoadCursorW(nullptr,s.hover?IDC_HAND:IDC_ARROW));return TRUE;}
            break;
        case WM_MOUSELEAVE:s.hover=0;s.refresh();return 0;
        case WM_LBUTTONDBLCLK:
            // A double-click on a profile must never accept a new force
            // action at the same position. Distinct clicks stay immediate.
            if(page==Page::waiting&&s.at(GET_X_LPARAM(l),GET_Y_LPARAM(l))==endClient)return 0;
            [[fallthrough]];
        case WM_LBUTTONDOWN:
            if(!ready||performing)return 0;
            s.pressed=s.at(GET_X_LPARAM(l),GET_Y_LPARAM(l));s.focus=0;
            SetFocus(h);SetCapture(h);s.refresh();return 0;
        case WM_CAPTURECHANGED:s.pressed=0;return 0;
        case WM_LBUTTONUP:{
            int id=s.pressed;s.pressed=0;
            if(GetCapture()==h)ReleaseCapture();
            if(id&&s.at(GET_X_LPARAM(l),GET_Y_LPARAM(l))==id)act(s,id);
            return 0;
        }
        case WM_MOUSEWHEEL:
            if(isFly||page==Page::home||page==Page::archived||page==Page::gallery)turnPage(s,GET_WHEEL_DELTA_WPARAM(w)>0?-1:1);
            return 0;
        case WM_COMMAND:
            if(page==Page::gallery&&reinterpret_cast<HWND>(l)==queryEdit&&HIWORD(w)==EN_CHANGE){
                wchar_t query[65]{};GetWindowTextW(queryEdit,query,65);
                picker.search(query);main.clear();main.refresh();return 0;
            }
            if((reinterpret_cast<HWND>(l)==edit||reinterpret_cast<HWND>(l)==tagEdit||reinterpret_cast<HWND>(l)==queryEdit)&&(HIWORD(w)==EN_SETFOCUS||HIWORD(w)==EN_KILLFOCUS))main.refresh();
            break;
        case WM_CTLCOLOREDIT:
            if(reinterpret_cast<HWND>(l)==edit||reinterpret_cast<HWND>(l)==tagEdit||reinterpret_cast<HWND>(l)==queryEdit){
                auto dc=reinterpret_cast<HDC>(w);SetTextColor(dc,native(hi));SetBkColor(dc,native(panel));
                return reinterpret_cast<LRESULT>(editBg);
            }
            break;
        case WM_TIMER:onTimer(w);return 0;
        case WM_TIMECHANGE:if(ready&&!isFly)collect();return 0;
        case WM_CLOSE:
            if(isFly)ShowWindow(h,SW_HIDE);
            else if(!performing)close();
            return 0;
        case WM_DESTROY:
            if(!isFly){
                closing=true;ready=false;clearExit();
                cleanup.attempt();
                if(trayAdded)Shell_NotifyIconW(NIM_DELETE,&tray);
                trayAdded=false;
                if(fly.h&&IsWindow(fly.h))DestroyWindow(fly.h);
                PostQuitMessage(0);
            }
            return 0;
        case showExisting:if(ready&&!performing)restore();return 0;
        case trayCallback:
            if(LOWORD(l)==NIN_SELECT||LOWORD(l)==NIN_KEYSELECT||LOWORD(l)==WM_CONTEXTMENU||
               (tray.uVersion!=NOTIFYICON_VERSION_4&&(LOWORD(l)==WM_LBUTTONUP||LOWORD(l)==WM_RBUTTONUP)))popup();
            return 0;
        case PromptResult:checked(w,Prompt(l));return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        App* a=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            a=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));
        }
        return a?a->route(h,msg,w,l):DefWindowProcW(h,msg,w,l);
    }
    bool init(HINSTANCE module,const W& base){
        if(!disk.setup(base)){
            if(HWND other=FindWindowW(winClass,titleText)){
                DWORD pid=0;GetWindowThreadProcessId(other,&pid);AllowSetForegroundWindow(pid);
                PostMessageW(other,showExisting,0,0);return false;
            }
            note(L"Relay needs a writable local Windows profile on a fixed drive. Another session may already be using Relay. Close it and try again.",true);return false;
        }
        if(!disk.read(c)){
            note(L"Relay cannot validate its local account list. All Riot profiles were left in place. See the recovery guide before changing any folders.",true);return false;
        }
        if(c.pending){
            Result r=engine.recover();
            if(r!=Result::ok){
                note(L"Relay found an interrupted switch. Exit Riot, then restart Relay. If this persists, leave the folders intact and follow the recovery guide.",true);return false;
            }
            note(L"Relay reconciled an interrupted switch. The selected folder is now "+c.get(c.current)->name+L". Check the account inside Riot before playing.");
        }
        if(!disk.readPrefs(options))
            note(L"Relay could not read switching options. Automatic closing is off. Save your choices again in Settings.",true);
        automaticPath=autoPath();applyTheme();
        for(int i=0;i<16;i++)custom[i]=native(swatches[i%8]);
        small=static_cast<HICON>(LoadImageW(module,MAKEINTRESOURCEW(101),IMAGE_ICON,
             GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR));
        large=static_cast<HICON>(LoadImageW(module,MAKEINTRESOURCEW(101),IMAGE_ICON,48,48,LR_DEFAULTCOLOR));
        WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.style=CS_DBLCLKS;wc.lpfnWndProc=proc;wc.hInstance=module;
        wc.hIcon=large;wc.hIconSm=small;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=winClass;
        if(!RegisterClassExW(&wc))return false;
        main.h=CreateWindowExW(WS_EX_APPWINDOW,winClass,titleText,
           WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,0,0,width,470,nullptr,nullptr,module,this);
        if(!main.h)return false;
        fly.h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,winClass,L"Relay quick switch",
            WS_POPUP,0,0,trayW,200,nullptr,nullptr,module,this);
        if(!fly.h)return false;
        edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_LEFT|ES_AUTOHSCROLL|WS_TABSTOP,0,0,0,0,main.h,
            reinterpret_cast<HMENU>(1001),module,nullptr);
        tagEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_LEFT|ES_AUTOHSCROLL|WS_TABSTOP,0,0,0,0,main.h,
            reinterpret_cast<HMENU>(1002),module,nullptr);
        queryEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_LEFT|ES_AUTOHSCROLL|WS_TABSTOP,0,0,0,0,main.h,
            reinterpret_cast<HMENU>(1003),module,nullptr);
        if(!edit||!tagEdit||!queryEdit)return false;
        SendMessageW(queryEdit,EM_SETLIMITTEXT,64,0);
        SendMessageW(edit,EM_SETLIMITTEXT,30,0);
        SendMessageW(tagEdit,EM_SETLIMITTEXT,512,0);
        int round=2;
        for(HWND h:{main.h,fly.h})DwmSetWindowAttribute(h,33,&round,sizeof(round));
        explorerRestart=RegisterWindowMessageW(L"TaskbarCreated");
        applyTheme();collect();home();resize(true);ready=true;
        ShowWindow(main.h,SW_SHOWNORMAL);UpdateWindow(main.h);
        if(page==Page::form)SetFocus(edit);
        ensureTray();return true;
    }
    int run(){
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0){
            if(pretranslate(msg))continue;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        return int(msg.wParam);
    }
    ~App(){
        if(main.h&&IsWindow(main.h))DestroyWindow(main.h);
        if(editFont)DeleteObject(editFont);
        if(editBg)DeleteObject(editBg);
        if(small)DestroyIcon(small);
        if(large)DestroyIcon(large);
    }
};
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR cmd,int){
    using namespace relay;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    W arg=cmd?cmd:L"";
    if(arg.rfind(L"--apply=",0)==0){
        if(updates::apply(arg.substr(8)))return 0;
        MessageBoxW(nullptr,L"Relay could not complete the update. Check that the folder is writable and restart Relay. The update does not touch your accounts.",titleText,MB_ICONWARNING);
        return 2;
    }
    auto co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    if(arg==L"--self-test"){
        bool ok=diskTest(localData());if(SUCCEEDED(co))CoUninitialize();return ok?0:2;
    }
    Gdiplus::GdiplusStartupInput in;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&in,nullptr)!=Gdiplus::Ok){
        MessageBoxW(nullptr,L"Windows could not start GDI+.",titleText,MB_ICONERROR);return 1;
    }
    int result=0;
    {App app;if(app.init(instance,localData())){app.beginCleanup(arg);result=app.run();}}
    Gdiplus::GdiplusShutdown(token);
    if(SUCCEEDED(co))CoUninitialize();
    return result;
}
