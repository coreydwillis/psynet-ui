#pragma once

// Versioned overlay manifest schema loader and validator.
// Games describe identity, theme, hosting options, safe zones, default keys, features, and limits in JSON.

#include "psynet_ui/hud_layout.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

inline constexpr int kOverlayManifestSchemaVersion = 1;
inline constexpr std::size_t kMaxManifestFileBytes = 256u * 1024u;
inline constexpr int kMaxManifestJsonDepth = 16;

enum class DiagnosticSeverity : std::uint8_t {
    Warning = 0,
    Error = 1,
};

struct ConfigDiagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string key;
    std::string message;
};

enum class InviteStyle : std::uint8_t {
    CodeAtServer = 0,
    UriWithFingerprint = 1,
    CodeOnly = 2,
};

struct InviteFormat {
    std::string scheme;
    InviteStyle style = InviteStyle::CodeAtServer;
    bool supports_fingerprint = false;
};

struct OverlayFeatures {
    bool lobby_browser = true;
    bool host_panel = true;
    bool quick_menu = true;
    bool rules_viewer = true;
    bool chat = true;
    bool slash_commands = true;
    bool radar = false;
    bool roster = true;
    bool controller_keyboard = true;
    bool theme_settings = true;
};

struct OverlayManifest {
    int schema_version = kOverlayManifestSchemaVersion;
    std::string game_id;
    std::string display_name;
    int protocol_version = 1;
    InviteFormat invite_format;
    std::string default_theme;
    std::string hosting_options;
    SafeZones safe_zones;
    std::map<std::string, std::string> default_keys;
    OverlayFeatures features;
    int max_players = 8;
};

struct ManifestLoadResult {
    OverlayManifest manifest;
    std::vector<ConfigDiagnostic> diagnostics;
    bool ok = false;
};

ManifestLoadResult parse_overlay_manifest_json(const std::string& json);
ManifestLoadResult load_overlay_manifest_file(const std::string& path);

} // namespace psynet_ui
