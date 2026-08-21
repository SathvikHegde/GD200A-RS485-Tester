#pragma once

#include "imgui.h"

namespace Theme {

inline void applyIndustrialDarkTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // Window & Frame Geometry
    style.WindowRounding    = 8.0f;
    style.ChildRounding     = 6.0f;
    style.FrameRounding     = 5.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 6.0f;

    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(12.0f, 12.0f);
    style.FramePadding      = ImVec2(8.0f, 5.0f);
    style.ItemSpacing       = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 6.0f);

    // Modern Industrial Slate / Deep Obsidian Color Palette
    const ImVec4 bgDeep       = ImVec4(0.07f, 0.09f, 0.11f, 1.00f); // #12171C
    const ImVec4 bgPanel      = ImVec4(0.11f, 0.14f, 0.18f, 1.00f); // #1C242E
    const ImVec4 bgChild      = ImVec4(0.14f, 0.17f, 0.22f, 1.00f); // #242C38
    const ImVec4 bgPopup      = ImVec4(0.12f, 0.15f, 0.20f, 0.98f);
    const ImVec4 borderCol    = ImVec4(0.22f, 0.28f, 0.36f, 0.80f);
    const ImVec4 textPrimary  = ImVec4(0.92f, 0.95f, 0.98f, 1.00f);
    const ImVec4 textDim      = ImVec4(0.55f, 0.62f, 0.70f, 1.00f);
    const ImVec4 accentCyan   = ImVec4(0.00f, 0.75f, 0.95f, 1.00f); // #00C0F2
    const ImVec4 accentCyanH  = ImVec4(0.20f, 0.85f, 1.00f, 1.00f);
    const ImVec4 accentCyanA  = ImVec4(0.00f, 0.65f, 0.85f, 1.00f);

    colors[ImGuiCol_Text]                  = textPrimary;
    colors[ImGuiCol_TextDisabled]          = textDim;
    colors[ImGuiCol_WindowBg]              = bgDeep;
    colors[ImGuiCol_ChildBg]               = bgPanel;
    colors[ImGuiCol_PopupBg]               = bgPopup;
    colors[ImGuiCol_Border]                = borderCol;
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]               = bgChild;
    colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.18f, 0.23f, 0.30f, 1.00f);
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.22f, 0.28f, 0.36f, 1.00f);
    colors[ImGuiCol_TitleBg]               = bgPanel;
    colors[ImGuiCol_TitleBgActive]         = ImVec4(0.13f, 0.18f, 0.24f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]      = bgDeep;
    colors[ImGuiCol_MenuBarBg]             = bgPanel;
    colors[ImGuiCol_ScrollbarBg]           = bgDeep;
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.25f, 0.32f, 0.40f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.35f, 0.44f, 0.55f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]   = accentCyan;
    colors[ImGuiCol_CheckMark]             = accentCyan;
    colors[ImGuiCol_SliderGrab]            = accentCyan;
    colors[ImGuiCol_SliderGrabActive]      = accentCyanH;
    colors[ImGuiCol_Button]                = ImVec4(0.16f, 0.22f, 0.29f, 1.00f);
    colors[ImGuiCol_ButtonHovered]         = ImVec4(0.22f, 0.30f, 0.40f, 1.00f);
    colors[ImGuiCol_ButtonActive]          = accentCyanA;
    colors[ImGuiCol_Header]                = ImVec4(0.18f, 0.24f, 0.32f, 1.00f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.24f, 0.32f, 0.42f, 1.00f);
    colors[ImGuiCol_HeaderActive]          = accentCyanA;
    colors[ImGuiCol_Separator]             = borderCol;
    colors[ImGuiCol_SeparatorHovered]      = accentCyan;
    colors[ImGuiCol_SeparatorActive]       = accentCyanH;
    colors[ImGuiCol_ResizeGrip]            = ImVec4(0.20f, 0.26f, 0.34f, 0.50f);
    colors[ImGuiCol_ResizeGripHovered]     = accentCyan;
    colors[ImGuiCol_ResizeGripActive]      = accentCyanH;
    colors[ImGuiCol_Tab]                   = ImVec4(0.12f, 0.16f, 0.22f, 1.00f);
    colors[ImGuiCol_TabHovered]            = ImVec4(0.20f, 0.27f, 0.36f, 1.00f);
    colors[ImGuiCol_TabActive]             = ImVec4(0.16f, 0.22f, 0.30f, 1.00f);
    colors[ImGuiCol_TabUnfocused]          = ImVec4(0.10f, 0.13f, 0.18f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.14f, 0.18f, 0.24f, 1.00f);
    colors[ImGuiCol_PlotLines]             = accentCyan;
    colors[ImGuiCol_PlotLinesHovered]      = accentCyanH;
    colors[ImGuiCol_PlotHistogram]         = ImVec4(0.00f, 0.85f, 0.45f, 1.00f);
    colors[ImGuiCol_PlotHistogramHovered]  = ImVec4(0.20f, 0.95f, 0.55f, 1.00f);
    colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.13f, 0.17f, 0.23f, 1.00f);
    colors[ImGuiCol_TableBorderStrong]     = borderCol;
    colors[ImGuiCol_TableBorderLight]      = ImVec4(0.18f, 0.23f, 0.30f, 0.60f);
    colors[ImGuiCol_TableRowBg]            = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_TableRowBgAlt]         = ImVec4(1.00f, 1.00f, 1.00f, 0.03f);
}

// Custom UI Accent Colors
constexpr ImVec4 COLOR_GREEN_RUN   = ImVec4(0.00f, 0.90f, 0.45f, 1.00f); // #00E673
constexpr ImVec4 COLOR_GREEN_HOV   = ImVec4(0.20f, 0.98f, 0.55f, 1.00f);
constexpr ImVec4 COLOR_AMBER_STOP  = ImVec4(1.00f, 0.75f, 0.00f, 1.00f); // #FFC000
constexpr ImVec4 COLOR_AMBER_HOV   = ImVec4(1.00f, 0.82f, 0.20f, 1.00f);
constexpr ImVec4 COLOR_RED_ESTOP   = ImVec4(1.00f, 0.15f, 0.25f, 1.00f); // #FF2640
constexpr ImVec4 COLOR_RED_HOV     = ImVec4(1.00f, 0.30f, 0.40f, 1.00f);
constexpr ImVec4 COLOR_CYAN_ACCENT = ImVec4(0.00f, 0.85f, 1.00f, 1.00f); // #00D9FF
constexpr ImVec4 COLOR_PURPLE_RST  = ImVec4(0.65f, 0.30f, 1.00f, 1.00f);
constexpr ImVec4 COLOR_GRAY_DIM    = ImVec4(0.40f, 0.45f, 0.52f, 1.00f);

} // namespace Theme
