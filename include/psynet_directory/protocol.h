#pragma once

// Pure C++17 parser, validator, and request builders for the PsyNet directory
// protocol (PSYRELAY1). Contains zero socket, OS, graphics, or game code.

#include "psynet_ui/host_interface.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_directory {

inline constexpr std::uint16_t kDefaultPort = 27779u;
inline constexpr std::size_t kMaxPacketBytes = 512u;
inline constexpr std::size_t kMaxRooms = 64u;
inline constexpr std::size_t kMaxMenuPlayers = 8u;
inline constexpr std::size_t kMaxMenuStateBytes = 96u;
inline constexpr int kDefaultTimeoutMs = 2000;
inline constexpr int kDefaultChallengeTimeoutMs = 4000;

enum class DirectoryErrorKind : std::uint8_t {
    None = 0,
    Offline,
    Timeout,
    Cancelled,
    InvalidInput,
    InvalidResponse,
    UnsupportedGame,
    UpdateRequired,
    RateLimit,
    NotFound,
    RoomClosed,
    Taken,
    Full,
    RoomBusy,
    InvalidName,
    InvalidRoom,
    BlockedName,
    NetworkError,
    Unknown,
};

enum class PacketKind : std::uint8_t {
    Invalid = 0,
    ListChallenge,
    Lobby,
    ListEnd,
    Room,
    NotFound,
    Pong,
    Menu,
    UnsupportedGame,
    UpdateRequired,
    RateLimit,
    RoomClosed,
    Taken,
    Full,
    RoomBusy,
    InvalidName,
    InvalidRoom,
    BlockedName,
    Unknown,
};

struct ParsedLobby {
    std::string code;
    std::string host_ip;
    std::uint16_t port = 0u;
    int players = 0;
    int max_players = 0;
    std::string mode;
    std::string level;
    std::string host_name;
    bool has_password = false;
    std::string server_name;
    std::uint32_t version = 0u;
    int ping_ms = -1; // -1 when omitted
};

struct ParsedRoom {
    std::string code;
    std::string game;
    std::uint32_t version = 0u;
    int players = 0;
    int max_players = 0;
    bool has_password = false;
    std::string mode;
    std::string level;
    std::string host_name;
    std::string server_name;
    int host_ping_ms = -1; // -1 when omitted
};

struct ParsedPong {
    int public_rooms = 0;
    int total_rooms = 0;
    std::string server_name;
    std::string motd;
};

struct ParsedMenuPlayer {
    std::string id;
    std::string name;
    std::string state;
};

struct ParsedPacket {
    PacketKind kind = PacketKind::Invalid;
    DirectoryErrorKind error_kind = DirectoryErrorKind::None;
    std::string token;
    ParsedLobby lobby;
    int list_count = 0;
    ParsedRoom room;
    ParsedPong pong;
    std::vector<ParsedMenuPlayer> menu_players;
    std::string game;
    std::string code;
    std::string min_version;
    std::string raw_kind;
};

// Returns the wire/StringCatalog error code (e.g. "RATE_LIMIT"), or "" for None.
const char* error_code_string(DirectoryErrorKind kind) noexcept;

// Validation helpers matching psynet-server docs/protocol.md.
bool is_valid_game_id(std::string_view id) noexcept;
bool is_valid_room_code(std::string_view code) noexcept;
bool is_valid_challenge_token(std::string_view token) noexcept;
bool is_valid_menu_state(std::string_view state) noexcept;
bool is_valid_host_address(std::string_view host) noexcept;

// Parses "host", "host:port", "ipv4:port", "[ipv6]:port", or bare IPv6.
bool parse_endpoint(std::string_view raw, std::string& out_host, std::uint16_t& out_port,
                    std::uint16_t default_port = kDefaultPort);
std::string format_endpoint(std::string_view host, std::uint16_t port);

// Strips ASCII control characters, Unicode bidi overrides, and trims spaces.
std::string sanitize_protocol_text(std::string_view input, std::size_t max_bytes);

// Parses any PSYRELAY1 server reply. Never throws.
ParsedPacket parse_server_packet(std::string_view packet);

// Builds PSYRELAY1 client requests. Returns empty string on invalid input or > 512 bytes.
std::string build_list3_request(std::string_view game_id, std::string_view token = {});
std::string build_lookup3_request(std::string_view game_id, std::string_view code, std::string_view token = {});
std::string build_ping_request(std::string_view game_id);
std::string build_menu_request(std::string_view game_id, std::uint32_t version, std::string_view name,
                               std::string_view state, std::string_view token = {});
std::string build_menu_leave_request();

// Converts parsed directory entries into psynet_ui::RoomEntry for LobbySnapshot.
psynet_ui::RoomEntry to_room_entry(const ParsedLobby& lobby, std::string_view server_address,
                                   std::uint32_t local_version);
psynet_ui::RoomEntry to_room_entry(const ParsedRoom& room, std::string_view server_address,
                                   std::uint32_t local_version);

} // namespace psynet_directory
