#include "psynet_directory/protocol.h"

#include "psynet_ui/font.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_directory {

namespace {

constexpr std::string_view kProtocolPrefix = "PSYRELAY1";

bool is_bidi_codepoint(std::uint32_t cp) noexcept {
    return cp == 0x061Cu || cp == 0x200Eu || cp == 0x200Fu || (cp >= 0x202Au && cp <= 0x202Eu) ||
           (cp >= 0x2066u && cp <= 0x2069u);
}

bool is_control_codepoint(std::uint32_t cp) noexcept {
    return cp < 0x20u || cp == 0x7Fu || (cp >= 0x80u && cp <= 0x9Fu);
}

std::string trim_ascii(std::string_view in) {
    std::size_t a = 0u;
    std::size_t b = in.size();
    while (a < b && (in[a] == ' ' || in[a] == '\t' || in[a] == '\r' || in[a] == '\n')) ++a;
    while (b > a && (in[b - 1u] == ' ' || in[b - 1u] == '\t' || in[b - 1u] == '\r' || in[b - 1u] == '\n')) --b;
    return std::string(in.substr(a, b - a));
}

std::vector<std::string_view> split_fields(std::string_view text) {
    std::vector<std::string_view> out;
    std::size_t start = 0u;
    while (start <= text.size()) {
        const std::size_t bar = text.find('|', start);
        if (bar == std::string_view::npos) {
            out.push_back(text.substr(start));
            break;
        }
        out.push_back(text.substr(start, bar - start));
        start = bar + 1u;
    }
    return out;
}

bool parse_uint64_strict(std::string_view text, std::uint64_t& out) noexcept {
    if (text.empty()) return false;
    for (char ch : text) {
        if (ch < '0' || ch > '9') return false;
    }
    const auto res = std::from_chars(text.data(), text.data() + text.size(), out);
    return res.ec == std::errc{} && res.ptr == text.data() + text.size();
}

bool parse_int_range(std::string_view text, int min_val, int max_val, int& out) noexcept {
    std::uint64_t parsed = 0u;
    if (!parse_uint64_strict(text, parsed)) return false;
    if (parsed < static_cast<std::uint64_t>(min_val) || parsed > static_cast<std::uint64_t>(max_val)) {
        return false;
    }
    out = static_cast<int>(parsed);
    return true;
}

bool parse_version(std::string_view text, std::uint32_t& out) noexcept {
    std::uint64_t parsed = 0u;
    if (!parse_uint64_strict(text, parsed)) return false;
    if (parsed < 1u || parsed > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())) {
        return false;
    }
    out = static_cast<std::uint32_t>(parsed);
    return true;
}

bool parse_bool_flag(std::string_view raw, bool& out) noexcept {
    const std::string trimmed = trim_ascii(raw);
    if (trimmed == "1" || trimmed == "true" || trimmed == "TRUE" || trimmed == "True") {
        out = true;
        return true;
    }
    if (trimmed == "0" || trimmed == "false" || trimmed == "FALSE" || trimmed == "False" || trimmed.empty()) {
        out = false;
        return true;
    }
    return false;
}

bool sanitize_utf8_exact(std::string_view value, std::size_t max_bytes, std::string& out) {
    std::string cleaned;
    cleaned.reserve(std::min(value.size(), max_bytes));
    std::size_t pos = 0u;
    while (pos < value.size()) {
        const psynet_ui::Utf8Step step = psynet_ui::decode_utf8_next(value, pos);
        pos = step.next;
        if (is_control_codepoint(step.codepoint) || is_bidi_codepoint(step.codepoint)) {
            continue;
        }
        const std::string enc = psynet_ui::encode_utf8(step.codepoint);
        if (cleaned.size() + enc.size() > max_bytes) {
            return false;
        }
        cleaned.append(enc);
    }
    out = trim_ascii(cleaned);
    return true;
}

bool sanitize_room_name_like(std::string_view value, std::size_t max_bytes, std::string& out) {
    out.clear();
    if (!sanitize_utf8_exact(value, max_bytes, out)) return false;
    if (out.find('|') != std::string::npos) return false;
    return true;
}

bool is_valid_ipv6_chars(std::string_view host) noexcept {
    if (host.size() < 2u || host.size() > 45u) return false;
    bool has_colon = false;
    for (char ch : host) {
        const bool ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F') ||
                        ch == ':';
        if (!ok) return false;
        if (ch == ':') has_colon = true;
    }
    return has_colon;
}

bool is_valid_hostname_chars(std::string_view host) noexcept {
    if (host.empty() || host.size() > 253u) return false;
    for (char ch : host) {
        const bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                        ch == '.' || ch == '-';
        if (!ok) return false;
    }
    return true;
}

bool parse_lobby_fields(const std::vector<std::string_view>& parts, ParsedLobby& out) {
    if (parts.size() < 13u) return false;

    std::string code;
    std::string host_ip;
    if (!sanitize_utf8_exact(parts[2], 32u, code) || !is_valid_room_code(code)) return false;
    if (!sanitize_utf8_exact(parts[3], 64u, host_ip) || !is_valid_host_address(host_ip)) return false;

    int port = 0;
    int players = 0;
    int max_players = 0;
    std::uint32_t version = 0u;
    if (!parse_int_range(trim_ascii(parts[4]), 1, 65535, port)) return false;
    if (!parse_int_range(trim_ascii(parts[5]), 0, 16, players)) return false;
    if (!parse_int_range(trim_ascii(parts[6]), 1, 16, max_players)) return false;
    if (players > max_players) return false;
    if (!parse_version(trim_ascii(parts[12]), version)) return false;

    std::string mode;
    std::string level;
    std::string host_name;
    std::string server_name;
    if (!sanitize_utf8_exact(parts[7], 24u, mode)) return false;
    if (!sanitize_utf8_exact(parts[8], 32u, level)) return false;
    if (!sanitize_utf8_exact(parts[9], 32u, host_name)) return false;
    if (!sanitize_utf8_exact(parts[11], 48u, server_name)) return false;
    if ((!mode.empty() && !is_valid_room_code(mode)) || (!level.empty() && !is_valid_room_code(level))) {
        return false;
    }

    bool has_password = false;
    if (!parse_bool_flag(parts[10], has_password)) return false;

    int ping_ms = -1;
    if (parts.size() >= 14u) {
        const std::string ping_text = trim_ascii(parts[13]);
        if (!ping_text.empty()) {
            if (!parse_int_range(ping_text, 1, 5000, ping_ms)) return false;
        }
    }

    out.code = std::move(code);
    out.host_ip = std::move(host_ip);
    out.port = static_cast<std::uint16_t>(port);
    out.players = players;
    out.max_players = max_players;
    out.mode = std::move(mode);
    out.level = std::move(level);
    out.host_name = std::move(host_name);
    out.has_password = has_password;
    out.server_name = std::move(server_name);
    out.version = version;
    out.ping_ms = ping_ms;
    return true;
}

bool parse_room_fields(const std::vector<std::string_view>& parts, ParsedRoom& out) {
    // ROOM|code|game|version|players|max|password|mode|level|host|server_name[|host_ping_ms]
    if (parts.size() < 12u) return false;

    std::string code;
    std::string game;
    if (!sanitize_utf8_exact(parts[2], 32u, code) || !is_valid_room_code(code)) return false;
    if (!sanitize_utf8_exact(parts[3], 16u, game) || !is_valid_game_id(game)) return false;

    std::uint32_t version = 0u;
    int players = 0;
    int max_players = 0;
    bool has_password = false;
    if (!parse_version(trim_ascii(parts[4]), version)) return false;
    if (!parse_int_range(trim_ascii(parts[5]), 0, 16, players)) return false;
    if (!parse_int_range(trim_ascii(parts[6]), 1, 16, max_players)) return false;
    if (players > max_players) return false;
    if (!parse_bool_flag(parts[7], has_password)) return false;

    std::string mode;
    std::string level;
    std::string host_name;
    std::string server_name;
    if (!sanitize_utf8_exact(parts[8], 24u, mode)) return false;
    if (!sanitize_utf8_exact(parts[9], 32u, level)) return false;
    if (!sanitize_utf8_exact(parts[10], 32u, host_name)) return false;
    if (!sanitize_utf8_exact(parts[11], 48u, server_name)) return false;
    if ((!mode.empty() && !is_valid_room_code(mode)) || (!level.empty() && !is_valid_room_code(level))) {
        return false;
    }

    int ping_ms = -1;
    if (parts.size() >= 13u) {
        const std::string ping_text = trim_ascii(parts[12]);
        if (!ping_text.empty()) {
            if (!parse_int_range(ping_text, 1, 5000, ping_ms)) return false;
        }
    }

    out.code = code;
    out.game = game;
    out.version = version;
    out.players = players;
    out.max_players = max_players;
    out.has_password = has_password;
    out.mode = std::move(mode);
    out.level = std::move(level);
    out.host_name = std::move(host_name);
    out.server_name = std::move(server_name);
    out.host_ping_ms = ping_ms;
    return true;
}

psynet_ui::RoomVersionStatus compute_version_status(std::uint32_t room_ver, std::uint32_t local_ver) noexcept {
    if (local_ver == 0u || room_ver == 0u || room_ver == local_ver) {
        return psynet_ui::RoomVersionStatus::Compatible;
    }
    if (room_ver > local_ver) {
        return psynet_ui::RoomVersionStatus::ClientNeedsUpdate;
    }
    return psynet_ui::RoomVersionStatus::HostNeedsUpdate;
}

} // namespace

const char* error_code_string(DirectoryErrorKind kind) noexcept {
    switch (kind) {
    case DirectoryErrorKind::None: return "";
    case DirectoryErrorKind::Offline: return "OFFLINE";
    case DirectoryErrorKind::Timeout: return "TIMEOUT";
    case DirectoryErrorKind::Cancelled: return "CANCELLED";
    case DirectoryErrorKind::InvalidInput: return "INVALID_INPUT";
    case DirectoryErrorKind::InvalidResponse: return "INVALID_RESPONSE";
    case DirectoryErrorKind::UnsupportedGame: return "UNSUPPORTED_GAME";
    case DirectoryErrorKind::UpdateRequired: return "UPDATE_REQUIRED";
    case DirectoryErrorKind::RateLimit: return "RATE_LIMIT";
    case DirectoryErrorKind::NotFound: return "NOTFOUND";
    case DirectoryErrorKind::RoomClosed: return "ROOM_CLOSED";
    case DirectoryErrorKind::Taken: return "TAKEN";
    case DirectoryErrorKind::Full: return "FULL";
    case DirectoryErrorKind::RoomBusy: return "ROOM_BUSY";
    case DirectoryErrorKind::InvalidName: return "INVALID_NAME";
    case DirectoryErrorKind::InvalidRoom: return "INVALID_ROOM";
    case DirectoryErrorKind::BlockedName: return "BLOCKED_NAME";
    case DirectoryErrorKind::NetworkError: return "NETWORK_ERROR";
    case DirectoryErrorKind::Unknown:
    default: return "UNKNOWN";
    }
}

bool is_valid_game_id(std::string_view id) noexcept {
    if (id.empty() || id.size() > 16u) return false;
    for (char ch : id) {
        const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
        if (!ok) return false;
    }
    return true;
}

bool is_valid_room_code(std::string_view code) noexcept {
    if (code.empty() || code.size() > 32u) return false;
    for (char ch : code) {
        const bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                        ch == '-' || ch == '_';
        if (!ok) return false;
    }
    return true;
}

bool is_valid_challenge_token(std::string_view token) noexcept {
    const std::size_t dash = token.find('-');
    if (dash == std::string_view::npos || dash == 0u || dash > 20u) return false;
    const std::string_view left = token.substr(0u, dash);
    const std::string_view right = token.substr(dash + 1u);
    if (right.empty() || right.size() > 20u) return false;
    if (right.find('-') != std::string_view::npos) return false;
    for (char ch : left) {
        if (ch < '0' || ch > '9') return false;
    }
    for (char ch : right) {
        if (ch < '0' || ch > '9') return false;
    }
    return true;
}

bool is_valid_menu_state(std::string_view state) noexcept {
    if (state.size() > kMaxMenuStateBytes) return false;
    for (char ch : state) {
        const bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                        ch == ',' || ch == '.' || ch == '-' || ch == '_' || ch == ':';
        if (!ok) return false;
    }
    return true;
}

bool is_valid_host_address(std::string_view host) noexcept {
    if (host.empty()) return false;
    if (host.find(':') != std::string_view::npos) {
        return is_valid_ipv6_chars(host);
    }
    return is_valid_hostname_chars(host);
}

bool parse_endpoint(std::string_view raw, std::string& out_host, std::uint16_t& out_port,
                    std::uint16_t default_port) {
    out_host.clear();
    out_port = default_port;
    if (raw.empty() || raw.size() > 300u) return false;
    const std::string text = trim_ascii(raw);
    if (text.empty()) return false;
    for (char ch : text) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x20u || c == 0x7Fu || c == ' ' || c == '\t') return false;
    }

    std::string host;
    std::uint16_t port = default_port;
    if (text.front() == '[') {
        const std::size_t close = text.find(']');
        if (close == std::string::npos || close <= 1u) return false;
        host = text.substr(1u, close - 1u);
        if (close + 1u < text.size()) {
            if (text[close + 1u] != ':') return false;
            int p = 0;
            if (!parse_int_range(std::string_view(text).substr(close + 2u), 1, 65535, p)) return false;
            port = static_cast<std::uint16_t>(p);
        }
    } else {
        const std::size_t first_colon = text.find(':');
        const std::size_t last_colon = text.rfind(':');
        if (first_colon != std::string::npos && first_colon == last_colon) {
            host = text.substr(0u, first_colon);
            int p = 0;
            if (!parse_int_range(std::string_view(text).substr(first_colon + 1u), 1, 65535, p)) return false;
            port = static_cast<std::uint16_t>(p);
        } else {
            host = text;
            port = default_port;
        }
    }

    if (!is_valid_host_address(host) || port == 0u) return false;
    out_host = std::move(host);
    out_port = port;
    return true;
}

std::string format_endpoint(std::string_view host, std::uint16_t port) {
    std::string out;
    if (host.find(':') != std::string_view::npos && (host.empty() || host.front() != '[')) {
        out.push_back('[');
        out.append(host);
        out.push_back(']');
    } else {
        out.append(host);
    }
    out.push_back(':');
    out.append(std::to_string(port));
    return out;
}

std::string sanitize_protocol_text(std::string_view input, std::size_t max_bytes) {
    std::string out;
    out.reserve(std::min(input.size(), max_bytes));
    std::size_t pos = 0u;
    while (pos < input.size()) {
        const psynet_ui::Utf8Step step = psynet_ui::decode_utf8_next(input, pos);
        pos = step.next;
        if (is_control_codepoint(step.codepoint) || is_bidi_codepoint(step.codepoint)) {
            continue;
        }
        const std::string enc = psynet_ui::encode_utf8(step.codepoint);
        if (out.size() + enc.size() > max_bytes) {
            break;
        }
        out.append(enc);
    }
    return trim_ascii(out);
}

ParsedPacket parse_server_packet(std::string_view packet) {
    ParsedPacket res;
    if (packet.empty() || packet.size() > kMaxPacketBytes) {
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }
    while (!packet.empty() && (packet.back() == '\r' || packet.back() == '\n')) {
        packet.remove_suffix(1u);
    }
    const auto parts = split_fields(packet);
    if (parts.size() < 2u || parts[0] != kProtocolPrefix) {
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }

    const std::string_view cmd = parts[1];
    if (cmd == "LIST_CHALLENGE" && parts.size() >= 3u) {
        const std::string tok = trim_ascii(parts[2]);
        if (is_valid_challenge_token(tok)) {
            res.kind = PacketKind::ListChallenge;
            res.token = tok;
            return res;
        }
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }
    if (cmd == "LOBBY") {
        if (parse_lobby_fields(parts, res.lobby)) {
            res.kind = PacketKind::Lobby;
            return res;
        }
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }
    if (cmd == "LIST_END" && parts.size() >= 3u) {
        int count = 0;
        if (parse_int_range(trim_ascii(parts[2]), 0, static_cast<int>(kMaxRooms), count)) {
            res.kind = PacketKind::ListEnd;
            res.list_count = count;
            return res;
        }
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }
    if (cmd == "ROOM") {
        if (parse_room_fields(parts, res.room)) {
            res.kind = PacketKind::Room;
            return res;
        }
        res.kind = PacketKind::Invalid;
        res.error_kind = DirectoryErrorKind::InvalidResponse;
        return res;
    }
    if (cmd == "NOTFOUND" && parts.size() >= 3u) {
        res.kind = PacketKind::NotFound;
        res.error_kind = DirectoryErrorKind::NotFound;
        res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "PONG" && parts.size() >= 4u) {
        int pub = 0;
        int total = 0;
        if (!parse_int_range(trim_ascii(parts[2]), 0, 100000, pub) ||
            !parse_int_range(trim_ascii(parts[3]), 0, 100000, total)) {
            res.kind = PacketKind::Invalid;
            res.error_kind = DirectoryErrorKind::InvalidResponse;
            return res;
        }
        res.kind = PacketKind::Pong;
        res.pong.public_rooms = pub;
        res.pong.total_rooms = total;
        if (parts.size() >= 5u) {
            res.pong.server_name = sanitize_protocol_text(parts[4], 48u);
        }
        if (parts.size() >= 6u) {
            res.pong.motd = sanitize_protocol_text(parts[5], 120u);
        }
        return res;
    }
    if (cmd == "MENU") {
        // PSYRELAY1|MENU[|id|name|state]...
        if ((parts.size() - 2u) % 3u != 0u) {
            res.kind = PacketKind::Invalid;
            res.error_kind = DirectoryErrorKind::InvalidResponse;
            return res;
        }
        res.kind = PacketKind::Menu;
        for (std::size_t i = 2u; i + 2u < parts.size() && res.menu_players.size() < kMaxMenuPlayers; i += 3u) {
            ParsedMenuPlayer p;
            p.id = sanitize_protocol_text(parts[i], 32u);
            p.name = sanitize_protocol_text(parts[i + 1u], 32u);
            p.state = sanitize_protocol_text(parts[i + 2u], kMaxMenuStateBytes);
            if (!p.id.empty() && is_valid_menu_state(p.state)) {
                res.menu_players.push_back(std::move(p));
            }
        }
        return res;
    }
    if (cmd == "UNSUPPORTED_GAME" && parts.size() >= 3u) {
        res.kind = PacketKind::UnsupportedGame;
        res.error_kind = DirectoryErrorKind::UnsupportedGame;
        res.game = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "UPDATE_REQUIRED" && parts.size() >= 4u) {
        res.kind = PacketKind::UpdateRequired;
        res.error_kind = DirectoryErrorKind::UpdateRequired;
        res.game = sanitize_protocol_text(parts[2], 32u);
        res.min_version = sanitize_protocol_text(parts[3], 32u);
        return res;
    }
    if (cmd == "RATE_LIMIT") {
        res.kind = PacketKind::RateLimit;
        res.error_kind = DirectoryErrorKind::RateLimit;
        return res;
    }
    if (cmd == "ROOM_CLOSED") {
        res.kind = PacketKind::RoomClosed;
        res.error_kind = DirectoryErrorKind::RoomClosed;
        if (parts.size() >= 3u) res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "TAKEN" && parts.size() >= 3u) {
        res.kind = PacketKind::Taken;
        res.error_kind = DirectoryErrorKind::Taken;
        res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "FULL") {
        res.kind = PacketKind::Full;
        res.error_kind = DirectoryErrorKind::Full;
        return res;
    }
    if (cmd == "ROOM_BUSY" && parts.size() >= 3u) {
        res.kind = PacketKind::RoomBusy;
        res.error_kind = DirectoryErrorKind::RoomBusy;
        res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "INVALID_NAME") {
        res.kind = PacketKind::InvalidName;
        res.error_kind = DirectoryErrorKind::InvalidName;
        if (parts.size() >= 3u) res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "INVALID_ROOM") {
        res.kind = PacketKind::InvalidRoom;
        res.error_kind = DirectoryErrorKind::InvalidRoom;
        if (parts.size() >= 3u) res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }
    if (cmd == "BLOCKED_NAME") {
        res.kind = PacketKind::BlockedName;
        res.error_kind = DirectoryErrorKind::BlockedName;
        if (parts.size() >= 3u) res.code = sanitize_protocol_text(parts[2], 32u);
        return res;
    }

    res.kind = PacketKind::Unknown;
    res.raw_kind = sanitize_protocol_text(cmd, 32u);
    return res;
}

std::string build_list3_request(std::string_view game_id, std::string_view token) {
    if (!is_valid_game_id(game_id)) return {};
    if (!token.empty() && !is_valid_challenge_token(token)) return {};
    std::string out(kProtocolPrefix);
    out.append("|LIST3|");
    out.append(game_id);
    if (!token.empty()) {
        out.push_back('|');
        out.append(token);
    }
    return out.size() <= kMaxPacketBytes ? out : std::string();
}

std::string build_lookup3_request(std::string_view game_id, std::string_view code, std::string_view token) {
    if (!is_valid_game_id(game_id) || !is_valid_room_code(code)) return {};
    if (!token.empty() && !is_valid_challenge_token(token)) return {};
    std::string out(kProtocolPrefix);
    out.append("|LOOKUP3|");
    out.append(game_id);
    out.push_back('|');
    out.append(code);
    if (!token.empty()) {
        out.push_back('|');
        out.append(token);
    }
    return out.size() <= kMaxPacketBytes ? out : std::string();
}

std::string build_ping_request(std::string_view game_id) {
    if (!is_valid_game_id(game_id)) return {};
    std::string out(kProtocolPrefix);
    out.append("|PING|");
    out.append(game_id);
    return out.size() <= kMaxPacketBytes ? out : std::string();
}

std::string build_menu_request(std::string_view game_id, std::uint32_t version, std::string_view name,
                               std::string_view state, std::string_view token) {
    if (!is_valid_game_id(game_id) || version == 0u || !is_valid_menu_state(state)) return {};
    if (!token.empty() && !is_valid_challenge_token(token)) return {};
    std::string clean_name;
    if (!sanitize_room_name_like(name, 32u, clean_name) || clean_name.empty()) return {};
    std::string out(kProtocolPrefix);
    out.append("|MENU|");
    out.append(game_id);
    out.push_back('|');
    out.append(std::to_string(version));
    out.push_back('|');
    out.append(clean_name);
    out.push_back('|');
    out.append(state);
    if (!token.empty()) {
        out.push_back('|');
        out.append(token);
    }
    return out.size() <= kMaxPacketBytes ? out : std::string();
}

std::string build_menu_leave_request() {
    std::string out(kProtocolPrefix);
    out.append("|MENU_LEAVE");
    return out;
}

psynet_ui::RoomEntry to_room_entry(const ParsedLobby& lobby, std::string_view server_address,
                                   std::uint32_t local_version) {
    psynet_ui::RoomEntry r;
    r.code = lobby.code;
    r.name = lobby.server_name;
    r.host_name = lobby.host_name;
    r.mode = lobby.mode;
    r.world = lobby.level;
    r.server_address = std::string(server_address);
    r.players = lobby.players;
    r.max_players = lobby.max_players;
    r.has_password = lobby.has_password;
    r.is_local = false;
    r.host_ping_ms = lobby.ping_ms;
    r.protocol_version = static_cast<int>(std::min<std::uint32_t>(
        lobby.version, static_cast<std::uint32_t>(std::numeric_limits<int>::max())));
    r.version_label = std::to_string(lobby.version);
    r.version_status = compute_version_status(lobby.version, local_version);
    r.other_game = false;
    return r;
}

psynet_ui::RoomEntry to_room_entry(const ParsedRoom& room, std::string_view server_address,
                                   std::uint32_t local_version) {
    psynet_ui::RoomEntry r;
    r.code = room.code;
    r.name = room.server_name;
    r.host_name = room.host_name;
    r.mode = room.mode;
    r.world = room.level;
    r.server_address = std::string(server_address);
    r.players = room.players;
    r.max_players = room.max_players;
    r.has_password = room.has_password;
    r.is_local = false;
    r.host_ping_ms = room.host_ping_ms;
    r.protocol_version = static_cast<int>(std::min<std::uint32_t>(
        room.version, static_cast<std::uint32_t>(std::numeric_limits<int>::max())));
    r.version_label = std::to_string(room.version);
    r.version_status = compute_version_status(room.version, local_version);
    r.other_game = false;
    return r;
}

} // namespace psynet_directory
