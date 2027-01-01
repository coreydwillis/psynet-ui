#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/hud_layout.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/ui_scale.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void write_text(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    out << content;
}

MenuRow make_row(const char* id, const char* label, const char* group, const char* value_text,
                  const char* shortcut, MenuRowTone tone = MenuRowTone::None, bool risky = false) {
    MenuRow r;
    r.id = id;
    r.label = label;
    r.group = group;
    r.value_text = value_text;
    r.shortcut = shortcut;
    r.tone = tone;
    r.risky = risky;
    return r;
}

OverlayFrameState make_hud_chat_state(int w, int h, int scale_pct) {
    OverlayFrameState s;
    s.screen_w = w;
    s.screen_h = h;
    s.ui_scale_percent = scale_pct;
    s.time_sec = 0.25f;
    s.modal_open_sec = 1.0f;
    s.fps = 60;
    s.status_line = "ONLINE | SKY-482 | 4/8";
    s.status_state = StatusState::Connected;
    s.safe_zones = SafeZones::standard_hud_example();
    s.toasts.push_back(HudToast{"Host verified", MessageKind::Success, 1.0f, 10.0f, ""});
    s.toasts.push_back(HudToast{"Alert test", MessageKind::Alert, 2.0f, 10.0f, ""});
    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Cyan;
    s.mode_panel.title = "BEACON RUN";
    s.mode_panel.subtitle = "Cloud Deck";
    s.mode_panel.role_banner = "RUNNER";
    s.mode_panel.progress_fraction = 0.5f;
    s.mode_panel.progress_label = "1:30 LEFT";
    s.mode_panel.local_rank_index = 1;
    s.mode_panel.scoreboard_lines = {"1. Alex 420", "2. You 380", "3. Sam 310"};
    s.mode_panel.show_radar = true;
    s.mode_panel.radar_footer = "BEACON 18M";
    s.mode_panel.radar_blips = {
        RadarBlip{0.3f, 0.5f, 18.0f, RadarBlipKind::Ping, true, false, false, "BCN"},
        RadarBlip{-0.4f, 0.2f, 12.0f, RadarBlipKind::Seeker, false, true, false, "TAG"},
    };
    s.mode_panel.hotkey_strip = "[F2] Menu  [F3] Chat  [Tab] Roster  |  [E] Ping";
    s.chat_overlay.open = true;
    s.chat_overlay.is_command_mode = true;
    s.chat_overlay.prompt_title = "CHAT";
    s.chat_overlay.input_text = "/mo";
    s.chat_overlay.ghost_suffix = "de beacon";
    s.chat_overlay.autocomplete_matches = {"/mode", "/mute"};
    s.chat_overlay.autocomplete_index = 0;
    s.chat_overlay.hint_line = "TAB COMPLETE | ENTER SEND | ESC CLOSE";
    s.chat_overlay.recent_lines = {"Connected", "Ready!"};
    s.chat_overlay.recent_kinds = {MessageKind::Info, MessageKind::Chat};
    s.chat_overlay.recent_senders = {"", "Alex"};
    return s;
}

OverlayFrameState make_quick_menu_state(int w, int h, int scale_pct) {
    OverlayFrameState s;
    s.screen_w = w;
    s.screen_h = h;
    s.ui_scale_percent = scale_pct;
    s.time_sec = 0.0f;
    s.modal_open_sec = 1.0f;
    s.safe_zones = SafeZones::standard_hud_example();
    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Lime;
    s.quick_menu.open = true;
    s.quick_menu.steady = true;
    s.quick_menu.title = "QUICK MENU";
    s.quick_menu.tabs = {"Play", "Invite", "Rules"};
    s.quick_menu.tab_index = 0;
    s.quick_menu.subtitle = "Room SKY-482";
    s.quick_menu.rows = {
        make_row("rules", "Read the Rules", "SESSION", "", ""),
        make_row("ff", "Friendly Fire", "OPTIONS", "ON", "", MenuRowTone::Positive, true),
        make_row("radar", "Compass Radar", "OPTIONS", "OFF", "", MenuRowTone::Negative),
        make_row("leave", "Leave Session", "EXIT", "", "ESC"),
    };
    s.quick_menu.selected_index = 1;
    s.quick_menu.footer_hint = "UP/DOWN SELECT | ENTER PICK | F2 CLOSE";
    return s;
}

OverlayFrameState make_join_state(int w, int h, int scale_pct) {
    OverlayFrameState s;
    s.screen_w = w;
    s.screen_h = h;
    s.ui_scale_percent = scale_pct;
    s.time_sec = 0.0f;
    s.modal_open_sec = 1.0f;
    s.safe_zones = SafeZones::standard_hud_example();
    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Lime;
    s.quick_menu.open = true;
    s.quick_menu.steady = true;
    s.quick_menu.show_row_numbers = false;
    s.quick_menu.title = "JOIN A GAME";
    s.quick_menu.tabs = {"Online (2)", "LAN (0)"};
    s.quick_menu.subtitle = "Sort: Lowest Ping";
    s.quick_menu.rows = {
        make_row("fav1", "* Skyline Patrol - Station Hub (3/8)", "FAVORITES", "", "34 ms"),
        make_row("pub1", "Cloud Deck Run (2/6)", "PUBLIC", "", "PASS"),
    };
    s.quick_menu.selected_index = 0;
    s.quick_menu.footer_hint = "ENTER JOIN | ESC BACK";
    return s;
}

void verify_invariants(const DrawList& list, const SafeZones& safe_zones, const TextMeasurer& measurer) {
    constexpr float kEps = 0.5f;
    const float vw = list.layout_w;
    const float vh = list.layout_h;
    int clip_depth = 0;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            ++clip_depth;
            continue;
        }
        if (cmd.kind == DrawCommandKind::PopClip) {
            CHECK(clip_depth > 0);
            --clip_depth;
            continue;
        }
        if (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect) {
            CHECK(cmd.rect.x >= -kEps);
            CHECK(cmd.rect.y >= -kEps);
            CHECK(cmd.rect.right() <= vw + kEps);
            CHECK(cmd.rect.bottom() <= vh + kEps);
        }
        if (cmd.kind == DrawCommandKind::TextRun) {
            CHECK(cmd.rect.x >= -kEps);
            CHECK(cmd.rect.y >= -kEps);
            CHECK(cmd.rect.right() <= vw + kEps);
            CHECK(cmd.rect.bottom() <= vh + kEps);
            const float measured = measurer.measure(cmd.text, cmd.font_size, cmd.bold).width;
            CHECK(measured <= cmd.rect.w + 0.1f);
        }
        if (cmd.role == "radar" && (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect)) {
            CHECK(!safe_zones.overlaps_any(cmd.rect, vw, vh));
        }
        if ((cmd.role == "hotkey_strip" || cmd.role == "chat") && cmd.kind == DrawCommandKind::FillRect) {
            for (const SafeZone& z : safe_zones.zones) {
                if (z.kind == SafeZoneKind::BottomRightHud) {
                    CHECK(!cmd.rect.intersects(z.to_layout_rect(vw, vh)));
                }
            }
        }
    }
    CHECK(clip_depth == 0);
}

} // namespace

int main(int argc, char** argv) {
    const std::string root = PSYNET_UI_SOURCE_DIR;
    const bool write_goldens = (argc >= 2 && std::strcmp(argv[1], "--write-goldens") == 0);

    const Theme theme = default_theme();
    const TextMeasurer measurer{};

    // Determinism and theme-swap invariance
    const OverlayFrameState det_state = make_hud_chat_state(1280, 720, 100);
    const DrawList d1 = build_overlay_draw_list(det_state, theme, measurer);
    const DrawList d2 = build_overlay_draw_list(det_state, theme, measurer);
    CHECK(format_draw_list(d1) == format_draw_list(d2));

    Theme alt_theme = theme;
    const Color custom_cyan{0x12, 0xEF, 0xDD, 0xFF};
    alt_theme.set_color(ColorToken::AccentCyan, custom_cyan);
    const DrawList d_alt = build_overlay_draw_list(det_state, alt_theme, measurer);
    CHECK(format_draw_list(d1) == format_draw_list(d_alt));
    bool found_cyan = false;
    for (const DrawCommand& cmd : d_alt.commands) {
        if (cmd.color.token == ColorToken::AccentCyan) {
            const Color resolved = resolve_color(cmd.color, alt_theme);
            CHECK(resolved.r == custom_cyan.r && resolved.g == custom_cyan.g && resolved.b == custom_cyan.b);
            found_cyan = true;
            break;
        }
    }
    CHECK(found_cyan);

    // Resolution and UI scale matrix across standard and tiny screens (English and qps-ploc pseudolocale)
    StringCatalog ploc_cat;
    const StringLoadResult ploc_res = ploc_cat.load_locale_file(root + "/strings/qps-ploc.strings.json");
    CHECK(ploc_res.ok);
    ploc_cat.set_locale("qps-ploc");

    const int screens[][2] = {{400, 300}, {640, 480}, {1280, 720}, {1280, 800},
                              {1920, 1080}, {3440, 1440}, {3840, 2160}};
    const int scales[] = {50, 100, 200};
    for (const auto& s : screens) {
        for (const int pct : scales) {
            const OverlayFrameState hud = make_hud_chat_state(s[0], s[1], pct);
            verify_invariants(build_overlay_draw_list(hud, theme, measurer), hud.safe_zones, measurer);
            verify_invariants(build_overlay_draw_list(hud, theme, measurer, &ploc_cat), hud.safe_zones, measurer);

            const OverlayFrameState menu = make_quick_menu_state(s[0], s[1], pct);
            verify_invariants(build_overlay_draw_list(menu, theme, measurer), menu.safe_zones, measurer);
            verify_invariants(build_overlay_draw_list(menu, theme, measurer, &ploc_cat), menu.safe_zones, measurer);

            const OverlayFrameState join = make_join_state(s[0], s[1], pct);
            verify_invariants(build_overlay_draw_list(join, theme, measurer), join.safe_zones, measurer);
            verify_invariants(build_overlay_draw_list(join, theme, measurer, &ploc_cat), join.safe_zones, measurer);

            // Hotkey strip visible (chat closed) respects bottom-right safe zone
            OverlayFrameState hot = make_hud_chat_state(s[0], s[1], pct);
            hot.chat_overlay.open = false;
            verify_invariants(build_overlay_draw_list(hot, theme, measurer), hot.safe_zones, measurer);
            verify_invariants(build_overlay_draw_list(hot, theme, measurer, &ploc_cat), hot.safe_zones, measurer);
        }
    }

    // Stress cases: empty state, 150-char UTF-8 names, 64 scrollable rooms, 8-player roster, docked menu hides radar
    {
        OverlayFrameState empty_state;
        const DrawList empty_list = build_overlay_draw_list(empty_state, theme, measurer);
        CHECK(empty_list.commands.empty());

        OverlayFrameState stress = make_hud_chat_state(1280, 720, 100);
        const std::string long_name = std::string(140, 'A') + "_\xC3\xA9\xC3\xB6\xC5\x82";
        stress.status_line = long_name;
        stress.toasts.push_back(HudToast{long_name, MessageKind::Info, 0.5f, 10.0f, ""});
        stress.roster_lines.push_back("ROSTER (8/8)");
        for (int i = 0; i < 8; ++i) {
            stress.roster_lines.push_back(std::to_string(i + 1) + ". " + long_name);
        }
        stress.local_roster_index = 2;
        stress.quick_menu.open = true;
        stress.quick_menu.dock_left = true;
        stress.quick_menu.selected_index = 32;
        stress.quick_menu.items.clear();
        for (int i = 0; i < 64; ++i) {
            stress.quick_menu.items.push_back("Room #" + std::to_string(i + 1) + " - " + long_name);
        }
        const DrawList stress_list = build_overlay_draw_list(stress, theme, measurer);
        verify_invariants(stress_list, stress.safe_zones, measurer);
        bool saw_radar = false;
        bool saw_scrollbar = false;
        for (const DrawCommand& cmd : stress_list.commands) {
            if (cmd.role == "radar") saw_radar = true;
            if (cmd.role == "scrollbar") saw_scrollbar = true;
        }
        CHECK(!saw_radar);
        CHECK(saw_scrollbar);
    }

    // Golden draw list snapshots
    struct GoldenCase {
        const char* rel_path;
        DrawList list;
    };
    const std::vector<GoldenCase> goldens = {
        {"/tests/golden/hud_chat_1280x720.txt",
         build_overlay_draw_list(make_hud_chat_state(1280, 720, 100), theme, measurer)},
        {"/tests/golden/quick_menu_1920x1080.txt",
         build_overlay_draw_list(make_quick_menu_state(1920, 1080, 100), theme, measurer)},
        {"/tests/golden/join_1280x800.txt",
         build_overlay_draw_list(make_join_state(1280, 800, 100), theme, measurer)},
    };
    for (const GoldenCase& g : goldens) {
        const std::string actual = format_draw_list(g.list);
        const std::string path = root + g.rel_path;
        if (write_goldens) {
            write_text(path, actual);
        } else {
            const std::string expected = read_text(path);
            CHECK(!expected.empty());
            CHECK(actual == expected);
        }
    }

    return failures == 0 ? 0 : 1;
}
