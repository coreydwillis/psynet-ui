#include "psynet_ui/theme_settings.h"

#include "psynet_ui/strings.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

namespace psynet_ui {

namespace {

constexpr const char* kPresetGameId = "game";
constexpr const char* kPresetDefaultId = "default";
constexpr const char* kPresetHighContrastId = "high_contrast";
constexpr const char* kPresetColorblindId = "colorblind_safe";
constexpr const char* kPresetRowPrefix = "preset:";

constexpr const char* kTabTheme = "theme";
constexpr const char* kTabColors = "colors";
constexpr const char* kTabFontSize = "font_size";
constexpr const char* kTabAccessibility = "accessibility";
constexpr const char* kTabManage = "manage";

constexpr const char* kRowSurfacePanel = "color.surface_panel";
constexpr const char* kRowPanelOpacity = "panel_opacity";
constexpr const char* kRowSurfaceCard = "color.surface_card";
constexpr const char* kRowTextPrimary = "color.text_primary";
constexpr const char* kRowTextSecondary = "color.text_secondary";
constexpr const char* kRowAccentLime = "color.accent_lime";
constexpr const char* kRowAccentRed = "color.accent_red";
constexpr const char* kRowAccentCyan = "color.accent_cyan";
constexpr const char* kRowAccentGold = "color.accent_gold";
constexpr const char* kRowBorderFocus = "color.border_focus";

constexpr const char* kRowFontFamily = "font_family";
constexpr const char* kRowUiScale = "ui_scale";
constexpr const char* kRowTextSize = "text_size";
constexpr const char* kRowTextScale = "text_scale";
constexpr const char* kRowUppercase = "uppercase_labels";
constexpr const char* kRowBoldText = "bold_text";

constexpr const char* kRowA11yReducedMotion = "a11y.reduced_motion";
constexpr const char* kRowA11yBoldText = "a11y.bold_text";
constexpr const char* kRowA11yMessageDuration = "a11y.message_duration";
constexpr const char* kRowA11yConfirmMode = "a11y.confirm_mode";
constexpr const char* kRowA11yOneHanded = "a11y.one_handed";

constexpr const char* kRowExportTheme = "export_theme";
constexpr const char* kRowImportTheme = "import_theme";
constexpr const char* kRowResetAllGame = "reset_all_game";
constexpr const char* kRowResetAllDefault = "reset_all_default";

constexpr const char* kEdSliderR = "slider_r";
constexpr const char* kEdSliderG = "slider_g";
constexpr const char* kEdSliderB = "slider_b";
constexpr const char* kEdSliderA = "slider_a";
constexpr const char* kEdTypeHex = "type_hex";
constexpr const char* kEdContrast = "contrast";
constexpr const char* kEdUseNearest = "use_nearest";
constexpr const char* kEdResetColor = "reset_color";
constexpr const char* kEdApplyColor = "apply_color";

constexpr float kMinTextSize = 10.0f;
constexpr float kMaxTextSize = 28.0f;
constexpr float kMinTextScale = 0.75f;
constexpr float kMaxTextScale = 2.0f;
constexpr float kTextScaleStep = 0.05f;
constexpr float kContrastTextMin = 4.5f;
constexpr float kContrastBorderMin = 3.0f;
constexpr std::size_t kMaxHexInputLen = 9u;

struct EditableColorSpec {
    const char* row_id;
    ColorToken token;
    ColorToken paired;
    bool editing_fg;
    bool allow_alpha;
    float min_ratio;
};

constexpr EditableColorSpec kEditableColors[] = {
    {kRowSurfacePanel, ColorToken::SurfacePanel, ColorToken::TextPrimary, false, true, kContrastTextMin},
    {kRowSurfaceCard, ColorToken::SurfaceCard, ColorToken::TextPrimary, false, true, kContrastTextMin},
    {kRowTextPrimary, ColorToken::TextPrimary, ColorToken::SurfacePanel, true, false, kContrastTextMin},
    {kRowTextSecondary, ColorToken::TextSecondary, ColorToken::SurfacePanel, true, false, kContrastTextMin},
    {kRowAccentLime, ColorToken::AccentLime, ColorToken::SurfaceCard, true, false, kContrastTextMin},
    {kRowAccentRed, ColorToken::AccentRed, ColorToken::SurfaceCard, true, false, kContrastTextMin},
    {kRowAccentCyan, ColorToken::AccentCyan, ColorToken::SurfaceCard, true, false, kContrastTextMin},
    {kRowAccentGold, ColorToken::AccentGold, ColorToken::SurfaceCard, true, false, kContrastTextMin},
    {kRowBorderFocus, ColorToken::BorderFocus, ColorToken::SurfacePanel, true, false, kContrastBorderMin},
};

const EditableColorSpec* find_editable_spec(const std::string& row_id) {
    for (const auto& spec : kEditableColors) {
        if (row_id == spec.row_id) return &spec;
    }
    return nullptr;
}

const EditableColorSpec* find_editable_spec_by_token(ColorToken token) {
    for (const auto& spec : kEditableColors) {
        if (spec.token == token) return &spec;
    }
    return nullptr;
}

bool ascii_iequals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0u; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

bool is_hex_digit(char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
}

char to_upper_hex(char ch) {
    return (ch >= 'a' && ch <= 'f') ? static_cast<char>(ch - 'a' + 'A') : ch;
}

float clamp_dt(float dt_sec) {
    return (std::isfinite(dt_sec) && dt_sec > 0.0f) ? dt_sec : 0.0f;
}

std::string format_fixed(float value, int decimals) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
}

std::string format_ratio(float ratio) {
    return format_fixed(ratio, 1);
}

std::string format_percent(int pct) {
    return std::to_string(pct) + "%";
}

int alpha_to_percent(std::uint8_t alpha) {
    return std::clamp(static_cast<int>(std::lround(static_cast<float>(alpha) * 100.0f / 255.0f)), 0, 100);
}

std::uint8_t percent_to_alpha(int pct) {
    const int clamped = std::clamp(pct, 0, 100);
    return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(static_cast<float>(clamped) * 255.0f / 100.0f)), 0, 255));
}

bool parse_strict_int(const std::string& raw, int& out) {
    if (raw.empty()) return false;
    std::size_t idx = 0u;
    bool neg = false;
    if (raw[0] == '-') {
        neg = true;
        idx = 1u;
    }
    if (idx >= raw.size()) return false;
    long long acc = 0;
    for (; idx < raw.size(); ++idx) {
        const char ch = raw[idx];
        if (ch < '0' || ch > '9') return false;
        acc = acc * 10 + (ch - '0');
        if (acc > 100000) return false;
    }
    out = static_cast<int>(neg ? -acc : acc);
    return true;
}

bool read_host_setting(const HostServices& services, const char* key, std::string& out) {
    out.clear();
    if (services.load_setting == nullptr) return false;
    std::string buf(kMaxThemeFileBytes, '\0');
    std::size_t len = 0u;
    if (!services.load_setting(key, buf.data(), buf.size(), &len, services.user_data)) {
        return false;
    }
    if (len > buf.size()) len = buf.size();
    buf.resize(len);
    out = std::move(buf);
    return true;
}

bool read_host_clipboard(const HostServices& services, std::string& out) {
    out.clear();
    if (services.read_text == nullptr) return false;
    std::string buf(kMaxThemeFileBytes, '\0');
    std::size_t len = 0u;
    if (!services.read_text(buf.data(), buf.size(), &len, services.user_data)) {
        return false;
    }
    if (len > buf.size()) len = buf.size();
    buf.resize(len);
    out = std::move(buf);
    return true;
}

int find_tab_idx(const std::vector<MenuTab>& tabs, const std::string& id) {
    for (std::size_t i = 0u; i < tabs.size(); ++i) {
        if (tabs[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int find_row_idx(const std::vector<MenuRow>& rows, const std::string& id) {
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

float pair_worst_contrast(Color candidate, Color paired, bool editing_fg) {
    const Color fg = editing_fg ? candidate : paired;
    const Color bg = editing_fg ? paired : candidate;
    return worst_case_contrast(fg, bg);
}

int find_duration_index(int seconds) {
    const int valid = valid_message_duration_sec(seconds);
    for (std::size_t i = 0u; i < kMessageDurationChoiceCount; ++i) {
        if (kMessageDurationChoices[i] == valid) return static_cast<int>(i);
    }
    return 1;
}

int find_scale_index(int percent) {
    const int valid = valid_ui_scale(percent);
    for (std::size_t i = 0u; i < kUiScaleChoiceCount; ++i) {
        if (kUiScaleChoices[i] == valid) return static_cast<int>(i);
    }
    return 0;
}

bool startup_combo_held(const InputFrame& frame) {
    const bool kbd = (frame.keys.down(PhysicalKey::ShiftLeft) || frame.keys.down(PhysicalKey::ShiftRight)) &&
                     frame.keys.down(PhysicalKey::F2);
    const bool bumpers = (frame.pad_buttons & (kPadLB | kPadRB)) == (kPadLB | kPadRB);
    const bool pad = bumpers && ((frame.pad_buttons & kPadSticks) != 0u || frame.keys.down(PhysicalKey::PadBack));
    return kbd || pad;
}

void append_hex_chars(std::string& dst, const std::string& src) {
    for (char ch : src) {
        if (dst.size() >= kMaxHexInputLen) break;
        if (ch == '#' && dst.empty()) {
            dst.push_back('#');
        } else if (is_hex_digit(ch)) {
            dst.push_back(to_upper_hex(ch));
        }
    }
}

bool is_action_held_now(const InputFrame& frame, UiAction action, const InputBindings& bindings, bool text_active) {
    return bindings.is_action_held(action, frame.keys, frame.pad_buttons, frame.mouse, text_active);
}

} // namespace

bool StartupThemeResetTracker::update(const InputFrame& frame, float hold_duration_sec) {
    const float target = (std::isfinite(hold_duration_sec) && hold_duration_sec > 0.0f) ? hold_duration_sec
                                                                                          : kStartupResetHoldSec;
    if (!frame.focused || !startup_combo_held(frame)) {
        held_sec_ = 0.0f;
        fired_ = false;
        return false;
    }
    if (fired_) return false;
    held_sec_ += clamp_dt(frame.dt_sec);
    if (held_sec_ >= target) {
        held_sec_ = target;
        fired_ = true;
        return true;
    }
    return false;
}

float StartupThemeResetTracker::progress(float hold_duration_sec) const noexcept {
    const float target = (std::isfinite(hold_duration_sec) && hold_duration_sec > 0.0f) ? hold_duration_sec
                                                                                          : kStartupResetHoldSec;
    return std::clamp(held_sec_ / target, 0.0f, 1.0f);
}

void StartupThemeResetTracker::reset() noexcept {
    held_sec_ = 0.0f;
    fired_ = false;
}

void ThemeSettingsController::set_strings(const StringCatalog* strings) {
    if (strings_ == strings) return;
    strings_ = strings;
    if (!presets_.empty()) rebuild_presets();
    if (!font_options_.empty()) rebuild_font_options();
}

void ThemeSettingsController::set_accessibility(const AccessibilitySettings& settings) {
    accessibility_ = settings;
    accessibility_.message_duration_sec = valid_message_duration_sec(settings.message_duration_sec);
    accessibility_.text_scale = std::isfinite(settings.text_scale) ? std::clamp(settings.text_scale, 0.75f, 2.0f) : 1.0f;
    current_theme_.typography.bold_text = accessibility_.bold_text;
}

InputBindings ThemeSettingsController::effective_bindings() const {
    return make_one_handed_bindings(accessibility_.one_handed);
}

void ThemeSettingsController::configure(const ThemeSettingsConfig& config) {
    config_ = config;
    if (!std::isfinite(config_.revert_timeout_sec) || config_.revert_timeout_sec <= 0.0f) {
        config_.revert_timeout_sec = kThemeRevertTimeoutSec;
    }
    rebuild_presets();
    rebuild_font_options();
    if (find_preset(active_preset_id_) == nullptr) {
        active_preset_id_ = kPresetGameId;
    }
    current_theme_ = base_theme();
    view_ = ThemeSettingsView::Main;
    revert_preset_id_.clear();
    revert_remaining_sec_ = 0.0f;
    confirm_needs_release_ = false;
    confirm_choice_ = 0;
    mouse_slider_accum_ = 0.0f;
    selected_tab_id_ = kTabTheme;
    selected_row_id_.clear();
    editor_row_id_.clear();
    hex_buffer_.clear();
    notice_text_.clear();
    last_announced_focus_.clear();
    last_announced_notice_.clear();
    sync_main_selection();
}

void ThemeSettingsController::update_game_theme(const Theme& updated_game_theme) {
    Theme old_game = config_.game_theme;
    config_.game_theme = updated_game_theme;
    rebuild_presets();

    if (active_preset_id_ == kPresetGameId) {
        const std::string diff = serialize_player_overrides(old_game, current_theme_);
        const ThemeLoadResult merged = apply_theme_json(updated_game_theme, diff, "player");
        current_theme_ = merged.theme;
    }
    if (view_ == ThemeSettingsView::ConfirmRevert && revert_preset_id_ == kPresetGameId) {
        const std::string rdiff = serialize_player_overrides(old_game, revert_theme_);
        const ThemeLoadResult rmerged = apply_theme_json(updated_game_theme, rdiff, "player");
        revert_theme_ = rmerged.theme;
    }
}

void ThemeSettingsController::set_open(bool open) {
    if (!open) {
        if (view_ == ThemeSettingsView::ConfirmRevert) {
            current_theme_ = revert_theme_;
            if (!revert_preset_id_.empty()) active_preset_id_ = revert_preset_id_;
        } else if (view_ == ThemeSettingsView::ColorEditor || view_ == ThemeSettingsView::HexInput) {
            current_theme_ = editor_original_theme_;
        }
        open_ = false;
        view_ = ThemeSettingsView::Main;
        revert_preset_id_.clear();
        revert_remaining_sec_ = 0.0f;
        confirm_needs_release_ = false;
        confirm_choice_ = 0;
        mouse_slider_accum_ = 0.0f;
        hex_buffer_.clear();
        last_announced_focus_.clear();
        keyboard_.reset();
        input_processor_.reset();
        return;
    }
    open_ = true;
    view_ = ThemeSettingsView::Main;
    notice_text_.clear();
    keyboard_.reset();
    input_processor_.reset();
    if (presets_.empty()) rebuild_presets();
    if (font_options_.empty()) rebuild_font_options();
    sync_main_selection();
}

const Theme& ThemeSettingsController::base_theme() const {
    if (const ThemePreset* preset = find_preset(active_preset_id_)) {
        return preset->theme;
    }
    if (!presets_.empty()) return presets_.front().theme;
    return config_.game_theme;
}

void ThemeSettingsController::set_ui_scale_percent(int percent) {
    ui_scale_percent_ = valid_ui_scale(percent);
}

void ThemeSettingsController::load_from_host(const HostServices& services) {
    if (presets_.empty()) rebuild_presets();
    if (font_options_.empty()) rebuild_font_options();

    std::string preset_id;
    if (read_host_setting(services, kSettingThemePreset, preset_id) && find_preset(preset_id) != nullptr) {
        active_preset_id_ = preset_id;
    } else {
        active_preset_id_ = kPresetGameId;
    }

    const Theme& base = base_theme();
    current_theme_ = base;

    std::string overrides_json;
    if (read_host_setting(services, kSettingThemeOverrides, overrides_json) && !overrides_json.empty()) {
        const ThemeLoadResult loaded = apply_theme_json(base, overrides_json, "player");
        if (loaded.ok) {
            current_theme_ = loaded.theme;
        }
    }

    std::string scale_raw;
    if (read_host_setting(services, kSettingUiScale, scale_raw) && !scale_raw.empty()) {
        int parsed = kUiScaleDefault;
        if (parse_strict_int(scale_raw, parsed)) {
            ui_scale_percent_ = valid_ui_scale(parsed);
        } else {
            ui_scale_percent_ = kUiScaleDefault;
        }
    } else {
        ui_scale_percent_ = kUiScaleDefault;
    }
    std::string a11y_val;
    if (read_host_setting(services, kSettingA11yReducedMotion, a11y_val)) {
        if (a11y_val == "on") accessibility_.reduced_motion = ReducedMotionChoice::On;
        else if (a11y_val == "off") accessibility_.reduced_motion = ReducedMotionChoice::Off;
        else accessibility_.reduced_motion = ReducedMotionChoice::System;
    } else {
        accessibility_.reduced_motion = ReducedMotionChoice::System;
    }
    if (read_host_setting(services, kSettingA11yBoldText, a11y_val) && !a11y_val.empty()) {
        accessibility_.bold_text = (a11y_val == "true");
        current_theme_.typography.bold_text = accessibility_.bold_text;
    } else {
        accessibility_.bold_text = current_theme_.typography.bold_text;
    }
    if (read_host_setting(services, kSettingA11yMessageDuration, a11y_val) && !a11y_val.empty()) {
        int parsed = kDefaultMessageDurationSec;
        accessibility_.message_duration_sec =
            parse_strict_int(a11y_val, parsed) ? valid_message_duration_sec(parsed) : kDefaultMessageDurationSec;
    } else {
        accessibility_.message_duration_sec = kDefaultMessageDurationSec;
    }
    if (read_host_setting(services, kSettingA11yConfirmMode, a11y_val)) {
        accessibility_.confirm_mode = (a11y_val == "hold") ? ConfirmMode::Hold : ConfirmMode::PressTwice;
    } else {
        accessibility_.confirm_mode = ConfirmMode::PressTwice;
    }
    if (read_host_setting(services, kSettingA11yOneHanded, a11y_val)) {
        if (a11y_val == "left") accessibility_.one_handed = OneHandedPreset::LeftHandKeyboard;
        else if (a11y_val == "right") accessibility_.one_handed = OneHandedPreset::RightHandKeyboard;
        else accessibility_.one_handed = OneHandedPreset::Standard;
    } else {
        accessibility_.one_handed = OneHandedPreset::Standard;
    }
    sync_main_selection();
}

bool ThemeSettingsController::save_to_host(const HostServices& services) {
    const StringCatalog& tr = effective_strings();
    if (services.save_setting == nullptr) {
        notice_text_ = services.missing_service_reason("settings", &tr);
        return false;
    }
    const std::string overrides =
        (current_theme_ == base_theme()) ? std::string() : serialize_player_overrides(base_theme(), current_theme_);
    const std::string scale_str =
        (ui_scale_percent_ == kUiScaleDefault) ? std::string() : std::to_string(ui_scale_percent_);

    const bool ok_preset = services.save_setting(kSettingThemePreset, active_preset_id_.c_str(), services.user_data);
    const bool ok_ov = services.save_setting(kSettingThemeOverrides, overrides.c_str(), services.user_data);
    const char* rm_str = accessibility_.reduced_motion == ReducedMotionChoice::On ? "on"
                         : (accessibility_.reduced_motion == ReducedMotionChoice::Off ? "off" : "");
    const char* bold_str = accessibility_.bold_text ? "true" : "";
    const std::string dur_str = accessibility_.message_duration_sec == kDefaultMessageDurationSec
                                    ? std::string()
                                    : std::to_string(accessibility_.message_duration_sec);
    const char* confirm_str = accessibility_.confirm_mode == ConfirmMode::Hold ? "hold" : "";
    const char* hand_str = accessibility_.one_handed == OneHandedPreset::LeftHandKeyboard ? "left"
                           : (accessibility_.one_handed == OneHandedPreset::RightHandKeyboard ? "right" : "");
    const bool ok_scale = services.save_setting(kSettingUiScale, scale_str.c_str(), services.user_data);
    const bool ok_rm = services.save_setting(kSettingA11yReducedMotion, rm_str, services.user_data);
    const bool ok_bold = services.save_setting(kSettingA11yBoldText, bold_str, services.user_data);
    const bool ok_dur = services.save_setting(kSettingA11yMessageDuration, dur_str.c_str(), services.user_data);
    const bool ok_cfm = services.save_setting(kSettingA11yConfirmMode, confirm_str, services.user_data);
    const bool ok_hand = services.save_setting(kSettingA11yOneHanded, hand_str, services.user_data);
    const bool ok = ok_preset && ok_ov && ok_scale && ok_rm && ok_bold && ok_dur && ok_cfm && ok_hand;
    if (!ok) notice_text_ = tr.get(str_id::kActionStatusFailed);
    return ok;
}

bool ThemeSettingsController::reset_one_setting(const std::string& row_id, const HostServices& services) {
    const StringCatalog& tr = effective_strings();
    const Theme& base = base_theme();
    bool changed = false;

    if (const EditableColorSpec* spec = find_editable_spec(row_id)) {
        const Color target = base.color(spec->token);
        if (current_theme_.color(spec->token) != target) {
            current_theme_.set_color(spec->token, target);
            changed = true;
        }
    } else if (row_id == kRowPanelOpacity) {
        Color c = current_theme_.color(ColorToken::SurfacePanel);
        const std::uint8_t target_a = base.color(ColorToken::SurfacePanel).a;
        if (c.a != target_a) {
            c.a = target_a;
            current_theme_.set_color(ColorToken::SurfacePanel, c);
            changed = true;
        }
    } else if (row_id == kRowFontFamily) {
        if (current_theme_.typography.fonts != base.typography.fonts) {
            current_theme_.typography.fonts = base.typography.fonts;
            changed = true;
        }
    } else if (row_id == kRowUiScale) {
        if (ui_scale_percent_ != kUiScaleDefault) {
            ui_scale_percent_ = kUiScaleDefault;
            changed = true;
        }
    } else if (row_id == kRowTextSize) {
        if (current_theme_.typography.base_size != base.typography.base_size) {
            current_theme_.typography.base_size = base.typography.base_size;
            changed = true;
        }
    } else if (row_id == kRowTextScale) {
        if (current_theme_.typography.scale != base.typography.scale) {
            current_theme_.typography.scale = base.typography.scale;
            changed = true;
        }
    } else if (row_id == kRowUppercase) {
        if (current_theme_.typography.uppercase_labels != base.typography.uppercase_labels) {
            current_theme_.typography.uppercase_labels = base.typography.uppercase_labels;
            changed = true;
        }
    } else if (row_id == kRowBoldText || row_id == kRowA11yBoldText) {
        if (current_theme_.typography.bold_text != base.typography.bold_text ||
            accessibility_.bold_text != base.typography.bold_text) {
            current_theme_.typography.bold_text = base.typography.bold_text;
            accessibility_.bold_text = base.typography.bold_text;
            changed = true;
        }
    } else if (row_id == kRowA11yReducedMotion) {
        if (accessibility_.reduced_motion != ReducedMotionChoice::System) {
            accessibility_.reduced_motion = ReducedMotionChoice::System;
            changed = true;
        }
    } else if (row_id == kRowA11yMessageDuration) {
        if (accessibility_.message_duration_sec != kDefaultMessageDurationSec) {
            accessibility_.message_duration_sec = kDefaultMessageDurationSec;
            changed = true;
        }
    } else if (row_id == kRowA11yConfirmMode) {
        if (accessibility_.confirm_mode != ConfirmMode::PressTwice) {
            accessibility_.confirm_mode = ConfirmMode::PressTwice;
            changed = true;
        }
    } else if (row_id == kRowA11yOneHanded) {
        if (accessibility_.one_handed != OneHandedPreset::Standard) {
            accessibility_.one_handed = OneHandedPreset::Standard;
            changed = true;
        }
    } else {
        return false;
    }

    if (changed) {
        notice_text_ = tr.get(str_id::kTsetNoticeResetOne);
        return save_to_host(services);
    }
    return false;
}

bool ThemeSettingsController::reset_all_to_game(const HostServices& services) {
    if (presets_.empty()) rebuild_presets();
    active_preset_id_ = kPresetGameId;
    current_theme_ = base_theme();
    ui_scale_percent_ = kUiScaleDefault;
    accessibility_.reduced_motion = ReducedMotionChoice::System;
    accessibility_.bold_text = current_theme_.typography.bold_text;
    accessibility_.text_scale = 1.0f;
    accessibility_.message_duration_sec = kDefaultMessageDurationSec;
    accessibility_.confirm_mode = ConfirmMode::PressTwice;
    accessibility_.one_handed = OneHandedPreset::Standard;
    view_ = ThemeSettingsView::Main;
    revert_preset_id_.clear();
    revert_remaining_sec_ = 0.0f;
    confirm_needs_release_ = false;
    confirm_choice_ = 0;
    mouse_slider_accum_ = 0.0f;
    notice_text_ = effective_strings().get(str_id::kTsetNoticeResetGame);
    return save_to_host(services);
}

bool ThemeSettingsController::reset_all_to_default(const HostServices& services) {
    if (presets_.empty()) rebuild_presets();
    active_preset_id_ = kPresetDefaultId;
    current_theme_ = base_theme();
    ui_scale_percent_ = kUiScaleDefault;
    accessibility_.reduced_motion = ReducedMotionChoice::System;
    accessibility_.bold_text = current_theme_.typography.bold_text;
    accessibility_.text_scale = 1.0f;
    accessibility_.message_duration_sec = kDefaultMessageDurationSec;
    accessibility_.confirm_mode = ConfirmMode::PressTwice;
    accessibility_.one_handed = OneHandedPreset::Standard;
    view_ = ThemeSettingsView::Main;
    revert_preset_id_.clear();
    revert_remaining_sec_ = 0.0f;
    confirm_needs_release_ = false;
    confirm_choice_ = 0;
    mouse_slider_accum_ = 0.0f;
    notice_text_ = effective_strings().get(str_id::kTsetNoticeResetDefault);
    return save_to_host(services);
}

bool ThemeSettingsController::reset_all_to_safe_default(const HostServices& services) {
    if (presets_.empty()) rebuild_presets();
    active_preset_id_ = kPresetDefaultId;
    current_theme_ = base_theme();
    ui_scale_percent_ = kUiScaleDefault;
    accessibility_.reduced_motion = ReducedMotionChoice::System;
    accessibility_.bold_text = current_theme_.typography.bold_text;
    accessibility_.text_scale = 1.0f;
    accessibility_.message_duration_sec = kDefaultMessageDurationSec;
    accessibility_.confirm_mode = ConfirmMode::PressTwice;
    accessibility_.one_handed = OneHandedPreset::Standard;
    view_ = ThemeSettingsView::Main;
    revert_preset_id_.clear();
    revert_remaining_sec_ = 0.0f;
    confirm_needs_release_ = false;
    confirm_choice_ = 0;
    mouse_slider_accum_ = 0.0f;
    notice_text_ = effective_strings().get(str_id::kTsetNoticeResetSafe);
    return save_to_host(services);
}

bool ThemeSettingsController::import_theme_from_json(const std::string& json, const HostServices& services) {
    const StringCatalog& tr = effective_strings();
    const Theme previous = current_theme_;
    const ThemeLoadResult res = import_theme_json(current_theme_, json);
    if (!res.ok) {
        notice_text_ = tr.get(str_id::kTsetNoticeImportFailed);
        return false;
    }

    bool fonts_kept = false;
    for (const ThemeIssue& issue : res.issues) {
        if (issue.key == "typography.fonts") {
            fonts_kept = true;
            break;
        }
    }

    current_theme_ = res.theme;
    if (is_theme_unreadable(current_theme_)) {
        arm_revert(previous, active_preset_id_, false);
        notice_text_ = tr.get(str_id::kTsetNoticeUnreadable);
        return true;
    }

    const bool saved = save_to_host(services);
    if (saved) {
        notice_text_ = tr.get(fonts_kept ? str_id::kTsetNoticeImportedNoFonts : str_id::kTsetNoticeImported);
    }
    return true;
}

std::string ThemeSettingsController::export_theme_to_json() const {
    return export_theme_json(current_theme_);
}

ThemeSettingsStepResult ThemeSettingsController::handle_input(const InputFrame& frame, const HostServices& services,
                                                              const InputBindings& bindings,
                                                              const RepeatConfig& repeat) {
    ThemeSettingsStepResult res;
    res.open = open_;
    res.view = view_;
    const std::uint32_t combined_pad = frame.pad_buttons | pad_stick(frame.stick_lx, frame.stick_ly);
    if (!open_) {
        prev_keys_ = frame.keys;
        prev_pad_ = combined_pad;
        return res;
    }

    device_tracker_.update(frame);
    const bool text_active = (view_ == ThemeSettingsView::HexInput);
    const ProcessedInput proc = input_processor_.process(frame, true, text_active, bindings, repeat);
    const float dt = clamp_dt(frame.dt_sec);
    const bool activate_held = is_action_held_now(frame, UiAction::Pick, bindings, text_active) ||
                               is_action_held_now(frame, UiAction::Confirm, bindings, text_active);

    if (view_ == ThemeSettingsView::ConfirmRevert) {
        handle_confirm_revert_input(proc, activate_held, dt, services, res);
    } else if (view_ == ThemeSettingsView::HexInput) {
        handle_hex_input(proc, frame, dt, res);
    } else if (view_ == ThemeSettingsView::ColorEditor) {
        handle_editor_input(proc, frame, services, res);
    } else {
        handle_main_input(proc, frame, services, res);
    }

    res.open = open_;
    res.view = view_;
    res.pending_revert = pending_revert();
    res.revert_remaining_sec = revert_remaining_sec();
    res.hide_input_from_game = open_ && proc.hide_input_from_game;
    if (res.notice.empty()) res.notice = notice_text_;

    emit_announcements(bindings);
    prev_keys_ = frame.keys;
    prev_pad_ = combined_pad;
    return res;
}

OverlayFrameState ThemeSettingsController::build_frame(int screen_w, int screen_h, float time_sec,
                                                       const InputBindings& bindings) const {
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent_;
    frame.time_sec = time_sec;
    if (!open_) return frame;

    const StringCatalog& tr = effective_strings();
    QuickMenuOverlayState& qm = frame.quick_menu;
    qm.open = true;
    qm.dock_left = true;
    qm.steady = true;
    qm.show_row_numbers = false;

    const std::vector<MenuTab> tabs = build_main_tabs();
    std::size_t max_rows = 0u;
    for (const MenuTab& tab : tabs) {
        max_rows = std::max(max_rows, tab.rows.size());
    }
    qm.steady_rows = static_cast<int>(std::max<std::size_t>(max_rows, 9u));
    qm.steady_width = 520.0f;
    qm.steady_section_titles = 1;
    qm.steady_reserve_subtitle = true;

    if (view_ == ThemeSettingsView::Main) {
        qm.title = tr.get(str_id::kTsetTitle);
        qm.subtitle = notice_text_.empty() ? format_hint(str_id::kTsetSubtitleMain, bindings) : notice_text_;
        qm.footer_hint = format_hint(str_id::kTsetFooterMain, bindings);
        int active_idx = find_tab_idx(tabs, selected_tab_id_);
        if (active_idx < 0) active_idx = 0;
        for (const MenuTab& tab : tabs) {
            qm.tabs.push_back(tab.label);
        }
        qm.tab_index = active_idx;
        if (!tabs.empty()) {
            qm.rows = tabs[static_cast<std::size_t>(active_idx)].rows;
            const int ridx = find_row_idx(qm.rows, selected_row_id_);
            qm.selected_index = (ridx >= 0) ? ridx : 0;
        }
    } else if (view_ == ThemeSettingsView::ColorEditor) {
        qm.title = token_label(editing_token_);
        qm.subtitle = notice_text_.empty() ? format_hex_color(editor_color_) : notice_text_;
        qm.footer_hint = format_hint(str_id::kTsetFooterEditor, bindings);
        qm.rows = build_editor_rows();
        const int ridx = find_row_idx(qm.rows, editor_row_id_);
        qm.selected_index = (ridx >= 0) ? ridx : 0;
    } else if (view_ == ThemeSettingsView::HexInput) {
        qm.title = tr.get(str_id::kTsetHexTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kTsetHexSubtitle) : notice_text_;
        qm.footer_hint = format_hint(str_id::kTsetFooterHex, bindings);
        MenuRow field;
        field.id = kEdTypeHex;
        field.label = token_label(editing_token_);
        field.value_text = hex_buffer_.empty() ? tr.get(str_id::kTsetHexPlaceholder) : hex_buffer_;
        field.tone = MenuRowTone::Active;
        qm.rows.push_back(std::move(field));
        if (keyboard_.should_show_on_screen(device_tracker_.device())) {
            const std::vector<std::string> kb_lines = keyboard_.lines(&tr);
            for (std::size_t i = 0u; i < kb_lines.size(); ++i) {
                MenuRow line;
                line.id = "kb" + std::to_string(i);
                line.label = kb_lines[i];
                line.tone = MenuRowTone::Neutral;
                qm.rows.push_back(std::move(line));
            }
        }
        qm.selected_index = 0;
    } else {
        qm.title = tr.get(str_id::kTsetConfirmTitle);
        const int secs = std::max(0, static_cast<int>(std::ceil(revert_remaining_sec_)));
        qm.subtitle = tr.format(str_id::kTsetConfirmBanner, {{"seconds", std::to_string(secs)}});
        qm.footer_hint = format_hint(str_id::kTsetFooterConfirm, bindings);
        MenuRow keep;
        keep.id = "keep";
        keep.label = tr.get(str_id::kTsetConfirmKeep);
        keep.tone = MenuRowTone::Positive;
        qm.rows.push_back(std::move(keep));
        MenuRow revert;
        revert.id = "revert";
        revert.label = tr.get(str_id::kTsetConfirmRevert);
        revert.tone = MenuRowTone::Danger;
        qm.rows.push_back(std::move(revert));
        qm.selected_index = confirm_choice_;
    }

    ThemePreviewOverlayState& tp = frame.theme_preview;
    tp.visible = true;
    tp.text_input_active = (view_ == ThemeSettingsView::HexInput);
    tp.title = tr.get(str_id::kTsetPreviewTitle);
    tp.message_text = tr.get(str_id::kTsetPreviewMessage);
    tp.message_kind = MessageKind::Success;
    tp.card_title = tr.get(str_id::kTsetPreviewCardTitle);
    tp.card_body = tr.get(str_id::kTsetPreviewCardBody);
    tp.selected_row_label = tr.get(str_id::kTsetPreviewRowLabel);
    tp.selected_row_value = ui_scale_text(ui_scale_percent_);
    const std::string active_font =
        current_theme_.typography.fonts.empty() ? std::string(bundled_font_name()) : current_theme_.typography.fonts.front();
    tp.font_sample = tr.format(str_id::kTsetPreviewFontSample, {{"font", font_family_display(active_font)}});

    bool contrast_warn = false;
    if (view_ == ThemeSettingsView::ColorEditor || view_ == ThemeSettingsView::HexInput) {
        const EditableColorSpec* spec = find_editable_spec_by_token(editing_token_);
        const ColorToken paired = spec ? spec->paired : ColorToken::SurfacePanel;
        const bool editing_fg = spec ? spec->editing_fg : true;
        tp.show_color_editor = true;
        tp.editing_label = token_label(editing_token_);
        tp.editing_hex = (view_ == ThemeSettingsView::HexInput) ? hex_buffer_ : format_hex_color(editor_color_);
        tp.slider_r = static_cast<int>(editor_color_.r);
        tp.slider_g = static_cast<int>(editor_color_.g);
        tp.slider_b = static_cast<int>(editor_color_.b);
        tp.slider_a = static_cast<int>(editor_color_.a);
        if (editor_row_id_ == kEdSliderR) tp.active_slider = 0;
        else if (editor_row_id_ == kEdSliderG) tp.active_slider = 1;
        else if (editor_row_id_ == kEdSliderB) tp.active_slider = 2;
        else if (editor_row_id_ == kEdSliderA) tp.active_slider = 3;
        else tp.active_slider = -1;
        tp.contrast_summary = format_contrast_text(editor_color_, current_theme_.color(paired), editing_fg, contrast_warn);
    } else {
        tp.contrast_summary = format_overall_contrast_text(contrast_warn);
    }
    tp.contrast_warning = contrast_warn;

    if (view_ == ThemeSettingsView::ConfirmRevert) {
        const int secs = std::max(0, static_cast<int>(std::ceil(revert_remaining_sec_)));
        tp.revert_banner = tr.format(str_id::kTsetConfirmBanner, {{"seconds", std::to_string(secs)}});
    }

    frame.accessibility.reduced_motion = accessibility_.effective_reduced_motion();
    frame.accessibility.bold_text = accessibility_.bold_text || current_theme_.typography.bold_text;
    frame.accessibility.text_scale = accessibility_.text_scale;
    frame.accessibility.high_visibility_focus = (active_preset_id_ == kPresetHighContrastId);
    return frame;
}

const StringCatalog& ThemeSettingsController::effective_strings() const {
    return strings_ != nullptr ? *strings_ : default_english_catalog();
}

const ThemePreset* ThemeSettingsController::find_preset(const std::string& id) const {
    for (const ThemePreset& p : presets_) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void ThemeSettingsController::rebuild_presets() {
    const StringCatalog& tr = effective_strings();
    presets_.clear();
    presets_.push_back(ThemePreset{
        kPresetGameId,
        config_.game_theme_label.empty() ? tr.get(str_id::kTsetPresetGame) : config_.game_theme_label,
        config_.game_theme,
    });
    presets_.push_back(ThemePreset{kPresetDefaultId, tr.get(str_id::kTsetPresetDefault), default_theme()});
    presets_.push_back(ThemePreset{kPresetHighContrastId, tr.get(str_id::kTsetPresetHighContrast), high_contrast_theme()});
    presets_.push_back(ThemePreset{kPresetColorblindId, tr.get(str_id::kTsetPresetColorblind), colorblind_safe_theme()});

    for (const ThemePreset& extra : config_.extra_presets) {
        if (extra.id.empty() || find_preset(extra.id) != nullptr) continue;
        presets_.push_back(extra);
    }
}

void ThemeSettingsController::rebuild_font_options() {
    const StringCatalog& tr = effective_strings();
    font_options_.clear();
    auto push_unique = [&](const std::string& family, const std::string& label, FontSource source) {
        if (family.empty()) return;
        for (const FontOption& existing : font_options_) {
            if (ascii_iequals(existing.family, family)) return;
        }
        font_options_.push_back(FontOption{family, label, source});
    };

    const std::string bundled = bundled_font_name();
    push_unique(bundled, tr.format(str_id::kTsetFontBundled, {{"font", bundled}}), FontSource::Bundled);
    for (const std::string& fam : config_.game_fonts) {
        push_unique(fam, tr.format(str_id::kTsetFontGame, {{"font", fam}}), FontSource::GameAsset);
    }
    for (const std::string& fam : config_.installed_fonts) {
        push_unique(fam, tr.format(str_id::kTsetFontInstalled, {{"font", fam}}), FontSource::SystemFont);
    }
}

void ThemeSettingsController::arm_revert(const Theme& safe_theme, const std::string& safe_preset_id,
                                         bool require_release) {
    revert_theme_ = safe_theme;
    revert_preset_id_ = safe_preset_id;
    revert_remaining_sec_ = config_.revert_timeout_sec;
    confirm_needs_release_ = require_release;
    confirm_choice_ = 0;
    view_ = ThemeSettingsView::ConfirmRevert;
}

void ThemeSettingsController::perform_revert(ThemeSettingsStepResult& res) {
    current_theme_ = revert_theme_;
    if (!revert_preset_id_.empty()) active_preset_id_ = revert_preset_id_;
    revert_preset_id_.clear();
    view_ = ThemeSettingsView::Main;
    revert_remaining_sec_ = 0.0f;
    confirm_needs_release_ = false;
    confirm_choice_ = 0;
    res.theme_changed = true;
    res.reverted = true;
    notice_text_ = effective_strings().get(str_id::kTsetNoticeReverted);
    res.notice = notice_text_;
}

void ThemeSettingsController::begin_color_edit(ColorToken token, const std::string& row_id) {
    editing_token_ = token;
    editor_original_theme_ = current_theme_;
    editor_color_ = current_theme_.color(token);
    editor_row_id_ = kEdSliderR;
    mouse_slider_accum_ = 0.0f;
    selected_row_id_ = row_id;
    notice_text_.clear();
    view_ = ThemeSettingsView::ColorEditor;
    sync_editor_selection();
}

void ThemeSettingsController::finish_color_apply(const HostServices& services, ThemeSettingsStepResult& res) {
    const StringCatalog& tr = effective_strings();
    current_theme_.set_color(editing_token_, editor_color_);
    res.theme_changed = true;
    if (is_theme_unreadable(current_theme_)) {
        arm_revert(editor_original_theme_, active_preset_id_, true);
        notice_text_ = tr.get(str_id::kTsetNoticeUnreadable);
        res.notice = notice_text_;
        return;
    }
    view_ = ThemeSettingsView::Main;
    res.saved = save_to_host(services);
    if (res.saved) notice_text_ = tr.get(str_id::kTsetNoticeSaved);
    res.notice = notice_text_;
}

void ThemeSettingsController::begin_hex_input() {
    hex_buffer_ = format_hex_color(editor_color_);
    last_system_keyboard_available_ = false;
    mouse_slider_accum_ = 0.0f;
    keyboard_.set_field_kind(KeyboardFieldKind::Text, false);
    keyboard_.reset();
    notice_text_.clear();
    view_ = ThemeSettingsView::HexInput;
}

void ThemeSettingsController::submit_hex_input(ThemeSettingsStepResult& res) {
    std::string candidate = hex_buffer_;
    if (!candidate.empty() && candidate.front() != '#' && (candidate.size() == 6u || candidate.size() == 8u)) {
        candidate.insert(candidate.begin(), '#');
    }
    Color parsed{};
    if (!parse_hex_color(candidate, parsed)) {
        notice_text_ = effective_strings().get(str_id::kTsetNoticeInvalidHex);
        res.notice = notice_text_;
        return;
    }
    const EditableColorSpec* spec = find_editable_spec_by_token(editing_token_);
    if (spec != nullptr && !spec->allow_alpha) {
        parsed.a = editor_color_.a;
    }
    editor_color_ = parsed;
    current_theme_.set_color(editing_token_, editor_color_);
    res.theme_changed = true;
    notice_text_.clear();
    view_ = ThemeSettingsView::ColorEditor;
}

void ThemeSettingsController::handle_main_input(const ProcessedInput& proc, const InputFrame& frame,
                                                const HostServices& services, ThemeSettingsStepResult& res) {
    (void)frame;
    const std::vector<MenuTab> tabs = build_main_tabs();
    if (tabs.empty()) return;

    int tab_idx = find_tab_idx(tabs, selected_tab_id_);
    if (tab_idx < 0) tab_idx = 0;

    if (proc.is_triggered(UiAction::Back)) {
        set_open(false);
        return;
    }

    auto switch_tab = [&](int delta) {
        const int n = static_cast<int>(tabs.size());
        tab_idx = (tab_idx + delta % n + n) % n;
        selected_tab_id_ = tabs[static_cast<std::size_t>(tab_idx)].id;
        selected_row_id_.clear();
        notice_text_.clear();
        sync_main_selection();
    };

    if (proc.is_triggered(UiAction::PrevTab)) {
        switch_tab(-1);
        return;
    }
    if (proc.is_triggered(UiAction::NextTab)) {
        switch_tab(1);
        return;
    }

    const std::vector<MenuRow>& rows = tabs[static_cast<std::size_t>(tab_idx)].rows;
    int ridx = find_row_idx(rows, selected_row_id_);
    if (ridx < 0) ridx = 0;

    if (proc.is_triggered(UiAction::Up) && !rows.empty()) {
        const int n = static_cast<int>(rows.size());
        ridx = (ridx - 1 + n) % n;
        selected_row_id_ = rows[static_cast<std::size_t>(ridx)].id;
        return;
    }
    if (proc.is_triggered(UiAction::Down) && !rows.empty()) {
        const int n = static_cast<int>(rows.size());
        ridx = (ridx + 1) % n;
        selected_row_id_ = rows[static_cast<std::size_t>(ridx)].id;
        return;
    }

    if (rows.empty()) return;
    const MenuRow& row = rows[static_cast<std::size_t>(ridx)];
    selected_row_id_ = row.id;

    if (proc.is_triggered(UiAction::Extra)) {
        if (reset_one_setting(row.id, services)) {
            res.saved = true;
            res.theme_changed = (row.id != kRowUiScale);
            res.scale_changed = (row.id == kRowUiScale);
        }
        return;
    }

    if (proc.is_triggered(UiAction::Left)) {
        if (!step_main_row(row.id, -1, services, res, false)) {
            switch_tab(-1);
        }
        return;
    }
    if (proc.is_triggered(UiAction::Right)) {
        if (!step_main_row(row.id, 1, services, res, false)) {
            switch_tab(1);
        }
        return;
    }

    if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
        if (row.id.rfind(kPresetRowPrefix, 0) == 0) {
            const std::string pid = row.id.substr(std::string(kPresetRowPrefix).size());
            if (const ThemePreset* preset = find_preset(pid)) {
                const Theme previous = current_theme_;
                const std::string previous_preset_id = active_preset_id_;
                active_preset_id_ = preset->id;
                current_theme_ = preset->theme;
                res.theme_changed = true;
                if (is_theme_unreadable(current_theme_)) {
                    arm_revert(previous, previous_preset_id, true);
                    notice_text_ = effective_strings().get(str_id::kTsetNoticeUnreadable);
                } else {
                    res.saved = save_to_host(services);
                    if (res.saved) notice_text_ = effective_strings().get(str_id::kTsetNoticeSaved);
                }
            }
            return;
        }
        if (const EditableColorSpec* spec = find_editable_spec(row.id)) {
            begin_color_edit(spec->token, row.id);
            return;
        }
        if (step_main_row(row.id, 1, services, res, true)) {
            return;
        }
        if (row.id == kRowExportTheme) {
            const StringCatalog& tr = effective_strings();
            if (services.copy_text == nullptr) {
                notice_text_ = services.missing_service_reason("clipboard", &tr);
            } else {
                const std::string json = export_theme_to_json();
                notice_text_ = services.copy_text(json.c_str(), services.user_data)
                                   ? tr.get(str_id::kTsetNoticeExported)
                                   : tr.get(str_id::kTsetNoticeExportFailed);
            }
            return;
        }
        if (row.id == kRowImportTheme) {
            const StringCatalog& tr = effective_strings();
            if (services.read_text == nullptr) {
                notice_text_ = services.missing_service_reason("clipboard_read", &tr);
            } else {
                std::string json;
                if (!read_host_clipboard(services, json) || json.empty()) {
                    notice_text_ = tr.get(str_id::kTsetNoticeImportFailed);
                } else {
                    const bool ok = import_theme_from_json(json, services);
                    if (ok) {
                        res.theme_changed = true;
                        res.saved = !pending_revert();
                    }
                }
            }
            return;
        }
        if (row.id == kRowResetAllGame) {
            res.saved = reset_all_to_game(services);
            res.theme_changed = true;
            res.scale_changed = true;
            return;
        }
        if (row.id == kRowResetAllDefault) {
            res.saved = reset_all_to_default(services);
            res.theme_changed = true;
            res.scale_changed = true;
            return;
        }
    }
}

void ThemeSettingsController::handle_editor_input(const ProcessedInput& proc, const InputFrame& frame,
                                                  const HostServices& services, ThemeSettingsStepResult& res) {
    const std::vector<MenuRow> rows = build_editor_rows();
    if (rows.empty()) {
        view_ = ThemeSettingsView::Main;
        return;
    }
    int ridx = find_row_idx(rows, editor_row_id_);
    if (ridx < 0) ridx = 0;

    if (proc.is_triggered(UiAction::Back)) {
        current_theme_ = editor_original_theme_;
        res.theme_changed = true;
        view_ = ThemeSettingsView::Main;
        notice_text_.clear();
        return;
    }

    if (proc.is_triggered(UiAction::Up)) {
        const int n = static_cast<int>(rows.size());
        ridx = (ridx - 1 + n) % n;
        editor_row_id_ = rows[static_cast<std::size_t>(ridx)].id;
        mouse_slider_accum_ = 0.0f;
        return;
    }
    if (proc.is_triggered(UiAction::Down)) {
        const int n = static_cast<int>(rows.size());
        ridx = (ridx + 1) % n;
        editor_row_id_ = rows[static_cast<std::size_t>(ridx)].id;
        mouse_slider_accum_ = 0.0f;
        return;
    }

    const MenuRow& row = rows[static_cast<std::size_t>(ridx)];
    editor_row_id_ = row.id;

    if (proc.is_triggered(UiAction::Extra)) {
        editor_color_ = base_theme().color(editing_token_);
        current_theme_.set_color(editing_token_, editor_color_);
        res.theme_changed = true;
        notice_text_ = effective_strings().get(str_id::kTsetNoticeResetOne);
        return;
    }

    const bool fine = frame.keys.down(PhysicalKey::ShiftLeft) || frame.keys.down(PhysicalKey::ShiftRight);
    int slider_delta = 0;
    if (proc.is_triggered(UiAction::Left)) slider_delta = fine ? -1 : -8;
    else if (proc.is_triggered(UiAction::Right)) slider_delta = fine ? 1 : 8;
    else if (proc.is_triggered(UiAction::PrevTab)) slider_delta = -32;
    else if (proc.is_triggered(UiAction::NextTab)) slider_delta = 32;
    const bool on_slider = (row.id == kEdSliderR || row.id == kEdSliderG || row.id == kEdSliderB || row.id == kEdSliderA);
    if (!frame.mouse.held || !on_slider) {
        mouse_slider_accum_ = 0.0f;
    } else if (std::isfinite(frame.mouse.dx) && frame.mouse.dx != 0.0f) {
        mouse_slider_accum_ += frame.mouse.dx;
        const int drag_steps = static_cast<int>(std::trunc(mouse_slider_accum_ / 2.0f));
        mouse_slider_accum_ -= static_cast<float>(drag_steps) * 2.0f;
        slider_delta += drag_steps;
    }

    if (slider_delta != 0) {
        auto clamp_chan = [&](std::uint8_t ch) {
            return static_cast<std::uint8_t>(std::clamp(static_cast<int>(ch) + slider_delta, 0, 255));
        };
        bool moved = true;
        if (row.id == kEdSliderR) editor_color_.r = clamp_chan(editor_color_.r);
        else if (row.id == kEdSliderG) editor_color_.g = clamp_chan(editor_color_.g);
        else if (row.id == kEdSliderB) editor_color_.b = clamp_chan(editor_color_.b);
        else if (row.id == kEdSliderA) editor_color_.a = clamp_chan(editor_color_.a);
        else moved = false;
        if (moved) {
            current_theme_.set_color(editing_token_, editor_color_);
            res.theme_changed = true;
            return;
        }
    }

    if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
        if (row.id == kEdTypeHex) {
            begin_hex_input();
            return;
        }
        if (row.id == kEdUseNearest) {
            if (const EditableColorSpec* spec = find_editable_spec_by_token(editing_token_)) {
                const ColorSuggestion sug = find_nearest_passing_color(
                    editor_color_, current_theme_.color(spec->paired), spec->editing_fg, spec->min_ratio);
                if (sug.ok) {
                    editor_color_ = sug.color;
                    current_theme_.set_color(editing_token_, editor_color_);
                    res.theme_changed = true;
                    notice_text_ = effective_strings().format(str_id::kTsetNoticeAdjusted,
                                                              {{"ratio", format_ratio(sug.contrast)}});
                }
            }
            return;
        }
        if (row.id == kEdResetColor) {
            editor_color_ = base_theme().color(editing_token_);
            current_theme_.set_color(editing_token_, editor_color_);
            res.theme_changed = true;
            notice_text_ = effective_strings().get(str_id::kTsetNoticeResetOne);
            return;
        }
        if (row.id == kEdApplyColor) {
            finish_color_apply(services, res);
            return;
        }
    }
}

void ThemeSettingsController::handle_hex_input(const ProcessedInput& proc, const InputFrame& frame, float dt_sec,
                                               ThemeSettingsStepResult& res) {
    if (proc.is_triggered(UiAction::Back)) {
        view_ = ThemeSettingsView::ColorEditor;
        notice_text_.clear();
        return;
    }

    const bool pad_types = device_tracker_.device() == InputDevice::Gamepad;
    const bool sk_active = pad_types && !frame.system_keyboard_available;
    bool sk_done = false;
    if (frame.system_keyboard_available != last_system_keyboard_available_) {
        last_system_keyboard_available_ = frame.system_keyboard_available;
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
    }
    if (pad_types) {
        if (frame.system_keyboard_available) {
            res.request_system_keyboard = true;
        } else {
            const std::uint32_t combined_pad = frame.pad_buttons | pad_stick(frame.stick_lx, frame.stick_ly);
            const ScreenKeyboard::Result sk = keyboard_.tick(combined_pad, prev_pad_, dt_sec);
            if (sk.erase && !hex_buffer_.empty()) hex_buffer_.pop_back();
            if (!sk.text.empty()) append_hex_chars(hex_buffer_, sk.text);
            else if (sk.typed != 0) append_hex_chars(hex_buffer_, std::string(1u, sk.typed));
            sk_done = sk.done;
        }
    } else {
        keyboard_.reset();
    }

    if (proc.is_triggered(UiAction::Backspace) && !hex_buffer_.empty()) {
        hex_buffer_.pop_back();
    }
    if (proc.paste_triggered && !proc.pasted_utf8.empty()) {
        hex_buffer_.clear();
        append_hex_chars(hex_buffer_, proc.pasted_utf8);
    }
    if (!proc.typed_utf8.empty()) {
        append_hex_chars(hex_buffer_, proc.typed_utf8);
    }

    const bool kbd_enter = frame.keys.down(PhysicalKey::Enter) && !prev_keys_.down(PhysicalKey::Enter);
    const bool submit = sk_active ? (sk_done || kbd_enter) : (proc.is_triggered(UiAction::Confirm) || sk_done);
    if (submit) {
        submit_hex_input(res);
    }
}

void ThemeSettingsController::handle_confirm_revert_input(const ProcessedInput& proc, bool activate_held, float dt_sec,
                                                          const HostServices& services, ThemeSettingsStepResult& res) {
    revert_remaining_sec_ -= dt_sec;
    if (revert_remaining_sec_ <= 0.0f) {
        perform_revert(res);
        return;
    }
    if (proc.is_triggered(UiAction::Back)) {
        perform_revert(res);
        return;
    }
    if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
        confirm_choice_ = (confirm_choice_ == 0) ? 1 : 0;
        return;
    }
    if (confirm_needs_release_) {
        if (!activate_held) confirm_needs_release_ = false;
        return;
    }
    if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
        if (confirm_choice_ == 1) {
            perform_revert(res);
            return;
        }
        view_ = ThemeSettingsView::Main;
        revert_preset_id_.clear();
        revert_remaining_sec_ = 0.0f;
        confirm_needs_release_ = false;
        confirm_choice_ = 0;
        res.saved = save_to_host(services);
        if (res.saved) notice_text_ = effective_strings().get(str_id::kTsetNoticeKept);
        res.notice = notice_text_;
    }
}

bool ThemeSettingsController::step_main_row(const std::string& row_id, int delta, const HostServices& services,
                                            ThemeSettingsStepResult& res, bool from_activate) {
    if (row_id == kRowPanelOpacity) {
        const Theme previous = current_theme_;
        Color panel = current_theme_.color(ColorToken::SurfacePanel);
        const std::uint8_t prev_a = panel.a;
        const int next_pct = std::clamp(alpha_to_percent(panel.a) + delta * 5, 0, 100);
        const std::uint8_t next_a = percent_to_alpha(next_pct);
        if (next_a != prev_a) {
            panel.a = next_a;
            current_theme_.set_color(ColorToken::SurfacePanel, panel);
            res.theme_changed = true;
            if (next_a < prev_a && is_theme_unreadable(current_theme_)) {
                arm_revert(previous, active_preset_id_, from_activate);
                notice_text_ = effective_strings().get(str_id::kTsetNoticeUnreadable);
                res.notice = notice_text_;
            } else {
                res.saved = save_to_host(services);
            }
        }
        return true;
    }
    if (row_id == kRowFontFamily) {
        if (font_options_.empty()) return true;
        int cur = 0;
        const std::string active = current_theme_.typography.fonts.empty() ? std::string()
                                                                           : current_theme_.typography.fonts.front();
        for (std::size_t i = 0u; i < font_options_.size(); ++i) {
            if (ascii_iequals(font_options_[i].family, active)) {
                cur = static_cast<int>(i);
                break;
            }
        }
        const int n = static_cast<int>(font_options_.size());
        const int next = (cur + delta % n + n) % n;
        const std::string& chosen = font_options_[static_cast<std::size_t>(next)].family;
        std::vector<std::string> list{chosen};
        const std::string bundled = bundled_font_name();
        if (!ascii_iequals(chosen, bundled)) list.push_back(bundled);
        current_theme_.typography.fonts = std::move(list);
        res.theme_changed = true;
        res.saved = save_to_host(services);
        return true;
    }
    if (row_id == kRowUiScale) {
        const int cur = find_scale_index(ui_scale_percent_);
        const int max_idx = static_cast<int>(kUiScaleChoiceCount) - 1;
        const int next = std::clamp(cur + delta, 0, max_idx);
        const int next_pct = kUiScaleChoices[static_cast<std::size_t>(next)];
        if (next_pct != ui_scale_percent_) {
            ui_scale_percent_ = next_pct;
            res.scale_changed = true;
            res.saved = save_to_host(services);
        }
        return true;
    }
    if (row_id == kRowTextSize) {
        const float next = std::clamp(std::round(current_theme_.typography.base_size + static_cast<float>(delta)),
                                      kMinTextSize, kMaxTextSize);
        if (next != current_theme_.typography.base_size) {
            current_theme_.typography.base_size = next;
            res.theme_changed = true;
            res.saved = save_to_host(services);
        }
        return true;
    }
    if (row_id == kRowTextScale) {
        const float next_raw = current_theme_.typography.scale + static_cast<float>(delta) * kTextScaleStep;
        const float snapped = std::round(next_raw * 20.0f) / 20.0f;
        const float next = std::clamp(snapped, kMinTextScale, kMaxTextScale);
        if (next != current_theme_.typography.scale) {
            current_theme_.typography.scale = next;
            res.theme_changed = true;
            res.saved = save_to_host(services);
        }
        return true;
    }
    if (row_id == kRowUppercase) {
        current_theme_.typography.uppercase_labels = !current_theme_.typography.uppercase_labels;
        res.theme_changed = true;
        res.saved = save_to_host(services);
        return true;
    }
    if (row_id == kRowBoldText || row_id == kRowA11yBoldText) {
        const bool next = !(accessibility_.bold_text || current_theme_.typography.bold_text);
        accessibility_.bold_text = next;
        current_theme_.typography.bold_text = next;
        res.theme_changed = true;
        res.saved = save_to_host(services);
        return true;
    }
    if (row_id == kRowA11yReducedMotion) {
        const int cur = static_cast<int>(accessibility_.reduced_motion);
        const int next = (cur + delta % 3 + 3) % 3;
        accessibility_.reduced_motion = static_cast<ReducedMotionChoice>(next);
        res.theme_changed = true;
        res.saved = save_to_host(services);
        return true;
    }
    if (row_id == kRowA11yMessageDuration) {
        const int cur = find_duration_index(accessibility_.message_duration_sec);
        const int max_idx = static_cast<int>(kMessageDurationChoiceCount) - 1;
        const int next = std::clamp(cur + delta, 0, max_idx);
        const int next_sec = kMessageDurationChoices[static_cast<std::size_t>(next)];
        if (next_sec != accessibility_.message_duration_sec) {
            accessibility_.message_duration_sec = next_sec;
            res.saved = save_to_host(services);
        }
        return true;
    }
    if (row_id == kRowA11yConfirmMode) {
        accessibility_.confirm_mode = (accessibility_.confirm_mode == ConfirmMode::PressTwice)
                                          ? ConfirmMode::Hold
                                          : ConfirmMode::PressTwice;
        res.saved = save_to_host(services);
        return true;
    }
    if (row_id == kRowA11yOneHanded) {
        const int cur = static_cast<int>(accessibility_.one_handed);
        const int next = (cur + delta % 3 + 3) % 3;
        accessibility_.one_handed = static_cast<OneHandedPreset>(next);
        res.saved = save_to_host(services);
        return true;
    }
    return false;
}

void ThemeSettingsController::sync_main_selection() {
    const std::vector<MenuTab> tabs = build_main_tabs();
    if (tabs.empty()) return;
    int tidx = find_tab_idx(tabs, selected_tab_id_);
    if (tidx < 0) {
        tidx = 0;
        selected_tab_id_ = tabs.front().id;
    }
    const std::vector<MenuRow>& rows = tabs[static_cast<std::size_t>(tidx)].rows;
    if (!rows.empty() && find_row_idx(rows, selected_row_id_) < 0) {
        selected_row_id_ = rows.front().id;
    }
}

void ThemeSettingsController::sync_editor_selection() {
    const std::vector<MenuRow> rows = build_editor_rows();
    if (!rows.empty() && find_row_idx(rows, editor_row_id_) < 0) {
        editor_row_id_ = rows.front().id;
    }
}

std::vector<MenuTab> ThemeSettingsController::build_main_tabs() const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuTab> tabs;

    {
        MenuTab tab;
        tab.id = kTabTheme;
        tab.label = tr.get(str_id::kTsetTabTheme);
        for (const ThemePreset& preset : presets_) {
            MenuRow row;
            row.id = std::string(kPresetRowPrefix) + preset.id;
            row.label = preset.label;
            row.group = tr.get(str_id::kTsetGroupPresets);
            if (preset.id == active_preset_id_) {
                row.value_text = tr.get(str_id::kTsetValueActive);
                row.tone = MenuRowTone::Active;
            }
            tab.rows.push_back(std::move(row));
        }
        tabs.push_back(std::move(tab));
    }

    {
        MenuTab tab;
        tab.id = kTabColors;
        tab.label = tr.get(str_id::kTsetTabColors);
        const std::string grp = tr.get(str_id::kTsetGroupColors);
        auto add_color_row = [&](const char* row_id, ColorToken token) {
            MenuRow row;
            row.id = row_id;
            row.label = token_label(token);
            row.group = grp;
            row.value_text = format_hex_color(current_theme_.color(token));
            tab.rows.push_back(std::move(row));
        };
        add_color_row(kRowSurfacePanel, ColorToken::SurfacePanel);
        {
            MenuRow row;
            row.id = kRowPanelOpacity;
            row.label = tr.get(str_id::kTsetRowPanelOpacity);
            row.group = grp;
            row.value_text = format_percent(alpha_to_percent(current_theme_.color(ColorToken::SurfacePanel).a));
            tab.rows.push_back(std::move(row));
        }
        add_color_row(kRowSurfaceCard, ColorToken::SurfaceCard);
        add_color_row(kRowTextPrimary, ColorToken::TextPrimary);
        add_color_row(kRowTextSecondary, ColorToken::TextSecondary);
        add_color_row(kRowAccentLime, ColorToken::AccentLime);
        add_color_row(kRowAccentRed, ColorToken::AccentRed);
        add_color_row(kRowAccentCyan, ColorToken::AccentCyan);
        add_color_row(kRowAccentGold, ColorToken::AccentGold);
        add_color_row(kRowBorderFocus, ColorToken::BorderFocus);
        tabs.push_back(std::move(tab));
    }

    {
        MenuTab tab;
        tab.id = kTabFontSize;
        tab.label = tr.get(str_id::kTsetTabFontSize);
        const std::string grp = tr.get(str_id::kTsetGroupFontSize);
        {
            MenuRow row;
            row.id = kRowFontFamily;
            row.label = tr.get(str_id::kTsetRowFontFamily);
            row.group = grp;
            const std::string active = current_theme_.typography.fonts.empty()
                                           ? std::string(bundled_font_name())
                                           : current_theme_.typography.fonts.front();
            row.value_text = font_family_display(active);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowUiScale;
            row.label = tr.get(str_id::kTsetRowUiScale);
            row.group = grp;
            row.value_text = ui_scale_text(ui_scale_percent_);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowTextSize;
            row.label = tr.get(str_id::kTsetRowTextSize);
            row.group = grp;
            row.value_text = format_fixed(current_theme_.typography.base_size, 0);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowTextScale;
            row.label = tr.get(str_id::kTsetRowTextScale);
            row.group = grp;
            row.value_text = format_fixed(current_theme_.typography.scale, 2);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowUppercase;
            row.label = tr.get(str_id::kTsetRowUppercase);
            row.group = grp;
            row.value_text = tr.get(current_theme_.typography.uppercase_labels ? str_id::kRulesValueOn
                                                                               : str_id::kRulesValueOff);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowBoldText;
            row.label = tr.get(str_id::kA11yRowBoldText);
            row.group = grp;
            const bool bold_on = accessibility_.bold_text || current_theme_.typography.bold_text;
            row.value_text = tr.get(bold_on ? str_id::kRulesValueOn : str_id::kRulesValueOff);
            tab.rows.push_back(std::move(row));
        }
        tabs.push_back(std::move(tab));
    }

    {
        MenuTab tab;
        tab.id = kTabAccessibility;
        tab.label = tr.get(str_id::kTsetTabAccessibility);
        const std::string grp = tr.get(str_id::kTsetGroupAccessibility);
        {
            MenuRow row;
            row.id = kRowA11yReducedMotion;
            row.label = tr.get(str_id::kA11yRowReducedMotion);
            row.group = grp;
            const char* rm_key = accessibility_.reduced_motion == ReducedMotionChoice::On
                                     ? str_id::kRulesValueOn
                                     : (accessibility_.reduced_motion == ReducedMotionChoice::Off
                                            ? str_id::kRulesValueOff
                                            : str_id::kA11yMotionSystem);
            row.value_text = tr.get(rm_key);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowA11yBoldText;
            row.label = tr.get(str_id::kA11yRowBoldText);
            row.group = grp;
            const bool bold_on = accessibility_.bold_text || current_theme_.typography.bold_text;
            row.value_text = tr.get(bold_on ? str_id::kRulesValueOn : str_id::kRulesValueOff);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowA11yMessageDuration;
            row.label = tr.get(str_id::kA11yRowMessageDuration);
            row.group = grp;
            row.value_text = tr.format(str_id::kA11yDurationSeconds,
                                       {{"seconds", std::to_string(accessibility_.message_duration_sec)}});
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowA11yConfirmMode;
            row.label = tr.get(str_id::kA11yRowConfirmMode);
            row.group = grp;
            row.value_text = tr.get(accessibility_.confirm_mode == ConfirmMode::Hold
                                        ? str_id::kA11yConfirmHold
                                        : str_id::kA11yConfirmPressTwice);
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowA11yOneHanded;
            row.label = tr.get(str_id::kA11yRowOneHanded);
            row.group = grp;
            const char* hk = accessibility_.one_handed == OneHandedPreset::LeftHandKeyboard
                                 ? str_id::kA11yHandLeft
                                 : (accessibility_.one_handed == OneHandedPreset::RightHandKeyboard
                                        ? str_id::kA11yHandRight
                                        : str_id::kA11yHandStandard);
            row.value_text = tr.get(hk);
            const std::vector<std::string> help =
                build_one_handed_help_lines(effective_bindings(), device_tracker_.device(),
                                            device_tracker_.gamepad_style(), &tr);
            for (std::size_t i = 0u; i < help.size(); ++i) {
                if (i > 0u) row.description += " | ";
                row.description += help[i];
            }
            tab.rows.push_back(std::move(row));
        }
        tabs.push_back(std::move(tab));
    }

    {
        MenuTab tab;
        tab.id = kTabManage;
        tab.label = tr.get(str_id::kTsetTabManage);
        const std::string grp = tr.get(str_id::kTsetGroupManage);
        {
            MenuRow row;
            row.id = kRowExportTheme;
            row.label = tr.get(str_id::kTsetRowExport);
            row.description = tr.get(str_id::kTsetRowExportDesc);
            row.group = grp;
            row.required_service = "clipboard";
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowImportTheme;
            row.label = tr.get(str_id::kTsetRowImport);
            row.description = tr.get(str_id::kTsetRowImportDesc);
            row.group = grp;
            row.required_service = "clipboard_read";
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowResetAllGame;
            row.label = tr.get(str_id::kTsetRowResetGame);
            row.group = grp;
            row.tone = MenuRowTone::Neutral;
            tab.rows.push_back(std::move(row));
        }
        {
            MenuRow row;
            row.id = kRowResetAllDefault;
            row.label = tr.get(str_id::kTsetRowResetDefault);
            row.group = grp;
            row.tone = MenuRowTone::Neutral;
            tab.rows.push_back(std::move(row));
        }
        tabs.push_back(std::move(tab));
    }

    return tabs;
}

std::vector<MenuRow> ThemeSettingsController::build_editor_rows() const {
    const StringCatalog& tr = effective_strings();
    const EditableColorSpec* spec = find_editable_spec_by_token(editing_token_);
    const bool allow_alpha = (spec != nullptr && spec->allow_alpha);
    const ColorToken paired = spec ? spec->paired : ColorToken::SurfacePanel;
    const bool editing_fg = spec ? spec->editing_fg : true;
    const float min_ratio = spec ? spec->min_ratio : kContrastTextMin;
    const float ratio = pair_worst_contrast(editor_color_, current_theme_.color(paired), editing_fg);
    const bool low = ratio < min_ratio;

    std::vector<MenuRow> rows;
    auto push_slider = [&](const char* id, const char* key, std::uint8_t val) {
        MenuRow row;
        row.id = id;
        row.label = tr.get(key);
        row.value_text = std::to_string(static_cast<int>(val));
        rows.push_back(std::move(row));
    };
    push_slider(kEdSliderR, str_id::kTsetEditorRed, editor_color_.r);
    push_slider(kEdSliderG, str_id::kTsetEditorGreen, editor_color_.g);
    push_slider(kEdSliderB, str_id::kTsetEditorBlue, editor_color_.b);
    if (allow_alpha) {
        push_slider(kEdSliderA, str_id::kTsetEditorAlpha, editor_color_.a);
    }

    {
        MenuRow row;
        row.id = kEdTypeHex;
        row.label = tr.get(str_id::kTsetEditorTypeHex);
        row.value_text = format_hex_color(editor_color_);
        rows.push_back(std::move(row));
    }
    {
        MenuRow row;
        row.id = kEdContrast;
        row.label = tr.get(str_id::kTsetEditorContrast);
        row.value_text = format_ratio(ratio) + ":1";
        row.tone = low ? MenuRowTone::Negative : MenuRowTone::Positive;
        row.disabled = true;
        rows.push_back(std::move(row));
    }
    {
        MenuRow row;
        row.id = kEdUseNearest;
        row.label = tr.get(str_id::kTsetEditorUseNearest);
        row.disabled = !low;
        row.tone = low ? MenuRowTone::Active : MenuRowTone::Neutral;
        rows.push_back(std::move(row));
    }
    {
        MenuRow row;
        row.id = kEdResetColor;
        row.label = tr.get(str_id::kTsetEditorResetColor);
        rows.push_back(std::move(row));
    }
    {
        MenuRow row;
        row.id = kEdApplyColor;
        row.label = tr.get(str_id::kTsetEditorApply);
        row.tone = MenuRowTone::Positive;
        rows.push_back(std::move(row));
    }
    return rows;
}

std::string ThemeSettingsController::token_label(ColorToken token) const {
    const StringCatalog& tr = effective_strings();
    switch (token) {
    case ColorToken::SurfacePanel: return tr.get(str_id::kTsetColorSurfacePanel);
    case ColorToken::SurfaceCard: return tr.get(str_id::kTsetColorSurfaceCard);
    case ColorToken::TextPrimary: return tr.get(str_id::kTsetColorTextPrimary);
    case ColorToken::TextSecondary: return tr.get(str_id::kTsetColorTextSecondary);
    case ColorToken::AccentLime: return tr.get(str_id::kTsetColorAccentLime);
    case ColorToken::AccentRed: return tr.get(str_id::kTsetColorAccentRed);
    case ColorToken::AccentCyan: return tr.get(str_id::kTsetColorAccentCyan);
    case ColorToken::AccentGold: return tr.get(str_id::kTsetColorAccentGold);
    case ColorToken::BorderFocus: return tr.get(str_id::kTsetColorBorderFocus);
    default: return color_token_name(token);
    }
}

std::string ThemeSettingsController::font_family_display(const std::string& family) const {
    for (const FontOption& opt : font_options_) {
        if (ascii_iequals(opt.family, family)) return opt.label;
    }
    return family;
}

std::string ThemeSettingsController::format_contrast_text(Color candidate, Color paired, bool editing_fg,
                                                          bool& out_warning) const {
    const StringCatalog& tr = effective_strings();
    const EditableColorSpec* spec = find_editable_spec_by_token(editing_token_);
    const float min_ratio = spec ? spec->min_ratio : kContrastTextMin;
    const float ratio = pair_worst_contrast(candidate, paired, editing_fg);
    out_warning = ratio < min_ratio;
    return tr.format(out_warning ? str_id::kTsetContrastWarn : str_id::kTsetContrastOk,
                     {{"ratio", format_ratio(ratio)}, {"min", format_ratio(min_ratio)}});
}

std::string ThemeSettingsController::format_overall_contrast_text(bool& out_warning) const {
    const StringCatalog& tr = effective_strings();
    const std::vector<ContrastViolation> violations = validate_theme_contrast(current_theme_);
    out_warning = !violations.empty();
    if (!out_warning) {
        return tr.get(str_id::kTsetContrastAllOk);
    }
    return tr.format(str_id::kTsetContrastIssues, {{"count", std::to_string(violations.size())}});
}

std::string ThemeSettingsController::format_hint(const char* key, const InputBindings& bindings) const {
    return format_hint_template(effective_strings().get(key), device_tracker_.device(), device_tracker_.gamepad_style(),
                                bindings);
}

void ThemeSettingsController::emit_announcements(const InputBindings& bindings) {
    if (announcer_ == nullptr || !open_) return;
    const StringCatalog& tr = effective_strings();
    const OverlayFrameState frame = build_frame(1280, 720, 0.0f, bindings);
    const std::string focus = describe_frame_focus_plain_text(frame, &tr);
    if (!focus.empty() && focus != last_announced_focus_) {
        last_announced_focus_ = focus;
        announcer_->push(AnnouncementKind::FocusChanged, AnnouncementPriority::Polite, focus);
    } else if (focus.empty()) {
        last_announced_focus_.clear();
    }
    if (!notice_text_.empty() && notice_text_ != last_announced_notice_) {
        last_announced_notice_ = notice_text_;
        const AnnouncementPriority prio = (view_ == ThemeSettingsView::ConfirmRevert)
                                              ? AnnouncementPriority::Assertive
                                              : AnnouncementPriority::Polite;
        announcer_->push(AnnouncementKind::Notice, prio, notice_text_);
    } else if (notice_text_.empty()) {
        last_announced_notice_.clear();
    }
}

} // namespace psynet_ui
