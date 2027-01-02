#include "PlusNotice.hpp"
#include "PlusU1Target.hpp"
#include "OrcaPlusTheme.hpp"
#include <wx/process.h>
#pragma once
#include "OrcaPlusWorkspace.hpp"
#include "OrcaPlusAlerts.hpp"
#include "DeviceCore/DevManager.h"
#include "DeviceManager.hpp"
#include "HMS.hpp"
#include <wx/webview.h>
#include <wx/mstream.h>
#include <wrl.h>
#include <WebView2.h>
#include <wx/stdpaths.h>
#include "Tab.hpp"
#include "OrcaPlusGrid.hpp"
#include "OrcaPlusPreview.hpp"
#include "OrcaPlusBoard.hpp"
#include <wx/textdlg.h>
#include <wx/uri.h>
#include <shellapi.h>
#include <wx/log.h>
#include <wx/timer.h>
#include <wx/weakref.h>

namespace Slic3r::GUI {
// Keep all project and printer work in Orca's own notebook. Only web tabs
// own an extra view. Never retain a MachineObject across event-loop turns.
class PlusTabs final : public CenteredTitle {
    struct TabEntry {
        wxString label;
        std::string device;
        wxString url;
        wxWeakRef<wxWebView> web;
        int progress = -1;
        bool online = false;
        wxString model;
        HWND peer=nullptr;
        wxBitmap shot;
        bool overview=false;
        HWND appHost=nullptr,appHandle=nullptr;
        wxString appDomain;
        wxWeakRef<wxPanel> webPane;
        std::shared_ptr<void> shotMap;
    };
    MainFrame* frame;
    wxTimer timer; bool installed=false;
    std::vector<TabEntry> tabs{TabEntry{}};
    int active = 0, first = 0, hover = -1;
    wxRect add,splitBtn,cameraBtn;
    bool splitMode=false;
    std::vector<wxRect> bounds;
    wxWindow* splitBase=nullptr;
    wxPanel* splitArea=nullptr;
    wxSize priorMinimum;
    HWND priorOwner=nullptr;
    bool clipped=false;
    HWND focusedPane=nullptr;
    HANDLE profileMap=nullptr;
    void* profileView=nullptr;
    wxRect pendingPane;
    bool paneQueued=false;
    wxWindow* workspace() const {
        if(splitBase)return splitBase;
        auto* root = frame->GetSizer();
        if (!root || root->GetItemCount() < 2) return nullptr;
        auto* content = root->GetItem(size_t(1))->GetSizer();
        if (!content || !content->GetItemCount()) return nullptr;
        return content->GetItem(size_t(0))->GetWindow();
    }
    wxString group,localLabel;
    ATOM caption=0;
    ULONGLONG launchedAt=0;
    wxString pendingPrinter,pendingDocument;
    long childPid=0;
    wxRect loading;
    HANDLE launchGate=nullptr;
    void releaseGate(){if(launchGate){CloseHandle(launchGate);launchGate=nullptr;}}
    int projectCount()const{
        return 1+int(std::count_if(tabs.begin(),tabs.end(),[](const TabEntry& t){return t.peer!=nullptr;}));
    }
    void finishLaunch(const wxString& error={}){
        if(launchedAt)BOOST_LOG_TRIVIAL(info)<<"Orca PLUS tab: total "<<(GetTickCount64()-launchedAt)<<" ms, success="<<error.empty();
        releaseGate();timer.Start(350);pendingPrinter.clear();pendingDocument.clear();launchedAt=0;childPid=0;loading=wxRect();
        arrange();Refresh(false);
        if(quitAfterLaunch){quitAfterLaunch=false;CallAfter([this]{closeAll();});return;}
        if(!error.empty() && !frame->IsBeingDeleted())plusNotice(error,"Orca PLUS",wxOK|wxICON_WARNING,frame);
    }
    class LaunchStep final:public wxProcess{
        wxWeakRef<PlusTabs> owner;
        bool preparing;
    public:
        LaunchStep(PlusTabs* t,bool prep):wxProcess(),owner(t),preparing(prep){if(prep)Redirect();}
        void OnTerminate(int pid,int status) override{
            if(owner && !owner->IsBeingDeleted() && !owner->frame->IsBeingDeleted() && owner->launchedAt){
                if(preparing){
                    wxString path;
                    if(!status && GetInputStream()){
                        wxStringOutputStream output(&path,wxConvUTF8);GetInputStream()->Read(output);
                    }
                    if(path.empty() || !wxFileExists(path+"/OrcaSlicer.conf"))
                        owner->finishLaunch("Could not prepare the printer profile. Check the PLUS data folder.");
                    else owner->startProject(path);
                }else if(owner->childPid==pid){
                    owner->finishLaunch(wxString::Format("Printer project exited before opening (code %d).",status));
                }
            }
            delete this;
        }
    };
    void startProject(const wxString& folder){
        wxExecuteEnv env;
        if(!wxGetEnvMap(&env.env)){finishLaunch("Could not read the environment.");return;}
        wxString exe=wxStandardPaths::Get().GetExecutablePath();
        env.cwd=wxFileName(exe).GetPath();
        env.env["ORCA_PLUS_GROUP"]=group;
        if(!env.env.count("ORCA_PLUS_ORIGINAL_PROFILE"))env.env["ORCA_PLUS_ORIGINAL_PROFILE"]=wxString::FromUTF8(data_dir());
        env.env["ORCA_PLUS_APP_LIST"]=configFile();
        env.env["ORCA_PLUS_FROM"]=wxString::Format("%llu",(unsigned long long)(UINT_PTR)frame->GetHandle());
        wxFileName parent=wxFileName::DirName(folder);parent.RemoveLastDir();
        env.env["ORCA_PLUS_SESSION_ROOT"]=parent.GetPath();
        env.env["ORCA_PLUS_PRESET"]=pendingPrinter;
        auto* watcher=new LaunchStep(this,false);
        const wchar_t* args[]={exe.wc_str(),L"--datadir",folder.wc_str(),pendingDocument.empty()?nullptr:pendingDocument.wc_str(),nullptr};
        BOOST_LOG_TRIVIAL(info)<<"Orca PLUS tab: profile ready after "<<(GetTickCount64()-launchedAt)<<" ms";
        childPid=wxExecute(args,wxEXEC_ASYNC,watcher,&env);
        BOOST_LOG_TRIVIAL(info)<<"Orca PLUS tab: new printer PID "<<childPid;
        if(childPid<=0){delete watcher;finishLaunch("Could not start Orca PLUS.");}
        else {
            // The launcher tab may close before the child. Watch the actual editor process.
            wxString py=plusPython(),script=wxString::FromUTF8(resources_dir())+"/orca_plus/printer_tab.py";
            wxString pid=wxString::Format("%lu",static_cast<unsigned long>(childPid));
            const wchar_t* cleanup[]={py.wc_str(),L"-I",script.wc_str(),L"--watch",folder.wc_str(),pid.wc_str(),nullptr};
            if(wxExecute(cleanup,wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE,nullptr,&env)<=0)
                BOOST_LOG_TRIVIAL(warning)<<"Orca PLUS: printer session cleanup deferred";
        }
    }
    static ULONGLONG projectOrder(HWND hwnd){
        return (ULONGLONG)(UINT_PTR)GetPropW(hwnd,L"OrcaPLUS.Order");
    }
    static bool switchProject(HWND source,HWND target){
        if(!IsWindow(source) || !IsWindow(target) || source==target || !IsWindowEnabled(source))return false;
        WINDOWPLACEMENT pos{};pos.length=sizeof(pos);
        if(!GetWindowPlacement(source,&pos))return false;
        pos.flags=0;pos.showCmd=IsZoomed(source)?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
        WINDOWPLACEMENT before{};before.length=sizeof(before);
        if(GetWindowPlacement(target,&before) && EqualRect(&before.rcNormalPosition,&pos.rcNormalPosition)
            && !!IsZoomed(target)==!!IsZoomed(source)){
            ::ShowWindow(target,SW_SHOWNA);
        }else if(!SetWindowPlacement(target,&pos))return false;
        if(!IsWindowVisible(target))return false;
        RemovePropW(target,L"OrcaPLUS.Parked");
        HWND popup=GetLastActivePopup(target);
        SetForegroundWindow(popup && IsWindowVisible(popup)?popup:target);
        // Keep the previous printer visible until the incoming frame has painted.
        RedrawWindow(target,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        SendMessageTimeoutW(target,WM_NULL,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,80,nullptr);
        SetPropW(source,L"OrcaPLUS.Parked",(HANDLE)(UINT_PTR)GetTickCount64());
        ShowWindowAsync(source,SW_HIDE);
        return true;
    }
    void recoverProject(HWND self){
        if(IsWindowVisible(self)){
            RemovePropW(self,L"OrcaPLUS.Parked");return;
        }
        auto parked=(UINT_PTR)GetPropW(self,L"OrcaPLUS.Parked");
        if(!parked)return;
        // The last visible project may have closed or crashed.
        for(auto& t:tabs)if(t.peer && GetPropW(t.peer,group.wc_str())){
            if(IsWindowVisible(t.peer))return;
            auto other=(UINT_PTR)GetPropW(t.peer,L"OrcaPLUS.Parked");
            if(other>parked || (other==parked && projectOrder(t.peer)>projectOrder(self)))return;
        }
        RemovePropW(self,L"OrcaPLUS.Parked");
        ::ShowWindow(self,IsZoomed(self)?SW_SHOWMAXIMIZED:SW_SHOWNORMAL);
        SetForegroundWindow(self);
    }
    bool initialPreset=false;
    ULONGLONG nextPeerScan=0;
    void syncProjects(bool periodic=false){
        if(!installed || !wxGetApp().preset_bundle || frame->IsBeingDeleted())return;
        if(group.empty() && !wxGetEnv("ORCA_PLUS_GROUP",&group))
            group=wxString::Format("OrcaPLUS.%lu.%llu",GetCurrentProcessId(),GetTickCount64());
        plusConversation().connect(group);
        auto hwnd=(HWND)frame->GetHandle();
        if(!initialPreset){
            wxString requested;
            initialPreset=true;
            SetPropW(hwnd,L"OrcaPLUS.TabBar",(HANDLE)GetHandle());
            auto mapName=wxString::Format("OrcaPLUS.Profile.%lu",GetCurrentProcessId());
            profileMap=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,4096*sizeof(wchar_t),mapName.wc_str());
            if(profileMap){
                profileView=MapViewOfFile(profileMap,FILE_MAP_WRITE,0,0,4096*sizeof(wchar_t));
                if(profileView)wcsncpy_s((wchar_t*)profileView,4096,wxString::FromUTF8(data_dir()).wc_str(),_TRUNCATE);
            }
            if(GetEnvironmentVariableW(L"ORCA_PLUS_PRIMARY",nullptr,0) || GetEnvironmentVariableW(L"ORCA_PLUS_GROUP",nullptr,0))SetPropW(hwnd,L"OrcaPLUS.PrimaryTabs",(HANDLE)GetHandle());
            FILETIME started={},finished={},kernel={},user={};
            GetProcessTimes(GetCurrentProcess(),&started,&finished,&kernel,&user);
            auto order=(ULONGLONG(started.dwHighDateTime)<<32)|started.dwLowDateTime;
            SetPropW(hwnd,L"OrcaPLUS.Order",(HANDLE)(UINT_PTR)order);
            if(wxGetEnv("ORCA_PLUS_PRESET",&requested) && !requested.empty()){
                auto& printers=wxGetApp().preset_bundle->printers;
                std::string name=requested.ToStdString(wxConvUTF8);
                if(printers.find_preset(name,false) && printers.get_selected_preset().name!=name)
                    if(auto* tab=wxGetApp().get_tab(Preset::TYPE_PRINTER))tab->select_preset(name);
                if(printers.get_selected_preset().name!=name)plusNotice("Could not load "+requested,"Orca PLUS",wxOK|wxICON_WARNING,frame);
            }
        }
        if(localLabel!=tabs[0].label || !caption){
            ATOM next=GlobalAddAtomW(tabs[0].label.Left(120).wc_str());
            if(next){
                SetPropW(hwnd,group.wc_str(),(HANDLE)(UINT_PTR)next);
                if(caption)GlobalDeleteAtom(caption);
                caption=next;localLabel=tabs[0].label;
            }
        }
        for(int i=int(tabs.size())-1;i>0;--i)if(tabs[i].peer && !GetPropW(tabs[i].peer,group.wc_str())){
            tabs.erase(tabs.begin()+i);if(active>i)--active;Refresh(false);
        }
        auto scanTime=GetTickCount64();
        if(periodic && !launchedAt && scanTime<nextPeerScan)return;
        nextPeerScan=scanTime+1000;
        EnumWindows([](HWND w,LPARAM ctx)->BOOL{
            auto* self=reinterpret_cast<PlusTabs*>(ctx);
            if(w==(HWND)self->frame->GetHandle())return TRUE;
            auto id=(ATOM)(UINT_PTR)GetPropW(w,self->group.wc_str());
            wchar_t name[256]={};
            if(!id || !GlobalGetAtomNameW(id,name,256))return TRUE;
            for(auto& t:self->tabs)if(t.peer==w){
                if(t.label!=name){t.label=name;self->Refresh(false);}
                return TRUE;
            }
            TabEntry entry;entry.label=name;entry.peer=w;
            self->tabs.push_back(entry);self->Refresh(false);return TRUE;
        },reinterpret_cast<LPARAM>(this));
        syncApps();recoverProject(hwnd);
    }
    void newPrinter(const wxString& preset,wxString document={}){
        if(launchedAt)return;
        syncProjects();
        if(group.empty())return;
        launchGate=CreateEventW(nullptr,TRUE,FALSE,(group+".Launch").wc_str());
        if(!launchGate || GetLastError()==ERROR_ALREADY_EXISTS){releaseGate();return;}
        syncProjects();
        if(projectCount()>=4){
            releaseGate();
            PlusDropdown::Choices info;
            info.push_back({"Four printer tabs are open"});
            info.push_back({"Close a printer tab first.",[]{}});
            auto pt=ClientToScreen(wxPoint(add.x,GetClientSize().y));
            auto* notice=new PlusDropdown(this,pt,"Orca PLUS",std::move(info),245,1);notice->disablePin();
            return;
        }
        timer.Start(120);
        wxString py=plusPython(),script=wxString::FromUTF8(resources_dir())+"/orca_plus/printer_tab.py";
        wxString root;
        if(!wxGetEnv("ORCA_PLUS_ORIGINAL_PROFILE",&root)||root.empty()||!wxFileExists(root+"/OrcaSlicer.conf"))
            root=wxString::FromUTF8(data_dir());
        wxString account;
        if(auto* agent=wxGetApp().getAgent())account=wxString::FromUTF8(agent->get_user_id());
        const wchar_t* args[]={py.wc_str(),L"-I",script.wc_str(),L"--prepare",root.wc_str(),preset.wc_str(),account.empty()?nullptr:account.wc_str(),nullptr};
        auto* prep=new LaunchStep(this,true);
        launchedAt=GetTickCount64();pendingPrinter=preset;pendingDocument=document;Refresh(false);
        if(!wxFileExists(py) || !wxFileExists(script) || wxExecute(args,wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE,prep)<=0){
            delete prep;finishLaunch("Could not prepare the profile. Check Python and printer_tab.py.");
        }
    }
    int tabDrag=-1;wxPoint dragOrigin;
    void arrange() {
        int n = int(tabs.size()), w = GetClientSize().x;
        int top=std::max(0,(GetClientSize().y-FromDIP(40))/2);
        splitBtn=wxRect(0,top,FromDIP(40),FromDIP(40));
        cameraBtn=splitBtn;cameraBtn.Offset(FromDIP(45),0);
        int start=FromDIP(90);
        int available = std::max(0,w-start-FromDIP(49)-(launchedAt?FromDIP(64):0));
        int count = std::min(n,std::max(1,available/FromDIP(100)));
        int pitch = std::min(FromDIP(236)+FromDIP(5),available/count);
        first = std::clamp(first,0,n-count);
        std::vector<std::pair<ULONGLONG,int>> order;
        for(int i=0;i<n;++i){
            auto h=printerAt(i);
            ULONGLONG stamp=tabs[i].overview?0:rankOf(h)?ULONGLONG(rankOf(h)):h?projectOrder(h):
                tabs[i].appHandle?(ULONGLONG)(UINT_PTR)GetPropW(tabs[i].appHandle,L"OrcaPLUS.AppOrder"):~ULONGLONG(0);
            order.emplace_back(stamp,i);
        }
        std::sort(order.begin(),order.end());
        std::stable_partition(order.begin(),order.end(),[&](const auto& entry){return printerAt(entry.second)!=nullptr;});
        int current=0;for(int j=0;j<n;++j)if(order[j].second==active)current=j;
        if(current<first)first=current;
        if(current>=first+count)first=current-count+1;
        bounds.assign(n,wxRect());
        for (int i=0;i<count;++i)
            bounds[order[first+i].second]=wxRect(start+i*pitch,top,std::max(0,pitch-FromDIP(5)),GetClientSize().y-top);
        loading=wxRect(start+pitch*count,top,launchedAt?FromDIP(64):0,FromDIP(40));
        add=wxRect(loading.x+loading.width,top,FromDIP(40),FromDIP(40));
    }
    int hit(wxPoint p) const {
        if(splitBtn.Contains(p))return int(tabs.size())+1;
        if(cameraBtn.Contains(p))return int(tabs.size())+2;
        if (add.Contains(p)) return int(tabs.size());
        for (size_t i=0;i<bounds.size();++i) if (bounds[i].Contains(p)) return int(i);
        return -1;
    }
    void install() { if (!installed && !frame->IsBeingDeleted() && frame->m_tabpanel && frame->GetSizer() && frame->plater() && frame->IsShown()) { installed=true; new PlusWorkspace(frame,frame->m_tabpanel,[this](bool all){if(all)closeAll();else closeProject(true);},[this](bool b){if(splitMode)endSplit();if(b)append({"MakerWorld",{},"https://makerworld.com/"});else append({"Orca Cloud",{},"https://cloud.orcaslicer.com"});}); } }
    struct PrinterState {
        ULONGLONG started=0, pending=0;
        bool bad=false, warned=false, cancelled=false;
        int code=0;
    };
    std::map<std::string,PrinterState> previous;
    ULONGLONG pollAt=0;
    unsigned alertSequence=0;
    void checkAlerts(){
        const auto now=GetTickCount64();
        if(now<pollAt)return;
        pollAt=now+1000;
        auto* manager=wxGetApp().getDeviceManager();
        if(!manager || !wxGetApp().app_config)return;
        for(const auto& record:manager->get_my_machine_list()){
            auto* m=record.second;
            if(!m || !m->is_online())continue;
            auto& state=previous[record.first];
            const auto& status=m->print_status;
            const bool cancelled=status=="CANCELLED" || status=="CANCELED" || status=="CANCELLING";
            const bool failed=cancelled || status=="FAILED" || status=="ERROR";
            const bool done=status=="FINISH" || status=="COMPLETE";
            const bool busy=status=="RUNNING" || status=="PREPARE" || status=="PRINTING" ||
                            status=="PAUSE" || status=="PAUSED";
            // The first terminal status is history, including after a restart.
            if(!state.started){
                if(busy)state.started=now;
                continue;
            }
            if(state.pending && m->print_error)state.code=m->print_error;
            if(state.warned && failed && !state.pending){state={};continue;}
            if(!state.pending && (failed || done || (m->print_error && !state.warned))){
                // Wait briefly for the error description, often sent one packet later.
                state.pending=now+(done?0:1500);
                state.bad=!done;
                state.cancelled=cancelled;
                state.code=m->print_error;
            }
            if(state.pending && now>=state.pending){
                const auto name=wxString::FromUTF8(m->get_dev_name());
                wxString reason;
                if(state.bad){
                    if(state.cancelled || cancelled || state.code==0x0300400C)reason="Print cancelled by user.";
                    else if(state.code==0x0500400E)reason="Print cancelled.";
                    else if(state.code){
                        if(auto* hms=wxGetApp().get_hms_query())reason=hms->query_print_error_msg(m,state.code);
                        if(reason.empty())reason=wxString::Format("Printer error %08X",unsigned(state.code));
                    }else reason="The printer stopped without reporting a reason.";
                }
                // The same printer can be visible in several tabs, via Device and
                // via LAN. Let the monitor arbitrate before opening any popup.
                bool queued=false;
                if(monitorPid && wxProcess::Exists(monitorPid)){
                    const auto path=plusMonitorDir()+wxString::Format("alert-%llu-%u.json",now,++alertSequence);
                    nlohmann::json event={{"Name",m->get_dev_name()},{"Bad",state.bad},
                        {"Reason",reason.ToStdString(wxConvUTF8)},{"AgeMs",now-state.started}};
                    queued=plusWrite(path,event.dump(-1,' ',false,nlohmann::json::error_handler_t::replace));
                }
                if(!queued)new PlusAlert(frame,name,state.bad,false,reason);
                state.pending=0;state.warned=state.bad;
            }
            if(!state.pending && (failed || done || status=="IDLE" || status=="STANDBY"))state={};
        }
    }
    std::map<wxString,wxBitmap> iconCache;
    std::map<wxString,wxImage> iconSource;
    std::map<wxString,ULONGLONG> iconJobs;
    wxString iconDir() const {return wxString::FromUTF8(data_dir())+"/plus-icons";}
    static wxBitmap scaledIcon(wxImage image,int size){
        if(!image.IsOk())return {};
        if(std::max(image.GetWidth(),image.GetHeight())<=size)return wxBitmap(image);
        const double ratio=double(size)/std::max(image.GetWidth(),image.GetHeight());
        return wxBitmap(image.Scale(std::max(1,int(image.GetWidth()*ratio+.5)),std::max(1,int(image.GetHeight()*ratio+.5)),wxIMAGE_QUALITY_HIGH));
    }
    static wxImage readIcon(const wxString& path){
        wxLogNull silent;
        wxImage im;
        if(!wxFileExists(path))return im;
        if(!path.EndsWith(".ico"))im.LoadFile(path,wxBITMAP_TYPE_PNG);
        else {
            // A multi-resolution ICO often lists its 16-pixel image first.
            const int count=std::min(16,wxImage::GetImageCount(path,wxBITMAP_TYPE_ICO));
            for(int i=0;i<count;++i){
                wxImage candidate;
                if(candidate.LoadFile(path,wxBITMAP_TYPE_ICO,i) && candidate.IsOk() &&
                   (!im.IsOk() || candidate.GetWidth()>im.GetWidth()))im=candidate;
            }
        }
        return im;
    }
    wxString brandKey(wxString model,wxString label,wxString* cover=nullptr){
        auto* bundle=wxGetApp().preset_bundle;
        if(!bundle)return {};
        if(model.empty()){
            for(const auto& p:bundle->printers.get_presets())
                if(wxString::FromUTF8(p.name)==label && p.config.has("printer_model")){
                    model=wxString::FromUTF8(p.config.opt_string("printer_model"));break;
                }
        }
        if(model.empty())model=label;
        for(const auto& pair:bundle->vendors)for(const auto& m:pair.second.models){
            if(wxString::FromUTF8(m.name)!=model)continue;
            wxString key=wxString::FromUTF8(pair.second.id);
            if(cover && model.find_first_of("/\\:")==wxString::npos && key.find_first_of("/\\:")==wxString::npos)
                *cover=wxString::FromUTF8(resources_dir())+"/profiles/"+key+"/"+model+"_cover.png";
            key.Replace(" ","");
            return key.Lower();
        }
        auto maker=(model+" "+label).Lower();
        if(maker.Contains("snapmaker") || maker.StartsWith("u1 "))return "snapmaker";
        if(maker.Contains("bambu") || maker.StartsWith("h2") || maker.StartsWith("h3") || maker.StartsWith("p1") || maker.StartsWith("x1"))return "bbl";
        return {};
    }
    static wxString domain(const wxString& url){
        return wxURI(url).GetServer().Lower();
    }
    // Aimia and MakerWorld share the same origin. Only the built-in public
    // providers get a one-time quality upgrade of an existing low-res cache.
    static bool publicIcon(const wxString& key){
        return key=="makerworld.com" || key=="www.printables.com" || key=="space.snapmaker.com" ||
               key=="split3mf.com" || key=="www.sloyd.ai" || key=="studio.tripo3d.com" || key=="idither.com";
    }
    wxImage diskIcon(const wxString& key){
        const auto path=iconDir()+"/"+key;
        auto im=readIcon(path+".png");
        if(!im.IsOk() || (publicIcon(key) && im.GetWidth()<32)){
            auto ico=readIcon(path+".ico");
            if(ico.IsOk() && (!im.IsOk() || ico.GetWidth()>im.GetWidth()))im=ico;
        }
        return im;
    }
    void setIconSource(const wxString& key,const wxImage& im){
        iconSource[key]=im;
        for(auto it=iconCache.begin();it!=iconCache.end();)
            if(it->first.StartsWith(key+":"))it=iconCache.erase(it);else ++it;
        if(picker && picker->IsShown())picker->setIcon(key,cachedIcon(key,FromDIP(22)));
        Refresh(false);
    }
    wxBitmap cachedIcon(const wxString& key,int size){
        if(key.empty() || key.size()>151 || key.Contains("..") || key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")!=wxString::npos)return {};
        if(!iconSource.count(key)){
            auto im=readIcon(wxString::FromUTF8(resources_dir())+"/orca_plus/brands/"+key+".png");
            if(!im.IsOk())im=diskIcon(key);
            if(publicIcon(key)){
                if((!im.IsOk() || im.GetWidth()<32) && !wxFileExists(iconDir()+"/"+key+".hq"))iconJobs[key]=0;
                if((!im.IsOk() || im.GetWidth()<22) && key=="space.snapmaker.com")
                    im=readIcon(wxString::FromUTF8(resources_dir())+"/orca_plus/brands/snapmaker.png");
            }else if(!im.IsOk())iconJobs[key]=0;
            iconSource[key]=im;
        }
        const auto& base=iconSource[key];
        if(!base.IsOk())return {};
        // A 16px WebView globe is not a site logo. Use the existing crisp
        // monogram instead, and never inflate small icons on a high-DPI screen.
        if(publicIcon(key) && (base.GetWidth()<16 || base.GetHeight()<16 ||
            (base.GetWidth()<=16 && (key=="split3mf.com" || key=="idither.com" || key=="space.snapmaker.com"))))return {};
        const auto sized=key+wxString::Format(":%d",size);
        if(!iconCache.count(sized))iconCache[sized]=scaledIcon(base,size);
        return iconCache[sized];
    }
    void updateIcons(){
        if(iconJobs.empty())return;
        const auto now=GetTickCount64();
        wxString py=plusPython(),script=wxString::FromUTF8(resources_dir())+"/orca_plus/plus_icons.py";
        std::vector<wxString> args{py,"-I",script,iconDir()};
        for(auto it=iconJobs.begin();it!=iconJobs.end();){
            const auto key=it->first;
            if(!it->second){args.push_back(publicIcon(key)?"--hq="+key:key);it->second=now;++it;continue;}
            if(now-it->second>45000){it=iconJobs.erase(it);continue;}
            if(publicIcon(key) && !wxFileExists(iconDir()+"/"+key+".hq")){++it;continue;}
            auto im=diskIcon(key);
            if(!im.IsOk() && !publicIcon(key)){++it;continue;}
            if(im.IsOk() && (!publicIcon(key) || im.GetWidth()>=22))setIconSource(key,im);
            it=iconJobs.erase(it);
        }
        if(args.size()>4 && wxFileExists(py) && wxFileExists(script)){
            std::vector<const wchar_t*> argv;
            for(const auto& item:args)argv.push_back(item.wc_str());
            argv.push_back(nullptr);
            wxExecute(argv.data(),wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE);
        }
    }
    PlusBoard* cameraBoard=nullptr;
    PlusU1Preview u1Preview;
    ULONGLONG monitorAt=0;
    std::string monitorPreset;
    long monitorPid=0;
    void monitorUpdate(){
        if(!wxGetApp().preset_bundle || !installed)return;
        auto& presets=wxGetApp().preset_bundle->printers;
        if(presets.get_presets().empty())return;
        auto now=GetTickCount64();
        const auto& current=presets.get_selected_preset();
        if(now<monitorAt && current.name==monitorPreset)return;
        monitorAt=now+3500;
        if(monitorPid && !wxProcess::Exists(monitorPid))monitorPid=0;
        if(monitorPid && monitorPreset==current.name)return;
        auto dir=plusMonitorDir();
        const auto resources=wxString::FromUTF8(resources_dir());
        const auto helper=resources+"/orca_plus/monitor/PlusMonitor.exe";
        if(!wxFileExists(helper))return;
        nlohmann::json items=nlohmann::json::array();
        auto add=[&](const auto& p){
            auto get=[&](const char* key)->std::string{
                auto* v=dynamic_cast<const ConfigOptionString*>(p.config.option(key));
                return v?v->value:std::string();
            };
            items.push_back({{"Name",p.name},{"System",p.is_system},{"Model",get("printer_model")}});
        };
        add(current);
        for(auto& p:presets.get_presets())if(p.name!=current.name && p.is_visible && !p.is_default && !p.is_project_embedded)add(p);
        if(monitorPreset!=current.name || !monitorPid){
            if(!plusWrite(dir+"preset.json",items.dump()))return;
            monitorPreset=current.name;
        }
        if(!monitorPid){
            auto pid=wxString::Format("%lu",GetCurrentProcessId()),data=wxString::FromUTF8(data_dir()),profiles=resources+"/profiles";
            dir.RemoveLast();
            const wchar_t* args[]={helper.wc_str(),pid.wc_str(),data.wc_str(),profiles.wc_str(),dir.wc_str(),nullptr};
            monitorPid=wxExecute(args,wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE);
        }
    }
    static nlohmann::json statusFor(HWND window){
        auto path=plusMonitorDir(window)+"status.json";
        if(!plusFresh(path))return {};
        wxLogNull silent;
        wxFile input(path);wxString data;
        if(!input.IsOpened() || !input.ReadAll(&data,wxConvUTF8))return {};
        auto obj=nlohmann::json::parse(data.ToStdString(wxConvUTF8),nullptr,false);
        if(!obj.is_object())return {};
        return obj;
    }
    HWND localRoot()const{return (HWND)frame->GetHandle();}
    HWND printerAt(int i)const{return i==0?localRoot():tabs[i].peer;}
    static UINT showContent(){return RegisterWindowMessageW(L"OrcaPLUS.ShowContent.v2");}
    static UINT groupChange(){return RegisterWindowMessageW(L"OrcaPLUS.GroupChange.v2");}
    static UINT groupStart(){return RegisterWindowMessageW(L"OrcaPLUS.GroupStart.v2");}
    static int rankOf(HWND h){return h?int((UINT_PTR)GetPropW(h,L"OrcaPLUS.Rank")):0;}
    HWND controller()const{
        auto bar=(HWND)GetPropW(localRoot(),L"OrcaPLUS.SplitOwner");
        return bar && ::IsWindow(bar) && !group.empty() && GetPropW(GetAncestor(bar,GA_ROOT),group.wc_str())?bar:nullptr;
    }
    static wxString atomLabel(HWND h,const wchar_t* key){
        wchar_t value[256]={};
        auto id=(ATOM)(UINT_PTR)GetPropW(h,key);
        if(id)GlobalGetAtomNameW(id,value,256);
        return value;
    }
    static void releaseApp(HWND h){
        if(!h)return;
        auto root=(HWND)RemovePropW(h,L"OrcaPLUS.AppRoot");
        if(root)RemovePropW(root,wxString::Format("OrcaPLUS.App.%llu",(unsigned long long)(UINT_PTR)h).wc_str());
        for(auto key:{L"OrcaPLUS.AppLabel",L"OrcaPLUS.AppDomain"}){
            auto id=(ATOM)(UINT_PTR)RemovePropW(h,key);if(id)GlobalDeleteAtom(id);
        }
        RemovePropW(h,L"OrcaPLUS.AppOrder");
    }
    void publishApp(TabEntry& t){
        if(t.appHandle || !t.webPane)return;
        HWND h=(HWND)t.webPane->GetHandle();if(!h)return;
        FILETIME ft;GetSystemTimeAsFileTime(&ft);
        auto stamp=(ULONGLONG(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
        t.appHandle=h;
        auto root=localRoot();
        SetPropW(h,L"OrcaPLUS.AppRoot",root);
        SetPropW(root,wxString::Format("OrcaPLUS.App.%llu",(unsigned long long)(UINT_PTR)h).wc_str(),h);
        auto put=[h](const wchar_t* key,const wxString& text){
            auto atom=GlobalAddAtomW(text.Left(120).wc_str());
            if(atom && !SetPropW(h,key,(HANDLE)(UINT_PTR)atom))GlobalDeleteAtom(atom);
        };
        put(L"OrcaPLUS.AppLabel",t.label);put(L"OrcaPLUS.AppDomain",domain(t.url));
        SetPropW(h,L"OrcaPLUS.AppOrder",(HANDLE)(UINT_PTR)stamp);
    }
    void syncApps(){
        std::vector<HWND> handles;
        for(auto& t:tabs)if(t.peer){
            EnumPropsExW(t.peer,[](HWND root,LPWSTR key,HANDLE value,ULONG_PTR ctx)->int{
                if(!IS_INTRESOURCE(key) && wcsncmp(key,L"OrcaPLUS.App.",13)==0){
                    auto view=(HWND)value;
                    if(::IsWindow(view) && ::GetPropW(view,L"OrcaPLUS.AppRoot")==root)
                        reinterpret_cast<std::vector<HWND>*>(ctx)->push_back(view);
                }
                return TRUE;
            },(LPARAM)&handles);
        }
        bool dirty=false;
        for(int i=int(tabs.size())-1;i>0;--i){
            auto& t=tabs[i];
            if(t.appHost && std::find(handles.begin(),handles.end(),t.appHandle)==handles.end()){
                tabs.erase(tabs.begin()+i);if(active>i)--active;dirty=true;
            }
        }
        for(HWND h:handles){
            if(std::any_of(tabs.begin(),tabs.end(),[h](auto& t){return t.appHandle==h;}))continue;
            TabEntry entry;entry.appHost=(HWND)GetPropW(h,L"OrcaPLUS.AppRoot");entry.appHandle=h;
            entry.label=atomLabel(h,L"OrcaPLUS.AppLabel");
            if(entry.label.empty() || !entry.appHost || !GetPropW(entry.appHost,group.wc_str()))continue;
            entry.appDomain=atomLabel(h,L"OrcaPLUS.AppDomain");
            tabs.push_back(entry);dirty=true;
        }
        if(dirty){hover=hotX=-1;arrange();Refresh(false);}
    }
    int findView(HWND h)const{
        for(int i=0;i<int(tabs.size());++i)if(printerAt(i)==h || (h && tabs[i].appHandle==h))return i;
        return -1;
    }
    bool route(HWND target,HWND view,bool close=false){
        if(!target || !GetPropW(target,group.wc_str()))return false;
        auto bar=(HWND)GetPropW(target,L"OrcaPLUS.TabBar");
        if(!bar || GetAncestor(bar,GA_ROOT)!=target)return false;
        if(!::PostMessageW(bar,showContent(),(WPARAM)view,close?1:0))return false;
        return close || target==localRoot() || switchProject(localRoot(),target);
    }
    struct SplitWindow{HWND hwnd;};
    std::vector<SplitWindow> panes;
    wxPanel* dividers[3]={};
    int dragOffset=0;
    DWMNCRENDERINGPOLICY priorPolicy=DWMNCRP_USEWINDOWSTYLE;
    bool savedPolicy=false;
    wxRect slots[4],roots[3];

    bool columns[3]={true,false,false};
    double fraction[3]={.5,.5,.5};
    int dragged=-1;
    wxRect splitBounds;
    UINT splitStop()const{return RegisterWindowMessageW(L"OrcaPLUS.EndSplit.v1");}
    void splitLayout(wxRect r,int first,int count,int node){
        if(count==1){
            slots[first]=r;
            auto& target=panes[first];
            if(target.hwnd==localRoot()){
                auto pos=splitBase->GetParent()->ScreenToClient(r.GetPosition());
                if(splitBase->GetRect()!=wxRect(pos,r.GetSize())){splitBase->SetSize(pos.x,pos.y,r.width,r.height);splitBase->Layout();}
            }else if(target.hwnd && ::IsWindow(target.hwnd)){
                auto bar=(HWND)GetPropW(target.hwnd,L"OrcaPLUS.TabBar");
                if(bar) ::PostMessageW(bar,paneMessage(),MAKEWPARAM(r.x,r.y),MAKELPARAM(r.width,r.height));
            }
            return;
        }
        roots[node]=r;
        int gap=FromDIP(9);bool v=columns[node];
        int length=v?r.width:r.height;
        int part=std::max(1,int(std::lround((length-gap)*fraction[node])));
        auto a=r,b=r,d=r;
        if(v){a.width=part;b.x+=part+gap;b.width-=part+gap;d.x+=part;d.width=gap;}
        else{a.height=part;b.y+=part+gap;b.height-=part+gap;d.y+=part;d.height=gap;}
        auto*& bar=dividers[node];
        if(!bar){
            // Child panels have neither a DWM frame nor a system minimum tracking width.
            bar=new wxPanel(splitArea->GetParent(),wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE|wxCLIP_SIBLINGS);
            bar->SetCanFocus(false);
            bar->SetBackgroundStyle(wxBG_STYLE_PAINT);
            bar->Bind(wxEVT_PAINT,[bar](wxPaintEvent&){
                wxAutoBufferedPaintDC dc(bar);dc.SetBackground(wxBrush(bar->GetBackgroundColour()));dc.Clear();
            });
            bar->SetBackgroundColour(wxColour("#F58D72"));
            bar->Bind(wxEVT_LEFT_DOWN,[this,bar,node](wxMouseEvent& e){dragged=node;dragOffset=columns[node]?e.GetX():e.GetY();if(!bar->HasCapture())bar->CaptureMouse();});
            bar->Bind(wxEVT_LEFT_UP,[this,bar](wxMouseEvent&){if(bar->HasCapture())bar->ReleaseMouse();dragged=-1;});
            bar->Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){dragged=-1;});
            bar->Bind(wxEVT_MOTION,[this,bar,node](wxMouseEvent& e){
                if(dragged!=node || !bar->HasCapture())return;
                if(!e.LeftIsDown()){dragged=-1;bar->ReleaseMouse();return;}
                auto p=wxGetMousePosition();const auto& region=roots[node];
                const int span=(columns[node]?region.width:region.height)-FromDIP(9);
                const int offset=(columns[node]?p.x-region.x:p.y-region.y)-dragOffset;
                fraction[node]=std::clamp(double(offset)/std::max(1,span),.2,.8);
                tileSplit();
            });
            bar->Bind(wxEVT_RIGHT_UP,[this,bar,node,first,count](wxMouseEvent&){
                wxMenu m;m.Append(401,"Horizontal");m.Append(402,"Vertical");m.Append(403,"Swap panes");m.AppendSeparator();m.Append(404,"End split");
                int choice=bar->GetPopupMenuSelectionFromUser(m);
                if(!splitMode)return;
                if(choice==404){endSplit();return;}
                if(choice==403){changeGroup(panes[first].hwnd,panes[first+count-1].hwnd);return;}
                if(choice==401 || choice==402)columns[node]=choice==402;
                tileSplit();
            });
            bar->Bind(wxEVT_ENTER_WINDOW,[bar](wxMouseEvent&){bar->SetBackgroundColour(wxColour("#FFBD9E"));bar->Refresh();});
            bar->Bind(wxEVT_LEAVE_WINDOW,[bar](wxMouseEvent&){bar->SetBackgroundColour(wxColour("#F58D72"));bar->Refresh();});
        }
        int half=count/2;
        splitLayout(a,first,half,1);splitLayout(b,first+half,count-half,2);
        bar->SetCursor(wxCursor(v?wxCURSOR_SIZEWE:wxCURSOR_SIZENS));auto pos=bar->GetParent()->ScreenToClient(d.GetPosition());
        wxRect local(pos,d.GetSize());
        if(bar->GetRect()!=local)bar->SetSize(local);
        if(!bar->IsShown())bar->Show();
        bar->Raise();
    }
    static UINT paneReady(){return RegisterWindowMessageW(L"OrcaPLUS.PaneReady.v1");}
    static UINT paneMessage(){return RegisterWindowMessageW(L"OrcaPLUS.Pane.v1");}
    void resetPane(){
        if(!clipped)return;
        clipped=false;pendingPane=wxRect();
        if(savedPolicy){
            ::DwmSetWindowAttribute(localRoot(),DWMWA_NCRENDERING_POLICY,&priorPolicy,sizeof(priorPolicy));
            savedPolicy=false;
        }
        ::SetWindowRgn(localRoot(),nullptr,TRUE);
        ::SetWindowLongPtrW(localRoot(),GWLP_HWNDPARENT,(LONG_PTR)priorOwner);
        frame->SetMinSize(priorMinimum);
    }
    void placePane(wxRect rect){
        HWND bar=controller();
        if(!bar || bar==(HWND)GetHandle() || splitMode || !rankOf(localRoot()))return;
        auto parent=GetAncestor(bar,GA_ROOT);
        if(!parent || IsIconic(parent) || !IsWindowVisible(parent))return;
        bool entering=!clipped;
        if(!clipped){
            // Suppress the peer frame's glass shadow within the host. Restore on detach.
            priorPolicy=DWMNCRP_USEWINDOWSTYLE;
            ::DwmGetWindowAttribute(localRoot(),DWMWA_NCRENDERING_POLICY,&priorPolicy,sizeof(priorPolicy));
            DWMNCRENDERINGPOLICY off=DWMNCRP_DISABLED;
            savedPolicy=SUCCEEDED(::DwmSetWindowAttribute(localRoot(),DWMWA_NCRENDERING_POLICY,&off,sizeof(off)));
            priorMinimum=frame->GetMinSize();priorOwner=::GetWindow(localRoot(),GW_OWNER);
            frame->SetMinSize(wxSize(1,1));clipped=true;
            ::SetWindowLongPtrW(localRoot(),GWLP_HWNDPARENT,(LONG_PTR)parent);
            if(frame->IsMaximized())frame->Maximize(false);
            frame->Layout();
        }
        auto* base=workspace();if(!base)return;
        // A restored frame still has its maximized client offsets until Windows lays it out.
        if(!entering && base->GetSize()==rect.GetSize() && IsWindowVisible(localRoot())){
            auto delta=base->GetScreenPosition()-frame->GetScreenPosition();
            ::SetWindowPos(localRoot(),nullptr,rect.x-delta.x,rect.y-delta.y,0,0,
                SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
            return;
        }
        for(int pass=0;pass<(entering?2:1);++pass){
            auto delta=base->GetScreenPosition()-frame->GetScreenPosition();
            auto extra=frame->GetSize()-base->GetSize();
            ::SetWindowPos(localRoot(),nullptr,rect.x-delta.x,rect.y-delta.y,
                rect.width+std::max(0,extra.x),rect.height+std::max(0,extra.y),
                SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
            frame->Layout();
        }
        auto offset=base->GetScreenPosition()-frame->GetScreenPosition();
        auto mask=::CreateRectRgn(offset.x,offset.y,offset.x+rect.width,offset.y+rect.height);
        if(mask && !::SetWindowRgn(localRoot(),mask,TRUE))::DeleteObject(mask);
        if(!IsWindowVisible(localRoot()))::ShowWindow(localRoot(),SW_SHOWNOACTIVATE);
        if(entering)::PostMessageW(bar,paneReady(),(WPARAM)localRoot(),0);
        base->Refresh(false);
    }
    void tileSplit(){
        if(!splitMode || !splitArea || panes.size()<2 || frame->IsIconized())return;
        splitBounds=splitArea->GetScreenRect();
        if(splitBounds.width<50 || splitBounds.height<50)return;
        splitLayout(splitBounds,0,int(panes.size()),0);
    }
    std::vector<HWND> printersInOrder(bool grouped)const{
        std::vector<HWND> result;
        for(int i=0;i<int(tabs.size());++i){
            auto h=printerAt(i);
            if(h && GetPropW(h,group.wc_str()) && (!grouped || rankOf(h)))result.push_back(h);
        }
        std::sort(result.begin(),result.end(),[grouped](HWND a,HWND b){
            return grouped?rankOf(a)<rankOf(b):projectOrder(a)<projectOrder(b);
        });
        if(result.size()>4)result.resize(4);
        return result;
    }
    void markGroup(const std::vector<HWND>& order){
        for(int i=0;i<int(tabs.size());++i)if(auto h=printerAt(i)){
            auto it=std::find(order.begin(),order.end(),h);
            if(it==order.end())RemovePropW(h,L"OrcaPLUS.Rank");
            else SetPropW(h,L"OrcaPLUS.Rank",(HANDLE)(UINT_PTR)(1+(it-order.begin())));
            if(auto bar=(HWND)GetPropW(h,L"OrcaPLUS.TabBar"))::InvalidateRect(bar,nullptr,FALSE);
        }
        Refresh(false);
    }
    void clearDividers(){
        dragged=-1;
        for(auto*& bar:dividers)if(bar){
            if(bar->HasCapture())bar->ReleaseMouse();bar->Hide();bar->Destroy();bar=nullptr;
        }
    }
    void endSplit(bool forget=true){
        if(!splitMode)return;
        splitMode=false;focusedPane=nullptr;clearDividers();
        HWND own=localRoot();
        for(auto& p:panes)if(GetPropW(p.hwnd,group.wc_str())){
            RemovePropW(p.hwnd,L"OrcaPLUS.SplitOwner");
            if(p.hwnd==own)continue;
            auto bar=(HWND)GetPropW(p.hwnd,L"OrcaPLUS.TabBar");
            if(bar){DWORD_PTR result=0;::SendMessageTimeoutW(bar,paneMessage(),0,0,SMTO_ABORTIFHUNG,300,&result);}
            SetPropW(p.hwnd,L"OrcaPLUS.Parked",(HANDLE)(UINT_PTR)GetTickCount64());
            ShowWindowAsync(p.hwnd,SW_HIDE);
        }
        panes.clear();
        if(splitArea){
            if(auto* layout=splitArea->GetContainingSizer())layout->Replace(splitArea,splitBase);
            splitArea->Destroy();splitArea=nullptr;splitBase=nullptr;
        }
        if(forget)markGroup({});
        frame->Layout();Refresh(false);
    }
    void startGroup(std::vector<HWND> order){
        if(splitMode)endSplit(false);
        if(order.size()<2){markGroup({});return;}
        markGroup(order);
        HWND self=localRoot();
        if(std::find(order.begin(),order.end(),self)==order.end()){
            HWND first=order.front();
            if(switchProject(self,first))
                ::PostMessageW((HWND)GetPropW(first,L"OrcaPLUS.TabBar"),groupStart(),0,0);
            return;
        }
        showLocal(0);
        auto* base=workspace();
        if(!base || !base->GetContainingSizer()){markGroup({});return;}
        splitArea=new wxPanel(base->GetParent(),wxID_ANY,wxDefaultPosition,wxSize(1,1),wxBORDER_NONE);
        if(!base->GetContainingSizer()->Replace(base,splitArea)){
            splitArea->Destroy();splitArea=nullptr;markGroup({});return;
        }
        splitBase=base;splitArea->Lower();splitBase->Raise();frame->Layout();
        splitArea->Bind(wxEVT_SIZE,[this](wxSizeEvent& e){e.Skip();tileSplit();});
        for(HWND h:order){
            SetPropW(h,L"OrcaPLUS.SplitOwner",(HANDLE)GetHandle());
            if(h!=self){
                RemovePropW(h,L"OrcaPLUS.Parked");
                ::PostMessageW((HWND)GetPropW(h,L"OrcaPLUS.TabBar"),showContent(),(WPARAM)h,2);

            }
            panes.push_back({h});
        }
        focusedPane=self;splitMode=true;tileSplit();Refresh(false);
        // Initial placement can precede both the frame layout and the peer's first paint.
        CallAfter([this]{if(splitMode && splitArea){frame->Layout();tileSplit();}});
    }
    void chooseSplit(){
        if(splitMode){endSplit();return;}
        if(auto bar=controller()){::PostMessageW(bar,splitStop(),0,0);return;}
        syncProjects();
        auto order=printersInOrder(false);
        if(order.size()>=2)startGroup(order);
    }
    void changeGroup(HWND source,HWND dest){
        if(!source || !GetPropW(source,group.wc_str()))return;
        if(auto owner=controller();owner && owner!=(HWND)GetHandle()){
            ::PostMessageW(owner,groupChange(),(WPARAM)source,(LPARAM)dest);return;
        }
        auto order=printersInOrder(true);
        auto a=std::find(order.begin(),order.end(),source);
        auto b=std::find(order.begin(),order.end(),dest);
        if(a!=order.end() && b!=order.end()){
            if(a==b)return;
            std::iter_swap(a,b);markGroup(order);
            if(splitMode && order.size()==panes.size()){
                for(size_t k=0;k<order.size();++k)panes[k].hwnd=order[k];
                tileSplit();
            }
            return;
        }
        if(a!=order.end())order.erase(a);
        else if(b!=order.end() && order.size()<4)order.insert(b,source);
        else return;
        startGroup(order);
    }
    void cameraOverview(){
        if(auto bar=controller();bar && !splitMode){::PostMessageW(bar,showContent(),0,3);return;}
        if(splitMode)endSplit(false);
        if(cameraBoard && cameraBoard->IsShown()){showLocal(active);return;}
        auto* base=workspace();if(!base || !base->GetContainingSizer())return;
        if(!cameraBoard){
        cameraBoard=new PlusBoard(base->GetParent());
        cameraBoard->Hide();
        cameraBoard->collect=[this]{
            std::vector<PlusFeed> data;
            for(size_t j=0;j<tabs.size();++j){
                auto& t=tabs[j];if(j && !t.peer)continue;
                HWND hwnd=t.peer?t.peer:(HWND)frame->GetHandle();
                PlusFeed f;f.window=hwnd;f.label=t.label;f.percent=t.progress;
                int left=int((UINT_PTR)GetPropW(hwnd,L"OrcaPLUS.Minutes"))-1;
                f.minutes=left;
                auto state=statusFor(hwnd);
                if(state.is_object()){
                    if(state.contains("name") && state["name"].is_string())f.label=wxString::FromUTF8(state["name"].get<std::string>());
                    if(state.contains("minutes") && state["minutes"].is_number_integer())f.minutes=state["minutes"].get<int>();
                }
                wchar_t title[256]={};auto atom=(ATOM)(UINT_PTR)GetPropW(hwnd,L"OrcaPLUS.Job");
                if(atom && GlobalGetAtomNameW(atom,title,256))f.job=title;
                else f.job=wxString::FromUTF8("\xE2\x80\x94");
                data.push_back(f);
            }
            return data;
        };
        base->GetContainingSizer()->Add(cameraBoard,1,wxEXPAND);
        }
        if(tabs[active].web)tabs[active].webPane->Hide();
        base->Hide();cameraBoard->Show();frame->Layout();cameraBoard->update();Refresh(false);
    }
    ATOM jobAtom=0;
    wxString jobText;
    bool closingOne=false;
    std::string themePrinter;
    unsigned themeEpoch=0;
    void syncPrinterTheme(){
        auto& app=wxGetApp();
        if(!app.app_config || !app.preset_bundle || app.preset_bundle->printers.get_presets().empty())return;
        auto id=PlusTheme::key(0);
        const bool changed=id!=themePrinter;
        if(!changed && themeEpoch==PlusTheme::generation)return;
        // Child printer processes have temporary datadirs but share the app
        // list directory. Persist an independent palette for each preset.
        auto path=wxFileName(configFile()).GetPath()+"/theme-"+wxString::FromUTF8(id)+".ini";
        if(changed){
            themePrinter=id;
            if(wxFileExists(path)){
                wxFileConfig f("Orca PLUS","",path,"",wxCONFIG_USE_LOCAL_FILE);
                for(int i=0;i<PlusTheme::count;++i){
                    wxString value;
                    if(i!=PlusTheme::SplashGlow && f.Read(PlusTheme::keys[i],&value) && value.size()==7 && value[0]=='#' && wxColour(value).IsOk())
                        app.app_config->set("toolbar",PlusTheme::key(i),value.ToStdString());
                }
            }
            // The old Sunset palette copied Accent right into Print left.
            // Migrate only the known pair, once per printer, after its INI loads.
            const auto marker="print_gradient_v3_"+id;
            if(app.app_config->get("toolbar",marker)!="1"){
                const auto left=app.app_config->get("toolbar",PlusTheme::key(14));
                const auto right=app.app_config->get("toolbar",PlusTheme::key(15));
                if((left=="#FF788C" && right=="#39E2BF") || (left=="#65FF43" && (right=="#05E6D0" || right=="#78D7FF"))){
                    wxFileConfig f("Orca PLUS","",path,"",wxCONFIG_USE_LOCAL_FILE);
                    for(int i:{14,15}){
                        app.app_config->set("toolbar",PlusTheme::key(i),PlusTheme::defaults[i]);
                        f.Write(PlusTheme::keys[i],wxString::FromUTF8(PlusTheme::defaults[i]));
                    }
                    if(f.Flush())app.app_config->set("toolbar",marker,"1");
                }
            }
            ++PlusTheme::generation;
        }else{
            wxFileConfig f("Orca PLUS","",path,"",wxCONFIG_USE_LOCAL_FILE);
            for(int i=0;i<PlusTheme::count;++i)if(i!=PlusTheme::SplashGlow)f.Write(PlusTheme::keys[i],PlusTheme::storedColor(i).GetAsString(wxC2S_HTML_SYNTAX));
            f.Flush();
        }
        themeEpoch=PlusTheme::generation;
        GetParent()->Refresh(false);Refresh(false);
        if(frame->plater()){
            auto* canvas=frame->plater()->get_current_canvas3D();
            if(canvas)canvas->set_as_dirty();
        }
    }
    ULONGLONG readStatusAt=0;
    nlohmann::json latestStatus;
    void update() {
        if (installed && !frame->IsBeingDeleted() && !wxGetApp().is_closing()) {
            auto *bundle = wxGetApp().preset_bundle;
            if (bundle && !bundle->printers.get_presets().empty())
                u1Preview.update(localRoot(),bundle->printers.get_edited_preset().name);
            else u1Preview.detach();
        } else u1Preview.detach();
        if(frame->IsIconized()&&!launchedAt){checkAlerts();return;}
        if(installed && !frame->IsBeingDeleted())syncPrinterTheme();
        if(clipped && !controller())resetPane();
        if(splitMode && splitArea && splitArea->GetScreenRect()!=splitBounds)tileSplit();
        if(splitMode){
            auto top=::GetForegroundWindow();
            if(top!=localRoot() && rankOf(top) && GetPropW(top,group.wc_str()) && focusedPane!=top){focusedPane=top;Refresh(false);}
            if(top==localRoot() && splitBase && splitBase->GetScreenRect().Contains(wxGetMousePosition()) && focusedPane!=top){focusedPane=top;Refresh(false);}
            for(size_t n=0;n<panes.size();++n)if(panes[n].hwnd==localRoot() && splitBase->GetScreenRect()!=slots[n]){tileSplit();break;}
        }
        if(installed && frame->IsShown() && !frame->IsBeingDeleted() && !group.empty())
            PlusAssistant::follow(frame,GetParent(),splitMode && focusedPane?focusedPane:localRoot(),clipped);
        if(splitMode && std::any_of(panes.begin(),panes.end(),[](auto& p){return !::IsWindow(p.hwnd);}))endSplit();
        updateIcons();
        monitorUpdate();
        checkAlerts();
        int bottom=GetParent()->GetClientSize().y-GetPosition().y;
        if(bottom>0 && bottom!=GetSize().y) SetSize(GetSize().x,bottom);
        if(wxGetApp().preset_bundle) {
            auto& printers=wxGetApp().preset_bundle->printers;
            if(!printers.get_presets().empty()) {
                auto& p=printers.get_selected_preset();
                auto model=wxString::FromUTF8(p.config.has("printer_model")?p.config.opt_string("printer_model"):p.name);
                if(!model.empty() && (tabs[0].model!=model || tabs[0].label!=(p.is_user()?wxString::FromUTF8(p.name):model))) {
                    tabs[0].model=model;tabs[0].label=p.is_user()?wxString::FromUTF8(p.name):model;
                    Refresh(false);
                }
            }
        }
        syncProjects(true);
        if(launchedAt){
            Refresh(false);
            for(auto& t:tabs)if(t.peer){
                DWORD pid=0;GetWindowThreadProcessId(t.peer,&pid);
                if(pid && pid==DWORD(childPid) && IsWindowVisible(t.peer)){
                    HWND self=(HWND)frame->GetHandle();
                    if(splitMode && !quitAfterLaunch && panes.size()<4){
                        HWND peer=t.peer;
                        auto peerBar=(HWND)GetPropW(peer,L"OrcaPLUS.TabBar");
                        if(!peerBar)continue;
                        std::vector<HWND> order;
                        for(auto& pane:panes)order.push_back(pane.hwnd);
                        if(std::find(order.begin(),order.end(),peer)==order.end()){
                            order.push_back(peer);
                            markGroup(order);
                            SetPropW(peer,L"OrcaPLUS.SplitOwner",(HANDLE)GetHandle());
                            RemovePropW(peer,L"OrcaPLUS.Parked");
                            ::PostMessageW(peerBar,showContent(),(WPARAM)peer,2);
                            panes.push_back({peer});
                            clearDividers();tileSplit();
                        }
                        finishLaunch();Refresh(false);break;
                    }
                    if(!quitAfterLaunch && IsWindowVisible(self) && !IsIconic(self) && !switchProject(self,t.peer))continue;
                    finishLaunch();break;
                }
            }
            if(launchedAt && childPid && GetTickCount64()-launchedAt>90000)
                finishLaunch("The new printer is taking longer than expected. Check for an open start-up dialog.");
        }
        auto* dm=wxGetApp().getDeviceManager();
        bool dirty=false;
        auto& current=tabs.front();
        MachineObject* printer=nullptr;
        if(dm && !current.model.empty()){
            auto matches=[&](MachineObject* m){
                if(!m)return false;
                wxString model=m->get_printer_type_display_str();
                return !model.empty() && (model.CmpNoCase(current.model)==0 || current.model.Lower().EndsWith(" "+model.Lower()));
            };
            auto* selected=dm->get_selected_machine();
            if(matches(selected))printer=selected;
            else for(const auto& pair:dm->get_my_machine_list())if(matches(pair.second)){
                if(printer){printer=nullptr;break;}
                printer=pair.second;
            }
        }
        int percent=printer && printer->is_online() && printer->print_status!="FINISH" && printer->print_status!="FAILED" &&
            (printer->is_in_printing() || printer->is_in_printing_pause())?std::clamp(int(printer->mc_print_percent),0,100):-1;
        auto host=(HWND)frame->GetHandle();
        auto statusNow=GetTickCount64();
        if(statusNow>=readStatusAt){
            latestStatus=statusFor(host);
            readStatusAt=statusNow+1000;
        }
        const auto& state=latestStatus;
        const bool session=PlusU1Target::sessionProgress(percent);
        if(session)printer=nullptr;
        if(!session && percent<0 && state.is_object() && state.contains("percent") && state["percent"].is_number_integer())
            percent=std::clamp(state["percent"].get<int>(),-1,100);
        wxString title;
        if(printer && percent>=0){
            title=wxString::FromUTF8(printer->subtask_name);
            SetPropW(host,L"OrcaPLUS.Minutes",(HANDLE)(UINT_PTR)(1+std::max(0,int(printer->mc_left_time)/60)));
        }else RemovePropW(host,L"OrcaPLUS.Minutes");
        if(!session && state.is_object() && state.contains("minutes") && state["minutes"].is_number_integer() && percent>=0){
            int remaining=state["minutes"].get<int>();
            if(remaining>=0)SetPropW(host,L"OrcaPLUS.Minutes",(HANDLE)(UINT_PTR)(1+remaining));
        }
        if(jobText!=title){
            if(jobAtom)GlobalDeleteAtom(jobAtom);
            jobText=title;jobAtom=title.empty()?0:GlobalAddAtomW(title.Left(120).wc_str());
            if(jobAtom)SetPropW(host,L"OrcaPLUS.Job",(HANDLE)(UINT_PTR)jobAtom);
            else RemovePropW(host,L"OrcaPLUS.Job");
        }
        if(current.progress!=percent){
            current.progress=percent;dirty=true;
            auto hwnd=(HWND)frame->GetHandle();
            if(percent<0)RemovePropW(hwnd,L"OrcaPLUS.Print");
            else SetPropW(hwnd,L"OrcaPLUS.Print",(HANDLE)(UINT_PTR)(percent+1));
        }
        for(auto& t:tabs)if(t.peer){
            int pct=int((UINT_PTR)GetPropW(t.peer,L"OrcaPLUS.Print"))-1;
            if(t.progress!=pct){t.progress=pct;dirty=true;}
        }
        for (auto& t:tabs) if (!t.device.empty()) {
            auto* m=dm ? dm->get_my_machine(t.device) : nullptr;
            if(m) {
                auto model=m->get_printer_type_display_str();
                if(model!=t.model) {t.model=model;dirty=true;}
            }
            bool online=m && m->is_online();
            int pct=online && (m->is_in_printing() || m->is_in_printing_pause()) ?
                std::clamp(int(m->mc_print_percent),0,100) : -1;
            dirty |= t.progress!=pct || t.online!=online;
            t.progress=pct;
            t.online=online;
        }
        if (dirty) Refresh(false);
    }
    void paint(wxPaintEvent&) {
        arrange();
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(PlusTheme::color(8))); dc.Clear();
        dc.SetFont(plusBodyFont());
        dc.SetPen(*wxTRANSPARENT_PEN);
        for(int k=0;k<2;k++){
            auto r=k?cameraBtn:splitBtn;
            dc.SetBrush(wxBrush(wxColour(!k && (splitMode || controller())?"#FC967F":hover==int(tabs.size())+k+1?"#50505A":"#38383D")));
            dc.DrawRoundedRectangle(r,FromDIP(5));
            if(k && cameraBoard && cameraBoard->IsShown()){
                dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour("#FC967F")));dc.DrawRoundedRectangle(r,FromDIP(5));
            }
            const bool active=k?(cameraBoard&&cameraBoard->IsShown()):(splitMode||controller());
            if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))){
                double unit=FromDIP(20)/36.;
                gc->Translate(r.x+r.width*.5,r.y+r.height*.5);
                gc->Scale(unit,unit);
                wxGraphicsPenInfo ink(wxColour(active?"#151515":"#EEEEEF"));
                ink.Width(3.6).Cap(wxCAP_ROUND).Join(wxJOIN_ROUND);
                gc->SetPen(gc->CreatePen(ink));gc->SetBrush(*wxTRANSPARENT_BRUSH);
                if(!k){
                    gc->DrawRoundedRectangle(-17,-17,34,34,5);
                    gc->StrokeLine(0,-17,0,17);gc->StrokeLine(-17,0,17,0);
                }else{
                    gc->DrawEllipse(-15,-19,30,30);gc->DrawEllipse(-7,-11,14,14);
                    auto stand=gc->CreatePath();stand.MoveToPoint(-6,10);stand.AddLineToPoint(-14,19);
                    stand.AddLineToPoint(14,19);stand.AddLineToPoint(6,10);gc->StrokePath(stand);
                }
            }
            dc.SetPen(*wxTRANSPARENT_PEN);
        }
        for (int i=0;i<int(tabs.size());++i) {
            auto r=bounds[i]; if (r.width<FromDIP(45)) continue;
            const auto& t=tabs[i];
            dc.SetBrush(wxBrush((splitMode?focusedPane==printerAt(i):active==i) && !(cameraBoard && cameraBoard->IsShown()) ? PlusTheme::color(9) : wxColour(hover==i ? "#303034" : "#141416")));
            dc.DrawRoundedRectangle(r,FromDIP(5));
            dc.DrawRectangle(r.x,r.y+FromDIP(5),r.width,r.height-FromDIP(5));
            if(rankOf(printerAt(i))){
                dc.SetBrush(wxBrush(wxColour("#FF987E")));
                dc.DrawRoundedRectangle(r.x,r.y,r.width,FromDIP(4),FromDIP(2));
                if(rankOf(printerAt(i))>1)dc.DrawRectangle(r.x-FromDIP(5),r.y,FromDIP(8),FromDIP(4));
            }
            const int mid=r.y+r.height/2, pad=FromDIP(8), icon=FromDIP(16);
            const int lift=FromDIP(6);
            wxDCFontChanger restoreTabFont(dc,plusBodyFont().Larger());
            wxRect badge(r.x+pad,mid-lift-icon/2,icon,icon);
            wxString coverPath;
            const auto key=t.appHost?t.appDomain:t.url.empty()?brandKey(t.model,t.label,&coverPath):domain(t.url);
            auto logo=cachedIcon(key,icon);
            if(!logo.IsOk() && !coverPath.empty()){
                const auto fallback=coverPath+wxString::Format(":%d",icon);
                if(!iconCache.count(fallback))iconCache[fallback]=scaledIcon(readIcon(coverPath),icon);
                logo=iconCache[fallback];
            }
            dc.SetTextForeground(*wxWHITE);
            if(logo.IsOk()){
                dc.DrawBitmap(logo,badge.x+(icon-logo.GetWidth())/2,mid-lift-logo.GetHeight()/2,true);
            } else {
                dc.SetBrush(wxBrush(wxColour(key=="prusa"?"#F17735":"#63768C")));
                dc.DrawRoundedRectangle(badge,FromDIP(3));
                dc.DrawLabel(t.label.Left(1).Upper(),badge,wxALIGN_CENTER);
            }
            int right=r.x+r.width-FromDIP(24);
            {
                int x=r.GetRight()-FromDIP(12), d=FromDIP(4);
                if(i==hotX){
                    int a=FromDIP(10);
                    dc.SetPen(*wxTRANSPARENT_PEN);
                    dc.SetBrush(wxBrush(wxColour(i==downX?"#BB2031":"#E63B49")));
                    dc.DrawRoundedRectangle(x-a,mid-lift-a,2*a,2*a,FromDIP(5));
                }
                dc.SetPen(wxPen(wxColour(i==hotX?"#FFFFFF":"#DCE0E7"),FromDIP(2)));
                if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))){
                    gc->SetPen(dc.GetPen());gc->StrokeLine(x-d,mid-lift-d-FromDIP(1),x+d,mid-lift+d-FromDIP(1));gc->StrokeLine(x-d,mid-lift+d-FromDIP(1),x+d,mid-lift-d-FromDIP(1));
                }
                dc.SetPen(*wxTRANSPARENT_PEN);
            }
            if (t.progress>=0) {
                wxString pct=wxString::Format("%d%%",t.progress);
                int pw=dc.GetTextExtent(pct).x;
                dc.DrawLabel(pct,wxRect(right-pw,r.y-lift,pw,r.height),wxALIGN_CENTER);
                right-=pw+FromDIP(4);
            }
            wxRect title(badge.GetRight()+FromDIP(6),r.y-lift,0,r.height);
            title.width=std::max(0,right-title.x);
            if (title.width>0) dc.DrawLabel(wxControl::Ellipsize(t.label,dc,wxELLIPSIZE_END,title.width),title,wxALIGN_CENTER_VERTICAL);
            wxRect line(r.x+FromDIP(5),r.GetBottom()-FromDIP(12),std::max(0,r.width-2*FromDIP(5)),FromDIP(7));
            if(!i||t.peer){dc.SetBrush(wxBrush(wxColour("#606068")));dc.DrawRoundedRectangle(line,FromDIP(3));}
            if(t.progress>=0){
                line.Inflate(0,FromDIP(1));
                line.width=line.width*t.progress/100;
                if(line.width>0){
                    dc.SetPen(*wxTRANSPARENT_PEN);
                    if(auto glow=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                        glow->SetPen(*wxTRANSPARENT_PEN);
                        for(int j=4;j>0;--j){
                            auto area=line;area.Inflate(FromDIP(j));
                            glow->SetBrush(wxBrush(wxColour(70,248,160,20)));
                            glow->DrawRoundedRectangle(area.x,area.y,area.width,area.height,FromDIP(5));
                        }
                    }
                    dc.SetBrush(wxBrush(wxColour("#53D89A")));dc.DrawRoundedRectangle(line,FromDIP(3));
                }
            }
        }
        dc.SetBrush(wxBrush(wxColour(hover==int(tabs.size()) ? "#50505A" : "#38383D")));
        dc.SetPen(*wxTRANSPARENT_PEN);dc.DrawRoundedRectangle(add,FromDIP(5));
        dc.SetPen(wxPen(*wxWHITE,FromDIP(2)));
        auto c=add.GetPosition()+wxPoint(add.width/2,add.height/2);
        if(launchedAt){
            auto badge=loading;badge.width-=FromDIP(5);
            dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour("#38383D")));
            dc.DrawRoundedRectangle(badge,FromDIP(5));
            dc.SetTextForeground(wxColour("#FFAA73"));
            int phase=int((GetTickCount64()-launchedAt)/180%3);
            for(int j=0;j<3;++j){
                dc.SetBrush(wxBrush(wxColour(j==phase?"#FF9349":"#79797F")));
                dc.DrawCircle(badge.x+badge.width/2+(j-1)*FromDIP(12),badge.y+badge.height/2,FromDIP(3));
            }
            dc.SetPen(wxPen(*wxWHITE,FromDIP(2)));
        }
        int d=FromDIP(6);
        if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))){
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(gc->CreateLinearGradientBrush(c.x-d,c.y,c.x+d,c.y,PlusTheme::color(10),PlusTheme::color(11)));
            int r=FromDIP(2);
            gc->DrawRoundedRectangle(c.x-d-r,c.y-r,2*(d+r),2*r,r);
            gc->DrawRoundedRectangle(c.x-r,c.y-d-r,2*r,2*(d+r),r);
        }
        auto cursor=ScreenToClient(wxGetMousePosition());
        if(tabDrag>=0 && tabDrag<int(tabs.size()) && abs(cursor.x-dragOrigin.x)+abs(cursor.y-dragOrigin.y)>FromDIP(5)){
            wxRect ghost(cursor.x-FromDIP(65),FromDIP(4),FromDIP(130),FromDIP(34));
            dc.SetPen(wxPen(wxColour("#FF986F")));dc.SetBrush(wxBrush(wxColour("#424247")));dc.DrawRoundedRectangle(ghost,FromDIP(6));
            dc.SetTextForeground(*wxWHITE);dc.DrawLabel(wxControl::Ellipsize(tabs[tabDrag].label,dc,wxELLIPSIZE_END,ghost.width-FromDIP(10)),ghost,wxALIGN_CENTER);
        }
    }
    wxTimer previewTimer{this};
    wxWeakRef<PlusPreview> preview;
    void hidePreview(){
        previewTimer.Stop();
        if(preview){preview->Hide();preview->Destroy();preview=nullptr;}
    }
    static constexpr DWORD shotSize=236*132*3;
    static wxString shotName(HWND h){return wxString::Format("Local\\OrcaPLUS.Shot.%llu",(unsigned long long)(UINT_PTR)h);}
    void rememberView(){
        if(active<0 || active>=int(tabs.size()))return;
        auto& tab=tabs[active];
        wxWindow* view=tab.web.get();
        if(!view || !view->IsShownOnScreen())return;
        const auto size=view->GetClientSize();
        if(size.x<=0 || size.y<=0)return;
        double scale=std::min(double(FromDIP(236))/size.x,double(FromDIP(132))/size.y);
        wxBitmap snap(std::max(1,int(size.x*scale)),std::max(1,int(size.y*scale)));
        wxMemoryDC dst(snap);
        HWND root=GetAncestor((HWND)view->GetHandle(),GA_ROOT);
        if(!root || root!=GetForegroundWindow() || IsIconic(root))return;
        wxScreenDC src;auto origin=view->ClientToScreen(wxPoint(0,0));
        bool ok=dst.StretchBlit(0,0,snap.GetWidth(),snap.GetHeight(),&src,origin.x,origin.y,size.x,size.y);
        dst.SelectObject(wxNullBitmap);
        if(!ok)return;
        tab.shot=snap;
        if(!tab.appHandle)return;
        if(!tab.shotMap){
            auto h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,shotSize,shotName(tab.appHandle).wc_str());
            if(h)tab.shotMap=std::shared_ptr<void>(h,[](void* h){CloseHandle(h);});
        }
        if(tab.shotMap){
            auto img=snap.ConvertToImage().Scale(236,132);
            if(img.IsOk())if(auto* mem=MapViewOfFile(tab.shotMap.get(),FILE_MAP_WRITE,0,0,shotSize)){
                memcpy(mem,img.GetData(),shotSize);UnmapViewOfFile(mem);
            }
        }
    }
    void previewTab(int i,wxPoint pos){
        hidePreview();
        if(i<0 || i>=int(tabs.size()) || !frame->IsShownOnScreen())return;
        auto& t=tabs[i];
        HWND source=t.peer?t.peer:i==active?(HWND)frame->GetHandle():nullptr;
        wxString camera;
        if(t.overview)return;
        if(!i || t.peer){
            HWND host=t.peer?t.peer:(HWND)frame->GetHandle();
            bool anchored=i<int(bounds.size()) && hover==i;
            if(anchored)pos.y-=FromDIP(4);
            auto remaining=[host]()->wxString{
                int minutes=int((UINT_PTR)GetPropW(host,L"OrcaPLUS.Minutes"))-1;
                if(minutes<0 || minutes>=525600)return "Time unavailable";
                auto end=wxDateTime::Now()+wxTimeSpan::Minutes(minutes);
                return wxString::Format("%dh %02dm left  |  End ",minutes/60,minutes%60)+end.Format("%H:%M");
            };
            preview=new PlusPreview(frame,pos,remaining(),nullptr,{},wxString(),host,anchored?bounds[i].width:0);
            preview->timeLabel=remaining;
            return;
        }
        if(i==active)rememberView();
        wxBitmap fallback=t.shot;
        if(t.appHost && t.appHandle){
            auto map=OpenFileMappingW(FILE_MAP_READ,FALSE,shotName(t.appHandle).wc_str());
            if(map){
                auto* rgb=(unsigned char*)MapViewOfFile(map,FILE_MAP_READ,0,0,shotSize);
                if(rgb){
                    wxImage image(236,132);
                    memcpy(image.GetData(),rgb,shotSize);
                    fallback=wxBitmap(image);UnmapViewOfFile(rgb);
                }
                CloseHandle(map);
            }
        }
        if(fallback.IsOk())source=nullptr;
        if(!fallback.IsOk() && !t.url.empty())fallback=cachedIcon(domain(t.url),FromDIP(32));
        preview=new PlusPreview(frame,pos,t.label,source,fallback,camera);
    }
    bool activate(int idx) {
        if(idx<0 || idx>=int(tabs.size()))return false;
        auto h=printerAt(idx);
        auto& tab=tabs[idx];
        if(auto bar=controller()){
            if(rankOf(h)){
                if(!splitMode)return ::PostMessageW(bar,showContent(),(WPARAM)h,4)!=0;
                focusedPane=h;Refresh(false);
                if(h==localRoot()){frame->Raise();if(splitBase)splitBase->SetFocus();}
                else {::SetForegroundWindow(h);::PostMessageW((HWND)GetPropW(h,L"OrcaPLUS.TabBar"),showContent(),0,5);}
                return true;
            }
            if(!splitMode){
                if(tab.overview){::PostMessageW(bar,showContent(),0,3);return true;}
                return ::PostMessageW(bar,showContent(),(WPARAM)(h?h:tab.appHandle),4)!=0;
            }
            endSplit(false);
        }
        if(rankOf(h)){startGroup(printersInOrder(true));return true;}
        if(tab.appHost || tab.peer)rememberView();
        if(tab.appHost)return route(tab.appHost,tab.appHandle);
        if(tab.peer)return route(tab.peer,tab.peer);
        return showLocal(idx);
    }
    void webIcon(wxWebView* view,const wxString& key){
        if(key.empty() || key!=domain(view->GetCurrentURL()) || key.Contains("..") ||
           key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")!=wxString::npos)return;
        auto* core=static_cast<ICoreWebView2*>(view->GetNativeBackend());
        Microsoft::WRL::ComPtr<ICoreWebView2_15> browser;
        if(!core || FAILED(core->QueryInterface(IID_PPV_ARGS(&browser))))return;
        wxWeakRef<PlusTabs> owner(this);
        browser->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG,
            Microsoft::WRL::Callback<ICoreWebView2GetFaviconCompletedHandler>(
            [owner,key](HRESULT status,IStream* stream)->HRESULT{
                if(!owner || FAILED(status) || !stream)return S_OK;
                std::vector<unsigned char> bytes(1024*1024);
                ULONG n=0;
                if(FAILED(stream->Read(bytes.data(),ULONG(bytes.size()),&n)) || !n || n>=bytes.size())return S_OK;
                wxLogNull silence;
                wxMemoryInputStream input(bytes.data(),n);
                wxImage im(input,wxBITMAP_TYPE_PNG);
                if(!im.IsOk())return S_OK;
                const auto& current=owner->iconSource[key];
                if((publicIcon(key) && im.GetWidth()<22) || (current.IsOk() && current.GetWidth()>=im.GetWidth()))return S_OK;
                auto dir=owner->iconDir();
                wxFileName::Mkdir(dir,wxS_DIR_DEFAULT,wxPATH_MKDIR_FULL);
                im.SaveFile(dir+"/"+key+".png",wxBITMAP_TYPE_PNG);
                owner->setIconSource(key,im);
                if(!publicIcon(key) || im.GetWidth()>=32)owner->iconJobs.erase(key);
                return S_OK;
            }).Get());
    }
    wxPanel* webBar(wxPanel* pane,wxWebView* view,wxString home){
        wxWeakRef<PlusTabs> owner(this);
        wxWeakRef<wxWebView> page(view);
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW,[owner,page](wxWebViewEvent& e){
            // Keep unsolicited popups out of the system browser.
            e.Veto();
            auto url=e.GetURL();
            if(owner && page && owner->validURL(url) && e.GetNavigationAction()==wxWEBVIEW_NAV_ACTION_USER)
                page->CallAfter([page,url]{if(page)page->LoadURL(url);});
        });
        view->EnableContextMenu(true); // Edge provides Save image as on images.
        view->Bind(wxEVT_WEBVIEW_LOADED,[owner,page,key=domain(home)](wxWebViewEvent& e){
            e.Skip();
            if(owner && page)owner->webIcon(page.get(),key);
        });
        auto* bar=new PlusWorkspace(pane,frame,[owner,page,home](int action){
                if(!owner || !page)return;
                switch(action){
                case 0:page->LoadURL(home);break;
                case 1:if(page->CanGoBack())page->GoBack();break;
                case 2:if(page->CanGoForward())page->GoForward();break;
                case 3:page->Reload();break;
                case 4:{auto url=page->GetCurrentURL();if(owner->validURL(url)){BOOST_LOG_TRIVIAL(info)<<"Orca PLUS: external browser requested by Open in browser";wxLaunchDefaultBrowser(url);}break;}
                case 5:owner->CallAfter([owner,page](){
                    if(owner && page)for(int i=1;i<int(owner->tabs.size());++i)
                        if(owner->tabs[i].web.get()==page.get()){owner->closeTab(i);break;}
                });break;
                }
            },[page](bool forward){
                return page && (forward?page->CanGoForward():page->CanGoBack());
            });
        wxWeakRef<PlusWorkspace> strip(bar);
        auto redraw=[strip](wxWebViewEvent& e){if(strip)strip->Refresh(false);e.Skip();};
        view->Bind(wxEVT_WEBVIEW_NAVIGATED,redraw);
        view->Bind(wxEVT_WEBVIEW_LOADED,redraw);
        return bar;
    }
    bool showLocal(int idx){
        if(idx<0 || idx>=int(tabs.size()) || tabs[idx].peer || tabs[idx].appHost)return false;
        auto* base=workspace(); if (!base) return false;
        hidePreview();
        if(idx!=active)rememberView();
        auto& next=tabs[idx];
        if(next.peer){
            if(!GetPropW(next.peer,group.wc_str()))return false;
            return switchProject((HWND)frame->GetHandle(),next.peer);
        }
        if (!next.url.empty() && !next.web) {
            auto* pane=new wxPanel(base->GetParent(),wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE);
            pane->Hide();
            auto cfg=wxWebView::NewConfiguration(wxWebViewBackendEdge);
            auto folder=wxFileName(configFile()).GetPath()+"/plus-web";
            wxFileName::Mkdir(folder,wxS_DIR_DEFAULT,wxPATH_MKDIR_FULL);
            cfg.SetDataPath(folder);
            cfg.EnablePersistentStorage(true);
            auto* view=wxWebView::New(cfg);
            if(!view || !view->Create(pane,wxID_ANY,next.url,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE)){
                pane->Destroy();
                plusNotice("WebView2 unavailable","Orca PLUS",wxOK|wxICON_ERROR,frame);
                return false;
            }
            next.web=view;next.webPane=pane;publishApp(next);
            auto* stack=new wxBoxSizer(wxVERTICAL);
            pane->SetSizer(stack);
            stack->Add(webBar(pane,view,next.url),0,wxEXPAND);
            stack->Add(view,1,wxEXPAND);
            base->GetContainingSizer()->Add(pane,1,wxEXPAND);
        }
        if (!next.device.empty()) {
            auto* dm=wxGetApp().getDeviceManager();
            if (!dm || !dm->get_my_machine(next.device)) {
                plusNotice(_L("Printer not found"),"Orca PLUS",wxOK|wxICON_INFORMATION,frame);return false;
            }
        }
        if (tabs[active].web) tabs[active].webPane->Hide();
        if(cameraBoard)cameraBoard->Hide();
        base->Show(!next.overview && (!next.web || splitMode));
        if (next.webPane) next.webPane->Show();
        frame->Layout();
        if(next.overview && cameraBoard)cameraBoard->update();
        if (!next.device.empty()) frame->jump_to_monitor(next.device);
        else if (!idx && !tabs[active].device.empty()) frame->select_tab(TAB_ID_PREPARE);
        active=idx; arrange(); Refresh(false);
        return true;
    }
    void append(TabEntry entry) {
        for (size_t i=1;i<tabs.size();++i)
            if ((tabs[i].device==entry.device && tabs[i].url==entry.url) || (tabs[i].appHost && entry.label==tabs[i].label && domain(entry.url)==tabs[i].appDomain)) {activate(int(i));return;}
        tabs.push_back(entry);
        if (!activate(int(tabs.size())-1)) tabs.pop_back();
        update(); arrange(); Refresh(false);
    }
    int hotX=-1, downX=-1;
    HWND downPeer=nullptr;
    int closeHit(wxPoint pt) const {
        int i=hit(pt);
        return i>=0 && i<int(tabs.size()) && pt.x>=bounds[i].GetRight()-FromDIP(22) ? i : -1;
    }
    static UINT transferRequest(){return RegisterWindowMessageW(L"OrcaPLUS.TransferView.v1");}
    bool acceptView(HWND old,HWND child){
        auto host=(HWND)GetPropW(old,L"OrcaPLUS.AppRoot");
        if(!host || host==localRoot() || !GetPropW(host,group.wc_str()) || GetAncestor(old,GA_ROOT)!=host)return false;
        TabEntry tab;tab.label=atomLabel(old,L"OrcaPLUS.AppLabel");
        if(tab.label.empty())return false;
        if(!child){
            tab.url=atomLabel(old,L"OrcaPLUS.TransferURL");
            if(tab.url.empty() || !validURL(tab.url))return false;
            CallAfter([this,tab]{syncProjects();append(tab);showLocal(0);});return true;
        }
        return false;
    }
    static UINT closeRequest(){return RegisterWindowMessageW(L"OrcaPLUS.CloseProjectTab.v1");}
    void closeProject(bool instance=false){
        if(splitMode)endSplit();
        if(!frame->IsEnabled() || frame->IsBeingDeleted() || launchedAt)return;
        syncProjects();
        HWND self=(HWND)frame->GetHandle(),next=nullptr;
        auto session=group;
        for(size_t j=1;j<tabs.size();++j){
            HWND h=tabs[j].peer;
            if(!h)continue;
            if(GetPropW(h,session.wc_str()) && (!next || (UINT_PTR)GetPropW(h,L"OrcaPLUS.Parked")>(UINT_PTR)GetPropW(next,L"OrcaPLUS.Parked")))next=h;
        }
        if(!next){closeAll();return;}
        WINDOWPLACEMENT pos{};pos.length=sizeof(pos);
        if(!GetWindowPlacement(self,&pos))return;
        pos.flags=0;pos.showCmd=IsZoomed(self)?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
        // Let Orca ask about unsaved changes before revealing the remaining project.
        HWND bar=(HWND)GetPropW(next,L"OrcaPLUS.TabBar");
        closingOne=bar && GetAncestor(bar,GA_ROOT)==next;
        wxWeakRef<PlusTabs> live(this);
        if(!frame->Close()){if(live)live->closingOne=false;return;}
        if(!GetPropW(next,session.wc_str()))return;
        if(live && live->closingOne){
            for(auto& entry:live->tabs){
                if(!entry.appHandle || entry.appHost)continue;
                if(entry.web && !entry.url.empty()){
                    auto link=entry.url;
                    if(link.size()>240)continue;
                    ATOM url=GlobalAddAtomW(link.wc_str());
                    if(url){
                        ::SetPropW(entry.appHandle,L"OrcaPLUS.TransferURL",(HANDLE)(UINT_PTR)url);
                        DWORD_PTR result=0;
                        ::SendMessageTimeoutW(bar,transferRequest(),(WPARAM)entry.appHandle,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,1500,&result);
                        ::RemovePropW(entry.appHandle,L"OrcaPLUS.TransferURL");GlobalDeleteAtom(url);
                    }
                }
            }
        }
        RemovePropW(next,L"OrcaPLUS.Parked");
        if(!SetWindowPlacement(next,&pos))ShowWindowAsync(next,pos.showCmd);
        SetForegroundWindow(next);
    }
    void closeTab(int i) {
        if(splitMode)endSplit();
        if(i==0){closeProject();return;}
        if(tabs[i].peer){
            HWND peer=tabs[i].peer;
            HWND bar=(HWND)GetPropW(peer,L"OrcaPLUS.TabBar");
            if(bar && GetAncestor(bar,GA_ROOT)==peer && activate(i))
                ::PostMessageW(bar,closeRequest(),(WPARAM)frame->GetHandle(),0);
            return;
        }
        if (i<=0 || (i==active && !activate(0))) return;
        if(tabs[i].overview && cameraBoard){
            cameraBoard->GetContainingSizer()->Detach(cameraBoard);cameraBoard->Destroy();cameraBoard=nullptr;
        }
        if(tabs[i].appHost){route(tabs[i].appHost,tabs[i].appHandle,true);return;}
        if (tabs[i].web) {
            releaseApp(tabs[i].appHandle);
            auto* view=tabs[i].webPane.get();
            view->GetContainingSizer()->Detach(view); view->Destroy();
        }
        tabs.erase(tabs.begin()+i);
        if (i<active) --active;
        hover=-1; arrange(); Refresh(false);
    }
    wxWeakRef<PlusGrid> picker;
    struct App {wxString label,type,target,colour;};
    wxString configFile() const {
        wxString shared;
        if(wxGetEnv("ORCA_PLUS_APP_LIST",&shared) && !shared.empty())return shared;
        return wxString::FromUTF8(data_dir())+"/plus-apps.ini";
    }
    std::vector<App> apps(){
        const std::vector<App> defaults={
            {"MakerWorld","WEB","https://makerworld.com/","#50B986"},
            {"Aimia","WEB","https://makerworld.com/de/makerlab/aimia/landingPage","#75BEEF"},
            {"Printables","WEB","https://www.printables.com/","#FFA055"},
            {"Snapmaker Models","WEB","https://space.snapmaker.com/en/models?tab=featured","#DDDDDD"},
            {"Split3MF","WEB","https://split3mf.com/","#FE997B"},
            {"Sloyd","WEB","https://www.sloyd.ai/","#84B9DE"},
            {"Tripo","WEB","https://studio.tripo3d.com/","#AF98FA"},
            {"iDither","WEB","https://idither.com/","#D7A5E0"}};
        wxFileConfig f("Orca PLUS","",configFile(),"",wxCONFIG_USE_LOCAL_FILE);
        std::vector<App> list;
        const bool legacy=!f.HasEntry("/apps/defaults_version");
        bool savedSlots=false, stockOnly=true, oldPlaceholder=false;
        for(int i=0;i<11;++i){
            const auto key=wxString::Format("/apps/%d/",i);
            // wxFileConfig::Read creates absent groups. Look for an actual saved slot first.
            if(!f.HasEntry(key+"type"))continue;
            savedSlots=true;
            App app{f.Read(key+"label",wxString()),f.Read(key+"type",wxString()),
                    f.Read(key+"target",wxString()),f.Read(key+"colour",wxString())};
            if(app.type!="WEB" && app.type!="EXTERNAL")continue;
            if(legacy && app.type=="WEB"){
                if(app.label=="iDither" && app.target.empty()){
                    oldPlaceholder=true;
                    app=defaults.back();
                }
                if(app.label=="Snapmaker" && app.target=="https://www.snapmaker.com/")app=defaults[3];
            }
            if(app.target.empty())continue;
            if(std::none_of(defaults.begin(),defaults.end(),[&](const App& d){
                return app.type==d.type && app.target==d.target && app.label==d.label;
            }))stockOnly=false;
            list.push_back(std::move(app));
        }
        // Seed new profiles and upgrade the original placeholder grid. A saved
        // edit, including removal of every shortcut, always takes precedence.
        if(legacy && (!savedSlots || (stockOnly && oldPlaceholder)))list=defaults;
        list.resize(11);
        return list;
    }
    bool validURL(const wxString& url) {
        wxURI uri(url);
        if((uri.GetScheme()=="https" || uri.GetScheme()=="http") && !uri.GetServer().empty() && uri.GetUserInfo().empty()) return true;
        plusNotice(_L("Invalid URL"),"Orca PLUS",wxOK|wxICON_WARNING,frame);return false;
    }
    void loadTile(PlusTile& tile){
        tile.image=wxNullBitmap;tile.iconKey.clear();
        if(tile.type=="WEB" && plusCameraURL(tile.target)){
            tile.iconKey=domain(tile.target);tile.image=cachedIcon(tile.iconKey,FromDIP(22));
        }
    }
    void menu() {
        if(picker && picker->IsShown()){picker->dismiss();return;}
        std::vector<PlusTile> tiles;

        syncProjects();
        std::vector<PlusTile> printers;
        auto& presets=wxGetApp().preset_bundle->printers;
        const auto& selected=presets.get_selected_preset();
        for(auto& p:presets.get_presets()){
            bool current=p.name==selected.name;
            if(p.is_default || p.is_project_embedded || (!current && (!p.is_visible || !p.is_compatible)))continue;
            wxString name=wxString::FromUTF8(p.name);
            wxString label=p.is_system && p.config.has("printer_model")?wxString::FromUTF8(p.config.opt_string("printer_model")):name;
            if(label.empty())label=name;
            PlusTile tile{label,p.is_system?"SYSTEM":"USER","",[this,name]{newPrinter(name);}};
            wxString cover;
            brandKey(p.config.has("printer_model")?wxString::FromUTF8(p.config.opt_string("printer_model")):wxString(),name,&cover);
            if(!cover.empty())tile.image=scaledIcon(readIcon(cover),FromDIP(29));
            if(p.is_system){
                auto it=std::find_if(printers.begin(),printers.end(),[&](const PlusTile& t){return t.type=="SYSTEM" && t.label==label;});
                if(it!=printers.end()){
                    if(current)*it=tile;
                    continue;
                }
            }
            printers.push_back(tile);
        }
        std::stable_sort(printers.begin(),printers.end(),[](auto& a,auto& b){
            if(a.type!=b.type)return a.type=="USER";
            return a.label.CmpNoCase(b.label)<0;
        });
        if(printers.size()>4)printers.resize(4);
        for(size_t i=0;i<printers.size();++i)tiles.push_back(printers[i]);
        while(tiles.size()<4)tiles.push_back({"","","",{}});
        auto list=apps();
        for(int i=0;i<11;++i) {
            auto app=list[i];
            tiles.push_back({app.label,app.type,app.colour,[this,i]{
                auto app=apps()[i];
                if(app.target.empty())return;
                if(app.type=="EXTERNAL"){
                    wxFileName exe(app.target);
                    if(!exe.IsAbsolute()||exe.GetExt().CmpNoCase("exe")!=0||!exe.FileExists()||
                        reinterpret_cast<INT_PTR>(::ShellExecuteW((HWND)frame->GetHandle(),L"open",app.target.wc_str(),nullptr,exe.GetPath().wc_str(),SW_SHOWNORMAL))<=32)
                        plusNotice("Cannot launch the external program. Check its path in Edit List.","Orca PLUS",wxOK|wxICON_WARNING,frame);
                    return;
                }
                if(app.type=="WEB"){if(validURL(app.target))append({app.label,{},app.target});return;}
            }});
            auto& tile=tiles.back();tile.target=app.target;loadTile(tile);
        }
        auto manage=[this](std::vector<PlusTile>& data){
            wxFileConfig file("Orca PLUS","",configFile(),"",wxCONFIG_USE_LOCAL_FILE);
            for(int i=0;i<11;++i){
                auto key=wxString::Format("/apps/%d/",i);
                auto& tile=data[i+4];
                file.Write(key+"label",tile.label);file.Write(key+"type",tile.type);
                file.Write(key+"target",tile.target);file.Write(key+"colour",tile.colour);
                loadTile(tile);
            }
            file.Write("/apps/defaults_version",2L);
            return file.Flush();
        };
        tiles.push_back({"Edit List","","#FFA17A",[]{}});
        const auto profiles=printers;
        picker=new PlusGrid(this,ClientToScreen(add.GetPosition()),std::move(tiles),add.GetSize(),std::move(printers),manage);
        picker->setPreview([weak=wxWeakRef<PlusTabs>(this),profiles](int i,wxPoint pos){
            if(!weak || weak->IsBeingDeleted())return;
            auto* self=weak.get();
            self->hidePreview();
            if(i<0 || i>=15)return;
            if(i<4){
                if(i>=int(profiles.size()))return;
                const auto& profile=profiles[i];
                for(int j=0;j<int(self->tabs.size());++j)if(self->tabs[j].url.empty() && self->tabs[j].label==profile.label){
                    self->previewTab(j,pos);return;
                }
                if(profile.image.IsOk())self->preview=new PlusPreview(self->frame,pos,profile.label,nullptr,profile.image,{});
                return;
            }
            auto app=self->apps()[i-4];
            if(app.target.empty())return;
            if(app.type=="WEB"){
                for(int j=0;j<int(self->tabs.size());++j)if(self->tabs[j].url==app.target){
                    self->previewTab(j,pos);return;
                }
            }
        });
    }
public:
    // Hand off only after the current editor accepts Close, including its save prompt.
    void closeAll(bool confirmed=false){
        closingOne=false;
        if(splitMode)endSplit();
        if(!frame->IsEnabled() || frame->IsBeingDeleted())return;
        syncProjects();
        if(launchedAt){quitAfterLaunch=true;return;}
        if(!confirmed && std::any_of(tabs.begin(),tabs.end(),[](const auto& t){
            return t.web || t.appHost || !t.url.empty();
        })){
            if(plusNotice("Have you saved your work in all websites and web apps?\nClosing Orca PLUS will close all web tabs.","Close Orca PLUS",wxYES_NO|wxNO_DEFAULT|wxICON_WARNING,frame)!=wxYES)return;
        }
        auto session=group;
        HWND self=(HWND)frame->GetHandle();
        HWND next=nullptr;
        for(const auto& t:tabs)if(t.peer && GetPropW(t.peer,session.wc_str())){
            next=t.peer;break;
        }
        WINDOWPLACEMENT pos{};pos.length=sizeof(pos);
        GetWindowPlacement(self,&pos);
        pos.showCmd=IsZoomed(self)?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
        if(!frame->Close())return;
        if(IsWindow(self) && !session.empty())RemovePropW(self,session.wc_str());
        if(!next || !GetPropW(next,session.wc_str()))return;
        RemovePropW(next,L"OrcaPLUS.Parked");
        if(!SetWindowPlacement(next,&pos))ShowWindowAsync(next,pos.showCmd);
        SetForegroundWindow(next);
        HWND bar=(HWND)GetPropW(next,L"OrcaPLUS.TabBar");
        if(bar && GetAncestor(bar,GA_ROOT)==next)
            ::PostMessageW(bar,RegisterWindowMessageW((session+".Exit").wc_str()),0,0);
    }
    bool quitAfterLaunch=false;
    ~PlusTabs() override {
        if(profileView)UnmapViewOfFile(profileView);if(profileMap)CloseHandle(profileMap);for(auto& t:tabs)if(t.web)releaseApp(t.appHandle);if(jobAtom)GlobalDeleteAtom(jobAtom);hidePreview();releaseGate();if(caption)GlobalDeleteAtom(caption);}
    void onFrameShow(wxShowEvent& e) {
        e.Skip();
        if (e.IsShown()) install();
    }
    void onRestore(wxIconizeEvent& e){
        e.Skip();
        if(e.IsIconized()){hidePreview();return;}
        CallAfter([this]{
            if(frame->IsBeingDeleted()||frame->IsIconized()||!frame->IsShown())return;
            if(splitMode)tileSplit();
            if(auto* pl=frame->plater())if(auto* canvas=pl->get_current_canvas3D()){
                canvas->set_as_dirty();canvas->request_extra_frame();
            }
            frame->Refresh(false);
        });
    }
    void followSplit(wxMoveEvent& e){e.Skip();if(splitMode && !frame->IsIconized())tileSplit();}
    PlusTabs(wxWindow* parent,MainFrame* owner) : CenteredTitle(parent),frame(owner),timer(this) {
        SetName("Orca PLUS Tabs");
        wxString from,session;unsigned long long source=0;
        if(wxGetEnv("ORCA_PLUS_FROM",&from) && from.ToULongLong(&source) && wxGetEnv("ORCA_PLUS_GROUP",&session)){
            auto hwnd=(HWND)(UINT_PTR)source;
            if(IsWindow(hwnd) && GetPropW(hwnd,session.wc_str())){
                frame->Bind(wxEVT_SHOW,[owner,hwnd,session,firstShow=true](wxShowEvent& e)mutable{
                    e.Skip();
                    if(!e.IsShown() || !firstShow)return;
                    firstShow=false;
                    if(!GetPropW(hwnd,session.wc_str()))return;
                    RECT r{};
                    if(GetWindowRect(hwnd,&r)){
                        if(IsZoomed(hwnd))owner->Maximize(true);
                        else owner->SetSize(r.left,r.top,r.right-r.left,r.bottom-r.top);
                    }
                });
            }
        }
        Bind(wxEVT_ERASE_BACKGROUND,[](wxEraseEvent&){});
        Bind(wxEVT_SIZE,[this](wxSizeEvent& e){
            e.Skip();int h=GetParent()->GetClientSize().y-GetPosition().y;
            if(h>0 && h!=GetSize().y) SetSize(GetSize().x,h);
            Refresh(false);
        });
        Bind(wxEVT_PAINT,&PlusTabs::paint,this);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){install();update();},timer.GetId());
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            if(tabDrag<0 && hover==int(tabs.size())+2 && (!cameraBoard || !cameraBoard->IsShownOnScreen()) &&
               cameraBtn.Contains(ScreenToClient(wxGetMousePosition()))){
                hidePreview();
                auto pos=ClientToScreen(wxPoint(cameraBtn.x,cameraBtn.GetBottom()+FromDIP(5)));
                auto cams=printersInOrder(false);
                if(!cams.empty())preview=new PlusPreview(frame,pos,"Camera View",nullptr,{},{},nullptr,0,std::move(cams));
                return;
            }
            if(tabDrag<0 && hover>=0 && hover<int(tabs.size()) && hover<int(bounds.size()) && hotX<0 && hit(ScreenToClient(wxGetMousePosition()))==hover){
                auto r=bounds[hover];
                previewTab(hover,ClientToScreen(wxPoint(r.x,r.GetBottom()+FromDIP(5))));
            }
        },previewTimer.GetId());
        timer.Start(350);
        frame->Bind(wxEVT_SHOW,&PlusTabs::onFrameShow,this);
        frame->Bind(wxEVT_ICONIZE,&PlusTabs::onRestore,this);
        frame->Bind(wxEVT_MOVE,&PlusTabs::followSplit,this);
        CallAfter([this]{ install();if(installed)update(); });
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            int i=hit(e.GetPosition());
            if(tabDrag>=0){hidePreview();SetCursor(wxCursor(wxCURSOR_HAND));Refresh(false);Update();return;}
            if(i!=hover){
                if(i==int(tabs.size()))SetToolTip("New tab\\nOpen a printer, app or website.");
                else if(i==int(tabs.size())+1)SetToolTip("Split view\\nArrange two to four printer windows. Drag tabs to swap panes.");
                else if(i==int(tabs.size())+2 && cameraBoard && cameraBoard->IsShown())UnsetToolTip();
                else UnsetToolTip();
            }
            int x=closeHit(e.GetPosition());
            if (i!=hover || x!=hotX) { hidePreview();
                if(x<0&&i>=0&&i<int(tabs.size())&&printerAt(i)&&!PlusU1Preview::request(printerAt(i))){
                    const auto watch=plusMonitorDir(printerAt(i))+"watch";
                    if(!plusFresh(watch,1))plusWrite(watch,"1");
                }
                if(x<0 && i>=0 && (i<int(tabs.size()) || (i==int(tabs.size())+2 && (!cameraBoard || !cameraBoard->IsShown()))))previewTimer.StartOnce(420);hover=i;hotX=x;Refresh(false); }
        });
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent&){hidePreview();hover=hotX=-1;Refresh(false);});
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){SetCursor(wxNullCursor);tabDrag=downX=hotX=-1;Refresh(false);});
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent& e){
            if(tabDrag>=0){
                SetCursor(wxNullCursor);
                int i=tabDrag,j=hit(e.GetPosition());tabDrag=-1;
                Refresh(false);
                if(HasCapture())ReleaseMouse();
                if(i>=int(tabs.size()) || tabs[i].peer!=downPeer)return;
                auto delta=e.GetPosition()-dragOrigin;
                if(std::abs(delta.x)+std::abs(delta.y)<FromDIP(6)){if(i==j)activate(i);return;}
                auto src=printerAt(i);
                bool tab=j>=0 && j<int(tabs.size());
                HWND dst=tab?printerAt(j):nullptr;
                if(src && !tab && e.GetY()>=GetClientSize().y){
                    auto pt=ClientToScreen(e.GetPosition());
                    if(splitMode){
                        for(size_t n=0;n<panes.size();++n)if(slots[n].Contains(pt)){dst=panes[n].hwnd;break;}
                    }else for(HWND h:printersInOrder(true)){
                        RECT rect;if(GetWindowRect(h,&rect) && PtInRect(&rect,POINT{pt.x,pt.y})){dst=h;break;}
                    }
                }
                if(src && src==dst)return;
                if(src && (rankOf(src) || rankOf(dst))){
                    changeGroup(src,dst==src?nullptr:dst);return;
                }
                if(!tab || i==j || tabs[i].overview || tabs[j].overview || rankOf(dst))return;
                auto a=src?src:tabs[i].appHandle,b=dst?dst:tabs[j].appHandle;
                if(a && b){
                    auto propA=src?L"OrcaPLUS.Order":L"OrcaPLUS.AppOrder";
                    auto propB=dst?L"OrcaPLUS.Order":L"OrcaPLUS.AppOrder";
                    auto x=GetPropW(a,propA),y=GetPropW(b,propB);
                    if(x && y){SetPropW(a,propA,y);SetPropW(b,propB,x);}
                }
                Refresh(false);return;
            }
            int i=downX;
            if(i<0){e.Skip();return;}
            downX=hotX=hover=-1;
            if(HasCapture())ReleaseMouse();
            Refresh(false);
            if(i==closeHit(e.GetPosition()) && tabs[i].peer==downPeer)closeTab(i);
        });
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){
            hidePreview();
            int i=hit(e.GetPosition());
            if (i<0) {e.Skip();return;}
            if (i==int(tabs.size())) {menu();return;}
            if(i==int(tabs.size())+1){chooseSplit();return;}
            if(i==int(tabs.size())+2){if(splitMode)endSplit();cameraOverview();return;}
            if (closeHit(e.GetPosition())==i){
                downPeer=tabs[i].peer;hotX=downX=i;CaptureMouse();Refresh(false);
            }
            else {dragOrigin=e.GetPosition();tabDrag=i;downPeer=tabs[i].peer;CaptureMouse();}
        });
    }
    WXLRESULT MSWWindowProc(WXUINT msg,WXWPARAM wp,WXLPARAM lp) override {
        if(msg>=0xC000 && msg==paneReady()){
            if(splitMode && GetPropW((HWND)wp,L"OrcaPLUS.SplitOwner")==GetHandle()){
                tileSplit();
                for(auto* bar:dividers)if(bar){bar->Refresh(false);bar->Update();}
            }
            return 0;
        }
        if(msg>=0xC000 && msg==paneMessage()){
            if(!lp)resetPane();
            else {
                pendingPane=wxRect(short(LOWORD(wp)),short(HIWORD(wp)),LOWORD(lp),HIWORD(lp));
                if(!paneQueued){
                    paneQueued=true;
                    MSG newest{};
                    while(::PeekMessageW(&newest,(HWND)GetHandle(),msg,msg,PM_REMOVE)){
                        if(!newest.lParam){resetPane();pendingPane=wxRect();break;}
                        pendingPane=wxRect(short(LOWORD(newest.wParam)),short(HIWORD(newest.wParam)),LOWORD(newest.lParam),HIWORD(newest.lParam));
                    }
                    if(!pendingPane.IsEmpty())placePane(pendingPane);
                    paneQueued=false;
                }
            }
            return 0;
        }
        if(msg==WM_COPYDATA && lp){
            auto* data=reinterpret_cast<const COPYDATASTRUCT*>(lp);
            if(data->dwData==0x504C5532 && data->lpData && data->cbData>=2 && data->cbData<=65536 && !(data->cbData%2)){
                const auto* path=static_cast<const wchar_t*>(data->lpData);
                if(path[data->cbData/2-1] || !installed || !wxGetApp().preset_bundle)return 0;
                wxString doc(path);
                if(!doc.empty() && (!wxFileName(doc).IsAbsolute() || wxFileName(doc).GetExt().Lower()!="3mf" || !wxFileExists(doc)))return 0;
                CallAfter([this,doc]{
                    if(frame->IsIconized())frame->Iconize(false);
                    frame->Raise();
                    auto& printers=wxGetApp().preset_bundle->printers;
                    if(launchedAt){plusNotice("A printer tab is loading. Please open the next tab when it is ready.","Orca PLUS",wxOK,frame);return;}
                    if(!printers.get_presets().empty())newPrinter(wxString::FromUTF8(printers.get_selected_preset().name),doc);
                });
                return 1;
            }
        }
        if(msg>=0xC000 && msg==transferRequest())return acceptView((HWND)wp,(HWND)lp)?1:0;
        if(msg>=0xC000 && msg==showContent()){
            if(lp==5){if(auto* base=workspace())base->SetFocus();return 0;}
            if(lp==2){showLocal(0);return 0;}
            CallAfter([this,h=(HWND)wp,cmd=int(lp)]{
                if(cmd==3){if(splitMode)endSplit(false);cameraOverview();return;}
                int i=findView(h);if(i<0)return;
                if(cmd==4){activate(i);return;}
                if(tabs[i].peer || tabs[i].appHost)return;
            if(cmd==1){if(i && tabs[i].web)closeTab(i);}
                else showLocal(i);
            });return 0;
        }
        if(msg>=0xC000 && msg==groupChange()){
            CallAfter([this,a=(HWND)wp,b=(HWND)lp]{if(splitMode)changeGroup(a,b);});return 0;
        }
        if(msg>=0xC000 && msg==groupStart()){
            CallAfter([this]{syncProjects();if(rankOf(localRoot()))startGroup(printersInOrder(true));});return 0;
        }
        if(msg>=0xC000 && msg==splitStop()){CallAfter([this]{endSplit();});return 0;}
        if(msg>=0xC000 && msg==RegisterWindowMessageW(L"OrcaPLUS.UpdateClose.v1")){
            // Use the ordinary close path so web tabs, projects and queued jobs
            // can veto the restart. A timed-out updater no longer owns its event.
            CallAfter([this, pid=static_cast<unsigned long>(wp)]{
                const auto name=wxString::Format("Local\\OrcaPLUS.UpdateCancel.%lu",pid);
                HANDLE cancel=OpenEventW(EVENT_MODIFY_STATE,FALSE,name.wc_str());
                if(!cancel)return;
                if(!launchedAt)closeAll();
                if(!wxGetApp().is_closing())SetEvent(cancel);
                CloseHandle(cancel);
            });
            return 0;
        }
        if(msg>=0xC000 && msg==RegisterWindowMessageW(L"OrcaPLUS.NewTab.v1")){
            CallAfter([this]{
                if(frame->IsIconized())frame->Iconize(false);
                frame->Raise();
                auto& printers=wxGetApp().preset_bundle->printers;
                if(!printers.get_presets().empty())newPrinter(wxString::FromUTF8(printers.get_selected_preset().name));
            });
            return 0;
        }
        if(msg>=0xC000 && !group.empty() && msg==RegisterWindowMessageW((group+".Exit").wc_str())){
            CallAfter([this]{closeAll(true);});return 0;
        }
        if(msg && msg==closeRequest()){
            if(!group.empty() && GetPropW((HWND)wp,group.wc_str()) && IsWindowVisible((HWND)frame->GetHandle()))
                closeProject();
            return 0;
        }
        if (msg==WM_NCHITTEST && hit(ScreenToClient(wxPoint(static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp)))))>=0)
            return HTCLIENT;
        return CenteredTitle::MSWWindowProc(msg,wp,lp);
    }
};
}
