// Headless psynet-ui showcase harness (#23).
// Runs every major panel scene without a game or window, supports switching theme,
// UI scale, language, and input device, and can simulate slow servers, disconnects,
// host changes, and message floods.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/session_files.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_handoff.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct ShowcaseOptions {
    std::string scene = "all";
    std::string theme_path;
    std::string session_path;
    std::string status_out_path;
    std::string lang = "en";
    std::string device = "keyboard";
    int width = 1280;
    int height = 720;
    int scale_percent = 100;
    bool simulate_stress = false;
    bool invalid_arg = false;
    std::string arg_error;
};

ShowcaseOptions parse_args(int argc, char** argv) {
    ShowcaseOptions opt;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            return (i + 1 < argc) ? std::string(argv[++i]) : std::string();
        };
        if (arg == "--scene") opt.scene = next();
        else if (arg == "--theme") opt.theme_path = next();
        else if (arg == "--session") {
            opt.session_path = next();
            if (opt.session_path.empty()) {
                opt.invalid_arg = true;
                opt.arg_error = "--session requires a path";
            }
        } else if (arg == "--write-status") {
            opt.status_out_path = next();
            if (opt.status_out_path.empty()) {
                opt.invalid_arg = true;
                opt.arg_error = "--write-status requires a path";
            }
        }
        else if (arg == "--lang") opt.lang = next();
        else if (arg == "--device") opt.device = next();
        else if (arg == "--width") opt.width = std::max(320, std::atoi(next().c_str()));
        else if (arg == "--height") opt.height = std::max(240, std::atoi(next().c_str()));
        else if (arg == "--scale") opt.scale_percent = std::max(50, std::min(200, std::atoi(next().c_str())));
        else if (arg == "--simulate-stress") opt.simulate_stress = true;
    }
    return opt;
}

psynet_ui::DrawList build_hud_scene(const ShowcaseOptions& opt, bool disconnected, bool flooded) {
    psynet_ui::DrawList list;
    list.screen_w = opt.width;
    list.screen_h = opt.height;
    list.ui_scale = static_cast<float>(opt.scale_percent) / 100.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;

    const std::string status = disconnected ? "OFFLINE | RECONNECTING..." : "ONLINE | ROOM: DEMO-101 | 4/8 | 28ms";
    const psynet_ui::ColorToken st_tok = disconnected ? psynet_ui::ColorToken::StatusBad
                                                      : psynet_ui::ColorToken::StatusGood;
    list.fill_rect({16, 16, 360, 32}, psynet_ui::ColorToken::SurfaceCard, 0.95f, "status_bg");
    list.outline_rect({16, 16, 360, 32}, 1.5f, st_tok, 1.0f, "status_border");
    list.text_run({26, 23, 340, 20}, status, 14.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "status_text");

    const std::string hint = (opt.device == "controller") ? "[Y] Menu  [X] Chat" : "[F2] Menu  [T] Chat";
    list.fill_rect({980, 668, 280, 32}, psynet_ui::ColorToken::SurfacePanel, 0.9f, "hint_bg");
    list.text_run({992, 675, 256, 18}, hint, 13.0f, false, false, psynet_ui::ColorToken::TextSecondary, 1.0f, "hint_text");

    const int toast_count = flooded ? 24 : 3;
    for (int i = 0; i < toast_count; ++i) {
        const float y = 58.0f + static_cast<float>(i % 10) * 26.0f;
        list.fill_rect({16, y, 360, 22}, psynet_ui::ColorToken::SurfacePanel, 0.85f, "toast_bg");
        list.text_run({24, y + 3.0f, 340, 16},
                      flooded ? ("Flood message #" + std::to_string(i + 1)) : "Player joined the room",
                      12.0f, false, false, psynet_ui::ColorToken::MessageInfo, 1.0f, "toast_text");
    }
    return list;
}

psynet_ui::DrawList build_quick_menu_scene(const ShowcaseOptions& opt) {
    psynet_ui::DrawList list;
    list.screen_w = opt.width;
    list.screen_h = opt.height;
    list.ui_scale = static_cast<float>(opt.scale_percent) / 100.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;

    list.fill_rect({320, 110, 640, 480}, psynet_ui::ColorToken::SurfacePanel, 0.96f, "menu_bg");
    list.outline_rect({320, 110, 640, 480}, 2.0f, psynet_ui::ColorToken::BorderDefault, 1.0f, "menu_border");
    list.fill_rect({320, 110, 640, 48}, psynet_ui::ColorToken::SurfaceHeader, 1.0f, "menu_header");
    list.text_run({340, 124, 600, 24}, "QUICK MENU | PLAY  INVITE  RULES  THEME", 16.0f, true, true,
                  psynet_ui::ColorToken::TextPrimary, 1.0f, "menu_title");

    static const char* kRows[] = {
        "Read the Rules",
        "Copy Invite Code",
        "Switch Character",
        "Theme Settings",
        "Leave Session",
    };
    for (int i = 0; i < 5; ++i) {
        const float y = 180.0f + static_cast<float>(i) * 44.0f;
        const bool sel = (i == 0);
        list.fill_rect({340, y, 600, 36},
                       sel ? psynet_ui::ColorToken::SelectionFill : psynet_ui::ColorToken::SurfaceCard,
                       1.0f, "row_bg");
        list.text_run({356, y + 9.0f, 560, 18}, kRows[i], 14.0f, sel, false,
                      psynet_ui::ColorToken::TextPrimary, 1.0f, "row_text");
    }
    return list;
}

psynet_ui::DrawList build_lobby_scene(const ShowcaseOptions& opt, bool slow_server, bool host_changed) {
    psynet_ui::DrawList list;
    list.screen_w = opt.width;
    list.screen_h = opt.height;
    list.ui_scale = static_cast<float>(opt.scale_percent) / 100.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;

    list.fill_rect({140, 80, 1000, 560}, psynet_ui::ColorToken::SurfacePanel, 0.96f, "lobby_bg");
    list.outline_rect({140, 80, 1000, 560}, 2.0f, psynet_ui::ColorToken::BorderDefault, 1.0f, "lobby_border");
    const std::string header = host_changed ? "JOIN ROOMS (HOST CHANGED)" : "JOIN ROOMS";
    list.text_run({164, 100, 600, 24}, header, 18.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "lobby_hdr");

    const std::string ping = slow_server ? "420ms" : "28ms";
    for (int i = 0; i < 6; ++i) {
        const float y = 152.0f + static_cast<float>(i) * 52.0f;
        list.fill_rect({164, y, 952, 42}, psynet_ui::ColorToken::SurfaceCard, 1.0f, "room_row");
        list.text_run({180, y + 12.0f, 600, 18},
                      "Public Room " + std::to_string(i + 1) + "  |  3/8  |  " + ping,
                      14.0f, false, false, psynet_ui::ColorToken::TextPrimary, 1.0f, "room_text");
    }
    return list;
}

psynet_ui::DrawList build_radial_scene(const ShowcaseOptions& opt) {
    psynet_ui::DrawList list;
    list.screen_w = opt.width;
    list.screen_h = opt.height;
    list.ui_scale = static_cast<float>(opt.scale_percent) / 100.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;

    list.fill_circle(640.0f, 360.0f, 160.0f, 32, psynet_ui::ColorToken::SurfaceScrim, 0.75f, "wheel_bg");
    list.outline_circle(640.0f, 360.0f, 160.0f, 2.5f, 32, psynet_ui::ColorToken::AccentCyan, 1.0f, "wheel_ring");
    list.text_run({590.0f, 350.0f, 100.0f, 20.0f}, "Slot 1", 15.0f, true, true,
                  psynet_ui::ColorToken::TextPrimary, 1.0f, "wheel_label");
    return list;
}

bool run_scene(const std::string& name, const psynet_ui::DrawList& list, const psynet_ui::Theme& theme,
               psynet_ui::FontAtlas& atlas, psynet_ui::TriangleHandoff& handoff,
               const ShowcaseOptions& opt) {
    const auto frame = handoff.build(list, theme, atlas, opt.width, opt.height, 1.0f);
    std::cout << "scene=" << name
              << " verts=" << (frame.vertices ? frame.vertices->size() : 0u)
              << " indices=" << (frame.indices ? frame.indices->size() : 0u)
              << " cmds=" << (frame.commands ? frame.commands->size() : 0u)
              << " atlas_dirty=" << (frame.atlas_dirty ? 1 : 0)
              << " truncated=" << (frame.truncated ? 1 : 0) << "\n";
    return !frame.truncated && frame.vertices && !frame.vertices->empty();
}

} // namespace

int main(int argc, char** argv) {
    const ShowcaseOptions opt = parse_args(argc, argv);
    if (opt.invalid_arg) {
        std::cerr << opt.arg_error << "\n";
        return 1;
    }

    psynet_ui::Theme theme = psynet_ui::default_theme();
    if (!opt.theme_path.empty() && std::filesystem::exists(opt.theme_path)) {
        const auto loaded = psynet_ui::import_theme_file(theme, opt.theme_path);
        if (loaded.ok) {
            theme = loaded.theme;
            std::cout << "theme=" << opt.theme_path << "\n";
        } else {
            std::cerr << "Failed to load theme: " << opt.theme_path << "\n";
            return 1;
        }
    }

    const std::int64_t now_unix = static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    psynet_ui::SessionStatusFile out_status;
    out_status.game_id = "showcase";
    out_status.state = psynet_ui::ConnectionState::Disconnected;
    out_status.updated_at_unix = now_unix;

    if (!opt.session_path.empty()) {
        const auto loaded = psynet_ui::load_session_request_file(opt.session_path, now_unix);
        std::cout << "session_status=" << static_cast<int>(loaded.status)
                  << " game=" << loaded.session.game_id
                  << " room=" << loaded.session.room_code << "\n";
        if (loaded.status != psynet_ui::SessionLoadStatus::Ok) {
            std::cerr << "Session load failed: " << loaded.user_message << "\n";
            return 1;
        }
        out_status.game_id = loaded.session.game_id;
        out_status.room_code = loaded.session.room_code;
        out_status.state = psynet_ui::ConnectionState::Disconnected;
    }

    psynet_ui::FontAtlas atlas;
    psynet_ui::TriangleHandoff handoff;
    bool ok = true;

    const bool all = (opt.scene == "all");
    if (all || opt.scene == "hud") {
        ok = run_scene("hud", build_hud_scene(opt, false, false), theme, atlas, handoff, opt) && ok;
    }
    if (all || opt.scene == "quick_menu") {
        ok = run_scene("quick_menu", build_quick_menu_scene(opt), theme, atlas, handoff, opt) && ok;
    }
    if (all || opt.scene == "lobby") {
        ok = run_scene("lobby", build_lobby_scene(opt, false, false), theme, atlas, handoff, opt) && ok;
    }
    if (all || opt.scene == "radial") {
        ok = run_scene("radial", build_radial_scene(opt), theme, atlas, handoff, opt) && ok;
    }

    if (opt.simulate_stress) {
        ok = run_scene("stress_disconnected", build_hud_scene(opt, true, false), theme, atlas, handoff, opt) && ok;
        ok = run_scene("stress_flood", build_hud_scene(opt, false, true), theme, atlas, handoff, opt) && ok;
        ok = run_scene("stress_slow_server", build_lobby_scene(opt, true, false), theme, atlas, handoff, opt) && ok;
        ok = run_scene("stress_host_change", build_lobby_scene(opt, false, true), theme, atlas, handoff, opt) && ok;
    }

    if (!opt.status_out_path.empty()) {
        std::string err;
        if (!psynet_ui::write_session_status_file(opt.status_out_path, out_status, err)) {
            std::cerr << "Failed to write status file: " << err << "\n";
            return 1;
        }
        std::cout << "status_written=" << opt.status_out_path << "\n";
    }

    std::cout << "showcase=" << (ok ? "ok" : "failed") << "\n";
    return ok ? 0 : 1;
}
