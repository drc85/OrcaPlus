#include "slic3r/GUI/OrcaPlusVersion.hpp"
#include "slic3r/GUI/Widgets/SplashScreen.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include <wx/dc.h>
#include <wx/timer.h>
#include "nanosvg/nanosvg.h"
#include "nanosvg/nanosvgrast.h"
#include <cmath>
#include <memory>
#include <chrono>
#include <wx/dcclient.h>
#include <wx/gdicmn.h>
#include <wx/event.h>
#include <wx/frame.h>
#include <wx/image.h>
#include <wx/string.h>
#include <wx/panel.h>
#include <wx/tokenzr.h>
#ifdef __WXMSW__
#include "../OrcaPlusShadow.hpp"
#include <thread>
#include <atomic>
#include <wx/dcmemory.h>
#endif

#if defined(__WXGTK__)
#include "slic3r/GUI/LinuxDisplayBackend.hpp"
#endif

namespace Slic3r {
namespace GUI {

namespace {

// wxSplashScreen only takes the size of its bitmap: every pixel is painted by on_paint.
wxBitmap blank_canvas(const wxSize& size)
{
    return wxBitmap(size.GetWidth() > 0 && size.GetHeight() > 0 ? size : wxSize(480, 480));
}

// The action line is a whole sentence and the window is one splash wide, so it may take two
// lines; the rest is cut, because the same message is in the log and in the failure box.
std::vector<wxString> wrap_action_text(wxDC& dc, const wxString& text, int max_width)
{
    std::vector<wxString> lines;
    wxString              current;
    wxStringTokenizer     tokens(text, " ");
    while (tokens.HasMoreTokens()) {
        const wxString word      = tokens.GetNextToken();
        const wxString candidate = current.empty() ? word : current + " " + word;
        if (!current.empty() && max_width > 0 && dc.GetTextExtent(candidate).GetWidth() > max_width) {
            lines.push_back(current);
            current = word;
        } else {
            current = candidate;
        }
    }
    if (!current.empty())
        lines.push_back(current);

    if (lines.size() > 2) {
        lines.resize(2);
        lines.back() += "...";
    }
    // One word can be wider than the window: a path, a URL, a message without spaces.
    for (wxString& line : lines) {
        if (max_width <= 0 || dc.GetTextExtent(line).GetWidth() <= max_width)
            continue;
        while (line.length() > 1 && dc.GetTextExtent(line + "...").GetWidth() > max_width)
            line.RemoveLast();
        line += "...";
    }
    return lines;
}

void scale_font(wxFont& font, float scale, const wxWindow* window, SplashArt::FontScaler scaler)
{
    if (scaler != nullptr) {
        scaler(font, scale, window);
        return;
    }
    font.Scale(scale);
}

// Scales the version font for `window`, once, before the window paints.
void prepare_splash_art(SplashArt& art, const wxWindow* window)
{
    // Only the version line is scaled: it is the one piece of larger type.
    scale_font(art.version_font, 1.65f, window, art.scaler);
}

#ifdef __WXMSW__
// All wx objects stay on the GUI thread. The worker only blits precomposited
// pixels into the logo strip while startup blocks the wx event loop.
struct SplashPulse {
    std::atomic<bool> stop{false};
    std::thread worker;
    ~SplashPulse(){shutdown();}
    void shutdown(){
        stop.store(true);
        if(worker.joinable())worker.join();
    }
    void start(wxWindow& target,const wxImage& low,const wxImage& high){
        if(worker.joinable()||!low.IsOk()||!high.IsOk()||stop.load())return;
        const int width=low.GetWidth(),height=low.GetHeight();
        const HWND hwnd=(HWND)target.GetHandle();
        std::vector<unsigned char> pixels(width*height*4);
        struct Channel {int index,first,delta;};
        std::vector<Channel> changes;
        for(int i=0;i<width*height;++i)for(int c=0;c<3;c++){
            int idx=4*i+2-c,first=low.GetData()[3*i+c],last=high.GetData()[3*i+c];
            pixels[idx]=first;
            if(first!=last)changes.push_back({idx,first,last-first});
        }
        try{
            worker=std::thread([this,hwnd,width,height,data=std::move(pixels),anim=std::move(changes)]() mutable {
                BITMAPINFO info{};
                auto& hdr=info.bmiHeader;
                hdr.biSize=sizeof(hdr);hdr.biWidth=width;hdr.biHeight=-height;
                hdr.biPlanes=1;hdr.biBitCount=32;hdr.biCompression=BI_RGB;
                while(!stop.load()&&::IsWindow(hwnd)){
                    if(::IsWindowVisible(hwnd)){
                        auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
                        double t=.5-.5*std::cos((ms%1800)*6.28318530718/1800.);
                        for(auto& c:anim)data[c.index]=static_cast<unsigned char>(c.first+t*c.delta);
                        if(HDC dc=::GetDCEx(hwnd,nullptr,DCX_CACHE|DCX_CLIPSIBLINGS|DCX_CLIPCHILDREN)){
                            ::SetDIBitsToDevice(dc,0,0,width,height,0,0,0,height,data.data(),&info,DIB_RGB_COLORS);
                            ::ReleaseDC(hwnd,dc);
                        }
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(25));
                }
            });
        }catch(const std::system_error&){ /* The GUI timer still paints the logo. */ }
    }
};
#endif

// Paints `art` into `dc`, which covers `target`. `action_text` sits under the version line,
// and `progress` (0 to 100) fills the bar along the bottom edge.
void paint_splash(wxWindow& target, wxDC& dc, const SplashArt& art, const wxString& action_text, int progress,bool startup=false)
{
    const wxSize c_sz = target.GetClientSize();

    dc.SetBackground(wxBrush(wxColour("#1D1D21")));
    dc.Clear();


    wxRect rc = wxRect(0, 0, c_sz.GetWidth(), 0);
    dc.SetTextForeground(wxColour("#F6F6FA"));

    static const char drc[]=R"DRC(<?xml version="1.0" encoding="UTF-8"?>
<svg width="903.17" height="157.32" id="Layer_2" data-name="Layer 2" xmlns="http://www.w3.org/2000/svg" viewBox="0 0 903.17 157.32">
  
  <g id="Layer_1-2" data-name="Layer 1">
    <g>
      <path fill="#ffffff" d="M343.84.3l-241.83-.3,9.17,11.96L0,156.38l220.98.13,32.74-14.62L353.02,12.25l-9.17-11.96h0ZM157.19,134.99l-38.98-.05L205.82,21.57l38.57.05-87.2,113.37Z"/>
      <path fill="#ffffff" d="M571.04,69.4l-18.34-1.11,46.5-14.87,28.79-40.01-9.17-12.09-241.2-.3,9.17,12.09-110.77,143.61,101.53.12,45.89-59.67,46.29-9.99-53.61,69.7,100.69.12,60.7-78.38-6.46-9.24v.02ZM490.78,60.07l-46.49,10.12,36.71-47.73,38.36.05s-28.58,37.56-28.58,37.56Z"/>
      <polygon fill="#ffffff" points="707.14 135.67 668.37 135.62 755.56 22.39 794.34 22.44 758.08 70.58 859.63 70.7 903.17 13.2 894 1.25 651.96 .95 661.13 12.91 562.25 142.01 575.8 157.09 765.71 157.32 801.16 145.96 835.08 101.57 733.33 101.44 707.14 135.67"/>
    </g>
  </g>
</svg>)DRC";
    const int w=target.FromDIP(82),h=target.FromDIP(15),pad=target.FromDIP(11);
    const int width=c_sz.x, height=int(c_sz.y*.82);
    static wxImage dim,bright;
    static wxBitmap still;
    if(width<1||height<1)return;
    if(!still.IsOk()||still.GetWidth()!=width||still.GetHeight()!=height){
        wxBitmap base(width,height,24);
        {
            wxMemoryDC canvas(base);
            canvas.SetBackground(wxBrush(wxColour("#1D1D21")));canvas.Clear();
            if(art.logo.IsOk()){
                if(art.logo.GetWidth()==width)canvas.DrawBitmap(art.logo,0,0,true);
                else canvas.DrawBitmap(wxBitmap(art.logo.ConvertToImage().Scale(width,c_sz.y,wxIMAGE_QUALITY_HIGH)),0,0,true);
            }
            auto label=[&](wxString text,int size,double center,bool bold,wxColour ink){
                auto font=art.action_font;
                font.SetPixelSize(wxSize(0,target.FromDIP(size)));
                if(bold)font.SetWeight(wxFONTWEIGHT_BOLD);
                canvas.SetFont(font);canvas.SetTextForeground(ink);
                auto extent=canvas.GetTextExtent(text);
                canvas.DrawText(text,(width-extent.x)/2,int(center*c_sz.y)-extent.y/2);
            };
            label(Slic3r::GUI::plusVersionLabel,17,.685,true,wxColour("#FFF4F2"));
            label(wxString::FromUTF8(plusBaseVersion()),11,.728,false,wxColour("#FFAD83"));
            auto byFont=art.action_font.Bold();
            byFont.SetPixelSize(wxSize(0,target.FromDIP(9)));
            canvas.SetFont(byFont);
            canvas.SetTextForeground(*wxWHITE);
            auto by=canvas.GetTextExtent("BY");
            canvas.DrawText("BY",(width-w)/2+target.FromDIP(5)-by.x,int(.773*c_sz.y)-by.y/2);
        }
        dim=base.ConvertToImage();
        wxImage accent(width,height),letter(width,height);
        for(int j=0;j<width*height;j++){
            auto* p=dim.GetData()+3*j;
            unsigned char a=j/width<int(c_sz.y*.63)&&p[0]>p[1]+35?255:0;
            unsigned char l=j/width>=int(c_sz.y*.63)?static_cast<unsigned char>(std::clamp((int(p[0])-29)*255/226,0,255)):0;
            std::fill_n(accent.GetData()+3*j,3,a);std::fill_n(letter.GetData()+3*j,3,l);
        }
        auto inner=accent.Blur(target.FromDIP(7));
        auto mark=accent.Copy();
        // The lower-right accent is the plus. Measure its actual bounds in
        // the scaled artwork so the gradient spans the entire glyph at any DPI.
        int plusLeft=width,plusRight=0;
        for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
            if(x<width*.50 || y<c_sz.y*.37) {
                mark.SetRGB(x,y,0,0,0);
            } else if(mark.GetData()[3*(y*width+x)]) {
                plusLeft=std::min(plusLeft,x);
                plusRight=std::max(plusRight,x);
            }
        }
        const auto outer=mark.Blur(target.FromDIP(15)).Blur(target.FromDIP(10));
#ifdef __WXMSW__
        const wxColour from=PlusTheme::color(PlusTheme::SplashGlow);
        const wxColour to=PlusSplashGlow::right();
#else
        const wxColour from("#FF7725"),to("#F77E9E");
#endif
        const int leftRGB[3]={from.Red(),from.Green(),from.Blue()};
        const int rightRGB[3]={to.Red(),to.Green(),to.Blue()};
        std::vector<std::array<unsigned char,3>> gradient(width);
        for(int x=0;x<width;++x){
            const double t=std::clamp(double(x-plusLeft)/std::max(1,plusRight-plusLeft),0.,1.);
            for(int ch=0;ch<3;++ch)
                gradient[x][ch]=static_cast<unsigned char>(std::lround((1.-t)*leftRGB[ch]+t*rightRGB[ch]));
        }
        auto halo=letter.Blur(target.FromDIP(3));
        bright=dim.Copy();
        for(int j=0;j<width*height;++j){
            auto* p=dim.GetData()+3*j;
            auto* q=bright.GetData()+3*j;
            const auto &tint=gradient[j%width];
            if(mark.GetData()[3*j]){
                // Keep antialiasing on the SVG outline and pulse toward a
                // brighter version of the same orange-to-pink gradient.
                const double a=std::clamp((int(p[0])-29)/226.,0.,1.);
                for(int ch=0;ch<3;ch++){
                    const double bg=ch==2?33.:29.;
                    p[ch]=static_cast<unsigned char>(bg+(tint[ch]-bg)*a);
                    q[ch]=static_cast<unsigned char>(bg+(tint[ch]+(255.-tint[ch])*.14-bg)*a);
                }
            }else if(!accent.GetData()[3*j] && outer.GetData()[3*j]){
                // Keep the white whale clean where the new, closer plus overlaps it.
                const double background=std::clamp((245.-p[1])/216.,0.,1.);
                const double k=background*std::min(.82,outer.GetData()[3*j]/135.);
                for(int ch=0;ch<3;ch++){
                    q[ch]=static_cast<unsigned char>(p[ch]+(tint[ch]-p[ch])*k);
                    p[ch]=static_cast<unsigned char>(p[ch]+(tint[ch]-p[ch])*k*.32);
                }
            }else if(accent.GetData()[3*j]){
                double edge=std::min(1.,(255-inner.GetData()[3*j])/115.);
                double k=double(j%width)/width;
                p[0]=255;p[1]=100;p[2]=127;
                q[0]=255;q[1]=static_cast<unsigned char>(92+edge*(105-60*k));q[2]=static_cast<unsigned char>(82+80*k+32*edge);
            }else if(j/width>=int(c_sz.y*.63)&&j/width<int(c_sz.y*.75)){
                double light=halo.GetData()[3*j]/255.;
                double ink=letter.GetData()[3*j]/255.;
                double k=double(j%width)/width;
                q[0]=std::min(255,int(p[0]+light*160));
                q[1]=std::clamp(int(p[1]+light*45-ink*(40+46*k)),0,255);
                q[2]=std::clamp(int(p[2]+light*64-ink*(85-38*k)),0,255);
            }
        }
        std::vector<char> doc(drc,drc+sizeof(drc));
        std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> src(nsvgParse(doc.data(),"px",96.f),nsvgDelete);
        std::unique_ptr<NSVGrasterizer,decltype(&nsvgDeleteRasterizer)> raster(nsvgCreateRasterizer(),nsvgDeleteRasterizer);
        if(src&&src->width>0&&raster){
            std::vector<unsigned char> rgba(w*h*4);
            nsvgRasterize(raster.get(),src.get(),0,0,float(w)/src->width,rgba.data(),w,h,w*4);
            wxImage mask(w+pad*2,h+pad*2);
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                auto a=rgba[4*(y*w+x)+3];mask.SetRGB(x+pad,y+pad,a,a,a);
            }
            auto soft=mask.Blur(target.FromDIP(4));
            for(int y=0;y<mask.GetHeight();y++)for(int x=0;x<mask.GetWidth();x++){
                int dx=(width-mask.GetWidth())/2+target.FromDIP(9)+x,dy=int(.773*c_sz.y)-mask.GetHeight()/2+y;
                if(dx<0||dy<0||dx>=width||dy>=height)continue;
                double opacity=mask.GetRed(x,y)/255.,glow=std::min(1.,soft.GetRed(x,y)/75.);
                for(int channel=0;channel<3;channel++){
                    int idx=(dy*width+dx)*3+channel;
                    int tint=channel==0?255:channel==1?119:37;
                    dim.GetData()[idx]=static_cast<unsigned char>(opacity*228+(1-opacity)*dim.GetData()[idx]);
                    bright.GetData()[idx]=static_cast<unsigned char>(opacity*255+(1-opacity)*((1-glow)*bright.GetData()[idx]+glow*tint));
                }
            }
        }
        still=wxBitmap(bright);
    }
    dc.DrawBitmap(still,0,0,false);
#ifdef __WXMSW__
    if(startup){
        static std::weak_ptr<SplashPulse> active;
        if(active.expired()){
            auto pulse=std::make_shared<SplashPulse>();active=pulse;
            target.Bind(wxEVT_DESTROY,[pulse](wxWindowDestroyEvent& event){pulse->shutdown();event.Skip();});
            pulse->start(target,dim,bright);
        }
    }
#endif
    dc.SetFont(art.action_font);
    dc.SetTextForeground(wxColour("#CCCCD2"));
    const std::vector<wxString> action_lines =
        wrap_action_text(dc, action_text, c_sz.GetWidth() - 2 * target.FromDIP(16));
    const int line_h      = dc.GetTextExtent("X").GetHeight();
    const int band_bottom = c_sz.GetHeight() - art.progress_h - art.action_reserved_bottom;
    // The usual place, unless the lines would reach into the reserved strip below it.
    rc.y = std::max<int>(0, std::min<int>(c_sz.GetHeight() * 0.85,
                                          band_bottom - static_cast<int>(action_lines.size()) * line_h));
    for (const wxString& line : action_lines) {
        rc.height = line_h;
        dc.DrawLabel(line, rc, wxALIGN_CENTER);
        rc.y += line_h;
    }

    const wxRect progress_rc(0, c_sz.GetHeight() - art.progress_h, c_sz.GetWidth(), art.progress_h);

    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(art.palette.progress_background));
    dc.DrawRectangle(progress_rc);

    const int fill_width = progress_rc.GetWidth() * std::clamp(progress, 0, 100) * 0.01;
    if (fill_width > 0) {
        dc.SetBrush(wxBrush(wxColour("#FF997B")));
        dc.DrawRectangle(0, progress_rc.GetTop(), fill_width, art.progress_h);
    }
}

} // namespace

// ---------------------------------------------------------------------------
// SplashPanel
// ---------------------------------------------------------------------------

SplashPanel::SplashPanel(wxWindow* parent, const SplashArt& art)
    : wxPanel(parent, wxID_ANY), m_art(art), m_text(art.action_text)
{
    // Painted by on_paint, so the background must not be erased first.
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    SetBackgroundColour(m_art.palette.background);
    prepare_splash_art(m_art, this);
    Bind(wxEVT_PAINT, &SplashPanel::on_paint, this);
}

void SplashPanel::SetText(const wxString& text, int progress)
{
    const int new_progress = progress < 0 ? m_progress : std::clamp(progress, 0, 100);
    if (m_text == text && m_progress == new_progress)
        return;
    m_text     = text;
    m_progress = new_progress;
    Refresh();
    Update();
}

void SplashPanel::on_paint(wxPaintEvent&)
{
    wxPaintDC dc(this);

    // The art comes from another process, which may run at another DPI, and this panel can be
    // resized. The fitted copy is kept until the size changes, because the window repaints on
    // every progress step.
    const wxSize area = GetClientSize();
    if (m_fitted_size != area) {
        m_fitted_size = area;
        m_fitted_logo = m_art.logo;
        if (m_fitted_logo.IsOk() && area.GetWidth() > 0 && area.GetHeight() > 0 && m_fitted_logo.GetSize() != area)
            m_fitted_logo = wxBitmap(
                m_fitted_logo.ConvertToImage().Scale(area.GetWidth(), area.GetHeight(), wxIMAGE_QUALITY_HIGH));
    }

    SplashArt art = m_art;
    art.logo      = m_fitted_logo;
    paint_splash(*this, dc, art, m_text, m_progress);
}

// ---------------------------------------------------------------------------
// SplashScreen
// ---------------------------------------------------------------------------

SplashScreen::SplashScreen(const wxSize& size, const SplashArt& art, wxPoint pos)
    // No wxSPLASH_TIMEOUT: the splash is closed explicitly once MainFrame is shown. The
    // former 1500 ms auto-timeout closed it long before init finished, leaving a blank
    // window on screen during the slow load_presets and main-window phases.
    : wxSplashScreen(blank_canvas(size), wxSPLASH_CENTRE_ON_SCREEN, 0, nullptr, wxID_ANY, wxDefaultPosition,
                     wxDefaultSize,
#ifdef __APPLE__
                     wxBORDER_NONE | wxFRAME_NO_TASKBAR | wxSTAY_ON_TOP
#else
                     wxBORDER_NONE | wxFRAME_NO_TASKBAR
#endif // __APPLE__
                     )
    , m_art(art)
    , m_text(art.action_text)
{
    SetPosition(pos);
    CenterOnScreen();
#ifdef __WXMSW__
    Slic3r::GUI::PlusShadow::install(this,true);
#endif

#if defined(__WXGTK__)
    // Wayland keeps a decoration of its own unless the window says otherwise. This runs in
    // the constructor, before the first paint, as it always has.
    remove_wayland_titlebar(this);
#endif

    m_art.progress_h = FromDIP(m_art.progress_h);
    prepare_splash_art(m_art, this);

    m_window->Bind(wxEVT_PAINT, &SplashScreen::on_paint, this);
    m_window->Refresh();
    m_window->Update();
}

void SplashScreen::SetText(const wxString& text, int progress)
{
    const int new_progress = std::max(m_progress, std::clamp(progress, 0, 100));
    if (m_text == text && m_progress == new_progress)
        return;
    m_text     = text;
    m_progress = new_progress;
    m_window->Refresh();
    m_window->Update();
#ifdef __WXOSX__
    // Without this the splash is not updated under macOS.
    wxYield();
#endif
}

void SplashScreen::on_paint(wxPaintEvent&)
{
    wxPaintDC dc(m_window);
    paint_splash(*m_window, dc, m_art, m_text, m_progress,true);
}

} // namespace GUI
} // namespace Slic3r
