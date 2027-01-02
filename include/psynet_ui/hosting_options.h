#pragma once

// Reader and validator for Psylaunch's shared hosting-options.json (schemaVersion 1).
// Uses the same modes, worlds, rules, defaults, limits, and platform filters as the launcher.

#include "psynet_ui/host_interface.h"
#include "psynet_ui/manifest.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

inline constexpr int kHostingOptionsSchemaVersion = 1;
inline constexpr std::size_t kMaxHostingOptionsFileBytes = 256u * 1024u;
inline constexpr int kMaxHostingOptionsJsonDepth = 16;

struct HostingValue {
    enum class Kind : std::uint8_t {
        Bool = 0,
        Number = 1,
        String = 2,
    };

    Kind kind = Kind::Bool;
    bool bool_val = false;
    double number_val = 0.0;
    std::string string_val;

    static HostingValue make_bool(bool v) {
        HostingValue out;
        out.kind = Kind::Bool;
        out.bool_val = v;
        return out;
    }

    static HostingValue make_number(double v) {
        HostingValue out;
        out.kind = Kind::Number;
        out.number_val = v;
        return out;
    }

    static HostingValue make_string(std::string v) {
        HostingValue out;
        out.kind = Kind::String;
        out.string_val = std::move(v);
        return out;
    }

    bool operator==(const HostingValue& o) const;
    bool operator!=(const HostingValue& o) const { return !(*this == o); }
};

struct HostingWorldVisibilityRule {
    std::string rule;
    HostingValue equals;
};

struct HostingGroup {
    std::string id;
    std::string title_key;
};

struct HostingMode {
    std::string id;
    std::string name_key;
    std::string help_key;
    bool picks_world = false;
    bool has_world_visible_when = false;
    HostingWorldVisibilityRule world_visible_when;
};

struct HostingWorld {
    std::string id;
    std::string name_key;
    std::string group_key;
};

enum class HostingRuleType : std::uint8_t {
    Toggle = 0,
    Choice = 1,
    Number = 2,
    Text = 3,
};

struct HostingRuleChoice {
    HostingValue value;
    std::string label_key;
    std::vector<std::string> platforms;
    std::vector<std::string> environments;
    std::string platform_reason;
};

struct HostingRule {
    std::string key;
    std::string label_key;
    std::string help_key;
    std::string group_key;
    HostingRuleType type = HostingRuleType::Toggle;
    HostingValue default_value;
    bool has_min = false;
    double min_value = 0.0;
    bool has_max = false;
    double max_value = 0.0;
    bool has_step = false;
    double step_value = 1.0;
    bool whole = false;
    std::vector<HostingRuleChoice> choices;
    std::vector<std::string> modes;
    std::map<std::string, HostingValue> mode_defaults;
    std::vector<std::string> platforms;
    std::vector<std::string> environments;
    std::string platform_reason;
};

struct HostingOptions {
    int schema_version = kHostingOptionsSchemaVersion;
    std::vector<HostingGroup> groups;
    std::vector<HostingMode> modes;
    std::vector<HostingWorld> worlds;
    std::vector<HostingRule> rules;
};

struct HostingOptionsLoadResult {
    HostingOptions options;
    std::vector<ConfigDiagnostic> diagnostics;
    bool ok = false;
};

HostingOptionsLoadResult parse_hosting_options_json(const std::string& json);
HostingOptionsLoadResult load_hosting_options_file(const std::string& path);

bool is_world_visible(const HostingMode& mode, const std::map<std::string, HostingValue>& rule_values);

std::vector<const HostingRule*> rules_for_mode(const HostingOptions& opts, const std::string& mode_id,
                                               const std::string& platform = "",
                                               const std::string& environment = "");

std::vector<const HostingRuleChoice*> choices_for_rule(const HostingRule& rule, const std::string& platform = "",
                                                       const std::string& environment = "");

std::map<std::string, HostingValue> default_rule_values(const HostingOptions& opts, const std::string& mode_id);

bool validate_rule_value(const HostingRule& rule, const HostingValue& value, std::string& error);

CatalogSnapshot to_catalog_snapshot(const HostingOptions& opts, const std::string& active_mode_id,
                                    const std::map<std::string, HostingValue>& values,
                                    const std::map<std::string, std::string>& strings = {});

} // namespace psynet_ui
