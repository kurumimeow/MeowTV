#include "ImGuiTheme.hpp"
#include <imgui.h>

namespace MeowTV
{
    void ApplyImGuiTheme(float uiScale)
    {
        ImGuiStyle& style = ImGui::GetStyle();
        // Rebuild from the default style before scaling so DPI changes never
        // multiply dimensions that were scaled by a previous DPI setting.
        style = ImGuiStyle();

        style.WindowPadding = ImVec2(14.0f, 14.0f);
        style.FramePadding = ImVec2(12.0f, 8.0f);
        style.CellPadding = ImVec2(8.0f, 7.0f);
        style.ItemSpacing = ImVec2(9.0f, 8.0f);
        style.ItemInnerSpacing = ImVec2(7.0f, 5.0f);
        style.TouchExtraPadding = ImVec2(0.0f, 0.0f);

        style.IndentSpacing = 20.0f;
        style.ScrollbarSize = 12.0f;
        style.GrabMinSize = 12.0f;
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBorderSize = 0.0f;
        style.WindowRounding = 12.0f;
        style.ChildRounding = 10.0f;
        style.FrameRounding = 8.0f;
        style.PopupRounding = 9.0f;
        style.ScrollbarRounding = 10.0f;
        style.GrabRounding = 8.0f;
        style.TabRounding = 7.0f;

        auto& colors = style.Colors;
        colors[ImGuiCol_Text] = ImVec4(0.94f, 0.96f, 0.99f, 1.00f);
        colors[ImGuiCol_TextDisabled] = ImVec4(0.52f, 0.57f, 0.65f, 1.00f);
        colors[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.050f, 0.073f, 1.00f);
        colors[ImGuiCol_ChildBg] = ImVec4(0.035f, 0.050f, 0.073f, 1.00f);
        colors[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.071f, 0.098f, 0.99f);
        colors[ImGuiCol_Border] = ImVec4(0.24f, 0.29f, 0.36f, 0.85f);
        colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
        colors[ImGuiCol_FrameBg] = ImVec4(0.095f, 0.120f, 0.158f, 1.00f);
        colors[ImGuiCol_FrameBgHovered] = ImVec4(0.135f, 0.170f, 0.220f, 1.00f);
        colors[ImGuiCol_FrameBgActive] = ImVec4(0.16f, 0.22f, 0.31f, 1.00f);
        colors[ImGuiCol_TitleBg] = ImVec4(0.055f, 0.083f, 0.125f, 1.00f);
        colors[ImGuiCol_TitleBgActive] = ImVec4(0.075f, 0.110f, 0.165f, 1.00f);
        colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.055f, 0.083f, 0.125f, 1.00f);
        colors[ImGuiCol_MenuBarBg] = ImVec4(0.035f, 0.050f, 0.073f, 1.00f);
        colors[ImGuiCol_ScrollbarBg] = ImVec4(0.025f, 0.035f, 0.050f, 0.55f);
        colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.28f, 0.32f, 0.38f, 0.90f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.36f, 0.41f, 0.49f, 1.00f);
        colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.42f, 0.49f, 0.59f, 1.00f);
        colors[ImGuiCol_CheckMark] = ImVec4(0.76f, 0.86f, 1.00f, 1.00f);
        colors[ImGuiCol_SliderGrab] = ImVec4(0.25f, 0.55f, 0.95f, 1.00f);
        colors[ImGuiCol_SliderGrabActive] = ImVec4(0.32f, 0.64f, 1.00f, 1.00f);
        colors[ImGuiCol_Button] = ImVec4(0.12f, 0.16f, 0.22f, 1.00f);
        colors[ImGuiCol_ButtonHovered] = ImVec4(0.17f, 0.23f, 0.32f, 1.00f);
        colors[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.32f, 0.49f, 1.00f);
        colors[ImGuiCol_Header] = ImVec4(0.17f, 0.39f, 0.70f, 1.00f);
        colors[ImGuiCol_HeaderHovered] = ImVec4(0.13f, 0.18f, 0.25f, 1.00f);
        colors[ImGuiCol_HeaderActive] = ImVec4(0.20f, 0.46f, 0.82f, 1.00f);
        colors[ImGuiCol_Separator] = ImVec4(0.22f, 0.27f, 0.34f, 0.90f);
        colors[ImGuiCol_SeparatorHovered] = ImVec4(0.28f, 0.53f, 0.86f, 1.00f);
        colors[ImGuiCol_SeparatorActive] = ImVec4(0.32f, 0.62f, 1.00f, 1.00f);
        colors[ImGuiCol_ResizeGrip] = ImVec4(0.20f, 0.44f, 0.75f, 0.25f);
        colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.24f, 0.53f, 0.91f, 0.67f);
        colors[ImGuiCol_ResizeGripActive] = ImVec4(0.29f, 0.61f, 1.00f, 0.95f);
        colors[ImGuiCol_Tab] = ImVec4(0.065f, 0.095f, 0.145f, 1.00f);
        colors[ImGuiCol_TabHovered] = ImVec4(0.16f, 0.38f, 0.69f, 1.00f);
        colors[ImGuiCol_TabSelected] = ImVec4(0.13f, 0.30f, 0.55f, 1.00f);
        colors[ImGuiCol_TabSelectedOverline] = ImVec4(0.32f, 0.64f, 1.00f, 1.00f);
        colors[ImGuiCol_DockingPreview] = ImVec4(0.22f, 0.52f, 0.92f, 0.70f);
        colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.025f, 0.035f, 0.050f, 1.00f);

        if (uiScale > 0.0f && uiScale != 1.0f)
            style.ScaleAllSizes(uiScale);
    }
}
