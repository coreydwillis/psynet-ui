#pragma once

// Headless pre-game Host (Quick/Advanced/Modes/Worlds/Rules/Save Slots),
// Profile, and searchable dock-left Character picker panels.
// Contains zero sockets, graphics, OS, or game-specific logic; all hosting
// rules come from HostingOptions, data flows in via OverlayHostSnapshot, and
// intent leaves via OverlayAction / HostServices. Passwords are never saved.

#include "psynet_ui/accessibility.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/hosting_options.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/untrusted.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

class StringCatalog;

inline constexpr const char* kSettingHostMode = "psynet.host.mode";
inline constexpr const char* kSettingHostWorld = "psynet.host.world";
inline constexpr const char* kSettingHostVisibility = "psynet.host.visibility";
inline constexpr const char* kSettingHostRoomName = "psynet.host.room_name";
inline constexpr const char* kSettingHostRoomCode = "psynet.host.room_code";
inline constexpr const char* kSettingHostSaveSlot = "psynet.host.save_slot";
inline constexpr const char* kSettingHostRules = "psynet.host.rules";
inline constexpr const char* kSettingProfileName = "psynet.profile.name";
inline constexpr const char* kSettingProfileCharacter = "psynet.profile.character";
inline constexpr const char* kSettingProfileRecentChars = "psynet.profile.recent_chars";

inline constexpr std::size_t kMaxRecentCharacters = 6u;
inline constexpr std::size_t kMaxPlayerNameBytes = 32u;
inline constexpr std::size_t kMaxRoomNameBytes = 48u;
inline constexpr std::size_t kMinRoomCodeLen = 4u;
inline constexpr std::size_t kMaxRoomCodeLen = 32u;
inline constexpr float kCharacterPreviewSettleSec = 0.25f;

enum class RoomCodeError : std::uint8_t {
    None = 0,
    TooShort,
    TooLong,
    InvalidChars,
    LeadingDash,
    AllDigits,
    Reserved,
    Blocked,
};

struct RoomCodeValidation {
    bool ok = false;
    RoomCodeError error = RoomCodeError::None;
    std::string normalized;
};

// Empty input is valid (normalized empty = generate a new random code each time).
RoomCodeValidation validate_host_room_code(std::string_view input,
                                           const std::vector<std::string>& blocked_words = {});

// Generates a room code using game-supplied alpha words (2..12 chars) with neutral fallback.
// Public rooms use WORD-NNN; unlisted rooms use WORD-XXXXXXXX (unambiguous alnum with a digit).
std::string generate_random_room_code(bool public_listed, const std::vector<std::string>& game_words,
                                      std::uint64_t seed);

enum class PlayerNameError : std::uint8_t {
    None = 0,
    Empty,
    TooLong,
    InvalidChars,
    Blocked,
};

struct PlayerNameValidation {
    bool ok = false;
    PlayerNameError error = PlayerNameError::None;
    std::string sanitized;
};

PlayerNameValidation validate_player_name(std::string_view input,
                                          const std::vector<std::string>& blocked_names = {});

enum class HostVisibility : std::uint8_t {
    PublicOnline = 0,
    FriendsInviteOnly = 1,
    LocalNetwork = 2,
};

enum class HostProfileView : std::uint8_t {
    Closed = 0,
    HostQuick,
    HostAdvanced,
    HostModes,
    HostWorlds,
    HostRules,
    HostRuleTextInput,
    HostSaveSlots,
    HostRoomNameInput,
    HostRoomCodeInput,
    HostPasswordInput,
    Profile,
    ProfileNameInput,
    Characters,
    ConfirmDiscard,
};

struct HostRoomRequest {
    std::string mode_id;
    std::string world_id;
    std::string save_slot_id;
    std::string room_name;
    std::string room_code;
    HostVisibility visibility = HostVisibility::PublicOnline;
    bool has_password = false;
    std::map<std::string, HostingValue> rules;
};

struct HostProfileConfig {
    HostingOptions hosting_options;
    std::string platform;
    std::string environment;
    std::vector<std::string> room_code_words;
    std::vector<std::string> blocked_names;
    std::map<std::string, std::string> game_strings;
    bool dock_characters_left = true;
    bool show_server_row = true;
    std::string default_player_name;
    float steady_width = 700.0f;
    std::uint64_t random_seed = 0x51A7BEEF12345678ull;
};

struct HostProfileStepResult {
    bool open = false;
    HostProfileView view = HostProfileView::Closed;
    bool action_dispatched = false;
    ActionStatus action_status;
    bool settings_changed = false;
    bool hide_input_from_game = false;
    bool request_system_keyboard = false;
    bool open_servers_requested = false;
    std::string notice;
};

class HostProfilePanelsController {
public:
    HostProfilePanelsController() = default;
    ~HostProfilePanelsController();

    HostProfilePanelsController(const HostProfilePanelsController&) = delete;
    HostProfilePanelsController& operator=(const HostProfilePanelsController&) = delete;

    void configure(const HostProfileConfig& config);
    const HostProfileConfig& config() const noexcept { return config_; }

    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_announcer(AccessibilityAnnouncer* announcer) noexcept { announcer_ = announcer; }
    AccessibilityAnnouncer* announcer() const noexcept { return announcer_; }

    const AccessibilitySettings& accessibility() const noexcept { return accessibility_; }
    void set_accessibility(const AccessibilitySettings& settings);
    InputBindings effective_bindings() const;

    void set_gamepad_style(GamepadStyle style) { device_tracker_.set_gamepad_style(style); }
    GamepadStyle gamepad_style() const { return device_tracker_.gamepad_style(); }
    InputDevice device() const { return device_tracker_.device(); }

    bool open() const noexcept { return view_ != HostProfileView::Closed; }
    HostProfileView view() const noexcept { return view_; }
    HostVisibility visibility() const noexcept { return visibility_; }
    const std::string& mode_id() const noexcept { return mode_id_; }
    const std::string& world_id() const noexcept { return world_id_; }
    const std::string& save_slot_id() const noexcept { return save_slot_id_; }
    const std::string& room_name() const noexcept { return room_name_; }
    const std::string& room_code() const noexcept { return room_code_; }
    bool has_host_password() const noexcept { return !host_password_.empty(); }
    const std::map<std::string, HostingValue>& rule_values() const noexcept { return rule_values_; }
    const std::string& player_name() const noexcept { return player_name_; }
    const std::string& character_id() const noexcept { return character_id_; }
    const std::vector<std::string>& recent_characters() const noexcept { return recent_characters_; }
    const std::string& character_search() const noexcept { return character_search_; }
    const std::string& preview_character_id() const noexcept { return preview_character_id_; }
    bool preview_ready() const noexcept { return preview_dwell_sec_ >= kCharacterPreviewSettleSec; }
    const std::string& selected_row_id() const noexcept { return selected_row_id_; }
    const std::string& notice_text() const noexcept { return notice_text_; }
    const HostRoomRequest& last_host_request() const noexcept { return last_host_request_; }

    // Loads/saves non-secret choices only. Passwords and secret rule keys are never stored.
    void load_from_host(const HostServices& services);
    bool save_to_host(const HostServices& services) const;

    void open_host_quick(const OverlayHostSnapshot& snapshot);
    void open_host_advanced(const OverlayHostSnapshot& snapshot);
    void open_profile(const OverlayHostSnapshot& snapshot);
    void open_characters(const OverlayHostSnapshot& snapshot);
    void close();

    void sync_state(const OverlayHostSnapshot& snapshot);

    HostProfileStepResult handle_input(const InputFrame& frame, const OverlayHostSnapshot& snapshot,
                                       IOverlayHost& host,
                                       const InputBindings& bindings = InputBindings::default_bindings(),
                                       const RepeatConfig& repeat = {});

    OverlayFrameState build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                  int ui_scale_percent = 100, float time_sec = 0.0f,
                                  const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    const StringCatalog& effective_strings() const;
    std::string resolve_game_text(const std::string& key, const std::string& fallback) const;
    const HostingMode* find_mode(const std::string& id) const;
    const HostingWorld* find_world(const std::string& id) const;
    const HostingRule* find_rule(const std::string& key) const;
    const CharacterEntry* find_character(const OverlayHostSnapshot& snapshot, const std::string& id) const;
    std::string mode_display_name(const OverlayHostSnapshot& snapshot, const std::string& id) const;
    std::string world_display_name(const OverlayHostSnapshot& snapshot, const std::string& id) const;
    std::string save_slot_display_name(const OverlayHostSnapshot& snapshot, const std::string& id) const;
    std::string visibility_label(HostVisibility vis) const;
    std::string format_rule_value(const HostingRule& rule, const HostingValue& val) const;
    void ensure_defaults(const OverlayHostSnapshot& snapshot);
    void apply_mode_selection(const std::string& new_mode_id);
    void remember_recent_character(const std::string& id);
    std::uint64_t next_prng();

    void push_view(HostProfileView next);
    void pop_view();
    void request_back_from_input();
    void clear_slot_arm() noexcept;
    void apply_action_updates(const std::vector<ActionStatus>& updates);
    void dispatch_host_start(const OverlayHostSnapshot& snapshot, IOverlayHost& host, HostProfileStepResult& res);
    void dispatch_profile_save(IOverlayHost& host, const HostServices& services, HostProfileStepResult& res);
    void dispatch_pick_character(const std::string& id, const HostServices& services, IOverlayHost& host,
                                 HostProfileStepResult& res);
    void step_rule(const HostingRule& rule, int delta, const HostServices& services, HostProfileStepResult& res);
    void update_character_preview(const OverlayHostSnapshot& snapshot, float dt_sec);

    std::string room_code_error_text(RoomCodeError err) const;
    std::string player_name_error_text(PlayerNameError err) const;
    std::string format_hint(const char* key, const InputBindings& bindings) const;

    std::vector<MenuRow> build_host_quick_rows(const OverlayHostSnapshot& snapshot,
                                               const InputBindings& bindings) const;
    std::vector<MenuRow> build_host_advanced_rows(const OverlayHostSnapshot& snapshot,
                                                  const InputBindings& bindings) const;
    std::vector<MenuRow> build_mode_rows(const OverlayHostSnapshot& snapshot) const;
    std::vector<MenuRow> build_world_rows(const OverlayHostSnapshot& snapshot) const;
    std::vector<MenuRow> build_rule_rows() const;
    std::vector<MenuRow> build_save_slot_rows(const OverlayHostSnapshot& snapshot) const;
    std::vector<MenuRow> build_profile_rows(const OverlayHostSnapshot& snapshot) const;
    std::vector<MenuRow> build_character_rows(const OverlayHostSnapshot& snapshot) const;
    std::vector<MenuRow> build_discard_rows() const;
    std::vector<MenuRow> build_text_input_rows() const;
    std::vector<MenuRow> build_active_rows(const OverlayHostSnapshot& snapshot, const InputBindings& bindings) const;
    void sync_selection(const std::vector<MenuRow>& rows);
    void move_selection(int delta, const std::vector<MenuRow>& rows);
    void jump_character_group(int delta, const std::vector<MenuRow>& rows);
    void emit_announcements(const OverlayHostSnapshot& snapshot, const InputBindings& bindings);

    HostProfileConfig config_;
    const StringCatalog* strings_ = nullptr;
    AccessibilityAnnouncer* announcer_ = nullptr;
    AccessibilitySettings accessibility_;

    HintDeviceTracker device_tracker_;
    InputProcessor input_processor_;
    ScreenKeyboard keyboard_;

    HostProfileView view_ = HostProfileView::Closed;
    std::vector<HostProfileView> nav_stack_;
    HostProfileView discard_return_view_ = HostProfileView::Closed;
    int discard_choice_ = 0;

    std::string mode_id_;
    std::string world_id_;
    std::string save_slot_id_;
    std::string room_name_;
    std::string room_code_;
    HostVisibility visibility_ = HostVisibility::PublicOnline;
    std::map<std::string, HostingValue> rule_values_;
    SecretTextField host_password_;
    SecretTextField password_edit_field_;
    HostRoomRequest last_host_request_;

    std::string player_name_;
    std::string character_id_;
    std::vector<std::string> recent_characters_;
    std::string character_search_;
    bool char_search_kb_open_ = false;
    std::string preview_character_id_;
    float preview_dwell_sec_ = 0.0f;

    std::string text_buffer_;
    std::string editing_rule_key_;
    bool input_dirty_ = false;

    std::string armed_clear_slot_id_;
    bool clear_needs_release_ = false;

    std::string selected_row_id_;
    std::string notice_text_;
    std::string last_announced_focus_;
    std::string last_announced_notice_;
    std::uint64_t prng_state_ = 0x51A7BEEF12345678ull;
    std::uint64_t next_request_id_ = 1u;
    std::uint64_t pending_host_request_id_ = 0u;
    std::uint64_t pending_profile_request_id_ = 0u;
    bool last_system_keyboard_available_ = false;

    std::uint32_t prev_pad_ = 0u;
};

} // namespace psynet_ui
