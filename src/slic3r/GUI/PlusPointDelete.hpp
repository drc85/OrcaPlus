#pragma once
#include "imgui.h"
namespace Slic3r::GUI {
inline void drawPointDelete(ImDrawList* dl, ImVec2 c,float s){
    auto p=[&](float x,float y){return ImVec2(c.x+x*s,c.y+y*s);};
    dl->AddCircleFilled(c,9*s,IM_COL32(210,52,68,255),20);
    dl->AddRect(p(-3,-2),p(3,5),IM_COL32_WHITE,s,0,1.2f*s);
    dl->AddLine(p(-5,-4),p(5,-4),IM_COL32_WHITE,1.3f*s);
    dl->AddLine(p(-2,-5.5f),p(2,-5.5f),IM_COL32_WHITE,s);
    for(int x:{-1,1})dl->AddLine(p(x,0),p(x,3),IM_COL32_WHITE,s);
}
}
