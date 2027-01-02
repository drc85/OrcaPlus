#pragma once

#include <wx/graphics.h>
#include <wx/gdicmn.h>
#include <wx/colour.h>
#include <wx/brush.h>
#include <wx/pen.h>
#include <algorithm>

namespace Slic3r::GUI::PlusExtensions::GridfinityArt {

struct Model {
    int columns = 2, rows = 1, units = 4, divx = 1, divy = 1;
    double wall = 1.2, floor = 2., depth = 0., diameter = 10., scoop = 0.;
    bool plate = false, lip = false, round = false, magnets = false, screws = false, corners = false;
};

// One orthographic projection for the preset tiles and the live illustration.
// Work in mm, retaining a minimum visible rim on small thumbnails.
inline void draw(wxGraphicsContext &gc, const wxRect &area, const Model &m, const wxColour &accent)
{
    if (area.width < 5 || area.height < 5) return;
    const int nx = std::clamp(m.columns, 1, 8), ny = std::clamp(m.rows, 1, 8);
    const int dx = m.plate ? nx : std::clamp(m.divx, 0, 10), dy = m.plate ? ny : std::clamp(m.divy, 0, 10);
    const bool lip = !m.plate && dx && dy && m.lip;
    const double w = nx * 42. - (m.plate ? 0. : .5), d = ny * 42. - (m.plate ? 0. : .5);
    const double h = m.plate ? (m.magnets ? 7.3 : 4.3) : 7. * std::clamp(m.units, 2, 30) + (lip ? 4.4 : 0.);
    constexpr double u = .819152, v = .573576, rise = .58, z = .814616;
    const double width = u*w + v*d, height = rise*(v*w + u*d) + z*h;
    const double s = std::min((area.width - 3.) / width, (area.height - 3.) / height);
    const double ox = area.x + (area.width - s*width)*.5 + s*v*d;
    const double oy = area.y + (area.height - s*height)*.5 + s*z*h;
    auto X = [&](double x, double y) { return ox + s*(u*x - v*y); };
    auto Y = [&](double x, double y, double level) { return oy + s*(rise*(v*x + u*y) - z*level); };
    auto tint = [&](double tone) {
        auto channel = [tone](double c) {
            return static_cast<unsigned char>(tone <= 1. ? c*tone : c + (255.-c)*(tone-1.));
        };
        return wxColour(channel(accent.Red()), channel(accent.Green()), channel(accent.Blue()));
    };
    gc.PushState();
    gc.SetAntialiasMode(wxANTIALIAS_DEFAULT);
    auto face = [&](double x, double y, double a, double b, double level, double r) {
        auto path = gc.CreatePath();
        path.AddRoundedRectangle(0, 0, a, b, std::min({r, a*.5, b*.5}));
        path.Transform(gc.CreateMatrix(s*u, s*rise*v, -s*v, s*rise*u, X(x,y), Y(x,y,level)));
        return path;
    };
    auto shade = [&](double left, double right, double corner, bool inside) {
        const double t = std::clamp((corner-left)/(right-left), .06, .94);
        const double radius = std::min(.055, 2.7*s/(right-left));
        wxGraphicsGradientStops stops(tint(inside ? .59 : .84), tint(inside ? .37 : .56));
        stops.Add(tint(inside ? .40 : 1.), float(t-radius));
        stops.Add(tint(inside ? .27 : .66), float(t+radius));
        gc.SetBrush(gc.CreateLinearGradientBrush(left, 0, right, 0, stops));
    };
    // Join the two tangents of the lower contour to those directly above.
    auto shell = [&](double x, double y, double a, double b, double bottom, double top, double r) {
        const double left = X(x,y+b)+r*s*(u+v-1.), right = X(x+a,y)-r*s*(u+v-1.);
        const double ly = Y(x+r,y+b-r,top), ry = Y(x+a-r,y+r,top);
        const double drop = (top-bottom)*s*z;
        shade(left, right, X(x+a,y+b), false);
        gc.FillPath(face(x,y,a,b,bottom,r));
        auto side = gc.CreatePath();
        side.MoveToPoint(left,ly);
        side.AddLineToPoint(right,ry);
        side.AddLineToPoint(right,ry+drop);
        side.AddLineToPoint(left,ly+drop);
        side.CloseSubpath();
        gc.FillPath(side);
    };

    if (!m.plate) {
        for (int i=0; i<nx; ++i) shell(42*i+1.5,d-40,38.5,38.5,0,5,3);
        for (int j=0; j<ny-1; ++j) shell(w-40,42*j+1.5,38.5,38.5,0,5,3);
    }
    const double radius = m.plate ? 1.2 : 3.75;
    shell(0,0,w,d,m.plate ? 0. : 5.,h,radius);
    if (lip) {
        gc.SetPen(wxPen(tint(.66), 1));
        gc.StrokePath(face(0,0,w,d,h-4.4,radius));
        shell(0,0,w,d,h-3.5,h,radius);
    }
    gc.SetBrush(gc.CreateLinearGradientBrush(0,Y(0,0,h),0,Y(w,d,h),tint(1.48),tint(1.19)));
    gc.FillPath(face(0,0,w,d,h,radius));
    if (dx && dy) {
        const double wall = std::clamp(m.wall, .6, 3.);
        const double rim = m.plate ? 0. : std::max(wall, lip ? 2.6 : 0.);
        const double cw = (w-2*rim)/dx, cd = (d-2*rim)/dy;
        const double gap = std::min(std::min(cw,cd)*.38, std::max(m.plate ? 2.6 : wall, 1.35/s));
        const double depth = m.plate ? 4.3 : (m.depth > 0 ? m.depth : h-5.-m.floor);
        for (int j=0; j<dy; ++j) for (int i=0; i<dx; ++i) {
            const double cx = rim+(i+.5)*cw, cy = rim+(j+.5)*cd;
            if (m.round && !m.plate) {
                const double r = .5*std::clamp(m.diameter, 1., std::max(1.,std::min(cw,cd)-gap));
                gc.SetBrush(gc.CreateLinearGradientBrush(0,Y(cx,cy,h)-rise*s*r,0,Y(cx,cy,h)+rise*s*r,
                                                       tint(.19),tint(.72)));
                gc.FillPath(face(cx-r,cy-r,2*r,2*r,h,r));
                continue;
            }
            const double a = cw-gap, b = cd-gap, x = cx-a*.5, y = cy-b*.5;
            shade(X(x,y+b), X(x+a,y), X(x,y), true);
            gc.FillPath(face(x,y,a,b,h,3.3));
            // The near walls obscure part of the floor. The rest starts at
            // the projection of the two far walls at the chosen depth.
            const double drop = std::max(.1,depth)*z/rise;
            const double ax = a-drop*v, by = b-drop*u;
            if (ax < 1. || by < 1.) continue;
            if (m.plate && !m.magnets) gc.SetBrush(wxBrush(wxColour(37,38,43)));
            else gc.SetBrush(gc.CreateLinearGradientBrush(0,Y(x,y,h-depth),0,Y(x+a,y+b,h),
                                                        tint(.60), tint(m.scoop > 0 && !m.plate ? 1.24 : .93)));
            gc.FillPath(face(x+drop*v,y+drop*u,ax,by,h,3.3));
            if (m.plate && m.magnets) {
                gc.SetBrush(wxBrush(tint(.24)));
                for (int sx : {-1,1}) for (int sy : {-1,1}) {
                    if (m.corners && (i != (sx < 0 ? 0 : dx-1) || j != (sy < 0 ? 0 : dy-1))) continue;
                    gc.FillPath(face(cx+sx*12.-2.4,cy+sy*11.-2.4,4.8,4.8,h-depth,2.4));
                }
            }
        }
    }
    gc.PopState();
}

} // namespace Slic3r::GUI::PlusExtensions::GridfinityArt
