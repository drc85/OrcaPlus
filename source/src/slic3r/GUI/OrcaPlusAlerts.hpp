#pragma once
#include "slic3r/Utils/Http.hpp"
#include <wx/sound.h>
#include <wx/frame.h>
#include <wx/statbmp.h>
#include <wx/display.h>
#include <wx/uri.h>
#include <wx/mstream.h>
#include <wx/timer.h>
namespace Slic3r::GUI {
inline wxString plusOption(const char* key) {
    return wxString::FromUTF8(wxGetApp().app_config->get("orca_plus",key));
}
inline void setPlusOption(const char* key,const wxString& value) {
    wxGetApp().app_config->set("orca_plus",key,value.ToStdString(wxConvUTF8));
}
inline bool plusCameraURL(const wxString& url){
    wxURI uri(url);
    return (uri.GetScheme()=="http" || uri.GetScheme()=="https") && !uri.GetServer().empty() && uri.GetUserInfo().empty();
}
class PlusAlert final : public wxFrame {
    wxTimer timer{this};
    std::shared_ptr<int> life=std::make_shared<int>(0);
public:
    PlusAlert(wxWindow* owner,wxString name,bool error,bool test=false,wxString reason={})
       :wxFrame(owner,wxID_ANY,"Orca PLUS",wxDefaultPosition,wxDefaultSize,wxFRAME_NO_TASKBAR|wxSTAY_ON_TOP|wxBORDER_NONE) {
        auto* stack=new wxBoxSizer(wxVERTICAL);
        SetBackgroundColour(wxColour("#29292F"));
        auto* title=new wxStaticText(this,wxID_ANY,(test?wxString("Test - "):wxString())+(error?(reason.StartsWith("Print cancelled")?"Print cancelled":"Print error"):"Print complete"));
        title->SetFont(GetFont().Bold());title->SetForegroundColour(wxColour(error?"#FF7896":"#FFA371"));
        stack->Add(title,0,wxALL,FromDIP(12));
        if(!reason.empty())name+="\n"+reason;
        auto* label=new wxStaticText(this,wxID_ANY,name,wxDefaultPosition,wxSize(FromDIP(258),-1),wxST_ELLIPSIZE_END);
        if(!reason.empty())label->Wrap(FromDIP(258));
        label->SetForegroundColour(*wxWHITE);stack->Add(label,0,wxLEFT|wxRIGHT|wxBOTTOM,FromDIP(12));
        SetSizer(stack);
        auto position=[this]{
            Fit();
            auto rect=wxDisplay(0u).GetClientArea();
            Move(rect.GetRight()-GetSize().x-FromDIP(18),rect.GetBottom()-GetSize().y-FromDIP(18));
        };
        position();
        for(wxWindow* w:{static_cast<wxWindow*>(this),static_cast<wxWindow*>(title),static_cast<wxWindow*>(label)})
            w->Bind(wxEVT_LEFT_UP,[this](wxMouseEvent&){Destroy();});
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){Destroy();},timer.GetId());
        timer.StartOnce(8500);ShowWithoutActivating();
        // Preferences plays the selected test tone. Never request an unrelated
        // global camera snapshot for a local preview.
        if(test)return;
        if(plusOption("sound")=="1"){
            auto wav=plusOption(error?"error_wav":"finish_wav");
            if(wav.empty() || !wxFileExists(wav) || !wxSound::Play(wav,wxSOUND_ASYNC))wxBell();
        }
        auto url=plusOption("snapshot_url");
        if(plusOption("snapshot")!="1" || !plusCameraURL(url))return;
        auto weak=std::weak_ptr<int>(life);
        Slic3r::Http::get(url.ToStdString(wxConvUTF8)).size_limit(4*1024*1024).on_complete(
          [this,weak,position](std::string bytes,unsigned code){
            if(code!=200 || weak.expired() || !wxTheApp)return;
            wxTheApp->CallAfter([this,weak,position,bytes=std::move(bytes)]{
                if(weak.expired() || IsBeingDeleted())return;
                wxMemoryInputStream input(bytes.data(),bytes.size());
                wxImage image;
                if(!image.LoadFile(input,wxBITMAP_TYPE_ANY) || !image.IsOk())return;
                double ratio=std::min(double(FromDIP(258))/image.GetWidth(),double(FromDIP(180))/image.GetHeight());
                image.Rescale(std::max(1,int(image.GetWidth()*ratio)),std::max(1,int(image.GetHeight()*ratio)),wxIMAGE_QUALITY_HIGH);
                auto* shot=new wxStaticBitmap(this,wxID_ANY,wxBitmap(image));
                shot->Bind(wxEVT_LEFT_UP,[this](wxMouseEvent&){Destroy();});
                GetSizer()->Add(shot,0,wxALIGN_CENTER_HORIZONTAL|wxBOTTOM,FromDIP(12));position();Layout();
            });
          }).perform();
    }
};
}
