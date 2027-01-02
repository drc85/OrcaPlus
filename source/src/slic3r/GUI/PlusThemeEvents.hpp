#pragma once
#include <wx/event.h>
namespace Slic3r::GUI {
inline constexpr char plusThemePickerName[]="Orca PLUS theme color";
wxDECLARE_EVENT(EVT_PLUS_THEME_PREVIEW, wxCommandEvent);
}