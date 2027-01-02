#pragma once

#include "OrcaPlusTheme.hpp"
#include "PlusU1Target.hpp"
#include "PlusU1Telemetry.hpp"
#include "PlusU1Control.hpp"
#include "PlusU1Camera.hpp"
#include "PlusU1Hover.hpp"
#include <wx/numdlg.h>
#include "BitmapCache.hpp"
#include "Plater.hpp"
#include <wx/dcbuffer.h>
#include <wx/mstream.h>
#include <wx/msgdlg.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/listbox.h>
#include <future>
#include <chrono>
#include <mutex>
#include <set>

namespace Slic3r::GUI {

// A compact native Device page above the existing Mainsail browser. The browser
// occupies the remaining space only when the user requests it.
class PlusU1Device final : public wxPanel {
    using Snapshot = PlusU1Telemetry::Snapshot;
    using Clock = std::chrono::steady_clock;
    enum Action { Native=2, Web, Camera, Reload, Configure, Head=10, Tool=16, Step=21 };
    struct Link { wxRect rect; int action; wxString hint; };
    std::vector<Link> links;
    wxTimer timer;
    wxString label;
    std::string host, preset;
    std::future<Snapshot> poll;
    Clock::time_point next;
    size_t generation=0, pending=0;
    Snapshot data;
    wxImage picture, thumbnail, printerPhoto;
    wxBitmap taskPhoto;
    std::string thumbnailKey;
    Clock::time_point thumbnailRetry;
    PlusU1Camera stream;
    DynamicPrintConfig cameraTarget;
    // Accessed only from the GUI thread while Device owns a running stream.
    inline static PlusU1Device *playing = nullptr;
    friend bool plusU1LiveFrame(const std::string &, const DynamicPrintConfig &, wxImage &);
    wxString cameraStatus;
    std::future<bool> action;
    std::shared_ptr<std::atomic_bool> abort;
    bool actionError=false, userPicked=false;
    int tool=0, step=0;
    bool camera=false, web=false, active=false, ready=false;
    int hovered=0, down=0;

    static wxColour swatch(std::string hex)
    {
        if (!hex.empty() && hex.front()=='#') hex.erase(0,1);
        unsigned long rgb=0;
        if ((hex.size()!=6 && hex.size()!=8) || !wxString::FromUTF8(hex.substr(0,6)).ToULong(&rgb,16))
            return wxNullColour;
        return wxColour((rgb>>16)&255,(rgb>>8)&255,rgb&255);
    }

    void reset()
    {
        ++generation;
        ready=false;
        stopCamera();
        if (abort) abort->store(true);
        actionError=userPicked=false;
        tool=step=0;
        thumbnail=wxImage();
        thumbnailKey.clear();
        data=Snapshot{};
        next={};
        links.clear();
        down=hovered=0;
    }

    void reloadView()
    {
        if (auto *frame=wxGetApp().mainframe) frame->load_printer_url();
    }

    int hit(wxPoint pt) const
    {
        for (auto &item:links) if (item.rect.Contains(pt)) return item.action;
        return 0;
    }

    wxString temperature(int i) const
    {
        auto value=[](double deg)->wxString {
            return deg<0 ? wxString(wxS("\u2013")) : wxString::Format("%.0f",deg);
        };
        return value(data.temperatures[i])+" / "+value(data.targets[i])+wxS(" \u00B0C");
    }

    wxString material(int i) const
    {
        if (!data.online) return wxS("-");
        if (!data.heads.loaded[i]) return _L("Empty");
        return data.heads.types[i].empty() ? _L("Unknown") : wxString::FromUTF8(data.heads.types[i]);
    }

    void stopCamera()
    {
        if (playing == this) playing = nullptr;
        if (camera) stream.stop();
        cameraTarget.clear();
        camera=false;
        picture=wxImage();
        cameraStatus.clear();
    }

    bool connection(DynamicPrintConfig &cfg) const
    {
        wxString current;
        return active && !web && !host.empty() && PlusU1Target::resolve(cfg,current) &&
               current==label && host==cfg.opt_string("print_host") &&
               preset==wxGetApp().preset_bundle->printers.get_edited_preset().name;
    }

    PlusU1Control::Command command(int id) const
    {
        const int value=id==PlusU1Control::Light ? 1-data.light : 100;
        return {id,tool,step,value,data.mounted};
    }

    void control(int id)
    {
        if (!data.online || action.valid() || web) return;
        auto cmd=command(id);
        if (PlusU1Control::script(cmd,data).empty()) return;
        const auto token=generation;
        if (id==PlusU1Control::Fan || id==PlusU1Control::Speed) {
            const bool fan=id==PlusU1Control::Fan;
            int lo=fan?0:10, hi=fan?100:200;
            const double cur=std::clamp(fan?data.fan:data.speed,.0,2.);
            const long n=wxGetNumberFromUser(fan?_L("Fan"):_L("Print speed"),"%","Snapmaker U1",
                std::clamp(int(std::lround(100.*cur)),lo,hi),lo,hi,this);
            if (n<lo || n>hi) return;
            cmd.value=int(n);
        }
        DynamicPrintConfig cfg;
        if (token!=generation || !connection(cfg) || action.valid()) return;
        actionError=false;
        abort=std::make_shared<std::atomic_bool>(false);
        try {
            action=std::async(std::launch::async,PlusU1Control::execute,std::move(cfg),cmd,abort);
        } catch (...) { actionError=true; }
    }

    void activate(int id)
    {
        if (!active || !PlusU1Target::activeU1()) return;
        if (id==Configure || (id==Web && host.empty())) {
            if (PlusU1Target::configure(this)) {
                reset();
                reloadView();
            }
        } else if (id==Native || id==Web) {
            PlusU1Target::setMainsail(id==Web);
            reloadView();
        } else if (id==Camera) {
            if (camera) stopCamera();
            else {
                DynamicPrintConfig cfg;
                if (data.online && connection(cfg)) {
                    cameraTarget=cfg;
                    stream.start(cfg);
                    camera=true;
                    playing=this;
                    cameraStatus=stream.status();
                }
            }
        } else if (id==Reload) {
            next={};
            thumbnailKey.clear();
            actionError=false;
        } else if (id>=Tool && id<Tool+4) {
            tool=id-Tool;
            userPicked=true;
        } else if (id>=Step && id<Step+3) {
            step=id-Step;
        } else if (id>=PlusU1Control::Home && id<=PlusU1Control::Speed) control(id);
        Refresh(false);
    }

    void updateThumbnail(Snapshot &answer)
    {
        const bool restarted=answer.thumbnail_key==data.thumbnail_key &&
            ((answer.seconds>=0. && answer.seconds+1.<data.seconds) ||
             (answer.progress>=0. && answer.progress+.02<data.progress));
        if (answer.thumbnail_key.empty() || thumbnailKey!=answer.thumbnail_key || restarted)
            thumbnail=wxImage();
        if (restarted && answer.thumbnail.empty()) { thumbnailKey.clear(); return; }
        if (answer.thumbnail_key!=thumbnailKey || !answer.thumbnail.empty()) {
            thumbnailKey=answer.thumbnail_key;
            thumbnailRetry=Clock::now()+std::chrono::seconds(30);
        }
        if (!answer.thumbnail.empty()) {
            wxLogNull quiet;
            wxMemoryInputStream bytes(answer.thumbnail.data(),answer.thumbnail.size());
            thumbnail.SetOption(wxIMAGE_OPTION_MAX_WIDTH,512);
            thumbnail.SetOption(wxIMAGE_OPTION_MAX_HEIGHT,512);
            thumbnail.LoadFile(bytes,wxBITMAP_TYPE_ANY);
            answer.thumbnail.clear();
        }
    }

    void tick()
    {
        if (!active || !IsShownOnScreen() || wxGetApp().is_closing()) {
            stopCamera();
            return;
        }
        if (!PlusU1Target::activeU1()) { hidePage(); return; }
        if (web || host.empty()) return;
        if (camera) {
            auto status=stream.status();
            if (stream.getFrame(picture) || cameraStatus!=status) {
                cameraStatus=status;
                Refresh(false);
            }
        }
        if (action.valid()) {
            if (action.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
            const bool ok=action.get();
            if (!abort->load()) {
                actionError=!ok;
                ++generation;
                next={};
            }
            abort.reset();
            Refresh(false);
        }
        if (poll.valid() && poll.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
        if (!poll.valid() && Clock::now()<next) return;
        DynamicPrintConfig cfg;
        if (!connection(cfg) || (camera && !PlusU1Target::sameConnection(cameraTarget,cfg))) {
            reset();
            reloadView();
            return;
        }
        if (poll.valid()) {
            Snapshot answer;
            try { answer=poll.get(); } catch (...) { answer.error="Could not read the U1."; }
            if (pending==generation) {
                updateThumbnail(answer);
                data=std::move(answer);
                if (data.online) {
                    if (!userPicked && data.mounted>=0) tool=data.mounted;
                    ready=true;
                    const bool running=data.state=="printing" || data.state=="paused";
                    PlusU1Target::remember(cfg,data.heads,running && data.progress>=0.
                        ? int(std::lround(100.*data.progress)) : -1);
                    if (PlusU1Target::useMainsail()) reloadView();
                } else {
                    ready=false;
                    stopCamera();
                    PlusU1Target::clearStatus();
                }
                next=Clock::now()+std::chrono::milliseconds(data.online?3000:6000);
                Refresh(false);
                return;
            }
        }
        if (!poll.valid() && Clock::now()>=next) {
            pending=generation;
            if (!thumbnail.IsOk() && thumbnailRetry<=Clock::now()) thumbnailKey.clear();
            try {
                poll=std::async(std::launch::async,PlusU1Telemetry::fetch,std::move(cfg),thumbnailKey);
            } catch (...) {
                next=Clock::now()+std::chrono::seconds(6);
                data.error="Could not start the U1 status check.";
                Refresh(false);
            }
        }
    }

public:
    explicit PlusU1Device(wxWindow *parent) : wxPanel(parent,wxID_ANY), timer(this)
    {
        const wxString cover = wxString::FromUTF8(resources_dir()) + "/profiles/Snapmaker/Snapmaker U1_cover.png";
        if (wxFileExists(cover)) printerPhoto.LoadFile(cover, wxBITMAP_TYPE_PNG);
        SetName("U1 Device");
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetMinSize(wxSize(1,FromDIP(54)));
        Bind(wxEVT_TIMER,[this](wxTimerEvent &){ tick(); });
        Bind(wxEVT_PAINT,&PlusU1Device::paint,this);
        Bind(wxEVT_SIZE,[this](wxSizeEvent &e){ Refresh(false); e.Skip(); });
        Bind(wxEVT_MOTION,[this](wxMouseEvent &e){
            const int h=hit(e.GetPosition());
            if (hovered==h) return;
            hovered=h;
            SetCursor(wxCursor(h?wxCURSOR_HAND:wxCURSOR_ARROW));
            UnsetToolTip();
            if (h<Tool || h>=Tool+4)
                for (auto &item:links) if (item.action==h && item.rect.Contains(e.GetPosition()) && !item.hint.empty()) SetToolTip(item.hint);
            Refresh(false);
        });
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent &){hovered=down=0; Refresh(false);});
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent &e){down=hit(e.GetPosition());});
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent &e){
            const int id=std::exchange(down,0);
            if (id && hit(e.GetPosition())==id) activate(id);
        });
    }

    ~PlusU1Device() override { stopCamera(); if (abort) abort->store(true); }

    void hidePage()
    {
        if (!active) return;
        timer.Stop();
        active=false;
        reset();
        web=false;
        host.clear();
        label.clear();
        Hide();
    }

    // Returns a URL only for Mainsail. Do not start a web session against an
    // unverified discovery result. Configured U1 presets keep their direct URL.
    wxString sync()
    {
        DynamicPrintConfig cfg;
        wxString target;
        const auto &p=wxGetApp().preset_bundle->printers.get_edited_preset();
        const bool bound=PlusU1Target::resolve(cfg,target);
        const std::string address=bound ? cfg.opt_string("print_host") : std::string();
        if (!active || address!=host || target!=label || preset!=p.name) {
            reset();
            preset=p.name;
            label=target;
            host=address;
        }
        active=true;
        PlusU1Host::State recent;
        const bool connected=bound && (ready || PlusU1Target::cached(recent));
        wxString url;
        if (connected && PlusU1Target::useMainsail()) {
            auto address=cfg.opt_string("print_host_webui");
            if (address.empty()) {
                address=host;
                if (boost::ends_with(address,"/")) address.pop_back();
                if (boost::ends_with(address,":7125")) address.resize(address.size()-5);
            }
            if (!boost::starts_with(address,"http://") && !boost::starts_with(address,"https://"))
                address="http://"+address;
            if (PlusU1Target::usableAddress(address)) url=wxString::FromUTF8(address);
        }
        if (web!=!url.empty()) {
            web=!url.empty();
            ++generation;
            links.clear();
            stopCamera();
            if (abort) abort->store(true);
            next={};
        }
        if (auto *item=GetParent()->GetSizer()->GetItem(this)) item->SetProportion(web?0:1);
        Show();
        if (web || !bound) timer.Stop();
        else if (!timer.IsRunning()) timer.Start(160);
        Refresh(false);
        return url;
    }

private:
    void paint(wxPaintEvent &);
};

inline void PlusU1Device::paint(wxPaintEvent &)
{
    wxAutoBufferedPaintDC dc(this);
    const auto [width,height]=std::make_pair(GetClientSize().x,GetClientSize().y);
    const auto px=[this](int v){return FromDIP(v);};
    const wxColour paper("#212126"),tile("#2C2C33"),line("#46464F"),ink("#F4F4F7"),dim("#BBBBC7");
    const auto left=PlusTheme::color(3),right=PlusTheme::color(4);
    dc.SetBackground(wxBrush(paper));
    dc.Clear();
    links.clear();
    if (width<px(260) || height<px(40)) return;
    auto card=[&](wxRect rect,wxColour color,wxColour border,int radius=9) {
        dc.SetPen(wxPen(border));
        dc.SetBrush(wxBrush(color));
        dc.DrawRoundedRectangle(rect,px(radius));
    };
    auto text=[&](wxRect rect,wxString str,wxColour color,int size=13,bool bold=false,int alignment=wxALIGN_LEFT) {
        if (rect.width<=0 || rect.height<=0) return;
        auto font=GetFont();
        font.SetPixelSize(wxSize(0,px(size)));
        if (bold) font=font.Bold();
        dc.SetFont(font);
        dc.SetTextForeground(color);
        dc.DrawLabel(wxControl::Ellipsize(str,dc,wxELLIPSIZE_END,rect.width),rect,alignment|wxALIGN_CENTER_VERTICAL);
    };
    auto button=[&](wxRect rect,wxString str,int action,bool chosen=false) {
        const auto fill=chosen?left:hovered==action?PlusTheme::color(2):PlusTheme::color(0);
        card(rect,fill,chosen||hovered==action?left:line,7);
        links.push_back({rect,action,str});
        text(rect.Deflate(px(2),0),str,chosen?paper:ink,rect.width<px(58)?11:13,true,wxALIGN_CENTER_HORIZONTAL);
    };
    const int gap=width<px(820)?px(8):px(14),bar=px(54);
    const int buttonW=std::min(px(106),(width-3*gap)/3);
    const int split=width-gap-2*buttonW;
    const bool warn=!web && (host.empty() || (!data.online && !data.error.empty()));
    const int selectWidth=std::min(px(125),std::max(px(34),split-2*gap-(warn?px(195):0)));
    const int selectX=split-gap-selectWidth;
    const int warnW=warn?std::min(px(230),selectX-2*gap):0;
    const int free=selectX-warnW-2*gap;
    card({0,0,width,bar},tile,tile,0);
    if (free>px(90)) {
        const int logoW=free>px(300)?px(126):0;
        if (logoW) text({gap,0,logoW,bar},"Snapmaker U1",left,16,true);
        const wxRect nameArea(gap+logoW,0,free-logoW,bar);
        text(nameArea,label,ink,14,true);
    }
    if (warn) text({selectX-warnW-gap,0,warnW,bar},_L("Connect U1 through IP first"),wxColour("#FF6578"),13,true,wxALIGN_RIGHT);
    static BitmapCache images;
    wxRect settings(selectX,px(10),selectWidth,px(34));
    card(settings,hovered==Configure?PlusTheme::color(2):PlusTheme::color(0),hovered==Configure?left:line,7);
    auto *wifi=images.load_svg("monitor_signal_strong",0,px(19));
    const bool compact=selectWidth<px(112);
    if (wifi && wifi->IsOk()) dc.DrawBitmap(*wifi,selectX+(compact?(selectWidth-wifi->GetWidth())/2:px(11)),(bar-wifi->GetHeight())/2,true);
    if (!compact) text({selectX+px(36),0,selectWidth-px(40),bar},_L("IP settings"),ink,13,true);
    links.push_back({settings,Configure,_L("IP settings")});
    button({split,px(10),buttonW-px(2),px(34)},"SnOrca",Native,!web);
    button({split+buttonW,px(10),buttonW,px(34)},"Mainsail (IP)",Web,web);
    if (web || height<=bar+px(70)) return;

    const int col=(width-gap*3)/2;
    const int available=height-bar-gap*3;
    const int lower=std::min(std::max(px(170),available/3),std::min(px(245),available/2));
    const int upper=available-lower;
    const int y=bar+gap, bottom=y+upper+gap, x=col+2*gap;
    const int pad=col>px(380)?px(18):px(9);
    const int titleH=std::min(px(46),lower/4);
    // Keep Control compact independently of the camera. On short windows
    // reserve enough space for the jog pad before giving the rest to Filament.
    const int controlH=std::min(upper-titleH,std::clamp(available*56/100-titleH,px(150),px(285)));
    const int rackY=y+titleH+controlH+gap;
    const int rackH=height-gap-rackY-titleH;
    auto panel=[&](int xx,int yy,int h,wxString title) {
        card({xx,yy,col,h},tile,line,10);
        text({xx+pad,yy,col-pad*2,titleH},title,ink,15,true);
        dc.SetPen(wxPen(line));
        dc.DrawLine(xx+1,yy+titleH,xx+col-1,yy+titleH);
    };
    panel(gap,y,upper,_L("Camera"));
    panel(x,y,titleH+controlH,_L("Control"));
    panel(gap,bottom,lower,_L("Printing Task"));
    panel(x,rackY,titleH+rackH,_L("Filament"));
    const int l=gap+pad, r=x+pad, inner=col-pad*2;
    const int top=y+titleH, taskY=bottom+titleH;
    const int h=upper-titleH;
    const bool roomy=inner>=px(320);
    const int c=wxALIGN_CENTER_HORIZONTAL;
    auto view=wxRect(gap+2,top+2,col-4,h-4);
    card(view,wxColour("#121215"),wxColour("#121215"),7);
    if (data.online && camera && picture.IsOk()) {
        double scale=std::min(double(view.width)/picture.GetWidth(),double(view.height)/picture.GetHeight());
        auto bmp=wxBitmap(picture.Scale(std::max(1,int(picture.GetWidth()*scale)),std::max(1,int(picture.GetHeight()*scale))));
        dc.DrawBitmap(bmp,view.x+(view.width-bmp.GetWidth())/2,view.y+(view.height-bmp.GetHeight())/2);
    } else if (data.online) {
        text({l,top+(camera?0:px(40)),inner,h},camera?cameraStatus:_L("Camera off"),dim,15,false,c);
    } else {
        const int mid=top+h/2;
        text({l,mid-px(22),inner,px(28)},host.empty()?_L("Not connected"):
            data.error.empty()?_L("Connecting..."):_L("Printer unavailable"),ink,17,true,c);
        if (roomy && !host.empty()) text({l,mid+px(8),inner,px(24)},wxString::FromUTF8(data.error),dim,13,false,c);
    }
    if (data.online && h>px(70)) {
        const int radius=camera?px(15):px(28);
        const int cx=camera?l+inner-radius:l+inner/2;
        const int cy=camera?top+radius+px(12):top+h/2;
        dc.SetPen(wxPen(hovered==Camera?left:line,px(1)));
        dc.SetBrush(wxBrush(hovered==Camera?left:tile));
        dc.DrawCircle(cx,cy,radius);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(hovered==Camera?paper:ink));
        if (camera) {
            dc.DrawRoundedRectangle(cx-px(6),cy-px(6),px(12),px(12),px(2));
            if (picture.IsOk() && cameraStatus!="Live")
                text({l+px(8),top+h-px(32),inner-px(16),px(25)},cameraStatus,left,13,true);
        } else {
            wxPoint triangle[]={{cx-px(6),cy-px(11)},{cx-px(6),cy+px(11)},{cx+px(11),cy}};
            dc.DrawPolygon(3,triangle);
        }
        links.push_back({{cx-radius,cy-radius,2*radius,2*radius},Camera,camera?_L("Stop camera"):_L("Play camera")});
    }
    if (!host.empty() && inner>px(195))
        button({r+inner-px(90),y+(titleH-px(28))/2,px(90),px(28)},_L("Refresh"),Reload);

    // Left column: four temperatures, extrusion and docking. Right column:
    // jog distance and Home, light/fan/speed, XY pad and vertical bed travel.
    namespace Ctl=PlusU1Control;
    auto fraction=[](double n)->wxString { return n<0?wxString(wxS("\u2013")):wxString::Format("%.0f%%",100*n); };
    const int space=px(5), middle=r+inner*43/100, a=middle-r-space, b=middle+space, rw=r+inner-b;
    const int rowH=std::clamp(controlH/8,px(18),px(32)), row1=top+space,row2=row1+rowH+space;
    const int centerY=(row2+rowH+top+controlH)/2, leftX=r+a/2, xyX=b+rw/3, bedX=b+rw*5/6;
    const int size=std::max(px(15),std::min({(controlH-3*rowH-space*7)/3,rw/6,px(47)}));
    dc.SetPen(wxPen(line));
    dc.DrawLine(middle,top+space,middle,top+controlH-space);
    const bool sending=action.valid();
    auto controlButton=[&](wxRect rect,const wxString &str,int id,const wxString &hint,int arrow=0,bool highlight=false) {
        if (rect.width<px(10) || rect.height<px(10)) return;
        const bool can=!sending && !PlusU1Control::script(command(id),data).empty();
        const bool over=can && hovered==id;
        wxColour fg=can?(over || highlight?left:ink):wxColour("#878791");
        card(rect,over?PlusTheme::color(2):paper,over||highlight?left:line,7);
        const int cx=rect.x+rect.width/2, cy=rect.y+rect.height/2;
        if (arrow) {
            const int d=std::max(3,std::min(rect.height,rect.width)/6);
            const int vx=arrow==3?-1:arrow==4?1:0, vy=arrow==1?-1:arrow==2?1:0;
            wxPoint triangle[]={{cx+vx*d,cy+vy*d},{cx-(vx+vy)*d,cy-(vy-vx)*d},{cx-(vx-vy)*d,cy-(vy+vx)*d}};
            dc.SetBrush(wxBrush(fg));
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.DrawPolygon(3,triangle);
        } else if (id==Ctl::Home) {
            int u=std::max(3,std::min(rect.height,rect.width)/4);
            dc.SetPen(wxPen(fg,px(2)));
            dc.DrawLine(cx-u,cy,cx,cy-u);
            dc.DrawLine(cx,cy-u,cx+u,cy);
            dc.DrawLine(cx-u*2/3,cy,cx-u*2/3,cy+u);
            dc.DrawLine(cx-u*2/3,cy+u,cx+u*2/3,cy+u);
            dc.DrawLine(cx+u*2/3,cy+u,cx+u*2/3,cy);
        } else if (id==Ctl::Light || id==Ctl::Fan || id==Ctl::Speed) {
            const char *name=id==Ctl::Fan?"monitor_fan":id==Ctl::Speed?"monitor_speed":
                             data.light==1?"monitor_lamp_on":"monitor_lamp_off";
            const int ih=std::min(px(21),rect.height-px(3));
            auto *glyph=images.load_svg(name,0,ih,!can,true);
            const auto value=id==Ctl::Light ? (data.light<0 ? wxString(wxS("\u2013")) : data.light?_L("On"):_L("Off")) : str;
            const int fs=rect.width<px(76) ? 11 : 13;
            auto font=GetFont().Bold();
            font.SetPixelSize({0,px(fs)});
            dc.SetFont(font);
            const int tw=dc.GetTextExtent(value).x+px(3);
            if (glyph && glyph->IsOk() && tw+glyph->GetWidth()+space<=rect.width) {
                const int start=cx-(tw+glyph->GetWidth()+space)/2;
                dc.DrawBitmap(*glyph,start,cy-glyph->GetHeight()/2,true);
                text({start+glyph->GetWidth()+space,rect.y,tw,rect.height},value,fg,fs,true,c);
            } else text(rect,value,fg,fs,true,c);
        } else text(rect,str,fg,rw<px(300)?11:13,true,c);
        if (can) links.push_back({rect,id,hint});
    };
    for (int i=0;i<4;i++) {
        const int x0=r+i*a/4,w=a/4-space;
        button({x0,row1,w,rowH},wxString::Format("T%d",i+1),Tool+i,tool==i);
        if (i==data.mounted) {
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(wxColour("#35DDA1")));
            dc.DrawCircle(x0+w-px(7),row1+px(7),px(3));
        }
        wxString value=temperature(i);
        if (w<px(80)) {
            // Keep the current value and the setpoint legible in a narrow pane.
            value.Replace(" ","");
            const int first=rowH>=px(24)?rowH/2:rowH;
            text({x0,row2,w,first},value.BeforeFirst('/')+wxS("\u00B0C"),data.online?ink:dim,11,true,c);
            if (first<rowH) text({x0,row2+first,w,rowH-first},value.AfterFirst('/'),dim,10,false,c);
        } else text({x0,row2,w,rowH},value,data.online?ink:dim,12,true,c);
    }
    const int slice=rw/4;
    for (int i=0;i<3;i++)
        button({b+i*slice,row1,slice-space,rowH},i==0?"10 mm":i==1?"1 mm":"0.1 mm",Step+i,step==i);
    controlButton({b+3*slice,row1,rw-3*slice,rowH},"",Ctl::Home,_L("Home all axes"));
    const int third=rw/3;
    controlButton({b,row2,third-space,rowH},"",Ctl::Light,_L("Chamber light"),0,data.light==1);
    controlButton({b+third,row2,third-space,rowH},fraction(data.fan),Ctl::Fan,_L("Fan"));
    controlButton({b+third*2,row2,rw-third*2,rowH},fraction(data.speed),Ctl::Speed,_L("Print speed"));
    if (actionError || sending)
        text({r+px(66),y,inner-px(170),titleH},sending?_L("Sending..."):_L("Command not confirmed. Check printer."),
             sending?dim:wxColour("#FF717C"),12,true,c);
    if (controlH>px(145)) {
        const int dist=size+space;
        auto arrow=[&](int cx,int cy,int id,int dir,const wxString &hint) {
            controlButton({cx-size/2,cy-size/2,size,size},"",id,hint,dir);
        };
        const int extrY=centerY-rowH/2;
        arrow(leftX,extrY-dist,Ctl::Retract,1,_L("Retract"));
        arrow(leftX,extrY+dist,Ctl::Feed,2,_L("Extrude"));
        text({r,extrY-size/2,a,size},_L("Extruder")+wxString::Format("  T%d",tool+1),ink,13,true,c);
        const bool park=data.mounted>=0;
        const wxString dock=park?_L("Park Extruder"):_L("Pick Extruder");
        const int dw=std::min(px(173),a-space);
        controlButton({leftX-dw/2,top+controlH-rowH-space,dw,rowH},dock+wxString::Format("  T%d",1+(park?data.mounted:tool)),
                      Ctl::Dock,dock);
        arrow(xyX,centerY-dist,Ctl::Back,1,"Y +");
        arrow(xyX,centerY+dist,Ctl::Front,2,"Y -");
        arrow(xyX-dist,centerY,Ctl::Left,3,"X -");
        arrow(xyX+dist,centerY,Ctl::Right,4,"X +");
        text({xyX-size/2,centerY-size/2,size,size},"XY",ink,14,true,c);
        arrow(bedX,centerY-dist,Ctl::BedUp,1,_L("Raise bed"));
        arrow(bedX,centerY+dist,Ctl::BedDown,2,_L("Lower bed"));
        const int half=rw/6;
        text({bedX-half,centerY-size/2,2*half,size/2},_L("Heated bed"),ink,12,true,c);
        text({bedX-half,centerY,2*half,size/2},temperature(4),left,12,false,c);
    }
    const int taskH=lower-titleH;
    const int labelH=std::min(px(32),taskH/4);
    wxString status=host.empty()?_L("Not connected"):data.error.empty()?_L("Connecting..."):_L("Offline");
    if (data.online) {
        status=wxString::FromUTF8(data.state);
        if (status=="standby" || status=="ready" || status=="idle") status=_L("Idle");
        if (!status.empty()) status=status.Left(1).Upper()+status.Mid(1);
    }
    const int barY=taskY+taskH*7/10;
    const int imageW=thumbnail.IsOk() && inner>=px(185)
        ?std::max(0,std::min({barY-taskY-px(12),inner/4,px(128)})):0;
    if (imageW>0) {
        const double ratio=double(imageW)/std::max(thumbnail.GetWidth(),thumbnail.GetHeight());
        wxBitmap preview(thumbnail.Scale(std::max(1,int(ratio*thumbnail.GetWidth())),
                                         std::max(1,int(ratio*thumbnail.GetHeight())),wxIMAGE_QUALITY_HIGH));
        dc.DrawBitmap(preview,l+(imageW-preview.GetWidth())/2,taskY+(barY-taskY-preview.GetHeight())/2,true);
    }
    const int photoW=printerPhoto.IsOk() && inner>=px(185)
        ?std::max(0,std::min({barY-taskY-px(16),inner/5,px(90)})):0;
    if (photoW>0) {
        if (!taskPhoto.IsOk() || taskPhoto.GetWidth()!=photoW)
            taskPhoto=wxBitmap(printerPhoto.Scale(photoW,photoW,wxIMAGE_QUALITY_HIGH));
        dc.DrawBitmap(taskPhoto,l+inner-photoW,taskY+px(12),true);
    }
    const int offset=imageW>0?imageW+px(12):0;
    const int labelWidth=inner-offset-(photoW>0?photoW+px(10):0);
    text({l+offset,taskY+taskH/10,labelWidth,labelH},status,data.online?left:dim,16,true);
    text({l+offset,taskY+taskH*36/100,labelWidth,labelH},data.filename.empty()?wxString(wxS("\u2013")):wxString::FromUTF8(data.filename),ink,14);
    wxRect track(l,barY,inner,px(7));
    card(track,line,line,3);
    if (data.progress>0) {
        track.width=std::max(1,int(inner*std::clamp(data.progress,0.,1.)));
        dc.GradientFillLinear(track,left,right);
    }
    const int footerH=std::max(1,taskY+taskH-barY-px(8));
    const int percentW=std::min(inner,px(64));
    text({l+inner-percentW,barY+px(8),percentW,footerH},fraction(data.progress),ink,roomy?18:14,true,wxALIGN_RIGHT);
    if (data.seconds>=0 && data.seconds<1e9) {
        int seconds=int(data.seconds);
        const wxString elapsed=wxString::Format("%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
        text({l,barY+px(8),inner-percentW-px(4),footerH},inner>=px(256)?_L("Elapsed time")+"    "+elapsed:elapsed,dim);
    }

    // Fit the 1:2 head images and their labels within the four slots.
    const int slot=inner/4;
    const int captionH=data.online && rackH>px(90)?px(23):0;
    const int nameH=rackH>px(62)?px(26):0;
    const int iconRoom=rackH-captionH-nameH;
    // Cache a limited number of bitmap sizes while dragging a window edge.
    const int iconH=std::min({iconRoom-px(12),px(330),2*(slot-px(12))})/px(4)*px(4);
    if (iconH<px(12)) return;
    const int iconTop=rackY+titleH+(iconRoom-iconH)/2;
    auto *icon=images.load_png("plus_u1_printhead",0,unsigned(iconH));
    for (int i=0;i<4;i++) {
        const int ax=r+slot*i;
        const wxRect area(ax,iconTop,slot,iconH+nameH+captionH);
        if (data.online && hovered==Head+i) card(area,PlusTheme::color(2),left);
        if (icon && icon->IsOk())
            dc.DrawBitmap(*icon,ax+(slot-icon->GetWidth())/2,iconTop,true);
        const int base=iconTop+iconH;
        wxString id=wxString::Format("T%d",i+1);
        wxString name=id;
        if (data.online) name+="   "+material(i);
        const auto color=data.online && data.heads.loaded[i] ? swatch(data.heads.colors[i]) : wxNullColour;
        if (nameH) {
            dc.SetFont(GetFont().Bold());
            const int chip=color.IsOk()?px(17):0;
            const int labelW=std::min(slot-chip-px(4),dc.GetTextExtent(name).x+px(3));
            const int first=ax+(slot-labelW-chip)/2;
            if (chip) {
                dc.SetPen(wxPen(wxColour("#92929C")));
                dc.SetBrush(wxBrush(color));
                dc.DrawRoundedRectangle(first,base+(nameH-px(12))/2,px(12),px(12),px(3));
            }
            text({first+chip,base,labelW,nameH},name,ink,13,true,c);
        }
        if (captionH && data.online)
            text({ax,base+nameH,slot,captionH},wxString::Format("%.2f mm",data.heads.diameters[i]),dim,13,false,c);
        if (data.online) links.push_back({area,Head+i,{}});
    }
    const int i=hovered>=Head && hovered<Head+4?hovered-Head:hovered>=Tool && hovered<Tool+4?hovered-Tool:-1;
    if (i>=0 && data.online) {
        const auto tip=PlusU1Hover::size(*this,true);
        const int mid=hovered>=Tool ? r+(2*i+1)*a/8 : r+(2*i+1)*slot/2;
        const int py=hovered>=Tool ? row1+rowH+space : iconTop-tip.y-px(3);
        wxRect bounds(wxPoint(std::clamp(mid-tip.x/2,0,std::max(0,width-tip.x)),std::max(0,py)),tip);
        PlusU1Hover::draw(dc,*this,bounds,wxString::Format("TOOLHEAD %d",i+1),material(i),
                          data.heads.loaded[i]?swatch(data.heads.colors[i]):wxNullColour,
                          wxString::Format("%.2f mm",data.heads.diameters[i]),temperature(i));
    }
}
}
