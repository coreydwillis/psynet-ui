#include "psynet_ui/chat_console.h"

#include "psynet_ui/font.h"
#include "psynet_ui/strings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

bool is_ascii_word_char(unsigned char c) noexcept {
    return std::isalnum(c) != 0;
}

unsigned char ascii_lower_byte(unsigned char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c;
}

std::string to_ascii_lower(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(ascii_lower_byte(static_cast<unsigned char>(ch))));
    }
    return out;
}

bool starts_with_ci(std::string_view text, std::string_view prefix) noexcept {
    if (text.size() < prefix.size()) return false;
    for (std::size_t i = 0u; i < prefix.size(); ++i) {
        if (ascii_lower_byte(static_cast<unsigned char>(text[i])) !=
            ascii_lower_byte(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

std::string trim_ascii_spaces(std::string_view text) {
    std::size_t b = 0u;
    std::size_t e = text.size();
    while (b < e && (text[b] == ' ' || text[b] == '\t' || text[b] == '\r' || text[b] == '\n')) ++b;
    while (e > b && (text[e - 1u] == ' ' || text[e - 1u] == '\t' || text[e - 1u] == '\r' || text[e - 1u] == '\n')) --e;
    return std::string(text.substr(b, e - b));
}

bool is_builtin_secret_name(std::string_view lower_cmd) noexcept {
    return lower_cmd == "password" || lower_cmd == "pass";
}

bool is_help_name(std::string_view lower_cmd) noexcept {
    return lower_cmd == "help";
}

bool matches_word_at(std::string_view text, std::size_t pos, std::string_view word) noexcept {
    if (pos + word.size() > text.size()) return false;
    const bool left_ok = (pos == 0u) || !is_ascii_word_char(static_cast<unsigned char>(text[pos - 1u]));
    const bool right_ok =
        (pos + word.size() == text.size()) || !is_ascii_word_char(static_cast<unsigned char>(text[pos + word.size()]));
    if (!left_ok || !right_ok) return false;
    for (std::size_t j = 0u; j < word.size(); ++j) {
        if (ascii_lower_byte(static_cast<unsigned char>(text[pos + j])) !=
            ascii_lower_byte(static_cast<unsigned char>(word[j]))) {
            return false;
        }
    }
    return true;
}

std::size_t secret_arg_byte_offset(std::string_view line, int secret_arg_index) noexcept {
    if (secret_arg_index < 0) return line.size();
    std::size_t pos = 0u;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size() || line[pos] != '/') return line.size();
    // Skip command token.
    while (pos < line.size() && line[pos] != ' ' && line[pos] != '\t') ++pos;
    // Advance past whitespace to arg 0.
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size()) return line.size();

    for (int ai = 0; ai < secret_arg_index; ++ai) {
        while (pos < line.size() && line[pos] != ' ' && line[pos] != '\t') ++pos;
        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
        if (pos >= line.size()) return line.size();
    }
    return pos;
}

bool contains_id(const std::vector<std::string>& ids, const std::string& target) {
    return std::find(ids.begin(), ids.end(), target) != ids.end();
}

} // namespace

std::string sanitize_chat_line(std::string_view raw, std::size_t max_bytes) {
    if (max_bytes == 0u || raw.empty()) return {};
    const std::string valid = sanitize_utf8(raw);
    std::string out;
    out.reserve(std::min(valid.size(), max_bytes));
    bool pending_space = false;
    std::size_t pos = 0u;
    while (pos < valid.size()) {
        const Utf8Step step = decode_utf8_next(valid, pos);
        const std::size_t cp_len = step.next - pos;
        const std::uint32_t cp = step.codepoint;
        pos = step.next;

        if (cp < 0x20u || cp == 0x7Fu || (cp >= 0x80u && cp <= 0x9Fu) || cp == ' ' || cp == '\t') {
            if (!out.empty()) pending_space = true;
            continue;
        }
        if (is_bidi_control(cp) || is_zero_width_or_invisible(cp)) {
            continue;
        }
        if (pending_space) {
            if (out.size() + 1u + cp_len > max_bytes) break;
            out.push_back(' ');
            pending_space = false;
        }
        if (out.size() + cp_len > max_bytes) break;
        out.append(valid.data() + (pos - cp_len), cp_len);
    }
    return out;
}

bool chat_contains_blocked_word(std::string_view text, const std::vector<std::string>& words) {
    if (text.empty() || words.empty()) return false;
    for (const std::string& word : words) {
        if (word.empty() || word.size() > text.size()) continue;
        for (std::size_t i = 0u; i + word.size() <= text.size(); ++i) {
            if (matches_word_at(text, i, word)) return true;
        }
    }
    return false;
}

int chat_mask_blocked_words(std::string& text, const std::vector<std::string>& words) {
    if (text.empty() || words.empty()) return 0;
    int masked = 0;
    for (const std::string& word : words) {
        if (word.empty() || word.size() > text.size()) continue;
        for (std::size_t i = 0u; i + word.size() <= text.size(); ++i) {
            if (matches_word_at(text, i, word)) {
                text.replace(i, word.size(), word.size(), '*');
                ++masked;
                i += word.size() - 1u;
            }
        }
    }
    return masked;
}

ChatFilterResult apply_chat_word_filter(std::string_view text, const ChatWordFilter& filter) {
    ChatFilterResult res;
    res.text = std::string(text);

    if (filter.mode != ChatWordFilterMode::Off && !filter.blocked_words.empty()) {
        if (filter.mode == ChatWordFilterMode::Block) {
            if (chat_contains_blocked_word(res.text, filter.blocked_words)) {
                res.allowed = false;
                res.text.clear();
                return res;
            }
        } else if (filter.mode == ChatWordFilterMode::Mask) {
            const int count = chat_mask_blocked_words(res.text, filter.blocked_words);
            if (count > 0) {
                res.modified = true;
                res.masked_count = count;
            }
        }
    }

    if (filter.custom_filter != nullptr) {
        std::string custom_out;
        if (!filter.custom_filter(res.text, custom_out, filter.custom_user_data)) {
            res.allowed = false;
            res.text.clear();
            return res;
        }
        if (!custom_out.empty() && custom_out != res.text) {
            res.text = std::move(custom_out);
            res.modified = true;
        }
    }
    return res;
}

bool SlashCommandDef::has_secret_arg() const noexcept {
    if (secret_args) return true;
    for (const SlashCommandArg& arg : args) {
        if (arg.kind == SlashArgKind::Password) return true;
    }
    return false;
}

int SlashCommandDef::first_secret_arg_index() const noexcept {
    if (secret_args) return 0;
    for (std::size_t i = 0u; i < args.size(); ++i) {
        if (args[i].kind == SlashArgKind::Password) return static_cast<int>(i);
    }
    return -1;
}

bool SlashCommandRegistry::register_command(SlashCommandDef def) {
    std::string raw = trim_ascii_spaces(def.name);
    if (!raw.empty() && raw[0] == '/') raw.erase(raw.begin());
    def.name = to_ascii_lower(raw);
    if (def.name.empty() || is_help_name(def.name)) return false;
    for (char ch : def.name) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (std::isspace(u) != 0 || ch == '/') return false;
    }

    std::vector<std::string> clean_aliases;
    for (const std::string& a : def.aliases) {
        std::string ar = trim_ascii_spaces(a);
        if (!ar.empty() && ar[0] == '/') ar.erase(ar.begin());
        ar = to_ascii_lower(ar);
        if (ar.empty() || ar == def.name || is_help_name(ar)) continue;
        bool bad = false;
        for (char ch : ar) {
            if (std::isspace(static_cast<unsigned char>(ch)) != 0 || ch == '/') {
                bad = true;
                break;
            }
        }
        if (!bad && !contains_id(clean_aliases, ar)) clean_aliases.push_back(std::move(ar));
    }
    def.aliases = std::move(clean_aliases);

    for (SlashCommandDef& existing : commands_) {
        if (existing.name == def.name) {
            existing = std::move(def);
            return true;
        }
    }
    if (commands_.size() >= kMaxCommands) return false;
    commands_.push_back(std::move(def));
    return true;
}

bool SlashCommandRegistry::unregister_command(std::string_view name) {
    std::string clean = trim_ascii_spaces(name);
    if (!clean.empty() && clean[0] == '/') clean.erase(clean.begin());
    clean = to_ascii_lower(clean);
    auto it = std::find_if(commands_.begin(), commands_.end(),
                           [&](const SlashCommandDef& d) { return d.name == clean; });
    if (it == commands_.end()) return false;
    commands_.erase(it);
    return true;
}

void SlashCommandRegistry::clear() {
    commands_.clear();
}

const SlashCommandDef* SlashCommandRegistry::find(std::string_view name_or_alias) const {
    std::string clean = trim_ascii_spaces(name_or_alias);
    if (!clean.empty() && clean[0] == '/') clean.erase(clean.begin());
    clean = to_ascii_lower(clean);
    if (clean.empty()) return nullptr;
    for (const SlashCommandDef& def : commands_) {
        if (def.name == clean) return &def;
        if (contains_id(def.aliases, clean)) return &def;
    }
    return nullptr;
}

bool SlashCommandRegistry::is_secret_command(std::string_view name_or_alias) const {
    std::string clean = trim_ascii_spaces(name_or_alias);
    if (!clean.empty() && clean[0] == '/') clean.erase(clean.begin());
    clean = to_ascii_lower(clean);
    if (is_builtin_secret_name(clean)) return true;
    const SlashCommandDef* def = find(clean);
    return def != nullptr && def->has_secret_arg();
}

int SlashCommandRegistry::first_secret_arg_index(std::string_view name_or_alias) const {
    std::string clean = trim_ascii_spaces(name_or_alias);
    if (!clean.empty() && clean[0] == '/') clean.erase(clean.begin());
    clean = to_ascii_lower(clean);
    if (is_builtin_secret_name(clean)) return 0;
    const SlashCommandDef* def = find(clean);
    return def != nullptr ? def->first_secret_arg_index() : -1;
}

std::vector<const SlashCommandDef*> SlashCommandRegistry::visible_commands(bool is_host) const {
    std::vector<const SlashCommandDef*> out;
    out.reserve(commands_.size());
    for (const SlashCommandDef& def : commands_) {
        if (def.host_only && !is_host) continue;
        out.push_back(&def);
    }
    std::sort(out.begin(), out.end(),
              [](const SlashCommandDef* a, const SlashCommandDef* b) { return a->name < b->name; });
    return out;
}

std::string SlashCommandRegistry::format_usage(const SlashCommandDef& def) const {
    std::string out = "/" + def.name;
    for (const SlashCommandArg& arg : def.args) {
        out.push_back(' ');
        out.push_back(arg.required ? '<' : '[');
        out.append(arg.name.empty() ? "arg" : arg.name);
        out.push_back(arg.required ? '>' : ']');
    }
    return out;
}

ChatController::~ChatController() {
    wipe_input();
}

const StringCatalog& ChatController::effective_strings() const {
    return strings_ ? *strings_ : default_english_catalog();
}

void ChatController::wipe_input() noexcept {
    secure_wipe(input_);
    secure_wipe(saved_draft_);
    cursor_byte_ = 0u;
    limit_warning_active_ = false;
}

void ChatController::close_internal() noexcept {
    open_ = false;
    wipe_input();
    history_cursor_ = -1;
    reset_tab_cycle();
    keyboard_.reset();
}

void ChatController::set_open(bool open, bool command_mode) {
    if (!open) {
        close_internal();
        return;
    }
    open_ = true;
    wipe_input();
    history_cursor_ = -1;
    reset_tab_cycle();
    keyboard_.reset();
    if (command_mode) {
        input_ = "/";
        cursor_byte_ = 1u;
    }
    input_processor_.reset();
}

void ChatController::reset_tab_cycle() {
    tab_active_ = false;
    tab_index_ = 0u;
    tab_token_start_ = 0u;
    tab_candidates_.clear();
}

void ChatController::push_history(const std::string& entry) {
    if (entry.empty() || config_.max_history == 0u) return;
    if (!history_.empty() && history_.back() == entry) return;
    history_.push_back(entry);
    while (history_.size() > config_.max_history) {
        history_.erase(history_.begin());
    }
}

void ChatController::push_entry_bounded(ChatMessageEntry entry) {
    if (config_.max_recent_messages == 0u) return;
    messages_.push_back(std::move(entry));
    while (messages_.size() > config_.max_recent_messages) {
        messages_.pop_front();
    }
}

void ChatController::mute_player(const std::string& player_id) {
    if (player_id.empty()) return;
    if (!contains_id(muted_ids_, player_id)) muted_ids_.push_back(player_id);
}

void ChatController::unmute_player(const std::string& player_id) {
    auto it = std::find(muted_ids_.begin(), muted_ids_.end(), player_id);
    if (it != muted_ids_.end()) muted_ids_.erase(it);
}

bool ChatController::is_player_muted(const std::string& player_id, const SessionSnapshot* session) const {
    if (player_id.empty()) return false;
    if (contains_id(muted_ids_, player_id)) return true;
    if (session != nullptr && contains_id(session->muted_player_ids, player_id)) return true;
    return false;
}

void ChatController::clear_muted_players() {
    muted_ids_.clear();
}

ChatIngestResult ChatController::push_player_message(const std::string& sender_id, const std::string& sender_name,
                                                     const std::string& text, MessageKind kind, float time_sec,
                                                     const SessionSnapshot* session) {
    if (is_player_muted(sender_id, session)) return ChatIngestResult::Muted;
    const std::string clean_text = sanitize_untrusted_message(text);
    if (clean_text.empty()) return ChatIngestResult::Empty;

    const ChatFilterResult filtered = apply_chat_word_filter(clean_text, word_filter_);
    if (!filtered.allowed) return ChatIngestResult::BlockedByFilter;
    if (filtered.text.empty()) return ChatIngestResult::Empty;

    const StringCatalog& tr = effective_strings();
    ChatMessageEntry entry;
    entry.sender_id = sender_id;
    entry.sender = sanitize_player_name(sender_name);
    if (entry.sender.empty()) {
        entry.sender = tr.get(str_id::kChatSenderDefault);
    }
    // Anti-spoofing: player messages may never masquerade as Info/Alert/Event/JoinLeave.
    entry.kind = (kind == MessageKind::Whisper) ? MessageKind::Whisper : MessageKind::Chat;
    entry.text = filtered.text;
    entry.timestamp_sec = std::isfinite(time_sec) ? time_sec : 0.0f;
    entry.duration_sec = config_.toast_duration_sec;
    entry.show_as_toast = true;
    push_entry_bounded(std::move(entry));
    return ChatIngestResult::Accepted;
}

void ChatController::push_system_message(const std::string& text, MessageKind kind, float time_sec,
                                         bool show_as_toast) {
    const std::string clean_text = sanitize_untrusted_message(text);
    if (clean_text.empty()) return;
    ChatMessageEntry entry;
    entry.sender.clear();
    entry.text = clean_text;
    entry.kind = kind;
    entry.timestamp_sec = std::isfinite(time_sec) ? time_sec : 0.0f;
    entry.duration_sec = config_.toast_duration_sec;
    entry.show_as_toast = show_as_toast;
    push_entry_bounded(std::move(entry));
}

std::vector<HudToast> ChatController::active_toasts(float current_time_sec, std::size_t max_count,
                                                    float duration_override_sec) const {
    std::vector<HudToast> out;
    if (max_count == 0u) return out;
    const float now = std::isfinite(current_time_sec) ? current_time_sec : 0.0f;
    const bool has_override = std::isfinite(duration_override_sec) && duration_override_sec > 0.01f;
    for (auto it = messages_.rbegin(); it != messages_.rend() && out.size() < max_count; ++it) {
        if (!it->show_as_toast) continue;
        const float dur = has_override ? duration_override_sec
                                       : (it->duration_sec > 0.01f ? it->duration_sec : 10.0f);
        const float age = std::max(0.0f, now - it->timestamp_sec);
        if (age >= dur) continue;
        HudToast t;
        t.text = it->text;
        t.kind = it->kind;
        t.age_sec = age;
        t.duration_sec = dur;
        t.sender = it->sender;
        out.push_back(std::move(t));
    }
    std::reverse(out.begin(), out.end());
    return out;
}

bool ChatController::insert_utf8_at_cursor(std::string_view text) {
    if (text.empty()) return false;
    const std::string clean = sanitize_utf8(text);
    bool hit_limit = false;
    std::size_t pos = 0u;
    std::string accepted;
    while (pos < clean.size()) {
        const Utf8Step step = decode_utf8_next(clean, pos);
        const std::size_t len = step.next - pos;
        const std::uint32_t cp = step.codepoint;
        pos = step.next;
        if (cp < 0x20u || cp == 0x7Fu || (cp >= 0x80u && cp <= 0x9Fu) || is_bidi_control(cp)) {
            continue;
        }
        if (input_.size() + accepted.size() + len > config_.max_message_bytes) {
            hit_limit = true;
            break;
        }
        accepted.append(clean.data() + (pos - len), len);
    }
    if (!accepted.empty()) {
        cursor_byte_ = std::min(cursor_byte_, input_.size());
        input_.insert(cursor_byte_, accepted);
        cursor_byte_ += accepted.size();
        history_cursor_ = -1;
        reset_tab_cycle();
    }
    if (hit_limit) {
        limit_warning_active_ = true;
    } else if (input_.size() < config_.max_message_bytes) {
        limit_warning_active_ = false;
    }
    return hit_limit;
}

void ChatController::move_cursor_left() noexcept {
    cursor_byte_ = utf8_prev_boundary(input_, std::min(cursor_byte_, input_.size()));
}

void ChatController::move_cursor_right() noexcept {
    cursor_byte_ = utf8_next_boundary(input_, std::min(cursor_byte_, input_.size()));
}

void ChatController::erase_before_cursor() noexcept {
    if (cursor_byte_ == 0u || input_.empty()) return;
    cursor_byte_ = std::min(cursor_byte_, input_.size());
    const std::size_t prev = utf8_prev_boundary(input_, cursor_byte_);
    input_.erase(prev, cursor_byte_ - prev);
    cursor_byte_ = prev;
    if (input_.size() < config_.max_message_bytes) limit_warning_active_ = false;
    reset_tab_cycle();
}

void ChatController::erase_at_cursor() noexcept {
    if (cursor_byte_ >= input_.size()) return;
    const std::size_t next = utf8_next_boundary(input_, cursor_byte_);
    input_.erase(cursor_byte_, next - cursor_byte_);
    if (input_.size() < config_.max_message_bytes) limit_warning_active_ = false;
    reset_tab_cycle();
}

bool ChatController::is_rate_limited(float time_sec) {
    if (config_.rate_limit_max_messages <= 0) return false;
    const float window = std::max(0.1f, config_.rate_limit_window_sec);
    const float now = std::isfinite(time_sec) ? time_sec : 0.0f;
    while (!recent_send_times_.empty() && (now - recent_send_times_.front()) >= window) {
        recent_send_times_.pop_front();
    }
    return static_cast<int>(recent_send_times_.size()) >= config_.rate_limit_max_messages;
}

void ChatController::parse_command_line(std::string_view line, std::string& out_cmd, std::string& out_args) const {
    out_cmd.clear();
    out_args.clear();
    std::string trimmed = trim_ascii_spaces(line);
    if (trimmed.empty() || trimmed[0] != '/') return;
    const std::size_t space = trimmed.find_first_of(" \t");
    if (space == std::string::npos) {
        out_cmd = to_ascii_lower(trimmed.substr(1u));
        return;
    }
    out_cmd = to_ascii_lower(trimmed.substr(1u, space - 1u));
    std::size_t arg_start = space;
    while (arg_start < trimmed.size() && (trimmed[arg_start] == ' ' || trimmed[arg_start] == '\t')) ++arg_start;
    out_args = trimmed.substr(arg_start);
}

void ChatController::handle_help_command(std::string_view raw_args, bool is_host, float time_sec) {
    const StringCatalog& tr = effective_strings();
    const std::string topic = to_ascii_lower(trim_ascii_spaces(raw_args));
    if (!topic.empty()) {
        std::string clean_topic = topic;
        if (!clean_topic.empty() && clean_topic[0] == '/') clean_topic.erase(clean_topic.begin());
        if (is_help_name(clean_topic)) {
            push_system_message(
                tr.format(str_id::kChatHelpDetail, {{"usage", "/help"}, {"help", tr.get(str_id::kChatHelpBuiltin)}}),
                MessageKind::Info, time_sec, true);
            return;
        }
        const SlashCommandDef* def = commands_.find(clean_topic);
        if (def == nullptr) {
            push_system_message(tr.format(str_id::kChatErrorUnknownCommand, {{"cmd", clean_topic}}),
                                MessageKind::Alert, time_sec, true);
            return;
        }
        if (def->host_only && !is_host) {
            push_system_message(tr.format(str_id::kChatErrorHostOnly, {{"cmd", def->name}}), MessageKind::Alert,
                                time_sec, true);
            return;
        }
        const std::string usage = commands_.format_usage(*def);
        if (def->help_text.empty()) {
            push_system_message(tr.format(str_id::kChatHelpDetailNoDesc, {{"usage", usage}}), MessageKind::Info,
                                time_sec, true);
        } else {
            push_system_message(tr.format(str_id::kChatHelpDetail, {{"usage", usage}, {"help", def->help_text}}),
                                MessageKind::Info, time_sec, true);
        }
        return;
    }

    const std::vector<const SlashCommandDef*> vis = commands_.visible_commands(is_host);
    if (vis.empty()) {
        push_system_message(tr.format(str_id::kChatHelpHeader, {{"commands", "/help"}}), MessageKind::Info, time_sec,
                            true);
        return;
    }
    std::string list = "/help";
    for (const SlashCommandDef* def : vis) {
        list += ", /" + def->name;
    }
    push_system_message(tr.format(str_id::kChatHelpHeader, {{"commands", list}}), MessageKind::Info, time_sec, true);
}

void ChatController::report_action_failure(const ActionStatus& st, bool is_secret, bool is_command, float time_sec) {
    if (st.state != ActionResultState::Failed && st.state != ActionResultState::Denied) return;
    const StringCatalog& tr = effective_strings();
    std::string msg;
    if (!st.error_code.empty()) {
        msg = tr.server_error_text(st.error_code);
    } else if (!is_secret && !st.message.empty()) {
        msg = sanitize_untrusted_message(st.message);
    } else {
        msg = tr.get(is_command ? str_id::kChatErrorCommandFailed : str_id::kChatErrorSendFailed);
    }
    push_system_message(msg, MessageKind::Alert, time_sec, true);
}

void ChatController::sync_action_updates(const OverlayHostSnapshot& snapshot, float time_sec) {
    if (snapshot.action_updates.empty() || pending_actions_.empty()) return;
    for (const ActionStatus& st : snapshot.action_updates) {
        if (st.request_id == 0u || st.state == ActionResultState::Pending) continue;
        auto it = std::find_if(pending_actions_.begin(), pending_actions_.end(),
                               [&](const PendingAction& p) { return p.request_id == st.request_id; });
        if (it == pending_actions_.end()) continue;
        const PendingAction pending = *it;
        pending_actions_.erase(it);
        if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
            report_action_failure(st, pending.is_secret, pending.is_command, time_sec);
        }
    }
}

std::vector<std::string> ChatController::gather_completions(std::string_view text, const SessionSnapshot& session,
                                                            std::size_t& out_token_start) const {
    out_token_start = 0u;
    std::vector<std::string> out;
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos || text[first] != '/') return out;

    const std::size_t first_space = text.find_first_of(" \t", first);
    if (first_space == std::string_view::npos) {
        out_token_start = first;
        const std::string prefix = to_ascii_lower(text.substr(first));
        if (starts_with_ci("/help", prefix)) out.push_back("/help");
        for (const SlashCommandDef* def : commands_.visible_commands(session.is_host)) {
            const std::string cand = "/" + def->name;
            if (starts_with_ci(cand, prefix)) out.push_back(cand);
        }
        return out;
    }

    std::string cmd;
    std::string dummy_args;
    parse_command_line(text, cmd, dummy_args);
    if (commands_.is_secret_command(cmd)) {
        return out;
    }

    // Count completed args and find start of the active token.
    std::size_t pos = first_space;
    int arg_index = 0;
    while (pos < text.size()) {
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t')) ++pos;
        if (pos == text.size()) {
            out_token_start = pos;
            break;
        }
        const std::size_t tok_start = pos;
        while (pos < text.size() && text[pos] != ' ' && text[pos] != '\t') ++pos;
        if (pos == text.size()) {
            out_token_start = tok_start;
            break;
        }
        ++arg_index;
    }
    const std::string prefix = to_ascii_lower(text.substr(out_token_start));

    if (is_help_name(cmd) && arg_index == 0) {
        for (const SlashCommandDef* def : commands_.visible_commands(session.is_host)) {
            if (starts_with_ci(def->name, prefix)) out.push_back(def->name);
        }
        return out;
    }

    const SlashCommandDef* def = commands_.find(cmd);
    if (def == nullptr || (def->host_only && !session.is_host)) return out;
    if (arg_index < 0 || static_cast<std::size_t>(arg_index) >= def->args.size()) return out;

    const SlashCommandArg& arg = def->args[static_cast<std::size_t>(arg_index)];
    if (arg.kind == SlashArgKind::Password) return out;

    if (arg.kind == SlashArgKind::PlayerName) {
        for (const PlayerEntry& p : session.players) {
            const std::string pname = sanitize_player_name(p.name);
            if (!pname.empty() && starts_with_ci(pname, prefix) && !contains_id(out, pname)) {
                out.push_back(pname);
            }
        }
    } else if (arg.kind == SlashArgKind::Choice) {
        for (const std::string& choice : arg.choices) {
            if (!choice.empty() && starts_with_ci(choice, prefix) && !contains_id(out, choice)) {
                out.push_back(choice);
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string ChatController::mask_input_for_display(std::size_t& out_cursor_mapped, bool& out_secret) const {
    out_secret = false;
    out_cursor_mapped = cursor_byte_;
    const std::size_t first = input_.find_first_not_of(" \t");
    if (first == std::string::npos || input_[first] != '/') return input_;

    std::string cmd;
    std::string dummy_args;
    parse_command_line(input_, cmd, dummy_args);
    const int secret_idx = commands_.first_secret_arg_index(cmd);
    if (secret_idx < 0) return input_;

    out_secret = true;
    const std::size_t mask_start = secret_arg_byte_offset(input_, secret_idx);
    if (mask_start >= input_.size()) {
        out_cursor_mapped = std::min(cursor_byte_, input_.size());
        return input_;
    }

    const std::string_view prefix(input_.data(), mask_start);
    const std::string_view secret_tail(input_.data() + mask_start, input_.size() - mask_start);
    const std::size_t star_count = utf8_codepoint_count(std::string(secret_tail));
    std::string masked(prefix);
    masked.append(star_count, '*');

    if (cursor_byte_ <= mask_start) {
        out_cursor_mapped = cursor_byte_;
    } else {
        const std::size_t clamped = std::min(cursor_byte_, input_.size());
        out_cursor_mapped = mask_start + utf8_codepoint_count(input_.substr(mask_start, clamped - mask_start));
    }
    return masked;
}

ChatStepResult ChatController::handle_input(const InputFrame& frame, float time_sec,
                                            const OverlayHostSnapshot& snapshot, IOverlayHost* host,
                                            const InputBindings& bindings) {
    ChatStepResult res;
    sync_action_updates(snapshot, time_sec);
    device_tracker_.update(frame);

    const bool alt_held = frame.keys.down(PhysicalKey::AltLeft) || frame.keys.down(PhysicalKey::AltRight);
    const bool slash_pressed = !alt_held && frame.keys.down(PhysicalKey::Slash) && !prev_keys_.down(PhysicalKey::Slash);
    const bool tab_pressed = frame.keys.down(PhysicalKey::Tab) && !prev_keys_.down(PhysicalKey::Tab);
    const bool home_pressed = frame.keys.down(PhysicalKey::Home) && !prev_keys_.down(PhysicalKey::Home);
    const bool end_pressed = frame.keys.down(PhysicalKey::End) && !prev_keys_.down(PhysicalKey::End);

    const ProcessedInput proc = input_processor_.process(frame, open_, open_, bindings);

    if (!open_) {
        if (frame.focused && !frame.game_menu_open) {
            if (proc.is_triggered(UiAction::ToggleChat)) {
                set_open(true, false);
            } else if (config_.allow_slash_open && slash_pressed) {
                set_open(true, true);
            }
        }
        prev_keys_ = frame.keys;
        prev_pad_ = frame.pad_buttons;
        res.open = open_;
        res.hide_input_from_game = open_;
        return res;
    }

    if (!frame.focused || frame.game_menu_open || proc.is_triggered(UiAction::Back) ||
        proc.is_triggered(UiAction::ToggleChat)) {
        close_internal();
        res.cancelled = true;
        prev_keys_ = frame.keys;
        prev_pad_ = frame.pad_buttons;
        return res;
    }

    const bool pad_types = device_tracker_.device() == InputDevice::Gamepad;
    const bool sk_active = pad_types && !frame.system_keyboard_available;
    bool sk_done = false;
    if (pad_types) {
        if (frame.system_keyboard_available) {
            res.request_system_keyboard = true;
        } else {
            const float dt = (std::isfinite(frame.dt_sec) && frame.dt_sec > 0.0f) ? frame.dt_sec : 0.0f;
            const ScreenKeyboard::Result sk = keyboard_.tick(frame.pad_buttons, prev_pad_, dt);
            if (sk.erase) erase_before_cursor();
            if (!sk.text.empty()) {
                if (insert_utf8_at_cursor(sk.text)) res.hit_byte_limit = true;
            } else if (sk.typed != 0) {
                if (insert_utf8_at_cursor(std::string_view(&sk.typed, 1u))) res.hit_byte_limit = true;
            }
            sk_done = sk.done;
        }
    } else {
        keyboard_.reset();
    }

    const bool kbd_enter = frame.keys.down(PhysicalKey::Enter) && !prev_keys_.down(PhysicalKey::Enter);
    const bool submit = sk_active ? (sk_done || kbd_enter) : (proc.is_triggered(UiAction::Confirm) || sk_done);
    if (submit) {
        std::string trimmed = trim_ascii_spaces(input_);
        if (trimmed.empty()) {
            secure_wipe(trimmed);
            close_internal();
            res.cancelled = true;
            prev_keys_ = frame.keys;
            prev_pad_ = frame.pad_buttons;
            return res;
        }

        if (trimmed[0] == '/') {
            std::string cmd;
            std::string raw_args;
            parse_command_line(trimmed, cmd, raw_args);
            const bool is_secret = commands_.is_secret_command(cmd);
            if (is_help_name(cmd)) {
                handle_help_command(raw_args, snapshot.session.is_host, time_sec);
                push_history(trimmed);
                res.submitted = true;
                secure_wipe(raw_args);
                secure_wipe(trimmed);
                close_internal();
                prev_keys_ = frame.keys;
                prev_pad_ = frame.pad_buttons;
                return res;
            }
            const SlashCommandDef* def = commands_.find(cmd);
            if (def == nullptr) {
                const StringCatalog& tr = effective_strings();
                push_system_message(tr.format(str_id::kChatErrorUnknownCommand, {{"cmd", cmd}}), MessageKind::Alert,
                                    time_sec, true);
                res.blocked_local = true;
                secure_wipe(raw_args);
                secure_wipe(trimmed);
                close_internal();
                prev_keys_ = frame.keys;
                prev_pad_ = frame.pad_buttons;
                return res;
            }
            if (def->host_only && !snapshot.session.is_host) {
                const StringCatalog& tr = effective_strings();
                push_system_message(tr.format(str_id::kChatErrorHostOnly, {{"cmd", def->name}}), MessageKind::Alert,
                                    time_sec, true);
                res.blocked_local = true;
                secure_wipe(raw_args);
                secure_wipe(trimmed);
                close_internal();
                prev_keys_ = frame.keys;
                prev_pad_ = frame.pad_buttons;
                return res;
            }

            if (!is_secret) {
                push_history(trimmed);
            }
            OverlayAction act;
            act.request_id = next_request_id_++;
            act.kind = OverlayActionKind::RunSlashCommand;
            act.action_id = def->name;
            act.arg = raw_args;
            res.submitted = true;
            if (host != nullptr) {
                ActionStatus st = host->dispatch(act);
                if (st.request_id == 0u) st.request_id = act.request_id;
                if (st.action_id.empty()) st.action_id = act.action_id;
                if (st.state == ActionResultState::Pending) {
                    pending_actions_.push_back(PendingAction{st.request_id, is_secret, true});
                } else if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
                    report_action_failure(st, is_secret, true, time_sec);
                }
                res.dispatched_status = std::move(st);
            }
            if (is_secret) {
                res.dispatched_action.request_id = act.request_id;
                res.dispatched_action.kind = act.kind;
                res.dispatched_action.action_id = act.action_id;
            } else {
                res.dispatched_action = act;
            }
            secure_wipe(act.arg);
            secure_wipe(raw_args);
            secure_wipe(trimmed);
            close_internal();
            prev_keys_ = frame.keys;
            prev_pad_ = frame.pad_buttons;
            return res;
        }

        const std::string clean_line = sanitize_chat_line(trimmed, config_.max_message_bytes);
        secure_wipe(trimmed);
        if (clean_line.empty()) {
            close_internal();
            res.cancelled = true;
            prev_keys_ = frame.keys;
            prev_pad_ = frame.pad_buttons;
            return res;
        }
        if (is_rate_limited(time_sec)) {
            push_system_message(effective_strings().get(str_id::kChatErrorRateLimited), MessageKind::Alert, time_sec,
                                true);
            res.blocked_local = true;
            close_internal();
            prev_keys_ = frame.keys;
            prev_pad_ = frame.pad_buttons;
            return res;
        }
        const ChatFilterResult filtered = apply_chat_word_filter(clean_line, word_filter_);
        if (!filtered.allowed) {
            push_system_message(effective_strings().get(str_id::kChatErrorFiltered), MessageKind::Alert, time_sec,
                                true);
            res.blocked_local = true;
            close_internal();
            prev_keys_ = frame.keys;
            prev_pad_ = frame.pad_buttons;
            return res;
        }

        push_history(filtered.text);
        recent_send_times_.push_back(std::isfinite(time_sec) ? time_sec : 0.0f);
        OverlayAction act;
        act.request_id = next_request_id_++;
        act.kind = OverlayActionKind::SendChat;
        act.action_id = "chat.send";
        act.arg = filtered.text;
        res.submitted = true;
        res.dispatched_action = act;
        if (host != nullptr) {
            ActionStatus st = host->dispatch(act);
            if (st.request_id == 0u) st.request_id = act.request_id;
            if (st.action_id.empty()) st.action_id = act.action_id;
            if (st.state == ActionResultState::Pending) {
                pending_actions_.push_back(PendingAction{st.request_id, false, false});
            } else if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
                report_action_failure(st, false, false, time_sec);
            }
            res.dispatched_status = std::move(st);
        }
        close_internal();
        prev_keys_ = frame.keys;
        prev_pad_ = frame.pad_buttons;
        return res;
    }

    const std::size_t first_non_ws = input_.find_first_not_of(" \t");
    const bool is_slash_input = (first_non_ws != std::string::npos && input_[first_non_ws] == '/');
    const bool nav_up = sk_active ? (frame.keys.down(PhysicalKey::ArrowUp) && !prev_keys_.down(PhysicalKey::ArrowUp))
                                  : proc.is_triggered(UiAction::Up);
    const bool nav_down =
        sk_active ? (frame.keys.down(PhysicalKey::ArrowDown) && !prev_keys_.down(PhysicalKey::ArrowDown))
                  : proc.is_triggered(UiAction::Down);
    const bool nav_left =
        sk_active ? (frame.keys.down(PhysicalKey::ArrowLeft) && !prev_keys_.down(PhysicalKey::ArrowLeft))
                  : proc.is_triggered(UiAction::Left);
    const bool nav_right =
        sk_active ? (frame.keys.down(PhysicalKey::ArrowRight) && !prev_keys_.down(PhysicalKey::ArrowRight))
                  : proc.is_triggered(UiAction::Right);

    if (tab_pressed && is_slash_input) {
        if (!tab_active_) {
            std::size_t tok_start = 0u;
            tab_candidates_ = gather_completions(input_, snapshot.session, tok_start);
            if (!tab_candidates_.empty()) {
                tab_active_ = true;
                tab_index_ = 0u;
                tab_token_start_ = tok_start;
            }
        } else if (!tab_candidates_.empty()) {
            tab_index_ = (tab_index_ + 1u) % tab_candidates_.size();
        }
        if (tab_active_ && !tab_candidates_.empty()) {
            const std::string& choice = tab_candidates_[tab_index_];
            const std::string prefix = input_.substr(0u, tab_token_start_);
            if (prefix.size() + choice.size() <= config_.max_message_bytes) {
                input_ = prefix + choice;
                cursor_byte_ = input_.size();
                history_cursor_ = -1;
            } else {
                limit_warning_active_ = true;
                res.hit_byte_limit = true;
            }
        }
    } else if (nav_up && !history_.empty()) {
        if (history_cursor_ < 0) {
            std::string cmd;
            std::string dummy;
            parse_command_line(input_, cmd, dummy);
            if (!commands_.is_secret_command(cmd)) {
                saved_draft_ = input_;
            } else {
                secure_wipe(saved_draft_);
            }
            history_cursor_ = static_cast<int>(history_.size()) - 1;
        } else if (history_cursor_ > 0) {
            --history_cursor_;
        }
        secure_wipe(input_);
        input_ = history_[static_cast<std::size_t>(history_cursor_)];
        cursor_byte_ = input_.size();
        limit_warning_active_ = false;
        reset_tab_cycle();
    } else if (nav_down && history_cursor_ >= 0) {
        secure_wipe(input_);
        if (history_cursor_ + 1 < static_cast<int>(history_.size())) {
            ++history_cursor_;
            input_ = history_[static_cast<std::size_t>(history_cursor_)];
        } else {
            history_cursor_ = -1;
            input_ = saved_draft_;
            secure_wipe(saved_draft_);
        }
        cursor_byte_ = input_.size();
        limit_warning_active_ = false;
        reset_tab_cycle();
    } else {
        if (nav_left) move_cursor_left();
        if (nav_right) move_cursor_right();
        if (home_pressed) cursor_byte_ = 0u;
        if (end_pressed) cursor_byte_ = input_.size();
        if (proc.is_triggered(UiAction::Backspace)) erase_before_cursor();
        if (proc.is_triggered(UiAction::Delete)) erase_at_cursor();
        if (proc.paste_triggered) {
            if (insert_utf8_at_cursor(proc.pasted_utf8)) res.hit_byte_limit = true;
        }
        if (!proc.typed_utf8.empty()) {
            if (insert_utf8_at_cursor(proc.typed_utf8)) res.hit_byte_limit = true;
        }
    }

    prev_keys_ = frame.keys;
    prev_pad_ = frame.pad_buttons;
    res.open = open_;
    res.hide_input_from_game = true;
    return res;
}

ChatOverlayState ChatController::build_chat_state(const OverlayHostSnapshot& snapshot,
                                                  const InputBindings& bindings) const {
    ChatOverlayState out;
    if (!open_) return out;

    const StringCatalog& tr = effective_strings();
    bool is_secret = false;
    std::size_t mapped_cursor = cursor_byte_;
    const std::size_t first_non_ws = input_.find_first_not_of(" \t");
    out.open = true;
    out.is_command_mode = first_non_ws != std::string::npos && input_[first_non_ws] == '/';
    out.input_text = mask_input_for_display(mapped_cursor, is_secret);
    out.cursor_pos = static_cast<int>(mapped_cursor);

    const std::string used_s = std::to_string(input_.size());
    const std::string max_s = std::to_string(config_.max_message_bytes);
    const std::size_t keep = std::min(config_.visible_recent_lines, messages_.size());
    const std::size_t start = messages_.size() - keep;
    for (std::size_t i = start; i < messages_.size(); ++i) {
        out.recent_lines.push_back(messages_[i].text);
        out.recent_kinds.push_back(messages_[i].kind);
        out.recent_senders.push_back(messages_[i].sender);
    }

    if (device_tracker_.device() == InputDevice::Gamepad) {
        out.hint_line =
            format_hint_template(ScreenKeyboard::hint_template(&tr), device_tracker_.device(),
                                 device_tracker_.gamepad_style(), bindings);
    } else if (is_secret) {
        out.hint_line = tr.get(str_id::kChatCommandSecretNote);
    } else if (limit_warning_active_) {
        out.hint_line = format_hint_template(
            tr.format(str_id::kChatHintLimit, {{"used", used_s}, {"max", max_s}}),
            device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
    } else if (out.is_command_mode && cursor_byte_ == input_.size()) {
        if (tab_active_ && !tab_candidates_.empty()) {
            const std::size_t total_c = tab_candidates_.size();
            const std::size_t chip_max = std::min<std::size_t>(5u, total_c);
            std::size_t win_s = 0u;
            if (total_c > chip_max && tab_index_ >= 2u) {
                win_s = std::min(tab_index_ - 2u, total_c - chip_max);
            }
            for (std::size_t ci = win_s; ci < win_s + chip_max; ++ci) {
                out.autocomplete_matches.push_back(tab_candidates_[ci]);
                if (ci == tab_index_) out.autocomplete_index = static_cast<int>(ci - win_s);
            }
            out.hint_line = format_hint_template(
                tr.format(str_id::kChatHintCompleteCycle,
                          {{"index", std::to_string(tab_index_ + 1u)},
                           {"total", std::to_string(total_c)},
                           {"used", used_s},
                           {"max", max_s}}),
                device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
        } else {
            std::size_t tok_start = 0u;
            const std::vector<std::string> matches = gather_completions(input_, snapshot.session, tok_start);
            if (!matches.empty()) {
                const std::string active_tok = input_.substr(tok_start);
                if (matches[0].size() > active_tok.size() && starts_with_ci(matches[0], active_tok)) {
                    out.ghost_suffix = matches[0].substr(active_tok.size());
                }
                const std::size_t chip_max = std::min<std::size_t>(5u, matches.size());
                for (std::size_t ci = 0u; ci < chip_max; ++ci) {
                    out.autocomplete_matches.push_back(matches[ci]);
                }
                out.autocomplete_index = 0;
                if (matches.size() == 1u) {
                    out.hint_line = format_hint_template(
                        tr.format(str_id::kChatHintCompleteOne,
                                  {{"match", matches[0]}, {"used", used_s}, {"max", max_s}}),
                        device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
                } else {
                    out.hint_line = format_hint_template(
                        tr.format(str_id::kChatHintCompleteMany,
                                  {{"match", matches[0]},
                                   {"more", std::to_string(matches.size() - 1u)},
                                   {"used", used_s},
                                   {"max", max_s}}),
                        device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
                }
            }
        }
    }

    if (out.hint_line.empty()) {
        out.hint_line = format_hint_template(
            tr.format(str_id::kChatHintBytes, {{"used", used_s}, {"max", max_s}}),
            device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
    }
    return out;
}

} // namespace psynet_ui
