#pragma once
#include "PlusBreakaway.hpp"
#include "Print.hpp"
#include "Layer.hpp"
#include "Exception.hpp"

namespace Slic3r::Breakaway {
inline Recipe recipe(const PrintObject &o)
{
    Recipe r;
    if (!read(*o.model_object(), r))
        throw SlicingError("Invalid Breakaway data. Recreate the cut or Z array.");
    return r;
}

// Pin both sides of each gap to a real layer boundary, even when the first
// layer height differs or a part height isn't an integer number of layers.
// Only the part layers next to a non-aligned boundary need to be resampled.
inline std::vector<coordf_t> align(const PrintObject &o, std::vector<coordf_t> ordinary)
{
    const auto &p=o.slicing_parameters();
    const auto r=recipe(o);
    if (!r.settings.enabled) return ordinary;
    if (o.print()->config().belt_printer.value || o.print()->config().spiral_mode.value ||
        !o.model_object()->layer_height_profile.empty() || !o.model_object()->layer_config_ranges.empty())
        throw SlicingError("Breakaway requires a flat bed and a fixed layer height without spiral vase mode.");
    const double scale=p.object_shrinkage_compensation_z;
    const double nominal=p.layer_height;
    const double low=std::max(.01,double(p.min_layer_height)), high=std::max(nominal,double(p.max_layer_height));
    const double top=p.object_print_z_height();
    if (!(nominal>0. && scale>0. && top>0.) || ordinary.empty())
        throw SlicingError("Breakaway requires a valid layer height and printable model.");
    std::vector<coordf_t> result;
    result.reserve(ordinary.size()+4);
    double z=0.;
    auto append=[&](double end,int n) {
        const double start=z;
        for (int i=1;i<=n;++i) {
            result.push_back(z);
            z=i==n?end:start+(end-start)*i/n;
            result.push_back(z);
        }
    };
    auto segment=[&](double end, bool gap) {
        if (end>top+1.e-4 || end<=z+1.e-5)
            throw SlicingError("Breakaway no longer fits the model. Recreate the cut or Z array.");
        if (result.empty() && p.first_object_layer_height_fixed()) {
            if (end+1.e-5<p.first_object_layer_height)
                throw SlicingError("Move the Breakaway plane above the first layer.");
            append(std::min(end,double(p.first_object_layer_height)),1);
            if (end-z<1.e-5) return;
        }
        const double span=end-z;
        const int mn=std::max(1,int(std::ceil((span-1.e-5)/high)));
        const int mx=int(std::floor((span+1.e-5)/low));
        if (mx<mn)
            throw SlicingError("Breakaway needs more room for a full layer. Adjust the part or interface height.");
        const int n=std::clamp(int(std::lround(span/nominal)),mn,mx);
        if (!gap && n>3) {
            int tail=3;
            while (tail<n && ((span-(n-tail)*nominal)/tail<low-1.e-6 ||
                              (span-(n-tail)*nominal)/tail>high+1.e-6)) ++tail;
            append(z+(n-tail)*nominal,n-tail);
            append(end,tail);
        } else append(end,n);
    };
    for (double level:r.levels) {
        segment(level*scale,false);
        segment((level+r.settings.height)*scale,true);
    }
    segment(top,false);
    return result;
}

struct Band {
    size_t first,after;
    ExPolygons area;
};
inline std::vector<Band> bands(const PrintObject &o, const Recipe &r)
{
    const auto &p=o.slicing_parameters();
    const auto &layers=o.layers();
    std::vector<Band> result;
    size_t i=0;
    for (double level:r.levels) {
        const double lo=level*p.object_shrinkage_compensation_z+p.object_print_z_min;
        const double hi=(level+r.settings.height)*p.object_shrinkage_compensation_z+p.object_print_z_min;
        while (i<layers.size() && layers[i]->print_z<=lo+1.e-5) ++i;
        const size_t first=i;
        while (i<layers.size() && layers[i]->print_z<=hi+1.e-5) {
            if (!layers[i]->lslices.empty())
                throw SlicingError("A part crosses a Breakaway gap. Check the stack orientation and scale.");
            ++i;
        }
        if (!first || i==first || i>=layers.size() ||
            std::abs(layers[first-1]->print_z-lo)>1.e-4 || std::abs(layers[i-1]->print_z-hi)>1.e-4)
            throw SlicingError("A Breakaway interface is outside the printable object.");
        auto contact=intersection_ex(to_polygons(layers[first-1]->lslices),to_polygons(layers[i]->lslices));
        if (contact.empty())
            throw SlicingError("Breakaway requires overlapping top and bottom faces.");
        result.push_back({first,i,std::move(contact)});
    }
    return result;
}

// Feed the same footprint to normal, tree and organic support planners.
// Include the underside that triggers overhang detection as well as the gap.
inline void block_supports(const PrintObject &o,std::vector<Polygons> &blockers)
{
    if (!has(*o.model_object())) return;
    blockers.resize(o.layers().size());
    for (const Band &b:bands(o,recipe(o))) {
        const auto footprint=offset(b.area,float(scale_(.05)));
        for (size_t i=b.first;i<=b.after;++i)
            blockers[i]=union_(blockers[i],footprint);
    }
}

// Empty layers already cause the standard top and bridge skins. Preserve a
// solid cap even when the process requests zero top or bottom shell layers.
inline void close_skins(const PrintObject &o)
{
    if (!has(*o.model_object())) return;
    for (const Band &b:bands(o,recipe(o))) {
        for (size_t i:{b.first-1,b.after}) {
            for (auto *region:o.layers()[i]->regions()) {
                const auto &cfg=region->region().config();
                const bool upper=i==b.after;
                for (auto &surface:region->fill_surfaces.surfaces) {
                    if (surface.surface_type==stInternal || surface.surface_type==stInternalVoid ||
                        (upper && cfg.bottom_shell_layers.value==0) || (!upper && cfg.top_shell_layers.value==0))
                        surface.surface_type=stInternalSolid;
                }
            }
        }
    }
}

// Concentric turns with an inward finish give each contact one isolated,
// continuous extrusion. Match the requested disk volume, including the core.
// Native solid fill collections go through tool ordering, travel/retraction,
// bed compensation and Preview like all other extrusions.
inline ExtrusionPath dot(const Point &center, double diameter, const Flow &flow, double height)
{
    const double width=std::min(diameter,double(flow.width()));
    if (diameter+.0001<.75*flow.nozzle_diameter() || diameter<=height)
        throw SlicingError("Breakaway dots are too small for this nozzle or layer height. Increase Dot Diameter.");
    const double radius=.5*(diameter-width);
    Polyline line;
    auto vertex=[&](double x,double y) {
        line.points.emplace_back(center.x()+coord_t(scale_(x)),center.y()+coord_t(scale_(y)));
    };
    if (radius<.22*width) {
        // A very small contact is a single short bead.
        const double half=diameter*.21;
        vertex(-half,0.); vertex(half,0.);
    } else {
        const double pitch=std::max(.05,double(flow.spacing()));
        const int edges=std::clamp(int(std::ceil(2.*PI*radius/.16)),12,64);
        for (int j=0;j<=edges;++j) {
            const double a=2.*PI*j/edges;
            vertex(radius*std::cos(a),radius*std::sin(a));
        }
        if (radius>width*.5) {
            const int count=std::max(2,int(std::ceil(edges*radius/pitch)));
            for (int j=1;j<=count;++j) {
                const double r=radius*(1.-double(j)/count), a=2.*PI*j/edges;
                vertex(r*std::cos(a),r*std::sin(a));
            }
        }
    }
    const double length=unscale<double>(line.length());
    if (!(length>0.)) throw SlicingError("Breakaway dot has no printable path.");
    ExtrusionPath path(erSolidInfill,PI*.25*diameter*diameter*height/length,float(width),float(height));
    path.polyline=Polyline3(line);
    return path;
}
inline void extrude(PrintObject &o, const std::function<void()> &cancel)
{
    if (!has(*o.model_object())) return;
    const auto r=recipe(o);
    for (const Band &b:bands(o,r)) {
        auto points=distribute(b.area,r.settings);
        if (points.empty())
            throw SlicingError("Breakaway dots do not fit. Reduce Dot Count or Dot Diameter, or choose Entire Top Surface.");
        const Layer &base=*o.layers()[b.first-1];
        // Pick the region under each contact so that per-part filament
        // assignments survive even if region zero belongs to another part.
        std::vector<size_t> regions;
        for (const Point &point:points) {
            size_t index=0;
            for (; index<base.regions().size(); ++index) {
                bool inside=false;
                for (const auto &s:base.regions()[index]->slices.surfaces)
                    if (s.expolygon.contains(point)) {inside=true;break;}
                if (inside) break;
            }
            if (index==base.regions().size())
                throw SlicingError("A Breakaway dot has no supporting material. Check the contact area.");
            regions.push_back(index);
        }
        for (size_t i=b.first;i<b.after;++i) {
            cancel();
            Layer &layer=*o.layers()[i];
            for (auto *region:layer.regions()) region->fills.clear();
            for (size_t j=0;j<points.size();++j) {
                auto *region=layer.regions().at(regions[j]);
                ExtrusionEntityCollection island;
                island.append(dot(points[j],r.settings.diameter,region->flow(frSolidInfill),layer.height));
                region->fills.append(std::move(island));
            }
        }
    }
}
} // namespace Slic3r::Breakaway
