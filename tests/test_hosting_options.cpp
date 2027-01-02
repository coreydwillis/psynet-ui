#include "check.h"

#include "psynet_ui/hosting_options.h"

#include <map>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

bool has_rule(const std::vector<const HostingRule*>& rules, const std::string& key) {
    for (const HostingRule* r : rules) {
        if (r->key == key) return true;
    }
    return false;
}

bool has_error_key(const HostingOptionsLoadResult& res, const std::string& key) {
    for (const ConfigDiagnostic& d : res.diagnostics) {
        if (d.severity == DiagnosticSeverity::Error && d.key.find(key) != std::string::npos) return true;
    }
    return false;
}

} // namespace

static void test_pinned_psylaunch_examples() {
    const std::string root = PSYNET_UI_SOURCE_DIR;

    const HostingOptionsLoadResult demo =
        load_hosting_options_file(root + "/examples/hosting/demo-game.hosting-options.json");
    CHECK(demo.ok);
    CHECK(demo.diagnostics.empty());
    CHECK(demo.options.modes.size() == 2u);
    CHECK(demo.options.worlds.size() == 2u);
    CHECK(demo.options.rules.size() == 3u);

    // Mode filtering: coop gets friendly_fire + weather_mode, NOT round_seconds.
    const auto coop_rules = rules_for_mode(demo.options, "coop");
    CHECK(coop_rules.size() == 2u);
    CHECK(has_rule(coop_rules, "friendly_fire"));
    CHECK(has_rule(coop_rules, "weather_mode"));
    CHECK(!has_rule(coop_rules, "round_seconds"));

    // time_trial gets round_seconds + weather_mode, NOT friendly_fire.
    const auto tt_rules = rules_for_mode(demo.options, "time_trial");
    CHECK(tt_rules.size() == 2u);
    CHECK(has_rule(tt_rules, "round_seconds"));
    CHECK(has_rule(tt_rules, "weather_mode"));
    CHECK(!has_rule(tt_rules, "friendly_fire"));

    // Platform filtering on weather_mode choices.
    const HostingRule* weather = nullptr;
    for (const HostingRule& r : demo.options.rules) {
        if (r.key == "weather_mode") weather = &r;
    }
    CHECK(weather != nullptr);
    if (weather) {
        CHECK(choices_for_rule(*weather, "windows").size() == 2u);
        CHECK(choices_for_rule(*weather, "linux").size() == 2u);
        CHECK(choices_for_rule(*weather, "macos").size() == 1u);
    }

    // Defaults and CatalogSnapshot translation.
    const auto defaults = default_rule_values(demo.options, "time_trial");
    CHECK(defaults.size() == 2u);
    CHECK(defaults.count("friendly_fire") == 0u);
    CHECK(defaults.at("round_seconds") == HostingValue::make_number(180.0));

    const std::map<std::string, std::string> strings = {
        {"hosting.mode.coop.name", "Co-op Patrol"},
        {"hosting.mode.time_trial.name", "Time Trial"},
        {"hosting.rule.round_seconds", "Round Length"},
        {"hosting.rule.round_180", "3:00"},
    };
    const CatalogSnapshot snap = to_catalog_snapshot(demo.options, "time_trial", defaults, strings);
    CHECK(snap.modes.size() == 2u);
    CHECK(snap.modes[0].name == "Co-op Patrol");
    CHECK(snap.rules.size() == 2u);
    CHECK(snap.rules[0].label == "Round Length");
    CHECK(snap.rules[0].value_text == "3:00");

    // Second pinned Psylaunch fixture.
    const HostingOptionsLoadResult stress =
        load_hosting_options_file(root + "/examples/hosting/stress-strings.hosting-options.json");
    CHECK(stress.ok);
    CHECK(stress.options.modes.size() == 1u);
    CHECK(stress.options.worlds.size() == 1u);
    CHECK(stress.options.rules.size() == 1u);
}

static void test_rule_value_validation() {
    HostingRule num_rule;
    num_rule.key = "gravity";
    num_rule.type = HostingRuleType::Number;
    num_rule.has_min = true;
    num_rule.min_value = 50.0;
    num_rule.has_max = true;
    num_rule.max_value = 150.0;
    num_rule.has_step = true;
    num_rule.step_value = 25.0;
    num_rule.whole = true;

    std::string err;
    CHECK(validate_rule_value(num_rule, HostingValue::make_number(100.0), err));
    CHECK(!validate_rule_value(num_rule, HostingValue::make_number(40.0), err));
    CHECK(!validate_rule_value(num_rule, HostingValue::make_number(200.0), err));
    CHECK(!validate_rule_value(num_rule, HostingValue::make_number(100.5), err));
    CHECK(!validate_rule_value(num_rule, HostingValue::make_number(110.0), err));
    CHECK(!validate_rule_value(num_rule, HostingValue::make_bool(true), err));

    HostingRule choice_rule;
    choice_rule.key = "weather";
    choice_rule.type = HostingRuleType::Choice;
    choice_rule.choices.push_back(HostingRuleChoice{HostingValue::make_string("clear"), "opt.clear", {}, {}, ""});
    choice_rule.choices.push_back(HostingRuleChoice{HostingValue::make_string("rain"), "opt.rain", {}, {}, ""});
    CHECK(validate_rule_value(choice_rule, HostingValue::make_string("rain"), err));
    CHECK(!validate_rule_value(choice_rule, HostingValue::make_string("snow"), err));
}

static void test_validation_errors_and_limits() {
    // Unknown mode reference and missing platformReason.
    const std::string bad_refs = R"({
        "schemaVersion": 1,
        "modes": [{"id": "coop", "nameKey": "m.coop"}],
        "worlds": [],
        "rules": [{
            "key": "opt",
            "labelKey": "r.opt",
            "type": "toggle",
            "default": false,
            "modes": ["missing_mode"],
            "platforms": ["linux"]
        }]
    })";
    const HostingOptionsLoadResult r1 = parse_hosting_options_json(bad_refs);
    CHECK(!r1.ok);
    CHECK(has_error_key(r1, "rules[0].modes[0]"));
    CHECK(has_error_key(r1, "rules[0].platformReason"));

    // Wrong type and newer major version.
    const std::string bad_type = R"({
        "schemaVersion": 1,
        "modes": [{"id": "coop", "nameKey": "m.coop"}],
        "worlds": [],
        "rules": [{
            "key": "count",
            "labelKey": "r.count",
            "type": "number",
            "default": "not_a_number"
        }]
    })";
    const HostingOptionsLoadResult r2 = parse_hosting_options_json(bad_type);
    CHECK(!r2.ok);
    CHECK(has_error_key(r2, "rules[0].default"));

    const HostingOptionsLoadResult newer =
        parse_hosting_options_json(R"({"schemaVersion":2,"modes":[{"id":"a","nameKey":"m.a"}],"worlds":[],"rules":[]})");
    CHECK(!newer.ok);
    CHECK(has_error_key(newer, "schemaVersion"));

    std::string oversized = "{\"schemaVersion\":1,\"pad\":\"";
    oversized.append(kMaxHostingOptionsFileBytes + 16u, 'x');
    oversized += "\"}";
    CHECK(!parse_hosting_options_json(oversized).ok);
    CHECK(!parse_hosting_options_json("{\"schemaVersion\":1").ok);
}

static void test_v010_contract_rules() {
    // Forbidden rule keys must be rejected by the runtime parser as well as the schema.
    const char* forbidden_keys[] = {"password", "room_passcode", "secret_key", "auth_token"};
    for (const char* fk : forbidden_keys) {
        const std::string json = std::string(R"({
            "schemaVersion": 1,
            "modes": [{"id": "coop", "nameKey": "m.coop"}],
            "worlds": [],
            "rules": [{"key": ")") +
                                 fk + R"(", "labelKey": "r.x", "type": "text", "default": ""}]
        })";
        const HostingOptionsLoadResult res = parse_hosting_options_json(json);
        CHECK(!res.ok);
        CHECK(has_error_key(res, "rules[0].key"));
    }

    // worldVisibleWhen parsing and evaluation.
    const std::string wvw_json = R"({
        "schemaVersion": 1,
        "modes": [
            {
                "id": "coop",
                "nameKey": "m.coop",
                "picksWorld": true,
                "worldVisibleWhen": {"rule": "start_mode", "equals": "custom"}
            },
            {
                "id": "arena",
                "nameKey": "m.arena",
                "picksWorld": false,
                "worldVisibleWhen": {"rule": "start_mode", "equals": "custom"}
            }
        ],
        "worlds": [{"id": "w1", "nameKey": "w.one"}],
        "rules": [
            {
                "key": "start_mode",
                "labelKey": "r.start",
                "type": "choice",
                "default": "lobby",
                "choices": [
                    {"value": "lobby", "labelKey": "c.lobby"},
                    {"value": "custom", "labelKey": "c.custom"}
                ],
                "modeDefaults": {"arena": "custom", "*": "lobby"}
            },
            {
                "key": "score_limit",
                "labelKey": "r.score",
                "type": "number",
                "default": 10,
                "min": 5,
                "max": 50,
                "modeDefaults": {"arena": 25}
            }
        ]
    })";
    const HostingOptionsLoadResult ok_res = parse_hosting_options_json(wvw_json);
    CHECK(ok_res.ok);
    CHECK(ok_res.diagnostics.empty());
    CHECK(ok_res.options.modes[0].has_world_visible_when);
    CHECK(ok_res.options.modes[0].world_visible_when.rule == "start_mode");
    CHECK(ok_res.options.modes[0].world_visible_when.equals == HostingValue::make_string("custom"));

    std::map<std::string, HostingValue> vals;
    CHECK(!is_world_visible(ok_res.options.modes[0], vals));
    vals["start_mode"] = HostingValue::make_string("lobby");
    CHECK(!is_world_visible(ok_res.options.modes[0], vals));
    vals["start_mode"] = HostingValue::make_string("custom");
    CHECK(is_world_visible(ok_res.options.modes[0], vals));
    CHECK(!is_world_visible(ok_res.options.modes[1], vals));

    // modeDefaults precedence: exact mode > "*" > default.
    const auto coop_defs = default_rule_values(ok_res.options, "coop");
    CHECK(coop_defs.at("start_mode") == HostingValue::make_string("lobby"));
    CHECK(coop_defs.at("score_limit") == HostingValue::make_number(10.0));
    const auto arena_defs = default_rule_values(ok_res.options, "arena");
    CHECK(arena_defs.at("start_mode") == HostingValue::make_string("custom"));
    CHECK(arena_defs.at("score_limit") == HostingValue::make_number(25.0));

    // Invalid worldVisibleWhen and invalid modeDefaults value.
    const std::string bad_v010 = R"({
        "schemaVersion": 1,
        "modes": [{
            "id": "coop",
            "nameKey": "m.coop",
            "picksWorld": true,
            "worldVisibleWhen": {"rule": "BAD KEY"}
        }],
        "worlds": [],
        "rules": [{
            "key": "score_limit",
            "labelKey": "r.score",
            "type": "number",
            "default": 10,
            "min": 5,
            "max": 50,
            "modeDefaults": {"coop": 999}
        }]
    })";
    const HostingOptionsLoadResult bad_res = parse_hosting_options_json(bad_v010);
    CHECK(!bad_res.ok);
    CHECK(has_error_key(bad_res, "modes[0].worldVisibleWhen.rule"));
    CHECK(has_error_key(bad_res, "modes[0].worldVisibleWhen.equals"));
    CHECK(has_error_key(bad_res, "rules[0].modeDefaults.coop"));
}

int main() {
    test_pinned_psylaunch_examples();
    test_rule_value_validation();
    test_validation_errors_and_limits();
    test_v010_contract_rules();
    return failures == 0 ? 0 : 1;
}
