#pragma once
#include <imgui/imgui.h>
#include <imgui/imgui_plus_slider.h>
#include <algorithm>
#include <type_traits>

namespace Slic3r::GUI {
template<class T>
inline bool plusToolSlider(const char *label, T *value, T lo, T hi, const char *format = "%d",
                           ImGuiSliderFlags flags = 0)
{
    constexpr bool integer = std::is_same_v<T, int>;
    constexpr auto type = integer ? ImGuiDataType_S32 : ImGuiDataType_Float;
    const float em = ImGui::GetFontSize();
    const float gap = em * .55f;
    float width = ImGui::CalcItemWidth();
    if (label[0] != '#') {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::SameLine(0, std::max(gap, 7.5f * em - ImGui::CalcTextSize(label).x));
        width = ImGui::GetContentRegionAvail().x;
    }
    const float field = std::min(width * .46f, em * (integer ? 3.5f : 5.3f));
    ImGui::PushID(label);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(1.f,.60f,.48f,.65f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(1.f,.55f,.31f,1.f));
    ImGui::SetNextItemWidth(std::max(1.f, width - gap - field));
    flags |= ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_PlusToolWheel;
    bool changed = ImGui::BBLSliderScalar("##track", type, value, &lo, &hi, format, flags);
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    ImGui::SameLine(0, gap);
    ImGui::SetNextItemWidth(std::max(1.f, field));
    // A logarithmic track still uses linear increments in its adjacent numeric field.
    changed |= ImGui::BBLDragScalar("##value", type, value, integer ? 1.f : .01f, &lo, &hi, format,
                                    flags & ~ImGuiSliderFlags_Logarithmic);
    ImGui::PopID();
    return changed;
}
}
