#pragma once
#include "ToolbarCustomizeDialog.hpp"
namespace Slic3r::GUI {
inline void plusCustomizeToolbar(wxWindow* parent) {
    show_toolbar_customize_dialog(parent);
}
}
