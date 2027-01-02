#pragma once
#include "PlusSplashGlow.hpp"
#include "PlusThemeEvents.hpp"
#include "PlusStepSlider.hpp"
#include "BitmapCache.hpp"
#include "MainFrame.hpp"
#include "Plater.hpp"
#include "GLCanvas3D.hpp"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/timer.h>
#include "I18N.hpp"
#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>
#include <cmath>

namespace Slic3r::GUI::PlusPrefs {

inline wxString themeLabel(int i){
    switch(i){
    case PlusTheme::Toolbar: return _L("Toolbar + active tab");
    case PlusTheme::Accent: return _L("Accent");
    case PlusTheme::SliderOff: return _L("Slider off");
    case PlusTheme::Slider: return _L("Slider");
    case PlusTheme::Print: return _L_CONTEXT("Print","Orca PLUS toolbar button");
    case PlusTheme::Canvas: return _L("Canvas");
    case PlusTheme::Assistant: return _L("AI");
    case PlusSplashGlow::Outer: return _L("Outer splash glow");
    default: return wxString::FromUTF8(PlusTheme::names[i]);
    }
}

// Single colours have no second stop. Both splash fields are global, with
// independent keys outside the per-printer colour pairs.
inline std::pair<wxColour,wxColour> themeColors(int i,bool defaults=false){
    if(i==PlusSplashGlow::Outer && !defaults)return {PlusSplashGlow::outerLeft(),PlusSplashGlow::outerRight()};
    if(i==PlusSplashGlow::Outer)i=PlusTheme::SplashGlow;
    auto read=[defaults](int index){return defaults?wxColour(PlusTheme::defaults[index]):PlusTheme::color(index);};
    if(i==PlusTheme::SplashGlow)return {read(i),defaults?wxColour(PlusSplashGlow::defaultRight):PlusSplashGlow::right()};
    const int end=PlusTheme::gradientEnd(i);
    return {read(i),end>=0?read(end):wxNullColour};
}

// An inert sample for controls that may be hidden, disabled or in another
// window. The workspace also paints the new colour directly while editing.
class ThemePreview final : public wxPanel {
    using Clock=std::chrono::steady_clock;
    Clock::time_point started;
    wxTimer timer{this};
    int selected=-1;
    BitmapCache icons;

    void refreshWindows(int index) {
        auto* frame=wxGetApp().mainframe;
        if(!frame || frame->IsBeingDeleted())return;
        if(auto* bar=wxWindow::FindWindowByName("Orca PLUS Workspace",frame))bar->Refresh(false);
        if(index==PlusTheme::Toolbar || index==8 || index==9 || index==10 || index==11 || index<0)
            if(auto* tabs=wxWindow::FindWindowByName("Orca PLUS Tabs",frame))tabs->Refresh(false);
        if(index==17 || index==18 || index<0){
            if(auto* p=wxGetApp().plater())if(auto* canvas=p->get_current_canvas3D()){
                canvas->set_as_dirty();
                canvas->request_extra_frame();
            }
        }
        if(index<0 || index==20 || index==30 || (index>=24 && index<=28))frame->Refresh(false);
    }
    int elapsed() const {
        return int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-started).count());
    }
    void tick(wxTimerEvent&) {
        const int ms=elapsed();
        if(ms>=2000 || !IsShownOnScreen()){stop();return;}
        const int next=(ms/500)%2==0?selected:-1;
        if(PlusTheme::highlight!=next){
            PlusTheme::highlight=next;
            refreshWindows(selected);
        }
        Refresh(false);
    }

    // Render the same scaled artwork and the two independent gradients.
    void splash(wxGraphicsContext& g,double x,double y,double h,double pulse) {
        const int w=int(h*390/480);
        auto* bitmap=icons.load_svg("splash_logo",w,int(h));
        if(!bitmap || !bitmap->IsOk())return;
        wxImage image=bitmap->ConvertToImage();
        const auto start=PlusTheme::color(PlusTheme::SplashGlow),end=PlusSplashGlow::right();
        const auto left=PlusSplashGlow::outerLeft(),right=PlusSplashGlow::outerRight();
        g.SetPen(*wxTRANSPARENT_PEN);
        for(int j=FromDIP(9);j>0;--j){
            int alpha=int((20+18*pulse)*(1.-double(j)/FromDIP(10)));
            g.SetBrush(g.CreateLinearGradientBrush(x,0,x+w,0,
                wxColour(left.Red(),left.Green(),left.Blue(),alpha),wxColour(right.Red(),right.Green(),right.Blue(),alpha)));
            g.DrawRoundedRectangle(x-j,y-j,w+2*j,h+2*j,j+2);
        }
        for(int i=image.GetWidth()/2;i<image.GetWidth();++i){
            const auto t=std::clamp((double(i)/image.GetWidth()-.52)/.36,0.,1.);
            auto mix=[t](int a,int b){return int(a+(b-a)*t);};
            for(int j=int(image.GetHeight()*.37);j<image.GetHeight();++j){
                if(image.GetRed(i,j)>image.GetGreen(i,j)+35)
                    image.SetRGB(i,j,mix(start.Red(),end.Red()),mix(start.Green(),end.Green()),mix(start.Blue(),end.Blue()));
            }
        }
        g.DrawBitmap(wxBitmap(image),x,y,w,h);
    }

    void paint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
        dc.Clear();
        const int width=GetClientSize().x,height=GetClientSize().y;
        if(width<FromDIP(240) || height<FromDIP(50))return;
        auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc));
        if(!gc)return;
        auto& g=*gc;
        auto c=[](int i){return PlusTheme::color(i);};
        const int i=selected;
        const double pulse=i<0?0.:.5+.5*std::cos(elapsed()*.0062831853);
        const auto [color,end]=themeColors(i<0?PlusTheme::Accent:i);
        const int gap=FromDIP(7),h=FromDIP(30),y=height/2;
        const int x=std::min(width/3,FromDIP(172));
        const int menuW=std::min(width/5,FromDIP(118)),menuX=width-gap-menuW,w=menuX-gap-x;
        auto box=[&](int a,int b,int dx,int dy,int r,const wxColour& l,const wxColour& z){
            g.SetPen(*wxTRANSPARENT_PEN);
            g.SetBrush(g.CreateLinearGradientBrush(a,0,a+dx,0,l,z));
            g.DrawRoundedRectangle(a,b,dx,dy,r);
        };
        auto text=[&](const wxString& str,int a,int b,const wxColour& ink,bool center=false){
            g.SetFont(GetFont(),ink);
            double tw=0.,th=0.;
            g.GetTextExtent(str,&tw,&th);
            g.DrawText(str,center?a-tw/2:a,b-th/2);
        };
        box(0,0,width,height,gap,wxColour("#1D1D21"),wxColour("#1D1D21"));
        const auto title=i<0?_L("Live preview"):themeLabel(i);
        text(title,FromDIP(12),y-FromDIP(10),*wxWHITE);
        wxString info=i<0?_L("Choose a color"):color.GetAsString(wxC2S_HTML_SYNTAX);
        if(i>=0 && end.IsOk())info+=" - "+end.GetAsString(wxC2S_HTML_SYNTAX);
        text(info,FromDIP(12),y+FromDIP(10),wxColour("#BDBDC8"));

        // A permanent miniature dropdown: never open a real flyout over the picker.
        const int pad=FromDIP(3);
        box(menuX,gap,menuW,height-2*gap,gap,c(5),c(5));
        auto ink=[](const wxColour& bg){return bg.GetLuminance()>.5?*wxBLACK:*wxWHITE;};
        text(_L("Menu"),menuX+gap,(y+gap)/2,ink(c(5)));
        g.SetPen(wxPen(ink(c(5)),FromDIP(1)));
        const int arrowX=menuX+menuW-2*gap,arrowY=(y+gap)/2;
        g.StrokeLine(arrowX-pad,arrowY-pad/2,arrowX,arrowY+pad/2);
        g.StrokeLine(arrowX,arrowY+pad/2,arrowX+pad,arrowY-pad/2);
        box(menuX+pad,y,menuW-2*pad,height-y-gap-pad,gap-pad,c(3),c(4));
        text(_L_CONTEXT("Open","Orca PLUS menu preview"),menuX+menuW/2,y+(height-y-gap-pad)/2,ink(c(3)),true);

        if(i==PlusTheme::SplashGlow || i==PlusSplashGlow::Outer){
            int size=height-FromDIP(22);
            splash(g,x+(w-int(size*390/480))/2,FromDIP(11),size,pulse);
        }else if(i>=24 && i<=28){
            box(x,gap,w*2/3,y-gap,gap,c(24),c(25));
            text("Orca PLUS",x+w/3,(y+gap)/2,c(26),true);
            box(x+w/3,y+1,w*2/3,y-gap,gap,c(27),c(27));
            text("My message",x+w*2/3,y+(y-gap)/2,c(28),true);
        }else if(i>=31 && i<=33){
            box(x,gap,w,height-2*gap,gap,c(31),c(31));
            for(int j=1;j<=6;++j){
                int py=gap+(height-2*gap)*j/7;
                g.SetPen(wxPen(c(32),FromDIP(2)));
                g.StrokeLine(x+2*gap,py,x+w-2*gap,py);
                g.SetPen(*wxTRANSPARENT_PEN);
                g.SetBrush(wxBrush(c(33)));
                g.DrawEllipse(x+(j%2?w-2*gap:2*gap)-gap/2,py-gap/2,gap,gap);
            }
        }else if(i==17 || i==18){
            g.SetBrush(g.CreateLinearGradientBrush(x,gap,x,height-gap,c(17),c(18)));
            g.DrawRoundedRectangle(x,gap,w,height-2*gap,gap);
        }else if(i==20 || i==30 || i==7 || i==19){
            box(x,gap,w,height-2*gap,gap,c(5),c(5));
            box(x,gap,w,y-gap,gap,c(20),c(20));
            text("Process",x+gap*2,(y+gap)/2,*wxWHITE);
            text("Layer height",x+gap*2,y+(y-gap)/2,c(7));
            box(x+w*2/3,y+2,w/3-gap,y-gap-4,gap,c(19),c(19));
            text("0.20",x+w*5/6,y+(y-gap)/2,*wxWHITE,true);
            g.SetPen(wxPen(c(30),FromDIP(1)));
            g.SetBrush(*wxTRANSPARENT_BRUSH);
            g.DrawRoundedRectangle(x,gap,w,height-2*gap,gap);
        }else{
            // The active tab meets the toolbar with the same fill, as in the main window.
            const bool tabs=i==PlusTheme::TabBar || i==PlusTheme::Toolbar;
            const int barY=tabs?y-FromDIP(9):gap;
            if(tabs){
                box(x,gap,w,height-2*gap,gap,c(8),c(8));
                box(x+gap,gap+pad,w/2-gap,barY-gap+pad,pad,c(9),c(9));
                text("Printer 1",x+w/4,(gap+pad+barY)/2,ink(c(9)),true);
                text("Printer 2",x+w*3/4,(gap+pad+barY)/2,ink(c(8)),true);
            }
            box(x,barY,w,height-gap-barY,gap,c(0),c(0));
            const int buttonY=(barY+height-gap)/2;
            auto button=[&](int j,const char* name,int a,int b,int glow=-1){
                const int bw=(w-gap*4)/3,px=x+gap+j*(bw+gap);
                if(glow==PlusStepSlider::glowIndex){
                    PlusStepSlider::drawGlow(g,px,buttonY-h/2,bw,h,c(glow));
                }else if(glow>=0){
                    g.SetBrush(*wxTRANSPARENT_BRUSH);
                    const auto col=c(glow);
                    for(int d=1;d<=gap;++d){
                        g.SetPen(wxPen(wxColour(col.Red(),col.Green(),col.Blue(),int(125*(1.-double(d)/gap))),1));
                        g.DrawRoundedRectangle(px-d,buttonY-h/2-d,bw+2*d,h+2*d,h/2+d);
                    }
                }
                box(px,buttonY-h/2,bw,h,h/2,c(a),c(b));
                const auto labelColor=a==1?c(21):a==2?c(22):ink(c(a));
                text(name,px+bw/2,buttonY,labelColor,true);
            };
            if((i>=0 && i<=4) || (i>=21 && i<=23)){
                button(0,"Add",1,1);
                button(1,"Move",2,2,23);
                button(2,"Device",3,4,PlusStepSlider::glowIndex);
            }else{
                const int bw=(w-gap*4)/3;
                const bool previewGlow=i==PlusStepSlider::glowIndex;
                const wxRect track(x+gap+(previewGlow?bw+gap:0),buttonY-h/2,2*bw+gap,h);
                const bool editing=i==PlusTheme::Slider || i==PlusTheme::SliderOff || i==PlusStepSlider::glowIndex;
                const int state=editing?(elapsed()/600)%3:0;
                const bool view=state==2;
                const auto bg=c(PlusTheme::SliderOff);
                const auto activeInk=ink(c(PlusTheme::Slider));
                box(track.x,track.y,track.width,h,h/2,bg,bg);
                PlusStepSlider::drawThumb(g,track,view?1.:0.);
                text("Prepare",track.x+track.width/4,buttonY,view?PlusStepSlider::prepareInk(bg,pulse):activeInk,true);
                text(state?"View":"Slice",track.x+3*track.width/4,buttonY,view?activeInk:PlusTheme::sliceInk(bg,pulse),true);
                if(previewGlow) button(0,"Device",3,4,PlusStepSlider::glowIndex);
                else button(2,"Print",14,15,6);
            }
        }
        if(i>=0){
            g.SetBrush(*wxTRANSPARENT_BRUSH);
            g.SetPen(wxPen(wxColour(color.Red(),color.Green(),color.Blue(),int(50+195*pulse)),FromDIP(2)));
            g.DrawRoundedRectangle(1,1,width-2,height-2,gap);
        }
    }

public:
    explicit ThemePreview(wxWindow* parent):wxPanel(parent,wxID_ANY){
        SetName("Orca PLUS theme preview");
        SetMinSize(FromDIP(wxSize(420,80)));
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT,&ThemePreview::paint,this);
        Bind(wxEVT_TIMER,&ThemePreview::tick,this,timer.GetId());
    }
    ~ThemePreview() override {
        if(selected>=0)PlusTheme::highlight=-1;
    }
    void flash(int i){
        selected=PlusTheme::highlight=i;
        started=Clock::now();
        if(!timer.IsRunning())timer.Start(40);
        refreshWindows(i);
        Refresh(false);
    }
    void stop(){
        timer.Stop();
        selected=PlusTheme::highlight=-1;
        refreshWindows(-1);
        Refresh(false);
    }
};
}