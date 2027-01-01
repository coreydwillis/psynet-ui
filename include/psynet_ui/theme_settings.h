#pragma once

// Headless in-game theme settings controller with live preview, RGBA sliders,
// hex entry (keyboard and controller on-screen keyboard), font picker, UI scale,
// per-row and full resets, live WCAG 2.1 contrast validation with nearest passing
// color suggestions, 15-second revert for unreadable edits, startup hold reset,
// minimal host-service persistence, and font-free theme import/export.

#include "psynet_ui/accessibility.h"
#include "psynet_ui/font.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/ui_scale.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

inline constexpr const char* kPlayerThemeOverrideFilename = "psynet-theme-override.json";
inline constexpr const char* kSettingThemePreset = "psynet.ui.theme.preset";
inline constexpr const char* kSettingThemeOverrides = "psynet.ui.theme.overrides";
inline constexpr const char* kSettingUiScale = "psynet.ui.scale";
inline constexpr float kThemeRevertTimeoutSec = 15.0f;
inline constexpr float kStartupResetHoldSec = 2.0f;

struct ThemePreset {
    std::string id;
    std::string label;
    Theme theme;
};

struct FontOption {
    std::string family;
    std::string label;
    FontSource source = FontSource::Bundled;
};

struct ThemeSettingsConfig {
    Theme game_theme = default_theme();
    std::string game_theme_label;
    std::vector<ThemePreset> extra_presets;
    std::vector<std::string> game_fonts;
    std::vector<std::string> installed_fonts;
    float revert_timeout_sec = kThemeRevertTimeoutSec;
};

enum class ThemeSettingsView : std::uint8_t {
    Main = 0,
    ColorEditor,
    HexInput,
    ConfirmRevert,
};

struct ThemeSettingsStepResult {
    bool open = false;
    ThemeSettingsView view = ThemeSettingsView::Main;
    bool theme_changed = false;
    bool scale_changed = false;
    bool saved = false;
    bool reverted = false;
    bool pending_revert = false;
    float revert_remaining_sec = 0.0f;
    bool hide_input_from_game = false;
    bool request_system_keyboard = false;
    std::string notice;
};

// Detects holding Shift+F2 (keyboard) or LB+RB+L3+R3 / LB+RB+Back (controller)
// at startup to recover from unreadable themes without opening the settings menu.
class StartupThemeResetTracker {
public:
    bool update(const InputFrame& frame, float hold_duration_sec = kStartupResetHoldSec);
    float progress(float hold_duration_sec = kStartupResetHoldSec) const noexcept;
    void reset() noexcept;

private:
    float held_sec_ = 0.0f;
    bool fired_ = false;
};

class ThemeSettingsController {
public:
    void set_strings(const StringCatalog* strings);
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_announcer(AccessibilityAnnouncer* announcer) noexcept { announcer_ = announcer; }
    AccessibilityAnnouncer* announcer() const noexcept { return announcer_; }

    const AccessibilitySettings& accessibility() const noexcept { return accessibility_; }
    void set_accessibility(const AccessibilitySettings& settings);
    void set_system_reduced_motion(bool reduced) noexcept { accessibility_.system_reduced_motion = reduced; }
    InputBindings effective_bindings() const;

    void set_gamepad_style(GamepadStyle style) { device_tracker_.set_gamepad_style(style); }
    GamepadStyle gamepad_style() const { return device_tracker_.gamepad_style(); }
    InputDevice device() const { return device_tracker_.device(); }

    void configure(const ThemeSettingsConfig& config);
    void update_game_theme(const Theme& updated_game_theme);

    bool open() const noexcept { return open_; }
    void set_open(bool open);

    ThemeSettingsView view() const noexcept { return view_; }
    const std::string& active_preset_id() const noexcept { return active_preset_id_; }
    const Theme& active_theme() const noexcept { return current_theme_; }
    const Theme& base_theme() const;
    int ui_scale_percent() const noexcept { return ui_scale_percent_; }
    void set_ui_scale_percent(int percent);

    const std::vector<ThemePreset>& presets() const noexcept { return presets_; }
    const std::vector<FontOption>& font_options() const noexcept { return font_options_; }
    const std::string& selected_tab_id() const noexcept { return selected_tab_id_; }
    const std::string& selected_row_id() const noexcept { return selected_row_id_; }
    const std::string& notice_text() const noexcept { return notice_text_; }
    bool pending_revert() const noexcept { return view_ == ThemeSettingsView::ConfirmRevert; }
    float revert_remaining_sec() const noexcept {
        return pending_revert() ? revert_remaining_sec_ : 0.0f;
    }

    // Loads preset, sparse overrides, and UI scale through HostServices.
    void load_from_host(const HostServices& services);

    // Saves preset, sparse overrides (empty when unchanged), and UI scale (empty at 100%).
    bool save_to_host(const HostServices& services);

    // Resets one row back to the active preset base (or 100% for UI scale).
    bool reset_one_setting(const std::string& row_id, const HostServices& services);
    bool reset_all_to_game(const HostServices& services);
    bool reset_all_to_default(const HostServices& services);
    bool reset_all_to_safe_default(const HostServices& services);

    // Font-free import/export using the same validation rules as theme files.
    bool import_theme_from_json(const std::string& json, const HostServices& services);
    std::string export_theme_to_json() const;

    ThemeSettingsStepResult handle_input(const InputFrame& frame, const HostServices& services,
                                         const InputBindings& bindings = InputBindings::default_bindings(),
                                         const RepeatConfig& repeat = {});

    OverlayFrameState build_frame(int screen_w, int screen_h, float time_sec = 0.0f,
                                  const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    const StringCatalog& effective_strings() const;
    const ThemePreset* find_preset(const std::string& id) const;
    void rebuild_presets();
    void rebuild_font_options();
    void arm_revert(const Theme& safe_theme, const std::string& safe_preset_id, bool require_release);
    void perform_revert(ThemeSettingsStepResult& res);
    void begin_color_edit(ColorToken token, const std::string& row_id);
    void finish_color_apply(const HostServices& services, ThemeSettingsStepResult& res);
    void begin_hex_input();
    void submit_hex_input(ThemeSettingsStepResult& res);
    void handle_main_input(const ProcessedInput& proc, const InputFrame& frame, const HostServices& services,
                           ThemeSettingsStepResult& res);
    void handle_editor_input(const ProcessedInput& proc, const InputFrame& frame, const HostServices& services,
                             ThemeSettingsStepResult& res);
    void handle_hex_input(const ProcessedInput& proc, const InputFrame& frame, float dt_sec,
                          ThemeSettingsStepResult& res);
    void handle_confirm_revert_input(const ProcessedInput& proc, bool activate_held, float dt_sec,
                                     const HostServices& services, ThemeSettingsStepResult& res);
    bool step_main_row(const std::string& row_id, int delta, const HostServices& services,
                       ThemeSettingsStepResult& res, bool from_activate = false);
    void sync_main_selection();
    void sync_editor_selection();
    std::vector<MenuTab> build_main_tabs() const;
    std::vector<MenuRow> build_editor_rows() const;
    std::string token_label(ColorToken token) const;
    std::string font_family_display(const std::string& family) const;
    std::string format_contrast_text(Color candidate, Color paired, bool editing_fg, bool& out_warning) const;
    std::string format_overall_contrast_text(bool& out_warning) const;
    std::string format_hint(const char* key, const InputBindings& bindings) const;
    void emit_announcements(const InputBindings& bindings);

    const StringCatalog* strings_ = nullptr;
    AccessibilityAnnouncer* announcer_ = nullptr;
    ThemeSettingsConfig config_;
    AccessibilitySettings accessibility_;
    std::vector<ThemePreset> presets_;
    std::vector<FontOption> font_options_;

    HintDeviceTracker device_tracker_;
    InputProcessor input_processor_;
    ScreenKeyboard keyboard_;

    bool open_ = false;
    ThemeSettingsView view_ = ThemeSettingsView::Main;

    std::string active_preset_id_;
    Theme current_theme_ = default_theme();
    int ui_scale_percent_ = kUiScaleDefault;

    std::string selected_tab_id_;
    std::string selected_row_id_;
    std::string editor_row_id_;
    std::string notice_text_;
    std::string last_announced_focus_;
    std::string last_announced_notice_;

    ColorToken editing_token_ = ColorToken::AccentLime;
    Color editor_color_{};
    Theme editor_original_theme_ = default_theme();
    std::string hex_buffer_;

    Theme revert_theme_ = default_theme();
    std::string revert_preset_id_;
    float revert_remaining_sec_ = 0.0f;
    bool confirm_needs_release_ = false;
    int confirm_choice_ = 0;
    float mouse_slider_accum_ = 0.0f;
    bool last_system_keyboard_available_ = false;

    KeyStateSet prev_keys_;
    std::uint32_t prev_pad_ = 0u;
};

} // namespace psynet_ui
