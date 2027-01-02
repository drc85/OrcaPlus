#pragma once

#include "libslic3r/Point.hpp"
#include "libslic3r/TriangleSelector.hpp"

namespace Slic3r::GUI {
class ImGuiWrapper;

namespace PlusStroke {
// Preferences are shared by the brush panels. Each painter keeps its own last hit.
struct Settings {
    bool enabled = false;
    int mode = 0;
    float strength = 40.f;
    float rope_length = 32.f;

    Vec2d advance(const Vec2d& from, const Vec2d& target) const
    {
        if (!enabled) return target;
        const Vec2d delta = target - from;
        const double distance = delta.norm();
        if (mode == 1) {
            if (distance <= rope_length) return from;
            return target - delta * (rope_length / distance);
        }
        // Dampen short movements more than long ones and bound lag on fast strokes.
        const double lag = 0.2 * strength;
        if (lag <= 0.) return target;
        return from + delta * (distance / (distance + lag));
    }
};

inline Settings settings;

inline bool round_brush(TriangleSelector::CursorType cursor)
{
    return cursor == TriangleSelector::CIRCLE || cursor == TriangleSelector::SPHERE;
}

void panel(ImGuiWrapper& imgui, float scale);
void draw_rope(const Vec2d& tip, const Vec2d& mouse);
} // namespace PlusStroke
} // namespace Slic3r::GUI
