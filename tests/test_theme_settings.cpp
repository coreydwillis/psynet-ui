#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/pad_input.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/theme_settings.h"
#include "psynet_ui/untrusted.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

struct FakeHostServices {
    std::map<std::string, std::string> settings;
    std::string clipboard;
    bool copy_called = false;
    bool read_called = false;

    static bool copy_cb(const char* text, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        self->copy_called = true;
        self->clipboard = text ? text : "";
        return true;
    }

    static bool read_cb(char* out_buf, std::size_t out_cap, std::size_t* out_len, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        self->read_called = true;
        const std::size_t n = self->clipboard.size();
        if (out_len) *out_len = n;
        if (n > out_cap) return false;
        if (n > 0u) std::memcpy(out_buf, self->clipboard.data(), n);
        return true;
    }

    static bool load_cb(const char* key, char* out_buf, std::size_t out_cap, std::size_t* out_len, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        auto it = self->settings.find(key ? key : "");
        if (it == self->settings.end()) return false;
        const std::size_t n = it->second.size();
        if (out_len) *out_len = n;
        if (n > out_cap) return false;
        if (n > 0u) std::memcpy(out_buf, it->second.data(), n);
        return true;
    }

    static bool save_cb(const char* key, const char* value, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        self->settings[key ? key : ""] = value ? value : "";
        return true;
    }

    HostServices make(bool with_clipboard = true) {
        HostServices hs;
        hs.load_setting = &load_cb;
        hs.save_setting = &save_cb;
        if (with_clipboard) {
            hs.copy_text = &copy_cb;
            hs.read_text = &read_cb;
        }
        hs.user_data = this;
        return hs;
    }
};

ThemeSettingsStepResult tap_key(ThemeSettingsController& ctrl, PhysicalKey key, const HostServices& hs,
                                float dt = 0.016f, bool shift = false) {
    InputFrame down;
    down.dt_sec = dt;
    down.keys.set(key, true);
    if (shift) down.keys.set(PhysicalKey::ShiftLeft, true);
    const ThemeSettingsStepResult r1 = ctrl.handle_input(down, hs);
    InputFrame up;
    up.dt_sec = dt;
    if (shift) up.keys.set(PhysicalKey::ShiftLeft, true);
    (void)ctrl.handle_input(up, hs);
    return r1;
}

ThemeSettingsStepResult tap_pad(ThemeSettingsController& ctrl, std::uint32_t btn, const HostServices& hs,
                                float dt = 0.016f) {
    InputFrame down;
    down.dt_sec = dt;
    down.pad_buttons = btn;
    const ThemeSettingsStepResult r1 = ctrl.handle_input(down, hs);
    InputFrame up;
    up.dt_sec = dt;
    (void)ctrl.handle_input(up, hs);
    return r1;
}

void open_settings(ThemeSettingsController& ctrl, const HostServices& hs) {
    ctrl.set_open(true);
    InputFrame idle;
    idle.dt_sec = 0.016f;
    (void)ctrl.handle_input(idle, hs);
}

ThemeSettingsStepResult type_text(ThemeSettingsController& ctrl, const std::string& utf8, const HostServices& hs) {
    InputFrame f;
    f.dt_sec = 0.016f;
    f.utf8_text = utf8;
    f.text_from_os = true;
    return ctrl.handle_input(f, hs);
}

Theme make_game_theme() {
    Theme t = default_theme();
    t.name = "Sample Game";
    t.set_color(ColorToken::SurfaceCard, Color{20, 28, 48, 235});
    t.set_color(ColorToken::AccentCyan, Color{88, 230, 255, 255});
    return t;
}

ThemeSettingsConfig make_config() {
    ThemeSettingsConfig cfg;
    cfg.game_theme = make_game_theme();
    cfg.game_theme_label = "Sample Game";
    Theme dusk = default_theme();
    dusk.name = "Dusk";
    dusk.set_color(ColorToken::AccentGold, Color{255, 210, 90, 255});
    cfg.extra_presets.push_back(ThemePreset{"dusk", "Dusk", dusk});
    cfg.game_fonts = {"Game Sans", std::string(bundled_font_name())};
    cfg.installed_fonts = {"System Serif", "Game Sans"};
    return cfg;
}

void navigate_to_tab(ThemeSettingsController& ctrl, const std::string& tab_id, const HostServices& hs) {
    for (int i = 0; i < 6 && ctrl.selected_tab_id() != tab_id; ++i) {
        tap_key(ctrl, PhysicalKey::BracketRight, hs);
    }
    CHECK(ctrl.selected_tab_id() == tab_id);
}

void navigate_to_row(ThemeSettingsController& ctrl, const std::string& row_id, const HostServices& hs) {
    for (int i = 0; i < 16 && ctrl.selected_row_id() != row_id; ++i) {
        tap_key(ctrl, PhysicalKey::ArrowDown, hs);
    }
    CHECK(ctrl.selected_row_id() == row_id);
}

Rect role_bounds(const DrawList& list, const std::string& role) {
    bool found = false;
    float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role != role) continue;
        if (cmd.kind != DrawCommandKind::FillRect && cmd.kind != DrawCommandKind::OutlineRect) continue;
        if (!found) {
            min_x = cmd.rect.x;
            min_y = cmd.rect.y;
            max_x = cmd.rect.right();
            max_y = cmd.rect.bottom();
            found = true;
        } else {
            min_x = std::min(min_x, cmd.rect.x);
            min_y = std::min(min_y, cmd.rect.y);
            max_x = std::max(max_x, cmd.rect.right());
            max_y = std::max(max_y, cmd.rect.bottom());
        }
    }
    if (!found) return Rect{};
    return Rect{min_x, min_y, max_x - min_x, max_y - min_y};
}

bool rects_overlap(Rect a, Rect b) {
    if (a.w <= 0.0f || a.h <= 0.0f || b.w <= 0.0f || b.h <= 0.0f) return false;
    return a.x < b.right() - 0.5f && a.right() > b.x + 0.5f && a.y < b.bottom() - 0.5f && a.bottom() > b.y + 0.5f;
}

void test_presets_and_game_update() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    CHECK(ctrl.presets().size() == 4u);
    CHECK(ctrl.active_preset_id() == "game");

    open_settings(ctrl, hs);
    navigate_to_row(ctrl, "preset:high_contrast", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.active_preset_id() == "high_contrast");
    CHECK(ctrl.active_theme() == high_contrast_theme());

    navigate_to_row(ctrl, "preset:dusk", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.active_preset_id() == "dusk");

    navigate_to_row(ctrl, "preset:game", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.active_preset_id() == "game");

    // Change one color on the game theme preset (AccentLime), then ship a game theme update.
    const Color custom_lime{120, 250, 90, 255};
    navigate_to_tab(ctrl, "colors", hs);
    navigate_to_row(ctrl, "color.accent_lime", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // slider_g
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // slider_b
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // type_hex (no alpha on accent)
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput);
    for (int i = 0; i < 10; ++i) tap_key(ctrl, PhysicalKey::Backspace, hs);
    type_text(ctrl, "78FA5A", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);
    // Advance from type_hex -> contrast -> use_nearest -> reset_color -> apply_color.
    for (int i = 0; i < 4; ++i) tap_key(ctrl, PhysicalKey::ArrowDown, hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::Main);
    CHECK(ctrl.active_theme().color(ColorToken::AccentLime) == custom_lime);

    Theme updated = make_game_theme();
    const Color new_card{32, 40, 68, 240};
    const Color new_secondary{200, 214, 232, 255};
    updated.set_color(ColorToken::SurfaceCard, new_card);
    updated.set_color(ColorToken::TextSecondary, new_secondary);
    ctrl.update_game_theme(updated);

    CHECK(ctrl.active_theme().color(ColorToken::AccentLime) == custom_lime);
    CHECK(ctrl.active_theme().color(ColorToken::SurfaceCard) == new_card);
    CHECK(ctrl.active_theme().color(ColorToken::TextSecondary) == new_secondary);

    // Selecting an unreadable preset and reverting (via Back or set_open(false)) restores active_preset_id_.
    ThemeSettingsConfig bad_cfg = make_config();
    Theme unreadable = default_theme();
    unreadable.set_color(ColorToken::SurfacePanel, Color{255, 255, 255, 255});
    unreadable.set_color(ColorToken::TextPrimary, Color{255, 255, 255, 255});
    bad_cfg.extra_presets.push_back(ThemePreset{"blind", "Blind", unreadable});
    ThemeSettingsController rev_ctrl;
    rev_ctrl.configure(bad_cfg);
    open_settings(rev_ctrl, hs);
    navigate_to_row(rev_ctrl, "preset:blind", hs);
    const ThemeSettingsStepResult armed = tap_key(rev_ctrl, PhysicalKey::Enter, hs);
    CHECK(armed.pending_revert);
    CHECK(rev_ctrl.active_preset_id() == "blind");
    const ThemeSettingsStepResult back = tap_key(rev_ctrl, PhysicalKey::Escape, hs);
    CHECK(back.reverted);
    CHECK(rev_ctrl.active_preset_id() == "game");
    CHECK(rev_ctrl.active_theme() == bad_cfg.game_theme);
    tap_key(rev_ctrl, PhysicalKey::Enter, hs);
    CHECK(rev_ctrl.pending_revert());
    rev_ctrl.set_open(false);
    CHECK(rev_ctrl.active_preset_id() == "game");
    CHECK(rev_ctrl.active_theme() == bad_cfg.game_theme);

    // Failed save_setting must not report Saved.
    HostServices fail_save = hs;
    fail_save.save_setting = [](const char*, const char*, void*) { return false; };
    open_settings(rev_ctrl, fail_save);
    navigate_to_row(rev_ctrl, "preset:default", fail_save);
    const ThemeSettingsStepResult fail_res = tap_key(rev_ctrl, PhysicalKey::Enter, fail_save);
    CHECK(!fail_res.saved);
    CHECK(fail_res.notice != "Saved.");
}

void test_sliders_opacity_hex_and_contrast_fix() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    open_settings(ctrl, hs);
    const OverlayFrameState main_frame = ctrl.build_frame(1280, 720, 0.0f);
    CHECK(main_frame.quick_menu.subtitle.find("{extra}") == std::string::npos);

    navigate_to_tab(ctrl, "colors", hs);
    navigate_to_row(ctrl, "panel_opacity", hs);
    const std::uint8_t orig_a = ctrl.active_theme().color(ColorToken::SurfacePanel).a;
    tap_key(ctrl, PhysicalKey::ArrowLeft, hs);
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel).a < orig_a);
    tap_key(ctrl, PhysicalKey::KeyF, hs); // Extra resets single row
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel).a == orig_a);

    // Edit AccentRed: test sliders (+8 normal, +1 shift, +32 NextTab) and invalid/valid hex.
    navigate_to_row(ctrl, "color.accent_red", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);
    const Color orig_red = ctrl.active_theme().color(ColorToken::AccentRed);
    tap_key(ctrl, PhysicalKey::ArrowLeft, hs); // -8
    CHECK(ctrl.active_theme().color(ColorToken::AccentRed).r == orig_red.r - 8);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs, 0.016f, true); // +1 with Shift
    CHECK(ctrl.active_theme().color(ColorToken::AccentRed).r == orig_red.r - 7);
    tap_key(ctrl, PhysicalKey::BracketLeft, hs); // -32
    CHECK(ctrl.active_theme().color(ColorToken::AccentRed).r == orig_red.r - 39);
    InputFrame drag;
    drag.dt_sec = 0.016f;
    drag.mouse.held = true;
    drag.mouse.dx = 16.0f;
    (void)ctrl.handle_input(drag, hs); // +8 via horizontal drag
    CHECK(ctrl.active_theme().color(ColorToken::AccentRed).r == orig_red.r - 31);

    // Jump to type_hex, verify invalid hex is rejected, then enter very dark low-contrast color.
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // G
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // B
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // type_hex
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput);
    for (int i = 0; i < 10; ++i) tap_key(ctrl, PhysicalKey::Backspace, hs);
    type_text(ctrl, "12", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput); // still open on invalid input
    for (int i = 0; i < 10; ++i) tap_key(ctrl, PhysicalKey::Backspace, hs);
    type_text(ctrl, "101018", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);

    const OverlayFrameState warn_frame = ctrl.build_frame(1280, 720, 0.0f);
    CHECK(warn_frame.theme_preview.show_color_editor);
    CHECK(warn_frame.theme_preview.contrast_warning);

    // Choose Use nearest passing color.
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // contrast
    tap_key(ctrl, PhysicalKey::ArrowDown, hs); // use_nearest
    tap_key(ctrl, PhysicalKey::Enter, hs);
    const OverlayFrameState ok_frame = ctrl.build_frame(1280, 720, 0.0f);
    CHECK(!ok_frame.theme_preview.contrast_warning);
    const float ratio = worst_case_contrast(ctrl.active_theme().color(ColorToken::AccentRed),
                                            ctrl.active_theme().color(ColorToken::SurfaceCard));
    CHECK(ratio >= 4.5f);

    const ColorSuggestion direct =
        find_nearest_passing_color(Color{255, 255, 255, 255}, Color{255, 255, 255, 255}, true, 4.5f);
    CHECK(direct.ok);
    CHECK(direct.contrast >= 4.5f);
}

void test_white_on_white_revert_and_startup_reset() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    open_settings(ctrl, hs);
    const Color safe_panel = ctrl.active_theme().color(ColorToken::SurfacePanel);

    // Make SurfacePanel solid white via hex editor -> arms 15s ConfirmRevert.
    navigate_to_tab(ctrl, "colors", hs);
    navigate_to_row(ctrl, "color.surface_panel", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    for (int i = 0; i < 4; ++i) tap_key(ctrl, PhysicalKey::ArrowDown, hs); // R,G,B,A -> type_hex
    tap_key(ctrl, PhysicalKey::Enter, hs);
    for (int i = 0; i < 10; ++i) tap_key(ctrl, PhysicalKey::Backspace, hs);
    type_text(ctrl, "FFFFFFFF", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    for (int i = 0; i < 4; ++i) tap_key(ctrl, PhysicalKey::ArrowDown, hs); // apply_color

    // Press and hold Enter while applying; ConfirmRevert must NOT immediately confirm on held key.
    InputFrame hold;
    hold.dt_sec = 0.016f;
    hold.keys.set(PhysicalKey::Enter, true);
    const ThemeSettingsStepResult armed = ctrl.handle_input(hold, hs);
    CHECK(armed.pending_revert);
    CHECK(ctrl.view() == ThemeSettingsView::ConfirmRevert);
    const ThemeSettingsStepResult still_held = ctrl.handle_input(hold, hs);
    CHECK(still_held.pending_revert);

    // Release and let 15 seconds pass -> automatic revert.
    InputFrame idle;
    idle.dt_sec = 10.0f;
    const ThemeSettingsStepResult mid = ctrl.handle_input(idle, hs);
    CHECK(mid.pending_revert);
    CHECK(mid.revert_remaining_sec > 4.0f && mid.revert_remaining_sec < 6.0f);
    idle.dt_sec = 6.0f;
    const ThemeSettingsStepResult done = ctrl.handle_input(idle, hs);
    CHECK(done.reverted);
    CHECK(!done.pending_revert);
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel) == safe_panel);

    // Test Back immediate revert via unreadable import.
    Theme white = ctrl.active_theme();
    white.set_color(ColorToken::SurfacePanel, Color{255, 255, 255, 255});
    white.set_color(ColorToken::TextPrimary, Color{255, 255, 255, 255});
    CHECK(is_theme_unreadable(white));
    CHECK(ctrl.import_theme_from_json(export_theme_json(white), hs));
    CHECK(ctrl.pending_revert());
    const ThemeSettingsStepResult back_res = tap_key(ctrl, PhysicalKey::Escape, hs);
    CHECK(back_res.reverted);
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel) == safe_panel);

    // Test Down + Enter chooses Revert now in ConfirmRevert.
    CHECK(ctrl.import_theme_from_json(export_theme_json(white), hs));
    CHECK(ctrl.pending_revert());
    tap_key(ctrl, PhysicalKey::ArrowDown, hs);
    const ThemeSettingsStepResult pick_revert = tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(pick_revert.reverted);
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel) == safe_panel);

    // Stepping panel_opacity down until unreadable must arm ConfirmRevert instead of saving.
    navigate_to_tab(ctrl, "colors", hs);
    navigate_to_row(ctrl, "panel_opacity", hs);
    bool opacity_armed = false;
    for (int i = 0; i < 25; ++i) {
        const ThemeSettingsStepResult step = tap_key(ctrl, PhysicalKey::ArrowLeft, hs);
        if (step.pending_revert) {
            opacity_armed = true;
            break;
        }
    }
    CHECK(opacity_armed);
    if (ctrl.pending_revert()) {
        const ThemeSettingsStepResult op_rev = tap_key(ctrl, PhysicalKey::Escape, hs);
        CHECK(op_rev.reverted);
    }

    // StartupThemeResetTracker: Shift+F2 held for 2.0s triggers once per hold.
    StartupThemeResetTracker tracker;
    InputFrame kbd_hold;
    kbd_hold.dt_sec = 1.0f;
    kbd_hold.keys.set(PhysicalKey::ShiftLeft, true);
    kbd_hold.keys.set(PhysicalKey::F2, true);
    CHECK(!tracker.update(kbd_hold));
    CHECK(tracker.progress() > 0.45f && tracker.progress() < 0.55f);
    CHECK(tracker.update(kbd_hold));
    CHECK(!tracker.update(kbd_hold)); // does not re-fire while held
    InputFrame released;
    released.dt_sec = 0.016f;
    CHECK(!tracker.update(released));

    // Controller combo LB+RB+L3+R3 also fires after 2.0s.
    InputFrame pad_hold;
    pad_hold.dt_sec = 2.0f;
    pad_hold.pad_buttons = kPadLB | kPadRB | kPadSticks;
    CHECK(tracker.update(pad_hold));
}

void test_fonts_scale_and_resets() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    // Deduplicated: bundled + Game Sans + System Serif.
    CHECK(ctrl.font_options().size() == 3u);

    open_settings(ctrl, hs);
    navigate_to_tab(ctrl, "font_size", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs); // font_family -> Game Sans
    CHECK(!ctrl.active_theme().typography.fonts.empty());
    CHECK(ctrl.active_theme().typography.fonts.front() == "Game Sans");
    const OverlayFrameState sample_frame = ctrl.build_frame(1280, 720, 0.0f);
    CHECK(sample_frame.theme_preview.font_sample.find("Game Sans") != std::string::npos);

    navigate_to_row(ctrl, "ui_scale", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs); // 100 -> 110
    CHECK(ctrl.ui_scale_percent() == 110);
    navigate_to_row(ctrl, "text_size", hs);
    const float orig_sz = ctrl.active_theme().typography.base_size;
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.active_theme().typography.base_size == orig_sz + 1.0f);
    navigate_to_row(ctrl, "text_scale", hs);
    const float orig_sc = ctrl.active_theme().typography.scale;
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.active_theme().typography.scale > orig_sc);
    navigate_to_row(ctrl, "uppercase_labels", hs);
    const bool orig_up = ctrl.active_theme().typography.uppercase_labels;
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.active_theme().typography.uppercase_labels == !orig_up);

    // Reset one setting (uppercase_labels).
    tap_key(ctrl, PhysicalKey::KeyF, hs);
    CHECK(ctrl.active_theme().typography.uppercase_labels == orig_up);

    // Reset all to game theme.
    navigate_to_tab(ctrl, "manage", hs);
    navigate_to_row(ctrl, "reset_all_game", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.active_preset_id() == "game");
    CHECK(ctrl.ui_scale_percent() == 100);
    CHECK(ctrl.active_theme().typography.base_size == orig_sz);

    // Reset all to built-in default.
    navigate_to_row(ctrl, "reset_all_default", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(ctrl.active_preset_id() == "default");
    CHECK(ctrl.active_theme() == default_theme());
}

void test_import_export_and_missing_clipboard() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    const HostServices no_clip = fake.make(false);
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    open_settings(ctrl, hs);

    // Missing clipboard gives a clear reason without crashing.
    navigate_to_tab(ctrl, "manage", hs);
    navigate_to_row(ctrl, "export_theme", hs);
    const ThemeSettingsStepResult miss = tap_key(ctrl, PhysicalKey::Enter, no_clip);
    CHECK(!miss.notice.empty());

    // Export omits typography.fonts.
    tap_key(ctrl, PhysicalKey::Enter, hs);
    CHECK(fake.copy_called);
    CHECK(fake.clipboard.find("\"fonts\"") == std::string::npos);

    // File round-trip preserves existing fonts even when imported JSON includes a "fonts" array.
    const std::string tmp_path =
        (std::filesystem::temp_directory_path() / "psynet_ui_theme_settings_test.json").string();
    std::string err;
    CHECK(export_theme_file(ctrl.active_theme(), tmp_path, err));
    Theme second_export = high_contrast_theme();
    second_export.name = "Overwritten Theme";
    CHECK(export_theme_file(second_export, tmp_path, err));
    const ThemeLoadResult overwritten = import_theme_file(make_game_theme(), tmp_path);
    CHECK(overwritten.ok);
    CHECK(overwritten.theme.name == "Overwritten Theme");
    Theme with_other_font = high_contrast_theme();
    with_other_font.typography.fonts = {"UntrustedImportedFont"};
    const ThemeLoadResult imported_file = import_theme_file(make_game_theme(), tmp_path);
    CHECK(imported_file.ok);
    std::filesystem::remove(tmp_path);

    const std::string injected =
        "{\n  \"schemaVersion\": 1,\n  \"colors\": { \"accent.gold\": \"#FFE070FF\" },\n"
        "  \"typography\": { \"fonts\": [\"EvilFont\"] }\n}\n";
    const std::vector<std::string> prev_fonts = ctrl.active_theme().typography.fonts;
    CHECK(ctrl.import_theme_from_json(injected, hs));
    CHECK(ctrl.active_theme().typography.fonts == prev_fonts);
    const Color expected_gold{0xFF, 0xE0, 0x70, 0xFF};
    CHECK(ctrl.active_theme().color(ColorToken::AccentGold) == expected_gold);

    // Invalid JSON rejected without modifying theme.
    const Theme before_bad = ctrl.active_theme();
    CHECK(!ctrl.import_theme_from_json("{bad json", hs));
    CHECK(!ctrl.import_theme_from_json("{\"schemaVersion\": 99}", hs));
    CHECK(ctrl.active_theme() == before_bad);
}

void test_persistence_and_identical_draw_list() {
    FakeHostServices fake;
    const HostServices hs = fake.make();

    ThemeSettingsController a;
    a.configure(make_config());
    CHECK(a.save_to_host(hs));
    CHECK(fake.settings[kSettingThemeOverrides].empty());
    CHECK(fake.settings[kSettingUiScale].empty());

    open_settings(a, hs);
    navigate_to_tab(a, "font_size", hs);
    navigate_to_row(a, "ui_scale", hs);
    tap_key(a, PhysicalKey::ArrowRight, hs); // 110
    navigate_to_tab(a, "colors", hs);
    navigate_to_row(a, "panel_opacity", hs);
    tap_key(a, PhysicalKey::ArrowLeft, hs);
    CHECK(!fake.settings[kSettingThemeOverrides].empty());
    CHECK(fake.settings[kSettingUiScale] == "110");

    ThemeSettingsController b;
    b.configure(make_config());
    b.load_from_host(hs);
    CHECK(b.active_theme() == a.active_theme());
    CHECK(b.ui_scale_percent() == a.ui_scale_percent());

    a.set_open(false);
    open_settings(a, hs);
    navigate_to_tab(a, "theme", hs);
    open_settings(b, hs);
    const OverlayFrameState fa = a.build_frame(1280, 720, 0.0f);
    const OverlayFrameState fb = b.build_frame(1280, 720, 0.0f);
    const std::string da = format_draw_list(build_overlay_draw_list(fa, a.active_theme()));
    const std::string db = format_draw_list(build_overlay_draw_list(fb, b.active_theme()));
    CHECK(da == db);

    OverlayFrameState hud_a;
    hud_a.screen_w = 1280;
    hud_a.screen_h = 720;
    hud_a.ui_scale_percent = a.ui_scale_percent();
    hud_a.status_line = "Online";
    hud_a.status_state = StatusState::Connected;
    OverlayFrameState hud_b = hud_a;
    hud_b.ui_scale_percent = b.ui_scale_percent();
    CHECK(format_draw_list(build_overlay_draw_list(hud_a, a.active_theme())) ==
          format_draw_list(build_overlay_draw_list(hud_b, b.active_theme())));
}

void test_controller_only_walkthrough() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    ThemeSettingsController ctrl;
    ctrl.configure(make_config());
    ctrl.set_open(true);
    InputFrame held_open;
    held_open.dt_sec = 0.016f;
    held_open.pad_buttons = kPadRB;
    (void)ctrl.handle_input(held_open, hs);
    CHECK(ctrl.selected_tab_id() == "theme"); // button already held at open is ignored
    InputFrame rel_open;
    rel_open.dt_sec = 0.016f;
    (void)ctrl.handle_input(rel_open, hs);

    // Switch to Colors tab with RB, move to Panel background, open editor with A.
    tap_pad(ctrl, kPadRB, hs);
    CHECK(ctrl.device() == InputDevice::Gamepad);
    CHECK(ctrl.selected_tab_id() == "colors");
    tap_pad(ctrl, kPadA, hs);
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);
    const std::uint8_t orig_r = ctrl.active_theme().color(ColorToken::SurfacePanel).r;
    tap_pad(ctrl, kPadRight, hs); // R + 8
    CHECK(ctrl.active_theme().color(ColorToken::SurfacePanel).r == orig_r + 8);

    // Move to Type hex and open ScreenKeyboard.
    for (int i = 0; i < 4; ++i) tap_pad(ctrl, kPadDown, hs);
    tap_pad(ctrl, kPadA, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput);
    const OverlayFrameState kb_frame = ctrl.build_frame(1280, 720, 0.0f);
    CHECK(kb_frame.theme_preview.text_input_active);
    CHECK(compute_input_capture(kb_frame).text_input);

    // D-pad moves inside ScreenKeyboard without escaping HexInput or changing editor row.
    tap_pad(ctrl, kPadRight, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput);
    tap_pad(ctrl, kPadB, hs); // back to ColorEditor
    CHECK(ctrl.view() == ThemeSettingsView::ColorEditor);

    // Move to Apply color and save with A.
    for (int i = 0; i < 4; ++i) tap_pad(ctrl, kPadDown, hs);
    const ThemeSettingsStepResult applied = tap_pad(ctrl, kPadA, hs);
    CHECK(applied.saved || applied.pending_revert);
    CHECK(ctrl.view() == ThemeSettingsView::Main);
}

void test_layout_non_overlap_and_sanitize() {
    StringCatalog qps;
    CHECK(qps.load_locale_file(source_path("strings/qps-ploc.strings.json"), false).ok);
    qps.set_locale("qps-ploc");

    const struct Size {
        int w;
        int h;
    } sizes[] = {{800, 600}, {1280, 720}, {1920, 1080}};
    const int scales[] = {50, 100, 200};

    for (int loc = 0; loc < 2; ++loc) {
        ThemeSettingsController ctrl;
        ctrl.configure(make_config());
        if (loc == 1) {
            ctrl.set_strings(&qps);
            bool found_qps_preset = false;
            for (const ThemePreset& pr : ctrl.presets()) {
                if (pr.id == "default") found_qps_preset = (pr.label == qps.get(str_id::kTsetPresetDefault));
            }
            CHECK(found_qps_preset);
            CHECK(!ctrl.font_options().empty() && ctrl.font_options().front().label.find("[") == 0);
        }
        ctrl.set_open(true);
        for (const Size& sz : sizes) {
            for (int sc : scales) {
                ctrl.set_ui_scale_percent(sc);
                const OverlayFrameState frame = ctrl.build_frame(sz.w, sz.h, 0.0f);
                const DrawList dl = build_overlay_draw_list(frame, ctrl.active_theme());
                const Rect qm = role_bounds(dl, "quick_menu");
                const Rect tp = role_bounds(dl, "theme_preview");
                CHECK(qm.w > 0.0f && qm.h > 0.0f);
                CHECK(tp.w > 0.0f && tp.h > 0.0f);
                CHECK(tp.x >= 0.0f && tp.y >= 0.0f);
                CHECK(tp.right() <= dl.layout_w + 0.5f);
                CHECK(tp.bottom() <= dl.layout_h + 0.5f);
                CHECK(!rects_overlap(qm, tp));
            }
        }
    }

    // Verify sanitize_overlay_frame clamps sliders and redacts labeled room codes.
    OverlayFrameState dirty;
    dirty.theme_preview.visible = true;
    dirty.theme_preview.slider_r = 999;
    dirty.theme_preview.slider_g = -50;
    dirty.theme_preview.card_body = "Room: ABC123";
    PrivacyOptions priv;
    priv.hide_room_codes = true;
    const OverlayFrameState clean = sanitize_overlay_frame(dirty, priv);
    CHECK(clean.theme_preview.slider_r == 255);
    CHECK(clean.theme_preview.slider_g == 0);
    CHECK(clean.theme_preview.card_body.find("ABC123") == std::string::npos);
    CHECK(clean.theme_preview.card_body.find("****") != std::string::npos);

    const InputCaptureRequest cap = compute_input_capture(clean);
    CHECK(cap.keyboard && cap.mouse && cap.controller && !cap.text_input);
}

} // namespace

int main() {
    test_presets_and_game_update();
    test_sliders_opacity_hex_and_contrast_fix();
    test_white_on_white_revert_and_startup_reset();
    test_fonts_scale_and_resets();
    test_import_export_and_missing_clipboard();
    test_persistence_and_identical_draw_list();
    test_controller_only_walkthrough();
    test_layout_non_overlap_and_sanitize();
    return failures == 0 ? 0 : 1;
}
