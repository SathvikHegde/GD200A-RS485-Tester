#pragma once

#include "imgui.h"

namespace Theme {

enum ThemeType {
    THEME_CYBER_OBSIDIAN = 0,
    THEME_SLATE_INDUSTRIAL,
    THEME_HIGH_CONTRAST_SCADA,
    THEME_AMBER_MONOCHROME,
    THEME_COUNT
};

inline const char* getThemeName(int themeIdx) {
    switch (themeIdx) {
        case THEME_CYBER_OBSIDIAN: return "Cyber Obsidian (Neon Cyan/Emerald)";
        case THEME_SLATE_INDUSTRIAL: return "Slate Industrial (Deep Navy)";
        case THEME_HIGH_CONTRAST_SCADA: return "High-Contrast SCADA (Black/Yellow)";
        case THEME_AMBER_MONOCHROME: return "Amber Monochromatic (Industrial CRT)";
        default: return "Cyber Obsidian";
    }
}

inline void applyTheme(int themeIdx, float scale = 1.25f) {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // Window & Frame Geometry scaled
    style.WindowRounding    = 8.0f * scale;
    style.ChildRounding     = 6.0f * scale;
    style.FrameRounding     = 5.0f * scale;
    style.PopupRounding     = 6.0f * scale;
    style.ScrollbarRounding = 6.0f * scale;
    style.GrabRounding      = 4.0f * scale;
    style.TabRounding       = 6.0f * scale;

    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(12.0f * scale, 12.0f * scale);
    style.FramePadding      = ImVec2(10.0f * scale, 6.0f * scale);
    style.ItemSpacing       = ImVec2(10.0f * scale, 8.0f * scale);
    style.ItemInnerSpacing  = ImVec2(6.0f * scale, 6.0f * scale);
    style.ScrollbarSize     = 16.0f * scale;
    style.GrabMinSize       = 14.0f * scale;

    switch (themeIdx) {
        case THEME_SLATE_INDUSTRIAL: {
            const ImVec4 bgDeep       = ImVec4(0.08f, 0.10f, 0.14f, 1.00f);
            const ImVec4 bgPanel      = ImVec4(0.12f, 0.15f, 0.20f, 1.00f);
            const ImVec4 bgChild      = ImVec4(0.16f, 0.20f, 0.26f, 1.00f);
            const ImVec4 bgPopup      = ImVec4(0.13f, 0.16f, 0.22f, 0.98f);
            const ImVec4 borderCol    = ImVec4(0.25f, 0.32f, 0.42f, 0.80f);
            const ImVec4 textPrimary  = ImVec4(0.92f, 0.96f, 1.00f, 1.00f);
            const ImVec4 textDim      = ImVec4(0.55f, 0.64f, 0.75f, 1.00f);
            const ImVec4 accentBlue   = ImVec4(0.15f, 0.55f, 0.95f, 1.00f);
            const ImVec4 accentBlueH  = ImVec4(0.25f, 0.65f, 1.00f, 1.00f);
            const ImVec4 accentBlueA  = ImVec4(0.10f, 0.45f, 0.85f, 1.00f);

            colors[ImGuiCol_Text]                  = textPrimary;
            colors[ImGuiCol_TextDisabled]          = textDim;
            colors[ImGuiCol_WindowBg]              = bgDeep;
            colors[ImGuiCol_ChildBg]               = bgPanel;
            colors[ImGuiCol_PopupBg]               = bgPopup;
            colors[ImGuiCol_Border]                = borderCol;
            colors[ImGuiCol_FrameBg]               = bgChild;
            colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.20f, 0.26f, 0.34f, 1.00f);
            colors[ImGuiCol_FrameBgActive]         = ImVec4(0.24f, 0.32f, 0.42f, 1.00f);
            colors[ImGuiCol_TitleBg]               = bgPanel;
            colors[ImGuiCol_TitleBgActive]         = ImVec4(0.15f, 0.20f, 0.28f, 1.00f);
            colors[ImGuiCol_MenuBarBg]             = bgPanel;
            colors[ImGuiCol_ScrollbarBg]           = bgDeep;
            colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.25f, 0.32f, 0.42f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.35f, 0.44f, 0.58f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabActive]   = accentBlue;
            colors[ImGuiCol_CheckMark]             = accentBlue;
            colors[ImGuiCol_SliderGrab]            = accentBlue;
            colors[ImGuiCol_SliderGrabActive]      = accentBlueH;
            colors[ImGuiCol_Button]                = ImVec4(0.18f, 0.25f, 0.34f, 1.00f);
            colors[ImGuiCol_ButtonHovered]         = ImVec4(0.24f, 0.34f, 0.46f, 1.00f);
            colors[ImGuiCol_ButtonActive]          = accentBlueA;
            colors[ImGuiCol_Header]                = ImVec4(0.20f, 0.28f, 0.38f, 1.00f);
            colors[ImGuiCol_HeaderHovered]         = ImVec4(0.26f, 0.36f, 0.48f, 1.00f);
            colors[ImGuiCol_HeaderActive]          = accentBlueA;
            colors[ImGuiCol_Separator]             = borderCol;
            colors[ImGuiCol_Tab]                   = ImVec4(0.14f, 0.18f, 0.25f, 1.00f);
            colors[ImGuiCol_TabHovered]            = ImVec4(0.22f, 0.30f, 0.42f, 1.00f);
            colors[ImGuiCol_TabActive]             = ImVec4(0.18f, 0.25f, 0.35f, 1.00f);
            colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.15f, 0.20f, 0.28f, 1.00f);
            colors[ImGuiCol_TableBorderStrong]     = borderCol;
            colors[ImGuiCol_TableBorderLight]      = ImVec4(0.20f, 0.26f, 0.35f, 0.60f);
            break;
        }

        case THEME_HIGH_CONTRAST_SCADA: {
            const ImVec4 bgDeep       = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
            const ImVec4 bgPanel      = ImVec4(0.05f, 0.05f, 0.05f, 1.00f);
            const ImVec4 bgChild      = ImVec4(0.09f, 0.09f, 0.09f, 1.00f);
            const ImVec4 bgPopup      = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
            const ImVec4 borderCol    = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
            const ImVec4 textPrimary  = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
            const ImVec4 textDim      = ImVec4(0.70f, 0.70f, 0.70f, 1.00f);
            const ImVec4 accentYellow = ImVec4(1.00f, 0.85f, 0.00f, 1.00f);

            colors[ImGuiCol_Text]                  = textPrimary;
            colors[ImGuiCol_TextDisabled]          = textDim;
            colors[ImGuiCol_WindowBg]              = bgDeep;
            colors[ImGuiCol_ChildBg]               = bgPanel;
            colors[ImGuiCol_PopupBg]               = bgPopup;
            colors[ImGuiCol_Border]                = borderCol;
            colors[ImGuiCol_FrameBg]               = bgChild;
            colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
            colors[ImGuiCol_FrameBgActive]         = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
            colors[ImGuiCol_TitleBg]               = bgPanel;
            colors[ImGuiCol_TitleBgActive]         = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_MenuBarBg]             = bgPanel;
            colors[ImGuiCol_ScrollbarBg]           = bgDeep;
            colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabHovered]  = accentYellow;
            colors[ImGuiCol_ScrollbarGrabActive]   = accentYellow;
            colors[ImGuiCol_CheckMark]             = accentYellow;
            colors[ImGuiCol_SliderGrab]            = accentYellow;
            colors[ImGuiCol_SliderGrabActive]      = accentYellow;
            colors[ImGuiCol_Button]                = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_ButtonHovered]         = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_ButtonActive]          = accentYellow;
            colors[ImGuiCol_Header]                = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
            colors[ImGuiCol_HeaderHovered]         = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_HeaderActive]          = accentYellow;
            colors[ImGuiCol_Separator]             = borderCol;
            colors[ImGuiCol_Tab]                   = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
            colors[ImGuiCol_TabHovered]            = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
            colors[ImGuiCol_TabActive]             = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
            colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_TableBorderStrong]     = borderCol;
            colors[ImGuiCol_TableBorderLight]      = ImVec4(0.25f, 0.25f, 0.25f, 0.80f);
            break;
        }

        case THEME_AMBER_MONOCHROME: {
            const ImVec4 bgDeep       = ImVec4(0.06f, 0.04f, 0.01f, 1.00f);
            const ImVec4 bgPanel      = ImVec4(0.10f, 0.07f, 0.02f, 1.00f);
            const ImVec4 bgChild      = ImVec4(0.14f, 0.09f, 0.03f, 1.00f);
            const ImVec4 bgPopup      = ImVec4(0.12f, 0.08f, 0.02f, 0.98f);
            const ImVec4 borderCol    = ImVec4(0.45f, 0.30f, 0.08f, 0.80f);
            const ImVec4 textPrimary  = ImVec4(1.00f, 0.75f, 0.20f, 1.00f); // Amber phosphor
            const ImVec4 textDim      = ImVec4(0.65f, 0.45f, 0.15f, 1.00f);
            const ImVec4 accentAmber  = ImVec4(1.00f, 0.70f, 0.00f, 1.00f);

            colors[ImGuiCol_Text]                  = textPrimary;
            colors[ImGuiCol_TextDisabled]          = textDim;
            colors[ImGuiCol_WindowBg]              = bgDeep;
            colors[ImGuiCol_ChildBg]               = bgPanel;
            colors[ImGuiCol_PopupBg]               = bgPopup;
            colors[ImGuiCol_Border]                = borderCol;
            colors[ImGuiCol_FrameBg]               = bgChild;
            colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.22f, 0.15f, 0.04f, 1.00f);
            colors[ImGuiCol_FrameBgActive]         = ImVec4(0.28f, 0.19f, 0.06f, 1.00f);
            colors[ImGuiCol_TitleBg]               = bgPanel;
            colors[ImGuiCol_TitleBgActive]         = ImVec4(0.16f, 0.11f, 0.03f, 1.00f);
            colors[ImGuiCol_MenuBarBg]             = bgPanel;
            colors[ImGuiCol_ScrollbarBg]           = bgDeep;
            colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.35f, 0.24f, 0.08f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabHovered]  = accentAmber;
            colors[ImGuiCol_ScrollbarGrabActive]   = accentAmber;
            colors[ImGuiCol_CheckMark]             = accentAmber;
            colors[ImGuiCol_SliderGrab]            = accentAmber;
            colors[ImGuiCol_SliderGrabActive]      = accentAmber;
            colors[ImGuiCol_Button]                = ImVec4(0.18f, 0.12f, 0.04f, 1.00f);
            colors[ImGuiCol_ButtonHovered]         = ImVec4(0.28f, 0.19f, 0.06f, 1.00f);
            colors[ImGuiCol_ButtonActive]          = accentAmber;
            colors[ImGuiCol_Header]                = ImVec4(0.22f, 0.15f, 0.05f, 1.00f);
            colors[ImGuiCol_HeaderHovered]         = ImVec4(0.30f, 0.20f, 0.07f, 1.00f);
            colors[ImGuiCol_HeaderActive]          = accentAmber;
            colors[ImGuiCol_Separator]             = borderCol;
            colors[ImGuiCol_Tab]                   = ImVec4(0.14f, 0.09f, 0.03f, 1.00f);
            colors[ImGuiCol_TabHovered]            = ImVec4(0.24f, 0.16f, 0.05f, 1.00f);
            colors[ImGuiCol_TabActive]             = ImVec4(0.20f, 0.13f, 0.04f, 1.00f);
            colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.16f, 0.11f, 0.03f, 1.00f);
            colors[ImGuiCol_TableBorderStrong]     = borderCol;
            colors[ImGuiCol_TableBorderLight]      = ImVec4(0.25f, 0.17f, 0.05f, 0.60f);
            break;
        }

        case THEME_CYBER_OBSIDIAN:
        default: {
            const ImVec4 bgDeep       = ImVec4(0.07f, 0.09f, 0.11f, 1.00f);
            const ImVec4 bgPanel      = ImVec4(0.11f, 0.14f, 0.18f, 1.00f);
            const ImVec4 bgChild      = ImVec4(0.14f, 0.17f, 0.22f, 1.00f);
            const ImVec4 bgPopup      = ImVec4(0.12f, 0.15f, 0.20f, 0.98f);
            const ImVec4 borderCol    = ImVec4(0.22f, 0.28f, 0.36f, 0.80f);
            const ImVec4 textPrimary  = ImVec4(0.92f, 0.95f, 0.98f, 1.00f);
            const ImVec4 textDim      = ImVec4(0.55f, 0.62f, 0.70f, 1.00f);
            const ImVec4 accentCyan   = ImVec4(0.00f, 0.75f, 0.95f, 1.00f);
            const ImVec4 accentCyanH  = ImVec4(0.20f, 0.85f, 1.00f, 1.00f);
            const ImVec4 accentCyanA  = ImVec4(0.00f, 0.65f, 0.85f, 1.00f);

            colors[ImGuiCol_Text]                  = textPrimary;
            colors[ImGuiCol_TextDisabled]          = textDim;
            colors[ImGuiCol_WindowBg]              = bgDeep;
            colors[ImGuiCol_ChildBg]               = bgPanel;
            colors[ImGuiCol_PopupBg]               = bgPopup;
            colors[ImGuiCol_Border]                = borderCol;
            colors[ImGuiCol_FrameBg]               = bgChild;
            colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.18f, 0.23f, 0.30f, 1.00f);
            colors[ImGuiCol_FrameBgActive]         = ImVec4(0.22f, 0.28f, 0.36f, 1.00f);
            colors[ImGuiCol_TitleBg]               = bgPanel;
            colors[ImGuiCol_TitleBgActive]         = ImVec4(0.13f, 0.18f, 0.24f, 1.00f);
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
            colors[ImGuiCol_Tab]                   = ImVec4(0.12f, 0.16f, 0.22f, 1.00f);
            colors[ImGuiCol_TabHovered]            = ImVec4(0.20f, 0.27f, 0.36f, 1.00f);
            colors[ImGuiCol_TabActive]             = ImVec4(0.16f, 0.22f, 0.30f, 1.00f);
            colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.13f, 0.17f, 0.23f, 1.00f);
            colors[ImGuiCol_TableBorderStrong]     = borderCol;
            colors[ImGuiCol_TableBorderLight]      = ImVec4(0.18f, 0.23f, 0.30f, 0.60f);
            break;
        }
    }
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
