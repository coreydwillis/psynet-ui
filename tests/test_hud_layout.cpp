#include "check.h"

#include "psynet_ui/hud_layout.h"
#include "psynet_ui/ui_scale.h"

#include <algorithm>
#include <cstddef>
#include <string>

using namespace psynet_ui;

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
    CHECK(ability_icons_width(1280) == 256);

    CHECK(card_reaches_radar(100, 250, 146, 200)); // a wide, tall card on a small screen
    CHECK(!card_reaches_radar(300, 250, 146, 200)); // beside it
    CHECK(!card_reaches_radar(100, 150, 146, 200)); // above it

    // At every screen and UI Scale, it ends above the portrait beside the game's dialogue (y = 320 of 480),
    // and there's still room above it for the status line (50) and a message
    const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1920, 1080}, {2560, 1080}, {3440, 1440}, {3840, 2160}, {400, 300}};
    for (const auto& s : screens) {
        for (const int percent : kUiScaleChoices) {
            const float scale = ui_scale_factor(s[0], s[1], percent);
            const float w = static_cast<float>(s[0]) / scale, h = static_cast<float>(s[1]) / scale;
            const float card = std::max(124.0f, std::min(212.0f, h * 0.165f)) + 26.0f; // the tallest of the two overlays
            const float top = radar_top(speech_box_top(h), card);
            CHECK((top + card) * scale <= static_cast<float>(s[1]) * 320.0f / 480.0f);
            CHECK(top >= 50.0f + kMessageRoom);
            // The chat box ends left of the ammo count (x = 457 of 640)
            CHECK((w - ability_ammo_width(w)) * scale <= static_cast<float>(s[0]) * 458.0f / 640.0f);
        }
    }
}

// Keys that don't fit are left out whole, and so is a divider with nothing after it
static void test_hotkey_fit() {
    auto up_to = [](std::size_t n) { return [n](const std::string& s) { return s.size() <= n; }; };
    const std::string keys = "[RMB] LEVITATE  [E] BLAST  |  [F2] MENU  [F3] CHAT";
    CHECK(fit_hotkeys(keys, up_to(200)) == keys);
    CHECK(fit_hotkeys(keys, up_to(keys.size() - 1)) == "[RMB] LEVITATE  [E] BLAST  |  [F2] MENU");
    CHECK(fit_hotkeys(keys, up_to(35)) == "[RMB] LEVITATE  [E] BLAST");
    CHECK(fit_hotkeys(keys, up_to(3)) == "[RMB] LEVITATE");
    CHECK(fit_hotkeys("", up_to(3)).empty());
}

int main() {
    test_radar_place();
    test_hotkey_fit();
    return failures == 0 ? 0 : 1;
}
