#pragma once
#include "OrcaPlusTheme.hpp"
#include <wx/graphics.h>
#include <cstdint>

namespace Slic3r::GUI::PlusStepSlider {
inline constexpr int glowIndex=16;

struct Motion {
    int target=-1;
    double from=0.;
    std::uint64_t started=0;
    bool moving=false;

    // Normalized coordinates keep both ends aligned across DPI and width changes.
    double update(int next,std::uint64_t now){
        constexpr double duration=180.;
        const double t=double(now-started)/duration;
        if(t>=1.)moving=false;
        const double pos=moving ? from+(target-from)*t*t*(3.-2.*t) : target;
        if(next!=target){
            moving=pos>=0. && next>=0 && pos!=next;
            from=pos;
            started=now;
            target=next;
        }
        return moving?pos:target;
    }
};

inline wxColour prepareInk(const wxColour& background,double pulse){
    if(background.GetLuminance()>.5)return wxColour(int(68+42*pulse),int(45+30*pulse),0);
    return wxColour(222+int(33*pulse),170+int(62*pulse),35+int(54*pulse));
}

inline void drawGlow(wxGraphicsContext& g,double x,double y,double w,double h,const wxColour& glow){
    g.SetPen(*wxTRANSPARENT_PEN);
    // Filled translucent rings give a continuous falloff at fractional DPI.
    for(int j=6;j>=1;--j){
        const double d=h*j/40.;
        g.SetBrush(wxBrush(wxColour(glow.Red(),glow.Green(),glow.Blue(),8+(6-j)*13)));
        g.DrawRoundedRectangle(x-d,y-d,w+2*d,h+2*d,h*.5+d);
    }
}

inline void drawThumb(wxGraphicsContext& g,const wxRect& track,double position,bool hot=false){
    const double w=track.width*.5,h=track.height,x=track.x+w*position,y=track.y;
    drawGlow(g,x,y,w,h,PlusTheme::color(glowIndex));
    g.SetBrush(g.CreateLinearGradientBrush(x,y,x+w,y,PlusTheme::color(PlusTheme::Slider),PlusTheme::color(PlusTheme::Slider+1)));
    g.DrawRoundedRectangle(x,y,w,h,h*.5);
    if(hot){
        g.SetBrush(wxBrush(wxColour(255,255,255,42)));
        g.DrawRoundedRectangle(x,y,w,h,h*.5);
    }
}
}
