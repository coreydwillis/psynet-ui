#include "check.h"

#include "psynet_ui/hud_layout.h"
#include "psynet_ui/ui_scale.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

using namespace psynet_ui;

static void test_rect_and_safe_zones() {
    const Rect r1{10.0f, 10.0f, 100.0f, 50.0f};
    const Rect r2{90.0f, 40.0f, 40.0f, 30.0f};
    const Rect r3{120.0f, 10.0f, 20.0f, 20.0f};
    CHECK(r1.intersects(r2) && !r1.intersects(r3));
    CHECK(r1.contains(50.0f, 30.0f) && !r1.contains(150.0f, 30.0f));
    CHECK((Rect{0.0f, 0.0f, 0.0f, 10.0f}.empty()));

    const SafeZones empty = SafeZones::none();
    CHECK(std::fabs(empty.bottom_left_clearance_y(720.0f) - 720.0f) < 0.01f);
    CHECK(std::fabs(empty.bottom_right_reserved_w(1280.0f)) < 0.01f);

    const SafeZones standard = SafeZones::standard_hud_example();
    CHECK(std::fabs(standard.bottom_left_clearance_y(720.0f) - 480.0f) < 0.01f);
    CHECK(standard.bottom_right_reserved_w(1280.0f) > 360.0f);
    CHECK(standard.overlaps_any(Rect{10.0f, 500.0f, 100.0f, 100.0f}, 1280.0f, 720.0f));
    CHECK(!standard.overlaps_any(Rect{10.0f, 200.0f, 100.0f, 100.0f}, 1280.0f, 720.0f));
}

// The radar keeps out of the way of menus at the left edge, and of the game's own display
static void test_radar_place() {
    ModeHudPanel panel;
    QuickMenuOverlayState menu;
    panel.visible = panel.show_radar = true;
    CHECK(!radar_shown(panel, menu)); // nobody on it
    panel.radar_blips.push_back(RadarBlip{});
    CHECK(radar_shown(panel, menu));
    menu.open = true;
    CHECK(radar_shown(panel, menu));
    menu.dock_left = true;
    CHECK(!radar_shown(panel, menu));
    CHECK(radar_top(600, 150) + 150 < 600);

    CHECK(card_reaches_radar(100, 250, 146, 200)); // a wide, tall card on a small screen
    CHECK(!card_reaches_radar(300, 250, 146, 200)); // beside it
    CHECK(!card_reaches_radar(100, 150, 146, 200)); // above it

    const SafeZones standard = SafeZones::standard_hud_example();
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
}

// Keys that don't fit are left out whole, and so is a divider with nothing after it
static void test_hotkey_fit() {
    auto up_to = [](std::size_t n) { return [n](const std::string& s) { return s.size() <= n; }; };
    const std::string keys = "[RMB] ACTION  [E] PING  |  [F2] MENU  [F3] CHAT";
    CHECK(fit_hotkeys(keys, up_to(200)) == keys);
    CHECK(fit_hotkeys(keys, up_to(keys.size() - 1)) == "[RMB] ACTION  [E] PING  |  [F2] MENU");
    CHECK(fit_hotkeys(keys, up_to(30)) == "[RMB] ACTION  [E] PING");
    CHECK(fit_hotkeys(keys, up_to(3)) == "[RMB] ACTION");
    CHECK(fit_hotkeys("", up_to(3)).empty());
}

int main() {
    test_rect_and_safe_zones();
    test_radar_place();
    test_hotkey_fit();
    return failures == 0 ? 0 : 1;
}
