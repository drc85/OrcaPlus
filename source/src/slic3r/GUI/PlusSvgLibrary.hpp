#pragma once
#include <wx/string.h>
#include "imgui.h"
namespace Slic3r::GUI::PlusSvgLibrary {
enum class Filter { Svg, Connector, All, Stamp, Height };
enum class Anchor { Cursor, Toolbar, Left, Right };
wxString picker(Filter filter, Anchor anchor = Anchor::Cursor);
wxString choose(Filter filter);
void addToPlate(Anchor anchor);
}
