#pragma once
#include "libslic3r/PresetBundle.hpp"
#include "GUI_App.hpp"
#include <algorithm>
#include <cmath>
namespace Slic3r::GUI {
namespace PlusTheme {
inline constexpr const char* names[]={"Toolbar","Button","Hover","Accent left","Accent right","Menu","Print accent","Changed","Tab bar","Active tab","Prepare left","Prepare right","Preview left","Preview right","Print left","Print right","Button glow","Canvas top","Canvas bottom","Field hover","Window header","Tool icons","Tool accent","Tool glow","AI left","AI right","AI text","My bubble","My text","Splash glow","Window edge","Background","Toolpath","Blobs","Slider off"};
inline constexpr const char* keys[]={"plus_bar","plus_button","plus_hover","plus_left","plus_right","plus_menu","plus_print","plus_changed","plus_tabbar","plus_tab","plus_prep_l","plus_prep_r","plus_slice_l","plus_slice_r","plus_print_l","plus_print_r","plus_glow","plus_canvas_top","plus_canvas_bottom","plus_field_hover","plus_header","plus_tool_ink","plus_tool_accent","plus_tool_glow","plus_ai_left","plus_ai_right","plus_ai_text","plus_chat_self","plus_chat_ink","plus_splash_glow","plus_window_edge","plus_live_background","plus_live_path","plus_live_blobs","plus_slice_background"};
inline constexpr const char* defaults[]={"#38383D","#303034","#46464B","#FFAE7E","#F77E9E","#40444E","#39E2BF","#54CF86","#000000","#38383D","#FFAE7E","#F77E9E","#FFAE7E","#F77E9E","#65FF43","#008D91","#FF987E","#303034","#111310","#46464B","#303034","#FFFFFF","#FF996B","#FF706B","#FFAD75","#FA7C9C","#080808","#008D91","#FFFFFF","#FF7725","#FFAE7E","#17171C","#FFA064","#FF4282","#303034"};
inline constexpr int count=sizeof(keys)/sizeof(keys[0]);
enum { Toolbar=0, InactiveButton=1, Accent=3, Menu=5, TabBar=8, ActiveTab=9, Prepare=10, Slider=12,
       Print=14, Canvas=17, Assistant=24, SplashGlow=29, WindowEdge, LiveBackground, LivePath, LiveBlobs, SliderOff };
// Keep both stops in their original per-printer slots for saved themes and plugins.
inline constexpr int gradientEnd(int i){
    switch(i){
    case Accent: case Prepare: case Slider: case Print: case Canvas: case Assistant: return i+1;
    default: return -1;
    }
}
static_assert(count==SliderOff+1);
static_assert(sizeof(names)/sizeof(names[0])==count && sizeof(defaults)/sizeof(defaults[0])==count);
inline wxColour sliceInk(const wxColour& background, double pulse){
    // Scale green toward mint or deep green on mid-tone and saturated custom tracks.
    auto linear=[](int value){
        const double v=value/255.;
        return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);
    };
    const double light=.2126*linear(background.Red())+.7152*linear(background.Green())+.0722*linear(background.Blue());
    if(light>=.18){
        const double scale=std::min(1.,(light-.18)/.40);
        return wxColour(0, int(4+6*pulse+scale*(60+37*pulse)), int(2+scale*(23+20*pulse)));
    }
    const double mint=std::max(0.,(light-.05)/.13);
    auto channel=[mint](double v){return int(v+(255-v)*mint);};
    return wxColour(channel(61+46*pulse),channel(191+64*pulse),channel(99+51*pulse));
}
inline unsigned generation=0;
inline std::string key(int i){
    if(i==SplashGlow)return keys[i]; // Startup precedes printer selection.
    auto& bundle=wxGetApp().preset_bundle;
    if(!bundle || bundle->printers.get_presets().empty())return keys[i];
    auto& name=bundle->printers.get_selected_preset().name;
    uint64_t id=14695981039346656037ull;
    for(unsigned char c:name)id=(id^c)*1099511628211ull;
    return std::string(keys[i])+"_"+std::to_string(id);
}
// Runtime overrides are scoped to enabled PLUS capabilities. Never write them to a user's theme.
inline wxColour pluginColors[count];
inline wxColour color(int i);
inline wxColour storedColor(int i){
    if(i>=0&&i<count&&pluginColors[i].IsOk())return pluginColors[i];
    auto* cfg=wxGetApp().app_config;
    if(cfg){
        auto value=cfg->get("toolbar",key(i));
        if(value.empty())value=cfg->get("toolbar",keys[i]);
        if(value.size()==7&&value[0]=='#'){
            wxColour col(wxString::FromUTF8(value));if(col.IsOk())return col;
        }
    }
    // An uncustomized slider follows the inactive Device background, including live edits.
    if(i==SliderOff)return color(InactiveButton);
    return wxColour(defaults[i]);
}
// A picker may temporarily override a pair of channels for painting. This does not
// change the printer's palette, plugin overrides or the persistence epoch.
struct Preview {
    int index=-1;
    wxColour first, last;
};
inline Preview preview;
inline int highlight=-1;
inline wxColour color(int i){
    if(preview.index>=0){
        if(i==preview.index || (preview.index==Toolbar && i==ActiveTab))return preview.first;
        if(i==gradientEnd(preview.index))return preview.last;
    }
    return storedColor(i);
}
}
}