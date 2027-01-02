#pragma once
#include <wx/defs.h>
#include <wx/string.h>

class wxWindow;

namespace Slic3r::GUI {
// Use the same MessageDialog as Save, with the wxMessageBox return codes
// expected by the PLUS callers. Closing a confirmation never accepts it.
int plusNotice(const wxString& message, const wxString& title = "Orca PLUS",
               long style = wxOK, wxWindow* owner = nullptr);
}
