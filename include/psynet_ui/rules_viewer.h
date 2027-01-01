#pragma once

// Four-tab Read the Rules viewer backed by hosting-options.json plus a compact
// non-interactive Rules Pop-Up state machine.

#include "psynet_ui/host_interface.h"
#include "psynet_ui/hosting_options.h"
#include "psynet_ui/mode_hud_types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

struct ExtraRuleEntry {
    std::string id;
    std::string label;
    std::string value_text;
    std::string normal_text;
    std::string description;
    MenuRowTone tone = MenuRowTone::None;
    bool changed = false;
};

struct RulesSnapshot {
    const HostingOptions* hosting_options = nullptr;
    std::string active_mode_id;
    std::string mode_display_name;
    std::string platform;
    std::string environment;
    std::map<std::string, HostingValue> current_values;
    std::map<std::string, HostingValue> normal_values;
    std::vector<std::string> how_to_play_lines;
    std::vector<ExtraRuleEntry> extra_match_rules;
    std::vector<std::string> host_only_rule_keys;
    bool connected = true;
    bool round_active = false;
    bool popup_enabled = true;
    bool relaxed_mode = false;
    std::int64_t host_show_counter = 0;
};

struct RulesTabView {
    std::string id;
    std::string title;
    std::string about;
    std::vector<MenuRow> rows;
};

// Resolves a hosting-options.json key through StringCatalog, keeping the key verbatim when absent.
std::string resolve_hosting_key(const std::string& key, const StringCatalog& strings);

// Formats a HostingValue using rule choice keys, localized toggles, and locale-invariant numbers.
std::string format_hosting_rule_value(const HostingRule& rule, const HostingValue& value,
                                      const StringCatalog& strings);

// Builds the 4 player-facing Read the Rules tabs: how_to_play, changed, this_mode, and everyone.
std::vector<RulesTabView> build_rules_tabs(const RulesSnapshot& snapshot, const StringCatalog& strings);

// Counts rules whose live value differs from their normal/default value.
std::size_t count_changed_rules(const RulesSnapshot& snapshot);

// Builds a deterministic signature covering the active mode and currently changed rules.
std::string compute_changed_rules_signature(const RulesSnapshot& snapshot, const StringCatalog& strings);

// Builds compact rows for the non-interactive Rules Pop-Up card.
std::vector<MenuRow> build_rules_popup_rows(const RulesSnapshot& snapshot, const StringCatalog& strings,
                                            std::size_t max_how_rows = 6u, std::size_t max_changed_rows = 4u);

class RulesPopupController {
public:
    static constexpr float kShowSec = 15.0f;
    static constexpr float kSettleSec = 1.5f;

    void set_enabled(bool enabled);
    bool enabled() const noexcept { return local_enabled_; }

    void dismiss() noexcept;
    void reset() noexcept;

    bool visible() const noexcept { return visible_; }
    float remaining_sec() const noexcept { return remaining_sec_; }

    void tick(const RulesSnapshot& snapshot, bool ready_to_show, bool any_menu_open, float dt_sec,
              const StringCatalog* strings = nullptr);

    RulesPopupOverlayState build_overlay_state(const RulesSnapshot& snapshot, const StringCatalog* strings = nullptr,
                                               const std::string& footer_hint = {}) const;

private:
    bool local_enabled_ = true;
    bool initialized_ = false;
    bool visible_ = false;
    bool pending_show_ = false;
    bool pending_force_ = false;
    float settle_sec_ = 0.0f;
    float remaining_sec_ = 0.0f;
    bool prev_round_active_ = false;
    std::string last_mode_id_;
    std::string last_shown_sig_;
    std::int64_t last_host_show_counter_ = 0;
};

} // namespace psynet_ui
