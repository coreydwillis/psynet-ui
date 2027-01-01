#include "psynet_ui/hud_controller.h"

#include "psynet_ui/chat_console.h"
#include "psynet_ui/strings.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

std::string join_pair(const StringCatalog& tr, const std::string& left, const std::string& right) {
    return tr.format(str_id::kStatusJoin, {{"left", left}, {"right", right}});
}

bool id_in_list(const std::vector<std::string>& list, const std::string& id) {
    return std::find(list.begin(), list.end(), id) != list.end();
}

std::string make_toast_key(const HudToast& t) {
    return std::to_string(static_cast<int>(t.kind)) + "\x1f" + sanitize_player_name(t.sender) + "\x1f" +
           sanitize_untrusted_message(t.text);
}

} // namespace

const StringCatalog& HudController::effective_strings() const {
    return strings_ ? *strings_ : default_english_catalog();
}

void HudController::clear_recent_messages() noexcept {
    recent_messages_.clear();
    last_snapshot_toast_counts_.clear();
    seen_chat_toasts_.clear();
}

void HudController::handle_input(const InputFrame& frame, bool suppress_toggle, const InputBindings& bindings) {
    const bool held = bindings.is_action_held(UiAction::ToggleRoster, frame.keys, frame.pad_buttons, frame.mouse, false);
    const bool pressed = held && !prev_roster_held_;
    prev_roster_held_ = held;

    if (!frame.focused || frame.game_menu_open) {
        roster_open_ = false;
        return;
    }
    if (!suppress_toggle && pressed && visibility_.show_roster && !visibility_.photo_mode) {
        roster_open_ = !roster_open_;
    }
}

void HudController::set_message_duration_sec(float sec) noexcept {
    message_duration_sec_ = std::isfinite(sec) ? std::clamp(sec, 3.0f, 120.0f) : 10.0f;
    custom_message_duration_ = true;
}

void HudController::record_recent_internal(const HudToast& toast, float time_sec) const {
    const std::string clean = sanitize_untrusted_message(toast.text);
    if (clean.empty()) return;
    RecentMessageEntry entry;
    entry.toast = toast;
    entry.toast.text = clean;
    entry.toast.sender = sanitize_player_name(toast.sender);
    entry.toast.duration_sec =
        std::isfinite(toast.duration_sec) ? std::max(0.1f, toast.duration_sec) : message_duration_sec_;
    entry.toast.age_sec = 0.0f;
    entry.created_sec = std::isfinite(time_sec) ? time_sec : 0.0f;
    recent_messages_.push_back(std::move(entry));
    while (recent_messages_.size() > kMaxRecentMessages) {
        recent_messages_.pop_front();
    }
    if (announcer_ != nullptr) {
        const AnnouncementPriority prio =
            (toast.kind == MessageKind::Alert) ? AnnouncementPriority::Assertive : AnnouncementPriority::Polite;
        announcer_->push(AnnouncementKind::Message, prio,
                         describe_toast_plain_text(recent_messages_.back().toast, &effective_strings()));
    }
}

void HudController::record_recent_message(const HudToast& toast, float time_sec) {
    record_recent_internal(toast, time_sec);
}

QuickMenuOverlayState HudController::build_recent_messages_page(int selected_index, const InputBindings& bindings,
                                                                InputDevice device, GamepadStyle style) const {
    const StringCatalog& tr = effective_strings();
    QuickMenuOverlayState qm;
    qm.open = true;
    qm.steady = true;
    qm.show_row_numbers = false;
    qm.title = tr.get(str_id::kA11yRecentTitle);
    qm.subtitle = tr.get(str_id::kA11yRecentSubtitle);
    qm.footer_hint = format_hint_template(tr.get(str_id::kQmenuFooterSub), device, style, bindings);
    if (recent_messages_.empty()) {
        MenuRow empty;
        empty.id = "recent_empty";
        empty.label = tr.get(str_id::kA11yRecentEmpty);
        empty.tone = MenuRowTone::Neutral;
        qm.rows.push_back(std::move(empty));
        qm.selected_index = 0;
        return qm;
    }
    for (std::size_t i = recent_messages_.size(); i > 0u; --i) {
        const RecentMessageEntry& entry = recent_messages_[i - 1u];
        MenuRow row;
        row.id = "recent_" + std::to_string(recent_messages_.size() - i);
        row.label = format_hud_message(entry.toast, tr, false);
        row.tone = (entry.toast.kind == MessageKind::Alert) ? MenuRowTone::Danger
                   : (entry.toast.kind == MessageKind::Success) ? MenuRowTone::Positive
                                                                : MenuRowTone::Neutral;
        qm.rows.push_back(std::move(row));
    }
    qm.selected_index = std::clamp(selected_index, 0, static_cast<int>(qm.rows.size()) - 1);
    return qm;
}

void HudController::push_toast(const HudToast& toast, float time_sec) {
    const std::string clean = sanitize_untrusted_message(toast.text);
    if (clean.empty()) return;
    StoredToast st;
    st.toast = toast;
    st.toast.text = clean;
    st.toast.sender = sanitize_player_name(toast.sender);
    st.toast.duration_sec = custom_message_duration_
                                ? message_duration_sec_
                                : (std::isfinite(toast.duration_sec) ? std::max(0.1f, toast.duration_sec) : 10.0f);
    st.toast.age_sec = 0.0f;
    st.created_sec = std::isfinite(time_sec) ? time_sec : 0.0f;
    record_recent_message(st.toast, st.created_sec);
    local_toasts_.push_back(std::move(st));
    while (local_toasts_.size() > kMaxMessages) {
        local_toasts_.pop_front();
    }
}

bool HudController::push_player_toast(const std::string& sender_id, const std::string& sender_name,
                                      const std::string& text, MessageKind kind, float time_sec,
                                      const SessionSnapshot* session, const ChatController* chat, float duration_sec) {
    if (chat != nullptr && chat->is_player_muted(sender_id, session)) return false;
    if (chat == nullptr && session != nullptr && id_in_list(session->muted_player_ids, sender_id)) return false;

    const std::string clean = sanitize_untrusted_message(text);
    if (clean.empty()) return false;

    HudToast toast;
    toast.text = clean;
    toast.sender = sanitize_player_name(sender_name);
    if (toast.sender.empty()) toast.sender = effective_strings().get(str_id::kChatSenderDefault);
    toast.kind = (kind == MessageKind::Whisper) ? MessageKind::Whisper : MessageKind::Chat;
    toast.duration_sec = custom_message_duration_
                             ? message_duration_sec_
                             : (std::isfinite(duration_sec) ? std::max(0.1f, duration_sec) : 10.0f);
    push_toast(toast, time_sec);
    return true;
}

void HudController::prune_expired(float current_time_sec) {
    const float now = std::isfinite(current_time_sec) ? current_time_sec : 0.0f;
    while (!local_toasts_.empty()) {
        const StoredToast& front = local_toasts_.front();
        const float eff_dur = custom_message_duration_ ? message_duration_sec_ : front.toast.duration_sec;
        if (now - front.created_sec >= eff_dur) {
            local_toasts_.pop_front();
        } else {
            break;
        }
    }
    std::vector<StoredToast> kept;
    kept.reserve(local_toasts_.size());
    for (StoredToast& st : local_toasts_) {
        const float eff_dur = custom_message_duration_ ? message_duration_sec_ : st.toast.duration_sec;
        if (now - st.created_sec < eff_dur) kept.push_back(std::move(st));
    }
    local_toasts_.assign(kept.begin(), kept.end());
}

void HudController::clear_toasts() {
    local_toasts_.clear();
}

std::string HudController::build_status_line(const OverlayHostSnapshot& snapshot, const StringCatalog& tr) const {
    if (!snapshot.hud.status_text.empty()) return snapshot.hud.status_text;
    const SessionSnapshot& session = snapshot.session;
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
        line = join_pair(tr, line, tr.format(str_id::kStatusRoom, {{"code", session.room_code}}));
    }
    if (session.max_players > 0) {
        line = join_pair(tr, line,
                         tr.format(str_id::kStatusPlayersCapacity,
                                   {{"players", std::to_string(session.players.size())},
                                    {"max", std::to_string(session.max_players)}}));
    } else if (!session.players.empty()) {
        line = join_pair(tr, line,
                         tr.format_plural(str_id::kStatusPlayers, static_cast<std::int64_t>(session.players.size())));
    }
    if (session.relay_ping_ms >= 0) {
        line = join_pair(tr, line, tr.format(str_id::kStatusPing, {{"ms", std::to_string(session.relay_ping_ms)}}));
    }
    return line;
}

void HudController::build_roster_lines(const SessionSnapshot& session, const std::string& roster_title,
                                       const StringCatalog& tr, const ChatController* chat,
                                       std::vector<std::string>& out_lines, int& out_local_index) const {
    out_lines.clear();
    out_local_index = -1;
    if (session.players.empty()) return;

    out_lines.push_back(roster_title.empty()
                            ? tr.format_plural(str_id::kRosterTitle, static_cast<std::int64_t>(session.players.size()))
                            : roster_title);
    for (std::size_t i = 0u; i < session.players.size(); ++i) {
        const PlayerEntry& p = session.players[i];
        std::string line = p.name.empty() ? p.id : p.name;
        if (p.is_host) line += " " + tr.get(str_id::kRosterTagHost);
        if (p.ready) line += " " + tr.get(str_id::kRosterTagReady);
        if (!p.alive) line += " " + tr.get(str_id::kRosterTagDown);
        const bool muted =
            (chat != nullptr) ? chat->is_player_muted(p.id, &session) : id_in_list(session.muted_player_ids, p.id);
        if (muted) line += " " + tr.get(str_id::kQmenuPlayersTagMuted);
        if (!p.role.empty()) line = join_pair(tr, line, p.role);
        if (!p.location.empty()) line = join_pair(tr, line, p.location);
        if (p.score != 0) line = join_pair(tr, line, tr.format_plural(str_id::kRosterScore, p.score));
        if (p.ping_ms >= 0) {
            line = join_pair(tr, line, tr.format(str_id::kRosterPing, {{"ms", std::to_string(p.ping_ms)}}));
        }
        if (p.is_local) out_local_index = static_cast<int>(out_lines.size());
        out_lines.push_back(std::move(line));
    }
}

OverlayFrameState HudController::build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                             int ui_scale_percent, float time_sec, bool game_menu_open,
                                             const ChatController* chat,
                                             const std::vector<CustomHudPanel>& custom_panels,
                                             const InputBindings& bindings) const {
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent;
    frame.time_sec = std::isfinite(time_sec) ? time_sec : 0.0f;
    frame.game_menu_open = game_menu_open;
    if (game_menu_open) return frame;

    const StringCatalog& tr = effective_strings();
    const bool photo = visibility_.photo_mode || snapshot.hud.mode_panel.photo_mode;
    frame.safe_zones = snapshot.hud.safe_zones;

    if (visibility_.show_fps && !photo) {
        frame.fps = snapshot.hud.fps;
    }
    if (visibility_.show_status && !photo) {
        frame.status_state = to_status_state(snapshot.session.connection);
        frame.status_line = build_status_line(snapshot, tr);
    }

    // Ingest snapshot and chat messages into history and announcer independently of toast visibility/photo mode.
    const std::size_t max_toast_count = visibility_.compact ? 2u : 6u;
    std::vector<HudToast> active_snap_toasts;
    active_snap_toasts.reserve(snapshot.hud.toasts.size());
    std::map<std::string, int> curr_snap_counts;
    for (const HudToast& t : snapshot.hud.toasts) {
        const float dur = custom_message_duration_ ? message_duration_sec_
                                                   : (t.duration_sec > 0.01f ? t.duration_sec : 10.0f);
        if (t.age_sec < dur) {
            HudToast copy = t;
            copy.duration_sec = dur;
            const std::string key = make_toast_key(copy);
            if (!key.empty()) {
                const int seen_count = ++curr_snap_counts[key];
                const auto prev_it = last_snapshot_toast_counts_.find(key);
                const int prev_count = (prev_it != last_snapshot_toast_counts_.end()) ? prev_it->second : 0;
                if (seen_count > prev_count) {
                    record_recent_internal(copy, frame.time_sec - copy.age_sec);
                }
            }
            active_snap_toasts.push_back(std::move(copy));
        }
    }
    last_snapshot_toast_counts_ = std::move(curr_snap_counts);
    std::vector<HudToast> active_chat_toasts;
    if (chat != nullptr) {
        const float dur_override = custom_message_duration_ ? message_duration_sec_ : -1.0f;
        const std::vector<HudToast> chat_toasts =
            chat->active_toasts(frame.time_sec, max_toast_count, dur_override);
        active_chat_toasts.reserve(chat_toasts.size());
        for (const HudToast& t : chat_toasts) {
            const float dur = custom_message_duration_ ? message_duration_sec_ : t.duration_sec;
            if (t.age_sec < dur) {
                HudToast copy = t;
                copy.duration_sec = dur;
                const std::string key = make_toast_key(copy);
                const float created = frame.time_sec - copy.age_sec;
                bool already_seen = false;
                for (const SeenChatToast& seen : seen_chat_toasts_) {
                    if (seen.key == key && std::fabs(seen.created_sec - created) < 0.5f) {
                        already_seen = true;
                        break;
                    }
                }
                if (!already_seen && !key.empty()) {
                    seen_chat_toasts_.push_back(SeenChatToast{key, created});
                    while (seen_chat_toasts_.size() > kMaxRecentMessages * 2u) {
                        seen_chat_toasts_.pop_front();
                    }
                    record_recent_internal(copy, created);
                }
                active_chat_toasts.push_back(std::move(copy));
            }
        }
    }
    if (visibility_.show_toasts && !photo) {
        std::vector<HudToast> merged;
        merged.reserve(active_snap_toasts.size() + active_chat_toasts.size() + local_toasts_.size());
        for (HudToast& t : active_snap_toasts) merged.push_back(std::move(t));
        for (HudToast& t : active_chat_toasts) merged.push_back(std::move(t));
        for (const StoredToast& st : local_toasts_) {
            const float age = std::max(0.0f, frame.time_sec - st.created_sec);
            const float dur = custom_message_duration_ ? message_duration_sec_ : st.toast.duration_sec;
            if (age < dur) {
                HudToast copy = st.toast;
                copy.age_sec = age;
                copy.duration_sec = dur;
                merged.push_back(std::move(copy));
            }
        }
        const std::size_t keep = std::min(merged.size(), max_toast_count);
        const std::size_t start = merged.size() - keep;
        frame.toasts.assign(merged.begin() + static_cast<std::ptrdiff_t>(start), merged.end());
    }

    ModeHudPanel panel = snapshot.hud.mode_panel;
    panel.photo_mode = photo;
    if (!visibility_.show_mode_card) {
        panel.title.clear();
        panel.subtitle.clear();
        panel.role_banner.clear();
        panel.progress_fraction = -1.0f;
        panel.progress_label.clear();
        panel.scoreboard_lines.clear();
    } else if (visibility_.compact) {
        panel.subtitle.clear();
        panel.scoreboard_lines.clear();
    }
    if (!visibility_.show_center_alert) {
        panel.center_alert.clear();
    }
    if (!visibility_.show_hotkeys || visibility_.compact || photo) {
        panel.hotkey_strip.clear();
    }
    if (!visibility_.show_radar || photo) {
        panel.show_radar = false;
    }
    if (!visibility_.show_crosshair || photo) {
        panel.crosshair = 0;
        panel.crosshair_fill = 0.0f;
    }
    frame.mode_panel = std::move(panel);

    if (roster_open_ && visibility_.show_roster && !photo) {
        build_roster_lines(snapshot.session, snapshot.hud.roster_title, tr, chat, frame.roster_lines,
                           frame.local_roster_index);
    }

    if (chat != nullptr) {
        frame.chat_overlay = chat->build_chat_state(snapshot, bindings);
    } else {
        frame.chat_overlay = snapshot.hud.chat;
    }

    if (visibility_.show_custom_panels) {
        frame.custom_panels = custom_panels;
    }

    return frame;
}

} // namespace psynet_ui
