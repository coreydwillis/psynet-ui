#pragma once

// Game-agnostic host boundary between a game integration and the headless psynet-ui core.
// Data flows in via OverlayHostSnapshot; player intent flows out via OverlayAction and IOverlayHost.
// Optional OS/host capabilities are exposed via HostServices so missing services hide or explain rows.

#include "psynet_ui/hud_layout.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

enum class ConnectionState : std::uint8_t {
    Disconnected = 0,
    Connecting = 1,
    Connected = 2,
    Failed = 3,
};

inline StatusState to_status_state(ConnectionState state) {
    switch (state) {
    case ConnectionState::Connecting: return StatusState::Connecting;
    case ConnectionState::Connected: return StatusState::Connected;
    case ConnectionState::Failed: return StatusState::Problem;
    case ConnectionState::Disconnected:
    default: return StatusState::Off;
    }
}

struct PlayerEntry {
    std::string id;
    std::string name;
    std::string role;
    std::string location;
    int team = 0;
    int score = 0;
    int ping_ms = -1;
    bool is_host = false;
    bool is_local = false;
    bool alive = true;
    bool ready = false;
};

struct SessionSnapshot {
    ConnectionState connection = ConnectionState::Disconnected;
    bool is_host = false;
    std::string room_code;
    std::string failure_reason;
    std::string failure_code; // Optional psynet-server error code; preferred over failure_reason text.
    int relay_ping_ms = -1;
    int max_players = 0;
    bool has_password = false;
    bool host_migration_enabled = false;
    std::vector<std::string> muted_player_ids;
    std::vector<PlayerEntry> players;
};

struct MenuTab {
    std::string id;
    std::string label;
    bool host_only = false;
    std::vector<MenuRow> rows;
};

struct ModeEntry {
    std::string id;
    std::string name;
    std::string description;
    int min_players = 1;
    int max_players = 8;
    ModeHudAccent accent = ModeHudAccent::Lime;
};

struct WorldEntry {
    std::string id;
    std::string name;
    std::string group;
    bool available = true;
};

struct CharacterEntry {
    std::string id;
    std::string name;
    std::string group;
    bool active = false;
};

struct SaveSlotEntry {
    std::string id;
    std::string label;
    std::string summary;
    bool empty = false;
};

struct RuleEntry {
    std::string id;
    std::string label;
    std::string value_text;
    std::string description;
    MenuRowTone tone = MenuRowTone::None;
    bool host_only = true;
    bool risky = false;
};

struct CatalogSnapshot {
    std::vector<ModeEntry> modes;
    std::vector<WorldEntry> worlds;
    std::vector<CharacterEntry> characters;
    std::vector<SaveSlotEntry> save_slots;
    std::vector<RuleEntry> rules;
};

struct HudSnapshot {
    int fps = 0;
    std::string status_text;
    std::string roster_title;
    ModeHudPanel mode_panel;
    std::vector<HudToast> toasts;
    ChatOverlayState chat;
    SafeZones safe_zones;
};

enum class OverlayPanelKind : std::uint8_t {
    None = 0,
    QuickMenu,
    Modes,
    Worlds,
    Characters,
    SaveSlots,
    Rules,
};

enum class OverlayActionKind : std::uint8_t {
    HostRoom = 0,
    JoinRoom,
    JoinByCode,
    LeaveSession,
    SelectMode,
    SelectWorld,
    PickCharacter,
    SelectSaveSlot,
    ChangeRule,
    KickPlayer,
    BanPlayer,
    SendChat,
    RunSlashCommand,
    CopyInvite,
    CopyRoomCode,
    ToggleReady,
    CustomGameAction,
    MutePlayer,
    UnmutePlayer,
    CopyInviteWithPassword,
    OpenChat,
    OpenThemeSettings,
    OpenUiSettings,
    OpenRulesViewer,
    ToggleRulesPopup,
    ShowRulesToAll,
    SelectWheelItem,
    RefreshRooms,
    LookupRoom,
    SelectServer,
    PingServer,
    SaveProfile,
    ClearSaveSlot,
};

struct OverlayAction {
    std::uint64_t request_id = 0;
    OverlayActionKind kind = OverlayActionKind::CustomGameAction;
    std::string action_id;
    std::string arg;
    std::string target_id;
    std::string value;
    bool confirmed = false;
    std::string server_address;
    std::string fingerprint;
};

enum class ActionResultState : std::uint8_t {
    Idle = 0,
    Pending,
    Succeeded,
    Failed,
    Denied,
};

struct ActionStatus {
    std::uint64_t request_id = 0;
    std::string action_id;
    ActionResultState state = ActionResultState::Idle;
    std::string message;
    std::string error_code; // Optional psynet-server error code; preferred over message when non-empty.
};

struct HostServices {
    bool (*copy_text)(const char* text, void* user_data) = nullptr;
    bool (*read_text)(char* out_buf, std::size_t out_cap, std::size_t* out_len, void* user_data) = nullptr;
    bool (*load_setting)(const char* key, char* out_buf, std::size_t out_cap, std::size_t* out_len,
                         void* user_data) = nullptr;
    bool (*save_setting)(const char* key, const char* value, void* user_data) = nullptr;
    bool (*open_link)(const char* url, void* user_data) = nullptr;
    void (*log)(int level, const char* message, void* user_data) = nullptr;
    void* user_data = nullptr;

    bool has_clipboard() const { return copy_text != nullptr; }
    bool has_clipboard_read() const { return read_text != nullptr; }
    bool has_settings() const { return load_setting != nullptr && save_setting != nullptr; }
    bool has_open_link() const { return open_link != nullptr; }
    bool has_log() const { return log != nullptr; }

    bool has_service(const std::string& service_name) const;
    std::string missing_service_reason(const std::string& service_name,
                                       const StringCatalog* strings = nullptr) const;
};

enum class DirectoryStatus : std::uint8_t {
    Idle = 0,
    Loading,
    Ready,
    Offline,
    Slow,
    Error,
};

enum class RoomVersionStatus : std::uint8_t {
    Compatible = 0,
    ClientNeedsUpdate,
    HostNeedsUpdate,
    Incompatible,
};

struct RoomEntry {
    std::string code;
    std::string name;
    std::string host_name;
    std::string mode;
    std::string world;
    std::string server_address;
    std::string direct_address;
    std::string fingerprint;
    int players = 0;
    int max_players = 0;
    bool has_password = false;
    bool is_local = false;
    int host_ping_ms = -1;
    int direct_ping_ms = -1;
    int protocol_version = 0;
    std::string version_label;
    RoomVersionStatus version_status = RoomVersionStatus::Compatible;
    bool other_game = false;

    std::string stable_key() const;
};

struct ServerEntry {
    std::string address;
    std::string name;
    int ping_ms = -1;
    bool is_default = false;
    bool reachable = false;
    bool pinging = false;
    int public_rooms = -1;
    int total_rooms = -1;
};

enum class RoomLookupState : std::uint8_t {
    Idle = 0,
    Searching,
    Found,
    NotFound,
    NoAnswer,
    WrongGame,
    Error,
};

struct RoomLookupSnapshot {
    std::uint64_t request_id = 0;
    RoomLookupState state = RoomLookupState::Idle;
    std::string query_code;
    std::string server_address;
    RoomEntry room;
    std::string error_code;
    std::string error_message;
};

struct LobbySnapshot {
    DirectoryStatus online_status = DirectoryStatus::Idle;
    std::string online_error_code;
    std::string online_error_message;
    DirectoryStatus local_status = DirectoryStatus::Idle;
    std::string active_server;
    int server_ping_ms = -1;
    int local_protocol_version = 0;
    std::string local_version_label;
    std::vector<RoomEntry> online_rooms;
    std::vector<RoomEntry> local_rooms;
    std::vector<ServerEntry> servers;
    RoomLookupSnapshot lookup;
};

struct OverlayHostSnapshot {
    SessionSnapshot session;
    CatalogSnapshot catalog;
    std::vector<MenuTab> tabs;
    HudSnapshot hud;
    HostServices services;
    std::vector<ActionStatus> action_updates;
    LobbySnapshot lobby;
};

struct InputCaptureRequest {
    bool keyboard = false;
    bool mouse = false;
    bool controller = false;
    bool text_input = false;

    bool operator==(const InputCaptureRequest& o) const {
        return keyboard == o.keyboard && mouse == o.mouse && controller == o.controller && text_input == o.text_input;
    }
    bool operator!=(const InputCaptureRequest& o) const { return !(*this == o); }
};

InputCaptureRequest compute_input_capture(const OverlayFrameState& frame);

struct IOverlayHost {
    virtual ~IOverlayHost() = default;
    // Must never block the render thread; return ActionResultState::Pending for async work
    // and report completion later through OverlayHostSnapshot::action_updates.
    virtual ActionStatus dispatch(const OverlayAction& action) = 0;
};

// Stateless-snapshot bridge that owns transient menu/panel navigation, two-step confirmation arming,
// and non-blocking action status tracking without holding any game-specific logic.
class OverlayHostBridge {
public:
    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_active_panel(OverlayPanelKind panel);
    OverlayPanelKind active_panel() const { return active_panel_; }

    void set_menu_open(bool open);
    bool menu_open() const { return active_panel_ != OverlayPanelKind::None; }

    void set_roster_open(bool open) { roster_open_ = open; }
    bool roster_open() const { return roster_open_; }

    void select_tab(int index, const OverlayHostSnapshot& snapshot);
    void move_selection(int delta, const OverlayHostSnapshot& snapshot);

    int active_tab_index() const { return active_tab_index_; }
    int selected_row_index() const { return selected_row_index_; }
    const std::string& armed_confirm_row_id() const { return armed_confirm_row_id_; }

    std::vector<MenuTab> visible_tabs(const OverlayHostSnapshot& snapshot) const;
    MenuTab build_catalog_tab(OverlayPanelKind panel, const OverlayHostSnapshot& snapshot) const;

    ActionStatus activate_selected(const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                   OverlayActionKind kind = OverlayActionKind::CustomGameAction,
                                   const std::string& target_id = "", const std::string& value = "");

    ActionStatus dispatch_action(OverlayAction action, IOverlayHost& host);
    void apply_action_updates(const std::vector<ActionStatus>& updates);

    ActionStatus status_for(std::uint64_t request_id) const;
    const ActionStatus& latest_status() const { return latest_status_; }

    OverlayFrameState build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                  int ui_scale_percent = 100, float time_sec = 0.0f) const;

private:
    std::vector<MenuTab> current_tabs(const OverlayHostSnapshot& snapshot) const;
    void clear_stale_status();
    void record_status(const ActionStatus& status);
    const StringCatalog& effective_strings() const;

    const StringCatalog* strings_ = nullptr;
    OverlayPanelKind active_panel_ = OverlayPanelKind::None;
    bool roster_open_ = false;
    int active_tab_index_ = 0;
    int selected_row_index_ = 0;
    std::string armed_confirm_row_id_;
    std::uint64_t next_request_id_ = 1u;
    std::map<std::uint64_t, ActionStatus> statuses_;
    ActionStatus latest_status_;
};

} // namespace psynet_ui
