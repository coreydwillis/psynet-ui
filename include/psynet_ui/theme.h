#pragma once

// Backend-agnostic theme tokens, layered JSON loading (default -> game -> player),
// player override serialization and WCAG 2.1 contrast validation.

#include "psynet_ui/mode_hud_types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

inline constexpr int kThemeSchemaVersion = 1;
inline constexpr std::size_t kMaxThemeFileBytes = 256u * 1024u;
inline constexpr int kMaxThemeJsonDepth = 16;
// Minimum pulse period keeping flashing strictly at or below 3 flashes per second (1000 / 334 = 2.994 Hz).
inline constexpr float kMinSafePulsePeriodMs = 334.0f;

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
    bool operator!=(const Color& o) const { return !(*this == o); }
};

// Parses "#RRGGBB" or "#RRGGBBAA". Returns false without modifying out on invalid input.
bool parse_hex_color(const std::string& text, Color& out);

// Formats a color as uppercase "#RRGGBBAA".
std::string format_hex_color(Color color);

enum class ColorToken : std::uint8_t {
    SurfacePanel = 0,
    SurfaceCard,
    SurfaceHeader,
    SurfaceInput,
    SurfaceScrim,
    SurfaceRowAlt,
    BorderDefault,
    BorderSubtle,
    BorderFocus,
    SelectionFill,
    SelectionIndicator,
    TextPrimary,
    TextSecondary,
    TextDisabled,
    TextOnAccent,
    AccentLime,
    AccentRed,
    AccentCyan,
    AccentGold,
    AccentHeaderTint,
    StatusGood,
    StatusWarning,
    StatusBad,
    StatusNeutral,
    MessageInfo,
    MessageSuccess,
    MessageAlert,
    MessageCelebrate,
    MessageWhisper,
    Count
};

inline constexpr std::size_t kColorTokenCount = static_cast<std::size_t>(ColorToken::Count);

const char* color_token_name(ColorToken token);
bool parse_color_token(const std::string& name, ColorToken& out);

ColorToken accent_color_token(ModeHudAccent accent);
ColorToken message_color_token(MessageKind kind);
ColorToken status_state_color_token(StatusState state);
ColorToken menu_row_tone_color_token(MenuRowTone tone, bool risky = false);
ColorToken radar_blip_color_token(RadarBlipKind kind);

struct ThemeTypography {
    std::vector<std::string> fonts;
    float base_size = 14.0f;
    float line_height = 1.4f;
    int weight_regular = 400;
    int weight_bold = 700;
    float scale = 1.0f;
    bool uppercase_labels = false;
    bool bold_text = false;

    bool operator==(const ThemeTypography& o) const {
        return fonts == o.fonts && base_size == o.base_size && line_height == o.line_height &&
               weight_regular == o.weight_regular && weight_bold == o.weight_bold && scale == o.scale &&
               uppercase_labels == o.uppercase_labels && bold_text == o.bold_text;
    }
    bool operator!=(const ThemeTypography& o) const { return !(*this == o); }
};

struct ThemeShape {
    float spacing = 8.0f;
    float padding = 10.0f;
    float corner_radius = 4.0f;
    float border_width = 1.0f;
    float accent_bar_width = 3.5f;

    bool operator==(const ThemeShape& o) const {
        return spacing == o.spacing && padding == o.padding && corner_radius == o.corner_radius &&
               border_width == o.border_width && accent_bar_width == o.accent_bar_width;
    }
    bool operator!=(const ThemeShape& o) const { return !(*this == o); }
};

struct ThemeMotion {
    float modal_enter_ms = 120.0f;
    float toast_enter_ms = 200.0f;
    float toast_exit_ms = 1250.0f;
    float pulse_period_ms = 1256.0f;

    bool operator==(const ThemeMotion& o) const {
        return modal_enter_ms == o.modal_enter_ms && toast_enter_ms == o.toast_enter_ms &&
               toast_exit_ms == o.toast_exit_ms && pulse_period_ms == o.pulse_period_ms;
    }
    bool operator!=(const ThemeMotion& o) const { return !(*this == o); }
};

struct Theme {
    int schema_version = kThemeSchemaVersion;
    std::string name;
    std::string description;
    std::array<Color, kColorTokenCount> colors{};
    ThemeTypography typography;
    ThemeShape shape;
    ThemeMotion motion;

    Color color(ColorToken token) const { return colors[static_cast<std::size_t>(token)]; }
    void set_color(ColorToken token, Color value) { colors[static_cast<std::size_t>(token)] = value; }

    bool operator==(const Theme& o) const {
        return schema_version == o.schema_version && name == o.name && description == o.description &&
               colors == o.colors && typography == o.typography && shape == o.shape && motion == o.motion;
    }
    bool operator!=(const Theme& o) const { return !(*this == o); }
};

// Built-in default, high-contrast, and colorblind-safe themes (defined in src/core/theme_defaults.cpp).
Theme default_theme();
Theme high_contrast_theme();
Theme colorblind_safe_theme();

struct ThemeIssue {
    std::string layer;
    std::string key;
    std::string message;
};

struct ThemeLoadResult {
    Theme theme;
    std::vector<ThemeIssue> issues;
    bool ok = true; // True unless the layer could not be parsed or had an unsupported schemaVersion
};

// Applies a partial theme JSON layer onto base. Bad values keep the value from base and append an issue.
ThemeLoadResult apply_theme_json(const Theme& base, const std::string& json, const std::string& layer_name);

// Resolves built-in default, optional game theme JSON, and optional player override JSON.
ThemeLoadResult resolve_theme(const std::string& game_json, const std::string& player_json);

// Resolves built-in default, optional game theme file path, and optional player override file path.
ThemeLoadResult resolve_theme_files(const std::string& game_path, const std::string& player_path);

// Serializes only the tokens in player that differ from base as a versioned theme JSON document.
std::string serialize_player_overrides(const Theme& base, const Theme& player);

// WCAG 2.1 luminance and contrast helpers.
float relative_luminance(Color color);
Color composite_over(Color foreground, Color background);
float contrast_ratio(Color foreground, Color background);

// Worst-case contrast ratio of foreground drawn on a translucent surface over both black and white.
float worst_case_contrast(Color foreground, Color surface);

struct ContrastViolation {
    std::string pair;
    ColorToken foreground = ColorToken::TextPrimary;
    ColorToken background = ColorToken::SurfacePanel;
    float ratio_over_black = 0.0f;
    float ratio_over_white = 0.0f;
    float minimum_required = 4.5f;
};

std::vector<ContrastViolation> validate_theme_contrast(const Theme& theme);

// Returns true when all motion durations (modal, toast enter/exit, pulse) are 0 ms or less.
bool is_reduced_motion_theme(const Theme& theme) noexcept;

struct HighContrastIssue {
    std::string key;
    std::string message;
};

// Validates solid opaque surfaces, 7:1 text/accent and 4.5:1 border/focus contrast,
// border_width >= 2.0, and reduced motion.
std::vector<HighContrastIssue> validate_high_contrast_theme(const Theme& theme);

struct ColorSuggestion {
    bool ok = false;
    Color color{};
    float contrast = 0.0f;
};

// Finds the closest color to candidate that achieves at least min_ratio contrast
// against paired over both black and white backgrounds.
ColorSuggestion find_nearest_passing_color(Color candidate, Color paired, bool editing_foreground,
                                           float min_ratio = 4.5f);

// Returns true if any primary/secondary text or focus/selection indicator fails minimum contrast.
bool is_theme_unreadable(const Theme& theme);

// Exports a full versioned theme JSON without typography.fonts (imported themes never load fonts).
std::string export_theme_json(const Theme& theme);

// Imports a theme JSON onto base while preserving base.typography.fonts.
ThemeLoadResult import_theme_json(const Theme& base, const std::string& json);
ThemeLoadResult import_theme_file(const Theme& base, const std::string& path);

// Writes export_theme_json(theme) atomically via a same-directory temporary file and rename.
bool export_theme_file(const Theme& theme, const std::string& path, std::string& error);

} // namespace psynet_ui
