#pragma once
#include <dwmapi.h>
#include "PlusU1Preview.hpp"
#pragma comment(lib,"dwmapi.lib")
#include <wx/dcmemory.h>
#include <wx/dcclient.h>

namespace Slic3r::GUI {
// Transient previews never take keyboard focus or persist captured content.
class PlusPreview final : public wxFrame {
    PlusShadow fx{this};
    wxTimer refresh{this};
    HTHUMBNAIL thumb=nullptr;
    wxBitmap image;
    bool cached=false,waiting=false;
    wxString label;
    std::shared_ptr<int> life=std::make_shared<int>(0);
    void clearSource(){
        if(thumb){DwmUnregisterThumbnail(thumb);thumb=nullptr;}
    }
public:
    std::function<wxString()> timeLabel;
    PlusPreview(wxWindow* parent,wxPoint pos,const wxString& title,HWND source,wxBitmap fallback,const wxString& camera,HWND printer=nullptr,int join=0,std::vector<HWND> cameras={})
        :wxFrame(parent,wxID_ANY,"",wxDefaultPosition,wxDefaultSize,wxFRAME_NO_TASKBAR|wxFRAME_TOOL_WINDOW|wxBORDER_NONE),
         image(fallback),label(title){
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        const int width=printer && join>0?join:FromDIP(236);
        SetClientSize(wxSize(width,FromDIP(26)+int(width*132./236+.5)));
        auto sz=GetClientSize();
        int screen=wxDisplay::GetFromPoint(pos);
        auto area=wxDisplay(screen<0?0:screen).GetClientArea();
        Move(std::clamp(pos.x,area.x,std::max(area.x,area.GetRight()-sz.x)),
             std::clamp(pos.y,area.y,std::max(area.y,area.GetBottom()-sz.y)));
        if(printer){
            image=PlusU1Preview::frame(printer,sz.x,sz.y-FromDIP(26),&cached);
            waiting=!image.IsOk();
        }
        Bind(wxEVT_PAINT,[this](wxPaintEvent&){
            wxAutoBufferedPaintDC dc(this);
            dc.SetBackground(wxBrush(wxColour("#28282D")));dc.Clear();
            auto size=GetClientSize();
            int h=size.y-FromDIP(26);
            dc.SetTextForeground(wxColour("#EEEEEE"));
            if(!image.IsOk() && !thumb)dc.DrawLabel(waiting?"Connecting...":"No signal",wxRect(0,0,size.x,h),wxALIGN_CENTER);
            if(image.IsOk() && !thumb)dc.DrawBitmap(image,(size.x-image.GetWidth())/2,(h-image.GetHeight())/2,true);
            if(cached&&image.IsOk()){
                dc.SetTextBackground(wxColour("#28282D"));dc.SetBackgroundMode(wxBRUSHSTYLE_SOLID);
                dc.DrawText("Last frame",FromDIP(5),FromDIP(5));dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
            }
            dc.SetFont(plusBodyFont());dc.SetTextForeground(*wxWHITE);
            dc.DrawLabel(wxControl::Ellipsize(label,dc,wxELLIPSIZE_END,size.x-FromDIP(12)),wxRect(0,h,size.x,size.y-h),wxALIGN_CENTER);
        });
        fx.join(join);
        ShowWithoutActivating();fx.shadow();
        if(!cameras.empty()){
            auto poll=[this,cameras]{
                int w=GetClientSize().x,h=GetClientSize().y-FromDIP(26);
                std::vector<wxBitmap> frames;
                for(auto src:cameras)if(::IsWindow(src)){
                    auto b=PlusU1Preview::frame(src,w,h);
                    if(b.IsOk())frames.push_back(b);
                }
                image=wxNullBitmap;
                if(!frames.empty()){
                    image=wxBitmap(w,h);
                    wxMemoryDC dc(image);
                    dc.SetBackground(wxBrush(wxColour("#16161A")));dc.Clear();
                    int cols=frames.size()>1?2:1,rows=frames.size()>2?2:1;
                    int cw=w/cols,ch=h/rows;
                    for(int i=0;i<int(frames.size())&&i<4;i++){
                        auto& b=frames[i];
                        const int bw=b.GetWidth(),bh=b.GetHeight();
                        if(bw<=0||bh<=0)continue;
                        double k=std::min(double(cw-2)/bw,double(ch-2)/bh);
                        int x=std::max(1,int(k*bw)),y=std::max(1,int(k*bh));
                        dc.DrawBitmap(wxBitmap(b.ConvertToImage().Scale(x,y,wxIMAGE_QUALITY_NORMAL)),i%cols*cw+(cw-x)/2,i/cols*ch+(ch-y)/2,true);
                    }
                    dc.SelectObject(wxNullBitmap);
                }
                Refresh(false);
            };
            Bind(wxEVT_TIMER,[poll](wxTimerEvent&){poll();},refresh.GetId());
            poll();refresh.Start(600);return;
        }
        if(printer){
            auto poll=[this,printer,started=GetTickCount64()]{
                if(!::IsWindow(printer)){refresh.Stop();return;}
                if(timeLabel)label=timeLabel();
                image=PlusU1Preview::frame(printer,GetClientSize().x,GetClientSize().y-FromDIP(26),&cached);
                waiting=!image.IsOk()&&GetTickCount64()-started<3500;
                int ms=waiting||cached&&GetTickCount64()-started<3500?200:1200;
                if(refresh.GetInterval()!=ms)refresh.Start(ms);
                Refresh(false);
            };
            Bind(wxEVT_TIMER,[poll](wxTimerEvent&){poll();},refresh.GetId());
            refresh.Start(waiting||cached?200:1200);return;
        }
        if(source && IsWindow(source) && SUCCEEDED(DwmRegisterThumbnail((HWND)GetHandle(),source,&thumb))){
            SIZE native{};
            if(SUCCEEDED(DwmQueryThumbnailSourceSize(thumb,&native)) && native.cx>0 && native.cy>0){
                int h=sz.y-FromDIP(26);
                double scale=std::min(double(sz.x)/native.cx,double(h)/native.cy);
                int w2=int(native.cx*scale),h2=int(native.cy*scale);
                DWM_THUMBNAIL_PROPERTIES props{};
                props.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_VISIBLE|DWM_TNP_SOURCECLIENTAREAONLY;
                props.fVisible=TRUE;props.fSourceClientAreaOnly=TRUE;
                props.rcDestination={(sz.x-w2)/2,(h-h2)/2,(sz.x+w2)/2,(h+h2)/2};
                if(FAILED(DwmUpdateThumbnailProperties(thumb,&props)))clearSource();
            }else clearSource();
        }
        if(!camera.empty() && plusCameraURL(camera)){
            auto weak=std::weak_ptr<int>(life);
            Slic3r::Http::get(camera.ToStdString(wxConvUTF8)).size_limit(4*1024*1024).on_complete(
                [this,weak](std::string bytes,unsigned code){
                    if(code!=200 || weak.expired() || !wxTheApp)return;
                    wxTheApp->CallAfter([this,weak,bytes=std::move(bytes)]{
                        if(weak.expired() || IsBeingDeleted() || !IsShown())return;
                        wxMemoryInputStream in(bytes.data(),bytes.size());
                        wxImage im;
                        wxLogNull silent;
                        if(!im.LoadFile(in,wxBITMAP_TYPE_ANY) || !im.IsOk())return;
                        double scale=std::min(double(FromDIP(236))/im.GetWidth(),double(FromDIP(132))/im.GetHeight());
                        clearSource();
                        image=wxBitmap(im.Scale(std::max(1,int(scale*im.GetWidth())),std::max(1,int(scale*im.GetHeight())),wxIMAGE_QUALITY_HIGH));
                        Refresh(false);
                    });
                }).perform();
        }
    }
    ~PlusPreview() override {life.reset();clearSource();}
};
}
