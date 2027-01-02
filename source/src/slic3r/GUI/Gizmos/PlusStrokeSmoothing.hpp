#pragma once

#include "libslic3r/Point.hpp"
#include "libslic3r/TriangleSelector.hpp"

namespace Slic3r::GUI {
class ImGuiWrapper;

namespace PlusStroke {
// Preferences are shared by the brush panels. Each painter keeps its own last hit.
struct Settings {
    bool stabilizer = false;
    bool stroke_smoothing = false;
    float strength = 40.f;
    float rope_length = 32.f;

    bool enabled() const { return stabilizer || stroke_smoothing; }

    Vec2d advance(const Vec2d& from, const Vec2d& target) const
    {
        if (!enabled()) return target;
        Vec2d goal = target;
        if (stroke_smoothing) {
            const Vec2d delta = target - from;
            const double distance = delta.norm();
            if (distance <= rope_length) return from;
            goal -= delta * (rope_length / distance);
        }
        // Stabilize only travel beyond the rope so small pulls still move the tip.
        if (!stabilizer || strength <= 0.f) return goal;
        const Vec2d travel = goal - from;
        const double distance = travel.norm();
        return from + travel * (distance / (distance + 0.2 * strength));
    }
};

inline Settings settings;

inline bool round_brush(TriangleSelector::CursorType cursor)
{
    return cursor == TriangleSelector::CIRCLE || cursor == TriangleSelector::SPHERE;
}

void panel(ImGuiWrapper& imgui);
void draw_rope(const Vec2d& tip, const Vec2d& mouse);
} // namespace PlusStroke
} // namespace Slic3r::GUI
