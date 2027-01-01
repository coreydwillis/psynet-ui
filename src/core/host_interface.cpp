#include "psynet_ui/host_interface.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

std::string build_default_status_line(const SessionSnapshot& session) {
    std::string line = status_state_label(to_status_state(session.connection));
    if (session.connection == ConnectionState::Failed && !session.failure_reason.empty()) {
        line += " | " + session.failure_reason;
        return line;
    }
    if (!session.room_code.empty()) {
        line += " | ROOM: " + session.room_code;
    }
    if (session.max_players > 0) {
        line += " | " + std::to_string(session.players.size()) + "/" + std::to_string(session.max_players);
    } else if (!session.players.empty()) {
        line += " | " + std::to_string(session.players.size()) + " PLAYERS";
    }
    if (session.relay_ping_ms >= 0) {
        line += " | " + std::to_string(session.relay_ping_ms) + "ms";
    }
    return line;
}

std::string format_player_row(const PlayerEntry& player) {
    std::string line = player.name.empty() ? player.id : player.name;
    if (player.is_host) line += " [HOST]";
    if (player.ready) line += " [READY]";
    if (!player.alive) line += " [DOWN]";
    if (!player.role.empty()) line += " | " + player.role;
    if (!player.location.empty()) line += " | " + player.location;
    if (player.score != 0) line += " | " + std::to_string(player.score) + " pts";
    if (player.ping_ms >= 0) line += " | " + std::to_string(player.ping_ms) + "ms";
    return line;
}

std::string format_status_banner(const ActionStatus& st) {
    if (st.state == ActionResultState::Pending) {
        return "[PENDING] " + (st.message.empty() ? st.action_id : st.message);
    }
    if (st.state == ActionResultState::Failed) {
        return "[FAILED] " + (st.message.empty() ? st.action_id : st.message);
    }
    if (st.state == ActionResultState::Denied) {
        return "[DENIED] " + (st.message.empty() ? "Action denied by host." : st.message);
    }
    return {};
}

OverlayActionKind default_action_kind_for_panel(OverlayPanelKind panel) {
    switch (panel) {
    case OverlayPanelKind::Modes: return OverlayActionKind::SelectMode;
    case OverlayPanelKind::Worlds: return OverlayActionKind::SelectWorld;
    case OverlayPanelKind::Characters: return OverlayActionKind::PickCharacter;
    case OverlayPanelKind::SaveSlots: return OverlayActionKind::SelectSaveSlot;
    case OverlayPanelKind::Rules: return OverlayActionKind::ChangeRule;
    case OverlayPanelKind::QuickMenu:
    case OverlayPanelKind::None:
    default: return OverlayActionKind::CustomGameAction;
    }
}

bool is_catalog_panel(OverlayPanelKind panel) {
    return panel == OverlayPanelKind::Modes || panel == OverlayPanelKind::Worlds ||
           panel == OverlayPanelKind::Characters || panel == OverlayPanelKind::SaveSlots ||
           panel == OverlayPanelKind::Rules;
}

} // namespace

bool HostServices::has_service(const std::string& service_name) const {
    if (service_name.empty()) return true;
    if (service_name == "clipboard") return has_clipboard();
    if (service_name == "clipboard_read") return has_clipboard_read();
    if (service_name == "settings") return has_settings();
    if (service_name == "open_link") return has_open_link();
    if (service_name == "log") return has_log();
    return false;
}

std::string HostServices::missing_service_reason(const std::string& service_name) const {
    if (service_name == "clipboard") return "Clipboard service is unavailable.";
    if (service_name == "clipboard_read") return "Clipboard read service is unavailable.";
    if (service_name == "settings") return "Settings storage service is unavailable.";
    if (service_name == "open_link") return "Link opening service is unavailable.";
    if (service_name == "log") return "Logging service is unavailable.";
    return "Required service '" + service_name + "' is unavailable.";
}

InputCaptureRequest compute_input_capture(const OverlayFrameState& frame) {
    InputCaptureRequest req;
    const bool has_menu = frame.quick_menu.open && (!frame.quick_menu.rows.empty() || !frame.quick_menu.items.empty());
    const bool has_wheel = frame.quick_menu.emote_wheel.open && !frame.quick_menu.emote_wheel.labels.empty();
    req.text_input = frame.chat_overlay.open;
    req.keyboard = frame.chat_overlay.open || has_menu || has_wheel;
    req.mouse = frame.chat_overlay.open || has_menu || has_wheel;
    req.controller = has_menu || has_wheel;
    return req;
}

void OverlayHostBridge::clear_stale_status() {
    if (latest_status_.state != ActionResultState::Pending) {
        latest_status_ = ActionStatus{};
    }
}

void OverlayHostBridge::set_active_panel(OverlayPanelKind panel) {
    if (active_panel_ == panel) return;
    active_panel_ = panel;
    active_tab_index_ = 0;
    selected_row_index_ = 0;
    armed_confirm_row_id_.clear();
    clear_stale_status();
}

void OverlayHostBridge::set_menu_open(bool open) {
    set_active_panel(open ? OverlayPanelKind::QuickMenu : OverlayPanelKind::None);
}

void OverlayHostBridge::select_tab(int index, const OverlayHostSnapshot& snapshot) {
    const std::vector<MenuTab> tabs = current_tabs(snapshot);
    if (tabs.empty()) {
        active_tab_index_ = 0;
        selected_row_index_ = 0;
        armed_confirm_row_id_.clear();
        clear_stale_status();
        return;
    }
    const int clamped = std::clamp(index, 0, static_cast<int>(tabs.size()) - 1);
    if (clamped != active_tab_index_) {
        active_tab_index_ = clamped;
        selected_row_index_ = 0;
        armed_confirm_row_id_.clear();
        clear_stale_status();
    }
}

void OverlayHostBridge::move_selection(int delta, const OverlayHostSnapshot& snapshot) {
    const std::vector<MenuTab> tabs = current_tabs(snapshot);
    if (tabs.empty()) {
        selected_row_index_ = 0;
        armed_confirm_row_id_.clear();
        clear_stale_status();
        return;
    }
    const int tab_i = std::clamp(active_tab_index_, 0, static_cast<int>(tabs.size()) - 1);
    const std::size_t count = tabs[static_cast<std::size_t>(tab_i)].rows.size();
    if (count == 0u) {
        selected_row_index_ = 0;
        armed_confirm_row_id_.clear();
        clear_stale_status();
        return;
    }
    const int n = static_cast<int>(count);
    int next = (selected_row_index_ + delta) % n;
    if (next < 0) next += n;
    if (next != selected_row_index_) {
        selected_row_index_ = next;
        armed_confirm_row_id_.clear();
        clear_stale_status();
    }
}

std::vector<MenuTab> OverlayHostBridge::visible_tabs(const OverlayHostSnapshot& snapshot) const {
    std::vector<MenuTab> out;
    for (const MenuTab& tab : snapshot.tabs) {
        if (tab.host_only && !snapshot.session.is_host) continue;
        MenuTab filtered;
        filtered.id = tab.id;
        filtered.label = tab.label;
        filtered.host_only = tab.host_only;
        for (MenuRow row : tab.rows) {
            if (row.host_only && !snapshot.session.is_host) continue;
            if (!row.required_service.empty() && !snapshot.services.has_service(row.required_service)) {
                if (row.hide_if_service_missing) continue;
                row.disabled = true;
                if (row.disabled_reason.empty()) {
                    row.disabled_reason = snapshot.services.missing_service_reason(row.required_service);
                }
            }
            if (!armed_confirm_row_id_.empty() && row.id == armed_confirm_row_id_) {
                row.confirming = true;
            }
            filtered.rows.push_back(std::move(row));
        }
        if (!filtered.rows.empty()) {
            out.push_back(std::move(filtered));
        }
    }
    return out;
}

MenuTab OverlayHostBridge::build_catalog_tab(OverlayPanelKind panel, const OverlayHostSnapshot& snapshot) const {
    MenuTab tab;
    switch (panel) {
    case OverlayPanelKind::Modes:
        tab.id = "modes";
        tab.label = "MODES";
        for (const ModeEntry& mode : snapshot.catalog.modes) {
            MenuRow row;
            row.id = mode.id;
            row.label = mode.name;
            row.description = mode.description;
            row.value_text = std::to_string(mode.min_players) + "-" + std::to_string(mode.max_players) + "P";
            row.tone = MenuRowTone::Neutral;
            row.action_id = "mode.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Worlds:
        tab.id = "worlds";
        tab.label = "WORLDS";
        for (const WorldEntry& world : snapshot.catalog.worlds) {
            MenuRow row;
            row.id = world.id;
            row.label = world.name;
            row.group = world.group;
            row.disabled = !world.available;
            if (!world.available) row.disabled_reason = "World is not available.";
            row.action_id = "world.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Characters:
        tab.id = "characters";
        tab.label = "CHARACTERS";
        for (const CharacterEntry& ch : snapshot.catalog.characters) {
            MenuRow row;
            row.id = ch.id;
            row.label = ch.name;
            row.group = ch.group;
            row.value_text = ch.active ? "ACTIVE" : "";
            row.tone = ch.active ? MenuRowTone::Active : MenuRowTone::None;
            row.action_id = "character.pick";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::SaveSlots:
        tab.id = "save_slots";
        tab.label = "SAVE SLOTS";
        for (const SaveSlotEntry& slot : snapshot.catalog.save_slots) {
            MenuRow row;
            row.id = slot.id;
            row.label = slot.label;
            row.description = slot.summary;
            row.value_text = slot.empty ? "EMPTY" : "READY";
            row.tone = slot.empty ? MenuRowTone::Neutral : MenuRowTone::Positive;
            row.action_id = "save.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Rules:
        tab.id = "rules";
        tab.label = "RULES";
        for (const RuleEntry& rule : snapshot.catalog.rules) {
            MenuRow row;
            row.id = rule.id;
            row.label = rule.label;
            row.description = rule.description;
            row.value_text = rule.value_text;
            row.tone = rule.tone;
            row.host_only = rule.host_only;
            row.risky = rule.risky;
            row.action_id = "rule.change";
            // Keep rules readable for clients while gating edits to the host.
            if (rule.host_only && !snapshot.session.is_host) {
                row.disabled = true;
                row.disabled_reason = "Only the host can change this rule.";
            }
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::QuickMenu:
    case OverlayPanelKind::None:
    default: break;
    }
    return tab;
}

std::vector<MenuTab> OverlayHostBridge::current_tabs(const OverlayHostSnapshot& snapshot) const {
    if (is_catalog_panel(active_panel_)) {
        MenuTab tab = build_catalog_tab(active_panel_, snapshot);
        if (tab.rows.empty()) return {};
        return {std::move(tab)};
    }
    return visible_tabs(snapshot);
}

ActionStatus OverlayHostBridge::activate_selected(const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                                  OverlayActionKind kind, const std::string& target_id,
                                                  const std::string& value) {
    if (!menu_open()) {
        return ActionStatus{0u, "", ActionResultState::Idle, "Menu is closed."};
    }
    const std::vector<MenuTab> tabs = current_tabs(snapshot);
    if (tabs.empty()) {
        return ActionStatus{0u, "", ActionResultState::Idle, "No menu tabs available."};
    }
    const int tab_i = std::clamp(active_tab_index_, 0, static_cast<int>(tabs.size()) - 1);
    const MenuTab& tab = tabs[static_cast<std::size_t>(tab_i)];
    if (tab.rows.empty()) {
        return ActionStatus{0u, "", ActionResultState::Idle, "No rows available."};
    }
    const int row_i = std::clamp(selected_row_index_, 0, static_cast<int>(tab.rows.size()) - 1);
    const MenuRow& row = tab.rows[static_cast<std::size_t>(row_i)];
    if (row.disabled) {
        ActionStatus denied;
        denied.action_id = row.action_id;
        denied.state = ActionResultState::Denied;
        denied.message = row.disabled_reason.empty() ? "Action is unavailable." : row.disabled_reason;
        record_status(denied);
        return denied;
    }
    if (row.needs_confirm && armed_confirm_row_id_ != row.id) {
        armed_confirm_row_id_ = row.id;
        return ActionStatus{0u, row.action_id, ActionResultState::Idle,
                            "Press again to confirm: " + row.label};
    }

    const bool was_confirmed = row.needs_confirm && armed_confirm_row_id_ == row.id;
    armed_confirm_row_id_.clear();

    OverlayAction action;
    if (kind == OverlayActionKind::CustomGameAction && is_catalog_panel(active_panel_)) {
        action.kind = default_action_kind_for_panel(active_panel_);
    } else {
        action.kind = kind;
    }
    action.action_id = row.action_id.empty() ? row.id : row.action_id;
    action.arg = row.action_arg;
    action.target_id = (target_id.empty() && is_catalog_panel(active_panel_)) ? row.id : target_id;
    action.value = value;
    action.confirmed = was_confirmed;
    return dispatch_action(std::move(action), host);
}

ActionStatus OverlayHostBridge::dispatch_action(OverlayAction action, IOverlayHost& host) {
    if (action.request_id == 0u) {
        action.request_id = next_request_id_++;
    }
    ActionStatus result = host.dispatch(action);
    if (result.request_id == 0u) result.request_id = action.request_id;
    if (result.action_id.empty()) result.action_id = action.action_id;
    record_status(result);
    return result;
}

void OverlayHostBridge::apply_action_updates(const std::vector<ActionStatus>& updates) {
    for (const ActionStatus& st : updates) {
        record_status(st);
    }
}

ActionStatus OverlayHostBridge::status_for(std::uint64_t request_id) const {
    const auto it = statuses_.find(request_id);
    if (it != statuses_.end()) return it->second;
    return ActionStatus{};
}

void OverlayHostBridge::record_status(const ActionStatus& status) {
    if (status.request_id != 0u) {
        statuses_[status.request_id] = status;
    }
    if (status.state != ActionResultState::Idle || !status.message.empty()) {
        latest_status_ = status;
    }
}

OverlayFrameState OverlayHostBridge::build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                                 int ui_scale_percent, float time_sec) const {
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent;
    frame.time_sec = time_sec;
    frame.modal_open_sec = 1.0f;
    frame.fps = snapshot.hud.fps;
    frame.status_state = to_status_state(snapshot.session.connection);
    frame.status_line =
        snapshot.hud.status_text.empty() ? build_default_status_line(snapshot.session) : snapshot.hud.status_text;
    frame.toasts = snapshot.hud.toasts;
    frame.mode_panel = snapshot.hud.mode_panel;
    frame.chat_overlay = snapshot.hud.chat;
    frame.safe_zones = snapshot.hud.safe_zones;

    if (roster_open_ && !snapshot.session.players.empty()) {
        const std::string title = snapshot.hud.roster_title.empty()
                                      ? ("ROSTER (" + std::to_string(snapshot.session.players.size()) + ")")
                                      : snapshot.hud.roster_title;
        frame.roster_lines.push_back(title);
        for (std::size_t i = 0; i < snapshot.session.players.size(); ++i) {
            const PlayerEntry& p = snapshot.session.players[i];
            if (p.is_local) frame.local_roster_index = static_cast<int>(i) + 1;
            frame.roster_lines.push_back(format_player_row(p));
        }
    }

    ActionStatus display_status = latest_status_;
    if (!snapshot.action_updates.empty()) {
        display_status = snapshot.action_updates.back();
    }

    if (menu_open()) {
        const std::vector<MenuTab> tabs = current_tabs(snapshot);
        if (!tabs.empty()) {
            const int tab_i = std::clamp(active_tab_index_, 0, static_cast<int>(tabs.size()) - 1);
            const MenuTab& active = tabs[static_cast<std::size_t>(tab_i)];
            frame.quick_menu.open = true;
            frame.quick_menu.steady = true;
            frame.quick_menu.show_row_numbers = true;
            frame.quick_menu.title = active.label.empty() ? "QUICK MENU" : active.label;
            for (const MenuTab& t : tabs) {
                frame.quick_menu.tabs.push_back(t.label);
            }
            frame.quick_menu.tab_index = tab_i;
            frame.quick_menu.rows = active.rows;
            const int row_i = active.rows.empty()
                                  ? 0
                                  : std::clamp(selected_row_index_, 0, static_cast<int>(active.rows.size()) - 1);
            frame.quick_menu.selected_index = row_i;

            const std::string status_banner = format_status_banner(display_status);
            if (!active.rows.empty() && active.rows[static_cast<std::size_t>(row_i)].confirming) {
                frame.quick_menu.subtitle =
                    "[CONFIRM] Press Enter again to confirm: " + active.rows[static_cast<std::size_t>(row_i)].label;
            } else if (!status_banner.empty()) {
                frame.quick_menu.subtitle = status_banner;
            } else if (!active.rows.empty()) {
                const MenuRow& sel = active.rows[static_cast<std::size_t>(row_i)];
                if (sel.disabled && !sel.disabled_reason.empty()) {
                    frame.quick_menu.subtitle = "[UNAVAILABLE] " + sel.disabled_reason;
                } else if (!sel.description.empty()) {
                    frame.quick_menu.subtitle = sel.description;
                } else if (!snapshot.session.room_code.empty()) {
                    frame.quick_menu.subtitle = "Room " + snapshot.session.room_code;
                }
            }
            frame.quick_menu.footer_hint =
                is_catalog_panel(active_panel_) ? "UP/DOWN SELECT | ENTER PICK | ESC CLOSE"
                                                : "UP/DOWN SELECT | L/R TAB | ENTER PICK | ESC CLOSE";
        }
    }

    return frame;
}

} // namespace psynet_ui
