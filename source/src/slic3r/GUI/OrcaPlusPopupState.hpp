#pragma once
#include <wx/weakref.h>
#include <wx/window.h>
namespace Slic3r::GUI {
inline wxWeakRef<wxWindow> plusActiveChoice;
inline wxWindow* plusChoiceIn(wxWindow* owner){
    auto* choice=plusActiveChoice.get();
    if(!choice || choice->IsBeingDeleted() || !choice->IsShown())return nullptr;
    for(auto* w=choice;w;w=w->GetParent())if(w==owner)return choice;
    return nullptr;
}
}
