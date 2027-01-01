#pragma once

// Headless pre-game lobby panels controller: Join (Online/LAN/Saved), Search,
// Join by Code/Invite, Room Details, Password Prompt, Server Picker, custom
// server entry, and unsaved-text discard confirmation.
// Contains zero sockets, graphics, OS, or game-specific logic; all data arrives
// via OverlayHostSnapshot and all intent leaves via OverlayAction / HostServices.

#include "psynet_ui/accessibility.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/untrusted.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

class StringCatalog;

inline constexpr const char* kSettingLobbyFavorites = "psynet.lobby.favorites";
inline constexpr const char* kSettingLobbyRecentRooms = "psynet.lobby.recent_rooms";
inline constexpr const char* kSettingLobbyJoinFilter = "psynet.lobby.join_filter";
inline constexpr const char* kSettingLobbyJoinSort = "psynet.lobby.join_sort";
inline constexpr const char* kSettingLobbyActiveServer = "psynet.lobby.active_server";
inline constexpr const char* kSettingLobbyRecentServers = "psynet.lobby.recent_servers";

inline constexpr std::size_t kMaxFavoriteRooms = 16u;
inline constexpr std::size_t kMaxRecentRooms = 8u;
inline constexpr std::size_t kMaxRecentServers = 5u;
inline constexpr std::uint16_t kDefaultPsyNetPort = 27779u;

enum class LobbyView : std::uint8_t {
    Closed = 0,
    Join,
    JoinSearch,
    JoinByCode,
    RoomDetails,
    PasswordPrompt,
    Servers,
    ServerInput,
    ConfirmDiscard,
};

enum class JoinTab : std::uint8_t {
    Online = 0,
    Local,
    Saved,
};

enum class JoinFilter : std::uint8_t {
    All = 0,
    HideFull,
    OpenNoPassword,
};

enum class JoinSort : std::uint8_t {
    Players = 0,
    Name,
    Ping,
};

struct SavedRoom {
    std::string code;
    std::string server_address;
    std::string name;

    bool same_room(const SavedRoom& o) const;
};

struct LobbyPanelConfig {
    std::vector<std::string> allowed_invite_schemes;
    std::string default_server;
    std::uint16_t default_relay_port = kDefaultPsyNetPort;
    float steady_width = 700.0f;
    bool show_offline_status = true;
    bool (*invite_has_password_fn)(std::string_view raw_invite, void* user_data) = nullptr;
    void* invite_has_password_user_data = nullptr;
};

struct LobbyStepResult {
    bool open = false;
    LobbyView view = LobbyView::Closed;
    bool action_dispatched = false;
    ActionStatus action_status;
    bool settings_changed = false;
    bool hide_input_from_game = false;
    bool request_system_keyboard = false;
    std::string notice;
};

class LobbyPanelsController {
public:
    void configure(const LobbyPanelConfig& config);
    const LobbyPanelConfig& config() const noexcept { return config_; }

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

    bool open() const noexcept { return view_ != LobbyView::Closed; }
    LobbyView view() const noexcept { return view_; }
    JoinTab active_join_tab() const noexcept { return join_tab_; }
    JoinFilter join_filter() const noexcept { return join_filter_; }
    JoinSort join_sort() const noexcept { return join_sort_; }
    const std::string& search_query() const noexcept { return search_query_; }
    const std::string& active_server() const noexcept { return active_server_; }
    const std::vector<SavedRoom>& favorites() const noexcept { return favorites_; }
    const std::vector<SavedRoom>& recent_rooms() const noexcept { return recent_rooms_; }
    const std::vector<std::string>& recent_servers() const noexcept { return recent_servers_; }
    const std::string& selected_row_id() const noexcept { return selected_row_id_; }
    const std::string& notice_text() const noexcept { return notice_text_; }

    // Loads non-secret lobby choices via HostServices. Passwords are never loaded or saved.
    void load_from_host(const HostServices& services);
    bool save_to_host(const HostServices& services) const;

    ActionStatus open_join(const OverlayHostSnapshot& snapshot, IOverlayHost& host);
    // Reads the clipboard once on open to offer a parsed invite; never reads it on other views or frames.
    void open_join_by_code(const HostServices& services);
    void open_servers();
    ActionStatus open_room_preview(const std::string& code, const std::string& server_address,
                                   const std::string& fingerprint, bool invite_has_password,
                                   const OverlayHostSnapshot& snapshot, IOverlayHost& host);
    void close();

    void sync_state(const OverlayHostSnapshot& snapshot);

    LobbyStepResult handle_input(const InputFrame& frame, const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                 const InputBindings& bindings = InputBindings::default_bindings(),
                                 const RepeatConfig& repeat = {});

    OverlayFrameState build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                  int ui_scale_percent = 100, float time_sec = 0.0f,
                                  const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    struct PendingJoin {
        bool is_local = false;
        bool is_direct = false;
        bool has_room_snapshot = false;
        bool invite_has_password = false;
        bool other_server = false;
        bool fingerprint_mismatch = false;
        std::string code;
        std::string server_address;
        std::string direct_address;
        std::string expected_fingerprint;
        std::string raw_invite_ref;
        RoomEntry room;
    };

    const StringCatalog& effective_strings() const;
    bool is_favorite(const std::string& code, const std::string& server_address) const;
    void toggle_favorite(const SavedRoom& room, const HostServices& services, LobbyStepResult& res);
    void remember_recent_room(const SavedRoom& room);
    void remember_recent_server(const std::string& server);
    bool invite_has_password(std::string_view raw_invite) const;

    void push_view(LobbyView next);
    void pop_view();
    void request_back_from_input();
    void apply_action_updates(const std::vector<ActionStatus>& updates);
    void sync_pending_from_lookup(const LobbySnapshot& lobby);
    bool dispatch_join(IOverlayHost& host, const HostServices& services, bool allow_without_lookup,
                       int local_protocol_version, LobbyStepResult& res, std::string_view password_for_auth = {});
    ActionStatus dispatch_simple(OverlayActionKind kind, const std::string& action_id, const std::string& target_id,
                                 const std::string& server_address, const std::string& fingerprint,
                                 const std::string& arg, IOverlayHost& host);
    void submit_join_code(std::string_view raw_input, const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                          LobbyStepResult& res);
    void submit_server_input(const HostServices& services, IOverlayHost& host, LobbyStepResult& res);
    void select_server(const std::string& addr, const HostServices& services, IOverlayHost& host, LobbyStepResult& res);

    std::vector<MenuRow> build_join_rows(const LobbySnapshot& lobby, const InputBindings& bindings) const;
    std::vector<MenuRow> build_room_details_rows(const LobbySnapshot& lobby) const;
    std::vector<MenuRow> build_server_rows(const LobbySnapshot& lobby) const;
    std::vector<MenuRow> build_discard_rows() const;
    std::vector<MenuRow> build_text_input_rows(const InputBindings& bindings) const;
    std::vector<MenuRow> build_active_rows(const LobbySnapshot& lobby, const InputBindings& bindings) const;
    void sync_selection(const std::vector<MenuRow>& rows);
    void move_selection(int delta, const std::vector<MenuRow>& rows);

    std::string format_hint(const char* key, const InputBindings& bindings) const;
    std::string format_server_ping(const LobbySnapshot& lobby) const;
    std::string format_room_version_note(const RoomEntry& room, const LobbySnapshot& lobby,
                                         bool& out_incompatible) const;
    void emit_announcements(const LobbySnapshot& lobby, const InputBindings& bindings);

    LobbyPanelConfig config_;
    const StringCatalog* strings_ = nullptr;
    AccessibilityAnnouncer* announcer_ = nullptr;
    AccessibilitySettings accessibility_;

    HintDeviceTracker device_tracker_;
    InputProcessor input_processor_;
    ScreenKeyboard keyboard_;

    LobbyView view_ = LobbyView::Closed;
    std::vector<LobbyView> nav_stack_;
    LobbyView discard_return_view_ = LobbyView::Closed;
    JoinTab join_tab_ = JoinTab::Online;
    JoinFilter join_filter_ = JoinFilter::All;
    JoinSort join_sort_ = JoinSort::Ping;

    std::string active_server_;
    std::string search_query_;
    std::string code_buffer_;
    std::string server_input_;
    std::string clipboard_offer_raw_;
    std::string clipboard_offer_label_;
    SecretTextField password_field_;
    bool input_dirty_ = false;
    std::string saved_search_before_edit_;
    int discard_choice_ = 0;

    std::vector<SavedRoom> favorites_;
    std::vector<SavedRoom> recent_rooms_;
    std::vector<std::string> recent_servers_;

    PendingJoin pending_join_;
    std::string selected_row_id_;
    std::string notice_text_;
    std::string last_announced_focus_;
    std::string last_announced_notice_;
    std::uint64_t next_request_id_ = 1u;
    std::uint64_t pending_action_request_id_ = 0u;
    std::uint64_t pending_lookup_request_id_ = 0u;
    bool last_system_keyboard_available_ = false;

    KeyStateSet prev_keys_;
    std::uint32_t prev_pad_ = 0u;
};

} // namespace psynet_ui
