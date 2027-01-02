#include "psynet_ui/hosting_options.h"

#include "json_file_util.h"
#include "json_mini.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

bool is_valid_platform(const std::string& p) { return p == "windows" || p == "macos" || p == "linux"; }

bool is_valid_environment(const std::string& e) { return e == "native" || e == "flatpak" || e == "steam_deck"; }

bool is_forbidden_rule_key(const std::string& key) {
    static constexpr const char* kForbidden[] = {"password", "passcode", "secret", "token"};
    for (const char* term : kForbidden) {
        if (key.find(term) != std::string::npos) return true;
    }
    return false;
}

bool parse_string_list_enum(const detail::JsonValue& arr, const std::string& key, std::size_t min_items,
                            std::size_t max_items, bool (*validator)(const std::string&),
                            std::vector<std::string>& out, std::vector<ConfigDiagnostic>& diags) {
    if (arr.kind != detail::JsonValue::Kind::Array) {
        detail::push_diag(diags, DiagnosticSeverity::Error, key, "expected array of strings");
        return false;
    }
    if (arr.array.size() < min_items || (max_items > 0u && arr.array.size() > max_items)) {
        detail::push_diag(diags, DiagnosticSeverity::Error, key, "array length out of allowed range");
        return false;
    }
    std::set<std::string> seen;
    bool ok = true;
    for (std::size_t i = 0; i < arr.array.size(); ++i) {
        const std::string elem_key = key + "[" + std::to_string(i) + "]";
        if (arr.array[i].kind != detail::JsonValue::Kind::String) {
            detail::push_diag(diags, DiagnosticSeverity::Error, elem_key, "expected string");
            ok = false;
            continue;
        }
        const std::string& s = arr.array[i].text;
        if (!validator(s)) {
            detail::push_diag(diags, DiagnosticSeverity::Error, elem_key, "unsupported value '" + s + "'");
            ok = false;
            continue;
        }
        if (!seen.insert(s).second) {
            detail::push_diag(diags, DiagnosticSeverity::Error, elem_key, "duplicate value '" + s + "'");
            ok = false;
            continue;
        }
        out.push_back(s);
    }
    return ok;
}

bool parse_rule_type(const std::string& s, HostingRuleType& out) {
    if (s == "toggle") {
        out = HostingRuleType::Toggle;
        return true;
    }
    if (s == "choice") {
        out = HostingRuleType::Choice;
        return true;
    }
    if (s == "number") {
        out = HostingRuleType::Number;
        return true;
    }
    if (s == "text") {
        out = HostingRuleType::Text;
        return true;
    }
    return false;
}

bool parse_hosting_value(const detail::JsonValue& val, bool allow_bool, HostingValue& out) {
    if (allow_bool && val.kind == detail::JsonValue::Kind::Bool) {
        out = HostingValue::make_bool(val.boolean);
        return true;
    }
    double num = 0.0;
    if (detail::extract_number(val, num)) {
        out = HostingValue::make_number(num);
        return true;
    }
    if (val.kind == detail::JsonValue::Kind::String) {
        out = HostingValue::make_string(val.text);
        return true;
    }
    return false;
}

bool parse_required_string_key(const detail::JsonValue& obj, const char* field, const std::string& prefix,
                               std::string& out, std::vector<ConfigDiagnostic>& diags) {
    const std::string full = prefix + "." + field;
    const detail::JsonValue* val = obj.find(field);
    if (!val) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full, "missing required stringKey");
        return false;
    }
    if (val->kind != detail::JsonValue::Kind::String || !detail::is_string_key(val->text)) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full,
                          "expected string matching ^[a-z][a-z0-9_.]*$");
        return false;
    }
    out = val->text;
    return true;
}

bool parse_optional_string_key(const detail::JsonValue& obj, const char* field, const std::string& prefix,
                               std::string& out, std::vector<ConfigDiagnostic>& diags) {
    const detail::JsonValue* val = obj.find(field);
    if (!val) return true;
    const std::string full = prefix + "." + field;
    if (val->kind != detail::JsonValue::Kind::String || !detail::is_string_key(val->text)) {
        detail::push_diag(diags, DiagnosticSeverity::Error, full,
                          "expected string matching ^[a-z][a-z0-9_.]*$");
        return false;
    }
    out = val->text;
    return true;
}

bool matches_filter(const std::vector<std::string>& allowed, const std::string& current) {
    if (current.empty() || allowed.empty()) return true;
    return std::find(allowed.begin(), allowed.end(), current) != allowed.end();
}

std::string lookup_string(const std::map<std::string, std::string>& strings, const std::string& key) {
    if (key.empty()) return {};
    const auto it = strings.find(key);
    return it != strings.end() ? it->second : key;
}

} // namespace

bool HostingValue::operator==(const HostingValue& o) const {
    if (kind != o.kind) return false;
    switch (kind) {
    case Kind::Bool: return bool_val == o.bool_val;
    case Kind::Number: return std::fabs(number_val - o.number_val) <= 1e-9;
    case Kind::String: return string_val == o.string_val;
    }
    return false;
}

HostingOptionsLoadResult parse_hosting_options_json(const std::string& json) {
    HostingOptionsLoadResult result;
    result.ok = false;

    if (json.size() > kMaxHostingOptionsFileBytes) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$",
                          "hosting options file exceeds maximum size of " +
                              std::to_string(kMaxHostingOptionsFileBytes) + " bytes");
        return result;
    }

    detail::JsonValue root;
    std::string parse_err;
    detail::JsonParser parser(json, kMaxHostingOptionsJsonDepth);
    if (!parser.parse(root, parse_err)) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$", "invalid JSON: " + parse_err);
        return result;
    }
    if (root.kind != detail::JsonValue::Kind::Object) {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "$", "expected top-level JSON object");
        return result;
    }

    if (!detail::validate_schema_version_1(root, kHostingOptionsSchemaVersion, result.diagnostics)) {
        return result;
    }
    result.options.schema_version = kHostingOptionsSchemaVersion;

    bool ok = true;
    static constexpr const char* kTopKeys[] = {"schemaVersion", "sessionFields", "groups", "modes", "worlds", "rules"};
    detail::warn_unknown_object_keys(root, kTopKeys, sizeof(kTopKeys) / sizeof(kTopKeys[0]), "", result.diagnostics);

    // groups (optional)
    if (const detail::JsonValue* groups = root.find("groups")) {
        if (groups->kind != detail::JsonValue::Kind::Array) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "groups", "expected array");
            ok = false;
        } else {
            static constexpr const char* kGroupKeys[] = {"id", "titleKey"};
            for (std::size_t i = 0; i < groups->array.size(); ++i) {
                const std::string pfx = "groups[" + std::to_string(i) + "]";
                const detail::JsonValue& item = groups->array[i];
                if (item.kind != detail::JsonValue::Kind::Object) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx, "expected object");
                    ok = false;
                    continue;
                }
                detail::warn_unknown_object_keys(item, kGroupKeys, sizeof(kGroupKeys) / sizeof(kGroupKeys[0]), pfx,
                                                 result.diagnostics);
                HostingGroup g;
                bool gok = true;
                if (const detail::JsonValue* id = item.find("id")) {
                    if (id->kind != detail::JsonValue::Kind::String || !detail::is_lower_slug_id(id->text, 1u, 64u)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                          "expected lowercase slug id");
                        gok = false;
                    } else {
                        g.id = id->text;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                      "missing required string");
                    gok = false;
                }
                gok = parse_required_string_key(item, "titleKey", pfx, g.title_key, result.diagnostics) && gok;
                if (gok) {
                    result.options.groups.push_back(std::move(g));
                } else {
                    ok = false;
                }
            }
        }
    }

    // modes (required, non-empty)
    std::set<std::string> mode_ids;
    if (const detail::JsonValue* modes = root.find("modes")) {
        if (modes->kind != detail::JsonValue::Kind::Array || modes->array.empty()) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "modes",
                              "expected non-empty array");
            ok = false;
        } else {
            static constexpr const char* kModeKeys[] = {"id", "nameKey", "helpKey", "picksWorld", "worldVisibleWhen"};
            for (std::size_t i = 0; i < modes->array.size(); ++i) {
                const std::string pfx = "modes[" + std::to_string(i) + "]";
                const detail::JsonValue& item = modes->array[i];
                if (item.kind != detail::JsonValue::Kind::Object) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx, "expected object");
                    ok = false;
                    continue;
                }
                detail::warn_unknown_object_keys(item, kModeKeys, sizeof(kModeKeys) / sizeof(kModeKeys[0]), pfx,
                                                 result.diagnostics);
                HostingMode m;
                bool mok = true;
                if (const detail::JsonValue* id = item.find("id")) {
                    if (id->kind != detail::JsonValue::Kind::String || !detail::is_alpha_slug_id(id->text, 1u, 24u)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                          "expected 1-24 chars matching ^[A-Za-z0-9_-]{1,24}$");
                        mok = false;
                    } else if (!mode_ids.insert(id->text).second) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                          "duplicate mode id '" + id->text + "'");
                        mok = false;
                    } else {
                        m.id = id->text;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                      "missing required string");
                    mok = false;
                }
                mok = parse_required_string_key(item, "nameKey", pfx, m.name_key, result.diagnostics) && mok;
                mok = parse_optional_string_key(item, "helpKey", pfx, m.help_key, result.diagnostics) && mok;
                if (const detail::JsonValue* pw = item.find("picksWorld")) {
                    if (pw->kind != detail::JsonValue::Kind::Bool) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".picksWorld",
                                          "expected boolean");
                        mok = false;
                    } else {
                        m.picks_world = pw->boolean;
                    }
                }
                if (const detail::JsonValue* wvw = item.find("worldVisibleWhen")) {
                    const std::string wpfx = pfx + ".worldVisibleWhen";
                    if (wvw->kind != detail::JsonValue::Kind::Object) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, wpfx, "expected object");
                        mok = false;
                    } else {
                        static constexpr const char* kWorldVisKeys[] = {"rule", "equals"};
                        detail::warn_unknown_object_keys(*wvw, kWorldVisKeys,
                                                         sizeof(kWorldVisKeys) / sizeof(kWorldVisKeys[0]), wpfx,
                                                         result.diagnostics);
                        bool wok = true;
                        if (const detail::JsonValue* rkey = wvw->find("rule")) {
                            if (rkey->kind != detail::JsonValue::Kind::String ||
                                !detail::is_lower_snake_key(rkey->text)) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, wpfx + ".rule",
                                                  "expected key matching ^[a-z][a-z0-9_]*$");
                                wok = false;
                            } else {
                                m.world_visible_when.rule = rkey->text;
                            }
                        } else {
                            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, wpfx + ".rule",
                                              "missing required string");
                            wok = false;
                        }
                        if (const detail::JsonValue* eq = wvw->find("equals")) {
                            if (!parse_hosting_value(*eq, true, m.world_visible_when.equals)) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, wpfx + ".equals",
                                                  "expected boolean, number, or string");
                                wok = false;
                            }
                        } else {
                            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, wpfx + ".equals",
                                              "missing required value");
                            wok = false;
                        }
                        if (wok) {
                            m.has_world_visible_when = true;
                        } else {
                            mok = false;
                        }
                    }
                }
                if (mok) {
                    result.options.modes.push_back(std::move(m));
                } else {
                    ok = false;
                }
            }
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "modes", "missing required array");
        ok = false;
    }

    // worlds (required array, may be empty)
    if (const detail::JsonValue* worlds = root.find("worlds")) {
        if (worlds->kind != detail::JsonValue::Kind::Array) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "worlds", "expected array");
            ok = false;
        } else {
            static constexpr const char* kWorldKeys[] = {"id", "nameKey", "groupKey"};
            for (std::size_t i = 0; i < worlds->array.size(); ++i) {
                const std::string pfx = "worlds[" + std::to_string(i) + "]";
                const detail::JsonValue& item = worlds->array[i];
                if (item.kind != detail::JsonValue::Kind::Object) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx, "expected object");
                    ok = false;
                    continue;
                }
                detail::warn_unknown_object_keys(item, kWorldKeys, sizeof(kWorldKeys) / sizeof(kWorldKeys[0]), pfx,
                                                 result.diagnostics);
                HostingWorld w;
                bool wok = true;
                if (const detail::JsonValue* id = item.find("id")) {
                    if (id->kind != detail::JsonValue::Kind::String || !detail::is_alpha_slug_id(id->text, 1u, 32u)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                          "expected 1-32 chars matching ^[A-Za-z0-9_-]{1,32}$");
                        wok = false;
                    } else {
                        w.id = id->text;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".id",
                                      "missing required string");
                    wok = false;
                }
                wok = parse_required_string_key(item, "nameKey", pfx, w.name_key, result.diagnostics) && wok;
                wok = parse_optional_string_key(item, "groupKey", pfx, w.group_key, result.diagnostics) && wok;
                if (wok) {
                    result.options.worlds.push_back(std::move(w));
                } else {
                    ok = false;
                }
            }
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "worlds", "missing required array");
        ok = false;
    }

    // rules (required array, may be empty)
    std::set<std::string> rule_keys;
    if (const detail::JsonValue* rules = root.find("rules")) {
        if (rules->kind != detail::JsonValue::Kind::Array) {
            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "rules", "expected array");
            ok = false;
        } else {
            static constexpr const char* kRuleKeys[] = {
                "key", "labelKey", "helpKey", "groupKey", "type", "default", "min", "max",
                "step", "whole", "choices", "modes", "modeDefaults", "platforms", "environments", "platformReason",
            };
            static constexpr const char* kChoiceKeys[] = {
                "value", "labelKey", "platforms", "environments", "platformReason",
            };
            for (std::size_t i = 0; i < rules->array.size(); ++i) {
                const std::string pfx = "rules[" + std::to_string(i) + "]";
                const detail::JsonValue& item = rules->array[i];
                if (item.kind != detail::JsonValue::Kind::Object) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx, "expected object");
                    ok = false;
                    continue;
                }
                detail::warn_unknown_object_keys(item, kRuleKeys, sizeof(kRuleKeys) / sizeof(kRuleKeys[0]), pfx,
                                                 result.diagnostics);

                HostingRule r;
                bool rok = true;
                if (const detail::JsonValue* rk = item.find("key")) {
                    if (rk->kind != detail::JsonValue::Kind::String || !detail::is_lower_snake_key(rk->text)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".key",
                                          "expected key matching ^[a-z][a-z0-9_]*$");
                        rok = false;
                    } else if (is_forbidden_rule_key(rk->text)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".key",
                                          "rule key must not contain password, passcode, secret, or token");
                        rok = false;
                    } else if (!rule_keys.insert(rk->text).second) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".key",
                                          "duplicate rule key '" + rk->text + "'");
                        rok = false;
                    } else {
                        r.key = rk->text;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".key",
                                      "missing required string");
                    rok = false;
                }

                rok = parse_required_string_key(item, "labelKey", pfx, r.label_key, result.diagnostics) && rok;
                rok = parse_optional_string_key(item, "helpKey", pfx, r.help_key, result.diagnostics) && rok;
                rok = parse_optional_string_key(item, "groupKey", pfx, r.group_key, result.diagnostics) && rok;

                if (const detail::JsonValue* ty = item.find("type")) {
                    if (ty->kind != detail::JsonValue::Kind::String || !parse_rule_type(ty->text, r.type)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".type",
                                          "expected 'toggle', 'choice', 'number', or 'text'");
                        rok = false;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".type",
                                      "missing required string");
                    rok = false;
                }

                bool has_default = false;
                if (const detail::JsonValue* def = item.find("default")) {
                    if (!parse_hosting_value(*def, true, r.default_value)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".default",
                                          "expected boolean, number, or string");
                        rok = false;
                    } else {
                        has_default = true;
                    }
                } else {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".default",
                                      "missing required default value");
                    rok = false;
                }

                if (const detail::JsonValue* min_v = item.find("min")) {
                    if (!detail::extract_number(*min_v, r.min_value)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".min",
                                          "expected finite number");
                        rok = false;
                    } else {
                        r.has_min = true;
                    }
                }
                if (const detail::JsonValue* max_v = item.find("max")) {
                    if (!detail::extract_number(*max_v, r.max_value)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".max",
                                          "expected finite number");
                        rok = false;
                    } else {
                        r.has_max = true;
                    }
                }
                if (r.has_min && r.has_max && r.min_value > r.max_value) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".min",
                                      "min exceeds max");
                    rok = false;
                }
                if (const detail::JsonValue* step_v = item.find("step")) {
                    if (!detail::extract_number(*step_v, r.step_value) || r.step_value <= 0.0) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".step",
                                          "expected number strictly greater than 0");
                        rok = false;
                    } else {
                        r.has_step = true;
                    }
                }
                if (const detail::JsonValue* whole_v = item.find("whole")) {
                    if (whole_v->kind != detail::JsonValue::Kind::Bool) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".whole",
                                          "expected boolean");
                        rok = false;
                    } else {
                        r.whole = whole_v->boolean;
                    }
                }

                if (const detail::JsonValue* choices = item.find("choices")) {
                    if (choices->kind != detail::JsonValue::Kind::Array || choices->array.empty()) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".choices",
                                          "expected non-empty array");
                        rok = false;
                    } else {
                        for (std::size_t ci = 0; ci < choices->array.size(); ++ci) {
                            const std::string cpfx = pfx + ".choices[" + std::to_string(ci) + "]";
                            const detail::JsonValue& cobj = choices->array[ci];
                            if (cobj.kind != detail::JsonValue::Kind::Object) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, cpfx,
                                                  "expected object");
                                rok = false;
                                continue;
                            }
                            detail::warn_unknown_object_keys(cobj, kChoiceKeys,
                                                             sizeof(kChoiceKeys) / sizeof(kChoiceKeys[0]), cpfx,
                                                             result.diagnostics);
                            HostingRuleChoice ch;
                            bool cok = true;
                            if (const detail::JsonValue* cv = cobj.find("value")) {
                                if (!parse_hosting_value(*cv, false, ch.value)) {
                                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, cpfx + ".value",
                                                      "expected number or string");
                                    cok = false;
                                }
                            } else {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, cpfx + ".value",
                                                  "missing required value");
                                cok = false;
                            }
                            cok = parse_required_string_key(cobj, "labelKey", cpfx, ch.label_key,
                                                            result.diagnostics) &&
                                  cok;
                            if (const detail::JsonValue* cp = cobj.find("platforms")) {
                                cok = parse_string_list_enum(*cp, cpfx + ".platforms", 1u, 3u, &is_valid_platform,
                                                             ch.platforms, result.diagnostics) &&
                                      cok;
                            }
                            if (const detail::JsonValue* ce = cobj.find("environments")) {
                                cok = parse_string_list_enum(*ce, cpfx + ".environments", 1u, 0u,
                                                             &is_valid_environment, ch.environments,
                                                             result.diagnostics) &&
                                      cok;
                            }
                            if (const detail::JsonValue* cr = cobj.find("platformReason")) {
                                if (cr->kind != detail::JsonValue::Kind::String || cr->text.empty()) {
                                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error,
                                                      cpfx + ".platformReason", "expected non-empty string");
                                    cok = false;
                                } else {
                                    ch.platform_reason = cr->text;
                                }
                            }
                            if (!ch.platforms.empty() && ch.platforms.size() <= 2u && ch.platform_reason.empty()) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error,
                                                  cpfx + ".platformReason",
                                                  "platformReason is required when platforms restricts OSes");
                                cok = false;
                            }
                            if (cok) {
                                r.choices.push_back(std::move(ch));
                            } else {
                                rok = false;
                            }
                        }
                    }
                }

                if (const detail::JsonValue* rmodes = item.find("modes")) {
                    if (rmodes->kind != detail::JsonValue::Kind::Array || rmodes->array.empty()) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".modes",
                                          "expected non-empty array of mode ids");
                        rok = false;
                    } else {
                        std::set<std::string> seen_rmodes;
                        for (std::size_t mi = 0; mi < rmodes->array.size(); ++mi) {
                            const std::string mpfx = pfx + ".modes[" + std::to_string(mi) + "]";
                            const detail::JsonValue& mv = rmodes->array[mi];
                            if (mv.kind != detail::JsonValue::Kind::String ||
                                !detail::is_alpha_slug_id(mv.text, 1u, 24u)) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, mpfx,
                                                  "expected valid mode id string");
                                rok = false;
                                continue;
                            }
                            if (!seen_rmodes.insert(mv.text).second) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, mpfx,
                                                  "duplicate mode reference '" + mv.text + "'");
                                rok = false;
                                continue;
                            }
                            if (mode_ids.find(mv.text) == mode_ids.end()) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, mpfx,
                                                  "references unknown mode '" + mv.text + "'");
                                rok = false;
                                continue;
                            }
                            r.modes.push_back(mv.text);
                        }
                    }
                }

                if (const detail::JsonValue* mdefs = item.find("modeDefaults")) {
                    const std::string mdpfx = pfx + ".modeDefaults";
                    if (mdefs->kind != detail::JsonValue::Kind::Object) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, mdpfx, "expected object");
                        rok = false;
                    } else {
                        for (const auto& entry : mdefs->object) {
                            HostingValue mv;
                            if (!parse_hosting_value(entry.second, true, mv)) {
                                detail::push_diag(result.diagnostics, DiagnosticSeverity::Error,
                                                  mdpfx + "." + entry.first,
                                                  "expected boolean, number, or string");
                                rok = false;
                            } else {
                                r.mode_defaults[entry.first] = std::move(mv);
                            }
                        }
                    }
                }

                if (const detail::JsonValue* rp = item.find("platforms")) {
                    rok = parse_string_list_enum(*rp, pfx + ".platforms", 1u, 3u, &is_valid_platform, r.platforms,
                                                 result.diagnostics) &&
                          rok;
                }
                if (const detail::JsonValue* re = item.find("environments")) {
                    rok = parse_string_list_enum(*re, pfx + ".environments", 1u, 0u, &is_valid_environment,
                                                 r.environments, result.diagnostics) &&
                          rok;
                }
                if (const detail::JsonValue* rr = item.find("platformReason")) {
                    if (rr->kind != detail::JsonValue::Kind::String || rr->text.empty()) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".platformReason",
                                          "expected non-empty string");
                        rok = false;
                    } else {
                        r.platform_reason = rr->text;
                    }
                }
                if (!r.platforms.empty() && r.platforms.size() <= 2u && r.platform_reason.empty()) {
                    detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".platformReason",
                                      "platformReason is required when platforms restricts OSes");
                    rok = false;
                }

                if (rok && has_default) {
                    std::string val_err;
                    if (!validate_rule_value(r, r.default_value, val_err)) {
                        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, pfx + ".default", val_err);
                        rok = false;
                    }
                    for (const auto& kv : r.mode_defaults) {
                        std::string md_err;
                        if (!validate_rule_value(r, kv.second, md_err)) {
                            detail::push_diag(result.diagnostics, DiagnosticSeverity::Error,
                                              pfx + ".modeDefaults." + kv.first, md_err);
                            rok = false;
                        }
                    }
                }

                if (rok) {
                    result.options.rules.push_back(std::move(r));
                } else {
                    ok = false;
                }
            }
        }
    } else {
        detail::push_diag(result.diagnostics, DiagnosticSeverity::Error, "rules", "missing required array");
        ok = false;
    }

    result.ok = ok;
    return result;
}

HostingOptionsLoadResult load_hosting_options_file(const std::string& path) {
    std::string text;
    std::string err;
    if (!detail::read_text_file_bounded(path, kMaxHostingOptionsFileBytes, text, err)) {
        HostingOptionsLoadResult res;
        res.ok = false;
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", err);
        return res;
    }
    return parse_hosting_options_json(text);
}

bool is_world_visible(const HostingMode& mode, const std::map<std::string, HostingValue>& rule_values) {
    if (!mode.picks_world) return false;
    if (!mode.has_world_visible_when) return true;
    const auto it = rule_values.find(mode.world_visible_when.rule);
    return it != rule_values.end() && it->second == mode.world_visible_when.equals;
}

std::vector<const HostingRule*> rules_for_mode(const HostingOptions& opts, const std::string& mode_id,
                                               const std::string& platform, const std::string& environment) {
    std::vector<const HostingRule*> out;
    for (const HostingRule& rule : opts.rules) {
        if (!rule.modes.empty() && std::find(rule.modes.begin(), rule.modes.end(), mode_id) == rule.modes.end()) {
            continue;
        }
        if (!matches_filter(rule.platforms, platform)) continue;
        if (!matches_filter(rule.environments, environment)) continue;
        out.push_back(&rule);
    }
    return out;
}

std::vector<const HostingRuleChoice*> choices_for_rule(const HostingRule& rule, const std::string& platform,
                                                       const std::string& environment) {
    std::vector<const HostingRuleChoice*> out;
    for (const HostingRuleChoice& ch : rule.choices) {
        if (!matches_filter(ch.platforms, platform)) continue;
        if (!matches_filter(ch.environments, environment)) continue;
        out.push_back(&ch);
    }
    return out;
}

std::map<std::string, HostingValue> default_rule_values(const HostingOptions& opts, const std::string& mode_id) {
    std::map<std::string, HostingValue> out;
    for (const HostingRule* rule : rules_for_mode(opts, mode_id)) {
        const auto mode_it = rule->mode_defaults.find(mode_id);
        if (mode_it != rule->mode_defaults.end()) {
            out[rule->key] = mode_it->second;
            continue;
        }
        const auto any_it = rule->mode_defaults.find("*");
        if (any_it != rule->mode_defaults.end()) {
            out[rule->key] = any_it->second;
            continue;
        }
        out[rule->key] = rule->default_value;
    }
    return out;
}

bool validate_rule_value(const HostingRule& rule, const HostingValue& value, std::string& error) {
    switch (rule.type) {
    case HostingRuleType::Toggle:
        if (value.kind != HostingValue::Kind::Bool) {
            error = "expected boolean value for toggle rule";
            return false;
        }
        return true;
    case HostingRuleType::Text:
        if (value.kind != HostingValue::Kind::String) {
            error = "expected string value for text rule";
            return false;
        }
        return true;
    case HostingRuleType::Choice: {
        if (rule.choices.empty()) {
            error = "choice rule must define at least one choice";
            return false;
        }
        if (value.kind == HostingValue::Kind::Bool) {
            error = "expected number or string value for choice rule";
            return false;
        }
        for (const HostingRuleChoice& ch : rule.choices) {
            if (ch.value == value) return true;
        }
        error = "value is not one of the allowed choices";
        return false;
    }
    case HostingRuleType::Number: {
        if (value.kind != HostingValue::Kind::Number || !std::isfinite(value.number_val)) {
            error = "expected finite number value for number rule";
            return false;
        }
        if (rule.has_min && value.number_val < rule.min_value - 1e-9) {
            error = "value is below minimum";
            return false;
        }
        if (rule.has_max && value.number_val > rule.max_value + 1e-9) {
            error = "value exceeds maximum";
            return false;
        }
        if (rule.whole && std::fabs(value.number_val - std::round(value.number_val)) > 1e-6) {
            error = "value must be a whole number";
            return false;
        }
        if (rule.has_step && rule.step_value > 0.0) {
            const double base = rule.has_min ? rule.min_value : 0.0;
            const double steps = (value.number_val - base) / rule.step_value;
            if (std::fabs(steps - std::round(steps)) > 1e-6) {
                error = "value does not align with step increment";
                return false;
            }
        }
        if (!rule.choices.empty()) {
            bool found = false;
            for (const HostingRuleChoice& ch : rule.choices) {
                if (ch.value == value) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                error = "value is not one of the allowed choices";
                return false;
            }
        }
        return true;
    }
    }
    error = "unknown rule type";
    return false;
}

CatalogSnapshot to_catalog_snapshot(const HostingOptions& opts, const std::string& active_mode_id,
                                    const std::map<std::string, HostingValue>& values,
                                    const std::map<std::string, std::string>& strings) {
    CatalogSnapshot snap;
    for (const HostingMode& m : opts.modes) {
        ModeEntry entry;
        entry.id = m.id;
        entry.name = lookup_string(strings, m.name_key);
        entry.description = lookup_string(strings, m.help_key);
        snap.modes.push_back(std::move(entry));
    }
    for (const HostingWorld& w : opts.worlds) {
        WorldEntry entry;
        entry.id = w.id;
        entry.name = lookup_string(strings, w.name_key);
        entry.group = lookup_string(strings, w.group_key);
        entry.available = true;
        snap.worlds.push_back(std::move(entry));
    }
    for (const HostingRule* rule : rules_for_mode(opts, active_mode_id)) {
        const auto it = values.find(rule->key);
        const HostingValue& v = (it != values.end()) ? it->second : rule->default_value;
        RuleEntry entry;
        entry.id = rule->key;
        entry.label = lookup_string(strings, rule->label_key);
        entry.description = lookup_string(strings, rule->help_key);
        entry.host_only = true;
        entry.risky = false;
        if (rule->type == HostingRuleType::Toggle) {
            entry.value_text = (v.kind == HostingValue::Kind::Bool && v.bool_val) ? "ON" : "OFF";
            entry.tone = (v.kind == HostingValue::Kind::Bool && v.bool_val) ? MenuRowTone::Positive
                                                                            : MenuRowTone::Negative;
        } else if (v.kind == HostingValue::Kind::Number) {
            bool matched = false;
            for (const HostingRuleChoice& ch : rule->choices) {
                if (ch.value == v) {
                    entry.value_text = lookup_string(strings, ch.label_key);
                    matched = true;
                    break;
                }
            }
            if (!matched) entry.value_text = detail::format_double_invariant(v.number_val);
            entry.tone = MenuRowTone::Neutral;
        } else if (v.kind == HostingValue::Kind::String) {
            bool matched = false;
            for (const HostingRuleChoice& ch : rule->choices) {
                if (ch.value == v) {
                    entry.value_text = lookup_string(strings, ch.label_key);
                    matched = true;
                    break;
                }
            }
            if (!matched) entry.value_text = v.string_val;
            entry.tone = MenuRowTone::Neutral;
        }
        snap.rules.push_back(std::move(entry));
    }
    return snap;
}

} // namespace psynet_ui
