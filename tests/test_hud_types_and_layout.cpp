#include "check.h"

#include "psynet_ui/hud_layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/ui_scale.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace psynet_ui;

int main() {
    // quick_menu_row splits trailing state tags into pills without duplicating them in text
    const auto row = [](const char* label) {
        const QuickMenuRow r = quick_menu_row(label);
        return r.text + "|" + r.tag;
    };
    CHECK(row("Compass Radar: ON") == "Compass Radar|ON");
    CHECK(row("Player Collision: OFF (Pass-Through)") == "Player Collision (Pass-Through)|OFF");
    CHECK(row("Sample Character  (ACTIVE)") == "Sample Character|ACTIVE");
    CHECK(row("Co-op Areas: Free-Roam ON (Restore Gates)") == "Co-op Areas: Free-Roam (Restore Gates)|ON");
    CHECK(row("Play: ONLINE") == "Play: ONLINE|");
    CHECK(row("Server Gravity: 100%") == "Server Gravity: 100%|");
    CHECK(row("Slot 1: READY") == "Slot 1|READY");
    CHECK(row("Room Access: LOCKED") == "Room Access|LOCKED");
    CHECK(quick_menu_row("Friendly Fire (PvP): ON").tone == QuickMenuRow::Tone::OnRisky);
    CHECK(quick_menu_row("One-Hit KO: ON").tone == QuickMenuRow::Tone::OnRisky);
    CHECK(quick_menu_row("Compass Radar: ON").tone == QuickMenuRow::Tone::On);
    CHECK(quick_menu_row("Compass Radar: OFF").tone == QuickMenuRow::Tone::Off);
    CHECK(is_state_badge("ON") && is_state_badge("OFF") && !is_state_badge("F2"));

    // RadarBlip effective_kind honors legacy bool flags and explicit kind
    RadarBlip b;
    CHECK(b.effective_kind() == RadarBlipKind::Teammate);
    b.kind = RadarBlipKind::Objective;
    CHECK(b.effective_kind() == RadarBlipKind::Objective);
    b.is_seeker = true;
    CHECK(b.effective_kind() == RadarBlipKind::Seeker);
    b.is_ping = true;
    CHECK(b.effective_kind() == RadarBlipKind::Ping);

    // Rect helpers
    const Rect r1{10.0f, 10.0f, 100.0f, 50.0f};
    const Rect r2{90.0f, 40.0f, 40.0f, 30.0f};
    const Rect r3{120.0f, 10.0f, 20.0f, 20.0f};
    CHECK(r1.intersects(r2) && !r1.intersects(r3));
    CHECK(r1.contains(50.0f, 30.0f) && !r1.contains(150.0f, 30.0f));
    CHECK((Rect{0.0f, 0.0f, 0.0f, 10.0f}.empty()));

    // SafeZones math
    const SafeZones empty = SafeZones::none();
    CHECK(std::fabs(empty.bottom_left_clearance_y(720.0f) - 720.0f) < 0.01f);
    CHECK(std::fabs(empty.bottom_right_reserved_w(1280.0f)) < 0.01f);
    const SafeZones standard = SafeZones::standard_hud_example();
    CHECK(std::fabs(standard.bottom_left_clearance_y(720.0f) - 480.0f) < 0.01f);
    CHECK(standard.bottom_right_reserved_w(1280.0f) > 360.0f);
    CHECK(standard.overlaps_any(Rect{10.0f, 500.0f, 100.0f, 100.0f}, 1280.0f, 720.0f));
    CHECK(!standard.overlaps_any(Rect{10.0f, 200.0f, 100.0f, 100.0f}, 1280.0f, 720.0f));

    // Radar placement and docked menu rules
    ModeHudPanel panel;
    QuickMenuOverlayState menu;
    panel.visible = true;
    panel.show_radar = true;
    CHECK(!radar_shown(panel, menu));
    panel.radar_blips.push_back(RadarBlip{});
    CHECK(radar_shown(panel, menu));
    menu.open = true;
    CHECK(radar_shown(panel, menu));
    menu.dock_left = true;
    CHECK(!radar_shown(panel, menu));
    CHECK(radar_top(600, 150) + 150 < 600);
    CHECK(card_reaches_radar(100, 250, 146, 200));
    CHECK(!card_reaches_radar(300, 250, 146, 200));
    CHECK(!card_reaches_radar(100, 150, 146, 200));

    // Across standard screens and UI scales, radar stays above the dialogue band
    const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720},
                              {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}};
    for (const auto& s : screens) {
        for (const int percent : kUiScaleChoices) {
            const float scale = ui_scale_factor(s[0], s[1], percent);
            const float w = static_cast<float>(s[0]) / scale;
            const float h = static_cast<float>(s[1]) / scale;
            const float card = std::clamp(h * 0.165f, 124.0f, 200.0f) + 26.0f;
            const float top = radar_top(standard.bottom_left_clearance_y(h), card);
            CHECK((top + card) * scale <= static_cast<float>(s[1]) * (2.0f / 3.0f) + 0.1f);
            CHECK(w - standard.bottom_right_reserved_w(w) <= w * (5.0f / 7.0f) + 0.1f);
        }
    }

    // Hotkey trimming drops whole keys and dangling dividers
    auto up_to = [](std::size_t n) { return [n](const std::string& s) { return s.size() <= n; }; };
    const std::string keys = "[RMB] ACTION  [E] PING  |  [F2] MENU  [F3] CHAT";
    CHECK(fit_hotkeys(keys, up_to(200)) == keys);
    CHECK(fit_hotkeys(keys, up_to(keys.size() - 1)) == "[RMB] ACTION  [E] PING  |  [F2] MENU");
    CHECK(fit_hotkeys(keys, up_to(30)) == "[RMB] ACTION  [E] PING");
    CHECK(fit_hotkeys(keys, up_to(3)) == "[RMB] ACTION");
    CHECK(fit_hotkeys("", up_to(3)).empty());

    return failures == 0 ? 0 : 1;
}
