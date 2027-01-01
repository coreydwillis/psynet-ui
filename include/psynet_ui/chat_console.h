#pragma once

// Headless chat console, UTF-8 byte-bounded line sanitizer, whole-word filter,
// and game-registered slash command registry with secret-argument masking.

#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/untrusted.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

class StringCatalog;

inline constexpr std::size_t kDefaultChatMaxBytes = 96u;

enum class ChatWordFilterMode : std::uint8_t {
    Off = 0,
    Mask = 1,
    Block = 2,
};

using ChatWordFilterFn = bool (*)(std::string_view text, std::string& out_filtered, void* user_data);

struct ChatWordFilter {
    ChatWordFilterMode mode = ChatWordFilterMode::Off;
    std::vector<std::string> blocked_words;
    ChatWordFilterFn custom_filter = nullptr;
    void* custom_user_data = nullptr;
};

struct ChatFilterResult {
    bool allowed = true;
    bool modified = false;
    int masked_count = 0;
    std::string text;
};

// Replaces control characters with spaces, collapses whitespace, trims ends,
// and truncates on a whole UTF-8 codepoint boundary so result.size() <= max_bytes.
std::string sanitize_chat_line(std::string_view raw, std::size_t max_bytes = kDefaultChatMaxBytes);

// ASCII case-insensitive whole-word check against blocked_words.
bool chat_contains_blocked_word(std::string_view text, const std::vector<std::string>& words);

// Masks whole-word matches in place with '*' and returns the number of masked occurrences.
int chat_mask_blocked_words(std::string& text, const std::vector<std::string>& words);

// Applies built-in word list and optional custom game filter callback.
ChatFilterResult apply_chat_word_filter(std::string_view text, const ChatWordFilter& filter);

enum class SlashArgKind : std::uint8_t {
    Text = 0,
    PlayerName = 1,
    Choice = 2,
    Password = 3,
};

struct SlashCommandArg {
    std::string name;
    SlashArgKind kind = SlashArgKind::Text;
    bool required = false;
    std::vector<std::string> choices;
};

struct SlashCommandDef {
    std::string name;
    std::vector<std::string> aliases;
    std::string help_text;
    bool host_only = false;
    bool secret_args = false;
    std::vector<SlashCommandArg> args;

    bool has_secret_arg() const noexcept;
    int first_secret_arg_index() const noexcept;
};

class SlashCommandRegistry {
public:
    bool register_command(SlashCommandDef def);
    bool unregister_command(std::string_view name);
    void clear();

    const SlashCommandDef* find(std::string_view name_or_alias) const;
    bool is_secret_command(std::string_view name_or_alias) const;
    int first_secret_arg_index(std::string_view name_or_alias) const;
    std::vector<const SlashCommandDef*> visible_commands(bool is_host) const;
    std::string format_usage(const SlashCommandDef& def) const;

private:
    std::vector<SlashCommandDef> commands_;
};

struct ChatMessageEntry {
    std::string sender_id;
    std::string sender;
    std::string text;
    MessageKind kind = MessageKind::Info;
    float timestamp_sec = 0.0f;
    float duration_sec = 10.0f;
    bool show_as_toast = true;
};

enum class ChatIngestResult : std::uint8_t {
    Accepted = 0,
    Muted = 1,
    BlockedByFilter = 2,
    Empty = 3,
};

struct ChatConsoleConfig {
    std::size_t max_message_bytes = kDefaultChatMaxBytes;
    std::size_t max_history = 32u;
    std::size_t max_recent_messages = kMaxMessages;
    std::size_t visible_recent_lines = 6u;
    float toast_duration_sec = 10.0f;
    int rate_limit_max_messages = 0; // 0 disables local client-side rate limiting
    float rate_limit_window_sec = 5.0f;
    bool allow_slash_open = true;
};

struct ChatStepResult {
    bool open = false;
    bool submitted = false;
    bool cancelled = false;
    bool hit_byte_limit = false;
    bool blocked_local = false;
    bool request_system_keyboard = false;
    bool hide_input_from_game = false;
    OverlayAction dispatched_action;
    ActionStatus dispatched_status;
};

class ChatController {
public:
    ChatController() = default;
    ~ChatController();

    ChatController(const ChatController&) = delete;
    ChatController& operator=(const ChatController&) = delete;

    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_config(const ChatConsoleConfig& config) { config_ = config; }
    const ChatConsoleConfig& config() const noexcept { return config_; }

    void set_word_filter(const ChatWordFilter& filter) { word_filter_ = filter; }
    const ChatWordFilter& word_filter() const noexcept { return word_filter_; }

    SlashCommandRegistry& commands() noexcept { return commands_; }
    const SlashCommandRegistry& commands() const noexcept { return commands_; }

    void set_gamepad_style(GamepadStyle style) { device_tracker_.set_gamepad_style(style); }
    GamepadStyle gamepad_style() const { return device_tracker_.gamepad_style(); }
    InputDevice device() const { return device_tracker_.device(); }

    void set_open(bool open, bool command_mode = false);
    bool is_open() const noexcept { return open_; }
    std::size_t cursor_pos() const noexcept { return cursor_byte_; }
    std::size_t input_byte_length() const noexcept { return input_.size(); }
    const std::vector<std::string>& history() const noexcept { return history_; }
    const std::deque<ChatMessageEntry>& messages() const noexcept { return messages_; }

    void mute_player(const std::string& player_id);
    void unmute_player(const std::string& player_id);
    bool is_player_muted(const std::string& player_id, const SessionSnapshot* session = nullptr) const;
    void clear_muted_players();

    // Forces player messages to Chat or Whisper so callers cannot spoof system kinds.
    ChatIngestResult push_player_message(const std::string& sender_id, const std::string& sender_name,
                                         const std::string& text, MessageKind kind, float time_sec,
                                         const SessionSnapshot* session = nullptr);

    void push_system_message(const std::string& text, MessageKind kind, float time_sec, bool show_as_toast = true);

    std::vector<HudToast> active_toasts(float current_time_sec, std::size_t max_count = 6u,
                                        float duration_override_sec = -1.0f) const;

    void sync_action_updates(const OverlayHostSnapshot& snapshot, float time_sec);

    ChatStepResult handle_input(const InputFrame& frame, float time_sec, const OverlayHostSnapshot& snapshot,
                                IOverlayHost* host = nullptr,
                                const InputBindings& bindings = InputBindings::default_bindings());

    ChatOverlayState build_chat_state(const OverlayHostSnapshot& snapshot,
                                      const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    struct PendingAction {
        std::uint64_t request_id = 0u;
        bool is_secret = false;
        bool is_command = false;
    };

    const StringCatalog& effective_strings() const;
    void wipe_input() noexcept;
    void close_internal() noexcept;
    void reset_tab_cycle();
    void push_history(const std::string& entry);
    void push_entry_bounded(ChatMessageEntry entry);
    bool insert_utf8_at_cursor(std::string_view text);
    void move_cursor_left() noexcept;
    void move_cursor_right() noexcept;
    void erase_before_cursor() noexcept;
    void erase_at_cursor() noexcept;
    bool is_rate_limited(float time_sec);
    void handle_help_command(std::string_view raw_args, bool is_host, float time_sec);
    void report_action_failure(const ActionStatus& st, bool is_secret, bool is_command, float time_sec);
    std::vector<std::string> gather_completions(std::string_view text, const SessionSnapshot& session,
                                                std::size_t& out_token_start) const;
    std::string mask_input_for_display(std::size_t& out_cursor_mapped, bool& out_secret) const;
    void parse_command_line(std::string_view line, std::string& out_cmd, std::string& out_args) const;

    const StringCatalog* strings_ = nullptr;
    ChatConsoleConfig config_;
    ChatWordFilter word_filter_;
    SlashCommandRegistry commands_;
    InputProcessor input_processor_;
    HintDeviceTracker device_tracker_;
    ScreenKeyboard keyboard_;

    bool open_ = false;
    bool limit_warning_active_ = false;
    std::string input_;
    std::string saved_draft_;
    std::size_t cursor_byte_ = 0u;
    int history_cursor_ = -1;
    std::vector<std::string> history_;
    std::deque<ChatMessageEntry> messages_;
    std::vector<std::string> muted_ids_;
    std::deque<float> recent_send_times_;
    std::vector<PendingAction> pending_actions_;

    bool tab_active_ = false;
    std::size_t tab_index_ = 0u;
    std::size_t tab_token_start_ = 0u;
    std::vector<std::string> tab_candidates_;

    KeyStateSet prev_keys_;
    std::uint32_t prev_pad_ = 0u;
    std::uint64_t next_request_id_ = 1u;
};

} // namespace psynet_ui
