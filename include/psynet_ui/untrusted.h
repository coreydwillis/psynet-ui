#pragma once

// Untrusted network text sanitization, list/numeric caps, link origin enforcement,
// invite/join parsing, password memory wiping, streamer privacy masking, and
// bug-report redaction.

#include "psynet_ui/host_interface.h"
#include "psynet_ui/layout.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

// Hard bounds applied to all untrusted lists and numeric inputs before layout.
inline constexpr std::size_t kMaxRooms = 64u;
inline constexpr std::size_t kMaxServers = 32u;
inline constexpr std::size_t kMaxPlayers = 64u;
inline constexpr std::size_t kMaxRules = 128u;
inline constexpr std::size_t kMaxMessages = 100u;
inline constexpr std::size_t kMaxRadarBlips = 64u;
inline constexpr std::size_t kMaxCommands = 128u;
inline constexpr std::size_t kMaxScoreboardLines = 64u;
inline constexpr std::size_t kMaxMenuTabs = 16u;
inline constexpr std::size_t kMaxMenuRowsPerTab = 64u;
inline constexpr std::size_t kMaxSafeZones = 32u;
inline constexpr std::size_t kMaxWheelItems = 16u;
inline constexpr std::size_t kMaxCustomHudPanels = 4u;
inline constexpr std::size_t kMaxInviteBytes = 512u;
inline constexpr int kMaxPingMs = 9999;
inline constexpr int kMaxFps = 9999;

struct TextSanitizeOptions {
    std::size_t max_codepoints = 128u;
    int max_combining_marks = 2;
    bool allow_newlines = false;
    bool strip_zero_width = false;
    bool trim_whitespace = false;
};

bool is_bidi_control(std::uint32_t cp) noexcept;
bool is_zero_width_or_invisible(std::uint32_t cp) noexcept;
bool is_combining_mark(std::uint32_t cp) noexcept;

// Checks UTF-8 strictly (replacing invalid bytes with U+FFFD), removes C0/C1 control
// characters, removes BiDi override/isolate controls, optionally removes zero-width
// characters and line breaks, limits stacked combining marks, and caps codepoints.
// Never interprets markup, {action} hints, or theme tokens.
std::string sanitize_untrusted_text(std::string_view input, const TextSanitizeOptions& opts = {});

std::string sanitize_player_name(std::string_view input);
std::string sanitize_room_name(std::string_view input);
std::string sanitize_untrusted_message(std::string_view input);
std::string sanitize_untrusted_rule_text(std::string_view input);

struct PlayerCountBounds {
    int players = 0;
    int max_players = 0;
};

PlayerCountBounds clamp_player_counts(int players, int max_players) noexcept;
int clamp_ping_ms(int ping_ms) noexcept;

// Returns false when rel_x or rel_y is non-finite (NaN/Inf).
bool sanitize_radar_blip(const RadarBlip& in, RadarBlip& out);

struct PrivacyOptions {
    bool hide_room_codes = false;
    bool hide_direct_addresses = false;
};

SessionSnapshot sanitize_session_snapshot(const SessionSnapshot& in, const PrivacyOptions& privacy = {});
CatalogSnapshot sanitize_catalog_snapshot(const CatalogSnapshot& in);
HudSnapshot sanitize_hud_snapshot(const HudSnapshot& in);
LobbySnapshot sanitize_lobby_snapshot(const LobbySnapshot& in);
OverlayFrameState sanitize_overlay_frame(const OverlayFrameState& in, const PrivacyOptions& privacy = {});

enum class LinkOrigin : std::uint8_t {
    TrustedGameAction = 0,
    ChatMessage = 1,
    RoomName = 2,
    PlayerName = 3,
    RuleText = 4,
    InviteText = 5,
};

// Allows opening links strictly when origin == TrustedGameAction and url is a clean https:// URL.
bool is_link_open_allowed(LinkOrigin origin, std::string_view url) noexcept;
bool try_open_trusted_link(const HostServices& services, LinkOrigin origin, std::string_view url);

enum class InviteKind : std::uint8_t {
    Invalid = 0,
    RoomCode = 1,
    CodeAtHost = 2,
    UriInvite = 3,
    DirectAddress = 4,
};

struct InviteParseResult {
    bool ok = false;
    InviteKind kind = InviteKind::Invalid;
    std::string scheme;
    std::string host;
    std::uint16_t port = 0u;
    std::string room_code;
    std::string fingerprint;
    std::string error;
};

// Parses plain room codes ("SKY-482"), "CODE@host[:port]", "<scheme>://host[:port]/CODE[#FINGERPRINT]",
// and direct addresses ("host:port" or "[ipv6]:port").
InviteParseResult parse_invite(std::string_view input);

// Same as parse_invite(input), but when allowed_schemes is non-empty, URI invites must match one
// of the listed schemes (case-insensitive).
InviteParseResult parse_invite(std::string_view input, const std::vector<std::string>& allowed_schemes);

// Overwrites memory via volatile pointer so optimizers cannot drop clearing.
void secure_wipe(void* ptr, std::size_t len) noexcept;
void secure_wipe(std::string& text) noexcept;

// Secret input buffer that never exposes raw text to draw lists, logs, or implicit copies,
// and wipes its storage on clear(), close(), and destruction.
class SecretTextField {
public:
    SecretTextField() = default;
    ~SecretTextField();

    SecretTextField(const SecretTextField&) = delete;
    SecretTextField& operator=(const SecretTextField&) = delete;
    SecretTextField(SecretTextField&& other) noexcept;
    SecretTextField& operator=(SecretTextField&& other) noexcept;

    void open() noexcept;
    void close() noexcept;
    bool is_open() const noexcept { return open_; }

    bool empty() const noexcept { return value_.empty(); }
    std::size_t codepoint_count() const noexcept;

    void append_utf8(std::string_view text);
    void backspace();
    void clear() noexcept;

    // Always returns '*' repeated per codepoint.
    std::string display_for_draw_list() const;

    // Refuses to copy unless explicit_user_action is true.
    bool copy_if_explicit(const HostServices& services, bool explicit_user_action) const;

    // For passing directly to host authentication or join calls only.
    std::string_view value_for_auth() const noexcept { return value_; }

private:
    bool open_ = false;
    std::string value_;
};

std::string mask_room_code_for_display(std::string_view code, const PrivacyOptions& privacy);
std::string mask_address_for_display(std::string_view addr, const PrivacyOptions& privacy);

// Replaces known passwords, room codes, invite links, and IPv4/IPv6 addresses with redacted markers.
struct RedactionContext {
    std::vector<std::string> passwords;
    std::vector<std::string> room_codes;
    std::vector<std::string> invites;
};

std::string redact_for_bug_report(std::string_view text, const RedactionContext& ctx = {});

} // namespace psynet_ui
