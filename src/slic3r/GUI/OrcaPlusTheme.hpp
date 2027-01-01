#pragma once
#include "libslic3r/PresetBundle.hpp"
#include "GUI_App.hpp"
namespace Slic3r::GUI {
namespace PlusTheme {
inline constexpr const char* names[]={"Toolbar","Button","Hover","Accent left","Accent right","Menu","Print accent","Changed","Tab bar","Active tab","Prepare left","Prepare right","Preview left","Preview right","Print left","Print right","Button glow","Canvas top","Canvas bottom","Field hover","Window header","Tool icons","Tool accent","Tool glow","AI left","AI right","AI text","My bubble","My text","Splash glow","Window edge","Background","Toolpath","Blobs"};
inline constexpr const char* keys[]={"plus_bar","plus_button","plus_hover","plus_left","plus_right","plus_menu","plus_print","plus_changed","plus_tabbar","plus_tab","plus_prep_l","plus_prep_r","plus_slice_l","plus_slice_r","plus_print_l","plus_print_r","plus_glow","plus_canvas_top","plus_canvas_bottom","plus_field_hover","plus_header","plus_tool_ink","plus_tool_accent","plus_tool_glow","plus_ai_left","plus_ai_right","plus_ai_text","plus_chat_self","plus_chat_ink","plus_splash_glow","plus_window_edge","plus_live_background","plus_live_path","plus_live_blobs"};
inline constexpr const char* defaults[]={"#38383D","#303034","#46464B","#FFAE7E","#F77E9E","#40444E","#39E2BF","#54CF86","#000000","#38383D","#FFAE7E","#F77E9E","#FFAE7E","#F77E9E","#65FF43","#008D91","#FF987E","#303034","#111310","#46464B","#303034","#FFFFFF","#FF996B","#FF706B","#FFAD75","#FA7C9C","#080808","#008D91","#FFFFFF","#FF7725","#FFAE7E","#17171C","#FFA064","#FF4282"};
inline constexpr int count=sizeof(keys)/sizeof(keys[0]);
enum { SplashGlow=29, WindowEdge, LiveBackground, LivePath, LiveBlobs };
static_assert(count==LiveBlobs+1);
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
    return wxColour(defaults[i]);
}
// A picker may temporarily override one channel for painting. This does not
// change the printer's palette, plugin overrides or the persistence epoch.
struct Preview {
    int index=-1;
    wxColour first, last;
};
inline Preview preview;
inline int highlight=-1;
inline wxColour color(int i){
    return i==preview.index && preview.first.IsOk() ? preview.first : storedColor(i);
}
}
}