#pragma once
#include "OrcaPlusTheme.hpp"

namespace Slic3r::GUI::PlusSplashGlow {
inline constexpr char rightKey[]="plus_splash_glow_right";
inline constexpr char defaultRight[]="#F77E9E";
inline constexpr char outerKey[]="plus_splash_outer_left";
inline constexpr char outerRightKey[]="plus_splash_outer_right";
// Global, like the logo gradient. Keep all existing per-printer indices stable.
inline constexpr int Outer = PlusTheme::count;
inline wxColour stored(const char* key,const wxColour& fallback) {
    auto* cfg=wxGetApp().app_config;
    if(cfg){
        const auto hex=cfg->get("toolbar",key);
        if(hex.size()==7 && hex[0]=='#'){
            wxColour col(wxString::FromUTF8(hex));
            if(col.IsOk())return col;
        }
    }
    return fallback;
}
inline wxColour right(){
    if (PlusTheme::preview.index==PlusTheme::SplashGlow)return PlusTheme::preview.last;
    return stored(rightKey,wxColour(defaultRight));
}
// Old themes used the same gradient for the logo and the window halo.
inline wxColour outerLeft(){
    if (PlusTheme::preview.index==Outer)return PlusTheme::preview.first;
    return stored(outerKey,PlusTheme::storedColor(PlusTheme::SplashGlow));
}
inline wxColour outerRight(){
    if (PlusTheme::preview.index==Outer)return PlusTheme::preview.last;
    return stored(outerRightKey,stored(rightKey,wxColour(defaultRight)));
}
}