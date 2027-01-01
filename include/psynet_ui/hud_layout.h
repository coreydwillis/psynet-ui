#pragma once

#include "psynet_ui/mode_hud_types.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

// Axis-aligned rectangle in layout coordinates (1280x720 reference space, scaled by ui_scale_factor).
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool empty() const { return w <= 0.0f || h <= 0.0f; }

    bool intersects(const Rect& other) const {
        if (empty() || other.empty()) return false;
        return x < other.right() && right() > other.x && y < other.bottom() && bottom() > other.y;
    }

    bool contains(float px, float py) const {
        return !empty() && px >= x && px <= right() && py >= y && py <= bottom();
    }
};

enum class SafeZoneKind : std::uint8_t {
    BottomLeftHud = 0,  // Dialogue portraits, subtitles or corner prompts (pushes radar upward)
    BottomRightHud = 1, // Ability icons, ammo counts or corner meters (trims hotkey strip and chat width)
    Custom = 2,         // Generic keep-clear area
};

// A normalized [0, 1] screen rectangle describing part of a game's own HUD that the overlay avoids.
struct SafeZone {
    std::string name;
    SafeZoneKind kind = SafeZoneKind::Custom;
    float x_frac = 0.0f;
    float y_frac = 0.0f;
    float w_frac = 0.0f;
    float h_frac = 0.0f;

    Rect to_layout_rect(float layout_w, float layout_h) const {
        return Rect{x_frac * layout_w, y_frac * layout_h, w_frac * layout_w, h_frac * layout_h};
    }
};

struct SafeZones {
    std::vector<SafeZone> zones;

    // Lowest Y coordinate available above any BottomLeftHud zone (defaults to layout_h).
    float bottom_left_clearance_y(float layout_h) const {
        float limit = layout_h;
        for (const SafeZone& z : zones) {
            if (z.kind == SafeZoneKind::BottomLeftHud && z.h_frac > 0.0f) {
                limit = std::min(limit, z.y_frac * layout_h);
            }
        }
        return std::max(0.0f, limit);
    }

    // Width reserved from the right edge by any BottomRightHud zone (defaults to 0).
    float bottom_right_reserved_w(float layout_w) const {
        float reserved = 0.0f;
        for (const SafeZone& z : zones) {
            if (z.kind == SafeZoneKind::BottomRightHud && z.w_frac > 0.0f) {
                const float from_right = (1.0f - z.x_frac) * layout_w;
                reserved = std::max(reserved, from_right);
            }
        }
        return std::clamp(reserved, 0.0f, layout_w);
    }

    bool overlaps_any(const Rect& rect, float layout_w, float layout_h) const {
        for (const SafeZone& z : zones) {
            if (rect.intersects(z.to_layout_rect(layout_w, layout_h))) return true;
        }
        return false;
    }

    static SafeZones none() { return SafeZones{}; }

    // Example layout matching a classic 4:3-stretched HUD with a bottom-left dialogue band
    // and bottom-right action icons/counters.
    static SafeZones standard_hud_example() {
        SafeZones out;
        out.zones.push_back(SafeZone{"dialogue_band", SafeZoneKind::BottomLeftHud, 0.0f, 2.0f / 3.0f, 0.60f, 1.0f / 3.0f});
        out.zones.push_back(SafeZone{"bottom_right_hud", SafeZoneKind::BottomRightHud, 5.0f / 7.0f, 0.80f, 2.0f / 7.0f, 0.20f});
        return out;
    }
};

// The top of the radar card when it sits just above another element.
template <typename T>
T radar_top(T top_of_below, T radar_h) {
    return top_of_below - static_cast<T>(8) - radar_h;
}

// Minimum free vertical room kept above the radar so at least the newest message stays visible.
inline constexpr int kMessageRoom = 32;

// On a small screen, the mode card at the top right can reach down toward the radar.
template <typename T>
bool card_reaches_radar(T card_left, T card_bottom, T radar_right, T radar_top_y) {
    return card_left < radar_right + static_cast<T>(8) && card_bottom + static_cast<T>(8) > radar_top_y;
}

// A menu docked at the left edge needs the radar's space, so the radar gives way to it.
inline bool radar_shown(const ModeHudPanel& panel, const QuickMenuOverlayState& menu) {
    return panel.visible && panel.show_radar && !panel.radar_blips.empty() && !(menu.open && menu.dock_left);
}

// Leaves whole keys out at the end of the hotkey strip until fits(strip) says there is room.
template <typename Fits>
std::string fit_hotkeys(std::string strip, Fits fits) {
    while (!fits(strip)) {
        const std::size_t cut = strip.rfind("  [");
        if (cut == std::string::npos || cut == 0) break;
        strip.resize(cut);
        while (!strip.empty() && (strip.back() == ' ' || strip.back() == '|')) strip.pop_back();
    }
    return strip;
}

} // namespace psynet_ui
