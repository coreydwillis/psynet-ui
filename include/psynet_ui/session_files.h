#pragma once

// Provisional v1 launcher-to-game (psynet-session.json) and game-to-launcher (psynet-status.json)
// file contracts aligned with Psylaunch#31 and Psylaunch#24.
// Passwords and secrets are never read from or written to either file.

#include "psynet_ui/host_interface.h"
#include "psynet_ui/hosting_options.h"
#include "psynet_ui/manifest.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

inline constexpr int kSessionFileSchemaVersion = 1;
inline constexpr std::size_t kMaxSessionFileBytes = 64u * 1024u;
inline constexpr int kMaxSessionJsonDepth = 12;
inline constexpr std::int64_t kDefaultSessionTtlSeconds = 300;

enum class SessionAction : std::uint8_t {
    Menu = 0,
    Host = 1,
    Join = 2,
};

struct SessionRequest {
    int schema_version = kSessionFileSchemaVersion;
    std::string game_id;
    int protocol_version = 1;
    SessionAction action = SessionAction::Menu;
    std::string server;
    std::string room_code;
    std::string room_name;
    std::string mode_id;
    std::string world_id;
    std::map<std::string, HostingValue> rules;
    std::int64_t created_at_unix = 0;
    std::int64_t ttl_seconds = kDefaultSessionTtlSeconds;
};

enum class SessionLoadStatus : std::uint8_t {
    Ok = 0,
    Missing,
    Stale,
    Malformed,
    Oversized,
    UnsupportedVersion,
    ForbiddenSecret,
    IoError,
};

struct SessionLoadResult {
    SessionLoadStatus status = SessionLoadStatus::Missing;
    bool open_normal_menu = true;
    std::string user_message;
    SessionRequest session;
    std::vector<ConfigDiagnostic> diagnostics;
};

struct SessionStatusFile {
    int schema_version = kSessionFileSchemaVersion;
    std::string game_id;
    ConnectionState state = ConnectionState::Disconnected;
    std::string room_code;
    int players = 0;
    int max_players = 0;
    std::string error_code;
    std::int64_t updated_at_unix = 0;
};

SessionLoadResult parse_session_request_json(const std::string& json, std::int64_t now_unix);
SessionLoadResult load_session_request_file(const std::string& path, std::int64_t now_unix);

std::string serialize_session_status_json(const SessionStatusFile& status);
bool parse_session_status_json(const std::string& json, SessionStatusFile& out,
                               std::vector<ConfigDiagnostic>& diagnostics);

// Writes psynet-status.json atomically via a same-directory temp file and rename.
// Applies owner-only read/write permissions where supported by the OS.
bool write_session_status_file(const std::string& path, const SessionStatusFile& status, std::string& error);

} // namespace psynet_ui
