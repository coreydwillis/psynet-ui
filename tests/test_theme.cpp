#include "check.h"

#include "psynet_ui/theme.h"

#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

using namespace psynet_ui;

namespace {

std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

int main() {
    const std::string root = PSYNET_UI_SOURCE_DIR;

    // Hex parsing and formatting
    Color parsed{};
    CHECK(parse_hex_color("#0B0E1A", parsed) && parsed == (Color{0x0B, 0x0E, 0x1A, 0xFF}));
    CHECK(parse_hex_color("#a6ff4de8", parsed) && parsed == (Color{0xA6, 0xFF, 0x4D, 0xE8}));
    CHECK(format_hex_color(parsed) == "#A6FF4DE8");
    CHECK(!parse_hex_color("0B0E1A", parsed));
    CHECK(!parse_hex_color("#12345", parsed));
    CHECK(!parse_hex_color("#GGGGGG", parsed));

    // Built-in presets match shipped JSON files verbatim
    const ThemeLoadResult def_file = resolve_theme_files(root + "/themes/default.theme.json", "");
    CHECK(def_file.ok && def_file.issues.empty());
    CHECK(def_file.theme == default_theme());
    CHECK(validate_theme_contrast(def_file.theme).empty());

    const ThemeLoadResult hc_file = resolve_theme_files(root + "/themes/high-contrast.theme.json", "");
    CHECK(hc_file.ok && hc_file.issues.empty());
    CHECK(hc_file.theme == high_contrast_theme());
    CHECK(validate_theme_contrast(hc_file.theme).empty());
    CHECK(validate_high_contrast_theme(hc_file.theme).empty());
    CHECK(is_reduced_motion_theme(hc_file.theme));
    CHECK(!is_reduced_motion_theme(def_file.theme));

    const ThemeLoadResult cb_file = resolve_theme_files(root + "/themes/colorblind-safe.theme.json", "");
    CHECK(cb_file.ok && cb_file.issues.empty());
    CHECK(cb_file.theme == colorblind_safe_theme());
    CHECK(validate_theme_contrast(cb_file.theme).empty());

    // Partial game theme and player override precedence: default -> game -> player
    const std::string sky_json = read_text(root + "/examples/themes/skyline-sample.theme.json");
    const std::string player_json = read_text(root + "/examples/themes/player-override.theme.json");
    const ThemeLoadResult layered = resolve_theme(sky_json, player_json);
    CHECK(layered.ok && layered.issues.empty());
    CHECK(validate_theme_contrast(layered.theme).empty());
    CHECK(layered.theme.color(ColorToken::SurfacePanel) == (Color{0x13, 0x10, 0x24, 0xEB}));
    CHECK(layered.theme.color(ColorToken::AccentLime) == (Color{0x78, 0xFF, 0xB4, 0xFF}));
    CHECK(layered.theme.color(ColorToken::TextPrimary) == (Color{0xF6, 0xF4, 0xFF, 0xFF}));
    CHECK(std::fabs(layered.theme.typography.scale - 1.1f) < 0.001f);
    CHECK(layered.theme.motion.pulse_period_ms == 0.0f);
    CHECK(layered.theme.shape.corner_radius == 6.0f);
    // Unspecified token falls through to built-in default
    CHECK(layered.theme.color(ColorToken::SurfaceScrim) == default_theme().color(ColorToken::SurfaceScrim));

    // Player override serialization round-trips only changed tokens
    const ThemeLoadResult game_only = resolve_theme(sky_json, "");
    const std::string serialized = serialize_player_overrides(game_only.theme, layered.theme);
    CHECK(serialized.find("accent.lime") != std::string::npos);
    CHECK(serialized.find("surface.panel") == std::string::npos);
    const ThemeLoadResult roundtrip = resolve_theme(sky_json, serialized);
    CHECK(roundtrip.ok && roundtrip.issues.empty());
    CHECK(roundtrip.theme.colors == layered.theme.colors);
    CHECK(roundtrip.theme.typography == layered.theme.typography);
    CHECK(roundtrip.theme.shape == layered.theme.shape);
    CHECK(roundtrip.theme.motion == layered.theme.motion);

    Theme precise = game_only.theme;
    precise.typography.scale = 1.23456f;
    const std::string precise_json = serialize_player_overrides(game_only.theme, precise);
    const ThemeLoadResult precise_rt = resolve_theme(sky_json, precise_json);
    CHECK(precise_rt.ok && precise_rt.issues.empty());
    CHECK(precise_rt.theme.typography.scale == precise.typography.scale);

    // Invalid inputs fall back cleanly and report issues
    const Theme base = default_theme();
    const ThemeLoadResult bad_json = apply_theme_json(base, "{not json", "bad");
    CHECK(!bad_json.ok && !bad_json.issues.empty() && bad_json.theme == base);

    const ThemeLoadResult newer_ver = apply_theme_json(base, R"({"schemaVersion": 99})", "future");
    CHECK(!newer_ver.ok && !newer_ver.issues.empty() && newer_ver.theme == base);

    const ThemeLoadResult huge_ver = apply_theme_json(base, R"({"schemaVersion": 999999999999})", "huge");
    CHECK(!huge_ver.ok && !huge_ver.issues.empty() && huge_ver.theme == base);

    std::string oversized(kMaxThemeFileBytes + 16u, ' ');
    const ThemeLoadResult too_big = apply_theme_json(base, oversized, "big");
    CHECK(!too_big.ok && !too_big.issues.empty());

    std::string deep;
    for (int i = 0; i < kMaxThemeJsonDepth + 4; ++i) deep += "{\"a\":";
    deep += "1";
    for (int i = 0; i < kMaxThemeJsonDepth + 4; ++i) deep += "}";
    const ThemeLoadResult too_deep = apply_theme_json(base, deep, "deep");
    CHECK(!too_deep.ok && !too_deep.issues.empty());

    const std::string mixed_bad = R"({
        "schemaVersion": 1,
        "unknownTop": true,
        "colors": {
            "accent.lime": "not-a-color",
            "accent.cyan": 123,
            "unknown.token": "#112233",
            "accent.gold": "#FFE066"
        },
        "typography": {
            "fonts": [],
            "base_size": 999
        },
        "shape": {
            "border_width": 0
        },
        "motion": {
            "modal_enter_ms": -5
        }
    })";
    const ThemeLoadResult mixed_res = apply_theme_json(base, mixed_bad, "player");
    CHECK(mixed_res.ok);
    CHECK(mixed_res.issues.size() >= 7u);
    CHECK(mixed_res.theme.color(ColorToken::AccentGold) == (Color{0xFF, 0xE0, 0x66, 0xFF}));
    CHECK(mixed_res.theme.color(ColorToken::AccentLime) == base.color(ColorToken::AccentLime));
    CHECK(mixed_res.theme.color(ColorToken::AccentCyan) == base.color(ColorToken::AccentCyan));
    CHECK(mixed_res.theme.typography.fonts == base.typography.fonts);
    CHECK(mixed_res.theme.typography.base_size == base.typography.base_size);
    CHECK(mixed_res.theme.shape.border_width == base.shape.border_width);
    CHECK(mixed_res.theme.motion.modal_enter_ms == base.motion.modal_enter_ms);

    // Contrast checker catches legacy low-contrast alert red (3.4:1) and card border (2.1:1)
    Theme legacy = default_theme();
    legacy.set_color(ColorToken::SurfaceCard, Color{11, 14, 26, 214});
    legacy.set_color(ColorToken::MessageAlert, Color{255, 97, 97, 255});
    legacy.set_color(ColorToken::BorderDefault, Color{54, 72, 98, 255});
    const auto violations = validate_theme_contrast(legacy);
    bool saw_alert = false;
    bool saw_border = false;
    for (const auto& v : violations) {
        if (v.foreground == ColorToken::MessageAlert) saw_alert = true;
        if (v.foreground == ColorToken::BorderDefault) saw_border = true;
    }
    CHECK(saw_alert && saw_border);

    // typography.uppercase_labels parses, rejects non-booleans, and round-trips through player overrides
    Theme upper_theme = base;
    upper_theme.typography.uppercase_labels = true;
    const std::string upper_json = serialize_player_overrides(base, upper_theme);
    CHECK(upper_json.find("\"uppercase_labels\": true") != std::string::npos);
    const ThemeLoadResult upper_rt = resolve_theme("", upper_json);
    CHECK(upper_rt.ok && upper_rt.issues.empty() && upper_rt.theme.typography.uppercase_labels);

    const ThemeLoadResult bad_upper =
        apply_theme_json(base, R"({"schemaVersion": 1, "typography": {"uppercase_labels": "yes"}})", "player");
    CHECK(bad_upper.ok && !bad_upper.issues.empty() && !bad_upper.theme.typography.uppercase_labels);

    // typography.bold_text parses, rejects non-booleans, and round-trips through player overrides
    Theme bold_theme = base;
    bold_theme.typography.bold_text = true;
    const std::string bold_json = serialize_player_overrides(base, bold_theme);
    CHECK(bold_json.find("\"bold_text\": true") != std::string::npos);
    const ThemeLoadResult bold_rt = resolve_theme("", bold_json);
    CHECK(bold_rt.ok && bold_rt.issues.empty() && bold_rt.theme.typography.bold_text);

    const ThemeLoadResult bad_bold =
        apply_theme_json(base, R"({"schemaVersion": 1, "typography": {"bold_text": "yes"}})", "player");
    CHECK(bad_bold.ok && !bad_bold.issues.empty() && !bad_bold.theme.typography.bold_text);

    // motion.pulse_period_ms rejects values in (0, 334) to enforce <= 3 Hz flashing; accepts 0 and >= 334
    const ThemeLoadResult fast_pulse =
        apply_theme_json(base, R"({"schemaVersion": 1, "motion": {"pulse_period_ms": 200}})", "player");
    CHECK(fast_pulse.ok && !fast_pulse.issues.empty() &&
          fast_pulse.theme.motion.pulse_period_ms == base.motion.pulse_period_ms);
    const ThemeLoadResult zero_pulse =
        apply_theme_json(base, R"({"schemaVersion": 1, "motion": {"pulse_period_ms": 0}})", "player");
    CHECK(zero_pulse.ok && zero_pulse.issues.empty() && zero_pulse.theme.motion.pulse_period_ms == 0.0f);
    const ThemeLoadResult min_pulse =
        apply_theme_json(base, R"({"schemaVersion": 1, "motion": {"pulse_period_ms": 334}})", "player");
    CHECK(min_pulse.ok && min_pulse.issues.empty() && min_pulse.theme.motion.pulse_period_ms == 334.0f);

    return failures == 0 ? 0 : 1;
}
