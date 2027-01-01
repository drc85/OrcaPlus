#pragma once

#include <Eigen/Geometry>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

namespace Slic3r::GUI::PlusColorSplit {

enum class Method { Default, Surface, Full };

struct Profile {
    Eigen::Vector3d axis = Eigen::Vector3d::Zero();
    double area = 0.;
    double projected = 0.;
    double rise = 0.;
    bool closed = false;

    bool protrudes(float sensitivity) const
    {
        if (closed) return true;
        if (projected <= 1.e-8 || rise <= 1.e-5) return false;
        // A flat or gently curved marking has nearly parallel normals. A limb
        // has sides that wrap around a much smaller opening at its root.
        const double diameter = std::sqrt(4. * projected / 3.141592653589793);
        const double s = std::clamp(double(sensitivity) / 100., 0., 1.);
        return rise > diameter * (1.05 - .9 * s) && projected < area * (.45 + .5 * s);
    }
};

struct Settings {
    bool detect = true;
    bool full_by_default = false;
    float sensitivity = 50.f;
    float depth = .6f;
    // its_split enumerates islands in first-facet order, within a single paint snapshot.
    std::map<std::pair<int, int>, Method> overrides;

    Method choice(int color, int island) const
    {
        const auto it = overrides.find({color, island});
        return it == overrides.end() ? Method::Default : it->second;
    }

    Method resolve(int color, int island, const Profile& profile) const
    {
        const Method forced = choice(color, island);
        if (forced != Method::Default) return forced;
        const bool full = detect ? profile.protrudes(sensitivity) : full_by_default;
        return full ? Method::Full : Method::Surface;
    }
};

// All measurements are in world millimetres. Measure relief above the highest
// point of the rim, not the lowest vertex: paint across an edge is not a limb.
template<class Mesh, class Neighbors, class Transform>
Profile measure(const Mesh& mesh, const Neighbors& neighbors, const Transform& world)
{
    using V = Eigen::Vector3d;
    Profile result;
    if (mesh.indices.empty()) return result;
    const V origin = mesh.vertices[mesh.indices.front()[0]].template cast<double>();
    auto point = [&](int i) -> V { return world.linear() * (mesh.vertices[i].template cast<double>() - origin); };
    V largest_normal = V::Zero();
    double largest = 0.;
    for (const auto& f : mesh.indices) {
        const V a = point(f[0]);
        const V normal = (point(f[1]) - a).cross(point(f[2]) - a);
        const double area = normal.norm() * .5;
        result.axis += normal;
        result.area += area;
        if (area > largest) { largest_normal = normal; largest = area; }
    }
    result.projected = .5 * result.axis.norm();
    if (result.projected <= 1.e-8) result.axis = largest_normal;
    result.axis.normalize();
    if (world.linear().determinant() < 0.) result.axis = -result.axis;
    double tip = 0., rim = 0.;
    result.closed = true;
    for (std::size_t i = 0; i < mesh.indices.size(); ++i) {
        for (int j = 0; j < 3; ++j) {
            const double height = result.axis.dot(point(mesh.indices[i][j]));
            tip = std::max(tip, height);
            if (neighbors[i][j] < 0) {
                if (result.closed || height > rim) rim = height;
                result.closed = false;
            }
        }
    }
    result.rise = tip - rim;
    return result;
}

// Each vector moves a vertex one world millimetre outwards. Angle weighting
// keeps the extrusion independent of triangle sizes along a painted border.
template<class Mesh, class Transform>
std::vector<Eigen::Vector3d> surface_steps(const Mesh& mesh, const Profile& profile, const Transform& world)
{
    using V = Eigen::Vector3d;
    const Eigen::Matrix3d inverse = world.linear().inverse();
    if (profile.projected >= profile.area * (1. - 1.e-9))
        return std::vector<V>(mesh.vertices.size(), inverse * profile.axis);
    std::vector<V> steps(mesh.vertices.size(), V::Zero());
    const double sign = world.linear().determinant() < 0. ? -1. : 1.;
    for (const auto& f : mesh.indices) {
        const V a = mesh.vertices[f[0]].template cast<double>();
        const V u = world.linear() * (mesh.vertices[f[1]].template cast<double>() - a);
        const V v = world.linear() * (mesh.vertices[f[2]].template cast<double>() - a);
        const V cross = u.cross(v);
        const double magnitude = cross.norm();
        if (magnitude <= 1.e-12) continue;
        const V normal = cross * (sign / magnitude);
        steps[f[0]] += normal * std::atan2(magnitude, u.dot(v));
        steps[f[1]] += normal * std::atan2(magnitude, u.dot(u - v));
        steps[f[2]] += normal * std::atan2(magnitude, v.dot(v - u));
    }
    for (V& step : steps) {
        if (step.squaredNorm() < 1.e-16) return {};
        step = (inverse * step.normalized()).eval();
    }
    return steps;
}

} // namespace Slic3r::GUI::PlusColorSplit
