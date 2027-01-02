#pragma once

#include "../Camera.hpp"
#include "../PlusMaskField.hpp"
#include "libslic3r/TriangleMesh.hpp"

namespace Slic3r::GUI::PlusMasks {

// Project the current view for the SET thumbnail only. LOAD uses the saved facet tree.
inline void surface_thumbnail(Field& field, const indexed_triangle_set& painted,
                              const Matrix3d& linear, const Camera& camera)
{
    if (painted.indices.empty())
        return;
    constexpr int size = 128;
    field.w = field.h = size;
    field.data.assign(size * size, 0);
    const Vec3d right = linear.transpose() * camera.get_dir_right();
    const Vec3d up    = linear.transpose() * camera.get_dir_up();
    auto view = [&](int i) -> Vec2f {
        const Vec3d v = painted.vertices[i].cast<double>();
        return Vec2f(float(v.dot(right)), float(-v.dot(up)));
    };
    Vec2f lo = view(painted.indices.front()[0]), hi = lo;
    for (const auto& tri : painted.indices)
        for (int k = 0; k < 3; ++k) {
            const Vec2f v = view(tri[k]);
            lo = lo.cwiseMin(v);
            hi = hi.cwiseMax(v);
        }
    const float zoom = (size - 8.f) / std::max(.001f, (hi - lo).maxCoeff());
    auto project = [&](int i) -> Vec2f {
        return Vec2f::Constant(size * .5f) + (view(i) - (lo + hi) * .5f) * zoom;
    };
    auto side = [](Vec2f a, Vec2f b) { return a.x() * b.y() - a.y() * b.x(); };
    for (const auto& tri : painted.indices) {
        const Vec2f p = project(tri[0]), q = project(tri[1]), r = project(tri[2]);
        for (int y = int(std::min({p.y(), q.y(), r.y()})); y <= std::max({p.y(), q.y(), r.y()}); ++y)
            for (int x = int(std::min({p.x(), q.x(), r.x()})); x <= std::max({p.x(), q.x(), r.x()}); ++x) {
                const Vec2f m(x + .5f, y + .5f);
                const float s = side(q-p, m-p), t = side(r-q, m-q), z = side(p-r, m-r);
                if (x >= 0 && y >= 0 && x < size && y < size &&
                    ((s >= 0 && t >= 0 && z >= 0) || (s <= 0 && t <= 0 && z <= 0)))
                    field.data[y * size + x] = 255;
            }
    }
}

} // namespace Slic3r::GUI::PlusMasks
