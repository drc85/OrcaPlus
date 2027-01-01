// Adapted for Orca PLUS from BambuStudio src/libslic3r/Fill (AGPL-3.0).
// https://github.com/bambulab/BambuStudio
#include "FillConformal.hpp"

#include "FillRadialZigZag.hpp"
#include "FillRectilinear.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "../ClipperUtils.hpp"
#include "../ExPolygon.hpp"
#include "../BoundingBox.hpp"
#include "../Geometry.hpp"
#include "../Line.hpp"
#include "../Point.hpp"
#include "../Polygon.hpp"
#include "../Surface.hpp"

namespace Slic3r {
namespace FillConformal {

static double hub_line_width_mm(const Fill &fill, const FillParams &params)
{
    const double w = params.flow.width();
    if (w > 1e-6)
        return w;
    if (fill.spacing > 1e-6)
        return fill.spacing;
    return 0.4;
}

static Polylines fill_hub_rectilinear(const Fill &src, const Surface *surface, const FillParams &params,
                                      const ExPolygon &hub)
{
    FillRectilinear rect;
    rect.layer_id        = src.layer_id;

    rect.z               = src.z;
    rect.spacing         = src.spacing;
    rect.overlap         = src.overlap;
    rect.angle           = src.angle;
    rect.link_max_length = src.link_max_length;
    rect.loop_clipping   = src.loop_clipping;
    rect.bounding_box    = src.bounding_box;
    Surface s            = *surface;
    s.expolygon          = hub;
    FillParams p         = params;


    // Do not walk the hub circle: that traces the A−B / A∩B boundary.
    p.anchor_length      = 0.f;
    p.anchor_length_max  = 0.f;
    Polylines raw = rect.fill_surface(&s, p);
    // dont_connect still chain_polylines, which strings endpoints around circle B.
    Polylines out;
    out.reserve(raw.size());
    for (const Polyline &pl : raw) {
        if (pl.size() < 2)
            continue;
        if (pl.size() == 2) {
            out.push_back(pl);
            continue;
        }
        for (size_t i = 1; i < pl.points.size(); ++i) {
            Polyline seg;
            seg.points = { pl.points[i - 1], pl.points[i] };
            if (seg.length() > scale_(0.05))
                out.emplace_back(std::move(seg));
        }
    }
    return out;
}

bool fill_surface(const Fill &fill, const Surface *surface, const FillParams &params, Polylines &out)
{
    if (surface == nullptr || params.density < 0.0001f)
        return false;

    const float        inset   = float(scale_(fill.overlap - 0.5 * fill.spacing));
    Slic3r::ExPolygons regions = offset_ex(surface->expolygon, inset);
    if (regions.empty())
        regions.push_back(surface->expolygon);

    bool any_ok = false;
    for (const ExPolygon &region : regions) {
        Polylines radial;
        if (FillRadialZigZag::fill_region(region, fill, params, radial) && !radial.empty()) {
            append(out, std::move(radial));
            any_ok = true;
        }else{
            out.clear();
            return false;
        }
        Point     pole;
        ExPolygon disk;
        if (FillRadialZigZag::make_hub_disk(region, fill, params, pole, disk)) {
            // Inset from circle B so rectilinear hops stay inside A∩B.
            const double     gap  = 1.0 * hub_line_width_mm(fill, params);
            const ExPolygons slim = offset_ex(disk, -float(scale_(gap)));
            if (!slim.empty()) {
                const ExPolygons hub = intersection_ex(region, slim);
                for (const ExPolygon &h : hub) {
                    Polylines rl = fill_hub_rectilinear(fill, surface, params, h);
                    if (!rl.empty()) {
                        append(out, std::move(rl));
                        any_ok = true;
                    }
                }
            }
        }
    }

    if (!any_ok || out.empty()) {
        out.clear();
        return false;
    }
    return true;
}

} // namespace FillConformal
} // namespace Slic3r
