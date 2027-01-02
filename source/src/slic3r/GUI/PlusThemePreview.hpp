#pragma once
#include "PlusSplashGlow.hpp"
#include "PlusThemeEvents.hpp"
#include "BitmapCache.hpp"
#include "MainFrame.hpp"
#include "Plater.hpp"
#include "GLCanvas3D.hpp"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/timer.h>
#include <chrono>
#include <cmath>

namespace Slic3r::GUI::PlusPrefs {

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
        if(index==8 || index==9 || index==10 || index==11 || index<0)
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
        const auto color=i<0?c(3):i==PlusSplashGlow::Outer?PlusSplashGlow::outerLeft():c(i);
        const int x=std::min(width/2,FromDIP(200)),w=width-x-FromDIP(12),y=height/2;
        const int gap=FromDIP(7),h=FromDIP(30);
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
        wxString title=i<0?"Live preview":i==PlusSplashGlow::Outer?"Outer splash glow":PlusTheme::names[i];
        text(title,FromDIP(12),y-FromDIP(10),*wxWHITE);
        wxString info=i<0?wxString("Choose a color"):color.GetAsString(wxC2S_HTML_SYNTAX);
        if(i==PlusTheme::SplashGlow || i==PlusSplashGlow::Outer){
            const auto last=i==PlusSplashGlow::Outer?PlusSplashGlow::outerRight():PlusSplashGlow::right();
            info+=" - "+last.GetAsString(wxC2S_HTML_SYNTAX);
        }
        text(info,FromDIP(12),y+FromDIP(10),wxColour("#BDBDC8"));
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
        }else if(i==20 || i==30 || i==5 || i==7 || i==19){
            box(x,gap,w,height-2*gap,gap,c(5),c(5));
            box(x,gap,w,y-gap,gap,c(20),c(20));
            text("Process",x+gap*2,(y+gap)/2,*wxWHITE);
            text("Layer height",x+gap*2,y+(y-gap)/2,c(7));
            box(x+w*2/3,y+2,w/3-gap,y-gap-4,gap,c(19),c(19));
            text("0.20",x+w*5/6,y+(y-gap)/2,*wxWHITE,true);
            g.SetPen(wxPen(c(30),FromDIP(1)));
            g.SetBrush(*wxTRANSPARENT_BRUSH);
            g.DrawRoundedRectangle(x,gap,w,height-2*gap,gap);
        }else if(i==8 || i==9){
            box(x,gap,w,height-2*gap,gap,c(8),c(8));
            box(x+gap,y-h/2,w/2-gap,h,gap,c(9),c(9));
            text("Printer 1",x+w/4,y,*wxWHITE,true);
            text("Printer 2",x+w*3/4,y,*wxWHITE,true);
        }else{
            box(x,gap,w,height-2*gap,gap,c(0),c(0));
            auto button=[&](int j,const char* name,int a,int b,int glow=-1){
                const int bw=(w-gap*4)/3,px=x+gap+j*(bw+gap);
                if(glow>=0){
                    g.SetBrush(*wxTRANSPARENT_BRUSH);
                    const auto col=c(glow);
                    for(int d=1;d<=gap;++d){
                        g.SetPen(wxPen(wxColour(col.Red(),col.Green(),col.Blue(),int(125*(1.-double(d)/gap))),1));
                        g.DrawRoundedRectangle(px-d,y-h/2-d,bw+2*d,h+2*d,h/2+d);
                    }
                }
                box(px,y-h/2,bw,h,h/2,c(a),c(b));
                text(name,px+bw/2,y,a==1?c(21):a==2?c(22):*wxBLACK,true);
            };
            if((i>=0 && i<=4) || (i>=21 && i<=23)){
                button(0,"Add",1,1);
                button(1,"Move",2,2,23);
                button(2,"Device",3,4);
            }else{
                button(0,"Prepare",10,11,16);
                button(1,"Preview",12,13);
                button(2,"Print",14,15,6);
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
        SetMinSize(FromDIP(wxSize(330,76)));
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