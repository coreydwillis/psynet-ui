// Headless software sample renderer for psynet-ui.
// Renders clean-room preview scenes from DrawList through TriangleRecorder and FontAtlas
// using the bundled Liberation Mono SIL OFL font (or third_party/fonts/ when built without it).

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/hud_layout.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_recorder.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace psynet_ui;

struct Image {
    int w = 0;
    int h = 0;
    std::vector<std::uint8_t> rgb;

    Image(int width, int height)
        : w(width), h(height), rgb(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u, 0u) {}

    void blend_pixel(int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a == 0u) return;
        const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                 static_cast<std::size_t>(x)) *
                                3u;
        const float af = static_cast<float>(a) / 255.0f;
        const float inv = 1.0f - af;
        rgb[idx + 0u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(r) * af + static_cast<float>(rgb[idx + 0u]) * inv));
        rgb[idx + 1u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(g) * af + static_cast<float>(rgb[idx + 1u]) * inv));
        rgb[idx + 2u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(b) * af + static_cast<float>(rgb[idx + 2u]) * inv));
    }
};

void draw_synthetic_backdrop(Image& img, bool warm_palette) {
    const int horizon = img.h * 56 / 100;
    for (int y = 0; y < img.h; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(std::max(1, img.h - 1));
        for (int x = 0; x < img.w; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(std::max(1, img.w - 1));
            float r = 0.0f;
            float g = 0.0f;
            float b = 0.0f;
            if (y < horizon) {
                const float sky = static_cast<float>(y) / static_cast<float>(std::max(1, horizon));
                if (warm_palette) {
                    r = 24.0f + 54.0f * sky + 18.0f * (1.0f - std::fabs(u - 0.5f) * 2.0f);
                    g = 20.0f + 36.0f * sky;
                    b = 48.0f + 68.0f * sky;
                } else {
                    r = 18.0f + 24.0f * sky;
                    g = 30.0f + 54.0f * sky;
                    b = 48.0f + 78.0f * sky + 14.0f * (1.0f - std::fabs(u - 0.5f) * 2.0f);
                }
                const float ridge_a = static_cast<float>(horizon) - (28.0f + 22.0f * std::sin(u * 9.0f) + 14.0f * std::cos(u * 21.0f));
                const float ridge_b = static_cast<float>(horizon) - (12.0f + 16.0f * std::sin(u * 13.0f + 1.2f));
                if (static_cast<float>(y) >= ridge_a) {
                    r *= 0.62f;
                    g *= 0.65f;
                    b *= 0.72f;
                }
                if (static_cast<float>(y) >= ridge_b) {
                    r *= 0.68f;
                    g *= 0.70f;
                    b *= 0.75f;
                }
            } else {
                const float ground = (static_cast<float>(y - horizon)) / static_cast<float>(std::max(1, img.h - horizon));
                r = (warm_palette ? 22.0f : 16.0f) + 14.0f * (1.0f - ground);
                g = (warm_palette ? 18.0f : 26.0f) + 20.0f * (1.0f - ground);
                b = (warm_palette ? 36.0f : 38.0f) + 24.0f * (1.0f - ground);
                // Perspective grid lines on the synthetic floor plane.
                const float z = 1.0f / (0.12f + ground * 0.88f);
                const float gx = (u - 0.5f) * z * 8.0f;
                const float gz = z * 3.5f;
                const bool grid_line = std::fabs(gx - std::round(gx)) < 0.045f ||
                                       std::fabs(gz - std::round(gz)) < 0.045f;
                if (grid_line) {
                    const float glow = (1.0f - ground * 0.55f) * 28.0f;
                    r += glow * (warm_palette ? 0.9f : 0.4f);
                    g += glow * (warm_palette ? 0.6f : 0.9f);
                    b += glow;
                }
            }
            const float vig = 1.0f - 0.25f * ((u - 0.5f) * (u - 0.5f) + (t - 0.5f) * (t - 0.5f)) * 2.0f;
            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(img.w) +
                                     static_cast<std::size_t>(x)) *
                                    3u;
            img.rgb[idx + 0u] = static_cast<std::uint8_t>(std::clamp(r * vig, 0.0f, 255.0f));
            img.rgb[idx + 1u] = static_cast<std::uint8_t>(std::clamp(g * vig, 0.0f, 255.0f));
            img.rgb[idx + 2u] = static_cast<std::uint8_t>(std::clamp(b * vig, 0.0f, 255.0f));
        }
    }
}

float edge_fn(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void rasterize_triangle(Image& img, const TriangleCorner& a, const TriangleCorner& b, const TriangleCorner& c) {
    const float area = edge_fn(a.x, a.y, b.x, b.y, c.x, c.y);
    if (std::fabs(area) < 0.001f) return;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))));
    const int max_x = std::min(img.w - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))));
    const int max_y = std::min(img.h - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))));
    const bool pos = area > 0.0f;
    for (int y = min_y; y <= max_y; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float w0 = edge_fn(b.x, b.y, c.x, c.y, px, py);
            const float w1 = edge_fn(c.x, c.y, a.x, a.y, px, py);
            const float w2 = edge_fn(a.x, a.y, b.x, b.y, px, py);
            const bool inside = pos ? (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f)
                                    : (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f);
            if (inside) {
                img.blend_pixel(x, y, a.red, a.green, a.blue, a.alpha);
            }
        }
    }
}

void draw_atlas_text(Image& img, FontAtlas& atlas, const Rect& clip, float x, float y, float font_size,
                     bool bold, bool shadow, const std::string& text, Color col) {
    if (col.a == 0u || text.empty()) return;
    const ShapedRun run = atlas.shape_text(text, font_size, bold);
    const std::vector<std::uint8_t>& pixels = atlas.atlas_pixels();
    const int aw = atlas.atlas_width();
    const float baseline_y = y + static_cast<float>(run.baseline_px);

    auto paint_pass = [&](int ox, int oy, Color pass_col) {
        for (const PositionedGlyph& pg : run.glyphs) {
            const GlyphQuad& g = pg.glyph;
            if (g.width <= 0 || g.height <= 0) continue;
            const int dst_x0 = static_cast<int>(std::lround(x + pg.x)) + g.bearing_x + ox;
            const int dst_y0 = static_cast<int>(std::lround(baseline_y)) + g.bearing_y + oy;
            for (int row = 0; row < g.height; ++row) {
                const int py = dst_y0 + row;
                if (static_cast<float>(py) < clip.y || static_cast<float>(py) > clip.bottom()) continue;
                for (int col_i = 0; col_i < g.width; ++col_i) {
                    const int px = dst_x0 + col_i;
                    if (static_cast<float>(px) < clip.x || static_cast<float>(px) > clip.right()) continue;
                    const std::size_t idx =
                        static_cast<std::size_t>(g.atlas_y + row) * static_cast<std::size_t>(aw) +
                        static_cast<std::size_t>(g.atlas_x + col_i);
                    const std::uint8_t cov = pixels[idx];
                    if (cov == 0u) continue;
                    const std::uint8_t alpha =
                        static_cast<std::uint8_t>((static_cast<unsigned int>(pass_col.a) * cov) / 255u);
                    img.blend_pixel(px, py, pass_col.r, pass_col.g, pass_col.b, alpha);
                }
            }
        }
    };

    if (shadow) {
        paint_pass(1, 1, Color{0, 0, 0, static_cast<std::uint8_t>((static_cast<unsigned int>(col.a) * 3u) / 4u)});
    }
    paint_pass(0, 0, col);
}

void render_draw_list(Image& img, FontAtlas& atlas, const DrawList& list, const Theme& theme, bool warm_backdrop) {
    draw_synthetic_backdrop(img, warm_backdrop);

    // Draw background geometry per layer and text in exact command order by tessellating single commands.
    auto& recorder = TriangleRecorder::instance();
    const float sx = static_cast<float>(img.w) / list.layout_w;
    const float sy = static_cast<float>(img.h) / list.layout_h;
    std::vector<Rect> clip_stack;
    clip_stack.push_back(Rect{0.0f, 0.0f, static_cast<float>(img.w), static_cast<float>(img.h)});

    DrawList single;
    single.screen_w = list.screen_w;
    single.screen_h = list.screen_h;
    single.ui_scale = list.ui_scale;
    single.layout_w = list.layout_w;
    single.layout_h = list.layout_h;

    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            const Rect scaled{cmd.rect.x * sx, cmd.rect.y * sy, cmd.rect.w * sx, cmd.rect.h * sy};
            const Rect prev = clip_stack.back();
            const float x0 = std::max(prev.x, scaled.x);
            const float y0 = std::max(prev.y, scaled.y);
            const float x1 = std::min(prev.right(), scaled.right());
            const float y1 = std::min(prev.bottom(), scaled.bottom());
            clip_stack.push_back(Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)});
            continue;
        }
        if (cmd.kind == DrawCommandKind::PopClip) {
            if (clip_stack.size() > 1u) clip_stack.pop_back();
            continue;
        }
        if (cmd.kind == DrawCommandKind::TextRun) {
            const Color col = resolve_color(cmd.color, theme);
            draw_atlas_text(img, atlas, clip_stack.back(), cmd.rect.x * sx, cmd.rect.y * sy, cmd.font_size * sy,
                            cmd.bold, cmd.shadow, cmd.text, col);
            continue;
        }
        single.commands.clear();
        const Rect active_px = clip_stack.back();
        const Rect active_layout{active_px.x / sx, active_px.y / sy, active_px.w / sx, active_px.h / sy};
        single.push_clip(active_layout);
        single.commands.push_back(cmd);
        single.pop_clip();
        recorder.record(single, theme, img.w, img.h);
        const auto& corners = recorder.corners();
        for (std::size_t i = 0; i + 2u < corners.size(); i += 3u) {
            rasterize_triangle(img, corners[i], corners[i + 1u], corners[i + 2u]);
        }
    }
}

bool write_ppm(const std::string& path, const Image& img) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << "P6\n" << img.w << " " << img.h << "\n255\n";
    out.write(reinterpret_cast<const char*>(img.rgb.data()), static_cast<std::streamsize>(img.rgb.size()));
    return out.good();
}

OverlayFrameState make_hud_base() {
    OverlayFrameState s;
    s.screen_w = 1280;
    s.screen_h = 720;
    s.ui_scale_percent = 100;
    s.time_sec = 0.2f;
    s.modal_open_sec = 1.0f;
    s.fps = 60;
    s.status_line = "ONLINE | ROOM: SKY-482 | 4/8 | RELAY 28ms";
    s.status_state = StatusState::Connected;
    s.safe_zones = SafeZones::standard_hud_example();

    s.toasts.push_back(HudToast{"Host verified via fingerprint ABCD-EFGH", MessageKind::Success, 1.0f, 10.0f, ""});
    s.toasts.push_back(HudToast{"Zoë claimed the Beacon at Cloud Deck", MessageKind::Celebrate, 2.0f, 10.0f, ""});
    s.toasts.push_back(HudToast{"Meet near the north relay", MessageKind::Whisper, 3.0f, 10.0f, "Jürgen"});
    s.toasts.push_back(HudToast{"High latency warning on peer 3", MessageKind::Alert, 4.0f, 10.0f, ""});

    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Cyan;
    s.mode_panel.title = "SKYLINE BEACON RUN";
    s.mode_panel.subtitle = "Round 2 - Cloud Deck";
    s.mode_panel.role_banner = "ROLE: RUNNER";
    s.mode_panel.progress_fraction = 0.64f;
    s.mode_panel.progress_label = "1:42 LEFT";
    s.mode_panel.local_rank_index = 1;
    s.mode_panel.scoreboard_lines = {
        "1. Zoë      420 pts",
        "2. Jürgen   380 pts",
        "3. Łukasz   310 pts",
        "4. Дмитрий  245 pts",
    };
    s.mode_panel.show_radar = true;
    s.mode_panel.radar_heading_x = 0.0f;
    s.mode_panel.radar_heading_y = 1.0f;
    s.mode_panel.radar_footer = "BEACON: 18M";
    s.mode_panel.radar_blips = {
        RadarBlip{0.35f, 0.55f, 18.0f, RadarBlipKind::Ping, true, false, false, "BCN"},
        RadarBlip{-0.45f, 0.25f, 14.0f, RadarBlipKind::Seeker, false, true, false, "TAG"},
        RadarBlip{0.20f, -0.35f, 9.0f, RadarBlipKind::Teammate, false, false, true, ""},
        RadarBlip{-0.22f, -0.50f, 12.0f, RadarBlipKind::Objective, false, false, false, "OBJ"},
    };
    s.mode_panel.hotkey_strip = "[F2] Menu  [F3] Chat  [Tab] Roster  |  [E] Ping  [R] Ready";
    return s;
}

MenuRow make_sample_row(const char* id, const char* label, const char* group, const char* value_text,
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

OverlayFrameState make_join_scene() {
    OverlayFrameState s;
    s.screen_w = 1280;
    s.screen_h = 720;
    s.ui_scale_percent = 100;
    s.time_sec = 0.0f;
    s.modal_open_sec = 1.0f;
    s.fps = 60;
    s.status_line = "DIRECTORY: play.example.org (34ms)";
    s.status_state = StatusState::Connected;
    s.safe_zones = SafeZones::standard_hud_example();
    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Lime;

    auto& m = s.quick_menu;
    m.open = true;
    m.steady = true;
    m.show_row_numbers = false;
    m.title = "JOIN A GAME (ONLINE)";
    m.tabs = {"Online (6)", "LAN (1)", "Favorites (2)", "By Code"};
    m.tab_index = 0;
    m.subtitle = "Search: (all) | Show: Open + Password | Sort: Lowest Ping";
    m.rows = {
        make_sample_row("r1", "* Skyline Weekend Patrol - Station Hub (3/8)", "FAVORITES", "", "34 ms"),
        make_sample_row("r2", "* Cloud Deck Time Trial - Cloud Deck (2/6)", "FAVORITES", "", "48 ms"),
        make_sample_row("r3", "Friendly Co-op Run - Harbor Yard (4/8)", "PUBLIC ROOMS", "", "62 ms"),
        make_sample_row("r4", "Night Relay Challenge - Orbit Relay (5/8)", "PUBLIC ROOMS", "", "PASS"),
        make_sample_row("r5", "Private Practice Room - Station Hub (1/4)", "PUBLIC ROOMS", "", "PASS"),
        make_sample_row("r6", "Open Hangout Lobby - Cloud Deck (6/6)", "PUBLIC ROOMS", "", "FULL"),
        make_sample_row("r7", "Refresh Directory", "ACTIONS", "", "R"),
        make_sample_row("r8", "Join by Code or Invite", "ACTIONS", "", "C"),
    };
    m.selected_index = 0;
    m.footer_hint = "UP/DOWN SELECT | L/R TAB | F FAVORITE | ENTER JOIN | ESC BACK";
    return s;
}

OverlayFrameState make_quick_menu_scene() {
    OverlayFrameState s = make_hud_base();
    s.mode_panel.accent = ModeHudAccent::Lime;
    auto& m = s.quick_menu;
    m.open = true;
    m.steady = true;
    m.show_row_numbers = true;
    m.title = "QUICK MENU";
    m.tabs = {"Play", "Invite", "Profile", "View", "Match", "Rules"};
    m.tab_index = 0;
    m.subtitle = "Room SKY-482 | Host controls enabled";
    m.rows = {
        make_sample_row("rules", "Read the Rules", "SESSION", "", ""),
        make_sample_row("invite", "Invite Friends", "SESSION", "", "F4"),
        make_sample_row("ready", "Ready Check", "SESSION", "READY", "", MenuRowTone::Positive),
        make_sample_row("ff", "Friendly Fire", "MATCH OPTIONS", "ON", "", MenuRowTone::Positive, true),
        make_sample_row("col", "Player Collision", "MATCH OPTIONS", "OFF", "", MenuRowTone::Negative),
        make_sample_row("radar", "Compass Radar", "MATCH OPTIONS", "ON", "", MenuRowTone::Positive),
        make_sample_row("theme", "Theme: Skyline / Default", "APPEARANCE", "", ""),
        make_sample_row("leave", "Leave Multiplayer Session", "EXIT", "", "ESC"),
    };
    m.selected_index = 2;
    m.footer_hint = "UP/DOWN SELECT | L/R TAB | ENTER PICK | F2 CLOSE";
    return s;
}

OverlayFrameState make_hud_chat_scene() {
    OverlayFrameState s = make_hud_base();
    auto& c = s.chat_overlay;
    c.open = true;
    c.is_command_mode = true;
    c.prompt_title = "SLASH COMMAND CONSOLE";
    c.input_text = "/mo";
    c.ghost_suffix = "de beacon_run";
    c.autocomplete_matches = {"/mode", "/mute", "/mods", "/match"};
    c.autocomplete_index = 0;
    c.hint_line = "TAB COMPLETE | UP/DOWN HISTORY | ENTER SEND | ESC CLOSE";
    c.recent_lines = {
        "Connected to psynet-server 2.6 relay",
        "All players are ready for Round 2",
        "Watch the west ramp near the beacon!",
        "Timer under 2 minutes remaining",
    };
    c.recent_kinds = {
        MessageKind::Info,
        MessageKind::Success,
        MessageKind::Chat,
        MessageKind::Alert,
    };
    c.recent_senders = {
        "",
        "",
        "Łukasz",
        "",
    };
    return s;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: psynet_ui_render_samples <repo_root> <output_dir>\n";
        return 1;
    }
    const std::string repo_root = argv[1];
    const std::string out_dir = argv[2];

    const ThemeLoadResult def_res = resolve_theme_files(repo_root + "/themes/default.theme.json", "");
    const ThemeLoadResult sky_res =
        resolve_theme_files(repo_root + "/examples/themes/skyline-sample.theme.json", "");
    const ThemeLoadResult hc_res = resolve_theme_files(repo_root + "/themes/high-contrast.theme.json", "");
    if (!def_res.ok || !sky_res.ok || !hc_res.ok) {
        std::cerr << "Failed to load one or more theme files\n";
        return 1;
    }

    FontAtlasConfig font_cfg;
    font_cfg.atlas_width = 1024;
    font_cfg.atlas_height = 1024;
    FontAtlas atlas(font_cfg);
    if (!has_bundled_font()) {
        const std::string font_dir = repo_root + "/third_party/fonts";
        atlas.add_trusted_game_dir(font_dir);
        const FontLoadResult reg = atlas.add_font_file(
            "Liberation Mono", FontWeight::Regular, font_dir + "/LiberationMono-Regular.ttf",
            FontSource::GameAsset, FontTier::BundledFont);
        const FontLoadResult bold = atlas.add_font_file(
            "Liberation Mono", FontWeight::Bold, font_dir + "/LiberationMono-Bold.ttf",
            FontSource::GameAsset, FontTier::BundledFont);
        if (!reg.ok || !bold.ok) {
            std::cerr << "Failed to load fallback fonts from third_party/fonts\n";
            return 1;
        }
    }

    TextMeasurer measurer = atlas.make_text_measurer();
    struct SceneSpec {
        const char* name;
        OverlayFrameState state;
        const Theme* theme;
        bool warm_backdrop;
    };
    const std::vector<SceneSpec> scenes = {
        {"sample-join-default", make_join_scene(), &def_res.theme, false},
        {"sample-quick-menu-default", make_quick_menu_scene(), &def_res.theme, false},
        {"sample-hud-chat-default", make_hud_chat_scene(), &def_res.theme, false},
        {"sample-quick-menu-skyline", make_quick_menu_scene(), &sky_res.theme, true},
        {"sample-hud-high-contrast", make_quick_menu_scene(), &hc_res.theme, false},
    };

    for (const SceneSpec& spec : scenes) {
        const DrawList list = build_overlay_draw_list(spec.state, *spec.theme, measurer);
        Image img(spec.state.screen_w, spec.state.screen_h);
        render_draw_list(img, atlas, list, *spec.theme, spec.warm_backdrop);
        const std::string ppm_path = out_dir + "/" + spec.name + ".ppm";
        if (!write_ppm(ppm_path, img)) {
            std::cerr << "Failed to write " << ppm_path << "\n";
            return 1;
        }
        std::cout << "rendered " << spec.name << " (" << list.commands.size() << " commands)\n";
    }
    return 0;
}
