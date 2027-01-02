#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

// The graph contains paint leaves, not just original STL faces. Link distances
// and areas are measured after the active instance and volume transforms.
namespace Slic3r::GUI::PlusRepair {
struct Options {
    bool smooth = true, edit = false, islands = false, gaps = false, merge = false, snap = false;
    int passes = 1;
    float protect = 28.f, move = 0.2f, islandArea = 0.5f, gapArea = 0.5f;
    float colorDistance = 5.f, angle = 40.f, reach = 0.5f;
    bool enabled() const { return smooth || (edit && move != 0.f) || islands || gaps || merge || snap; }
};

using RGB = std::array<float, 3>;
struct Face {
    float area = 0;
    int color = 0; // 0 is unpainted, 1..n are filament assignments
    bool open = false;
};
struct Edge {
    int to;
    float length, cosine, step, inset;
};

class Surface {
public:
    std::vector<Face> faces;
    std::vector<Edge> edges;
    std::vector<size_t> first;
    explicit Surface(size_t count) : faces(count), first(count + 1) {}

    void repair(const Options &options, int selected, int base, const std::vector<RGB> &palette)
    {
        if (options.merge) mergeColors(selected, palette, options.colorDistance);
        if (options.islands) cleanRegions(false, options.islandArea);
        if (options.gaps) cleanRegions(true, options.gapArea);
        if (options.smooth) smooth(options.passes, options.protect);
        if (options.edit && options.move != 0.f) moveBorder(selected, base, options.move, options.protect);
        if (options.snap) snapToCreases(options.angle, options.reach);
    }

private:
    static float cosine(float degrees) { return std::cos(degrees * 0.01745329252f); }

    template<class Visitor> void adjacent(int i, Visitor visit) const
    {
        for (size_t j = first[i]; j < first[i + 1]; ++j) visit(edges[j]);
    }

    // Merge paint only. The selected filament is the reference swatch, even
    // when it is not in use yet. Never change the actual spool list or presets.
    void mergeColors(int selected, const std::vector<RGB> &palette, float tolerance)
    {
        if (selected < 1 || selected > int(palette.size())) return;
        std::vector<bool> merge(palette.size() + 1);
        for (size_t k = 0; k < palette.size(); ++k) {
            float squared = 0;
            for (int c = 0; c < 3; ++c) {
                const float d = palette[k][c] - palette[selected - 1][c];
                squared += d * d;
            }
            merge[k + 1] = squared <= 3.f * tolerance * tolerance / 10000.f;
        }
        for (auto &f : faces)
            if (f.color > 0 && f.color < int(merge.size()) && merge[f.color]) f.color = selected;
    }

    // A component may absorb smaller ones but cannot swap paint with them in
    // the same pass. Open edges and multi-colour rims never count as closed gaps.
    void cleanRegions(bool gaps, float threshold)
    {
        struct Region { double area = 0; bool open = false; };
        std::vector<Region> regions;
        std::vector<int> owner(faces.size(), -1), todo;
        for (int i = 0; i < int(faces.size()); ++i) {
            if (owner[i] >= 0) continue;
            const int id = int(regions.size());
            regions.emplace_back();
            auto &region = regions.back();
            todo.assign(1, i);
            owner[i] = id;
            for (size_t j = 0; j < todo.size(); ++j) {
                const int from = todo[j];
                region.area += faces[from].area;
                region.open |= faces[from].open;
                adjacent(from, [&](const Edge &edge) {
                    if (owner[edge.to] < 0 && faces[edge.to].color == faces[i].color) {
                        owner[edge.to] = id;
                        todo.push_back(edge.to);
                    }
                });
            }
        }
        struct Rim { int from, color; float length; };
        std::vector<Rim> rims;
        for (int i = 0; i < int(faces.size()); ++i) {
            const int id = owner[i];
            if ((faces[i].color == 0) != gaps || regions[id].area > threshold || (gaps && regions[id].open)) continue;
            adjacent(i, [&](const Edge &edge) {
                const int other = owner[edge.to];
                if (id == other) return;
                // Do not fill the unpainted exterior of a small patch.
                if (regions[other].area <= regions[id].area) {
                    if (gaps) regions[id].open = true;
                    return;
                }
                rims.push_back({id, faces[edge.to].color, edge.length});
            });
        }
        std::sort(rims.begin(), rims.end(), [](const Rim &a, const Rim &b) {
            return a.from == b.from ? a.color < b.color : a.from < b.from;
        });
        std::vector<int> replace(regions.size(), -1);
        for (size_t j = 0; j < rims.size();) {
            const int id = rims[j].from;
            float best = 0;
            int colors = 0;
            while (j < rims.size() && rims[j].from == id) {
                ++colors;
                const int color = rims[j].color;
                float length = 0;
                do { length += rims[j++].length; }
                while (j < rims.size() && rims[j].from == id && rims[j].color == color);
                if (length > best) { best = length; replace[id] = color; }
            }
            if (gaps && (regions[id].open || colors != 1)) replace[id] = -1;
        }
        for (size_t i = 0; i < faces.size(); ++i)
            if (replace[owner[i]] >= 0) faces[i].color = replace[owner[i]];
    }

    void smooth(int passes, float protect)
    {
        const float limit = cosine(protect);
        std::vector<std::pair<int, int>> changes;
        std::vector<std::pair<int, float>> votes;
        for (int pass = 0; pass < passes; ++pass) {
            changes.clear();
            for (int i = 0; i < int(faces.size()); ++i) {
                votes.clear();
                float total = 0;
                adjacent(i, [&](const Edge &e) {
                    total += e.length;
                    const int color = e.cosine < limit ? faces[i].color : faces[e.to].color;
                    if (color == faces[i].color) return;
                    for (auto &v : votes)
                        if (v.first == color) { v.second += e.length; return; }
                    votes.emplace_back(color, e.length);
                });
                for (auto v : votes)
                    if (v.second > total * .52f) { changes.emplace_back(i, v.first); break; }
            }
            if (changes.empty()) break;
            for (auto change : changes) faces[change.first].color = change.second;
        }
    }

    // Propagate labels along surface paths. A crease is a barrier, including
    // on folded meshes where opposing surfaces are close in 3D space.
    using Entry = std::pair<float, int>;
    struct Wave {
        std::vector<float> distance;
        std::vector<int> label;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
        explicit Wave(size_t n) : distance(n, std::numeric_limits<float>::max()), label(n, -1) {}
        void offer(int i, float d, int color)
        {
            if (d >= distance[i]) return;
            distance[i] = d;
            label[i] = color;
            queue.emplace(d, i);
        }
    };

    template<class CanEnter> void spread(Wave &wave, float limit, float radius, CanEnter canEnter)
    {
        while (!wave.queue.empty()) {
            const auto next = wave.queue.top();
            wave.queue.pop();
            const int i = next.second;
            if (next.first > wave.distance[i] || next.first > radius) continue;
            adjacent(i, [&](const Edge &e) {
                float d = next.first + e.step;
                if (e.cosine >= limit && d <= radius && canEnter(i, e.to))
                    wave.offer(e.to, d, wave.label[i]);
            });
        }
    }

    void moveBorder(int selected, int base, float offset, float protect)
    {
        const float limit = cosine(protect), radius = std::abs(offset);
        auto matches = [&](int i) { return (faces[i].color ? faces[i].color : base) == selected; };
        const bool shrink = offset < 0;
        Wave wave(faces.size());
        for (int i = 0; i < int(faces.size()); ++i) {
            if (matches(i) != shrink) continue;
            adjacent(i, [&](const Edge &e) {
                if (e.cosine >= limit && e.inset <= radius && matches(e.to) != shrink)
                    wave.offer(i, e.inset, shrink ? faces[e.to].color : selected);
            });
        }
        spread(wave, limit, radius, [&](int, int to) { return matches(to) == shrink; });
        for (size_t i = 0; i < faces.size(); ++i)
            if (wave.label[i] >= 0) faces[i].color = wave.label[i];
    }

    void snapToCreases(float degrees, float radius)
    {
        // Find a narrow band on each side of a real crease. Continue the
        // interior colour up to that crease without crossing to the other side.
        const float limit = cosine(degrees);
        Wave band(faces.size());
        for (int i = 0; i < int(faces.size()); ++i)
            adjacent(i, [&](const Edge &e) {
                if (e.cosine < limit && e.inset <= radius) band.offer(i, e.inset, 0);
            });
        spread(band, limit, radius, [](int, int) { return true; });
        Wave paint(faces.size());
        for (int i = 0; i < int(faces.size()); ++i) {
            if (band.label[i] < 0) continue;
            adjacent(i, [&](const Edge &e) {
                if (e.cosine >= limit && band.label[e.to] < 0)
                    paint.offer(i, e.inset, faces[e.to].color);
            });
        }
        spread(paint, limit, 2.f * radius, [&](int from, int to) {
            return band.distance[to] < band.distance[from];
        });
        for (size_t i = 0; i < faces.size(); ++i)
            if (paint.label[i] >= 0) faces[i].color = paint.label[i];
    }
};
}
