#pragma once
#include <wx/graphics.h>
#include <wx/image.h>
#include <wx/bitmap.h>
#include <algorithm>
#include <memory>

namespace Slic3r::GUI::PlusBugIcon {
inline wxColour background(bool hot, bool pressed)
{
    return wxColour(pressed ? "#1555A8" : hot ? "#1972CF" : "#38383D");
}

inline void draw(wxGraphicsContext &gc, double cx, double cy, double size, bool hot, const wxColour &bg)
{
    gc.Translate(cx,cy);
    gc.Scale(size / 20.,size / 20.);
    gc.SetPen(wxPen(hot ? *wxWHITE : wxColour("#76C6FF"), 2));
    gc.SetBrush(wxBrush(bg));
    for (int side : {-1, 1}) {
        gc.StrokeLine(2 * side, -5, 4 * side, -8);
        gc.StrokeLine(4 * side, -1, 7 * side, -4);
        gc.StrokeLine(5 * side,  2, 8 * side,  2);
        gc.StrokeLine(4 * side,  5, 7 * side,  8);
    }
    gc.DrawEllipse(-3, -6, 6, 6);
    gc.DrawRoundedRectangle(-5, -2, 10, 10, 4);
    gc.StrokeLine(0, 3, 0, 7);
}

inline wxBitmap bitmap(int size, bool hot)
{
    wxImage image(size,size);
    image.InitAlpha();
    std::fill_n(image.GetAlpha(),size * size,0);
    if (auto gc = std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(image)))
        draw(*gc,size * .5,size * .5,size,hot,background(hot,false));
    return wxBitmap(image);
}
}
