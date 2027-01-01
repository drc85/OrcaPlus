#include "PlusSplashGlow.hpp"
#include <set>
#include <memory>
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#pragma comment(lib,"uxtheme.lib")
#pragma comment(lib,"comctl32.lib")
#pragma once
#include <wx/window.h>
#include <wx/eventfilter.h>
#include <wx/dialog.h>
#include <wx/frame.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/popupwin.h>
#include <cmath>
namespace Slic3r::GUI {
class PlusShadow {
    wxWindow* win;
    bool splash=false;
    int nativeDpi=96;
    int d(int n) const {return win?win->FromDIP(n):MulDiv(n,nativeDpi,96);}
public:
    explicit PlusShadow(wxWindow* w):win(w){}
    ~PlusShadow(){if(shade && ::IsWindow(shade)) ::DestroyWindow(shade);}
    void hide(){if(shade) ::ShowWindow(shade,SW_HIDE);}
    HWND shade=nullptr;
    wxSize shadeSize;
    int joinWidth=0;
    void join(int width) {
        if(width!=joinWidth) {joinWidth=width;shadeSize=wxSize(-1,-1);shadow();}
    }
    void shadow() {
        HWND hwnd=(HWND)win->GetHandle();
        if(!hwnd || !win->IsShown()) return;
        auto r=win->GetScreenRect();
        if(r.width<=0 || r.height<=0 || win->IsBeingDeleted()) return;
        apply(hwnd,r);
    }
    void apply(HWND hwnd,const wxRect& r) {
        if(!win)nativeDpi=::GetDpiForWindow(hwnd);
        const int edge=d(splash?42:12),w=r.width+2*edge,h=r.height+2*edge;
        if(!shade) shade=::CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
            L"STATIC",L"",WS_POPUP|WS_DISABLED,0,0,w,h,::GetWindow(hwnd,GW_OWNER),nullptr,::GetModuleHandleW(nullptr),nullptr);
        if(!shade) return;
        if(shadeSize!=r.GetSize()) {
            const bool dock=win && win->GetName()=="Orca PLUS Process";
            const int diameter=d(dock?30:12);
            HRGN region=::CreateRoundRectRgn(0,0,r.width+1,r.height+1,diameter,diameter);
            HRGN square=::CreateRectRgn(0,0,dock?diameter:joinWidth?d(9):0,dock?r.height:d(9));
            ::CombineRgn(region,region,square,RGN_OR);::DeleteObject(square);
            if(!::SetWindowRgn(hwnd,region,TRUE)) ::DeleteObject(region);
            BITMAPINFO info={};
            info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
            info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
            HDC dc=::CreateCompatibleDC(nullptr);
            void* buffer=nullptr;
            HBITMAP image=::CreateDIBSection(dc,&info,DIB_RGB_COLORS,&buffer,nullptr,0);
            if(image && buffer) {
                auto old=::SelectObject(dc,image);
                auto* pixels=static_cast<DWORD*>(buffer);
                const bool hint=!win || dynamic_cast<wxPopupWindow*>(win)!=nullptr;
                const wxColour halo=splash?PlusTheme::color(PlusTheme::SplashGlow):wxNullColour;
                const wxColour endHalo=splash?PlusSplashGlow::right():wxNullColour;
                const int glowRadius=d(38),shadowRadius=d(12),drop=d(4);
                for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
                    int radius=diameter/2,b=edge+radius;
                    int dx=std::max({b-x,0,x-w+b}),dy=std::max({b-y,0,y-h+b});
                    float weight=std::max(0.f,1.f-std::max(0.f,std::sqrt(float(dx*dx+dy*dy))-radius)/edge);
                    // The button is part of the header. Leave its whole lower edge clear.
                    if((dock && x<edge) || (joinWidth && y<edge && x<edge+joinWidth)) weight=0.f;
                    if(splash){
                        // Black shadow composited over a centered splash halo, premultiplied BGRA.
                        const int sy=std::max({b-y+drop,0,y-drop-h+b});
                        const float fall=std::max(0.f,1.f-std::max(0.f,std::sqrt(float(dx*dx+sy*sy))-radius)/shadowRadius);
                        const float dark=.51f*fall*fall;
                        const float t=std::clamp(1.f-std::max(0.f,std::sqrt(float(dx*dx+dy*dy))-radius)/glowRadius,0.f,1.f);
                        const float glow=.52f*t*t*(3.f-2.f*t)*(1.f-dark);
                        const float u=std::clamp(float(x-edge)/std::max(1,r.width-1),0.f,1.f);
                        auto channel=[u,glow](float a,float b){return DWORD((a+(b-a)*u)*glow+.5f);};
                        pixels[y*w+x]=(DWORD(255*(dark+glow)+.5f)<<24)|(channel(halo.Red(),endHalo.Red())<<16)|
                                      (channel(halo.Green(),endHalo.Green())<<8)|channel(halo.Blue(),endHalo.Blue());
                    }else pixels[y*w+x]=DWORD((hint?170:130)*weight*weight)<<24;
                }
                POINT zero={};SIZE size={w,h};BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
                ::UpdateLayeredWindow(shade,nullptr,nullptr,&size,dc,&zero,0,&blend,ULW_ALPHA);
                ::SelectObject(dc,old);
            }
            if(image) ::DeleteObject(image);
            ::DeleteDC(dc);shadeSize=r.GetSize();
        }
        if(!win && (::GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST))
            ::SetWindowPos(shade,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        ::SetWindowPos(shade,hwnd,r.x-edge,r.y-edge+(splash?0:d(4)),w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    static void install(wxWindow* w,bool halo=false) {
        auto fx=std::make_shared<PlusShadow>(w);fx->splash=halo;
        w->Bind(wxEVT_SHOW,[fx](wxShowEvent& e){e.Skip();if(e.IsShown()) fx->shadow();else fx->hide();});
        w->Bind(wxEVT_MOVE,[fx](wxMoveEvent& e){e.Skip();fx->shadow();});
        w->Bind(wxEVT_SIZE,[fx](wxSizeEvent& e){e.Skip();fx->shadow();});
        fx->shadow();
    }
};
// Keep native tooltip tracking, wrapping, keyboard support and lifetime intact.
struct PlusNativeHint {
    PlusShadow shadow{nullptr};
    bool placing=false;
    static void colors(HWND hwnd){
        ::SendMessageW(hwnd,TTM_SETTIPBKCOLOR,RGB(22,22,26),0);
        ::SendMessageW(hwnd,TTM_SETTIPTEXTCOLOR,RGB(242,242,245),0);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
        auto* hint=reinterpret_cast<PlusNativeHint*>(data);
        if(msg==WM_NCDESTROY){
            ::RemoveWindowSubclass(hwnd,proc,id);
            delete hint;
            return ::DefSubclassProc(hwnd,msg,wp,lp);
        }
        if(msg==WM_NCPAINT)return 0;
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT){
            int length=::GetWindowTextLengthW(hwnd);
            if(length>0){
                std::wstring text(size_t(length)+1,L'\0');
                int n=::GetWindowTextW(hwnd,text.data(),length+1);
                if(n>0){
                    PAINTSTRUCT ps{};
                    auto dc=msg==WM_PAINT?::BeginPaint(hwnd,&ps):reinterpret_cast<HDC>(wp);
                    RECT r{};::GetClientRect(hwnd,&r);
                    int saved=::SaveDC(dc);
                    ::SetDCBrushColor(dc,RGB(22,22,26));
                    ::FillRect(dc,&r,(HBRUSH)::GetStockObject(DC_BRUSH));
                    auto font=(HFONT)::SendMessageW(hwnd,WM_GETFONT,0,0);
                    if(font)::SelectObject(dc,font);
                    ::SetBkMode(dc,TRANSPARENT);::SetTextColor(dc,RGB(242,242,245));
                    int pad=::MulDiv(6,::GetDpiForWindow(hwnd),96);
                    ::InflateRect(&r,-pad,0);
                    RECT measure=r;
                    const UINT flags=DT_NOPREFIX|DT_WORDBREAK|DT_LEFT;
                    ::DrawTextW(dc,text.data(),n,&measure,flags|DT_CALCRECT);
                    r.top=std::max(0L,(r.bottom-measure.bottom)/2);
                    ::DrawTextW(dc,text.data(),n,&r,flags);
                    ::RestoreDC(dc,saved);
                    if(msg==WM_PAINT)::EndPaint(hwnd,&ps);
                    return 0;
                }
            }
        }
        if(msg==WM_SHOWWINDOW && !wp)hint->shadow.hide();
        if(msg!=WM_WINDOWPOSCHANGED && msg!=WM_THEMECHANGED)
            return ::DefSubclassProc(hwnd,msg,wp,lp);
        auto result=::DefSubclassProc(hwnd,msg,wp,lp);
        if(msg==WM_THEMECHANGED){colors(hwnd);return result;}
        if(!hint->placing){
            hint->placing=true;
            RECT rect{};
            if(!::IsWindowVisible(hwnd))hint->shadow.hide();
            else if(::GetWindowRect(hwnd,&rect) && rect.right>rect.left && rect.bottom>rect.top)
                hint->shadow.apply(hwnd,wxRect(rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top));
            hint->placing=false;
        }
        return result;
    }
    static BOOL CALLBACK install(HWND hwnd,LPARAM){
        wchar_t name[32]={};
        if(!GetClassNameW(hwnd,name,32) || _wcsicmp(name,L"tooltips_class32")!=0 ||
            (::GetWindowLongPtrW(hwnd,GWL_STYLE)&TTS_BALLOON))return TRUE;
        DWORD_PTR data=0;
        if(::GetWindowSubclass(hwnd,proc,1,&data))return TRUE;
        auto* hint=new PlusNativeHint;
        if(!::SetWindowSubclass(hwnd,proc,1,reinterpret_cast<DWORD_PTR>(hint))){delete hint;return TRUE;}
        ::SetWindowTheme(hwnd,L"",L"");
        colors(hwnd);
        int px=MulDiv(6,::GetDpiForWindow(hwnd),96);
        RECT margin={px,px/2,px,px/2};
        ::SendMessageW(hwnd,TTM_SETMARGIN,0,reinterpret_cast<LPARAM>(&margin));
        return TRUE;
    }
    static void discover(){
        ::EnumThreadWindows(::GetCurrentThreadId(),install,0);
    }
};
class PlusWindowStyle : public wxEventFilter {
    std::set<wxWindow*> seen;
    int FilterEvent(wxEvent& e) override {
        if(e.GetEventType()==wxEVT_ENTER_WINDOW) PlusNativeHint::discover();
        if(e.GetEventType()==wxEVT_DESTROY) seen.erase(dynamic_cast<wxWindow*>(e.GetEventObject()));
        if(e.GetEventType()!=wxEVT_SHOW || !static_cast<wxShowEvent&>(e).IsShown()) return Event_Skip;
        auto* w=dynamic_cast<wxWindow*>(e.GetEventObject());
        if(!w)return Event_Skip;
        auto* dialog=dynamic_cast<wxDialog*>(w);
        auto* frame=dynamic_cast<wxFrame*>(w);
        const bool secondary=frame && frame!=wxGetApp().GetTopWindow() && frame->HasFlag(wxCAPTION);
        if((!dialog && !secondary && !dynamic_cast<wxPopupWindow*>(w)) || !seen.insert(w).second)return Event_Skip;
        // The library owns its chrome. Keep its existing shadow only.
        const bool library=dialog && dialog->GetTitle()=="Library";
        if(dynamic_cast<wxPopupWindow*>(w) || (w->HasFlag(wxBORDER_NONE)&&!w->HasFlag(wxCAPTION))){
            PlusShadow::install(w);
            if(dialog && !library && !dialog->GetChildren().empty()){
                auto* bar=dynamic_cast<wxPanel*>(dialog->GetChildren().front());
                if(bar && bar->GetSize().y<=w->FromDIP(60) && bar->GetChildren().size()>=2){
                    auto* title=dynamic_cast<wxStaticText*>(bar->GetChildren().front());
                    auto* close=dynamic_cast<wxButton*>(bar->GetChildren().back());
                    if(title && close && (close->GetLabel()=="X" || close->GetLabel()==wxString(L"\u00D7"))){
                        auto headerColor=PlusTheme::color(20);
                        if(headerColor==wxColour("#303034"))headerColor=wxColour("#53535B");
                        bar->SetBackgroundColour(headerColor);
                        title->SetBackgroundColour(bar->GetBackgroundColour());
                        title->SetForegroundColour(*wxWHITE);
                        close->SetBackgroundColour(bar->GetBackgroundColour());
                        close->Bind(wxEVT_LEAVE_WINDOW,[close,headerColor](wxMouseEvent&){close->SetBackgroundColour(headerColor);close->Refresh();});
                        auto* accent=new wxPanel(bar,wxID_ANY,wxPoint(0,0),bar->FromDIP(wxSize(4,bar->ToDIP(bar->GetSize().y))));
                        accent->SetBackgroundColour(PlusTheme::color(PlusTheme::WindowEdge));
                        bar->Refresh();
                    }
                }
            }
        }
        else {
            static auto dwm=::LoadLibraryW(L"dwmapi.dll");
            using SetAttr=HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
            static auto attr=dwm?reinterpret_cast<SetAttr>(::GetProcAddress(dwm,"DwmSetWindowAttribute")):nullptr;
            if(attr) {
                auto c=PlusTheme::color(20);
                if(!library && c==wxColour("#303034"))c=wxColour("#53535B");
                auto accent=PlusTheme::color(PlusTheme::WindowEdge);
                COLORREF border=RGB(accent.Red(),accent.Green(),accent.Blue());
                if(!library)attr((HWND)w->GetHandle(),34,&border,sizeof(border));
                COLORREF header=RGB(c.Red(),c.Green(),c.Blue()),ink=c.GetLuminance()>.55?RGB(20,20,20):RGB(244,244,244);
                attr((HWND)w->GetHandle(),35,&header,sizeof(header));
                attr((HWND)w->GetHandle(),36,&ink,sizeof(ink));
                w->CallAfter([w,header,ink]{
                    if(!w->IsBeingDeleted() && w->GetHandle()){
                        attr((HWND)w->GetHandle(),35,&header,sizeof(header));
                        attr((HWND)w->GetHandle(),36,&ink,sizeof(ink));
                    }
                });
                DWORD on=2;attr((HWND)w->GetHandle(),2,&on,sizeof(on));attr((HWND)w->GetHandle(),33,&on,sizeof(on));}
        }
        return Event_Skip;
    }
public:
    PlusWindowStyle(){PlusNativeHint::discover();wxEvtHandler::AddFilter(this);}
    ~PlusWindowStyle(){wxEvtHandler::RemoveFilter(this);}
};
}
