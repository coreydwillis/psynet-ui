#pragma once

// Deterministic headless layout engine converting overlay state and theme tokens into a DrawList.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/hud_layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

struct TextMetrics {
    float width = 0.0f;
    float height = 0.0f;
};

using TextMeasureFn = TextMetrics (*)(const std::string& text, float font_size, bool bold, void* user_data);

struct TextMeasurer {
    TextMeasureFn fn = nullptr;
    void* user_data = nullptr;

    TextMetrics measure(const std::string& text, float font_size, bool bold = false) const;
};

// Counts UTF-8 codepoints (treats malformed continuation bytes safely without splitting or looping).
std::size_t utf8_codepoint_count(const std::string& text);

// Truncates text on whole UTF-8 codepoint boundaries, appending "..." when needed so width <= max_width.
std::string fit_text_utf8(const std::string& text, float max_width, float font_size, bool bold,
                          const TextMeasurer& measurer);

struct OverlayFrameState {
    int screen_w = 1280;
    int screen_h = 720;
    int ui_scale_percent = 100;
    float time_sec = 0.0f;
    float modal_open_sec = 1.0f; // Time since current modal opened (deterministic easing)
    int fps = 0;
    std::string status_line;
    StatusState status_state = StatusState::Off;
    std::vector<HudToast> toasts;
    std::vector<std::string> roster_lines;
    int local_roster_index = -1;
    ModeHudPanel mode_panel;
    ChatOverlayState chat_overlay;
    QuickMenuOverlayState quick_menu;
    RulesPopupOverlayState rules_popup;
    RadialWheelOverlayState radial_wheel;
    std::vector<CustomHudPanel> custom_panels;
    ThemePreviewOverlayState theme_preview;
    FrameAccessibilityOptions accessibility;
    SafeZones safe_zones;
    bool hide_room_codes = false;
    bool game_menu_open = false;
};

// Builds a complete, clamped, token-colored DrawList for the frame.
// Same inputs always produce the exact same DrawList across all operating systems.
DrawList build_overlay_draw_list(const OverlayFrameState& state, const Theme& theme,
                                 const TextMeasurer& measurer = {}, const StringCatalog* strings = nullptr);

} // namespace psynet_ui
