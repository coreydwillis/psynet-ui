#include "psynet_ui/quick_menu.h"

#include "psynet_ui/strings.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

// Built-in action IDs used internally for ready-made Quick Menu rows.
constexpr const char* kActOpenPlayers = "psynet.open_players";
constexpr const char* kActOpenRules = "psynet.open_rules";
constexpr const char* kActOpenChat = "psynet.open_chat";
constexpr const char* kActOpenRecentMessages = "psynet.open_recent_messages";
constexpr const char* kActLeave = "psynet.leave";
constexpr const char* kActCopyInvite = "psynet.copy_invite";
constexpr const char* kActCopyInvitePw = "psynet.copy_invite_with_password";
constexpr const char* kActThemeSettings = "psynet.theme_settings";
constexpr const char* kActUiSettings = "psynet.ui_settings";
constexpr const char* kActToggleRulesPopup = "psynet.toggle_rules_popup";
constexpr const char* kActShowRulesAll = "psynet.show_rules_all";
constexpr const char* kActPlayerMute = "psynet.player.mute";
constexpr const char* kActPlayerUnmute = "psynet.player.unmute";
constexpr const char* kActPlayerKick = "psynet.player.kick";
constexpr const char* kActPlayerBan = "psynet.player.ban";

constexpr const char* kRowPlayers = "psynet.room.players";
constexpr const char* kRowRules = "psynet.room.rules";
constexpr const char* kRowChat = "psynet.room.chat";
constexpr const char* kRowRecentMessages = "psynet.room.recent_messages";
constexpr const char* kRowLeave = "psynet.room.leave";
constexpr const char* kRowInviteCopy = "psynet.invite.copy";
constexpr const char* kRowInviteCopyPw = "psynet.invite.copy_with_password";
constexpr const char* kRowThemeSettings = "psynet.settings.theme";
constexpr const char* kRowUiSettings = "psynet.settings.ui";
constexpr const char* kRowRulesPopup = "psynet.settings.rules_popup";
constexpr const char* kRowShowRulesAll = "psynet.host.show_rules";
constexpr const char* kRowPlayersEmpty = "psynet.players.empty";

int count_section_titles(const std::vector<MenuRow>& rows) {
    int n = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        const std::string& g = rows[i].group;
        if (g.size() > 1u && (i == 0u || g != rows[i - 1u].group)) ++n;
    }
    return n;
}

int count_section_gaps(const std::vector<MenuRow>& rows) {
    int n = 0;
    for (std::size_t i = 1u; i < rows.size(); ++i) {
        const std::string& g = rows[i].group;
        if (!g.empty() && g != rows[i - 1u].group) ++n;
    }
    return n;
}

int find_tab_index(const std::vector<MenuTab>& tabs, const std::string& id) {
    for (std::size_t i = 0u; i < tabs.size(); ++i) {
        if (tabs[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int find_rules_tab_index(const std::vector<RulesTabView>& tabs, const std::string& id) {
    for (std::size_t i = 0u; i < tabs.size(); ++i) {
        if (tabs[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int find_row_index(const std::vector<MenuRow>& rows, const std::string& id) {
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

bool row_id_exists(const std::vector<MenuRow>& rows, const std::string& id) {
    return find_row_index(rows, id) >= 0;
}

MenuTab& ensure_tab(std::vector<MenuTab>& tabs, const std::string& id, const std::string& label, bool host_only) {
    const int existing = find_tab_index(tabs, id);
    if (existing >= 0) {
        if (host_only) tabs[static_cast<std::size_t>(existing)].host_only = true;
        return tabs[static_cast<std::size_t>(existing)];
    }
    MenuTab created;
    created.id = id;
    created.label = label;
    created.host_only = host_only;
    tabs.push_back(std::move(created));
    return tabs.back();
}

OverlayActionKind action_kind_for_action_id(const std::string& action_id) {
    if (action_id == kActOpenChat) return OverlayActionKind::OpenChat;
    if (action_id == kActLeave) return OverlayActionKind::LeaveSession;
    if (action_id == kActCopyInvite) return OverlayActionKind::CopyInvite;
    if (action_id == kActCopyInvitePw) return OverlayActionKind::CopyInviteWithPassword;
    if (action_id == kActThemeSettings) return OverlayActionKind::OpenThemeSettings;
    if (action_id == kActUiSettings) return OverlayActionKind::OpenUiSettings;
    if (action_id == kActToggleRulesPopup) return OverlayActionKind::ToggleRulesPopup;
    if (action_id == kActShowRulesAll) return OverlayActionKind::ShowRulesToAll;
    if (action_id == kActPlayerMute) return OverlayActionKind::MutePlayer;
    if (action_id == kActPlayerUnmute) return OverlayActionKind::UnmutePlayer;
    if (action_id == kActPlayerKick) return OverlayActionKind::KickPlayer;
    if (action_id == kActPlayerBan) return OverlayActionKind::BanPlayer;
    return OverlayActionKind::CustomGameAction;
}

std::string player_display_name(const PlayerEntry& p) {
    return p.name.empty() ? p.id : p.name;
}

std::string format_status_line(const SessionSnapshot& session, const StringCatalog& tr) {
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
        line = tr.format(str_id::kStatusJoin,
                         {{"left", line}, {"right", tr.format(str_id::kStatusRoom, {{"code", session.room_code}})}});
    }
    if (session.max_players > 0) {
        const std::string cap = tr.format(str_id::kStatusPlayersCapacity,
                                          {{"players", std::to_string(session.players.size())},
                                           {"max", std::to_string(session.max_players)}});
        line = tr.format(str_id::kStatusJoin, {{"left", line}, {"right", cap}});
    } else if (!session.players.empty()) {
        const std::string cnt =
            tr.format_plural(str_id::kStatusPlayers, static_cast<std::int64_t>(session.players.size()));
        line = tr.format(str_id::kStatusJoin, {{"left", line}, {"right", cnt}});
    }
    if (session.relay_ping_ms >= 0) {
        const std::string ping = tr.format(str_id::kStatusPing, {{"ms", std::to_string(session.relay_ping_ms)}});
        line = tr.format(str_id::kStatusJoin, {{"left", line}, {"right", ping}});
    }
    return line;
}

std::string format_action_error(const ActionStatus& st, const StringCatalog& tr, bool is_invite) {
    if (!st.error_code.empty()) return tr.server_error_text(st.error_code);
    if (is_invite) return tr.get(str_id::kQmenuInviteCopyFailed);
    if (!st.message.empty()) return st.message;
    if (st.state == ActionResultState::Denied) return tr.get(str_id::kActionDeniedDefault);
    return tr.get(str_id::kActionErrorUnavailable);
}

} // namespace

QuickMenuOptions QuickMenuOptions::single_player() {
    QuickMenuOptions opts;
    opts.include_players_row = false;
    opts.include_rules_row = false;
    opts.include_invite_rows = false;
    opts.include_chat_row = false;
    opts.include_theme_settings_row = true;
    opts.include_ui_settings_row = true;
    opts.include_rules_popup_toggle = false;
    opts.include_leave_row = false;
    opts.include_host_show_rules_row = false;
    opts.show_offline_status = false;
    return opts;
}

const StringCatalog& QuickMenuController::effective_strings() const {
    return strings_ ? *strings_ : default_english_catalog();
}

void QuickMenuController::clear_confirm() noexcept {
    armed_confirm_key_.clear();
    armed_confirm_banner_.clear();
    confirm_needs_release_ = false;
    confirm_hold_active_ = false;
    confirm_hold_elapsed_ = 0.0f;
}

float QuickMenuController::confirm_hold_progress() const noexcept {
    if (!confirm_hold_active_) return 0.0f;
    const float target = (std::isfinite(options_.confirm_hold_sec) && options_.confirm_hold_sec > 0.05f)
                             ? options_.confirm_hold_sec
                             : kDefaultConfirmHoldSec;
    return std::clamp(confirm_hold_elapsed_ / target, 0.0f, 1.0f);
}

void QuickMenuController::set_options(const QuickMenuOptions& options) {
    if (options.confirm_mode != options_.confirm_mode) {
        clear_confirm();
    }
    options_ = options;
}

void QuickMenuController::open_recent_messages() {
    menu_open_ = true;
    rules_popup_.dismiss();
    clear_confirm();
    clear_feedback();
    view_ = QuickMenuView::RecentMessages;
    recent_selected_index_ = 0;
}

void QuickMenuController::set_recent_messages(const std::vector<HudToast>& messages) {
    recent_messages_.clear();
    const std::size_t start = messages.size() > 64u ? (messages.size() - 64u) : 0u;
    for (std::size_t i = start; i < messages.size(); ++i) {
        recent_messages_.push_back(messages[i]);
    }
    if (recent_selected_index_ >= static_cast<int>(recent_messages_.size())) {
        recent_selected_index_ = 0;
    }
}

std::vector<MenuRow> QuickMenuController::build_recent_message_rows() const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    if (recent_messages_.empty()) {
        MenuRow empty;
        empty.id = "recent_empty";
        empty.label = tr.get(str_id::kA11yRecentEmpty);
        empty.tone = MenuRowTone::Neutral;
        rows.push_back(std::move(empty));
        return rows;
    }
    for (std::size_t i = recent_messages_.size(); i > 0u; --i) {
        const HudToast& t = recent_messages_[i - 1u];
        MenuRow r;
        r.id = "recent_" + std::to_string(recent_messages_.size() - i);
        r.label = format_hud_message(t, tr, false);
        r.tone = (t.kind == MessageKind::Alert) ? MenuRowTone::Danger
                 : (t.kind == MessageKind::Success) ? MenuRowTone::Positive
                                                    : MenuRowTone::Neutral;
        rows.push_back(std::move(r));
    }
    return rows;
}

void QuickMenuController::clear_feedback() noexcept {
    notice_text_.clear();
    action_banner_.clear();
}

void QuickMenuController::set_open(bool open) {
    if (open == menu_open_) return;
    menu_open_ = open;
    clear_confirm();
    clear_feedback();
    if (open) {
        rules_popup_.dismiss();
        view_ = QuickMenuView::Tabs;
        tab_row_cleared_ = false;
        player_row_cleared_ = false;
        action_row_cleared_ = false;
        rules_row_cleared_ = false;
    } else {
        view_ = QuickMenuView::Tabs;
    }
}

void QuickMenuController::open_players() {
    menu_open_ = true;
    rules_popup_.dismiss();
    clear_confirm();
    clear_feedback();
    view_ = QuickMenuView::Players;
    player_row_cleared_ = false;
}

void QuickMenuController::open_rules_viewer() {
    menu_open_ = true;
    rules_popup_.dismiss();
    clear_confirm();
    clear_feedback();
    view_ = QuickMenuView::RulesViewer;
    rules_row_cleared_ = false;
}

bool QuickMenuController::is_player_muted(const SessionSnapshot& session, const std::string& player_id) const {
    const auto ov = mute_overrides_.find(player_id);
    if (ov != mute_overrides_.end()) return ov->second;
    for (const std::string& id : session.muted_player_ids) {
        if (id == player_id) return true;
    }
    return false;
}

const PlayerEntry* QuickMenuController::find_player(const SessionSnapshot& session,
                                                    const std::string& player_id) const {
    for (const PlayerEntry& p : session.players) {
        if (p.id == player_id) return &p;
    }
    return nullptr;
}

void QuickMenuController::apply_service_rules(MenuRow& row, const HostServices& services, bool& out_hide) const {
    out_hide = false;
    if (row.required_service.empty()) return;
    if (services.has_service(row.required_service)) return;
    if (row.hide_if_service_missing) {
        out_hide = true;
        return;
    }
    row.disabled = true;
    if (row.disabled_reason.empty()) {
        row.disabled_reason = services.missing_service_reason(row.required_service, &effective_strings());
    }
}

std::vector<MenuTab> QuickMenuController::resolve_tabs(const OverlayHostSnapshot& snapshot,
                                                       const RulesSnapshot* rules,
                                                       const InputBindings& bindings) const {
    const StringCatalog& tr = effective_strings();
    const SessionSnapshot& session = snapshot.session;
    std::vector<MenuTab> tabs;
    std::vector<MenuRow> extracted_host_rows;

    // 1. Copy game-supplied tabs while separating host-only rows cleanly.
    for (const MenuTab& src_tab : snapshot.tabs) {
        if (src_tab.host_only && !session.is_host) continue;
        MenuTab dst;
        dst.id = src_tab.id;
        dst.label = src_tab.label;
        dst.host_only = src_tab.host_only;
        for (MenuRow row : src_tab.rows) {
            if (row.host_only && !session.is_host) continue;
            if (options_.separate_host_rows && row.host_only && !src_tab.host_only) {
                extracted_host_rows.push_back(std::move(row));
                continue;
            }
            dst.rows.push_back(std::move(row));
        }
        if (!dst.rows.empty()) {
            tabs.push_back(std::move(dst));
        }
    }

    // 2. Ready-made Room rows (players, rules viewer, chat, leave).
    const bool want_room = options_.include_players_row || (options_.include_rules_row && rules != nullptr) ||
                           options_.include_chat_row ||
                           (options_.include_leave_row && session.connection != ConnectionState::Disconnected);
    if (want_room) {
        MenuTab& room = ensure_tab(tabs, options_.room_tab_id, tr.get(str_id::kQmenuTabRoom), false);
        const std::string grp_room = tr.get(str_id::kQmenuGroupRoom);
        if (options_.include_players_row && !row_id_exists(room.rows, kRowPlayers)) {
            MenuRow r;
            r.id = kRowPlayers;
            r.label = tr.get(str_id::kQmenuRowPlayers);
            r.description = tr.get(str_id::kQmenuRowPlayersDesc);
            r.group = grp_room;
            r.action_id = kActOpenPlayers;
            if (session.max_players > 0) {
                r.value_text = tr.format(str_id::kStatusPlayersCapacity,
                                         {{"players", std::to_string(session.players.size())},
                                          {"max", std::to_string(session.max_players)}});
            } else {
                r.value_text = std::to_string(session.players.size());
            }
            r.tone = MenuRowTone::Neutral;
            room.rows.push_back(std::move(r));
        }
        if (options_.include_rules_row && rules != nullptr && !row_id_exists(room.rows, kRowRules)) {
            const std::size_t changed = count_changed_rules(*rules);
            MenuRow r;
            r.id = kRowRules;
            r.label = tr.get(str_id::kQmenuRowRules);
            r.description = tr.get(str_id::kQmenuRowRulesDesc);
            r.group = grp_room;
            r.action_id = kActOpenRules;
            if (changed > 0u) {
                r.value_text = tr.format_plural(str_id::kQmenuRowRulesChanged, static_cast<std::int64_t>(changed));
                r.tone = MenuRowTone::Active;
            }
            room.rows.push_back(std::move(r));
        }
        if (options_.include_chat_row && !row_id_exists(room.rows, kRowChat)) {
            MenuRow r;
            r.id = kRowChat;
            r.label = tr.get(str_id::kQmenuRowChat);
            r.description = tr.get(str_id::kQmenuRowChatDesc);
            r.group = grp_room;
            r.shortcut = bindings.primary_keyboard_label(UiAction::ToggleChat);
            r.action_id = kActOpenChat;
            room.rows.push_back(std::move(r));
        }
        if (options_.include_recent_messages_row && !row_id_exists(room.rows, kRowRecentMessages)) {
            MenuRow r;
            r.id = kRowRecentMessages;
            r.label = tr.get(str_id::kA11yRecentTitle);
            r.description = tr.get(str_id::kA11yRecentSubtitle);
            r.group = grp_room;
            r.action_id = kActOpenRecentMessages;
            room.rows.push_back(std::move(r));
        }
        if (options_.include_leave_row && session.connection != ConnectionState::Disconnected &&
            !row_id_exists(room.rows, kRowLeave)) {
            MenuRow r;
            r.id = kRowLeave;
            r.label = tr.get(str_id::kQmenuRowLeave);
            r.description = tr.get(str_id::kQmenuRowLeaveDesc);
            r.group = tr.get(str_id::kQmenuGroupSession);
            r.action_id = kActLeave;
            r.tone = MenuRowTone::Danger;
            r.risky = true;
            r.needs_confirm = true;
            room.rows.push_back(std::move(r));
        }
    }

    // 3. Ready-made Invite rows (without/with password; password is never shown).
    if (options_.include_invite_rows && session.connection != ConnectionState::Disconnected) {
        MenuTab& inv = ensure_tab(tabs, options_.invite_tab_id, tr.get(str_id::kQmenuTabInvite), false);
        const std::string grp_inv = tr.get(str_id::kQmenuGroupInvite);
        if (!row_id_exists(inv.rows, kRowInviteCopy)) {
            MenuRow r;
            r.id = kRowInviteCopy;
            r.label = tr.get(session.has_password ? str_id::kQmenuRowCopyInviteNoPw : str_id::kQmenuRowCopyInvite);
            r.description = tr.get(str_id::kQmenuRowCopyInviteDesc);
            r.group = grp_inv;
            r.required_service = "clipboard";
            r.action_id = kActCopyInvite;
            inv.rows.push_back(std::move(r));
        }
        if (session.has_password && !row_id_exists(inv.rows, kRowInviteCopyPw)) {
            MenuRow r;
            r.id = kRowInviteCopyPw;
            r.label = tr.get(str_id::kQmenuRowCopyInviteWithPw);
            r.description = tr.get(str_id::kQmenuRowCopyInviteWithPwDesc);
            r.group = grp_inv;
            r.required_service = "clipboard";
            r.action_id = kActCopyInvitePw;
            inv.rows.push_back(std::move(r));
        }
    }

    // 4. Ready-made Settings rows (theme, UI, rules pop-up toggle).
    const bool want_settings =
        options_.include_theme_settings_row || options_.include_ui_settings_row || options_.include_rules_popup_toggle;
    if (want_settings) {
        MenuTab& st = ensure_tab(tabs, options_.settings_tab_id, tr.get(str_id::kQmenuTabSettings), false);
        const std::string grp_st = tr.get(str_id::kQmenuGroupSettings);
        if (options_.include_theme_settings_row && !row_id_exists(st.rows, kRowThemeSettings)) {
            MenuRow r;
            r.id = kRowThemeSettings;
            r.label = tr.get(str_id::kQmenuRowThemeSettings);
            r.description = tr.get(str_id::kQmenuRowThemeSettingsDesc);
            r.group = grp_st;
            r.action_id = kActThemeSettings;
            st.rows.push_back(std::move(r));
        }
        if (options_.include_ui_settings_row && !row_id_exists(st.rows, kRowUiSettings)) {
            MenuRow r;
            r.id = kRowUiSettings;
            r.label = tr.get(str_id::kQmenuRowUiSettings);
            r.description = tr.get(str_id::kQmenuRowUiSettingsDesc);
            r.group = grp_st;
            r.action_id = kActUiSettings;
            st.rows.push_back(std::move(r));
        }
        if (options_.include_rules_popup_toggle && !row_id_exists(st.rows, kRowRulesPopup)) {
            const bool on = rules_popup_.enabled();
            MenuRow r;
            r.id = kRowRulesPopup;
            r.label = tr.get(str_id::kQmenuRowRulesPopup);
            r.description = tr.get(str_id::kQmenuRowRulesPopupDesc);
            r.group = grp_st;
            r.value_text = tr.get(on ? str_id::kRulesValueOn : str_id::kRulesValueOff);
            r.tone = on ? MenuRowTone::Positive : MenuRowTone::Neutral;
            r.action_id = kActToggleRulesPopup;
            st.rows.push_back(std::move(r));
        }
    }

    // 5. Separated Host tab (extracted host_only rows + Show rules to everyone).
    if (session.is_host &&
        (!extracted_host_rows.empty() || (options_.include_host_show_rules_row && rules != nullptr))) {
        MenuTab& host_tab = ensure_tab(tabs, options_.host_tab_id, tr.get(str_id::kQmenuTabHost), true);
        const std::string grp_host = tr.get(str_id::kQmenuGroupHost);
        for (MenuRow& hr : extracted_host_rows) {
            if (hr.group.empty()) hr.group = grp_host;
            host_tab.rows.push_back(std::move(hr));
        }
        if (options_.include_host_show_rules_row && rules != nullptr && !row_id_exists(host_tab.rows, kRowShowRulesAll)) {
            MenuRow r;
            r.id = kRowShowRulesAll;
            r.label = tr.get(str_id::kQmenuRowShowRulesAll);
            r.description = tr.get(str_id::kQmenuRowShowRulesAllDesc);
            r.group = grp_host;
            r.host_only = true;
            r.action_id = kActShowRulesAll;
            host_tab.rows.push_back(std::move(r));
        }
    }

    // 6. Apply HostServices availability checks, confirmation state, and drop empty tabs.
    std::vector<MenuTab> final_tabs;
    for (MenuTab& tab : tabs) {
        if (tab.host_only && !session.is_host) continue;
        std::vector<MenuRow> kept;
        for (MenuRow& row : tab.rows) {
            bool hide = false;
            apply_service_rules(row, snapshot.services, hide);
            if (hide) continue;
            const std::string confirm_key = "tab:" + tab.id + ":" + row.id;
            if (!armed_confirm_key_.empty() && armed_confirm_key_ == confirm_key) {
                row.confirming = true;
            }
            kept.push_back(std::move(row));
        }
        if (!kept.empty()) {
            tab.rows = std::move(kept);
            final_tabs.push_back(std::move(tab));
        }
    }
    return final_tabs;
}

std::vector<MenuRow> QuickMenuController::build_player_rows(const SessionSnapshot& session) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string grp = tr.get(str_id::kQmenuGroupPlayers);
    for (const PlayerEntry& p : session.players) {
        MenuRow r;
        r.id = p.id;
        std::string label = player_display_name(p);
        if (p.is_host) {
            label = tr.format(str_id::kQmenuPlayersHostMark,
                              {{"name", label}, {"tag", tr.get(str_id::kRosterTagHost)}});
        }
        if (p.is_local) {
            label = tr.format(str_id::kQmenuPlayersHostMark,
                              {{"name", label}, {"tag", tr.get(str_id::kQmenuPlayersTagYou)}});
        }
        if (is_player_muted(session, p.id)) {
            label = tr.format(str_id::kQmenuPlayersHostMark,
                              {{"name", label}, {"tag", tr.get(str_id::kQmenuPlayersTagMuted)}});
        }
        r.label = std::move(label);
        r.group = grp;
        r.value_text = (p.ping_ms >= 0) ? tr.format(str_id::kRosterPing, {{"ms", std::to_string(p.ping_ms)}})
                                        : tr.get(str_id::kQmenuPlayersPingUnknown);
        std::string desc;
        if (p.ready) desc = tr.get(str_id::kRosterTagReady);
        if (!p.alive) {
            desc = desc.empty() ? tr.get(str_id::kRosterTagDown)
                                : tr.format(str_id::kStatusJoin, {{"left", desc}, {"right", tr.get(str_id::kRosterTagDown)}});
        }
        if (!p.role.empty()) {
            desc = desc.empty() ? p.role : tr.format(str_id::kStatusJoin, {{"left", desc}, {"right", p.role}});
        }
        if (p.is_local) {
            desc = desc.empty() ? tr.get(str_id::kQmenuPlayersSelfStatus)
                                : tr.format(str_id::kStatusJoin, {{"left", desc}, {"right", tr.get(str_id::kQmenuPlayersSelfStatus)}});
        }
        r.description = desc.empty() ? tr.get(str_id::kQmenuPlayersSubtitle) : desc;
        r.tone = !p.alive ? MenuRowTone::Negative : (p.ready ? MenuRowTone::Positive : MenuRowTone::Neutral);
        rows.push_back(std::move(r));
    }
    return rows;
}

std::vector<MenuRow> QuickMenuController::build_player_action_rows(const SessionSnapshot& session,
                                                                   const PlayerEntry& target) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    if (target.is_local) return rows;

    const std::string name = player_display_name(target);
    const std::string grp_everyone = tr.get(str_id::kQmenuGroupPlayers);
    const bool muted = is_player_muted(session, target.id);

    MenuRow mute_row;
    mute_row.id = muted ? "unmute" : "mute";
    mute_row.label = tr.get(muted ? str_id::kQmenuPlayersActionUnmute : str_id::kQmenuPlayersActionMute);
    mute_row.description = tr.format(muted ? str_id::kQmenuPlayersActionUnmuteDesc : str_id::kQmenuPlayersActionMuteDesc,
                                     {{"player", name}});
    mute_row.group = grp_everyone;
    mute_row.action_id = muted ? kActPlayerUnmute : kActPlayerMute;
    mute_row.tone = muted ? MenuRowTone::Positive : MenuRowTone::Neutral;
    rows.push_back(std::move(mute_row));

    if (session.is_host) {
        const std::string grp_host = tr.get(str_id::kQmenuGroupHost);
        MenuRow kick_row;
        kick_row.id = "kick";
        kick_row.label = tr.get(str_id::kQmenuPlayersActionKick);
        kick_row.description = tr.format(str_id::kQmenuPlayersActionKickDesc, {{"player", name}});
        kick_row.group = grp_host;
        kick_row.host_only = true;
        kick_row.risky = true;
        kick_row.needs_confirm = true;
        kick_row.tone = MenuRowTone::Danger;
        kick_row.action_id = kActPlayerKick;
        if (!armed_confirm_key_.empty() && armed_confirm_key_ == ("player:" + target.id + ":" + kick_row.id)) {
            kick_row.confirming = true;
        }
        rows.push_back(std::move(kick_row));

        MenuRow ban_row;
        ban_row.id = "ban";
        ban_row.label = tr.get(str_id::kQmenuPlayersActionBan);
        ban_row.description = tr.format(str_id::kQmenuPlayersActionBanDesc, {{"player", name}});
        ban_row.group = grp_host;
        ban_row.host_only = true;
        ban_row.risky = true;
        ban_row.needs_confirm = true;
        ban_row.tone = MenuRowTone::Danger;
        ban_row.action_id = kActPlayerBan;
        if (!armed_confirm_key_.empty() && armed_confirm_key_ == ("player:" + target.id + ":" + ban_row.id)) {
            ban_row.confirming = true;
        }
        rows.push_back(std::move(ban_row));
    }

    return rows;
}

void QuickMenuController::sync_tabs_selection(const std::vector<MenuTab>& tabs, bool host_changed) {
    const StringCatalog& tr = effective_strings();
    if (tabs.empty()) {
        selected_tab_id_.clear();
        selected_row_id_.clear();
        tab_row_cleared_ = true;
        clear_confirm();
        return;
    }

    int tab_idx = selected_tab_id_.empty() ? -1 : find_tab_index(tabs, selected_tab_id_);
    if (tab_idx < 0) {
        if (!selected_tab_id_.empty()) {
            // Previously selected tab vanished (for example, host changed).
            selected_tab_id_ = tabs[0u].id;
            selected_row_id_.clear();
            tab_row_cleared_ = true;
            clear_confirm();
            notice_text_ = tr.get(host_changed ? str_id::kQmenuNoticeHostChanged : str_id::kQmenuNoticeRowGone);
            return;
        }
        selected_tab_id_ = tabs[0u].id;
        tab_idx = 0;
    }

    const MenuTab& active = tabs[static_cast<std::size_t>(tab_idx)];
    if (!selected_row_id_.empty()) {
        if (find_row_index(active.rows, selected_row_id_) < 0) {
            selected_row_id_.clear();
            tab_row_cleared_ = true;
            clear_confirm();
            notice_text_ = tr.get(host_changed ? str_id::kQmenuNoticeHostChanged : str_id::kQmenuNoticeRowGone);
        }
    } else if (!tab_row_cleared_ && !active.rows.empty()) {
        selected_row_id_ = active.rows[0u].id;
    }
}

void QuickMenuController::sync_players_selection(const SessionSnapshot& session) {
    const StringCatalog& tr = effective_strings();
    if (session.players.empty()) {
        selected_player_id_.clear();
        player_row_cleared_ = true;
        clear_confirm();
        return;
    }
    if (!selected_player_id_.empty()) {
        if (!find_player(session, selected_player_id_)) {
            selected_player_id_.clear();
            player_row_cleared_ = true;
            clear_confirm();
            notice_text_ = tr.get(str_id::kQmenuNoticePlayerLeft);
        }
    } else if (!player_row_cleared_) {
        selected_player_id_ = session.players[0u].id;
    }
}

void QuickMenuController::sync_player_actions_selection(const SessionSnapshot& session, bool host_changed) {
    const StringCatalog& tr = effective_strings();
    const PlayerEntry* target = find_player(session, active_player_id_);
    if (!target) {
        view_ = QuickMenuView::Players;
        active_player_id_.clear();
        selected_action_id_.clear();
        selected_player_id_.clear();
        player_row_cleared_ = true;
        clear_confirm();
        notice_text_ = tr.get(str_id::kQmenuNoticePlayerLeft);
        return;
    }
    const std::vector<MenuRow> arows = build_player_action_rows(session, *target);
    if (arows.empty()) {
        selected_action_id_.clear();
        action_row_cleared_ = true;
        clear_confirm();
        return;
    }
    if (!selected_action_id_.empty()) {
        if (find_row_index(arows, selected_action_id_) < 0) {
            selected_action_id_.clear();
            action_row_cleared_ = true;
            clear_confirm();
            notice_text_ = tr.get(host_changed ? str_id::kQmenuNoticeHostChanged : str_id::kQmenuNoticeRowGone);
        }
    } else if (!action_row_cleared_) {
        selected_action_id_ = arows[0u].id;
    }
}

void QuickMenuController::sync_rules_selection(const std::vector<RulesTabView>& rtabs) {
    if (rtabs.empty()) {
        rules_tab_id_.clear();
        rules_row_id_.clear();
        rules_row_cleared_ = true;
        return;
    }
    int ridx = rules_tab_id_.empty() ? -1 : find_rules_tab_index(rtabs, rules_tab_id_);
    if (ridx < 0) {
        rules_tab_id_ = rtabs[0u].id;
        ridx = 0;
    }
    const RulesTabView& active = rtabs[static_cast<std::size_t>(ridx)];
    if (!rules_row_id_.empty()) {
        if (find_row_index(active.rows, rules_row_id_) < 0) {
            rules_row_id_.clear();
            rules_row_cleared_ = true;
        }
    } else if (!rules_row_cleared_ && !active.rows.empty()) {
        rules_row_id_ = active.rows[0u].id;
    }
}

void QuickMenuController::sync_state(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                                     const InputBindings& bindings) {
    if (snapshot.session.muted_player_ids != last_muted_ids_) {
        last_muted_ids_ = snapshot.session.muted_player_ids;
        mute_overrides_.clear();
    }

    for (const ActionStatus& st : snapshot.action_updates) {
        if (st.request_id == 0u) continue;
        const auto it = pending_actions_.find(st.request_id);
        if (it == pending_actions_.end()) continue;
        PlayerEntry target_stub;
        const PlayerEntry* target_ptr = nullptr;
        if (!it->second.target_id.empty()) {
            target_stub.id = it->second.target_id;
            target_stub.name = it->second.target_name;
            target_ptr = &target_stub;
        }
        apply_action_feedback(it->second.kind, st, it->second.target_id, target_ptr);
        if (st.state != ActionResultState::Pending) {
            pending_actions_.erase(it);
        }
    }

    const bool host_changed = have_host_state_ && (last_is_host_ != snapshot.session.is_host);
    have_host_state_ = true;
    last_is_host_ = snapshot.session.is_host;
    if (host_changed) {
        clear_confirm();
    }

    const std::vector<MenuTab> tabs = resolve_tabs(snapshot, rules, bindings);
    if (view_ == QuickMenuView::Tabs) {
        sync_tabs_selection(tabs, host_changed);
    } else if (view_ == QuickMenuView::Players) {
        sync_players_selection(snapshot.session);
    } else if (view_ == QuickMenuView::PlayerActions) {
        sync_player_actions_selection(snapshot.session, host_changed);
    } else if (view_ == QuickMenuView::RulesViewer && rules != nullptr) {
        sync_rules_selection(build_rules_tabs(*rules, effective_strings()));
    }
}

std::string QuickMenuController::format_confirm_message(const MenuRow& row, const SessionSnapshot& session,
                                                        const PlayerEntry* target,
                                                        const InputBindings& bindings) const {
    const StringCatalog& tr = effective_strings();
    const std::string pick_glyph =
        glyph_for_placeholder("pick", device_tracker_.device(), device_tracker_.gamepad_style(), bindings).label;
    const OverlayActionKind kind = action_kind_for_action_id(row.action_id);
    if (kind == OverlayActionKind::LeaveSession) {
        if (session.is_host) {
            return tr.format(session.host_migration_enabled ? str_id::kQmenuConfirmLeaveHostMigrate
                                                            : str_id::kQmenuConfirmLeaveHostEnd,
                             {{"pick", pick_glyph}});
        }
        return tr.format(str_id::kQmenuConfirmLeaveGuest, {{"pick", pick_glyph}});
    }
    if (kind == OverlayActionKind::KickPlayer && target) {
        return tr.format(str_id::kQmenuConfirmKick, {{"player", player_display_name(*target)}, {"pick", pick_glyph}});
    }
    if (kind == OverlayActionKind::BanPlayer && target) {
        return tr.format(str_id::kQmenuConfirmBan, {{"player", player_display_name(*target)}, {"pick", pick_glyph}});
    }
    if (!row.description.empty()) {
        return tr.format(str_id::kQmenuConfirmRisky, {{"detail", row.description}, {"pick", pick_glyph}});
    }
    return tr.format(str_id::kQmenuConfirmRiskyDefault, {{"pick", pick_glyph}});
}

void QuickMenuController::apply_action_feedback(OverlayActionKind kind, const ActionStatus& status,
                                                const std::string& target_id, const PlayerEntry* target_player) {
    const StringCatalog& tr = effective_strings();
    const bool is_invite =
        (kind == OverlayActionKind::CopyInvite || kind == OverlayActionKind::CopyInviteWithPassword);
    if (status.state == ActionResultState::Succeeded) {
        if (kind == OverlayActionKind::CopyInvite) {
            action_banner_ = tr.get(str_id::kQmenuInviteCopiedNoPw);
            return;
        }
        if (kind == OverlayActionKind::CopyInviteWithPassword) {
            action_banner_ = tr.get(str_id::kQmenuInviteCopiedWithPw);
            return;
        }
        if (kind == OverlayActionKind::MutePlayer) {
            mute_overrides_[target_id] = true;
            const std::string name = target_player ? player_display_name(*target_player) : target_id;
            action_banner_ = tr.format(str_id::kQmenuPlayerMuted, {{"player", name}});
            return;
        }
        if (kind == OverlayActionKind::UnmutePlayer) {
            mute_overrides_[target_id] = false;
            const std::string name = target_player ? player_display_name(*target_player) : target_id;
            action_banner_ = tr.format(str_id::kQmenuPlayerUnmuted, {{"player", name}});
            return;
        }
        action_banner_.clear();
        return;
    }
    if (status.state == ActionResultState::Pending) {
        const std::string detail = !status.error_code.empty()
                                       ? tr.server_error_text(status.error_code)
                                       : (is_invite ? status.action_id : status.message);
        action_banner_ = tr.format(str_id::kActionStatusPending, {{"detail", detail}});
        return;
    }
    if (status.state == ActionResultState::Failed) {
        action_banner_ = tr.format(str_id::kActionStatusFailed, {{"detail", format_action_error(status, tr, is_invite)}});
        return;
    }
    if (status.state == ActionResultState::Denied) {
        action_banner_ = tr.format(str_id::kActionStatusDenied, {{"detail", format_action_error(status, tr, is_invite)}});
        return;
    }
}

ActionStatus QuickMenuController::dispatch_row_action(const MenuRow& row, OverlayActionKind kind,
                                                      const std::string& target_id, bool confirmed, IOverlayHost& host,
                                                      const SessionSnapshot& session,
                                                      const PlayerEntry* target_player) {
    (void)session;
    OverlayAction act;
    act.request_id = next_request_id_++;
    act.kind = kind;
    act.action_id = row.action_id.empty() ? row.id : row.action_id;
    act.arg = row.action_arg;
    act.target_id = target_id;
    act.confirmed = confirmed;
    ActionStatus status = host.dispatch(act);
    if (status.request_id == 0u) status.request_id = act.request_id;
    if (status.action_id.empty()) status.action_id = act.action_id;
    if (status.state == ActionResultState::Pending && status.request_id != 0u) {
        PendingActionInfo info;
        info.kind = kind;
        info.target_id = target_id;
        info.target_name = target_player ? player_display_name(*target_player) : target_id;
        pending_actions_[status.request_id] = std::move(info);
    }
    apply_action_feedback(kind, status, target_id, target_player);
    return status;
}

void QuickMenuController::switch_tab(int delta, const std::vector<MenuTab>& tabs) {
    if (tabs.empty()) return;
    int idx = find_tab_index(tabs, selected_tab_id_);
    if (idx < 0) idx = 0;
    const int n = static_cast<int>(tabs.size());
    idx = (idx + delta) % n;
    if (idx < 0) idx += n;
    selected_tab_id_ = tabs[static_cast<std::size_t>(idx)].id;
    const auto& rows = tabs[static_cast<std::size_t>(idx)].rows;
    selected_row_id_ = rows.empty() ? std::string{} : rows[0u].id;
    tab_row_cleared_ = false;
    clear_confirm();
    clear_feedback();
}

void QuickMenuController::switch_rules_tab(int delta, const std::vector<RulesTabView>& rtabs) {
    if (rtabs.empty()) return;
    int idx = find_rules_tab_index(rtabs, rules_tab_id_);
    if (idx < 0) idx = 0;
    const int n = static_cast<int>(rtabs.size());
    idx = (idx + delta) % n;
    if (idx < 0) idx += n;
    rules_tab_id_ = rtabs[static_cast<std::size_t>(idx)].id;
    const auto& rows = rtabs[static_cast<std::size_t>(idx)].rows;
    rules_row_id_ = rows.empty() ? std::string{} : rows[0u].id;
    rules_row_cleared_ = false;
}

void QuickMenuController::move_row(int delta, const std::vector<MenuRow>& rows, std::string& sel_id,
                                   bool& cleared_flag) {
    if (rows.empty()) return;
    const int n = static_cast<int>(rows.size());
    int cur = sel_id.empty() ? -1 : find_row_index(rows, sel_id);
    int next = 0;
    if (cur < 0) {
        next = (delta >= 0) ? 0 : (n - 1);
    } else {
        next = (cur + delta) % n;
        if (next < 0) next += n;
    }
    sel_id = rows[static_cast<std::size_t>(next)].id;
    cleared_flag = false;
    clear_confirm();
    clear_feedback();
}

QuickMenuStepResult QuickMenuController::handle_input(const InputFrame& frame, const OverlayHostSnapshot& snapshot,
                                                      IOverlayHost& host, const RulesSnapshot* rules,
                                                      const InputBindings& bindings, const RepeatConfig& repeat) {
    device_tracker_.update(frame);
    const bool was_open = menu_open_;
    const ProcessedInput processed = input_processor_.process(frame, menu_open_, false, bindings, repeat);
    const std::uint32_t combined_pad = frame.pad_buttons | pad_stick(frame.stick_lx, frame.stick_ly);
    const bool activate_held = bindings.is_action_held(UiAction::Pick, frame.keys, combined_pad, frame.mouse, false) ||
                               bindings.is_action_held(UiAction::Confirm, frame.keys, combined_pad, frame.mouse, false);
    const QuickMenuStepResult res =
        handle_processed_input(processed, activate_held, frame.dt_sec, snapshot, host, rules, bindings, true, false);
    if (menu_open_ != was_open) {
        InputFrame sync_frame = frame;
        sync_frame.dt_sec = 0.0f;
        (void)input_processor_.process(sync_frame, menu_open_, false, bindings, repeat);
    }
    return res;
}

QuickMenuStepResult QuickMenuController::handle_processed_input(const ProcessedInput& input, bool activate_button_held,
                                                                float dt_sec, const OverlayHostSnapshot& snapshot,
                                                                IOverlayHost& host, const RulesSnapshot* rules,
                                                                const InputBindings& bindings,
                                                                bool ready_to_show_popup,
                                                                bool any_other_menu_open) {
    QuickMenuStepResult res;
    const StringCatalog& tr = effective_strings();

    if (input.is_triggered(UiAction::ToggleQuickMenu)) {
        set_open(!menu_open_);
        sync_state(snapshot, rules, bindings);
        if (rules != nullptr) {
            rules_popup_.tick(*rules, ready_to_show_popup, menu_open_ || any_other_menu_open, dt_sec, &tr);
        }
        res.menu_open = menu_open_;
        res.view = view_;
        res.confirm_armed = confirm_armed();
        res.hide_input_from_game = menu_open_ || input.hide_input_from_game;
        return res;
    }

    sync_state(snapshot, rules, bindings);

    if (rules != nullptr) {
        rules_popup_.tick(*rules, ready_to_show_popup, menu_open_ || any_other_menu_open, dt_sec, &tr);
    }

    if (!menu_open_) {
        last_announced_focus_.clear();
        last_announced_confirm_.clear();
        res.menu_open = false;
        res.view = view_;
        res.hide_input_from_game = input.hide_input_from_game;
        return res;
    }

    const bool pick_trig = input.is_triggered(UiAction::Pick) || input.is_triggered(UiAction::Confirm);
    if (confirm_needs_release_ && !activate_button_held && !pick_trig) {
        confirm_needs_release_ = false;
    }
    const bool hold_interrupted =
        input.stop_capture_reason_focus_or_menu || !std::isfinite(dt_sec) || dt_sec < 0.0f || dt_sec >= 0.5f;
    if (confirm_hold_active_ && hold_interrupted) {
        clear_confirm();
    }

    const bool nav_up = input.is_triggered(UiAction::Up);
    const bool nav_down = input.is_triggered(UiAction::Down);
    const bool nav_left = input.is_triggered(UiAction::Left) || input.is_triggered(UiAction::PrevTab);
    const bool nav_right = input.is_triggered(UiAction::Right) || input.is_triggered(UiAction::NextTab);
    const bool back_trig = input.is_triggered(UiAction::Back);

    if (back_trig) {
        if (confirm_armed()) {
            clear_confirm();
        } else if (view_ == QuickMenuView::PlayerActions) {
            view_ = QuickMenuView::Players;
            active_player_id_.clear();
            selected_action_id_.clear();
            action_row_cleared_ = false;
            clear_feedback();
        } else if (view_ == QuickMenuView::Players || view_ == QuickMenuView::RulesViewer ||
                   view_ == QuickMenuView::RecentMessages) {
            view_ = QuickMenuView::Tabs;
            clear_feedback();
        } else {
            set_open(false);
        }
    } else if (view_ == QuickMenuView::Tabs) {
        const std::vector<MenuTab> tabs = resolve_tabs(snapshot, rules, bindings);
        if (nav_left) switch_tab(-1, tabs);
        else if (nav_right) switch_tab(1, tabs);
        else if (!tabs.empty()) {
            const int tidx = find_tab_index(tabs, selected_tab_id_);
            if (tidx >= 0) {
                const MenuTab& tab = tabs[static_cast<std::size_t>(tidx)];
                if (nav_up) move_row(-1, tab.rows, selected_row_id_, tab_row_cleared_);
                else if (nav_down) move_row(1, tab.rows, selected_row_id_, tab_row_cleared_);
                else if (confirm_hold_active_ && !pick_trig) {
                    const std::string expected_key = "tab:" + tab.id + ":" + selected_row_id_;
                    const int ridx = find_row_index(tab.rows, selected_row_id_);
                    if (hold_interrupted || options_.confirm_mode != ConfirmMode::Hold || !activate_button_held ||
                        armed_confirm_key_ != expected_key || ridx < 0 ||
                        tab.rows[static_cast<std::size_t>(ridx)].disabled) {
                        clear_confirm();
                    } else {
                        const float hold_dt = (std::isfinite(dt_sec) && dt_sec > 0.0f) ? dt_sec : 0.0f;
                        const float target = (std::isfinite(options_.confirm_hold_sec) && options_.confirm_hold_sec > 0.05f)
                                                 ? options_.confirm_hold_sec : kDefaultConfirmHoldSec;
                        confirm_hold_elapsed_ += hold_dt;
                        const int pct = std::clamp(static_cast<int>(std::lround(confirm_hold_elapsed_ * 100.0f / target)), 0, 100);
                        armed_confirm_banner_ = tr.format(str_id::kQmenuConfirmHold, {{"percent", std::to_string(pct)}});
                        if (confirm_hold_elapsed_ >= target) {
                            const MenuRow& row = tab.rows[static_cast<std::size_t>(ridx)];
                            clear_confirm();
                            res.action_status = dispatch_row_action(row, action_kind_for_action_id(row.action_id), {}, true,
                                                                    host, snapshot.session, nullptr);
                            res.action_dispatched = true;
                        }
                    }
                } else if (pick_trig && !selected_row_id_.empty()) {
                    const int ridx = find_row_index(tab.rows, selected_row_id_);
                    if (ridx >= 0) {
                        const MenuRow& row = tab.rows[static_cast<std::size_t>(ridx)];
                        if (row.disabled) {
                            action_banner_ = tr.format(str_id::kMenuUnavailableBanner,
                                                       {{"reason", row.disabled_reason.empty()
                                                                       ? tr.get(str_id::kActionErrorUnavailable)
                                                                       : row.disabled_reason}});
                            res.action_status.state = ActionResultState::Denied;
                            res.action_status.action_id = row.action_id;
                            res.action_status.message = row.disabled_reason;
                        } else if (row.action_id == kActOpenPlayers) {
                            clear_confirm();
                            clear_feedback();
                            view_ = QuickMenuView::Players;
                            player_row_cleared_ = false;
                            sync_players_selection(snapshot.session);
                        } else if (row.action_id == kActOpenRecentMessages) {
                            clear_confirm();
                            clear_feedback();
                            view_ = QuickMenuView::RecentMessages;
                            recent_selected_index_ = 0;
                        } else if (row.action_id == kActOpenRules && rules != nullptr) {
                            clear_confirm();
                            clear_feedback();
                            view_ = QuickMenuView::RulesViewer;
                            rules_row_cleared_ = false;
                            sync_rules_selection(build_rules_tabs(*rules, tr));
                        } else if (row.action_id == kActToggleRulesPopup) {
                            const bool next_enabled = !rules_popup_.enabled();
                            rules_popup_.set_enabled(next_enabled);
                            OverlayAction act;
                            act.request_id = next_request_id_++;
                            act.kind = OverlayActionKind::ToggleRulesPopup;
                            act.action_id = row.action_id;
                            act.value = next_enabled ? "true" : "false";
                            res.action_status = host.dispatch(act);
                            res.action_dispatched = true;
                            action_banner_ = tr.get(next_enabled ? str_id::kQmenuPopupToggledOn
                                                                 : str_id::kQmenuPopupToggledOff);
                        } else if (row.needs_confirm || row.risky) {
                            const std::string ckey = "tab:" + tab.id + ":" + row.id;
                            if (options_.confirm_mode == ConfirmMode::Hold) {
                                armed_confirm_key_ = ckey;
                                confirm_hold_active_ = true;
                                confirm_hold_elapsed_ = 0.0f;
                                armed_confirm_banner_ = tr.format(str_id::kQmenuConfirmHold, {{"percent", "0"}});
                                notice_text_.clear();
                            } else if (armed_confirm_key_ != ckey) {
                                armed_confirm_key_ = ckey;
                                armed_confirm_banner_ = format_confirm_message(row, snapshot.session, nullptr, bindings);
                                confirm_needs_release_ = true;
                                notice_text_.clear();
                            } else if (!confirm_needs_release_) {
                                clear_confirm();
                                res.action_status =
                                    dispatch_row_action(row, action_kind_for_action_id(row.action_id), {}, true, host,
                                                        snapshot.session, nullptr);
                                res.action_dispatched = true;
                            }
                        } else {
                            clear_confirm();
                            res.action_status =
                                dispatch_row_action(row, action_kind_for_action_id(row.action_id), {}, false, host,
                                                    snapshot.session, nullptr);
                            res.action_dispatched = true;
                        }
                    }
                }
            }
        }
    } else if (view_ == QuickMenuView::Players) {
        const std::vector<MenuRow> prows = build_player_rows(snapshot.session);
        if (nav_up) move_row(-1, prows, selected_player_id_, player_row_cleared_);
        else if (nav_down) move_row(1, prows, selected_player_id_, player_row_cleared_);
        else if (pick_trig && !selected_player_id_.empty()) {
            const PlayerEntry* target = find_player(snapshot.session, selected_player_id_);
            if (target) {
                if (target->is_local) {
                    notice_text_ = tr.get(str_id::kQmenuPlayerSelfActionDisabled);
                } else {
                    active_player_id_ = target->id;
                    selected_action_id_.clear();
                    action_row_cleared_ = false;
                    clear_confirm();
                    clear_feedback();
                    view_ = QuickMenuView::PlayerActions;
                    sync_player_actions_selection(snapshot.session, false);
                }
            }
        }
    } else if (view_ == QuickMenuView::PlayerActions) {
        const PlayerEntry* target = find_player(snapshot.session, active_player_id_);
        if (target) {
            const std::vector<MenuRow> arows = build_player_action_rows(snapshot.session, *target);
            if (nav_up) move_row(-1, arows, selected_action_id_, action_row_cleared_);
            else if (nav_down) move_row(1, arows, selected_action_id_, action_row_cleared_);
            else if (confirm_hold_active_ && !pick_trig) {
                const std::string expected_key = "player:" + target->id + ":" + selected_action_id_;
                const int aidx = find_row_index(arows, selected_action_id_);
                if (hold_interrupted || options_.confirm_mode != ConfirmMode::Hold || !activate_button_held ||
                    armed_confirm_key_ != expected_key || aidx < 0 ||
                    arows[static_cast<std::size_t>(aidx)].disabled) {
                    clear_confirm();
                } else {
                    const float hold_dt = (std::isfinite(dt_sec) && dt_sec > 0.0f) ? dt_sec : 0.0f;
                    const float target_s = (std::isfinite(options_.confirm_hold_sec) && options_.confirm_hold_sec > 0.05f)
                                               ? options_.confirm_hold_sec : kDefaultConfirmHoldSec;
                    confirm_hold_elapsed_ += hold_dt;
                    const int pct = std::clamp(static_cast<int>(std::lround(confirm_hold_elapsed_ * 100.0f / target_s)), 0, 100);
                    armed_confirm_banner_ = tr.format(str_id::kQmenuConfirmHold, {{"percent", std::to_string(pct)}});
                    if (confirm_hold_elapsed_ >= target_s) {
                        const MenuRow& row = arows[static_cast<std::size_t>(aidx)];
                        clear_confirm();
                        res.action_status = dispatch_row_action(row, action_kind_for_action_id(row.action_id),
                                                                target->id, true, host, snapshot.session, target);
                        res.action_dispatched = true;
                    }
                }
            } else if (pick_trig && !selected_action_id_.empty()) {
                const int aidx = find_row_index(arows, selected_action_id_);
                if (aidx >= 0) {
                    const MenuRow& row = arows[static_cast<std::size_t>(aidx)];
                    const OverlayActionKind kind = action_kind_for_action_id(row.action_id);
                    if (row.needs_confirm || row.risky) {
                        const std::string ckey = "player:" + target->id + ":" + row.id;
                        if (options_.confirm_mode == ConfirmMode::Hold) {
                            armed_confirm_key_ = ckey;
                            confirm_hold_active_ = true;
                            confirm_hold_elapsed_ = 0.0f;
                            armed_confirm_banner_ = tr.format(str_id::kQmenuConfirmHold, {{"percent", "0"}});
                            notice_text_.clear();
                        } else if (armed_confirm_key_ != ckey) {
                            armed_confirm_key_ = ckey;
                            armed_confirm_banner_ = format_confirm_message(row, snapshot.session, target, bindings);
                            confirm_needs_release_ = true;
                            notice_text_.clear();
                        } else if (!confirm_needs_release_) {
                            clear_confirm();
                            res.action_status =
                                dispatch_row_action(row, kind, target->id, true, host, snapshot.session, target);
                            res.action_dispatched = true;
                        }
                    } else {
                        clear_confirm();
                        res.action_status =
                            dispatch_row_action(row, kind, target->id, false, host, snapshot.session, target);
                        res.action_dispatched = true;
                    }
                }
            }
        }
    } else if (view_ == QuickMenuView::RecentMessages) {
        const int n = static_cast<int>(recent_messages_.size());
        if (n > 0) {
            if (nav_up) recent_selected_index_ = (recent_selected_index_ - 1 + n) % n;
            else if (nav_down) recent_selected_index_ = (recent_selected_index_ + 1) % n;
        }
    } else if (view_ == QuickMenuView::RulesViewer && rules != nullptr) {
        const std::vector<RulesTabView> rtabs = build_rules_tabs(*rules, tr);
        if (nav_left) switch_rules_tab(-1, rtabs);
        else if (nav_right) switch_rules_tab(1, rtabs);
        else if (!rtabs.empty()) {
            const int ridx = find_rules_tab_index(rtabs, rules_tab_id_);
            if (ridx >= 0) {
                const RulesTabView& active = rtabs[static_cast<std::size_t>(ridx)];
                if (nav_up) move_row(-1, active.rows, rules_row_id_, rules_row_cleared_);
                else if (nav_down) move_row(1, active.rows, rules_row_id_, rules_row_cleared_);
            }
        }
    }

    emit_announcements(snapshot, rules, bindings);
    res.menu_open = menu_open_;
    res.view = view_;
    res.confirm_armed = confirm_armed();
    res.confirm_hold_progress = confirm_hold_progress();
    res.hide_input_from_game = menu_open_ || input.hide_input_from_game;
    return res;
}

std::string QuickMenuController::format_hint(const char* str_key, const InputBindings& bindings) const {
    return format_hint_template(effective_strings().get(str_key), device_tracker_.device(),
                                device_tracker_.gamepad_style(), bindings);
}

void QuickMenuController::populate_steady_metrics(QuickMenuOverlayState& qm,
                                                  const std::vector<std::vector<MenuRow>>& all_pages) const {
    qm.steady = true;
    qm.steady_width = options_.steady_width;
    qm.steady_reserve_subtitle = true;
    int max_rows = 0;
    int max_titles = 0;
    int max_gaps = 0;
    for (const auto& page : all_pages) {
        max_rows = std::max(max_rows, static_cast<int>(page.size()));
        max_titles = std::max(max_titles, count_section_titles(page));
        max_gaps = std::max(max_gaps, count_section_gaps(page));
    }
    qm.steady_rows = std::min(max_rows, 16);
    qm.steady_section_titles = max_titles;
    qm.steady_section_gaps = max_gaps;
}

OverlayFrameState QuickMenuController::build_frame(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                                                   int screen_w, int screen_h, int ui_scale_percent, float time_sec,
                                                   const InputBindings& bindings) const {
    const StringCatalog& tr = effective_strings();
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent;
    frame.time_sec = time_sec;
    frame.modal_open_sec = 1.0f;
    frame.fps = snapshot.hud.fps;
    frame.status_state = to_status_state(snapshot.session.connection);
    if (!snapshot.hud.status_text.empty()) {
        frame.status_line = snapshot.hud.status_text;
    } else if (!options_.show_offline_status && snapshot.session.connection == ConnectionState::Disconnected) {
        frame.status_line.clear();
    } else {
        frame.status_line = format_status_line(snapshot.session, tr);
    }
    frame.toasts = snapshot.hud.toasts;
    frame.mode_panel = snapshot.hud.mode_panel;
    frame.chat_overlay = snapshot.hud.chat;
    frame.safe_zones = snapshot.hud.safe_zones;

    if (!menu_open_) {
        if (rules != nullptr) {
            frame.rules_popup =
                rules_popup_.build_overlay_state(*rules, &tr, format_hint(str_id::kRulesPopupFooter, bindings));
        }
        return frame;
    }

    QuickMenuOverlayState& qm = frame.quick_menu;
    qm.open = true;
    qm.show_row_numbers = true;
    std::vector<std::vector<MenuRow>> all_pages;

    if (view_ == QuickMenuView::Tabs) {
        const std::vector<MenuTab> tabs = resolve_tabs(snapshot, rules, bindings);
        qm.title = options_.title_override.empty() ? tr.get(str_id::kQmenuTitle) : options_.title_override;
        if (!tabs.empty()) {
            for (const MenuTab& t : tabs) {
                qm.tabs.push_back(t.label);
                all_pages.push_back(t.rows);
            }
            int tidx = selected_tab_id_.empty() ? 0 : find_tab_index(tabs, selected_tab_id_);
            if (tidx < 0) tidx = 0;
            qm.tab_index = tidx;
            const MenuTab& active = tabs[static_cast<std::size_t>(tidx)];
            qm.rows = active.rows;
            qm.selected_index = selected_row_id_.empty() ? -1 : find_row_index(active.rows, selected_row_id_);
            if (confirm_armed()) {
                qm.subtitle = armed_confirm_banner_;
            } else if (!action_banner_.empty()) {
                qm.subtitle = action_banner_;
            } else if (!notice_text_.empty()) {
                qm.subtitle = notice_text_;
            } else if (qm.selected_index >= 0) {
                const MenuRow& sel = active.rows[static_cast<std::size_t>(qm.selected_index)];
                if (sel.disabled && !sel.disabled_reason.empty()) {
                    qm.subtitle = tr.format(str_id::kMenuUnavailableBanner, {{"reason", sel.disabled_reason}});
                } else {
                    qm.subtitle = sel.description;
                }
            }
            const char* fkey = confirm_armed()
                                   ? (options_.confirm_mode == ConfirmMode::Hold ? str_id::kQmenuFooterHold
                                                                                 : str_id::kQmenuFooterConfirm)
                                   : str_id::kQmenuFooterTabs;
            qm.footer_hint = format_hint(fkey, bindings);
        }
    } else if (view_ == QuickMenuView::Players) {
        qm.title = tr.get(str_id::kQmenuPlayersTitle);
        qm.rows = build_player_rows(snapshot.session);
        if (qm.rows.empty()) {
            MenuRow empty_row;
            empty_row.id = kRowPlayersEmpty;
            empty_row.label = tr.get(str_id::kQmenuPlayersEmpty);
            empty_row.tone = MenuRowTone::Neutral;
            qm.rows.push_back(std::move(empty_row));
            qm.selected_index = -1;
        } else {
            qm.selected_index = selected_player_id_.empty() ? -1 : find_row_index(qm.rows, selected_player_id_);
        }
        all_pages.push_back(qm.rows);
        if (!notice_text_.empty()) {
            qm.subtitle = notice_text_;
        } else if (!action_banner_.empty()) {
            qm.subtitle = action_banner_;
        } else if (qm.selected_index >= 0) {
            qm.subtitle = qm.rows[static_cast<std::size_t>(qm.selected_index)].description;
        } else {
            qm.subtitle = tr.get(str_id::kQmenuPlayersSubtitle);
        }
        qm.footer_hint = format_hint(str_id::kQmenuFooterSub, bindings);
    } else if (view_ == QuickMenuView::PlayerActions) {
        const PlayerEntry* target = find_player(snapshot.session, active_player_id_);
        qm.title = target ? player_display_name(*target) : tr.get(str_id::kQmenuPlayersTitle);
        if (target) {
            qm.rows = build_player_action_rows(snapshot.session, *target);
            qm.selected_index = selected_action_id_.empty() ? -1 : find_row_index(qm.rows, selected_action_id_);
            all_pages.push_back(qm.rows);
            if (confirm_armed()) {
                qm.subtitle = armed_confirm_banner_;
            } else if (!action_banner_.empty()) {
                qm.subtitle = action_banner_;
            } else if (!notice_text_.empty()) {
                qm.subtitle = notice_text_;
            } else if (qm.selected_index >= 0) {
                qm.subtitle = qm.rows[static_cast<std::size_t>(qm.selected_index)].description;
            }
        }
        const char* fkey = confirm_armed()
                               ? (options_.confirm_mode == ConfirmMode::Hold ? str_id::kQmenuFooterHold
                                                                             : str_id::kQmenuFooterConfirm)
                               : str_id::kQmenuFooterSub;
        qm.footer_hint = format_hint(fkey, bindings);
    } else if (view_ == QuickMenuView::RecentMessages) {
        qm.title = tr.get(str_id::kA11yRecentTitle);
        qm.subtitle = tr.get(str_id::kA11yRecentSubtitle);
        qm.show_row_numbers = false;
        qm.rows = build_recent_message_rows();
        qm.selected_index = recent_messages_.empty()
                                ? 0
                                : std::clamp(recent_selected_index_, 0, static_cast<int>(qm.rows.size()) - 1);
        all_pages.push_back(qm.rows);
        qm.footer_hint = format_hint(str_id::kQmenuFooterSub, bindings);
    } else if (view_ == QuickMenuView::RulesViewer && rules != nullptr) {
        const std::vector<RulesTabView> rtabs = build_rules_tabs(*rules, tr);
        qm.title = tr.get(str_id::kRulesTitle);
        qm.show_row_numbers = false;
        for (const RulesTabView& rt : rtabs) {
            qm.tabs.push_back(rt.title);
            all_pages.push_back(rt.rows);
        }
        int ridx = rules_tab_id_.empty() ? 0 : find_rules_tab_index(rtabs, rules_tab_id_);
        if (ridx < 0) ridx = 0;
        qm.tab_index = ridx;
        const RulesTabView& active = rtabs[static_cast<std::size_t>(ridx)];
        qm.rows = active.rows;
        qm.selected_index = rules_row_id_.empty() ? -1 : find_row_index(active.rows, rules_row_id_);
        if (qm.selected_index >= 0 && !active.rows[static_cast<std::size_t>(qm.selected_index)].description.empty()) {
            qm.subtitle = active.rows[static_cast<std::size_t>(qm.selected_index)].description;
        } else {
            qm.subtitle = active.about;
        }
        qm.footer_hint = format_hint(str_id::kRulesFooter, bindings);
    }

    populate_steady_metrics(qm, all_pages);
    return frame;
}

void QuickMenuController::emit_announcements(const OverlayHostSnapshot& snapshot, const RulesSnapshot* rules,
                                             const InputBindings& bindings) {
    if (announcer_ == nullptr || !menu_open_) return;
    const StringCatalog& tr = effective_strings();
    const OverlayFrameState frame = build_frame(snapshot, rules, 1280, 720, 100, 0.0f, bindings);
    const std::string focus = describe_frame_focus_plain_text(frame, &tr);
    if (!focus.empty() && focus != last_announced_focus_) {
        last_announced_focus_ = focus;
        announcer_->push(AnnouncementKind::FocusChanged, AnnouncementPriority::Polite, focus);
    } else if (focus.empty()) {
        last_announced_focus_.clear();
    }
    if (confirm_armed() && !confirm_hold_active_) {
        if (!armed_confirm_banner_.empty() && armed_confirm_banner_ != last_announced_confirm_) {
            last_announced_confirm_ = armed_confirm_banner_;
            announcer_->push(AnnouncementKind::ConfirmPrompt, AnnouncementPriority::Assertive,
                             armed_confirm_banner_);
        }
    } else if (confirm_hold_active_ && last_announced_confirm_ != armed_confirm_key_) {
        last_announced_confirm_ = armed_confirm_key_;
        announcer_->push(AnnouncementKind::ConfirmPrompt, AnnouncementPriority::Assertive, armed_confirm_banner_);
    } else if (!confirm_armed()) {
        last_announced_confirm_.clear();
    }
    const std::string active_notice = !action_banner_.empty() ? action_banner_ : notice_text_;
    if (!active_notice.empty() && active_notice != last_announced_notice_) {
        last_announced_notice_ = active_notice;
        announcer_->push(AnnouncementKind::Notice, AnnouncementPriority::Polite, active_notice);
    } else if (active_notice.empty()) {
        last_announced_notice_.clear();
    }
}

} // namespace psynet_ui
