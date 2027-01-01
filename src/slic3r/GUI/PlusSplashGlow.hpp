#pragma once
#include "OrcaPlusTheme.hpp"

namespace Slic3r::GUI::PlusSplashGlow {
inline constexpr char rightKey[]="plus_splash_glow_right";
inline constexpr char defaultRight[]="#F77E9E";
inline wxColour right(){
    auto* cfg=wxGetApp().app_config;
    if(cfg){
        auto hex=cfg->get("toolbar",rightKey);
        if(hex.size()==7 && hex[0]=='#'){
            wxColour col(wxString::FromUTF8(hex));
            if(col.IsOk())return col;
        }
    }
    return wxColour(defaultRight);
}
}
