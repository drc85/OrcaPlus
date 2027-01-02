#pragma once
namespace Slic3r::GUI::PlusStamp {
void off(const void*);
bool active(const void*);
bool button(const void*,bool,float size=0);
bool panel(const void*,bool,bool drawButton=true);
}
