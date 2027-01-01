#include "psynet_ui/rules_viewer.h"

#include "psynet_ui/font.h"
#include "psynet_ui/strings.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

std::string format_number_invariant(double value) {
    if (!std::isfinite(value)) return "0";
    if (std::fabs(value - std::round(value)) <= 1e-9 && std::fabs(value) < 9e15) {
        return std::to_string(static_cast<long long>(std::llround(value)));
    }
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::setprecision(6) << value;
    std::string s = oss.str();
    const std::size_t dot = s.find('.');
    if (dot != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    return s;
}

const HostingMode* find_mode(const HostingOptions* opts, const std::string& mode_id) {
    if (!opts) return nullptr;
    for (const HostingMode& m : opts->modes) {
        if (m.id == mode_id) return &m;
    }
    return nullptr;
}

std::string resolve_group_title(const HostingOptions* opts, const std::string& group_key,
                                const StringCatalog& strings) {
    if (group_key.empty()) return strings.get(str_id::kRulesGroupGeneral);
    if (opts) {
        for (const HostingGroup& g : opts->groups) {
            if (g.id == group_key || g.title_key == group_key) {
                return resolve_hosting_key(g.title_key, strings);
            }
        }
    }
    return resolve_hosting_key(group_key, strings);
}

std::string active_mode_name(const RulesSnapshot& snapshot, const StringCatalog& strings) {
    if (!snapshot.mode_display_name.empty()) return snapshot.mode_display_name;
    const HostingMode* mode = find_mode(snapshot.hosting_options, snapshot.active_mode_id);
    if (mode && !mode->name_key.empty()) {
        return resolve_hosting_key(mode->name_key, strings);
    }
    if (!snapshot.active_mode_id.empty()) return snapshot.active_mode_id;
    return strings.get(str_id::kRulesTabThisMode);
}

std::set<std::string> build_host_only_set(const RulesSnapshot& snapshot) {
    std::set<std::string> out;
    for (const std::string& k : snapshot.host_only_rule_keys) {
        out.insert(k);
    }
    return out;
}

HostingValue normal_value_for(const RulesSnapshot& snapshot, const HostingRule& rule,
                              const std::map<std::string, HostingValue>& defaults) {
    const auto nit = snapshot.normal_values.find(rule.key);
    if (nit != snapshot.normal_values.end()) return nit->second;
    const auto dit = defaults.find(rule.key);
    if (dit != defaults.end()) return dit->second;
    return rule.default_value;
}

HostingValue current_value_for(const RulesSnapshot& snapshot, const HostingRule& rule,
                               const HostingValue& normal_val) {
    const auto cit = snapshot.current_values.find(rule.key);
    if (cit != snapshot.current_values.end()) return cit->second;
    return normal_val;
}

MenuRowTone tone_for_rule(const HostingRule& rule, const HostingValue& val, bool changed) {
    if (rule.type == HostingRuleType::Toggle) {
        const bool on = (val.kind == HostingValue::Kind::Bool && val.bool_val);
        if (on) return MenuRowTone::Positive;
        return changed ? MenuRowTone::Negative : MenuRowTone::Neutral;
    }
    return changed ? MenuRowTone::Active : MenuRowTone::Neutral;
}

std::string changed_description(const std::string& normal_text, const std::string& help_text,
                                const StringCatalog& strings) {
    if (help_text.empty()) {
        return strings.format(str_id::kRulesDescNormal, {{"normal", normal_text}});
    }
    return strings.format(str_id::kRulesDescNormalHelp, {{"normal", normal_text}, {"help", help_text}});
}

std::vector<std::string> wrap_utf8_lines(const std::string& text, std::size_t max_chars) {
    std::vector<std::string> lines;
    if (text.empty() || max_chars == 0u) return lines;
    std::size_t pos = 0u;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') ++pos;
        if (pos >= text.size()) break;
        std::size_t cur = pos;
        std::size_t chars = 0u;
        std::size_t last_space = std::string::npos;
        while (cur < text.size() && chars < max_chars) {
            if (text[cur] == '\n') break;
            if (text[cur] == ' ') last_space = cur;
            cur = decode_utf8_next(text, cur).next;
            ++chars;
        }
        std::size_t split = cur;
        if (cur < text.size() && text[cur] != '\n' && text[cur] != ' ' && last_space != std::string::npos &&
            last_space > pos) {
            split = last_space;
        }
        std::string line = text.substr(pos, split - pos);
        while (!line.empty() && line.back() == ' ') line.pop_back();
        if (!line.empty()) lines.push_back(std::move(line));
        pos = split;
        if (pos < text.size() && text[pos] == '\n') ++pos;
    }
    return lines;
}

MenuRow make_empty_row(const char* id, const std::string& label, const std::string& group = {}) {
    MenuRow row;
    row.id = id;
    row.label = label;
    row.group = group;
    row.tone = MenuRowTone::Neutral;
    return row;
}

std::string make_rule_row_id(const std::string& prefix, const std::string& key) {
    return prefix + "." + key;
}

} // namespace

std::string resolve_hosting_key(const std::string& key, const StringCatalog& strings) {
    if (key.empty()) return {};
    if (strings.has(key)) return strings.get(key);
    return key;
}

std::string format_hosting_rule_value(const HostingRule& rule, const HostingValue& value,
                                      const StringCatalog& strings) {
    if (rule.type == HostingRuleType::Toggle) {
        const bool on = (value.kind == HostingValue::Kind::Bool && value.bool_val);
        return strings.get(on ? str_id::kRulesValueOn : str_id::kRulesValueOff);
    }
    for (const HostingRuleChoice& ch : rule.choices) {
        if (ch.value == value && !ch.label_key.empty()) {
            return resolve_hosting_key(ch.label_key, strings);
        }
    }
    if (value.kind == HostingValue::Kind::Bool) {
        return strings.get(value.bool_val ? str_id::kRulesValueOn : str_id::kRulesValueOff);
    }
    if (value.kind == HostingValue::Kind::Number) {
        return format_number_invariant(value.number_val);
    }
    if (value.string_val.empty()) {
        return strings.get(str_id::kRulesValueNone);
    }
    return value.string_val;
}

std::vector<RulesTabView> build_rules_tabs(const RulesSnapshot& snapshot, const StringCatalog& strings) {
    const std::set<std::string> hidden = build_host_only_set(snapshot);
    const std::string mode_name = active_mode_name(snapshot, strings);
    const std::string grp_how = strings.get(str_id::kRulesGroupHowToPlay);
    const std::string grp_changed = strings.get(str_id::kRulesGroupChanged);

    std::map<std::string, HostingValue> defaults;
    std::vector<const HostingRule*> visible_rules;
    if (snapshot.hosting_options) {
        defaults = default_rule_values(*snapshot.hosting_options, snapshot.active_mode_id);
        for (const HostingRule* rule :
             rules_for_mode(*snapshot.hosting_options, snapshot.active_mode_id, snapshot.platform,
                            snapshot.environment)) {
            if (!rule || hidden.count(rule->key) != 0u) continue;
            visible_rules.push_back(rule);
        }
    }

    // 1. How to Play
    RulesTabView how_tab;
    how_tab.id = "how_to_play";
    how_tab.title = strings.get(str_id::kRulesTabHowToPlay);
    how_tab.about = strings.get(str_id::kRulesAboutHowToPlay);
    std::vector<std::string> how_lines = snapshot.how_to_play_lines;
    if (how_lines.empty()) {
        const HostingMode* mode = find_mode(snapshot.hosting_options, snapshot.active_mode_id);
        if (mode && !mode->help_key.empty()) {
            how_lines.push_back(resolve_hosting_key(mode->help_key, strings));
        }
    }
    for (std::size_t i = 0u; i < how_lines.size(); ++i) {
        if (how_lines[i].empty()) continue;
        MenuRow row;
        row.id = "psynet.rules.how." + std::to_string(i);
        row.label = how_lines[i];
        row.group = grp_how;
        row.tone = MenuRowTone::None;
        how_tab.rows.push_back(std::move(row));
    }
    for (std::size_t i = 0u; i < snapshot.extra_match_rules.size(); ++i) {
        const ExtraRuleEntry& ex = snapshot.extra_match_rules[i];
        MenuRow row;
        row.id = ex.id.empty() ? ("psynet.rules.extra." + std::to_string(i)) : make_rule_row_id("psynet.rules.extra", ex.id);
        row.label = ex.label;
        row.value_text = ex.value_text;
        row.description = ex.description;
        row.group = grp_changed;
        row.tone = ex.tone;
        how_tab.rows.push_back(std::move(row));
    }
    if (how_tab.rows.empty()) {
        how_tab.rows.push_back(make_empty_row("psynet.rules.how.none", strings.get(str_id::kRulesHowToPlayNone)));
    }

    // 2. Changed, 3. This Mode, 4. Everyone
    RulesTabView changed_tab;
    changed_tab.id = "changed";
    changed_tab.title = strings.get(str_id::kRulesTabChanged);
    changed_tab.about = strings.get(str_id::kRulesAboutChanged);

    RulesTabView mode_tab;
    mode_tab.id = "this_mode";
    mode_tab.title = strings.get(str_id::kRulesTabThisMode);
    mode_tab.about = strings.format(str_id::kRulesAboutThisMode, {{"mode", mode_name}});

    RulesTabView everyone_tab;
    everyone_tab.id = "everyone";
    everyone_tab.title = strings.get(str_id::kRulesTabEveryone);
    everyone_tab.about = strings.get(str_id::kRulesAboutEveryone);

    for (const HostingRule* rule : visible_rules) {
        const HostingValue norm = normal_value_for(snapshot, *rule, defaults);
        const HostingValue cur = current_value_for(snapshot, *rule, norm);
        const bool is_changed = (cur != norm);
        const std::string label = resolve_hosting_key(rule->label_key, strings);
        const std::string help = rule->help_key.empty() ? std::string{} : resolve_hosting_key(rule->help_key, strings);
        const std::string cur_text = format_hosting_rule_value(*rule, cur, strings);
        const std::string norm_text = format_hosting_rule_value(*rule, norm, strings);
        const std::string grp = resolve_group_title(snapshot.hosting_options, rule->group_key, strings);
        const MenuRowTone tone = tone_for_rule(*rule, cur, is_changed);

        MenuRow base_row;
        base_row.id = make_rule_row_id("psynet.rules.item", rule->key);
        base_row.label = label;
        base_row.value_text = cur_text;
        base_row.description = is_changed ? changed_description(norm_text, help, strings) : help;
        base_row.group = grp;
        base_row.tone = tone;

        if (is_changed) {
            MenuRow ch_row = base_row;
            ch_row.id = make_rule_row_id("psynet.rules.changed", rule->key);
            ch_row.group = grp_changed;
            changed_tab.rows.push_back(std::move(ch_row));
        }

        if (!rule->modes.empty()) {
            mode_tab.rows.push_back(std::move(base_row));
        } else {
            everyone_tab.rows.push_back(std::move(base_row));
        }
    }

    for (std::size_t i = 0u; i < snapshot.extra_match_rules.size(); ++i) {
        const ExtraRuleEntry& ex = snapshot.extra_match_rules[i];
        if (!ex.changed) continue;
        MenuRow row;
        row.id = ex.id.empty() ? ("psynet.rules.changed.extra." + std::to_string(i))
                               : make_rule_row_id("psynet.rules.changed.extra", ex.id);
        row.label = ex.label;
        row.value_text = ex.value_text;
        row.group = grp_changed;
        row.tone = ex.tone == MenuRowTone::None ? MenuRowTone::Active : ex.tone;
        row.description = ex.normal_text.empty() ? ex.description
                                                 : changed_description(ex.normal_text, ex.description, strings);
        changed_tab.rows.push_back(std::move(row));
    }

    if (changed_tab.rows.empty()) {
        changed_tab.rows.push_back(
            make_empty_row("psynet.rules.changed.none", strings.get(str_id::kRulesChangedNone)));
    }
    if (mode_tab.rows.empty()) {
        mode_tab.rows.push_back(
            make_empty_row("psynet.rules.this_mode.none", strings.get(str_id::kRulesThisModeNone)));
    }
    if (everyone_tab.rows.empty()) {
        everyone_tab.rows.push_back(
            make_empty_row("psynet.rules.everyone.none", strings.get(str_id::kRulesEveryoneNone)));
    }

    return {std::move(how_tab), std::move(changed_tab), std::move(mode_tab), std::move(everyone_tab)};
}

std::size_t count_changed_rules(const RulesSnapshot& snapshot) {
    const std::set<std::string> hidden = build_host_only_set(snapshot);
    std::size_t count = 0u;
    if (snapshot.hosting_options) {
        const std::map<std::string, HostingValue> defaults =
            default_rule_values(*snapshot.hosting_options, snapshot.active_mode_id);
        for (const HostingRule* rule :
             rules_for_mode(*snapshot.hosting_options, snapshot.active_mode_id, snapshot.platform,
                            snapshot.environment)) {
            if (!rule || hidden.count(rule->key) != 0u) continue;
            const HostingValue norm = normal_value_for(snapshot, *rule, defaults);
            const HostingValue cur = current_value_for(snapshot, *rule, norm);
            if (cur != norm) ++count;
        }
    }
    for (const ExtraRuleEntry& ex : snapshot.extra_match_rules) {
        if (ex.changed) ++count;
    }
    return count;
}

std::string compute_changed_rules_signature(const RulesSnapshot& snapshot, const StringCatalog& strings) {
    std::string sig = snapshot.active_mode_id;
    const std::vector<RulesTabView> tabs = build_rules_tabs(snapshot, strings);
    if (tabs.size() >= 2u) {
        for (const MenuRow& row : tabs[1u].rows) {
            sig.push_back('\x1f');
            sig.append(row.id);
            sig.push_back('=');
            sig.append(row.value_text);
        }
    }
    return sig;
}

std::vector<MenuRow> build_rules_popup_rows(const RulesSnapshot& snapshot, const StringCatalog& strings,
                                            std::size_t max_how_rows, std::size_t max_changed_rows) {
    std::vector<MenuRow> out;
    const std::vector<RulesTabView> tabs = build_rules_tabs(snapshot, strings);
    const std::string grp_how = strings.get(str_id::kRulesGroupHowToPlay);
    const std::string grp_changed = strings.get(str_id::kRulesGroupChanged);

    if (!tabs.empty() && max_how_rows > 0u) {
        for (const MenuRow& row : tabs[0u].rows) {
            if (row.group != grp_how && row.id != "psynet.rules.how.none") continue;
            const std::vector<std::string> wrapped = wrap_utf8_lines(row.label, 42u);
            for (std::size_t wi = 0u; wi < wrapped.size(); ++wi) {
                if (out.size() >= max_how_rows) break;
                MenuRow part;
                part.id = row.id + "." + std::to_string(wi);
                part.label = wrapped[wi];
                part.group = grp_how;
                part.tone = MenuRowTone::None;
                out.push_back(std::move(part));
            }
            if (out.size() >= max_how_rows) break;
        }
    }

    if (tabs.size() >= 2u && max_changed_rows > 0u) {
        std::vector<MenuRow> changed;
        for (const MenuRow& row : tabs[1u].rows) {
            if (row.id == "psynet.rules.changed.none") continue;
            changed.push_back(row);
        }
        const std::size_t shown = std::min(changed.size(), max_changed_rows);
        for (std::size_t i = 0u; i < shown; ++i) {
            MenuRow r = changed[i];
            r.group = grp_changed;
            out.push_back(std::move(r));
        }
        if (changed.size() > shown) {
            MenuRow more;
            more.id = "psynet.rules.popup.more";
            more.label = strings.format(str_id::kRulesPopupMore,
                                        {{"count", std::to_string(changed.size() - shown)}});
            more.group = grp_changed;
            more.tone = MenuRowTone::Neutral;
            out.push_back(std::move(more));
        }
    }

    return out;
}

void RulesPopupController::set_enabled(bool enabled) {
    local_enabled_ = enabled;
    if (!enabled) {
        dismiss();
    }
}

void RulesPopupController::dismiss() noexcept {
    visible_ = false;
    pending_show_ = false;
    pending_force_ = false;
    remaining_sec_ = 0.0f;
}

void RulesPopupController::reset() noexcept {
    initialized_ = false;
    visible_ = false;
    pending_show_ = false;
    pending_force_ = false;
    settle_sec_ = 0.0f;
    remaining_sec_ = 0.0f;
    prev_round_active_ = false;
    last_mode_id_.clear();
    last_shown_sig_.clear();
    last_host_show_counter_ = 0;
}

void RulesPopupController::tick(const RulesSnapshot& snapshot, bool ready_to_show, bool any_menu_open, float dt_sec,
                                const StringCatalog* strings) {
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    const float dt = (std::isfinite(dt_sec) && dt_sec > 0.0f) ? dt_sec : 0.0f;

    if (!snapshot.connected) {
        reset();
        return;
    }

    const std::string sig = compute_changed_rules_signature(snapshot, tr);
    const std::size_t changed_count = count_changed_rules(snapshot);
    const bool allow_auto = snapshot.popup_enabled && !(snapshot.relaxed_mode && changed_count == 0u);

    if (!initialized_) {
        initialized_ = true;
        last_mode_id_ = snapshot.active_mode_id;
        last_host_show_counter_ = snapshot.host_show_counter;
        prev_round_active_ = snapshot.round_active;
        if (allow_auto) {
            pending_show_ = true;
            pending_force_ = false;
            settle_sec_ = 0.0f;
        }
    } else {
        if (snapshot.host_show_counter > last_host_show_counter_) {
            last_host_show_counter_ = snapshot.host_show_counter;
            pending_show_ = true;
            pending_force_ = true;
            settle_sec_ = 0.0f;
        }
        if (snapshot.active_mode_id != last_mode_id_) {
            last_mode_id_ = snapshot.active_mode_id;
            if (allow_auto) {
                pending_show_ = true;
                pending_force_ = false;
                settle_sec_ = kSettleSec;
            }
        }
        if (snapshot.round_active && !prev_round_active_) {
            if (allow_auto && sig != last_shown_sig_) {
                pending_show_ = true;
                pending_force_ = false;
                settle_sec_ = 0.0f;
            }
        }
        prev_round_active_ = snapshot.round_active;
    }

    if (!local_enabled_ || any_menu_open) {
        dismiss();
        return;
    }

    if (pending_show_) {
        if (settle_sec_ > 0.0f) {
            settle_sec_ = std::max(0.0f, settle_sec_ - dt);
        }
        if (settle_sec_ <= 0.0f && ready_to_show) {
            const bool can_show = pending_force_ || allow_auto;
            pending_show_ = false;
            pending_force_ = false;
            if (can_show) {
                visible_ = true;
                remaining_sec_ = kShowSec;
                last_shown_sig_ = sig;
                return;
            }
        }
    }

    if (visible_) {
        remaining_sec_ -= dt;
        if (remaining_sec_ <= 0.0f) {
            visible_ = false;
            remaining_sec_ = 0.0f;
        }
    }
}

RulesPopupOverlayState RulesPopupController::build_overlay_state(const RulesSnapshot& snapshot,
                                                                   const StringCatalog* strings,
                                                                   const std::string& footer_hint) const {
    RulesPopupOverlayState out;
    if (!visible_ || !local_enabled_ || !snapshot.connected) return out;
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    out.visible = true;
    out.title = tr.get(str_id::kRulesPopupTitle);
    out.subtitle = active_mode_name(snapshot, tr);
    out.rows = build_rules_popup_rows(snapshot, tr);
    out.footer_hint = footer_hint;
    if (out.rows.empty()) {
        out.visible = false;
    }
    return out;
}

} // namespace psynet_ui
