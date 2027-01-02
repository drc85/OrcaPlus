#pragma once
#include "imgui.h"

// Opt in per control without changing the behaviour of standard drags and sliders.
inline constexpr ImGuiSliderFlags ImGuiSliderFlags_PlusToolWheel = 1 << 8;
