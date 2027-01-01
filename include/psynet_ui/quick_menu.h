#pragma once

// Reusable in-game Quick Menu controller (F2 / L3+R3) with game-supplied tabs,
// ready-made core rows, host-row separation, empty-tab hiding, steady panel sizing,
// stable ID-based selection, non-holdable consequence confirmations, Player List
// and Player Actions, and integrated 4-tab Read the Rules + Rules Pop-Up.

#include "psynet_ui/accessibility.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/rules_viewer.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

enum class QuickMenuView : std::uint8_t {
    Tabs = 0,
    Players,
    PlayerActions,
    RulesViewer,
    RecentMessages,
};

struct QuickMenuOptions {
    bool include_players_row = true;
    bool include_rules_row = true;
    bool include_invite_rows = true;
    bool include_chat_row = true;
    bool include_theme_settings_row = true;
    bool include_ui_settings_row = true;
    bool include_rules_popup_toggle = true;
    bool include_leave_row = true;
    bool include_host_show_rules_row = true;
    bool include_recent_messages_row = false;
    bool separate_host_rows = true;
    bool show_offline_status = true;
    ConfirmMode confirm_mode = ConfirmMode::PressTwice;
    float confirm_hold_sec = kDefaultConfirmHoldSec;
    float steady_width = 660.0f;
    std::string title_override;
    std::string room_tab_id = "room";
    std::string invite_tab_id = "invite";
    std::string settings_tab_id = "settings";
    std::string host_tab_id = "host";

    static QuickMenuOptions single_player();
};

struct QuickMenuStepResult {
    bool menu_open = false;
    QuickMenuView view = QuickMenuView::Tabs;
    bool action_dispatched = false;
    ActionStatus action_status;
    bool confirm_armed = false;
    float confirm_hold_progress = 0.0f;
    bool hide_input_from_game = false;
};

class QuickMenuController {
public:
    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_announcer(AccessibilityAnnouncer* announcer) noexcept { announcer_ = announcer; }
    AccessibilityAnnouncer* announcer() const noexcept { return announcer_; }

    void set_options(const QuickMenuOptions& options) { options_ = options; }
    const QuickMenuOptions& options() const noexcept { return options_; }

    void set_gamepad_style(GamepadStyle style) { device_tracker_.set_gamepad_style(style); }
    GamepadStyle gamepad_style() const { return device_tracker_.gamepad_style(); }
    InputDevice device() const { return device_tracker_.device(); }

    bool open() const noexcept { return menu_open_; }
    void set_open(bool open);
    void open_players();
    void open_rules_viewer();
    void open_recent_messages();
    void set_recent_messages(const std::vector<HudToast>& messages);

    QuickMenuView view() const noexcept { return view_; }
    const std::string& selected_tab_id() const noexcept { return selected_tab_id_; }
    const std::string& selected_row_id() const noexcept { return selected_row_id_; }
    const std::string& selected_player_id() const noexcept { return selected_player_id_; }
    const std::string& rules_tab_id() const noexcept { return rules_tab_id_; }
    const std::string& rules_row_id() const noexcept { return rules_row_id_; }
    const std::string& notice_text() const noexcept { return notice_text_; }
    bool confirm_armed() const noexcept { return !armed_confirm_key_.empty(); }
    float confirm_hold_progress() const noexcept;
    const std::string& armed_confirm_key() const noexcept { return armed_confirm_key_; }

    RulesPopupController& rules_popup() noexcept { return rules_popup_; }
    const RulesPopupController& rules_popup() const noexcept { return rules_popup_; }

    // Resolves game tabs + ready-made core rows, separates host rows, filters services, and hides empty tabs.
    std::vector<MenuTab> resolve_tabs(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                                      const InputBindings& bindings = InputBindings::default_bindings()) const;

    // Reconciles selection against live session/host/player/round changes without jumping to another action.
    void sync_state(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                    const InputBindings& bindings = InputBindings::default_bindings());

    // Feeds a raw InputFrame through HintDeviceTracker and InputProcessor, ticks the rules pop-up, and updates state.
    QuickMenuStepResult handle_input(const InputFrame& frame, const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                     const RulesSnapshot* rules = nullptr,
                                     const InputBindings& bindings = InputBindings::default_bindings(),
                                     const RepeatConfig& repeat = {});

    // Feeds pre-processed actions and explicit held-button state for confirmation release gating.
    QuickMenuStepResult handle_processed_input(const ProcessedInput& input, bool activate_button_held, float dt_sec,
                                               const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                               const RulesSnapshot* rules = nullptr,
                                               const InputBindings& bindings = InputBindings::default_bindings(),
                                               bool ready_to_show_popup = true, bool any_other_menu_open = false);

    // Builds an OverlayFrameState containing either the steady Quick Menu or the non-interactive Rules Pop-Up.
    OverlayFrameState build_frame(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules, int screen_w,
                                  int screen_h, int ui_scale_percent = 100, float time_sec = 0.0f,
                                  const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    const StringCatalog& effective_strings() const;
    bool is_player_muted(const SessionSnapshot& session, const std::string& player_id) const;
    std::vector<MenuRow> build_player_rows(const SessionSnapshot& session) const;
    std::vector<MenuRow> build_player_action_rows(const SessionSnapshot& session,
                                                  const PlayerEntry& target) const;
    std::vector<MenuRow> build_recent_message_rows() const;
    const PlayerEntry* find_player(const SessionSnapshot& session, const std::string& player_id) const;
    void clear_confirm() noexcept;
    void clear_feedback() noexcept;
    std::string format_confirm_message(const MenuRow& row, const SessionSnapshot& session,
                                       const PlayerEntry* target, const InputBindings& bindings) const;
    ActionStatus dispatch_row_action(const MenuRow& row, OverlayActionKind kind, const std::string& target_id,
                                     bool confirmed, IOverlayHost& host, const SessionSnapshot& session,
                                     const PlayerEntry* target_player);
    void apply_action_feedback(OverlayActionKind kind, const ActionStatus& status, const std::string& target_id,
                               const PlayerEntry* target_player);
    void apply_service_rules(MenuRow& row, const HostServices& services, bool& out_hide) const;
    void sync_tabs_selection(const std::vector<MenuTab>& tabs, bool host_changed);
    void sync_players_selection(const SessionSnapshot& session);
    void sync_player_actions_selection(const SessionSnapshot& session, bool host_changed);
    void sync_rules_selection(const std::vector<RulesTabView>& rtabs);
    void switch_tab(int delta, const std::vector<MenuTab>& tabs);
    void switch_rules_tab(int delta, const std::vector<RulesTabView>& rtabs);
    void move_row(int delta, const std::vector<MenuRow>& rows, std::string& sel_id, bool& cleared_flag);
    std::string format_hint(const char* str_key, const InputBindings& bindings) const;
    void populate_steady_metrics(QuickMenuOverlayState& qm, const std::vector<std::vector<MenuRow>>& all_pages) const;
    void emit_announcements(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                            const InputBindings& bindings);

    const StringCatalog* strings_ = nullptr;
    AccessibilityAnnouncer* announcer_ = nullptr;
    QuickMenuOptions options_;
    HintDeviceTracker device_tracker_;
    InputProcessor input_processor_;
    RulesPopupController rules_popup_;

    bool menu_open_ = false;
    QuickMenuView view_ = QuickMenuView::Tabs;

    bool have_host_state_ = false;
    bool last_is_host_ = false;
    std::vector<std::string> last_muted_ids_;
    std::map<std::string, bool> mute_overrides_;

    std::string selected_tab_id_;
    std::string selected_row_id_;
    bool tab_row_cleared_ = false;

    std::string selected_player_id_;
    bool player_row_cleared_ = false;

    std::string active_player_id_;
    std::string selected_action_id_;
    bool action_row_cleared_ = false;

    std::string rules_tab_id_;
    std::string rules_row_id_;
    bool rules_row_cleared_ = false;

    std::vector<HudToast> recent_messages_;
    int recent_selected_index_ = 0;

    std::string armed_confirm_key_;
    std::string armed_confirm_banner_;
    bool confirm_needs_release_ = false;
    bool confirm_hold_active_ = false;
    float confirm_hold_elapsed_ = 0.0f;

    std::string last_announced_focus_;
    std::string last_announced_confirm_;
    std::string last_announced_notice_;

    struct PendingActionInfo {
        OverlayActionKind kind = OverlayActionKind::CustomGameAction;
        std::string target_id;
        std::string target_name;
    };

    std::string notice_text_;
    std::string action_banner_;
    std::map<std::uint64_t, PendingActionInfo> pending_actions_;
    std::uint64_t next_request_id_ = 1u;
};

} // namespace psynet_ui
