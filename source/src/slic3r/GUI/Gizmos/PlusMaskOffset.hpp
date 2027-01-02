#pragma once

#include "libslic3r/AABBTreeLines.hpp"
#include "libslic3r/Line.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace Slic3r::GUI::PlusMasks {

// Operate only on a temporary selector reconstructed from the saved facet tree.
// The thumbnail is a view projection and cannot represent a mask on multiple sides.
inline bool expand_surface_mask(TriangleSelector &mask, EnforcerBlockerType state,
                                const Transform3d &placement, float percent)
{
    if (percent == 0.f)
        return true;
    if (!std::isfinite(percent))
        return false;
    const bool shrink = percent < 0.f;

    // Measure along the scaled part axes. Translating, rotating or mirroring
    // a part must not change its margin. Each disconnected mark has its own size.
    const Vec3d scale = placement.linear().colwise().norm().transpose();
    if (!scale.allFinite() || scale.minCoeff() <= 0.)
        return false;
    const auto position = [&scale](const Vec3f &v) -> Vec3d { return v.cast<double>().cwiseProduct(scale); };
    Linesf3 contour;
    std::vector<double> radii;
    std::vector<unsigned char> original(mask.stamp_mesh().its.indices.size());
    {
        std::vector<int> source;
        const auto patch = mask.get_facets_strict(state, &source);
        const auto neighbors = its_face_neighbors(patch);
        std::vector<unsigned char> visited(patch.indices.size());
        std::vector<int> pending;
        for (size_t seed = 0; seed < patch.indices.size(); ++seed) {
            if (visited[seed])
                continue;
            Vec3d lo = position(patch.vertices[patch.indices[seed][0]]), hi = lo;
            pending.push_back(int(seed));
            visited[seed] = 1;
            while (!pending.empty()) {
                const int face = pending.back();
                pending.pop_back();
                original[source[face]] = 1;
                const auto &tri = patch.indices[face];
                for (int i = 0; i < 3; ++i) {
                    const Vec3d p = position(patch.vertices[tri[i]]);
                    lo = lo.cwiseMin(p);
                    hi = hi.cwiseMax(p);
                    const int next = neighbors[face][i];
                    if (next < 0)
                        contour.emplace_back(p, position(patch.vertices[tri[(i + 1) % 3]]));
                    else if (!visited[next]) {
                        visited[next] = 1;
                        pending.push_back(next);
                    }
                }
            }
            // A 2.5% increase adds 1.25% of the longest span on either side.
            radii.resize(contour.size(), (hi - lo).maxCoeff() * std::abs(percent) / 200.);
        }
    }
    if (contour.empty())
        return true;

    const double radius = *std::max_element(radii.begin(), radii.end());
    if (!(radius > 0.) || !std::isfinite(radius))
        return false;
    const auto tree = AABBTreeLines::build_aabb_tree_over_indexed_lines(contour);
    Transform3d scaled = Transform3d::Identity();
    scaled.linear() = scale.asDiagonal();
    auto cursor = TriangleSelector::SinglePointCursor::cursor_factory(
        Vec3f::Zero(), Vec3f::UnitZ(), float(radius), TriangleSelector::SPHERE, scaled, {});
    const double smallest = *std::min_element(radii.begin(), radii.end());
    const float step = float(std::max({0.005, radius / 80., smallest / 4.}));
    // Bound the extra subdivision cost on highly fragmented textures. If the
    // budget is exhausted the caller reloads the untouched mask in its entirety.
    int budget = 400000;
    // stamp_mask skips leaves already in its target state. Erasing the same
    // boundary band therefore only affects the inside of the saved outline.
    mask.stamp_mask(std::move(cursor), shrink ? EnforcerBlockerType::NONE : state, step, [&](const Vec3f &a, const Vec3f &b, const Vec3f &c) {
        if (budget <= 0)
            return -1;
        const Vec3d p = position(a), q = position(b), r = position(c);
        const Vec3d center = (p + q + r) / 3.;
        const double span = std::sqrt(std::max({(center - p).squaredNorm(), (center - q).squaredNorm(),
                                                (center - r).squaredNorm()}));
        size_t nearest = contour.size();
        Vec3d foot = Vec3d::Zero();
        const double d2 = AABBTreeLines::squared_distance_to_indexed_lines(
            contour, tree, center, nearest, foot, (radius + span) * (radius + span));
        if (nearest == contour.size() || d2 < 0.)
            return -1;
        const double distance = std::sqrt(d2);
        const double margin = radii[nearest];
        if (distance + span <= margin)
            return 2; // The whole triangle fits within the margin.
        if (span > step * 0.5)
            --budget;
        return distance <= margin ? 1 : 0; // Refine only ambiguous triangles.
    });
    if (budget <= 0)
        return false;
    if (shrink)
        return true;

    // Euclidean proximity alone can reach through a thin wall. Keep only the
    // triangles connected to the original paint through selected shared edges.
    // Strict triangulation resolves hanging nodes before the connectivity test.
    std::vector<int> source;
    const auto grown = mask.get_facets_strict(state, &source);
    const auto neighbors = its_face_neighbors(grown);
    // A right angle is a valid edge (e.g. a painted top face on a cube).
    // Remember the seed normal too, so two right turns cannot wrap a thin
    // wall and paint its opposite face.
    std::vector<int> seed_face(source.size(), -1);
    std::vector<int> pending;
    for (size_t i = 0; i < source.size(); ++i)
        if (original[source[i]]) {
            seed_face[i] = int(i);
            pending.push_back(int(i));
        }
    for (size_t cursor_idx = 0; cursor_idx < pending.size(); ++cursor_idx) {
        const int face = pending[cursor_idx];
        original[source[face]] = 1;
        for (int edge = 0; edge < 3; ++edge) {
            const int next = neighbors[face][edge];
            if (next < 0 || seed_face[next] >= 0)
                continue;
            if (source[face] != source[next]) {
                const Vec3f n = its_face_normal(grown, next);
                if (its_face_normal(grown, face).dot(n) < -1e-5f ||
                    its_face_normal(grown, seed_face[face]).dot(n) < -1e-5f)
                    continue;
            }
            seed_face[next] = seed_face[face];
            pending.push_back(next);
        }
    }
    for (int root : source)
        if (!original[root]) {
            mask.set_facet(root, EnforcerBlockerType::NONE);
            original[root] = 1;
        }
    return true;
}

} // namespace Slic3r::GUI::PlusMasks
