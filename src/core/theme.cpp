#include "psynet_ui/theme.h"

#include "json_mini.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace psynet_ui {

namespace {

constexpr const char* kColorTokenNames[kColorTokenCount] = {
    "surface.panel",
    "surface.card",
    "surface.header",
    "surface.input",
    "surface.scrim",
    "surface.row_alt",
    "border.default",
    "border.subtle",
    "border.focus",
    "selection.fill",
    "selection.indicator",
    "text.primary",
    "text.secondary",
    "text.disabled",
    "text.on_accent",
    "accent.lime",
    "accent.red",
    "accent.cyan",
    "accent.gold",
    "accent.header_tint",
    "status.good",
    "status.warning",
    "status.bad",
    "status.neutral",
    "message.info",
    "message.success",
    "message.alert",
    "message.celebrate",
    "message.whisper",
};

bool hex_nibble(char c, std::uint8_t& out) {
    if (c >= '0' && c <= '9') {
        out = static_cast<std::uint8_t>(c - '0');
        return true;
    }
    if (c >= 'a' && c <= 'f') {
        out = static_cast<std::uint8_t>(10 + (c - 'a'));
        return true;
    }
    if (c >= 'A' && c <= 'F') {
        out = static_cast<std::uint8_t>(10 + (c - 'A'));
        return true;
    }
    return false;
}

bool parse_hex_byte(char hi_c, char lo_c, std::uint8_t& out) {
    std::uint8_t hi = 0;
    std::uint8_t lo = 0;
    if (!hex_nibble(hi_c, hi) || !hex_nibble(lo_c, lo)) return false;
    out = static_cast<std::uint8_t>((hi << 4) | lo);
    return true;
}

void push_issue(std::vector<ThemeIssue>& issues, const std::string& layer, const std::string& key,
                const std::string& message) {
    issues.push_back(ThemeIssue{layer, key, message});
}

void apply_float_field(const detail::JsonValue& obj, const char* key, const std::string& prefix, float min_v,
                       float max_v, float& dst, const std::string& layer, std::vector<ThemeIssue>& issues) {
    const detail::JsonValue* val = obj.find(key);
    if (!val) return;
    const std::string full_key = prefix + "." + key;
    if (val->kind != detail::JsonValue::Kind::Number) {
        push_issue(issues, layer, full_key, "expected number; keeping fallback value");
        return;
    }
    const double d = val->number;
    if (d < static_cast<double>(min_v) || d > static_cast<double>(max_v)) {
        push_issue(issues, layer, full_key,
                   "value out of range [" + std::to_string(min_v) + ", " + std::to_string(max_v) +
                       "]; keeping fallback value");
        return;
    }
    dst = static_cast<float>(d);
}

void apply_int_field(const detail::JsonValue& obj, const char* key, const std::string& prefix, int min_v,
                     int max_v, int& dst, const std::string& layer, std::vector<ThemeIssue>& issues) {
    const detail::JsonValue* val = obj.find(key);
    if (!val) return;
    const std::string full_key = prefix + "." + key;
    if (val->kind != detail::JsonValue::Kind::Number || !val->is_integer) {
        push_issue(issues, layer, full_key, "expected integer; keeping fallback value");
        return;
    }
    const double d = val->number;
    if (d < static_cast<double>(min_v) || d > static_cast<double>(max_v)) {
        push_issue(issues, layer, full_key,
                   "value out of range [" + std::to_string(min_v) + ", " + std::to_string(max_v) +
                       "]; keeping fallback value");
        return;
    }
    dst = static_cast<int>(d);
}

void warn_unknown_keys(const detail::JsonValue& obj, const char* const* known, std::size_t count,
                       const std::string& prefix, const std::string& layer, std::vector<ThemeIssue>& issues) {
    for (const auto& entry : obj.object) {
        bool found = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (entry.first == known[i]) {
                found = true;
                break;
            }
        }
        if (!found) {
            const std::string full_key = prefix.empty() ? entry.first : (prefix + "." + entry.first);
            push_issue(issues, layer, full_key, "unknown key ignored");
        }
    }
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20u) {
                char buf[8] = {};
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    return out;
}

std::string format_number(float v) {
    char buf[32] = {};
    std::snprintf(buf, sizeof(buf), "%.9g", static_cast<double>(v));
    return std::string(buf);
}

bool read_file_bounded(const std::string& path, std::string& out, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "could not open file";
        return false;
    }
    std::string buf;
    buf.resize(kMaxThemeFileBytes + 1u);
    in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    const std::streamsize got = in.gcount();
    if (got > static_cast<std::streamsize>(kMaxThemeFileBytes)) {
        error = "file exceeds maximum size of " + std::to_string(kMaxThemeFileBytes) + " bytes";
        return false;
    }
    buf.resize(static_cast<std::size_t>(got));
    out = std::move(buf);
    return true;
}

double srgb_to_linear(std::uint8_t channel) {
    const double c = static_cast<double>(channel) / 255.0;
    return c <= 0.04045 ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

std::uint8_t clamp_byte(double v) {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return static_cast<std::uint8_t>(std::lround(v));
}

float contrast_over_base(Color fg, Color surface, Color base) {
    const Color bg = composite_over(surface, base);
    const Color blended_fg = composite_over(fg, bg);
    return contrast_ratio(blended_fg, bg);
}

} // namespace

bool parse_hex_color(const std::string& text, Color& out) {
    if ((text.size() != 7 && text.size() != 9) || text[0] != '#') return false;
    Color parsed{};
    if (!parse_hex_byte(text[1], text[2], parsed.r)) return false;
    if (!parse_hex_byte(text[3], text[4], parsed.g)) return false;
    if (!parse_hex_byte(text[5], text[6], parsed.b)) return false;
    parsed.a = 255;
    if (text.size() == 9) {
        if (!parse_hex_byte(text[7], text[8], parsed.a)) return false;
    }
    out = parsed;
    return true;
}

std::string format_hex_color(Color color) {
    char buf[16] = {};
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", static_cast<unsigned>(color.r),
                  static_cast<unsigned>(color.g), static_cast<unsigned>(color.b), static_cast<unsigned>(color.a));
    return std::string(buf);
}

const char* color_token_name(ColorToken token) {
    const std::size_t idx = static_cast<std::size_t>(token);
    if (idx >= kColorTokenCount) return "text.primary";
    return kColorTokenNames[idx];
}

bool parse_color_token(const std::string& name, ColorToken& out) {
    for (std::size_t i = 0; i < kColorTokenCount; ++i) {
        if (name == kColorTokenNames[i]) {
            out = static_cast<ColorToken>(i);
            return true;
        }
    }
    return false;
}

ColorToken accent_color_token(ModeHudAccent accent) {
    switch (accent) {
    case ModeHudAccent::Red: return ColorToken::AccentRed;
    case ModeHudAccent::Cyan: return ColorToken::AccentCyan;
    case ModeHudAccent::Gold: return ColorToken::AccentGold;
    case ModeHudAccent::Lime:
    default: return ColorToken::AccentLime;
    }
}

ColorToken message_color_token(MessageKind kind) {
    switch (kind) {
    case MessageKind::Success: return ColorToken::MessageSuccess;
    case MessageKind::Alert: return ColorToken::MessageAlert;
    case MessageKind::Celebrate:
    case MessageKind::Event: return ColorToken::MessageCelebrate;
    case MessageKind::Whisper: return ColorToken::MessageWhisper;
    case MessageKind::Chat: return ColorToken::TextPrimary;
    case MessageKind::JoinLeave:
    case MessageKind::Info:
    default: return ColorToken::MessageInfo;
    }
}

ColorToken status_state_color_token(StatusState state) {
    switch (state) {
    case StatusState::Connected: return ColorToken::StatusGood;
    case StatusState::Connecting: return ColorToken::StatusWarning;
    case StatusState::Problem: return ColorToken::StatusBad;
    case StatusState::Off:
    default: return ColorToken::StatusNeutral;
    }
}

ColorToken menu_row_tone_color_token(MenuRowTone tone, bool risky) {
    if (risky && (tone == MenuRowTone::Positive || tone == MenuRowTone::Active || tone == MenuRowTone::Danger ||
                  tone == MenuRowTone::None)) {
        return ColorToken::StatusBad;
    }
    switch (tone) {
    case MenuRowTone::Danger: return ColorToken::StatusBad;
    case MenuRowTone::Positive: return ColorToken::StatusGood;
    case MenuRowTone::Active: return ColorToken::StatusWarning;
    case MenuRowTone::Negative:
    case MenuRowTone::Neutral:
    case MenuRowTone::None:
    default: return ColorToken::StatusNeutral;
    }
}

ColorToken radar_blip_color_token(RadarBlipKind kind) {
    switch (kind) {
    case RadarBlipKind::Seeker: return ColorToken::StatusBad;
    case RadarBlipKind::Objective: return ColorToken::AccentCyan;
    case RadarBlipKind::Ping: return ColorToken::AccentGold;
    case RadarBlipKind::Teammate:
    default: return ColorToken::StatusGood;
    }
}

ThemeLoadResult apply_theme_json(const Theme& base, const std::string& json, const std::string& layer_name) {
    ThemeLoadResult result;
    result.theme = base;
    result.ok = true;

    if (json.size() > kMaxThemeFileBytes) {
        result.ok = false;
        push_issue(result.issues, layer_name, "$",
                   "theme JSON exceeds maximum size of " + std::to_string(kMaxThemeFileBytes) + " bytes");
        return result;
    }

    detail::JsonValue root;
    std::string parse_err;
    detail::JsonParser parser(json, kMaxThemeJsonDepth);
    if (!parser.parse(root, parse_err)) {
        result.ok = false;
        push_issue(result.issues, layer_name, "$", "invalid JSON: " + parse_err);
        return result;
    }

    if (root.kind != detail::JsonValue::Kind::Object) {
        result.ok = false;
        push_issue(result.issues, layer_name, "$", "expected top-level JSON object");
        return result;
    }

    const detail::JsonValue* version = root.find("schemaVersion");
    if (!version || version->kind != detail::JsonValue::Kind::Number || !version->is_integer) {
        result.ok = false;
        push_issue(result.issues, layer_name, "schemaVersion", "missing or invalid integer schemaVersion");
        return result;
    }
    if (version->number != static_cast<double>(kThemeSchemaVersion)) {
        result.ok = false;
        char buf[64] = {};
        std::snprintf(buf, sizeof(buf), "%.0f", version->number);
        push_issue(result.issues, layer_name, "schemaVersion",
                   "unsupported schemaVersion " + std::string(buf) + " (expected " +
                       std::to_string(kThemeSchemaVersion) + ")");
        return result;
    }

    static constexpr const char* kTopKeys[] = {"schemaVersion", "name", "description", "colors",
                                               "typography", "shape", "motion"};
    warn_unknown_keys(root, kTopKeys, sizeof(kTopKeys) / sizeof(kTopKeys[0]), "", layer_name, result.issues);

    if (const detail::JsonValue* name = root.find("name")) {
        if (name->kind == detail::JsonValue::Kind::String && !name->text.empty() && name->text.size() <= 64u) {
            result.theme.name = name->text;
        } else {
            push_issue(result.issues, layer_name, "name", "expected non-empty string (max 64 bytes)");
        }
    }

    if (const detail::JsonValue* desc = root.find("description")) {
        if (desc->kind == detail::JsonValue::Kind::String && desc->text.size() <= 240u) {
            result.theme.description = desc->text;
        } else {
            push_issue(result.issues, layer_name, "description", "expected string (max 240 bytes)");
        }
    }

    if (const detail::JsonValue* colors = root.find("colors")) {
        if (colors->kind != detail::JsonValue::Kind::Object) {
            push_issue(result.issues, layer_name, "colors", "expected object; keeping fallback values");
        } else {
            for (const auto& entry : colors->object) {
                ColorToken token = ColorToken::TextPrimary;
                const std::string full_key = "colors." + entry.first;
                if (!parse_color_token(entry.first, token)) {
                    push_issue(result.issues, layer_name, full_key, "unknown color token ignored");
                    continue;
                }
                if (entry.second.kind != detail::JsonValue::Kind::String) {
                    push_issue(result.issues, layer_name, full_key, "expected #RRGGBB or #RRGGBBAA string");
                    continue;
                }
                Color parsed{};
                if (!parse_hex_color(entry.second.text, parsed)) {
                    push_issue(result.issues, layer_name, full_key,
                               "invalid hex color '" + entry.second.text + "'; keeping fallback value");
                    continue;
                }
                result.theme.set_color(token, parsed);
            }
        }
    }

    if (const detail::JsonValue* typo = root.find("typography")) {
        if (typo->kind != detail::JsonValue::Kind::Object) {
            push_issue(result.issues, layer_name, "typography", "expected object; keeping fallback values");
        } else {
            static constexpr const char* kTypoKeys[] = {"fonts", "base_size", "line_height",
                                                        "weight_regular", "weight_bold", "scale", "uppercase_labels",
                                                        "bold_text"};
            warn_unknown_keys(*typo, kTypoKeys, sizeof(kTypoKeys) / sizeof(kTypoKeys[0]), "typography",
                              layer_name, result.issues);
            if (const detail::JsonValue* fonts = typo->find("fonts")) {
                if (fonts->kind != detail::JsonValue::Kind::Array || fonts->array.empty() ||
                    fonts->array.size() > 8u) {
                    push_issue(result.issues, layer_name, "typography.fonts",
                               "expected array of 1 to 8 non-empty font names; keeping fallback list");
                } else {
                    std::vector<std::string> parsed_fonts;
                    bool valid = true;
                    for (const auto& item : fonts->array) {
                        if (item.kind != detail::JsonValue::Kind::String || item.text.empty() ||
                            item.text.size() > 64u) {
                            valid = false;
                            break;
                        }
                        parsed_fonts.push_back(item.text);
                    }
                    if (!valid) {
                        push_issue(result.issues, layer_name, "typography.fonts",
                                   "each font entry must be a non-empty string (max 64 bytes); keeping fallback list");
                    } else {
                        result.theme.typography.fonts = std::move(parsed_fonts);
                    }
                }
            }
            apply_float_field(*typo, "base_size", "typography", 10.0f, 28.0f, result.theme.typography.base_size,
                              layer_name, result.issues);
            apply_float_field(*typo, "line_height", "typography", 1.1f, 2.2f, result.theme.typography.line_height,
                              layer_name, result.issues);
            apply_int_field(*typo, "weight_regular", "typography", 100, 900, result.theme.typography.weight_regular,
                            layer_name, result.issues);
            apply_int_field(*typo, "weight_bold", "typography", 100, 900, result.theme.typography.weight_bold,
                            layer_name, result.issues);
            apply_float_field(*typo, "scale", "typography", 0.75f, 2.0f, result.theme.typography.scale,
                              layer_name, result.issues);
            if (const detail::JsonValue* upper = typo->find("uppercase_labels")) {
                if (upper->kind != detail::JsonValue::Kind::Bool) {
                    push_issue(result.issues, layer_name, "typography.uppercase_labels",
                               "expected boolean; keeping fallback value");
                } else {
                    result.theme.typography.uppercase_labels = upper->boolean;
                }
            }
            if (const detail::JsonValue* bold = typo->find("bold_text")) {
                if (bold->kind != detail::JsonValue::Kind::Bool) {
                    push_issue(result.issues, layer_name, "typography.bold_text",
                               "expected boolean; keeping fallback value");
                } else {
                    result.theme.typography.bold_text = bold->boolean;
                }
            }
        }
    }

    if (const detail::JsonValue* shape = root.find("shape")) {
        if (shape->kind != detail::JsonValue::Kind::Object) {
            push_issue(result.issues, layer_name, "shape", "expected object; keeping fallback values");
        } else {
            static constexpr const char* kShapeKeys[] = {"spacing", "padding", "corner_radius",
                                                         "border_width", "accent_bar_width"};
            warn_unknown_keys(*shape, kShapeKeys, sizeof(kShapeKeys) / sizeof(kShapeKeys[0]), "shape",
                              layer_name, result.issues);
            apply_float_field(*shape, "spacing", "shape", 2.0f, 24.0f, result.theme.shape.spacing,
                              layer_name, result.issues);
            apply_float_field(*shape, "padding", "shape", 4.0f, 32.0f, result.theme.shape.padding,
                              layer_name, result.issues);
            apply_float_field(*shape, "corner_radius", "shape", 0.0f, 24.0f, result.theme.shape.corner_radius,
                              layer_name, result.issues);
            apply_float_field(*shape, "border_width", "shape", 1.0f, 6.0f, result.theme.shape.border_width,
                              layer_name, result.issues);
            apply_float_field(*shape, "accent_bar_width", "shape", 0.0f, 12.0f, result.theme.shape.accent_bar_width,
                              layer_name, result.issues);
        }
    }

    if (const detail::JsonValue* motion = root.find("motion")) {
        if (motion->kind != detail::JsonValue::Kind::Object) {
            push_issue(result.issues, layer_name, "motion", "expected object; keeping fallback values");
        } else {
            static constexpr const char* kMotionKeys[] = {"modal_enter_ms", "toast_enter_ms",
                                                          "toast_exit_ms", "pulse_period_ms"};
            warn_unknown_keys(*motion, kMotionKeys, sizeof(kMotionKeys) / sizeof(kMotionKeys[0]), "motion",
                              layer_name, result.issues);
            apply_float_field(*motion, "modal_enter_ms", "motion", 0.0f, 1000.0f,
                              result.theme.motion.modal_enter_ms, layer_name, result.issues);
            apply_float_field(*motion, "toast_enter_ms", "motion", 0.0f, 1000.0f,
                              result.theme.motion.toast_enter_ms, layer_name, result.issues);
            apply_float_field(*motion, "toast_exit_ms", "motion", 0.0f, 5000.0f,
                              result.theme.motion.toast_exit_ms, layer_name, result.issues);
            {
                float candidate_pulse = result.theme.motion.pulse_period_ms;
                const std::size_t prev_issues = result.issues.size();
                apply_float_field(*motion, "pulse_period_ms", "motion", 0.0f, 10000.0f,
                                  candidate_pulse, layer_name, result.issues);
                if (result.issues.size() == prev_issues) {
                    if (candidate_pulse > 0.0f && candidate_pulse < kMinSafePulsePeriodMs) {
                        push_issue(result.issues, layer_name, "motion.pulse_period_ms",
                                   "must be 0 or at least 334 ms (max 3 flashes per second); keeping fallback value");
                    } else {
                        result.theme.motion.pulse_period_ms = candidate_pulse;
                    }
                }
            }
        }
    }

    return result;
}

ThemeLoadResult resolve_theme(const std::string& game_json, const std::string& player_json) {
    ThemeLoadResult combined;
    combined.theme = default_theme();
    combined.ok = true;

    if (!game_json.empty()) {
        ThemeLoadResult game_res = apply_theme_json(combined.theme, game_json, "game");
        combined.theme = std::move(game_res.theme);
        combined.ok = combined.ok && game_res.ok;
        combined.issues.insert(combined.issues.end(), game_res.issues.begin(), game_res.issues.end());
    }

    if (!player_json.empty()) {
        ThemeLoadResult player_res = apply_theme_json(combined.theme, player_json, "player");
        combined.theme = std::move(player_res.theme);
        combined.ok = combined.ok && player_res.ok;
        combined.issues.insert(combined.issues.end(), player_res.issues.begin(), player_res.issues.end());
    }

    return combined;
}

ThemeLoadResult resolve_theme_files(const std::string& game_path, const std::string& player_path) {
    std::string game_json;
    std::string player_json;
    std::vector<ThemeIssue> file_issues;
    bool all_ok = true;

    if (!game_path.empty()) {
        std::string err;
        if (!read_file_bounded(game_path, game_json, err)) {
            all_ok = false;
            push_issue(file_issues, "game", game_path, err);
            game_json.clear();
        }
    }
    if (!player_path.empty()) {
        std::string err;
        if (!read_file_bounded(player_path, player_json, err)) {
            all_ok = false;
            push_issue(file_issues, "player", player_path, err);
            player_json.clear();
        }
    }

    ThemeLoadResult res = resolve_theme(game_json, player_json);
    res.ok = res.ok && all_ok;
    res.issues.insert(res.issues.begin(), file_issues.begin(), file_issues.end());
    return res;
}

std::string serialize_player_overrides(const Theme& base, const Theme& player) {
    std::vector<std::string> color_entries;
    for (std::size_t i = 0; i < kColorTokenCount; ++i) {
        if (player.colors[i] != base.colors[i]) {
            const auto token = static_cast<ColorToken>(i);
            color_entries.push_back("    \"" + std::string(color_token_name(token)) + "\": \"" +
                                    format_hex_color(player.colors[i]) + "\"");
        }
    }

    std::vector<std::string> typo_entries;
    if (player.typography.fonts != base.typography.fonts) {
        std::string arr = "[";
        for (std::size_t i = 0; i < player.typography.fonts.size(); ++i) {
            if (i > 0) arr += ", ";
            arr += "\"" + json_escape(player.typography.fonts[i]) + "\"";
        }
        arr += "]";
        typo_entries.push_back("    \"fonts\": " + arr);
    }
    if (player.typography.base_size != base.typography.base_size) {
        typo_entries.push_back("    \"base_size\": " + format_number(player.typography.base_size));
    }
    if (player.typography.line_height != base.typography.line_height) {
        typo_entries.push_back("    \"line_height\": " + format_number(player.typography.line_height));
    }
    if (player.typography.weight_regular != base.typography.weight_regular) {
        typo_entries.push_back("    \"weight_regular\": " + std::to_string(player.typography.weight_regular));
    }
    if (player.typography.weight_bold != base.typography.weight_bold) {
        typo_entries.push_back("    \"weight_bold\": " + std::to_string(player.typography.weight_bold));
    }
    if (player.typography.scale != base.typography.scale) {
        typo_entries.push_back("    \"scale\": " + format_number(player.typography.scale));
    }
    if (player.typography.uppercase_labels != base.typography.uppercase_labels) {
        typo_entries.push_back(std::string("    \"uppercase_labels\": ") +
                               (player.typography.uppercase_labels ? "true" : "false"));
    }
    if (player.typography.bold_text != base.typography.bold_text) {
        typo_entries.push_back(std::string("    \"bold_text\": ") +
                               (player.typography.bold_text ? "true" : "false"));
    }

    std::vector<std::string> shape_entries;
    if (player.shape.spacing != base.shape.spacing) {
        shape_entries.push_back("    \"spacing\": " + format_number(player.shape.spacing));
    }
    if (player.shape.padding != base.shape.padding) {
        shape_entries.push_back("    \"padding\": " + format_number(player.shape.padding));
    }
    if (player.shape.corner_radius != base.shape.corner_radius) {
        shape_entries.push_back("    \"corner_radius\": " + format_number(player.shape.corner_radius));
    }
    if (player.shape.border_width != base.shape.border_width) {
        shape_entries.push_back("    \"border_width\": " + format_number(player.shape.border_width));
    }
    if (player.shape.accent_bar_width != base.shape.accent_bar_width) {
        shape_entries.push_back("    \"accent_bar_width\": " + format_number(player.shape.accent_bar_width));
    }

    std::vector<std::string> motion_entries;
    if (player.motion.modal_enter_ms != base.motion.modal_enter_ms) {
        motion_entries.push_back("    \"modal_enter_ms\": " + format_number(player.motion.modal_enter_ms));
    }
    if (player.motion.toast_enter_ms != base.motion.toast_enter_ms) {
        motion_entries.push_back("    \"toast_enter_ms\": " + format_number(player.motion.toast_enter_ms));
    }
    if (player.motion.toast_exit_ms != base.motion.toast_exit_ms) {
        motion_entries.push_back("    \"toast_exit_ms\": " + format_number(player.motion.toast_exit_ms));
    }
    if (player.motion.pulse_period_ms != base.motion.pulse_period_ms) {
        motion_entries.push_back("    \"pulse_period_ms\": " + format_number(player.motion.pulse_period_ms));
    }

    std::ostringstream out;
    out << "{\n  \"schemaVersion\": " << kThemeSchemaVersion;

    const auto emit_section = [&](const char* name, const std::vector<std::string>& entries) {
        if (entries.empty()) return;
        out << ",\n  \"" << name << "\": {\n";
        for (std::size_t i = 0; i < entries.size(); ++i) {
            out << entries[i] << (i + 1 < entries.size() ? "," : "") << "\n";
        }
        out << "  }";
    };

    emit_section("colors", color_entries);
    emit_section("typography", typo_entries);
    emit_section("shape", shape_entries);
    emit_section("motion", motion_entries);
    out << "\n}\n";
    return out.str();
}

float relative_luminance(Color color) {
    const double lum =
        0.2126 * srgb_to_linear(color.r) + 0.7152 * srgb_to_linear(color.g) + 0.0722 * srgb_to_linear(color.b);
    return static_cast<float>(lum);
}

Color composite_over(Color foreground, Color background) {
    const double a = static_cast<double>(foreground.a) / 255.0;
    const double inv = 1.0 - a;
    return Color{
        clamp_byte(static_cast<double>(foreground.r) * a + static_cast<double>(background.r) * inv),
        clamp_byte(static_cast<double>(foreground.g) * a + static_cast<double>(background.g) * inv),
        clamp_byte(static_cast<double>(foreground.b) * a + static_cast<double>(background.b) * inv),
        255,
    };
}

float contrast_ratio(Color foreground, Color background) {
    const float l1 = relative_luminance(foreground);
    const float l2 = relative_luminance(background);
    const float lighter = std::max(l1, l2);
    const float darker = std::min(l1, l2);
    return (lighter + 0.05f) / (darker + 0.05f);
}

float worst_case_contrast(Color foreground, Color surface) {
    const Color black{0, 0, 0, 255};
    const Color white{255, 255, 255, 255};
    return std::min(contrast_over_base(foreground, surface, black),
                    contrast_over_base(foreground, surface, white));
}

std::vector<ContrastViolation> validate_theme_contrast(const Theme& theme) {
    struct CheckPair {
        ColorToken fg;
        ColorToken bg;
        float min_ratio;
    };
    static constexpr CheckPair kPairs[] = {
        {ColorToken::TextPrimary, ColorToken::SurfacePanel, 4.5f},
        {ColorToken::TextPrimary, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::TextPrimary, ColorToken::SurfaceHeader, 4.5f},
        {ColorToken::TextPrimary, ColorToken::SurfaceInput, 4.5f},
        {ColorToken::TextPrimary, ColorToken::SelectionFill, 4.5f},
        {ColorToken::TextSecondary, ColorToken::SurfacePanel, 4.5f},
        {ColorToken::TextSecondary, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::AccentLime, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::AccentRed, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::AccentCyan, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::AccentGold, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::StatusGood, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::StatusWarning, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::StatusBad, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::StatusNeutral, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::MessageInfo, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::MessageSuccess, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::MessageAlert, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::MessageCelebrate, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::MessageWhisper, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::TextOnAccent, ColorToken::AccentLime, 4.5f},
        {ColorToken::TextOnAccent, ColorToken::AccentRed, 4.5f},
        {ColorToken::TextOnAccent, ColorToken::AccentCyan, 4.5f},
        {ColorToken::TextOnAccent, ColorToken::AccentGold, 4.5f},
        {ColorToken::BorderDefault, ColorToken::SurfaceCard, 3.0f},
        {ColorToken::BorderDefault, ColorToken::SurfacePanel, 3.0f},
        {ColorToken::BorderFocus, ColorToken::SurfacePanel, 3.0f},
        {ColorToken::SelectionIndicator, ColorToken::SurfacePanel, 3.0f},
    };

    const Color black{0, 0, 0, 255};
    const Color white{255, 255, 255, 255};
    std::vector<ContrastViolation> violations;
    for (const CheckPair& pair : kPairs) {
        const Color fg = theme.color(pair.fg);
        const Color bg = theme.color(pair.bg);
        const float over_black = contrast_over_base(fg, bg, black);
        const float over_white = contrast_over_base(fg, bg, white);
        if (std::min(over_black, over_white) + 0.001f < pair.min_ratio) {
            violations.push_back(ContrastViolation{
                std::string(color_token_name(pair.fg)) + " on " + color_token_name(pair.bg),
                pair.fg,
                pair.bg,
                over_black,
                over_white,
                pair.min_ratio,
            });
        }
    }
    return violations;
}

bool is_reduced_motion_theme(const Theme& theme) noexcept {
    return theme.motion.modal_enter_ms <= 0.0f && theme.motion.toast_enter_ms <= 0.0f &&
           theme.motion.toast_exit_ms <= 0.0f && theme.motion.pulse_period_ms <= 0.0f;
}

std::vector<HighContrastIssue> validate_high_contrast_theme(const Theme& theme) {
    std::vector<HighContrastIssue> issues;
    const ColorToken solid_tokens[] = {
        ColorToken::SurfacePanel, ColorToken::SurfaceCard, ColorToken::SurfaceHeader, ColorToken::SurfaceInput,
    };
    for (ColorToken tok : solid_tokens) {
        if (theme.color(tok).a != 255u) {
            issues.push_back(HighContrastIssue{color_token_name(tok), "surface must be fully opaque (alpha 255)"});
        }
    }
    struct CheckPair {
        ColorToken fg;
        ColorToken bg;
        float min_ratio;
    };
    static constexpr CheckPair kPairs[] = {
        {ColorToken::TextPrimary, ColorToken::SurfacePanel, 7.0f},
        {ColorToken::TextPrimary, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::TextPrimary, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::TextPrimary, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::TextPrimary, ColorToken::SelectionFill, 7.0f},
        {ColorToken::TextSecondary, ColorToken::SurfacePanel, 7.0f},
        {ColorToken::TextSecondary, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::TextSecondary, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::TextSecondary, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::TextSecondary, ColorToken::SelectionFill, 7.0f},
        {ColorToken::TextDisabled, ColorToken::SurfacePanel, 7.0f},
        {ColorToken::TextDisabled, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::TextDisabled, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::TextDisabled, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::TextDisabled, ColorToken::SelectionFill, 7.0f},
        {ColorToken::AccentLime, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::AccentRed, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::AccentCyan, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::AccentGold, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::AccentLime, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::AccentRed, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::AccentCyan, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::AccentGold, ColorToken::SurfaceHeader, 7.0f},
        {ColorToken::StatusGood, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::StatusWarning, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::StatusBad, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::StatusNeutral, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::StatusGood, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::StatusWarning, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::StatusBad, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::StatusNeutral, ColorToken::SurfaceInput, 7.0f},
        {ColorToken::MessageInfo, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::MessageSuccess, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::MessageAlert, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::MessageCelebrate, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::MessageWhisper, ColorToken::SurfaceCard, 7.0f},
        {ColorToken::TextOnAccent, ColorToken::AccentLime, 7.0f},
        {ColorToken::TextOnAccent, ColorToken::AccentRed, 7.0f},
        {ColorToken::TextOnAccent, ColorToken::AccentCyan, 7.0f},
        {ColorToken::TextOnAccent, ColorToken::AccentGold, 7.0f},
        {ColorToken::BorderDefault, ColorToken::SurfaceCard, 4.5f},
        {ColorToken::BorderDefault, ColorToken::SurfacePanel, 4.5f},
        {ColorToken::BorderFocus, ColorToken::SurfacePanel, 4.5f},
        {ColorToken::BorderFocus, ColorToken::SurfaceInput, 4.5f},
        {ColorToken::SelectionIndicator, ColorToken::SurfacePanel, 4.5f},
    };
    const Color black{0, 0, 0, 255};
    const Color white{255, 255, 255, 255};
    for (const CheckPair& pair : kPairs) {
        const Color fg = theme.color(pair.fg);
        const Color bg = theme.color(pair.bg);
        const float worst = std::min(contrast_over_base(fg, bg, black), contrast_over_base(fg, bg, white));
        if (worst < pair.min_ratio) {
            issues.push_back(HighContrastIssue{
                std::string(color_token_name(pair.fg)) + " on " + color_token_name(pair.bg),
                "fails high-contrast minimum ratio",
            });
        }
    }
    if (theme.shape.border_width < 2.0f) {
        issues.push_back(HighContrastIssue{"shape.border_width", "must be at least 2.0"});
    }
    if (!is_reduced_motion_theme(theme)) {
        issues.push_back(HighContrastIssue{"motion", "all motion durations must be 0 ms"});
    }
    return issues;
}

namespace {

Color lerp_color(Color a, Color b, double t) {
    return Color{
        clamp_byte(static_cast<double>(a.r) + (static_cast<double>(b.r) - static_cast<double>(a.r)) * t),
        clamp_byte(static_cast<double>(a.g) + (static_cast<double>(b.g) - static_cast<double>(a.g)) * t),
        clamp_byte(static_cast<double>(a.b) + (static_cast<double>(b.b) - static_cast<double>(a.b)) * t),
        clamp_byte(static_cast<double>(a.a) + (static_cast<double>(b.a) - static_cast<double>(a.a)) * t),
    };
}

double color_dist_sq(Color a, Color b) {
    const double dr = static_cast<double>(a.r) - static_cast<double>(b.r);
    const double dg = static_cast<double>(a.g) - static_cast<double>(b.g);
    const double db = static_cast<double>(a.b) - static_cast<double>(b.b);
    const double da = static_cast<double>(a.a) - static_cast<double>(b.a);
    return dr * dr + dg * dg + db * db + da * da;
}

float eval_pair_contrast(Color candidate, Color paired, bool editing_foreground) {
    return editing_foreground ? worst_case_contrast(candidate, paired) : worst_case_contrast(paired, candidate);
}

bool json_has_typography_fonts(const std::string& json) {
    detail::JsonValue root;
    std::string err;
    detail::JsonParser parser(json, kMaxThemeJsonDepth);
    if (!parser.parse(root, err) || root.kind != detail::JsonValue::Kind::Object) return false;
    const detail::JsonValue* typo = root.find("typography");
    if (!typo || typo->kind != detail::JsonValue::Kind::Object) return false;
    return typo->find("fonts") != nullptr;
}

} // namespace

ColorSuggestion find_nearest_passing_color(Color candidate, Color paired, bool editing_foreground, float min_ratio) {
    const float initial_ratio = eval_pair_contrast(candidate, paired, editing_foreground);
    if (initial_ratio >= min_ratio) {
        return ColorSuggestion{true, candidate, initial_ratio};
    }

    Color targets[6]{};
    std::size_t target_count = 0u;
    if (editing_foreground) {
        targets[target_count++] = Color{255u, 255u, 255u, candidate.a};
        targets[target_count++] = Color{0u, 0u, 0u, candidate.a};
        if (candidate.a < 255u) {
            targets[target_count++] = Color{255u, 255u, 255u, 255u};
            targets[target_count++] = Color{0u, 0u, 0u, 255u};
        }
    } else {
        targets[target_count++] = Color{0u, 0u, 0u, candidate.a};
        targets[target_count++] = Color{255u, 255u, 255u, candidate.a};
        if (candidate.a < 255u) {
            targets[target_count++] = Color{candidate.r, candidate.g, candidate.b, 255u};
            targets[target_count++] = Color{0u, 0u, 0u, 255u};
            targets[target_count++] = Color{255u, 255u, 255u, 255u};
        }
    }

    bool found = false;
    Color best_pass = candidate;
    float best_pass_ratio = 0.0f;
    double best_dist = 1e30;

    Color best_fallback = candidate;
    float best_fallback_ratio = initial_ratio;

    for (std::size_t ti = 0u; ti < target_count; ++ti) {
        const Color target = targets[ti];
        const float target_ratio = eval_pair_contrast(target, paired, editing_foreground);
        if (target_ratio > best_fallback_ratio) {
            best_fallback_ratio = target_ratio;
            best_fallback = target;
        }
        if (target_ratio < min_ratio) {
            continue;
        }
        double lo = 0.0;
        double hi = 1.0;
        Color hi_col = target;
        float hi_ratio = target_ratio;
        for (int iter = 0; iter < 16; ++iter) {
            const double mid = (lo + hi) * 0.5;
            const Color mc = lerp_color(candidate, target, mid);
            const float mr = eval_pair_contrast(mc, paired, editing_foreground);
            if (mr >= min_ratio) {
                hi = mid;
                hi_col = mc;
                hi_ratio = mr;
            } else {
                lo = mid;
            }
        }
        const double d = color_dist_sq(candidate, hi_col);
        if (!found || d < best_dist) {
            found = true;
            best_dist = d;
            best_pass = hi_col;
            best_pass_ratio = hi_ratio;
        }
    }

    if (found) {
        return ColorSuggestion{true, best_pass, best_pass_ratio};
    }
    return ColorSuggestion{false, best_fallback, best_fallback_ratio};
}

bool is_theme_unreadable(const Theme& theme) {
    const std::vector<ContrastViolation> violations = validate_theme_contrast(theme);
    for (const ContrastViolation& v : violations) {
        const bool is_primary_text = v.foreground == ColorToken::TextPrimary &&
                                     (v.background == ColorToken::SurfacePanel ||
                                      v.background == ColorToken::SurfaceCard ||
                                      v.background == ColorToken::SurfaceHeader ||
                                      v.background == ColorToken::SurfaceInput ||
                                      v.background == ColorToken::SelectionFill);
        const bool is_secondary_text = v.foreground == ColorToken::TextSecondary &&
                                       (v.background == ColorToken::SurfacePanel ||
                                        v.background == ColorToken::SurfaceCard);
        const bool is_focus = (v.foreground == ColorToken::BorderFocus ||
                               v.foreground == ColorToken::SelectionIndicator) &&
                              v.background == ColorToken::SurfacePanel;
        if (is_primary_text || is_secondary_text || is_focus) {
            return true;
        }
    }
    return false;
}

std::string export_theme_json(const Theme& theme) {
    std::ostringstream out;
    out << "{\n  \"schemaVersion\": " << kThemeSchemaVersion;
    if (!theme.name.empty()) {
        out << ",\n  \"name\": \"" << json_escape(theme.name) << "\"";
    }
    if (!theme.description.empty()) {
        out << ",\n  \"description\": \"" << json_escape(theme.description) << "\"";
    }

    out << ",\n  \"colors\": {\n";
    for (std::size_t i = 0u; i < kColorTokenCount; ++i) {
        const auto tok = static_cast<ColorToken>(i);
        out << "    \"" << color_token_name(tok) << "\": \"" << format_hex_color(theme.colors[i]) << "\""
            << (i + 1u < kColorTokenCount ? "," : "") << "\n";
    }
    out << "  }";

    // Typography intentionally omits "fonts" so exported themes stay portable and never bundle font files.
    out << ",\n  \"typography\": {\n"
        << "    \"base_size\": " << format_number(theme.typography.base_size) << ",\n"
        << "    \"line_height\": " << format_number(theme.typography.line_height) << ",\n"
        << "    \"weight_regular\": " << theme.typography.weight_regular << ",\n"
        << "    \"weight_bold\": " << theme.typography.weight_bold << ",\n"
        << "    \"scale\": " << format_number(theme.typography.scale) << ",\n"
        << "    \"uppercase_labels\": " << (theme.typography.uppercase_labels ? "true" : "false") << ",\n"
        << "    \"bold_text\": " << (theme.typography.bold_text ? "true" : "false") << "\n"
        << "  }";

    out << ",\n  \"shape\": {\n"
        << "    \"spacing\": " << format_number(theme.shape.spacing) << ",\n"
        << "    \"padding\": " << format_number(theme.shape.padding) << ",\n"
        << "    \"corner_radius\": " << format_number(theme.shape.corner_radius) << ",\n"
        << "    \"border_width\": " << format_number(theme.shape.border_width) << ",\n"
        << "    \"accent_bar_width\": " << format_number(theme.shape.accent_bar_width) << "\n"
        << "  }";

    out << ",\n  \"motion\": {\n"
        << "    \"modal_enter_ms\": " << format_number(theme.motion.modal_enter_ms) << ",\n"
        << "    \"toast_enter_ms\": " << format_number(theme.motion.toast_enter_ms) << ",\n"
        << "    \"toast_exit_ms\": " << format_number(theme.motion.toast_exit_ms) << ",\n"
        << "    \"pulse_period_ms\": " << format_number(theme.motion.pulse_period_ms) << "\n"
        << "  }\n}\n";
    return out.str();
}

ThemeLoadResult import_theme_json(const Theme& base, const std::string& json) {
    ThemeLoadResult res = apply_theme_json(base, json, "import");
    const bool had_fonts = res.ok && json_has_typography_fonts(json);
    if (res.theme.typography.fonts != base.typography.fonts || had_fonts) {
        res.theme.typography.fonts = base.typography.fonts;
        push_issue(res.issues, "import", "typography.fonts",
                   "imported themes do not override fonts; keeping current font list");
    }
    return res;
}

ThemeLoadResult import_theme_file(const Theme& base, const std::string& path) {
    std::string json;
    std::string err;
    if (!read_file_bounded(path, json, err)) {
        ThemeLoadResult res;
        res.theme = base;
        res.ok = false;
        push_issue(res.issues, "import", path, err);
        return res;
    }
    return import_theme_json(base, json);
}

bool export_theme_file(const Theme& theme, const std::string& path, std::string& error) {
    error.clear();
    if (path.empty()) {
        error = "empty output path";
        return false;
    }
    static std::atomic<std::uint64_t> s_seq{1u};
    const std::uint64_t seq = s_seq.fetch_add(1u, std::memory_order_relaxed);
    const std::filesystem::path target(path);
    const std::filesystem::path tmp = target.string() + ".tmp." + std::to_string(seq);

    const std::string data = export_theme_json(theme);
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "could not open temporary file for writing";
            return false;
        }
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.flush();
        out.close();
        if (!out) {
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
            error = "failed writing temporary theme file";
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmp, target, ec);
#if defined(_WIN32)
    if (ec) {
        std::error_code status_ec;
        if (std::filesystem::exists(target, status_ec) && !std::filesystem::is_directory(target, status_ec)) {
            const std::filesystem::path bak = target.string() + ".bak." + std::to_string(seq);
            std::error_code bak_ec;
            std::filesystem::rename(target, bak, bak_ec);
            if (!bak_ec) {
                ec.clear();
                std::filesystem::rename(tmp, target, ec);
                if (ec) {
                    std::error_code restore_ec;
                    std::filesystem::rename(bak, target, restore_ec);
                } else {
                    std::error_code rm_bak_ec;
                    std::filesystem::remove(bak, rm_bak_ec);
                }
            }
        }
    }
#endif
    if (ec) {
        std::error_code rm_ec;
        std::filesystem::remove(tmp, rm_ec);
        error = "failed renaming temporary theme file: " + ec.message();
        return false;
    }
    return true;
}

} // namespace psynet_ui
