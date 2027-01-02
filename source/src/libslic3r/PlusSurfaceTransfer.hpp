#pragma once

#include "AABBTreeIndirect.hpp"
#include "TriangleSelector.hpp"
#include "TriangleMesh.hpp"
#include <tbb/parallel_for.h>

namespace Slic3r::PlusSurface {

// Sample the actual painted leaves, including NONE. The same source tree can
// serve all layers. Splitting a paint annotation never changes the solid.
class SurfacePaintSampler : public TriangleSelector {
public:
    SurfacePaintSampler(const TriangleMesh &mesh, const TriangleSplittingData &paint,
                        const AABBTreeIndirect::Tree3f &tree)
        : TriangleSelector(mesh), m_tree(tree)
    {
        deserialize(paint, false);
    }

    int sample(const Vec3f &p, size_t *face = nullptr) const
    {
        const auto &src = m_mesh.its;
        Vec3f foot;
        size_t hit = 0;
        if (AABBTreeIndirect::squared_distance_to_indexed_triangle_set(src.vertices, src.indices, m_tree,
                                                                       p, hit, foot) < 0.f ||
            hit >= src.indices.size())
            return 0;
        if (face)
            *face = hit;
        // A projected point can be a few ulps outside both children of a
        // shared edge. Pick the best barycentric fit instead of leaving a hole.
        int node = int(hit);
        while (m_triangles[node].is_split()) {
            const Triangle &parent = m_triangles[node];
            int best = parent.children[0];
            float score = -std::numeric_limits<float>::max();
            for (int j = 0; j <= parent.number_of_split_sides(); ++j) {
                const auto &v = m_triangles[parent.children[j]].verts_idxs;
                const Vec3f &a = m_vertices[v[0]].v;
                const Vec3f ab = m_vertices[v[1]].v - a, ac = m_vertices[v[2]].v - a;
                const Vec3f n = ab.cross(ac);
                const float area = n.squaredNorm();
                if (area <= 0.f)
                    continue;
                const float b = (foot - a).cross(ac).dot(n) / area;
                const float c = ab.cross(foot - a).dot(n) / area;
                const float fit = std::min({b, c, 1.f - b - c});
                if (fit > score) {
                    score = fit;
                    best = parent.children[j];
                    if (fit >= 0.f)
                        break;
                }
            }
            node = best;
        }
        return int(m_triangles[node].get_state());
    }

private:
    const AABBTreeIndirect::Tree3f &m_tree;
};

namespace detail {
using PaintData = TriangleSelector::TriangleSplittingData;
inline void nibble(std::vector<bool> &bits, int code)
{
    for (int i = 0; i != 4; ++i)
        bits.push_back((code >> i) & 1);
}

// Same extended filament encoding as TriangleSelector::serialize, up to 32 slots.
inline void leaf(std::vector<bool> &bits, int state)
{
    nibble(bits, std::min(3, state) << 2);
    if (state >= 3)
        nibble(bits, std::min(15, state - 3));
    if (state >= 18)
        nibble(bits, state - 18);
}
} // namespace detail

inline TriangleSelector::TriangleSplittingData transfer_paint(
    const TriangleMesh &from, const TriangleSelector::TriangleSplittingData &paint,
    const AABBTreeIndirect::Tree3f &tree, const TriangleMesh &to, const Vec3f &offset = Vec3f::Zero())
{
    const auto &src = from.its;
    const auto &dst = to.its;
    if (paint.bitstream.empty() || tree.empty() || src.indices.empty() || dst.indices.empty())
        return {};
    if (offset.isZero(0) && src.indices == dst.indices && src.vertices == dst.vertices)
        return paint;

    const SurfacePaintSampler sampler(from, paint, tree);
    constexpr size_t block_size = 512;
    std::vector<detail::PaintData> blocks((dst.indices.size() + block_size - 1) / block_size);
    tbb::parallel_for(size_t(0), blocks.size(), [&](size_t block) {
        auto &out = blocks[block];
        auto &bits = out.bitstream;
        // Restrict refinement to the contour. A completely covered or empty
        // patch gets one leaf. Bound work on tiny, densely alternating textures.
        auto trace = [&](auto &&self, const Vec3f &a, const Vec3f &b, const Vec3f &c,
                         int center, int depth, int &budget) -> int {
            const float edge2 = std::max({(a-b).squaredNorm(), (b-c).squaredNorm(), (c-a).squaredNorm()});
            if (edge2 <= 0.06f * 0.06f || depth == 8 || budget <= 0) {
                detail::leaf(bits, center);
                return center;
            }
            const Vec3f mid = (a + b + c) / 3.f;
            const auto same = [&](const Vec3f &v) {
                // Inset the tests slightly to avoid adjacent faces across a crease.
                return sampler.sample(v + 0.015f * (mid - v)) == center;
            };
            const Vec3f ab = (a+b)*0.5f, bc = (b+c)*0.5f, ca = (c+a)*0.5f;
            if (same(a) && same(b) && same(c) && same(ab) && same(bc) && same(ca)) {
                detail::leaf(bits, center);
                return center;
            }

            --budget;
            const size_t start = bits.size();
            detail::nibble(bits, 3);
            // TriangleSelector stores the four children in reverse order.
            const int s3 = self(self, ab, bc, ca, center, depth+1, budget);
            const int s2 = self(self, bc, c, ca, sampler.sample((bc+c+ca)/3.f), depth+1, budget);
            const int s1 = self(self, ab, b, bc, sampler.sample((ab+b+bc)/3.f), depth+1, budget);
            const int s0 = self(self, a, ab, ca, sampler.sample((a+ab+ca)/3.f), depth+1, budget);
            if (s0 < 0 || s0 != s1 || s0 != s2 || s0 != s3)
                return -1;
            bits.resize(start);
            detail::leaf(bits, s0);
            return s0;
        };
        const size_t end = std::min(dst.indices.size(), (block + 1) * block_size);
        for (size_t i = block * block_size; i < end; ++i) {
            const auto &t = dst.indices[i];
            const Vec3f a = dst.vertices[t[0]] + offset, b = dst.vertices[t[1]] + offset, c = dst.vertices[t[2]] + offset;
            size_t hit = src.indices.size();
            const int center = sampler.sample((a+b+c)/3.f, &hit);
            if (hit >= src.indices.size())
                continue;
            const auto &face = src.indices[hit];
            const size_t start = bits.size();
            if (a == src.vertices[face[0]] && b == src.vertices[face[1]] && c == src.vertices[face[2]]) {
                // A reordered face still has the original splitting tree, even
                // for tiny islands missed by every sample.
                const auto &roots = paint.triangles_to_split;
                const auto it = std::lower_bound(roots.begin(), roots.end(), int(hit),
                    [](const auto &root, int id) { return root.triangle_idx < id; });
                if (it == roots.end() || it->triangle_idx != int(hit))
                    continue;
                const auto stop = it+1 == roots.end() ? paint.bitstream.end() :
                                  paint.bitstream.begin() + (it+1)->bitstream_start_idx;
                bits.insert(bits.end(), paint.bitstream.begin() + it->bitstream_start_idx, stop);
            } else {
                int budget = 1024;
                if (trace(trace, a, b, c, center, 0, budget) == 0) {
                    bits.resize(start);
                    continue;
                }
            }
            out.triangles_to_split.emplace_back(int(i), int(start));
        }
    });
    detail::PaintData result;
    for (const auto &block : blocks) {
        const int offset_bits = int(result.bitstream.size());
        for (const auto &root : block.triangles_to_split)
            result.triangles_to_split.emplace_back(root.triangle_idx, root.bitstream_start_idx + offset_bits);
        result.bitstream.insert(result.bitstream.end(), block.bitstream.begin(), block.bitstream.end());
    }
    if (!result.bitstream.empty() && !result.update_used_states(0))
        return {};
    return result;
}
} // namespace Slic3r::PlusSurface
