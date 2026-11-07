#include "ui/Theme.h"

static ImVec4 scaleColor(const ImVec4 &base, float factor)
{
    ImVec4 result;
    result.x = base.x * factor;
    result.y = base.y * factor;
    result.z = base.z * factor;
    result.w = base.w;
    if (result.x > 1.0f)
    {
        result.x = 1.0f;
    }
    if (result.y > 1.0f)
    {
        result.y = 1.0f;
    }
    if (result.z > 1.0f)
    {
        result.z = 1.0f;
    }
    return result;
}

void Theme::apply(const AppState &state)
{
    if (state.themeMode == THEME_LIGHT)
    {
        ImGui::StyleColorsLight();
    }
    else
    {
        ImGui::StyleColorsDark();
    }

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = scaleColor(accent, 1.2f);
    ImVec4 accentActive = scaleColor(accent, 0.8f);

    ImGuiStyle &style = ImGui::GetStyle();
    style.FontScaleMain = state.fontScale;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.Colors[ImGuiCol_Button] = accent;
    style.Colors[ImGuiCol_ButtonHovered] = accentHovered;
    style.Colors[ImGuiCol_ButtonActive] = accentActive;
    style.Colors[ImGuiCol_Header] = accent;
    style.Colors[ImGuiCol_HeaderHovered] = accentHovered;
    style.Colors[ImGuiCol_HeaderActive] = accentActive;
    style.Colors[ImGuiCol_FrameBgActive] = accentActive;
    style.Colors[ImGuiCol_CheckMark] = accent;
    style.Colors[ImGuiCol_SliderGrab] = accent;
    style.Colors[ImGuiCol_SliderGrabActive] = accentActive;
    style.Colors[ImGuiCol_TabActive] = accent;
    style.Colors[ImGuiCol_TabHovered] = accentHovered;

    ImVec4 selected = accent;
    selected.w = 0.4f;
    style.Colors[ImGuiCol_TextSelectedBg] = selected;
}

ImVec4 Theme::clearColor(const AppState &state)
{
    if (state.themeMode == THEME_LIGHT)
    {
        return ImVec4(0.90f, 0.91f, 0.93f, 1.0f);
    }
    return ImVec4(0.15f, 0.16f, 0.21f, 1.0f);
}
