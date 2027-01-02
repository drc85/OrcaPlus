#pragma once

#include <algorithm>
#include <wx/control.h>
#include <wx/dc.h>
#include <wx/translation.h>
#include "Widgets/Label.hpp"

namespace Slic3r::GUI::PlusU1Hover {

inline wxSize size(wxWindow &owner, bool hasTemperature)
{
    return owner.FromDIP(wxSize(220, hasTemperature ? 110 : 88));
}

// Draw last on the Device canvas, or on a temporary overlay in Print Preprocessing.
// The bounds include the shadow. Leave room for the hex value even with long names.
inline void draw(wxDC &dc, wxWindow &owner, wxRect bounds, const wxString &title,
                 const wxString &material, const wxColour &colour, const wxString &nozzle,
                 const wxString &temperature = {})
{
    auto dip = [&](int n) { return owner.FromDIP(n); };
    if (bounds.width < dip(48) || bounds.height < dip(32)) return;
    wxDCClipper clip(dc, bounds);
    wxDCPenChanger pen(dc, *wxTRANSPARENT_PEN);
    wxDCBrushChanger brush(dc, wxBrush(wxColour("#202024")));
    wxDCTextBgModeChanger bg(dc, wxTRANSPARENT);
    wxDCTextColourChanger ink(dc, wxColour("#FFAD7B"));
    wxDCFontChanger font(dc, Label::Body_10.Bold());

    const int radius = dip(9), unit = std::max(1, dip(1));
    wxRect face = bounds;
    face.Deflate(dip(3));
    face.Offset(0, -dip(2));
    wxRect shadow = face;
    shadow.Offset(0, dip(3));
    shadow.Inflate(dip(2));
    dc.DrawRoundedRectangle(shadow, radius + dip(2));
    shadow.Deflate(unit);
    dc.SetBrush(wxBrush(wxColour("#121215")));
    dc.DrawRoundedRectangle(shadow, radius + unit);
    dc.SetPen(wxPen(wxColour("#696971"), unit));
    dc.SetBrush(wxBrush(wxColour("#404047")));
    dc.DrawRoundedRectangle(face, radius);

    face.Deflate(dip(12), dip(8));
    const int line = face.height / (temperature.empty() ? 3 : 4);
    wxRect row(face.x, face.y, face.width, line);
    auto text = [&](wxString s, const wxRect &area, int align = wxALIGN_LEFT) {
        if (area.width < 1) return;
        s.Replace("\n", " ");
        s.Replace("\r", " ");
        s.Replace("\t", " ");
        s = wxControl::Ellipsize(s, dc, wxELLIPSIZE_END, area.width);
        const wxSize extent = dc.GetTextExtent(s);
        const int x = align == wxALIGN_RIGHT ? area.x + area.width - extent.x : area.x;
        dc.DrawText(s, x, area.y + (area.height - extent.y) / 2);
    };
    text(title, row);
    row.Offset(0, line);
    auto valueRow = [&](const wxString &label, const wxString &value, int indent = 0) {
        const int space = value.empty() ? 0 : std::min(row.width, dc.GetTextExtent(value).x + dip(8));
        dc.SetTextForeground(wxColour("#CBCBD3"));
        text(label, {row.x + indent, row.y, row.width - indent - space, line});
        dc.SetTextForeground(*wxWHITE);
        text(value, row, wxALIGN_RIGHT);
        row.Offset(0, line);
    };
    dc.SetFont(Label::Body_10);
    if (colour.IsOk()) {
        const int swatch = dip(14);
        dc.SetPen(wxPen(wxColour("#A9A9B2"), unit));
        dc.SetBrush(wxBrush(colour));
        dc.DrawRoundedRectangle(row.x, row.y + (line - swatch) / 2, swatch, swatch, dip(3));
        valueRow(material, colour.GetAsString(wxC2S_HTML_SYNTAX), swatch + dip(6));
    } else {
        valueRow(material, {});
    }
    valueRow(wxGetTranslation("Nozzle"), nozzle);
    if (!temperature.empty()) valueRow(wxGetTranslation("Temperature"), temperature);
}

} // namespace Slic3r::GUI::PlusU1Hover
