#include "psynet_ui/manifest.h"

#include "json_file_util.h"
#include "json_mini.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace psynet_ui {

namespace {

bool parse_safe_zone_kind(const std::string& value, SafeZoneKind& out) {
    if (value == "bottom_left_hud") {
        out = SafeZoneKind::BottomLeftHud;
        return true;
    }
    if (value == "bottom_right_hud") {
        out = SafeZoneKind::BottomRightHud;
        return true;
    }
    if (value == "custom") {
        out = SafeZoneKind::Custom;
        return true;
    }
    return false;
}

bool parse_invite_style(const std::string& value, InviteStyle& out) {
    if (value == "code_at_server") {
        out = InviteStyle::CodeAtServer;
        return true;
    }
    if (value == "uri_with_fingerprint") {
        out = InviteStyle::UriWithFingerprint;
        return true;
    }
    if (value == "code_only") {
        out = InviteStyle::CodeOnly;
        return true;
    }
    return false;
}

bool parse_unit_float(const detail::JsonValue& obj, const char* field, const std::string& prefix, float& out,
                      std::vector<ConfigDiagnostic>& diags) {
    const std::string full = prefix + "." + field;
    const detail::JsonValue* val = obj.find(field);
    if (!val) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full, "missing required number");
        return false;
    }
    double num = 0.0;
    if (!detail::extract_number(*val, num)) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full, "expected finite number");
        return false;
    }
    if (num < 0.0 || num > 1.0) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full, "value must be in range [0, 1]");
        return false;
    }
    out = static_cast<float>(num);
    return true;
}

void parse_feature_bool(const detail::JsonValue& obj, const char* field, bool& dst,
                        std::vector<ConfigDiagnostic>& diags, bool& ok) {
    const detail::JsonValue* val = obj.find(field);
    if (!val) return;
    if (val->kind != detail::JsonValue::Kind::Bool) {
        detail::push_diag(diags, DiagnosticSeverity::Error, std::string("features.") + field, "expected boolean");
        ok = false;
        return;
    }
    dst = val->boolean;
}

} // namespace

ManifestLoadResult parse_overlay_manifest_json(const std::string& json) {
    ManifestLoadResult result;
    result.ok = false;

    if (json.size() > kMaxManifestFileBytes) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$",
                          "manifest exceeds maximum size of " + std::to_string(kMaxManifestFileBytes) + " bytes");
        return result;
    }

    detail::JsonValue root;
    std::string parse_err;
    detail::JsonParser parser(json, kMaxManifestJsonDepth);
    if (!parser.parse(root, parse_err)) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$", "invalid JSON: " + parse_err);
        return result;
    }

    if (root.kind != detail::JsonValue::Kind::Object) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$", "expected top-level JSON object");
        return result;
    }

    if (!detail::validate_schema_version_1(root, kOverlayManifestSchemaVersion, result.diagnostics)) {
        return result;
    }
    result.manifest.schema_version = kOverlayManifestSchemaVersion;

    bool ok = true;

    static constexpr const char* kTopKeys[] = {
        "schemaVersion", "game_id",         "display_name", "protocol_version", "max_players",
        "invite_format", "default_theme",   "hosting_options", "safe_zones",    "default_keys",
        "features",
    };
    detail::warn_unknown_object_keys(root, kTopKeys, sizeof(kTopKeys) / sizeof(kTopKeys[0]), "", result.diagnostics);

    // game_id (required)
    if (const detail::JsonValue* gid = root.find("game_id")) {
        if (gid->kind != detail::JsonValue::Kind::String) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "game_id", "expected string");
            ok = false;
        } else if (!detail::is_lower_slug_id(gid->text, 2u, 32u)) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "game_id",
                              "must be 2-32 chars matching ^[a-z0-9][a-z0-9_-]{1,31}$");
            ok = false;
        } else {
            result.manifest.game_id = gid->text;
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "game_id", "missing required string");
        ok = false;
    }

    // display_name (required)
    if (const detail::JsonValue* name = root.find("display_name")) {
        if (name->kind != detail::JsonValue::Kind::String) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "display_name", "expected string");
            ok = false;
        } else if (name->text.empty() || name->text.size() > 80u) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "display_name",
                              "must be 1 to 80 bytes");
            ok = false;
        } else {
            result.manifest.display_name = name->text;
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "display_name", "missing required string");
        ok = false;
    }

    // protocol_version (required)
    if (const detail::JsonValue* pv = root.find("protocol_version")) {
        std::int64_t parsed = 0;
        if (!detail::extract_int64(*pv, 1, std::numeric_limits<int>::max(), parsed)) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "protocol_version",
                              "expected positive integer");
            ok = false;
        } else {
            result.manifest.protocol_version = static_cast<int>(parsed);
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "protocol_version",
                          "missing required integer");
        ok = false;
    }

    // max_players (required)
    if (const detail::JsonValue* mp = root.find("max_players")) {
        std::int64_t parsed = 0;
        if (!detail::extract_int64(*mp, 1, 64, parsed)) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "max_players",
                              "expected integer in range [1, 64]");
            ok = false;
        } else {
            result.manifest.max_players = static_cast<int>(parsed);
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "max_players", "missing required integer");
        ok = false;
    }

    // invite_format (optional)
    if (const detail::JsonValue* inv = root.find("invite_format")) {
        if (inv->kind != detail::JsonValue::Kind::Object) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "invite_format", "expected object");
            ok = false;
        } else {
            static constexpr const char* kInvKeys[] = {"scheme", "style", "supports_fingerprint"};
            detail::warn_unknown_object_keys(*inv, kInvKeys, sizeof(kInvKeys) / sizeof(kInvKeys[0]), "invite_format",
                                             result.diagnostics);
            if (const detail::JsonValue* scheme = inv->find("scheme")) {
                if (scheme->kind != detail::JsonValue::Kind::String || scheme->text.size() > 32u) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "invite_format.scheme",
                                      "expected string (max 32 bytes)");
                    ok = false;
                } else {
                    result.manifest.invite_format.scheme = scheme->text;
                }
            }
            if (const detail::JsonValue* style = inv->find("style")) {
                InviteStyle parsed_style = InviteStyle::CodeAtServer;
                if (style->kind != detail::JsonValue::Kind::String ||
                    !parse_invite_style(style->text, parsed_style)) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "invite_format.style",
                                      "expected 'uri_with_fingerprint', 'code_at_server', or 'code_only'");
                    ok = false;
                } else {
                    result.manifest.invite_format.style = parsed_style;
                }
            }
            if (const detail::JsonValue* fp = inv->find("supports_fingerprint")) {
                if (fp->kind != detail::JsonValue::Kind::Bool) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error,
                                      "invite_format.supports_fingerprint", "expected boolean");
                    ok = false;
                } else {
                    result.manifest.invite_format.supports_fingerprint = fp->boolean;
                }
            }
        }
    }

    // default_theme (optional)
    if (const detail::JsonValue* dt = root.find("default_theme")) {
        if (dt->kind != detail::JsonValue::Kind::String || dt->text.size() > 160u) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "default_theme",
                              "expected string (max 160 bytes)");
            ok = false;
        } else {
            result.manifest.default_theme = dt->text;
        }
    }

    // hosting_options (optional)
    if (const detail::JsonValue* ho = root.find("hosting_options")) {
        if (ho->kind != detail::JsonValue::Kind::String || ho->text.size() > 160u) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "hosting_options",
                              "expected string (max 160 bytes)");
            ok = false;
        } else {
            result.manifest.hosting_options = ho->text;
        }
    }

    // safe_zones (optional)
    if (const detail::JsonValue* sz = root.find("safe_zones")) {
        if (sz->kind != detail::JsonValue::Kind::Array) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "safe_zones", "expected array");
            ok = false;
        } else if (sz->array.size() > 16u) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "safe_zones",
                              "maximum of 16 safe zones exceeded");
            ok = false;
        } else {
            static constexpr const char* kZoneKeys[] = {"kind", "x", "y", "w", "h"};
            for (std::size_t i = 0; i < sz->array.size(); ++i) {
                const std::string pfx = "safe_zones[" + std::to_string(i) + "]";
                const detail::JsonValue& item = sz->array[i];
                if (item.kind != detail::JsonValue::Kind::Object) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx, "expected object");
                    ok = false;
                    continue;
                }
                detail::warn_unknown_object_keys(item, kZoneKeys, sizeof(kZoneKeys) / sizeof(kZoneKeys[0]), pfx,
                                                 result.diagnostics);
                SafeZone zone;
                bool zok = true;
                if (const detail::JsonValue* kind = item.find("kind")) {
                    if (kind->kind != detail::JsonValue::Kind::String ||
                        !parse_safe_zone_kind(kind->text, zone.kind)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".kind",
                                          "expected 'bottom_left_hud', 'bottom_right_hud', or 'custom'");
                        zok = false;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".kind",
                                      "missing required string");
                    zok = false;
                }
                zok = parse_unit_float(item, "x", pfx, zone.x_frac, result.diagnostics) && zok;
                zok = parse_unit_float(item, "y", pfx, zone.y_frac, result.diagnostics) && zok;
                zok = parse_unit_float(item, "w", pfx, zone.w_frac, result.diagnostics) && zok;
                zok = parse_unit_float(item, "h", pfx, zone.h_frac, result.diagnostics) && zok;
                if (zok) {
                    result.manifest.safe_zones.zones.push_back(zone);
                } else {
                    ok = false;
                }
            }
        }
    }

    // default_keys (optional)
    if (const detail::JsonValue* keys = root.find("default_keys")) {
        if (keys->kind != detail::JsonValue::Kind::Object) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "default_keys", "expected object");
            ok = false;
        } else if (keys->object.size() > 32u) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "default_keys",
                              "maximum of 32 key entries exceeded");
            ok = false;
        } else {
            for (const auto& entry : keys->object) {
                const std::string full = "default_keys." + entry.first;
                if (entry.second.kind != detail::JsonValue::Kind::String || entry.second.text.empty() ||
                    entry.second.text.size() > 64u) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, full,
                                      "expected non-empty string (max 64 bytes)");
                    ok = false;
                    continue;
                }
                result.manifest.default_keys[entry.first] = entry.second.text;
            }
        }
    }

    // features (optional)
    if (const detail::JsonValue* feat = root.find("features")) {
        if (feat->kind != detail::JsonValue::Kind::Object) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "features", "expected object");
            ok = false;
        } else {
            static constexpr const char* kFeatKeys[] = {
                "lobby_browser", "host_panel",          "quick_menu",     "rules_viewer",
                "chat",          "slash_commands",      "radar",          "roster",
                "controller_keyboard", "theme_settings",
            };
            detail::warn_unknown_object_keys(*feat, kFeatKeys, sizeof(kFeatKeys) / sizeof(kFeatKeys[0]), "features",
                                             result.diagnostics);
            parse_feature_bool(*feat, "lobby_browser", result.manifest.features.lobby_browser, result.diagnostics, ok);
            parse_feature_bool(*feat, "host_panel", result.manifest.features.host_panel, result.diagnostics, ok);
            parse_feature_bool(*feat, "quick_menu", result.manifest.features.quick_menu, result.diagnostics, ok);
            parse_feature_bool(*feat, "rules_viewer", result.manifest.features.rules_viewer, result.diagnostics, ok);
            parse_feature_bool(*feat, "chat", result.manifest.features.chat, result.diagnostics, ok);
            parse_feature_bool(*feat, "slash_commands", result.manifest.features.slash_commands, result.diagnostics,
                               ok);
            parse_feature_bool(*feat, "radar", result.manifest.features.radar, result.diagnostics, ok);
            parse_feature_bool(*feat, "roster", result.manifest.features.roster, result.diagnostics, ok);
            parse_feature_bool(*feat, "controller_keyboard", result.manifest.features.controller_keyboard,
                               result.diagnostics, ok);
            parse_feature_bool(*feat, "theme_settings", result.manifest.features.theme_settings, result.diagnostics,
                               ok);
        }
    }

    result.ok = ok;
    return result;
}

ManifestLoadResult load_overlay_manifest_file(const std::string& path) {
    std::string text;
    std::string err;
    if (!detail::read_text_file_bounded(path, kMaxManifestFileBytes, text, err)) {
        ManifestLoadResult res;
        res.ok = false;
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", err);
        return res;
    }
    return parse_overlay_manifest_json(text);
}

} // namespace psynet_ui
