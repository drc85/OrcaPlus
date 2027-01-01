#pragma once
#include "Model.hpp"
#include "ClipperUtils.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

// An interface belongs to a multipart object. The gap is part of the assembly,
// but the dots exist only as toolpaths. No mesh primitives or sidecar files.
namespace Slic3r::Breakaway {
inline constexpr char key[] = "plus_breakaway";
struct Settings {
    bool enabled = false;
    double height = .4, diameter = 1.;
    int count = 20;
    bool outer = true;
};
struct Recipe {
    Settings settings;
    std::vector<double> levels;
};

inline const std::string &value(const ModelObject &o)
{
    static const std::string empty;
    auto *opt = o.config.get().option<ConfigOptionString>(key);
    return opt ? opt->value : empty;
}
inline bool has(const ModelObject &o) { return !value(o).empty(); }

inline void assign(ModelObject &o, const Settings &s, const std::vector<double> &levels)
{
    if (!s.enabled || levels.empty()) { o.config.erase(key); return; }
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << "v1 " << std::setprecision(12) << s.height << ' ' << s.diameter << ' ' << s.count << ' ' << s.outer;
    for (double z : levels) stream << ' ' << z;
    o.config.set_key_value(key, new ConfigOptionString(stream.str()));
}
inline bool read(const ModelObject &o, Recipe &r)
{
    r = {};
    if (!has(o)) return true;
    if (value(o).size() > 32768) return false;
    std::istringstream input(value(o));
    input.imbue(std::locale::classic());
    std::string version;
    Settings &s = r.settings;
    if (!(input >> version >> s.height >> s.diameter >> s.count >> s.outer) || version != "v1" ||
        !(s.height >= .01 && s.height <= 5.) || !(s.diameter >= .1 && s.diameter <= 6.) ||
        s.count < 1 || s.count > 400) return false;
    for (double z; input >> std::ws && !input.eof();) {
        if (!(input >> z) || !(z > 0. && z < 100000.) || r.levels.size() >= 1000 ||
            (!r.levels.empty() && z <= r.levels.back() + s.height)) return false;
        r.levels.push_back(z);
    }
    return s.enabled = !r.levels.empty();
}

// Sample the outside perimeter by arc length. The half-step phase avoids
// clustering on vertices. Holes limit the usable area but never get wall dots.
inline Points rim(const ExPolygons &regions, int n, double phase)
{
    Points out;
    double perimeter = 0.;
    for (const auto &e : regions) perimeter += e.contour.length();
    if (perimeter <= 0. || n <= 0) return out;
    const double pitch = perimeter / n;
    double at = pitch * phase, start = 0.;
    for (const auto &e : regions) {
        const auto &pts = e.contour.points;
        for (size_t j=0; j<pts.size(); ++j) {
            Vec2d p = pts[j].cast<double>();
            Vec2d d = pts[(j+1)%pts.size()].cast<double>() - p;
            const double len = d.norm();
            while (at < start+len && out.size() < size_t(n) && len > 0.) {
                out.emplace_back((p + d * ((at-start)/len)).array().round().matrix().cast<coord_t>());
                at += pitch;
            }
            start += len;
        }
    }
    return out;
}
inline double dist2(const Point &a, const Point &b) { return (a.cast<double>() - b.cast<double>()).squaredNorm(); }

inline Points distribute(const ExPolygons &contact, const Settings &s)
{
    if (contact.empty() || s.count < 1 || s.count > 400 || !(s.diameter > 0.)) return {};
    const double radius = scale_(s.diameter * .5);
    auto safe = offset_ex(contact, float(-radius-scale_(.015)));
    if (safe.empty()) return {};
    const double min_dist2 = std::pow(2.*radius+scale_(.04),2.);
    if (s.outer) {
        for (double phase : {.5, .25, .75, .125}) {
            auto pts = rim(safe,s.count,phase);
            bool ok = pts.size()==size_t(s.count);
            for (size_t i=0; i<pts.size() && ok; ++i)
                for (size_t j=0; j<i; ++j)
                    if (dist2(pts[i],pts[j])<min_dist2) { ok=false; break; }
            if (ok) return pts;
        }
        return {};
    }

    // Deterministic farthest-point sampling of a clipped lattice. Include the
    // inset rim to cover narrow ledges. Bound the candidate set for large beds.
    Points pool = rim(safe, std::max(32,s.count*4), .5);
    const auto box = get_extents(safe);
    const Vec2d center = box.min.cast<double>()*.5 + box.max.cast<double>()*.5;
    const double pitch = std::max({radius*.65, std::sqrt(area(safe)/(s.count*24.)),
                                   double(box.size().maxCoeff())/180.});
    for (const auto &e : safe) {
        const auto bb = get_extents(e);
        const int nx = std::max(1,int(bb.size().x()/pitch));
        const int ny = std::max(1,int(bb.size().y()/pitch));
        for (int iy=0; iy<ny && pool.size()<18000; ++iy)
            for (int ix=0; ix<nx && pool.size()<18000; ++ix) {
                Point p(bb.min.x()+coord_t((ix+.5)*bb.size().x()/nx),
                        bb.min.y()+coord_t((iy+.5)*bb.size().y()/ny));
                if (e.contains(p)) pool.push_back(p);
            }
    }
    if (pool.empty()) return {};
    std::vector<double> near2(pool.size(),std::numeric_limits<double>::max());
    size_t pick=0;
    for (size_t i=1;i<pool.size();++i)
        if ((pool[i].cast<double>()-center).squaredNorm() < (pool[pick].cast<double>()-center).squaredNorm()) pick=i;
    Points result;
    for (int i=0;i<s.count;++i) {
        if (near2[pick]<min_dist2) return {};
        result.push_back(pool[pick]);
        for (size_t j=0;j<pool.size();++j)
            near2[j]=std::min(near2[j],dist2(result.back(),pool[j]));
        pick=size_t(std::max_element(near2.begin(),near2.end())-near2.begin());
    }
    return result;
}
} // namespace Slic3r::Breakaway
