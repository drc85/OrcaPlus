#include "PlusNotice.hpp"
#include "Widgets/Button.hpp"
#pragma once
#include "slic3r/plugin/PluginManager.hpp"
#include "PluginsDialog.hpp"
#include "PlusPluginOrder.hpp"
#include "OrcaPlusTheme.hpp"
#include "OrcaPlusFlyout.hpp"
#include <wx/timer.h>
#include <wx/weakref.h>
#include <wx/sizer.h>
#include <wx/dialog.h>
#include <algorithm>
#include <functional>
#include <map>
#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <wx/scrolwin.h>
#include <wx/checkbox.h>
#include <wx/textctrl.h>
#include <wx/stattext.h>
#include <wx/button.h>

namespace Slic3r::GUI::PlusExtensions {
using Json=nlohmann::json;
struct Entry {
    PluginCapabilityId id;
    wxString label,icon;
    Json form;
};
inline std::vector<Entry> tools;
inline std::array<std::vector<Entry>,3> tabs;
inline unsigned revision=0;
inline wxString text(const Json& item,const char* key,const char* fallback){
    auto value=item.value(key,std::string(fallback));
    return wxString::FromUTF8(value).Left(64);
}
// Only capabilities already enabled by the normal loader can contribute UI.
// Read native, cached config. No Python calls or file scans in paint handlers.
inline bool refresh(){
    static ULONGLONG next=0;
    auto now=GetTickCount64();if(now<next)return false;next=now+1500;
    auto& manager=PluginManager::instance();
    std::vector<Entry> buttons;
    std::array<std::vector<Entry>,3> pages;
    std::array<wxColour,PlusTheme::count> colors;
    std::string signature;
    for(const auto& cap:manager.get_plugin_capabilities("",PluginCapabilityType::Unknown,true)){
        const auto id=cap->identity();
        auto saved=manager.get_config().get_config(id);
        if(!saved||!saved->config.contains("orca_plus"))continue;
        try{
            const auto& spec=saved->config.at("orca_plus");
            if(spec.value("version",0)!=1)continue;
            signature+=id.plugin_key+"|"+id.name+"|"+std::to_string(int(id.type))+"|"+spec.dump()+"\n";
            if(id.type==PluginCapabilityType::Script&&spec.contains("tool")){
                auto& tool=spec.at("tool");
                if(tool.is_object()){
                    buttons.push_back({id,text(tool,"label",id.name.c_str()),text(tool,"icon","+"),tool});
                }
            }
            if(spec.contains("settings"))for(auto& page:spec.at("settings")){
                std::string where=page.value("target","");
                int k=where=="printer"?0:where=="filament"?1:where=="process"?2:-1;
                if(k>=0)pages[k].push_back({id,text(page,"tab",id.name.c_str()),"",page});
            }
            if(spec.contains("theme")){
                const auto& theme=spec.at("theme");
                for(int i=0;i<PlusTheme::count;++i)if(theme.contains(PlusTheme::keys[i])){
                    auto hex=theme.at(PlusTheme::keys[i]).get<std::string>();
                    if(hex.size()==7&&hex.front()=='#'&&hex.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos)
                        colors[i]=wxColour(wxString::FromUTF8(hex));
                }
            }
        }catch(const std::exception&){continue;}
    }
    static std::string previous="initial";
    if(previous==signature)return false;
    previous=std::move(signature);
    for(int i=0;i<PlusTheme::count;++i)PlusTheme::pluginColors[i]=colors[i];
    ++PlusTheme::generation;++revision;
    tools=std::move(buttons);tabs=std::move(pages);
    PlusPluginOrder::catalog.clear();
    for(auto& entry:tools){
        std::string id=
            std::to_string(entry.id.plugin_key.size())+"/"+entry.id.plugin_key+"/"+entry.id.name;
        PlusPluginOrder::catalog.push_back({"plus_plugin/"+id,entry.label});
    }
    return true;
}
inline void complete(const ScriptCompletion& result){
    if(result.cancelled)return;
    if(!result.error.empty()||result.result.status==PluginResult::FatalError||result.result.status==PluginResult::RecoverableError)
        plusNotice(wxString::FromUTF8(result.error.empty()?result.result.message:result.error),"Plugin",wxOK|wxICON_WARNING);
}
using Readers = std::map<PluginCapabilityId,std::map<std::string,std::function<Json()>>>;

// Tool flyouts and settings tabs use the same schema and native controls.
inline wxScrolledWindow* makePage(wxWindow* parent, Entry& entry, Readers& readers)
{
    auto saved = PluginManager::instance().get_config().get_config(entry.id);
    if (!saved) return nullptr;
    auto& config = saved->config;
    auto* pane = new wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
    auto px = [pane](int n) { return pane->FromDIP(n); };
    pane->SetBackgroundColour(PlusTheme::color(0));pane->SetScrollRate(0,px(12));
    auto* col=new wxBoxSizer(wxVERTICAL);
    auto& target=readers[entry.id];
    pane->SetSizer(col);
    auto label=[&](wxString s){
        auto* t=new wxStaticText(pane,wxID_ANY,s,wxDefaultPosition,wxDefaultSize,wxST_ELLIPSIZE_END);t->SetForegroundColour(*wxWHITE);return t;
    };
    for(auto& group:entry.form["categories"]){
        auto* name=label(text(group,"title","Settings"));
        name->SetFont(name->GetFont().Bold());name->SetForegroundColour(PlusTheme::color(3));
        col->Add(name,0,wxALL,px(8));
        for(auto& field:group.at("fields")){
            auto key=field.at("key").get<std::string>();
            if(key=="orca_plus"||!config.contains(key))continue;
            const auto& value=config.at(key);
            auto* row=new wxBoxSizer(wxHORIZONTAL);
            row->Add(label(text(field,"label",key.c_str())),1,wxALIGN_CENTER_VERTICAL);
            wxWindow* control=nullptr;
            if(value.is_boolean()){
                auto* box=new wxCheckBox(pane,wxID_ANY,"");
                box->SetValue(value.get<bool>());control=box;target[key]=[box]{return Json(box->GetValue());};
            }else if(value.is_number()){
                const bool integral=value.is_number_integer();
                double lo=field.value("min",-100000.),hi=field.value("max",100000.);
                double step=field.value("step",integral?1.:.1);
                if(hi<lo||step<=0)throw std::runtime_error("Invalid control range");
                auto* spin=new wxSpinCtrlDouble(pane,wxID_ANY,"",wxDefaultPosition,wxSize(px(115),-1),
                        wxSP_ARROW_KEYS,lo,hi,value.get<double>(),step);
                spin->SetDigits(integral?0:3);control=spin;
                target[key]=[spin,integral]{return integral?Json(std::llround(spin->GetValue())):Json(spin->GetValue());};
            }else if(value.is_string()){
                auto* input=new wxTextCtrl(pane,wxID_ANY,wxString::FromUTF8(value.get<std::string>()),wxDefaultPosition,wxSize(px(115),-1));
                control=input;target[key]=[input]{return Json(input->GetValue().ToStdString(wxConvUTF8));};
            }
            if(control)row->Add(control,0,wxALIGN_CENTER_VERTICAL);
            col->Add(row,0,wxEXPAND|wxALL,px(6));
        }
    }
    pane->FitInside();
    return pane;
}

inline wxSizer* actions(wxWindow* parent, const wxString& confirm, std::function<void(int)> finish)
{
    auto* footer = new wxBoxSizer(wxHORIZONTAL);
    footer->AddStretchSpacer();
    for (auto id : {wxID_OK, wxID_CANCEL}) {
        auto* button = new Button(parent, id == wxID_OK ? confirm : _L("Cancel"), "", 0, 0, id);
        button->SetStyle(id == wxID_OK ? ButtonStyle::Confirm : ButtonStyle::Regular, ButtonType::Choice);
        if (id == wxID_OK) { button->SetCornerRadius(parent->FromDIP(8)); button->SetBorderWidth(0); }
        button->Bind(wxEVT_BUTTON, [finish,id](wxCommandEvent&) { finish(id); });
        footer->Add(button, 0, wxALL, parent->FromDIP(5));
    }
    return footer;
}

inline bool saveFields(const Readers& readers, const wxString& title, wxWindow* parent)
{
    auto& manager = PluginManager::instance();
    for (const auto& item : readers) {
        auto saved = manager.get_config().get_config(item.first);
        if (!saved || !manager.get_plugin_capability(item.first, true)) return false;
        for (const auto& kv : item.second) saved->config[kv.first] = kv.second();
        auto result = PluginConfig::save_config_response(item.first, saved->config);
        if (!result.value("ok",false)) {
            plusNotice(wxString::FromUTF8(result.value("error","Failed to save plugin settings.")), title, wxOK, parent);
            return false;
        }
    }
    return true;
}

inline void edit(wxWindow* parent, std::vector<Entry> entries, wxString title)
{
    if (entries.empty()) return;
    wxDialog dialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    dialog.SetBackgroundColour(PlusTheme::color(0));
    dialog.SetForegroundColour(*wxWHITE);
    auto* layout = new wxBoxSizer(wxVERTICAL);
    auto* book = new wxNotebook(&dialog, wxID_ANY, wxDefaultPosition, dialog.FromDIP(wxSize(345,350)));
    layout->Add(book, 1, wxALL | wxEXPAND, dialog.FromDIP(7));
    Readers readers;
    try {
        for (auto& entry : entries)
            if (auto* page = makePage(book, entry, readers)) book->AddPage(page, entry.label);
    } catch (const std::exception&) {
        delete layout;
        plusNotice("Check the plugin's orca_plus settings schema.", title, wxOK, parent);
        return;
    }
    layout->Add(actions(&dialog, _L("Save"), [&dialog](int id) { dialog.EndModal(id); }), 0, wxEXPAND);
    dialog.SetSizerAndFit(layout);
    if (book->GetPageCount() && dialog.ShowModal() == wxID_OK) saveFields(readers, title, parent);
}

class ToolPanel final : public PlusFlyout {
    wxWeakRef<wxWindow> canvas;
    wxPanel* body;
    Readers readers;
    wxTimer slide{this};
    ULONGLONG started = 0;

    // The canvas remains interactive. Close with Cancel, Esc, the same tool,
    // a different tool or a change of workspace.
    bool autoHide() const override { return true; }
    void onDismiss() override { slide.Stop(); }

    void animate()
    {
        const double t = std::min(1., double(GetTickCount64() - started) / 160.);
        const auto size = GetClientSize();
        const int offset = int(size.x * (1. - t) * (1. - t));
        // Slide the contents inside a clipped frame. Never move a popup
        // through a second monitor or show its shadow at full width first.
        body->Move(-offset, 0);
        if (offset == 0) {
            slide.Stop();
            deferShade = false;
            restoreShape();
            return;
        }
        auto mask = ::CreateRoundRectRgn(0, 0, size.x - offset + 1, size.y + 1, d(12), d(12));
        if (mask && !::SetWindowRgn((HWND)GetHandle(), mask, TRUE)) ::DeleteObject(mask);
    }

    void finish(int command)
    {
        if (closing || !IsShown()) return;
        if (command != wxID_OK) { dismiss(); return; }
        if (!saveFields(readers, GetTitle(), this)) return;
        const auto capability = id;
        dismiss();
        auto job = PluginManager::instance().launch_script_capability(capability.plugin_key, capability.name, complete);
        if (!job.launched_async) complete(job.outcome);
    }

public:
    const PluginCapabilityId id;

    ToolPanel(wxWindow* view, const Entry& entry)
        : PlusFlyout(view, entry.label), canvas(view), body(new wxPanel(this)), id(entry.id)
    {
        disablePin();
        body->SetBackgroundColour(PlusTheme::color(0));
        body->SetForegroundColour(*wxWHITE);
    }

    bool open(Entry& entry)
    {
        auto* page = makePage(body, entry, readers);
        if (!page) return false;
        auto* layout = new wxBoxSizer(wxVERTICAL);
        auto* title = new wxStaticText(body, wxID_ANY, entry.label.Upper(), wxDefaultPosition, wxDefaultSize,
                                       wxST_ELLIPSIZE_END | wxALIGN_CENTER_VERTICAL);
        title->SetFont(plusBodyFont().Bold());
        title->SetForegroundColour(*wxWHITE);
        title->SetBackgroundColour(wxColour(plusSectionBarColor));
        title->SetMinSize(wxSize(-1, d(28)));
        layout->Add(title, 0, wxEXPAND | wxALL, d(6));
        layout->Add(page, 1, wxEXPAND | wxLEFT | wxRIGHT, d(5));
        layout->Add(actions(body, _L("Make"), [this](int choice) { finish(choice); }), 0, wxEXPAND | wxALL, d(3));
        body->SetSizer(layout);
        deferShade = true;
        resize();
        started = GetTickCount64();
        animate();
        attach(canvas.get(), canvas->ClientToScreen(wxPoint(0, d(24))));
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) { if (!closing) animate(); }, slide.GetId());
        slide.Start(15);
        return true;
    }

    void resize()
    {
        if (!canvas || canvas->IsBeingDeleted() || !canvas->IsShownOnScreen()) { dismiss(); return; }
        const auto area = canvas->GetClientSize();
        const wxSize size(std::min(d(350), std::max(1, area.x)), std::min(d(650), std::max(1, area.y - d(36))));
        if (size != GetClientSize()) {
            SetClientSize(size);
            body->SetSize(size);
            body->Layout();
        }
        if (IsShown()) follow();
    }
};
}
