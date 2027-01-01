#include "psynet_ui/host_interface.h"

#include "psynet_ui/strings.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

std::string join_status(const StringCatalog& tr, const std::string& left, const std::string& right) {
    return tr.format(str_id::kStatusJoin, {{"left", left}, {"right", right}});
}

std::string build_default_status_line(const SessionSnapshot& session, const StringCatalog& tr) {
    std::string line = status_state_text(to_status_state(session.connection), tr);
    if (session.connection == ConnectionState::Failed) {
        if (!session.failure_code.empty()) {
            return tr.format(str_id::kStatusFailure,
                             {{"status", line}, {"reason", tr.server_error_text(session.failure_code)}});
        }
        if (!session.failure_reason.empty()) {
            return tr.format(str_id::kStatusFailure, {{"status", line}, {"reason", session.failure_reason}});
        }
    }
    if (!session.room_code.empty()) {
        line = join_status(tr, line, tr.format(str_id::kStatusRoom, {{"code", session.room_code}}));
    }
    if (session.max_players > 0) {
        line = join_status(
            tr, line,
            tr.format(str_id::kStatusPlayersCapacity,
                      {{"players", std::to_string(session.players.size())},
                       {"max", std::to_string(session.max_players)}}));
    } else if (!session.players.empty()) {
        line = join_status(
            tr, line,
            tr.format_plural(str_id::kStatusPlayers, static_cast<std::int64_t>(session.players.size())));
    }
    if (session.relay_ping_ms >= 0) {
        line = join_status(tr, line, tr.format(str_id::kStatusPing, {{"ms", std::to_string(session.relay_ping_ms)}}));
    }
    return line;
}

std::string format_player_row(const PlayerEntry& player, const StringCatalog& tr) {
    std::string line = player.name.empty() ? player.id : player.name;
    if (player.is_host) line += " " + tr.get(str_id::kRosterTagHost);
    if (player.ready) line += " " + tr.get(str_id::kRosterTagReady);
    if (!player.alive) line += " " + tr.get(str_id::kRosterTagDown);
    if (!player.role.empty()) line = join_status(tr, line, player.role);
    if (!player.location.empty()) line = join_status(tr, line, player.location);
    if (player.score != 0) {
        line = join_status(tr, line, tr.format_plural(str_id::kRosterScore, player.score));
    }
    if (player.ping_ms >= 0) {
        line = join_status(tr, line, tr.format(str_id::kRosterPing, {{"ms", std::to_string(player.ping_ms)}}));
    }
    return line;
}

std::string format_status_banner(const ActionStatus& st, const StringCatalog& tr) {
    std::string detail;
    if (!st.error_code.empty()) {
        detail = tr.server_error_text(st.error_code);
    } else if (!st.message.empty()) {
        detail = st.message;
    } else if (st.state == ActionResultState::Denied) {
        detail = tr.get(str_id::kActionDeniedDefault);
    } else {
        detail = st.action_id;
    }
    if (st.state == ActionResultState::Pending) {
        return tr.format(str_id::kActionStatusPending, {{"detail", detail}});
    }
    if (st.state == ActionResultState::Failed) {
        return tr.format(str_id::kActionStatusFailed, {{"detail", detail}});
    }
    if (st.state == ActionResultState::Denied) {
        return tr.format(str_id::kActionStatusDenied, {{"detail", detail}});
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

std::string ascii_lower_copy(const std::string& in) {
    std::string out = in;
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return out;
}

} // namespace

std::string RoomEntry::stable_key() const {
    if (is_local) {
        return "local:" + ascii_lower_copy(direct_address) + "|" + ascii_lower_copy(code) + "|" +
               ascii_lower_copy(name);
    }
    return "online:" + ascii_lower_copy(code) + "@" + ascii_lower_copy(server_address);
}

bool HostServices::has_service(const std::string& service_name) const {
    if (service_name.empty()) return true;
    if (service_name == "clipboard") return has_clipboard();
    if (service_name == "clipboard_read") return has_clipboard_read();
    if (service_name == "settings") return has_settings();
    if (service_name == "open_link") return has_open_link();
    if (service_name == "log") return has_log();
    return false;
}

std::string HostServices::missing_service_reason(const std::string& service_name,
                                                 const StringCatalog* strings) const {
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    if (service_name == "clipboard") return tr.get(str_id::kServiceMissingClipboard);
    if (service_name == "clipboard_read") return tr.get(str_id::kServiceMissingClipboardRead);
    if (service_name == "settings") return tr.get(str_id::kServiceMissingSettings);
    if (service_name == "open_link") return tr.get(str_id::kServiceMissingOpenLink);
    if (service_name == "log") return tr.get(str_id::kServiceMissingLog);
    return tr.format(str_id::kServiceMissingGeneric, {{"service", service_name}});
}

InputCaptureRequest compute_input_capture(const OverlayFrameState& frame) {
    InputCaptureRequest req;
    if (frame.game_menu_open) return req;
    const bool has_menu = frame.quick_menu.open && (!frame.quick_menu.rows.empty() || !frame.quick_menu.items.empty());
    const bool has_wheel = (frame.quick_menu.emote_wheel.open && !frame.quick_menu.emote_wheel.labels.empty()) ||
                           (frame.radial_wheel.open && !frame.radial_wheel.items.empty());
    const bool has_theme_preview = frame.theme_preview.visible;
    req.text_input = frame.chat_overlay.open || (has_theme_preview && frame.theme_preview.text_input_active);
    req.keyboard = frame.chat_overlay.open || has_menu || has_wheel || has_theme_preview;
    req.mouse = frame.chat_overlay.open || has_menu || has_wheel || has_theme_preview;
    req.controller = has_menu || has_wheel || has_theme_preview;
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

const StringCatalog& OverlayHostBridge::effective_strings() const {
    return strings_ ? *strings_ : default_english_catalog();
}

std::vector<MenuTab> OverlayHostBridge::visible_tabs(const OverlayHostSnapshot& snapshot) const {
    const StringCatalog& tr = effective_strings();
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
                    row.disabled_reason = snapshot.services.missing_service_reason(row.required_service, &tr);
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
    const StringCatalog& tr = effective_strings();
    MenuTab tab;
    switch (panel) {
    case OverlayPanelKind::Modes:
        tab.id = "modes";
        tab.label = tr.get(str_id::kMenuPanelModes);
        for (const ModeEntry& mode : snapshot.catalog.modes) {
            MenuRow row;
            row.id = mode.id;
            row.label = mode.name;
            row.description = mode.description;
            row.value_text = tr.format(str_id::kMenuModePlayersRange,
                                       {{"min", std::to_string(mode.min_players)},
                                        {"max", std::to_string(mode.max_players)}});
            row.tone = MenuRowTone::Neutral;
            row.action_id = "mode.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Worlds:
        tab.id = "worlds";
        tab.label = tr.get(str_id::kMenuPanelWorlds);
        for (const WorldEntry& world : snapshot.catalog.worlds) {
            MenuRow row;
            row.id = world.id;
            row.label = world.name;
            row.group = world.group;
            row.disabled = !world.available;
            if (!world.available) row.disabled_reason = tr.get(str_id::kMenuWorldUnavailable);
            row.action_id = "world.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Characters:
        tab.id = "characters";
        tab.label = tr.get(str_id::kMenuPanelCharacters);
        for (const CharacterEntry& ch : snapshot.catalog.characters) {
            MenuRow row;
            row.id = ch.id;
            row.label = ch.name;
            row.group = ch.group;
            row.value_text = ch.active ? tr.get(str_id::kMenuCharacterActive) : std::string{};
            row.tone = ch.active ? MenuRowTone::Active : MenuRowTone::None;
            row.action_id = "character.pick";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::SaveSlots:
        tab.id = "save_slots";
        tab.label = tr.get(str_id::kMenuPanelSaveSlots);
        for (const SaveSlotEntry& slot : snapshot.catalog.save_slots) {
            MenuRow row;
            row.id = slot.id;
            row.label = slot.label;
            row.description = slot.summary;
            row.value_text = tr.get(slot.empty ? str_id::kMenuSaveSlotEmpty : str_id::kMenuSaveSlotReady);
            row.tone = slot.empty ? MenuRowTone::Neutral : MenuRowTone::Positive;
            row.action_id = "save.select";
            tab.rows.push_back(std::move(row));
        }
        break;
    case OverlayPanelKind::Rules:
        tab.id = "rules";
        tab.label = tr.get(str_id::kMenuPanelRules);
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
                row.disabled_reason = tr.get(str_id::kMenuRuleHostOnly);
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
    const StringCatalog& tr = effective_strings();
    if (!menu_open()) {
        return ActionStatus{0u, "", ActionResultState::Idle, tr.get(str_id::kActionErrorMenuClosed), {}};
    }
    const std::vector<MenuTab> tabs = current_tabs(snapshot);
    if (tabs.empty()) {
        return ActionStatus{0u, "", ActionResultState::Idle, tr.get(str_id::kActionErrorNoTabs), {}};
    }
    const int tab_i = std::clamp(active_tab_index_, 0, static_cast<int>(tabs.size()) - 1);
    const MenuTab& tab = tabs[static_cast<std::size_t>(tab_i)];
    if (tab.rows.empty()) {
        return ActionStatus{0u, "", ActionResultState::Idle, tr.get(str_id::kActionErrorNoRows), {}};
    }
    const int row_i = std::clamp(selected_row_index_, 0, static_cast<int>(tab.rows.size()) - 1);
    const MenuRow& row = tab.rows[static_cast<std::size_t>(row_i)];
    if (row.disabled) {
        ActionStatus denied;
        denied.action_id = row.action_id;
        denied.state = ActionResultState::Denied;
        denied.message = row.disabled_reason.empty() ? tr.get(str_id::kActionErrorUnavailable) : row.disabled_reason;
        record_status(denied);
        return denied;
    }
    if (row.needs_confirm && armed_confirm_row_id_ != row.id) {
        armed_confirm_row_id_ = row.id;
        return ActionStatus{0u, row.action_id, ActionResultState::Idle,
                            tr.format(str_id::kMenuConfirmPrompt, {{"item", row.label}}), {}};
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
    if (status.state != ActionResultState::Idle || !status.message.empty() || !status.error_code.empty()) {
        latest_status_ = status;
    }
}

OverlayFrameState OverlayHostBridge::build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                                 int ui_scale_percent, float time_sec) const {
    const StringCatalog& tr = effective_strings();
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent;
    frame.time_sec = time_sec;
    frame.modal_open_sec = 1.0f;
    frame.fps = snapshot.hud.fps;
    frame.status_state = to_status_state(snapshot.session.connection);
    frame.status_line = snapshot.hud.status_text.empty() ? build_default_status_line(snapshot.session, tr)
                                                        : snapshot.hud.status_text;
    frame.toasts = snapshot.hud.toasts;
    frame.mode_panel = snapshot.hud.mode_panel;
    frame.chat_overlay = snapshot.hud.chat;
    frame.safe_zones = snapshot.hud.safe_zones;

    if (roster_open_ && !snapshot.session.players.empty()) {
        const std::string title =
            snapshot.hud.roster_title.empty()
                ? tr.format_plural(str_id::kRosterTitle, static_cast<std::int64_t>(snapshot.session.players.size()))
                : snapshot.hud.roster_title;
        frame.roster_lines.push_back(title);
        for (std::size_t i = 0; i < snapshot.session.players.size(); ++i) {
            const PlayerEntry& p = snapshot.session.players[i];
            if (p.is_local) frame.local_roster_index = static_cast<int>(i) + 1;
            frame.roster_lines.push_back(format_player_row(p, tr));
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
            frame.quick_menu.title = active.label.empty() ? tr.get(str_id::kMenuTitleDefault) : active.label;
            for (const MenuTab& t : tabs) {
                frame.quick_menu.tabs.push_back(t.label);
            }
            frame.quick_menu.tab_index = tab_i;
            frame.quick_menu.rows = active.rows;
            const int row_i = active.rows.empty()
                                  ? 0
                                  : std::clamp(selected_row_index_, 0, static_cast<int>(active.rows.size()) - 1);
            frame.quick_menu.selected_index = row_i;

            const std::string status_banner = format_status_banner(display_status, tr);
            if (!active.rows.empty() && active.rows[static_cast<std::size_t>(row_i)].confirming) {
                frame.quick_menu.subtitle =
                    tr.format(str_id::kMenuConfirmBanner,
                              {{"item", active.rows[static_cast<std::size_t>(row_i)].label}});
            } else if (!status_banner.empty()) {
                frame.quick_menu.subtitle = status_banner;
            } else if (!active.rows.empty()) {
                const MenuRow& sel = active.rows[static_cast<std::size_t>(row_i)];
                if (sel.disabled && !sel.disabled_reason.empty()) {
                    frame.quick_menu.subtitle =
                        tr.format(str_id::kMenuUnavailableBanner, {{"reason", sel.disabled_reason}});
                } else if (!sel.description.empty()) {
                    frame.quick_menu.subtitle = sel.description;
                } else if (!snapshot.session.room_code.empty()) {
                    frame.quick_menu.subtitle =
                        tr.format(str_id::kMenuRoomSubtitle, {{"code", snapshot.session.room_code}});
                }
            }
            frame.quick_menu.footer_hint =
                tr.get(is_catalog_panel(active_panel_) ? str_id::kMenuFooterCatalog : str_id::kMenuFooterTabbed);
        }
    }

    return frame;
}

} // namespace psynet_ui
