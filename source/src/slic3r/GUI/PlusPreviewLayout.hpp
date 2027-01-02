#pragma once
#include <imgui/imgui_internal.h>
namespace Slic3r::GUI {
inline thread_local ImGuiContext* movesContext=nullptr;
inline thread_local int movesFrame=-1;
inline thread_local ImVec2 movesTopRight;
// All dimensions are canvas pixels. Reserve the legend column even when the
// viewer has no data yet, so the progress card stays in the warning stack.
inline float plusMovesLeft(float edge,float scale){
    return std::min(edge*.28f,std::max(std::min(190.f*scale,edge*.24f),edge*.205f));
}
inline float plusMovesRight(float edge,float scale){
    return std::max(edge*.65f,edge-94.f*scale);
}
inline float plusNoticeRight(float width,float scale){
    float edge=width-std::min(width*.40f,365.f*scale);
    if(auto* legend=ImGui::FindWindowByName("Legend");legend && legend->Active && legend->Pos.x>0)
        edge=legend->Pos.x-5.f*scale;
    return plusMovesRight(edge,scale)-64.f*scale;
}
inline float plusPreviewEdge(float width,float scale){
    float edge=width;
    for(auto name:{"Legend","G-code"}){
        auto* panel=ImGui::FindWindowByName(name);
        if(panel && panel->Active && panel->Pos.x>0)edge=std::min(edge,panel->Pos.x);
    }
    return std::max(width*.25f,edge-5.f*scale);
}
}
