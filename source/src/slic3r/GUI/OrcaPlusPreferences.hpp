#include "PlusNotice.hpp"
#pragma once
#include <wx/simplebook.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <cmath>
#include "I18N.hpp"
#include "Widgets/CheckBox.hpp"
#include <wx/slider.h>
#include <wx/dirdlg.h>
#include <wx/choice.h>
#include <wx/statbmp.h>
#include <wx/checkbox.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/uri.h>
#include <wx/wfstream.h>
#include <wx/file.h>
#include <wx/filename.h>
#include "OrcaPlusSounds.hpp"
#include "OrcaPlusAlerts.hpp"
namespace Slic3r::GUI {
namespace PlusPrefs {
using Json=nlohmann::json;
inline Json load(const wxString& path){
    wxLogNull silent;
    wxFile input;wxString data;
    if(input.Open(path)&&input.Length()<4194304&&input.ReadAll(&data,wxConvUTF8)){
        if(data.StartsWith(wxString(wxChar(0xfeff))))data.Remove(0,1);
        return Json::parse(data.ToStdString(wxConvUTF8),nullptr,false);
    }
    return {};
}
inline wxString text(const std::string& str){return wxString::FromUTF8(str);}
class ActionButton final : public wxControl {
    bool hover=false,pressed=false,vertical=false;
    wxColour fill{"#39393F"},end;
    void activate(){
        wxCommandEvent click(wxEVT_BUTTON,GetId());
        click.SetEventObject(this);
        ProcessWindowEvent(click);
    }
    void paint(wxPaintEvent&){
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));dc.Clear();
        wxRect rect=GetClientRect();rect.Deflate(1);
        if(rect.width<4 || rect.height<4)return;
        wxColour bg=fill;
        if(pressed)bg=wxColour("#FF995A");
        auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc));
        if(gc){
            gc->SetPen(hover||HasFocus()?wxPen(wxColour("#FF965C"),FromDIP(2)):*wxTRANSPARENT_PEN);
            gc->SetBrush(wxBrush(bg));
            if(end.IsOk()&&!pressed)
                gc->SetBrush(gc->CreateLinearGradientBrush(0,0,vertical?0:rect.width,vertical?rect.height:0,bg,end));
            gc->DrawRoundedRectangle(rect.x,rect.y,rect.width,rect.height,FromDIP(6));
            gc.reset();
        }else{
            if(end.IsOk()&&!pressed)dc.GradientFillLinear(rect,bg,end,vertical?wxSOUTH:wxEAST);
            else{dc.SetBrush(wxBrush(bg));dc.SetPen(*wxTRANSPARENT_PEN);dc.DrawRoundedRectangle(rect,FromDIP(6));}
        }
        auto channel=[](double n){n/=255.;return n<=.04045?n/12.92:std::pow((n+.055)/1.055,2.4);};
        auto mid=[&](int a,int b){return channel(end.IsOk()&&!pressed?(a+b)*.5:a);};
        const auto last=end.IsOk()?end:bg;
        double l=.2126*mid(bg.Red(),last.Red())+.7152*mid(bg.Green(),last.Green())+.0722*mid(bg.Blue(),last.Blue());
        dc.SetTextForeground(l>.179?*wxBLACK:*wxWHITE);
        wxFont font=GetFont();dc.SetFont(font);
        while(dc.GetTextExtent(GetLabel()).x>rect.width-FromDIP(6)&&font.GetPointSize()>7){
            font.SetPointSize(font.GetPointSize()-1);dc.SetFont(font);
        }
        dc.DrawLabel(GetLabel(),rect,wxALIGN_CENTER);
    }
public:
    ActionButton(wxWindow* p,const wxString& name,int width,int h):wxControl(p,wxID_ANY,wxDefaultPosition,p->FromDIP(wxSize(width,h)),wxBORDER_NONE){
        SetName(name);SetLabel(name);SetMinSize(p->FromDIP(wxSize(width,h)));
        SetBackgroundStyle(wxBG_STYLE_PAINT);SetCursor(wxCURSOR_HAND);
        Bind(wxEVT_PAINT,&ActionButton::paint,this);
        Bind(wxEVT_ENTER_WINDOW,[this](wxMouseEvent& e){hover=true;Refresh();e.Skip();});
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){hover=false;Refresh();e.Skip();});
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent&){SetFocus();pressed=true;CaptureMouse();Refresh();});
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){pressed=false;Refresh();});
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent& e){
            bool fire=pressed&&GetClientRect().Contains(e.GetPosition());
            pressed=false;if(HasCapture())ReleaseMouse();Refresh();if(fire)activate();
        });
        Bind(wxEVT_KEY_DOWN,[this](wxKeyEvent& e){if(e.GetKeyCode()==WXK_RETURN || e.GetKeyCode()==WXK_SPACE)activate();else e.Skip();});
        Bind(wxEVT_SET_FOCUS,[this](wxFocusEvent& e){Refresh();e.Skip();});
        Bind(wxEVT_KILL_FOCUS,[this](wxFocusEvent& e){Refresh();e.Skip();});
    }
    void colors(wxColour c,wxColour second=wxNullColour,bool topToBottom=false){
        fill=c;end=second;vertical=topToBottom;Refresh();
    }
};
inline ActionButton* button(wxWindow* p,const wxString& name,int width=72,int height=30){
    return new ActionButton(p,name,width,height);
}
class SettingsBook final : public wxSimplebook {
public:
    explicit SettingsBook(wxWindow* p):wxSimplebook(p,wxID_ANY){}
    wxSize DoGetBestSize() const override {
        if(auto* child=GetCurrentPage())return child->GetBestSize();
        return wxSimplebook::DoGetBestSize();
    }
};
inline wxStaticText* label(wxWindow* p,const wxString& name,bool title=false){
    auto* l=new wxStaticText(p,wxID_ANY,name,wxDefaultPosition,p->FromDIP(wxSize(100,-1)),wxST_NO_AUTORESIZE|wxST_ELLIPSIZE_END);
    l->SetForegroundColour(wxColour(title?"#FFF6F4":"#C1C1CC"));
    if(title)l->SetFont(l->GetFont().Bold());
    l->SetMinSize(p->FromDIP(wxSize(75,title?23:21)));return l;
}
struct Tone : wxPanel {
    ::CheckBox* active;
    wxStaticText* name;
    wxString file;
    std::function<void()> changed;
    Tone(wxWindow* p,const wxString& title):wxPanel(p){
        SetBackgroundColour(wxColour("#303036"));
        auto* stack=new wxBoxSizer(wxVERTICAL);
        auto* head=new wxBoxSizer(wxHORIZONTAL);
        active=new ::CheckBox(this);active->SetName(title);
        head->Add(active,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(5));
        auto* caption=label(this,title,true);
        caption->Bind(wxEVT_LEFT_UP,[this](wxMouseEvent&){active->SetValue(!active->GetValue());changed();});
        head->Add(caption,1,wxALIGN_CENTER_VERTICAL);
        stack->Add(head,0,wxEXPAND|wxLEFT|wxTOP,FromDIP(6));
        auto* row=new wxBoxSizer(wxHORIZONTAL);name=label(this,"Windows default");
        row->Add(name,1,wxALIGN_CENTER_VERTICAL|wxLEFT,FromDIP(4));
        auto add=[&](const char* title,int w){
            auto* b=button(this,title,w);row->Add(b,0,wxLEFT,FromDIP(5));return b;
        };
        add("Browse",76)->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){
            wxFileDialog dlg(this,"Choose sound","","","WAV or MP3|*.wav;*.mp3",wxFD_OPEN|wxFD_FILE_MUST_EXIST);
            if(dlg.ShowModal()!=wxID_OK)return;
            set({true,dlg.GetPath()});changed();
        });
        add("Play",56)->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){
            if(!file.empty()&&!wxFileExists(file)){plusNotice("Sound file unavailable. Choose a new file.","Orca PLUS",wxOK,this);return;}
            PlusAudio::play(file);
        });
        add("Reset",62)->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){set({active->GetValue(),{}});changed();});
        active->Bind(wxEVT_TOGGLEBUTTON,[this](wxCommandEvent& e){e.Skip();changed();});
        stack->Add(row,0,wxEXPAND|wxALL,FromDIP(6));SetSizer(stack);
    }
    void set(const PlusAudio::Setting& item){
        active->SetValue(item.enabled);file=item.file;
        name->SetLabel(file.empty()?wxString("Windows default"):wxFileName(file).GetFullName());
        name->SetToolTip(file.empty()?wxString("Windows default"):file);
    }
    PlusAudio::Setting get() const{return {active->GetValue(),file};}
};
class Panel final : public wxPanel {
    wxSimplebook* book;
    std::vector<ActionButton*> nav;
    wxChoice *preset,*source,*camera;
    wxTextCtrl* url;
    wxStaticText *info,*feedback,*printerStatus;
    wxPanel* image;
    wxBitmap cameraFrame;
    void clearPreview(){
        timer.Stop();token.clear();cameraFrame=wxNullBitmap;
        image->Refresh();info->SetLabel("Test camera to load a snapshot.");
        info->UnsetToolTip();
    }
    Tone *done,*error;
    wxTimer timer{this};
    std::vector<std::string> keys;
    wxString base=PlusAudio::root(),dir=plusMonitorDir();
    std::string token,actionPending;
    int attempts=0;
    Json config,edits=Json::object();
    int selected=-1;
    wxBoxSizer* page(const char* title,wxPanel*& p){
        p=new wxPanel(book);p->SetBackgroundColour(wxColour("#26262B"));
        auto* stack=new wxBoxSizer(wxVERTICAL);p->SetSizer(stack);
        book->AddPage(p,title);return stack;
    }
    void addUpdateSettings(AppConfig* cfg){
        struct Option {
            const char* key;
            ::CheckBox* box;
            wxStaticText* caption;
        };
        auto addRow=[this](const char* key,const wxString& title,const wxString& tip){
            auto* row=new wxBoxSizer(wxHORIZONTAL);
            auto* box=new ::CheckBox(workspace);
            auto* caption=label(workspace,title);
            box->SetName(key);
            box->SetToolTip(tip);
            caption->SetToolTip(tip);
            row->Add(box,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(6));
            row->Add(caption,1,wxALIGN_CENTER_VERTICAL);
            settings->Add(row,0,wxEXPAND|wxLEFT|wxRIGHT|wxTOP,FromDIP(8));
            return Option{key,box,caption};
        };
        const auto startup=addRow("plus_check_updates_at_startup",_L("Check for updates at startup"),
            _L("Check GitHub for the latest Orca PLUS release when the app starts."));
        const auto automatic=addRow("plus_auto_update",_L("Auto update"),
            _L("Install updates and restart Orca PLUS automatically. Turn this off to ask before installing."));

        // Suppress auto installation while startup checks are off, preserving the saved choice.
        auto refresh=[cfg,startup,automatic]{
            const bool enabled=cfg->get_bool(startup.key);
            startup.box->SetValue(enabled);
            automatic.box->SetValue(enabled && cfg->get_bool(automatic.key));
            automatic.box->Enable(enabled);
            automatic.caption->Enable(enabled);
        };
        refresh();
        for(const auto option:{startup,automatic}){
            auto save=[cfg,option,refresh]{
                cfg->set_bool(option.key,option.box->GetValue());
                refresh();
                cfg->save();
            };
            option.box->Bind(wxEVT_TOGGLEBUTTON,[save](wxCommandEvent& event){save();event.Skip();});
            option.caption->Bind(wxEVT_LEFT_UP,[option,save](wxMouseEvent&){
                if(!option.box->IsEnabled())return;
                option.box->SetValue(!option.box->GetValue());
                save();
            });
        }
    }
    void select(int i){
        book->ChangeSelection(i);
        for(int k=0;k<int(nav.size());++k){
            nav[k]->colors(wxColour(k==i?"#FFAA83":"#39393F"));
            nav[k]->SetForegroundColour(wxColour(k==i?"#211F23":"#EEEEF3"));nav[k]->Refresh();
        }
        if(i==0 && selected>=0)request("sources");
        book->InvalidateBestSize();InvalidateBestSize();
        Layout();
        if(auto* host=GetParent()){host->InvalidateBestSize();host->Layout();host->FitInside();}
    }
    Json original(){
        auto path=base+"tabs-settings.json";
        if(!wxFileExists(path))path=base+"settings.json";
        if(!wxFileExists(path))return Json::object();
        return load(path);
    }
    void cache(){
        if(selected<0)return;
        auto& item=edits[keys[selected]];
        auto& rule=item["Rule"];
        rule["Source"]=source->GetSelection()>0?source->GetStringSelection().ToStdString(wxConvUTF8):std::string{};
        rule["Sounds"]=Json::array({done->file.ToStdString(wxConvUTF8),error->file.ToStdString(wxConvUTF8)});
        rule["Muted"]=Json::array({!done->active->GetValue(),!error->active->GetValue()});
        item["Camera"]={{"Mode",camera->GetSelection()==1?3:0},{"Url",url->GetValue().Trim().Trim(false).ToStdString(wxConvUTF8)}};
    }
    void choose(int index){
        cache();selected=index;
        if(index<0)return;
        const auto key=keys[index];
        auto& item=edits[key];
        try{
            if(!item.is_object()){
                auto rule=config.value("Rules",Json::object()).value(key,Json::object());
                auto choice=config.value("Cameras",Json::object()).value(key,Json::object());
                item={{"Rule",rule},{"Camera",choice}};
            }
            auto& rule=item["Rule"];auto& cam=item["Camera"];
            auto sounds=rule.value("Sounds",config.value("Sounds",std::vector<std::string>{"",""}));
            auto mute=rule.value("Muted",std::vector<bool>{false,false});
            sounds.resize(2);mute.resize(2);
            done->set({!mute[0],text(sounds[0])});error->set({!mute[1],text(sounds[1])});
            source->Clear();source->Append("Automatic");
            auto saved=rule.value("Source",std::string{});
            if(!saved.empty())source->Append(text(saved));
            source->SetSelection(saved.empty()?0:1);
            camera->SetSelection(cam.value("Mode",0)==3?1:0);
            url->ChangeValue(text(cam.value("Url",std::string{})));url->Enable(camera->GetSelection()==1);
            clearPreview();printerStatus->SetLabel("Printer status pending");
            if(IsShownOnScreen())request("sources");
        }catch(...){selected=-1;feedback->SetLabel("Cannot read this preset. Saved settings are unchanged.");}
    }
    void store(){
        cache();auto target=original();
        if(selected<0||!target.is_object()){feedback->SetLabel("Could not read settings. No changes written.");return;}
        for(auto& it:edits.items()){
            auto& cam=it.value()["Camera"];
            if(cam["Mode"]==3){
                auto address=text(cam["Url"].get<std::string>());
                if(!address.Contains("://"))address="http://"+address;
                wxURI uri(address);
                if(!plusCameraURL(address)||uri.HasFragment()||address.Contains(" ")){
                    auto index=int(std::find(keys.begin(),keys.end(),it.key())-keys.begin());
                    preset->SetSelection(index);choose(index);feedback->SetLabel("Check the camera IP or URL. No credentials or fragments.");return;
                }
            }
        }
        try{
            for(auto& it:edits.items()){
                auto& rule=target["Rules"][it.key()];
                auto& cam=target["Cameras"][it.key()];
                if(cam==it.value()["Camera"]&&rule==it.value()["Rule"])continue;
                rule=it.value()["Rule"];cam=it.value()["Camera"];
            }
            if(plusWrite(base+"tabs-settings.json",target.dump())){
                config=target;feedback->SetLabel("Printer settings saved");return;
            }
        }catch(...){}
        feedback->SetLabel("Could not save printer settings.");
    }
    void localTest(bool failed){
        // A print test is local. It must work even when PlusMonitor has not
        // started, the selected printer is offline or the camera is unconfigured.
        const auto tone=(failed?error:done)->get();
        new PlusAlert(wxGetTopLevelParent(this),preset->GetStringSelection(),failed,true);
        if(tone.enabled)PlusAudio::play(tone.file);
        info->SetLabel(failed?"Test print error shown locally.":"Test print completion shown locally.");
    }
    void request(const std::string& action){
        if(selected<0)return;
        cache();
        auto data=edits[keys[selected]];
        data["Name"]=preset->GetStringSelection().ToStdString(wxConvUTF8);
        data["Action"]=action;data["Id"]=token=std::to_string(::GetTickCount64())+action;
        actionPending=action;
        if(action=="camera"){cameraFrame=wxNullBitmap;image->Refresh();info->UnsetToolTip();}
        if(!plusWrite(dir+"preview.json",data.dump())){
            timer.Stop();
            if(action=="done"||action=="error")localTest(action=="error");
            else info->SetLabel("Monitor unavailable.");
            return;
        }
        if(action!="sources")info->SetLabel(action=="camera"?"Waiting for camera...":"Testing notification...");
        attempts=0;timer.Start(250);
    }
    void poll(){
        if(++attempts>85){timer.Stop();info->SetLabel("Monitor timed out. Check Device and retry.");return;}
        try{
            // The monitor normally claims a request within 300 ms. Take back
            // only our own pending test if it has stopped servicing the queue.
            if(attempts>=6 && (actionPending=="done"||actionPending=="error")){
                auto pending=load(dir+"preview.json");
                if(pending.is_object()&&pending.value("Id",std::string{})==token&&wxRemoveFile(dir+"preview.json")){
                    timer.Stop();localTest(actionPending=="error");return;
                }
            }
            auto reply=load(dir+"result.json");
            if(!reply.is_object()||reply.value("id",std::string{})!=token)return;
            timer.Stop();
            if(reply.contains("sources")){
                auto old=source->GetSelection()>0?source->GetStringSelection():wxString();
                source->Clear();source->Append("Automatic");
                for(auto& value:reply["sources"]){
                    auto s=text(value.get<std::string>());if(!s.StartsWith("Automatic"))source->Append(s);
                }
                if(!old.empty()&&source->FindString(old)==wxNOT_FOUND)source->Append(old);
                source->SetSelection(old.empty()?0:source->FindString(old));
                const auto status=text(reply.value("status",std::string{}));
                printerStatus->SetLabel("Printer status  /  "+status);
                printerStatus->SetToolTip(status);
                return;
            }
            if(reply.value("photo",false)){
                wxLogNull silence;
                wxImage shot(dir+"preview.jpg",wxBITMAP_TYPE_JPEG);
                if(!shot.IsOk()){info->SetLabel("Cannot read camera frame. Retry Test camera.");return;}
                const auto size=image->GetClientSize();
                double scale=std::min(double(size.x)/shot.GetWidth(),double(size.y)/shot.GetHeight());
                cameraFrame=wxBitmap(shot.Scale(std::max(1,int(shot.GetWidth()*scale)),std::max(1,int(shot.GetHeight()*scale)),wxIMAGE_QUALITY_HIGH));
                image->Refresh();
            }
            auto status=text(reply.value("status",std::string{}));
            info->SetLabel(status);info->Wrap(std::max(FromDIP(100),info->GetClientSize().x));info->SetToolTip(status);
        }catch(...){timer.Stop();info->SetLabel("Could not read the monitor response.");}
    }
public:
    wxPanel* workspace;
    wxPanel* themePage=nullptr;
    wxBoxSizer* themeSettings=nullptr;
    void showTheme(){select(book->FindPage(themePage));}
    wxBoxSizer* settings;
    Panel(wxWindow* parent,AppConfig* cfg):wxPanel(parent){
        auto* all=new wxBoxSizer(wxVERTICAL);SetSizer(all);
        auto* bar=new wxBoxSizer(wxHORIZONTAL);all->Add(bar,0,wxEXPAND|wxBOTTOM,FromDIP(8));
        book=new SettingsBook(this);all->Add(book,0,wxEXPAND);
        for(auto caption:{"Printer & camera","Workspace","Library","Theme Editor"}){
            auto* b=button(this,caption,108);int index=int(nav.size());nav.push_back(b);
            b->Bind(wxEVT_BUTTON,[this,index](wxCommandEvent&){select(index);});
            bar->Add(b,1,wxEXPAND|wxRIGHT,FromDIP(3));
        }
        wxPanel* p;
        auto pad=FromDIP(8);
        auto* stack=page("Printer",p);
        auto choice=[&](const char* caption){
            auto* line=new wxBoxSizer(wxHORIZONTAL);
            auto* title=label(p,caption,true);title->SetMinSize(FromDIP(wxSize(141,22)));line->Add(title,0,wxALIGN_CENTER_VERTICAL);
            auto* box=new wxChoice(p,wxID_ANY,wxDefaultPosition,FromDIP(wxSize(160,28)));
            box->SetMinSize(FromDIP(wxSize(130,28)));line->Add(box,1,wxALIGN_CENTER_VERTICAL);
            stack->Add(line,0,wxEXPAND|wxALL,pad);return box;
        };
        preset=choice("Printer preset");source=choice("Status source");camera=choice("Camera");
        camera->Append("Automatic");camera->Append("Custom IP / URL");
        auto* address=new wxBoxSizer(wxHORIZONTAL);
        url=new wxTextCtrl(p,wxID_ANY);url->SetHint("Camera IP or HTTP(S) URL");
        address->Add(url,1,wxEXPAND|wxRIGHT,pad);
        auto* test=button(p,"Test camera",110);address->Add(test);
        test->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){request("camera");});
        stack->Add(address,0,wxEXPAND|wxALL,pad);
        auto* shot=new wxBoxSizer(wxHORIZONTAL);
        image=new wxPanel(p,wxID_ANY,wxDefaultPosition,FromDIP(wxSize(192,108)));
        image->SetMinSize(FromDIP(wxSize(192,108)));image->SetBackgroundStyle(wxBG_STYLE_PAINT);
        image->Bind(wxEVT_PAINT,[this](wxPaintEvent&){
            wxAutoBufferedPaintDC dc(image);dc.SetBackground(*wxBLACK_BRUSH);dc.Clear();
            if(cameraFrame.IsOk()){
                auto size=image->GetClientSize();
                dc.DrawBitmap(cameraFrame,(size.x-cameraFrame.GetWidth())/2,(size.y-cameraFrame.GetHeight())/2);
            }
        });
        auto* description=new wxBoxSizer(wxVERTICAL);
        printerStatus=label(p,"Printer status pending",true);
        description->Add(printerStatus,0,wxEXPAND|wxBOTTOM,FromDIP(4));
        info=new wxStaticText(p,wxID_ANY,"",wxDefaultPosition,wxDefaultSize,wxST_NO_AUTORESIZE);
        info->SetForegroundColour(wxColour("#D4D4D9"));info->SetMinSize(FromDIP(wxSize(140,64)));
        description->Add(info,0,wxEXPAND);
        shot->Add(image,0,wxRIGHT,pad);shot->Add(description,1,wxALIGN_CENTER_VERTICAL);
        stack->Add(shot,0,wxEXPAND|wxLEFT|wxRIGHT,pad);
        done=new Tone(p,"Print complete");error=new Tone(p,"Print error");
        for(auto* row:{done,error}){
            stack->Add(row,0,wxEXPAND|wxALL,pad);
            row->changed=[this]{store();};
        }
        auto* actions=new wxBoxSizer(wxHORIZONTAL);
        for(auto action:{"done","error","save"}){
            std::string cmd=action;auto* b=button(p,cmd=="done"?"Test success":cmd=="error"?"Test error":"Save printer",110);
            if(cmd=="save")b->colors(wxColour("#FFAA83"));
            b->Bind(wxEVT_BUTTON,[this,cmd](wxCommandEvent&){if(cmd=="save")store();else request(cmd);});
            actions->Add(b,1,wxRIGHT,FromDIP(4));
        }
        stack->Add(actions,0,wxEXPAND|wxALL,pad);
        feedback=label(p,"Save printer applies connection and camera changes.");
        stack->Add(feedback,0,wxEXPAND|wxALL,pad);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){poll();},timer.GetId());
        config=original();
        if(wxGetApp().preset_bundle){
            auto& printers=wxGetApp().preset_bundle->printers;
            auto addPreset=[this](const auto& pr){
                preset->Append(text(pr.name));keys.push_back(std::string(pr.is_system?"system:":"user:")+pr.name);
            };
            if(!printers.get_presets().empty()){
                const auto& active=printers.get_selected_preset();addPreset(active);
                for(auto& pr:printers.get_presets())if(pr.name!=active.name&&pr.is_visible&&!pr.is_default&&!pr.is_project_embedded)addPreset(pr);
            }
        }
        if(!keys.empty()&&config.is_object()){
            preset->SetSelection(0);choose(0);
        }else{feedback->SetLabel("No presets or unreadable settings. Existing data kept.");p->Disable();}
        preset->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){choose(preset->GetSelection());});
        camera->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){clearPreview();url->Enable(camera->GetSelection()==1);feedback->SetLabel("Camera changed. Click Save printer to apply.");});
        url->Bind(wxEVT_TEXT,[this](wxCommandEvent& e){clearPreview();e.Skip();});
        source->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){clearPreview();feedback->SetLabel("Status source changed. Click Save printer to apply.");});
        settings=page("Workspace",workspace);
        addUpdateSettings(cfg);
        auto* cube=new ::CheckBox(workspace);
        cube->SetName("Load cube on start");
        cube->SetValue(cfg->get("toolbar","load_cube")=="1");
        cube->SetToolTip("Start with a centered 50 x 50 x 50 mm cube on an empty plate.");
        cube->Bind(wxEVT_TOGGLEBUTTON,[cfg,cube](wxCommandEvent& e){e.Skip();cfg->set("toolbar","load_cube",cube->GetValue()?"1":"0");});
        auto* cubeRow=new wxBoxSizer(wxHORIZONTAL);
        cubeRow->Add(cube,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(6));
        auto* cubeTitle=label(workspace,"Load cube on start");
        cubeTitle->Bind(wxEVT_LEFT_UP,[cube,cfg](wxMouseEvent&){cube->SetValue(!cube->GetValue());cfg->set("toolbar","load_cube",cube->GetValue()?"1":"0");});
        cubeRow->Add(cubeTitle,1,wxALIGN_CENTER_VERTICAL);
        settings->Add(cubeRow,0,wxEXPAND|wxALL,pad);
        auto* wheelRow=new wxBoxSizer(wxHORIZONTAL);
        auto* wheel=new wxSlider(workspace,wxID_ANY,int(ImGui::PlusWheelStep*10+.5f),1,50);
        auto* wheelValue=label(workspace,wxString::Format("%.1f",ImGui::PlusWheelStep));
        auto* wheelLabel=label(workspace,"Slider wheel step");
    const wxString wheelHelp="Hover a numeric tool slider and turn the mouse wheel. Each notch changes the value by this amount in the slider's units. Whole-number sliders move by 1.";
    wheelLabel->SetToolTip(wheelHelp);wheel->SetToolTip(wheelHelp);wheelValue->SetToolTip(wheelHelp);
    wheelRow->Add(wheelLabel,0,wxALIGN_CENTER_VERTICAL);
        wheelRow->Add(wheel,1,wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT,pad);wheelRow->Add(wheelValue,0,wxALIGN_CENTER_VERTICAL);
        settings->Add(wheelRow,0,wxEXPAND|wxALL,pad);
        wheel->Bind(wxEVT_SLIDER,[wheel,wheelValue,cfg](wxCommandEvent&){
            ImGui::PlusWheelStep=.1f*wheel->GetValue();
            wheelValue->SetLabel(wxString::Format("%.1f",ImGui::PlusWheelStep));
            cfg->set("toolbar","wheel_step",std::to_string(wheel->GetValue()));
        });
        auto* moveRow=new wxBoxSizer(wxHORIZONTAL);
        const auto savedStep=cfg->get("toolbar","arrow_step");
        const int initial=std::clamp(savedStep.empty()?10:std::atoi(savedStep.c_str()),1,200);
        auto* moveStep=new wxSlider(workspace,wxID_ANY,initial,1,200);
        auto* moveValue=label(workspace,wxString::Format("%.1f mm",initial*.1));
        auto* moveLabel=label(workspace,"Arrow key step");
        for(auto* item:std::initializer_list<wxWindow*>{moveStep,moveLabel,moveValue})
            item->SetToolTip("Move selected objects on the plate with the arrow keys. Hold Shift for ten times the step.");
        moveRow->Add(moveLabel,0,wxALIGN_CENTER_VERTICAL);
        moveRow->Add(moveStep,1,wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT,pad);
        moveRow->Add(moveValue,0,wxALIGN_CENTER_VERTICAL);
        settings->Add(moveRow,0,wxEXPAND|wxALL,pad);
        moveStep->Bind(wxEVT_SLIDER,[moveStep,moveValue,cfg](wxCommandEvent&){
            moveValue->SetLabel(wxString::Format("%.1f mm",.1*moveStep->GetValue()));
            cfg->set("toolbar","arrow_step",std::to_string(moveStep->GetValue()));
        });
        auto* snapRow=new wxBoxSizer(wxHORIZONTAL);
        const auto savedAngle=cfg->get("toolbar","rotation_snap");
        const int angle=savedAngle.empty()?45:std::clamp(std::atoi(savedAngle.c_str()),0,180);
        auto* snapLabel=label(workspace,"Rotation snap (deg)");
        auto* snapSlider=new wxSlider(workspace,wxID_ANY,angle,0,180);
        auto* snapInput=new wxSpinCtrl(workspace,wxID_ANY,wxEmptyString,wxDefaultPosition,
            wxSize(workspace->FromDIP(80),-1),wxSP_ARROW_KEYS,0,180,angle);
        for(auto* item:std::initializer_list<wxWindow*>{snapLabel,snapSlider,snapInput})
            item->SetToolTip("Combined Transform gizmo. Enter degrees per step or set 0 for free rotation. Hold Shift to rotate freely.");
        snapRow->Add(snapLabel,0,wxALIGN_CENTER_VERTICAL);
        snapRow->Add(snapSlider,1,wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT,pad);
        snapRow->Add(snapInput,0,wxALIGN_CENTER_VERTICAL);
        settings->Add(snapRow,0,wxEXPAND|wxALL,pad);
        snapSlider->Bind(wxEVT_SLIDER,[snapSlider,snapInput,cfg](wxCommandEvent&){
            snapInput->SetValue(snapSlider->GetValue());
            cfg->set("toolbar","rotation_snap",std::to_string(snapSlider->GetValue()));
        });
        auto saveAngle=[snapSlider,snapInput,cfg](wxCommandEvent& event){
            int value=snapInput->GetValue();
            snapSlider->SetValue(value);
            cfg->set("toolbar","rotation_snap",std::to_string(value));
            event.Skip();
        };
        snapInput->Bind(wxEVT_TEXT,saveAngle);
        snapInput->Bind(wxEVT_SPINCTRL,saveAngle);
        p=workspace;stack=settings;
        stack->Add(label(p,"Notification sounds",true),0,wxEXPAND|wxALL,pad);
        stack->Add(label(p,"WAV or MP3  /  Changes save automatically. Routine messages stay silent."),0,wxEXPAND|wxLEFT|wxRIGHT,pad);
        auto add=[&](const char* key,const char* title){
            auto* row=new Tone(p,title);row->set(PlusAudio::read(cfg,key));
            row->changed=[row,key,cfg]{
                if(!PlusAudio::save(key,row->get())){
                    row->set(PlusAudio::read(cfg,key));plusNotice("Could not save this sound.","Orca PLUS",wxOK,row);
                }
            };
            stack->Add(row,0,wxEXPAND|wxALL,pad);
        };
        add("save","Save changes prompt");
        add("permission","Plugin permission requests");
        add("plugin","Plugin notifications");
        add("chat","Ask Orca replies");
        auto* mute=button(p,"Mute all four sounds");
        mute->Bind(wxEVT_BUTTON,[p](wxCommandEvent&){
            for(auto* child:p->GetChildren())if(auto* tone=dynamic_cast<Tone*>(child)){
                tone->active->SetValue(false);tone->changed();
            }
        });
        stack->Add(mute,0,wxEXPAND|wxALL,pad);
        stack->Add(label(p,"Set print completion and error sounds under Printer & camera."),0,wxEXPAND|wxLEFT|wxBOTTOM,pad);
        wxPanel* library;
        auto* list=page("Library",library);
        
        list->Add(label(library,"Library folders",true),0,wxEXPAND|wxALL,pad);
        auto folder=[&](const char* title,const char* key){
            auto* row=new wxBoxSizer(wxHORIZONTAL);
            auto* pick=button(library,title,218);
            auto path=wxString::FromUTF8(cfg->get("toolbar",key));
            auto* current=label(library,path.empty()?wxString("No folder selected"):path);
            current->SetToolTip(path);
            row->Add(pick,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,pad);
            row->Add(current,1,wxALIGN_CENTER_VERTICAL);
            list->Add(row,0,wxEXPAND|wxALL,pad);
            pick->Bind(wxEVT_BUTTON,[library,current,cfg,key,title](wxCommandEvent&){
                wxDirDialog dlg(library,title,wxString::FromUTF8(cfg->get("toolbar",key)),wxDD_DIR_MUST_EXIST);
                if(dlg.ShowModal()!=wxID_OK)return;
                current->SetLabel(dlg.GetPath());current->SetToolTip(dlg.GetPath());
                cfg->set("toolbar",key,dlg.GetPath().ToStdString(wxConvUTF8));cfg->save();
            });
        };
        folder("Choose STL / OBJ / 3MF folder","plus_library");
        folder("Choose SVG folder","svg_library");
        folder("Choose Heightmap / Image folder","height_library");
        list->Add(label(library,"Includes subfolders. Choose copies new files into these folders."),0,wxEXPAND|wxALL,pad);
        list->Add(label(library,"Thumbnail grid",true),0,wxEXPAND|wxALL,pad);
        auto slider=[&](const char* title,const char* key,int initial,int low,int high){
            long n;
            if(wxString::FromUTF8(cfg->get("toolbar",key)).ToLong(&n)&&n>=low&&n<=high)initial=int(n);
            auto* row=new wxBoxSizer(wxHORIZONTAL);
            auto* bar=new wxSlider(library,wxID_ANY,initial,low,high);
        bar->SetToolTip(wxString(key)=="library_size"?"Changes the thumbnail size in pixels. The Library fits the grid to the available screen space.":wxString(key)=="library_columns"?"Maximum thumbnails per row.":"Number of rows visible before scrolling.");
            auto* value=label(library,wxString::Format("%d",initial));
            row->Add(label(library,title),0,wxALIGN_CENTER_VERTICAL);
            row->Add(bar,1,wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT,pad);
            row->Add(value,0,wxALIGN_CENTER_VERTICAL);
            list->Add(row,0,wxEXPAND|wxALL,pad);
            bar->Bind(wxEVT_SLIDER,[cfg,key,value,bar](wxCommandEvent&){
                int v=bar->GetValue();value->SetLabel(wxString::Format("%d",v));
                cfg->set("toolbar",key,std::to_string(v));cfg->save();
            });
        };
        slider("Thumbnail size","library_size",88,48,160);
        slider("Columns","library_columns",4,2,8);
        slider("Rows","library_rows",4,2,8);
        themeSettings=page("Theme Editor",themePage);
        SetName("PlusPreferencesPanel");
        select(1);
    }
};
}
}
