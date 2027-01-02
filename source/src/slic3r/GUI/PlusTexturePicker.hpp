#pragma once
#include <wx/string.h>
#include <memory>
namespace Slic3r::GUI::PlusSvgLibrary {
void openTextures(std::weak_ptr<wxString> result);
}
