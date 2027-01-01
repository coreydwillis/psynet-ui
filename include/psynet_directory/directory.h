#pragma once

// Optional background-threaded PsyNet directory client (LIST3, LOOKUP3, PING,
// MENU / MENU_LEAVE). Lives outside psynet_ui::core so the overlay core stays
// completely free of sockets and OS networking.
//
// Zero network traffic is sent while the Join panel is closed unless the player
// explicitly opts into background polling or menu presence, or triggers a
// direct lookup/ping action.

#include "psynet_directory/protocol.h"
#include "psynet_ui/host_interface.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace psynet_directory {

struct DirectoryConfig {
    std::string game_id;
    std::uint32_t protocol_version = 1u;
    int timeout_ms = kDefaultTimeoutMs;
    int challenge_timeout_ms = kDefaultChallengeTimeoutMs;
    int max_retries = 1;
    int background_poll_interval_ms = 10000;
    int menu_interval_ms = 250;
};

struct MenuPresenceConfig {
    std::string server_address;
    std::string player_name;
    std::string state; // up to 96 chars of [A-Za-z0-9,.-_:]; empty = watch only
};

enum class DirectoryEventKind : std::uint8_t {
    ListResult = 0,
    LookupResult,
    PingResult,
    MenuUpdate,
};

struct DirectoryEvent {
    DirectoryEventKind kind = DirectoryEventKind::ListResult;
    std::uint64_t request_id = 0u;
    std::string server_address;
    std::string query_code;
    bool ok = false;
    bool found = false;
    bool retried = false;
    DirectoryErrorKind error = DirectoryErrorKind::None;
    std::string error_code;
    std::string min_version;
    int expected_count = 0;
    int rtt_ms = -1;
    std::vector<ParsedLobby> lobbies;
    ParsedRoom room;
    ParsedPong pong;
    std::vector<ParsedMenuPlayer> menu_players;
};

class DirectoryClient {
public:
    explicit DirectoryClient(DirectoryConfig config);
    ~DirectoryClient();

    DirectoryClient(const DirectoryClient&) = delete;
    DirectoryClient& operator=(const DirectoryClient&) = delete;

    // Controls whether automatic listing refreshes are permitted. Defaults to false.
    void set_join_panel_open(bool open);
    bool join_panel_open() const;

    // Player opt-in for periodic background polling while Join panel is closed. Defaults to false.
    void set_background_polling_enabled(bool enabled, const std::string& server_address = {});
    bool background_polling_enabled() const;

    // Player opt-in for MENU / MENU_LEAVE presence. Sends zero packets until enabled.
    void set_menu_presence_enabled(bool enabled, const MenuPresenceConfig& config = {});
    bool menu_presence_enabled() const;

    // Queues a LIST3 query (requires Join panel open, background polling on, or force = true).
    // Returns 0 if suppressed or invalid.
    std::uint64_t request_list(const std::string& server_address, bool force = false);

    // Queues a LOOKUP3 query. Always runs off the caller's thread.
    std::uint64_t request_lookup(const std::string& server_address, const std::string& room_code);

    // Queues a PING query. Always runs off the caller's thread.
    std::uint64_t request_ping(const std::string& server_address);

    // Cancels all queued and in-flight operations without blocking for long.
    void cancel_all();

    // Sends MENU_LEAVE if active, cancels in-flight work, and joins the worker thread.
    void shutdown();

    // Non-blocking drain of completed events for the game's render/main thread.
    std::vector<DirectoryEvent> poll_results();

    // Total number of requests ever queued (useful for tests confirming zero traffic).
    std::uint64_t queued_request_count() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Convenience helper to apply a completed DirectoryEvent to a psynet_ui::LobbySnapshot.
void apply_directory_event(const DirectoryEvent& event, psynet_ui::LobbySnapshot& snapshot,
                           std::uint32_t local_version);

} // namespace psynet_directory
