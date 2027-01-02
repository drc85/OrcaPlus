#pragma once

#include "TriangleSelector.hpp"
#include <optional>

namespace Slic3r::PlusSurface {

// LOAD on a bound surface is a tree overlay. Re-projecting coincident faces
// with a brush tolerance grows a fringe on every repeated LOAD.
inline std::optional<TriangleSelector::TriangleSplittingData> overlay_paint(
    const TriangleSelector::TriangleSplittingData &existing,
    const TriangleSelector::TriangleSplittingData &mask,
    EnforcerBlockerType clear_matching = EnforcerBlockerType::NONE)
{
    using Data = TriangleSelector::TriangleSplittingData;
    struct Node {
        int start, end, code, state;
        bool split() const { return (code & 3) != 0; }
    };
    struct Reader {
        const Data &data;
        int pos = 0;
        bool read(Node &node)
        {
            node.start = pos;
            if (!data.read_nibble(pos, node.code))
                return false;
            node.state = node.code >> 2;
            if (node.code == 12) {
                int extra;
                if (!data.read_nibble(pos, extra))
                    return false;
                node.state = 3 + extra;
                if (extra == 15) {
                    if (!data.read_nibble(pos, extra))
                        return false;
                    node.state = 18 + extra;
                }
            }
            node.end = pos;
            return true;
        }
    };
    Data result;
    Reader base{existing}, ink{mask};
    auto append = [&](const Reader &reader, const Node &node) {
        const auto start = reader.data.bitstream.begin();
        result.bitstream.insert(result.bitstream.end(), start + node.start, start + node.end);
    };
    auto merge = [&](auto &&self, Node a, Node b, unsigned depth) -> bool {
        if (depth > 64)
            return false;
        if (!a.split() && !b.split()) {
            // Before loading an inset, remove only the selected filament in
            // the original mask. Keep other filaments and surrounding paint.
            if (clear_matching != EnforcerBlockerType::NONE) {
                if (b.code != 0 && a.state == int(clear_matching))
                    result.bitstream.insert(result.bitstream.end(), 4, false);
                else
                    append(base, a);
            } else if (b.code != 0)
                append(ink, b);
            else
                append(base, a);
            return true;
        }
        // Only genuinely different split directions need the spatial fallback.
        if (a.split() && b.split() && a.code != b.code)
            return false;
        const int children = 1 + ((a.split() ? a.code : b.code) & 3);
        if (a.split())
            append(base, a);
        else
            append(ink, b);
        for (int i = 0; i < children; ++i) {
            Node l = a, r = b;
            if ((a.split() && !base.read(l)) || (b.split() && !ink.read(r)) || !self(self, l, r, depth+1))
                return false;
        }
        return true;
    };
    // Both streams come from TriangleSelector::serialize on the same mesh.
    auto copy = [&](const Data &data, size_t i) {
        const auto &roots = data.triangles_to_split;
        const auto start = data.bitstream.begin();
        const auto end = i+1 == roots.size() ? data.bitstream.end() : start + roots[i+1].bitstream_start_idx;
        result.triangles_to_split.emplace_back(roots[i].triangle_idx, int(result.bitstream.size()));
        result.bitstream.insert(result.bitstream.end(), start + roots[i].bitstream_start_idx, end);
    };
    const auto &a = existing.triangles_to_split, &b = mask.triangles_to_split;
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        if (j == b.size() || (i < a.size() && a[i].triangle_idx < b[j].triangle_idx))
            copy(existing, i++);
        else if (i == a.size() || b[j].triangle_idx < a[i].triangle_idx) {
            if (clear_matching == EnforcerBlockerType::NONE)
                copy(mask, j);
            ++j;
        }
        else {
            result.triangles_to_split.emplace_back(a[i].triangle_idx, int(result.bitstream.size()));
            base.pos = a[i++].bitstream_start_idx;
            ink.pos = b[j++].bitstream_start_idx;
            Node l, r;
            if (!base.read(l) || !ink.read(r) || !merge(merge, l, r, 0))
                return std::nullopt;
        }
    }
    if (!result.bitstream.empty() && !result.update_used_states(0))
        return std::nullopt;
    return result;
}
} // namespace Slic3r::PlusSurface
