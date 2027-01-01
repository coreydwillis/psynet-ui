#include "psynet_ui/untrusted.h"

#include "psynet_ui/font.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

bool is_ascii_alpha(char ch) noexcept {
    const unsigned char c = static_cast<unsigned char>(ch);
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_ascii_digit(char ch) noexcept {
    const unsigned char c = static_cast<unsigned char>(ch);
    return c >= '0' && c <= '9';
}

bool is_ascii_alnum(char ch) noexcept {
    return is_ascii_alpha(ch) || is_ascii_digit(ch);
}

bool is_ascii_hex(char ch) noexcept {
    const unsigned char c = static_cast<unsigned char>(ch);
    return is_ascii_digit(ch) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_ascii_space(char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v';
}

char to_lower_char(char ch) noexcept {
    const unsigned char c = static_cast<unsigned char>(ch);
    return static_cast<char>(std::tolower(c));
}

bool iequals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0u; i < a.size(); ++i) {
        if (to_lower_char(a[i]) != to_lower_char(b[i])) return false;
    }
    return true;
}

bool istarts_with(std::string_view text, std::string_view prefix) noexcept {
    if (text.size() < prefix.size()) return false;
    return iequals(text.substr(0u, prefix.size()), prefix);
}

bool is_c0_or_c1_control(std::uint32_t cp) noexcept {
    if (cp < 0x20u) return true;
    if (cp >= 0x7Fu && cp <= 0x9Fu) return true;
    return false;
}

std::string trim_spaces(std::string_view s) {
    std::size_t start = 0u;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t')) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && (s[end - 1u] == ' ' || s[end - 1u] == '\t')) {
        --end;
    }
    return std::string(s.substr(start, end - start));
}

bool is_valid_host_char(char ch) noexcept {
    return is_ascii_alnum(ch) || ch == '-' || ch == '.' || ch == '_';
}

bool is_valid_code_char(char ch) noexcept {
    return is_ascii_alnum(ch) || ch == '-' || ch == '_';
}

bool parse_port_str(std::string_view text, std::uint16_t& out_port) noexcept {
    if (text.empty() || text.size() > 5u) return false;
    std::uint32_t val = 0u;
    for (char ch : text) {
        if (!is_ascii_digit(ch)) return false;
        val = val * 10u + static_cast<std::uint32_t>(ch - '0');
    }
    if (val == 0u || val > 65535u) return false;
    out_port = static_cast<std::uint16_t>(val);
    return true;
}

bool parse_host_and_optional_port(std::string_view authority, bool require_port,
                                  std::string& out_host, std::uint16_t& out_port) {
    out_host.clear();
    out_port = 0u;
    if (authority.empty()) return false;

    if (authority.front() == '[') {
        const std::size_t close = authority.find(']');
        if (close == std::string_view::npos || close <= 1u) return false;
        const std::string_view ipv6 = authority.substr(1u, close - 1u);
        bool saw_colon = false;
        for (char ch : ipv6) {
            if (ch == ':') {
                saw_colon = true;
            } else if (!is_ascii_hex(ch) && ch != '.') {
                return false;
            }
        }
        if (!saw_colon) return false;
        const std::string_view rest = authority.substr(close + 1u);
        if (rest.empty()) {
            if (require_port) return false;
            out_host.assign(ipv6);
            return true;
        }
        if (rest.front() != ':') return false;
        if (!parse_port_str(rest.substr(1u), out_port)) return false;
        out_host.assign(ipv6);
        return true;
    }

    const std::size_t colon = authority.find(':');
    if (colon != std::string_view::npos) {
        if (authority.find(':', colon + 1u) != std::string_view::npos) return false;
        const std::string_view host = authority.substr(0u, colon);
        if (host.empty()) return false;
        for (char ch : host) {
            if (!is_valid_host_char(ch)) return false;
        }
        if (!parse_port_str(authority.substr(colon + 1u), out_port)) return false;
        out_host.assign(host);
        return true;
    }

    if (require_port) return false;
    for (char ch : authority) {
        if (!is_valid_host_char(ch)) return false;
    }
    out_host.assign(authority);
    return true;
}

std::string redact_labeled_room_codes(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0u;
    while (i < text.size()) {
        const bool boundary = (i == 0u || !is_ascii_alnum(text[i - 1u]));
        if (boundary && istarts_with(text.substr(i), "room")) {
            std::size_t p = i + 4u;
            bool has_colon = false;
            if (p < text.size() && text[p] == ':') {
                has_colon = true;
                ++p;
            }
            if (p < text.size() && text[p] == ' ') {
                while (p < text.size() && text[p] == ' ') ++p;
                std::size_t code_end = p;
                bool has_digit_or_dash = false;
                while (code_end < text.size() && is_valid_code_char(text[code_end])) {
                    if (is_ascii_digit(text[code_end]) || text[code_end] == '-') {
                        has_digit_or_dash = true;
                    }
                    ++code_end;
                }
                const std::size_t code_len = code_end - p;
                if (code_len >= 2u && (has_colon || has_digit_or_dash)) {
                    out.append(text.data() + i, p - i);
                    out.append("****");
                    i = code_end;
                    continue;
                }
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

void replace_all_exact(std::string& text, std::string_view needle, std::string_view repl) {
    if (needle.empty()) return;
    std::size_t pos = 0u;
    while ((pos = text.find(needle, pos)) != std::string::npos) {
        text.replace(pos, needle.size(), repl);
        pos += repl.size();
    }
}

void scrub_kv_secrets(std::string& text) {
    static constexpr const char* kKeys[] = {
        "password", "passwd", "passphrase", "secret", "token", "room_code", "roomcode",
    };
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0u;
    while (i < text.size()) {
        bool matched = false;
        const bool boundary = (i == 0u || (!is_ascii_alnum(text[i - 1u]) && text[i - 1u] != '_'));
        if (boundary) {
            for (const char* key : kKeys) {
                const std::string_view kv(key);
                if (!istarts_with(text.substr(i), kv)) continue;
                std::size_t p = i + kv.size();
                if (p < text.size() && text[p] == '"') ++p;
                while (p < text.size() && (text[p] == ' ' || text[p] == '\t')) ++p;
                if (p >= text.size() || (text[p] != '=' && text[p] != ':')) continue;
                ++p;
                while (p < text.size() && (text[p] == ' ' || text[p] == '\t')) ++p;
                if (p < text.size() && text[p] == '"') {
                    ++p;
                    std::size_t v_end = p;
                    while (v_end < text.size() && text[v_end] != '"' && text[v_end] != '\n') ++v_end;
                    if (v_end > p) {
                        out.append(text.data() + i, p - i);
                        out.append("[REDACTED]");
                        i = v_end;
                        matched = true;
                        break;
                    }
                } else {
                    std::size_t v_end = p;
                    while (v_end < text.size() && !is_ascii_space(text[v_end]) &&
                           text[v_end] != ',' && text[v_end] != ';' && text[v_end] != '&' &&
                           text[v_end] != '}' && text[v_end] != ']') {
                        ++v_end;
                    }
                    if (v_end > p) {
                        out.append(text.data() + i, p - i);
                        out.append("[REDACTED]");
                        i = v_end;
                        matched = true;
                        break;
                    }
                }
            }
        }
        if (!matched) {
            out.push_back(text[i]);
            ++i;
        }
    }
    text.swap(out);
}

void scrub_slash_password_args(std::string& text) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0u;
    while (i < text.size()) {
        const bool boundary = (i == 0u || is_ascii_space(text[i - 1u]));
        std::size_t cmd_len = 0u;
        if (boundary && istarts_with(text.substr(i), "/password")) {
            cmd_len = 9u;
        } else if (boundary && istarts_with(text.substr(i), "/pass")) {
            cmd_len = 5u;
        }
        if (cmd_len > 0u && i + cmd_len < text.size() &&
            (text[i + cmd_len] == ' ' || text[i + cmd_len] == '\t')) {
            std::size_t p = i + cmd_len;
            while (p < text.size() && (text[p] == ' ' || text[p] == '\t')) ++p;
            std::size_t end = p;
            while (end < text.size() && text[end] != '\n' && text[end] != '\r') ++end;
            out.append(text.data() + i, p - i);
            if (end > p) out.append("[REDACTED]");
            i = end;
            continue;
        }
        out.push_back(text[i]);
        ++i;
    }
    text.swap(out);
}

void scrub_invites_and_uris(std::string& text) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0u;
    while (i < text.size()) {
        // Non-http(s) URI schemes with "://" are treated as invite URIs.
        const bool word_start = (i == 0u || is_ascii_space(text[i - 1u]) ||
                                 text[i - 1u] == '"' || text[i - 1u] == '\'' || text[i - 1u] == '(');
        if (word_start && is_ascii_alpha(text[i])) {
            std::size_t s = i;
            while (s < text.size() && (is_ascii_alnum(text[s]) || text[s] == '+' || text[s] == '-' || text[s] == '.')) {
                ++s;
            }
            if (s + 3u <= text.size() && text.substr(s, 3u) == "://") {
                const std::string_view scheme(text.data() + i, s - i);
                std::size_t end = s + 3u;
                bool has_fragment = false;
                while (end < text.size() && !is_ascii_space(text[end]) &&
                       text[end] != '"' && text[end] != '\'' && text[end] != ')' &&
                       text[end] != ',' && text[end] != ';') {
                    if (text[end] == '#') has_fragment = true;
                    ++end;
                }
                const bool is_web = iequals(scheme, "http") || iequals(scheme, "https");
                if (!is_web || has_fragment) {
                    out.append("[REDACTED_INVITE]");
                    i = end;
                    continue;
                }
            }
        }
        // CODE@host:port invites.
        if (word_start && is_valid_code_char(text[i])) {
            std::size_t c = i;
            while (c < text.size() && is_valid_code_char(text[c])) ++c;
            if (c > i && c < text.size() && text[c] == '@') {
                std::size_t h = c + 1u;
                while (h < text.size() && !is_ascii_space(text[h]) &&
                       text[h] != '"' && text[h] != '\'' && text[h] != ')' &&
                       text[h] != ',' && text[h] != ';') {
                    ++h;
                }
                std::string host;
                std::uint16_t port = 0u;
                if (parse_host_and_optional_port(std::string_view(text.data() + c + 1u, h - (c + 1u)),
                                                 true, host, port)) {
                    out.append("[REDACTED_INVITE]");
                    i = h;
                    continue;
                }
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    text.swap(out);
}

bool match_ipv4_at(std::string_view text, std::size_t pos, std::size_t& out_end) noexcept {
    std::size_t p = pos;
    for (int part = 0; part < 4; ++part) {
        if (part > 0) {
            if (p >= text.size() || text[p] != '.') return false;
            ++p;
        }
        const std::size_t d_start = p;
        int val = 0;
        while (p < text.size() && is_ascii_digit(text[p]) && (p - d_start) < 4u) {
            val = val * 10 + static_cast<int>(text[p] - '0');
            ++p;
        }
        if (p == d_start || (p - d_start) > 3u || val > 255) return false;
    }
    if (p < text.size() && (is_ascii_alnum(text[p]) || text[p] == '.')) return false;
    // Optional :port suffix.
    if (p < text.size() && text[p] == ':') {
        std::size_t port_start = p + 1u;
        std::size_t port_end = port_start;
        while (port_end < text.size() && is_ascii_digit(text[port_end])) ++port_end;
        std::uint16_t dummy = 0u;
        if (port_end > port_start &&
            parse_port_str(text.substr(port_start, port_end - port_start), dummy)) {
            p = port_end;
        }
    }
    out_end = p;
    return true;
}

bool match_ipv6_at(std::string_view text, std::size_t pos, std::size_t& out_end) noexcept {
    if (pos >= text.size()) return false;
    if (text[pos] == '[') {
        const std::size_t close = text.find(']', pos + 1u);
        if (close == std::string_view::npos || close <= pos + 1u) return false;
        const std::string_view inner = text.substr(pos + 1u, close - pos - 1u);
        bool saw_colon = false;
        for (char ch : inner) {
            if (ch == ':') saw_colon = true;
            else if (!is_ascii_hex(ch) && ch != '.') return false;
        }
        if (!saw_colon) return false;
        std::size_t p = close + 1u;
        if (p < text.size() && text[p] == ':') {
            std::size_t port_end = p + 1u;
            while (port_end < text.size() && is_ascii_digit(text[port_end])) ++port_end;
            std::uint16_t dummy = 0u;
            if (port_end > p + 1u && parse_port_str(text.substr(p + 1u, port_end - (p + 1u)), dummy)) {
                p = port_end;
            }
        }
        out_end = p;
        return true;
    }

    // Bare IPv6 tokens containing at least two colons and only hex/colon chars.
    std::size_t p = pos;
    int colons = 0;
    int hex_chars = 0;
    while (p < text.size() && (is_ascii_hex(text[p]) || text[p] == ':')) {
        if (text[p] == ':') ++colons;
        else ++hex_chars;
        ++p;
    }
    if (colons >= 2 && hex_chars >= 1) {
        if (p < text.size() && is_ascii_alnum(text[p])) return false;
        out_end = p;
        return true;
    }
    return false;
}

void scrub_ip_addresses(std::string& text) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0u;
    while (i < text.size()) {
        const bool boundary = (i == 0u || (!is_ascii_alnum(text[i - 1u]) && text[i - 1u] != '.' && text[i - 1u] != ':'));
        if (boundary) {
            std::size_t end = 0u;
            if (match_ipv4_at(text, i, end)) {
                out.append("[REDACTED_ADDR]");
                i = end;
                continue;
            }
            if (match_ipv6_at(text, i, end)) {
                out.append("[REDACTED_ADDR]");
                i = end;
                continue;
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    text.swap(out);
}

} // namespace

bool is_bidi_control(std::uint32_t cp) noexcept {
    return cp == 0x061Cu ||
           (cp >= 0x200Eu && cp <= 0x200Fu) ||
           (cp >= 0x202Au && cp <= 0x202Eu) ||
           (cp >= 0x2066u && cp <= 0x2069u);
}

bool is_zero_width_or_invisible(std::uint32_t cp) noexcept {
    return cp == 0x00ADu ||
           cp == 0x034Fu ||
           cp == 0x180Eu ||
           (cp >= 0x200Bu && cp <= 0x200Du) ||
           (cp >= 0x2060u && cp <= 0x2064u) ||
           cp == 0xFEFFu;
}

bool is_combining_mark(std::uint32_t cp) noexcept {
    return (cp >= 0x0300u && cp <= 0x036Fu) ||
           (cp >= 0x0483u && cp <= 0x0489u) ||
           (cp >= 0x0591u && cp <= 0x05BDu) ||
           (cp >= 0x0610u && cp <= 0x061Au) ||
           (cp >= 0x064Bu && cp <= 0x065Fu) ||
           cp == 0x0670u ||
           (cp >= 0x1AB0u && cp <= 0x1AFFu) ||
           (cp >= 0x1DC0u && cp <= 0x1DFFu) ||
           (cp >= 0x20D0u && cp <= 0x20FFu) ||
           (cp >= 0x3099u && cp <= 0x309Au) ||
           (cp >= 0xFE00u && cp <= 0xFE0Fu) ||
           (cp >= 0xFE20u && cp <= 0xFE2Fu) ||
           (cp >= 0xE0100u && cp <= 0xE01EFu);
}

std::string sanitize_untrusted_text(std::string_view input, const TextSanitizeOptions& opts) {
    if (input.empty() || opts.max_codepoints == 0u) return {};

    std::string out;
    out.reserve(input.size());
    std::size_t emitted_cps = 0u;
    int combining_run = 0;
    bool has_base = false;
    std::size_t pos = 0u;

    while (pos < input.size() && emitted_cps < opts.max_codepoints) {
        const Utf8Step step = decode_utf8_next(input, pos);
        pos = step.next;
        const std::uint32_t cp = step.codepoint;

        if (cp == '\n' || cp == '\r') {
            if (opts.allow_newlines) {
                if (cp == '\r') continue;
                out.push_back('\n');
                ++emitted_cps;
                combining_run = 0;
                has_base = false;
            }
            continue;
        }
        if (cp == '\t') {
            out.push_back(' ');
            ++emitted_cps;
            combining_run = 0;
            has_base = false;
            continue;
        }
        if (is_c0_or_c1_control(cp)) continue;
        if (is_bidi_control(cp)) continue;
        if (opts.strip_zero_width && is_zero_width_or_invisible(cp)) continue;

        if (is_combining_mark(cp)) {
            if (!has_base || opts.max_combining_marks <= 0 || combining_run >= opts.max_combining_marks) {
                continue;
            }
            ++combining_run;
            out.append(encode_utf8(cp));
            ++emitted_cps;
            continue;
        }

        out.append(encode_utf8(cp));
        ++emitted_cps;
        combining_run = 0;
        has_base = (cp != ' ');
    }

    if (opts.trim_whitespace) {
        return trim_spaces(out);
    }
    return out;
}

std::string sanitize_player_name(std::string_view input) {
    TextSanitizeOptions opts;
    opts.max_codepoints = 32u;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    return sanitize_untrusted_text(input, opts);
}

std::string sanitize_room_name(std::string_view input) {
    TextSanitizeOptions opts;
    opts.max_codepoints = 64u;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    return sanitize_untrusted_text(input, opts);
}

std::string sanitize_untrusted_message(std::string_view input) {
    TextSanitizeOptions opts;
    opts.max_codepoints = 256u;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = false;
    opts.trim_whitespace = false;
    return sanitize_untrusted_text(input, opts);
}

std::string sanitize_untrusted_rule_text(std::string_view input) {
    TextSanitizeOptions opts;
    opts.max_codepoints = 128u;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    return sanitize_untrusted_text(input, opts);
}

PlayerCountBounds clamp_player_counts(int players, int max_players) noexcept {
    PlayerCountBounds out;
    out.max_players = std::clamp(max_players, 0, static_cast<int>(kMaxPlayers));
    out.players = std::max(0, players);
    if (out.max_players > 0) {
        out.players = std::min(out.players, out.max_players);
    } else {
        out.players = std::min(out.players, static_cast<int>(kMaxPlayers));
    }
    return out;
}

int clamp_ping_ms(int ping_ms) noexcept {
    if (ping_ms < 0) return -1;
    return std::min(ping_ms, kMaxPingMs);
}

bool sanitize_radar_blip(const RadarBlip& in, RadarBlip& out) {
    if (!std::isfinite(in.rel_x) || !std::isfinite(in.rel_y)) {
        return false;
    }
    out = in;
    out.rel_x = std::clamp(in.rel_x, -1.0f, 1.0f);
    out.rel_y = std::clamp(in.rel_y, -1.0f, 1.0f);
    out.dist_meters = std::isfinite(in.dist_meters) ? std::clamp(in.dist_meters, 0.0f, 99999.0f) : 0.0f;
    out.label = sanitize_player_name(in.label);
    return true;
}

SessionSnapshot sanitize_session_snapshot(const SessionSnapshot& in, const PrivacyOptions& privacy) {
    SessionSnapshot out;
    out.connection = in.connection;
    out.is_host = in.is_host;
    out.room_code = mask_room_code_for_display(sanitize_room_name(in.room_code), privacy);
    out.failure_reason = sanitize_untrusted_message(in.failure_reason);
    out.relay_ping_ms = clamp_ping_ms(in.relay_ping_ms);

    const std::size_t count = std::min(in.players.size(), kMaxPlayers);
    const PlayerCountBounds bounds = clamp_player_counts(static_cast<int>(count), in.max_players);
    out.max_players = bounds.max_players;
    out.players.reserve(count);
    for (std::size_t i = 0u; i < count; ++i) {
        PlayerEntry p = in.players[i];
        p.id = sanitize_player_name(p.id);
        p.name = sanitize_player_name(p.name);
        p.role = sanitize_player_name(p.role);
        p.location = sanitize_room_name(p.location);
        p.ping_ms = clamp_ping_ms(p.ping_ms);
        out.players.push_back(std::move(p));
    }
    return out;
}

CatalogSnapshot sanitize_catalog_snapshot(const CatalogSnapshot& in) {
    CatalogSnapshot out;
    const std::size_t mode_n = std::min(in.modes.size(), kMaxRooms);
    out.modes.reserve(mode_n);
    for (std::size_t i = 0u; i < mode_n; ++i) {
        ModeEntry m = in.modes[i];
        m.id = sanitize_untrusted_rule_text(m.id);
        m.name = sanitize_room_name(m.name);
        m.description = sanitize_untrusted_message(m.description);
        m.min_players = std::clamp(m.min_players, 0, static_cast<int>(kMaxPlayers));
        m.max_players = std::clamp(m.max_players, m.min_players, static_cast<int>(kMaxPlayers));
        out.modes.push_back(std::move(m));
    }

    const std::size_t world_n = std::min(in.worlds.size(), kMaxRooms);
    out.worlds.reserve(world_n);
    for (std::size_t i = 0u; i < world_n; ++i) {
        WorldEntry w = in.worlds[i];
        w.id = sanitize_untrusted_rule_text(w.id);
        w.name = sanitize_room_name(w.name);
        w.group = sanitize_room_name(w.group);
        out.worlds.push_back(std::move(w));
    }

    const std::size_t char_n = std::min(in.characters.size(), kMaxRooms);
    out.characters.reserve(char_n);
    for (std::size_t i = 0u; i < char_n; ++i) {
        CharacterEntry c = in.characters[i];
        c.id = sanitize_untrusted_rule_text(c.id);
        c.name = sanitize_player_name(c.name);
        c.group = sanitize_room_name(c.group);
        out.characters.push_back(std::move(c));
    }

    const std::size_t slot_n = std::min(in.save_slots.size(), kMaxRooms);
    out.save_slots.reserve(slot_n);
    for (std::size_t i = 0u; i < slot_n; ++i) {
        SaveSlotEntry s = in.save_slots[i];
        s.id = sanitize_untrusted_rule_text(s.id);
        s.label = sanitize_room_name(s.label);
        s.summary = sanitize_untrusted_message(s.summary);
        out.save_slots.push_back(std::move(s));
    }

    const std::size_t rule_n = std::min(in.rules.size(), kMaxRules);
    out.rules.reserve(rule_n);
    for (std::size_t i = 0u; i < rule_n; ++i) {
        RuleEntry r = in.rules[i];
        r.id = sanitize_untrusted_rule_text(r.id);
        r.label = sanitize_untrusted_rule_text(r.label);
        r.value_text = sanitize_untrusted_rule_text(r.value_text);
        r.description = sanitize_untrusted_message(r.description);
        out.rules.push_back(std::move(r));
    }
    return out;
}

HudSnapshot sanitize_hud_snapshot(const HudSnapshot& in) {
    HudSnapshot out;
    out.fps = std::clamp(in.fps, 0, kMaxFps);
    out.status_text = sanitize_untrusted_message(in.status_text);
    out.roster_title = sanitize_room_name(in.roster_title);

    out.mode_panel = in.mode_panel;
    out.mode_panel.title = sanitize_room_name(in.mode_panel.title);
    out.mode_panel.subtitle = sanitize_untrusted_message(in.mode_panel.subtitle);
    out.mode_panel.role_banner = sanitize_room_name(in.mode_panel.role_banner);
    out.mode_panel.center_alert = sanitize_untrusted_message(in.mode_panel.center_alert);
    out.mode_panel.progress_fraction =
        std::isfinite(in.mode_panel.progress_fraction)
            ? (in.mode_panel.progress_fraction < 0.0f ? -1.0f : std::min(in.mode_panel.progress_fraction, 1.0f))
            : -1.0f;
    out.mode_panel.progress_label = sanitize_room_name(in.mode_panel.progress_label);
    out.mode_panel.hotkey_strip = sanitize_untrusted_message(in.mode_panel.hotkey_strip);
    out.mode_panel.radar_footer = sanitize_room_name(in.mode_panel.radar_footer);
    if (!std::isfinite(out.mode_panel.radar_heading_x) || !std::isfinite(out.mode_panel.radar_heading_y)) {
        out.mode_panel.radar_heading_x = 0.0f;
        out.mode_panel.radar_heading_y = 1.0f;
    }

    const std::size_t score_n = std::min(in.mode_panel.scoreboard_lines.size(), kMaxScoreboardLines);
    out.mode_panel.scoreboard_lines.clear();
    out.mode_panel.scoreboard_lines.reserve(score_n);
    for (std::size_t i = 0u; i < score_n; ++i) {
        out.mode_panel.scoreboard_lines.push_back(sanitize_untrusted_message(in.mode_panel.scoreboard_lines[i]));
    }

    out.mode_panel.radar_blips.clear();
    for (const RadarBlip& b : in.mode_panel.radar_blips) {
        if (out.mode_panel.radar_blips.size() >= kMaxRadarBlips) break;
        RadarBlip clean;
        if (sanitize_radar_blip(b, clean)) {
            out.mode_panel.radar_blips.push_back(std::move(clean));
        }
    }

    const std::size_t toast_n = std::min(in.toasts.size(), kMaxMessages);
    out.toasts.reserve(toast_n);
    for (std::size_t i = 0u; i < toast_n; ++i) {
        HudToast t = in.toasts[i];
        t.text = sanitize_untrusted_message(t.text);
        t.sender = sanitize_player_name(t.sender);
        t.age_sec = std::isfinite(t.age_sec) ? std::max(0.0f, t.age_sec) : 0.0f;
        t.duration_sec = std::isfinite(t.duration_sec) ? std::max(0.1f, t.duration_sec) : 10.0f;
        out.toasts.push_back(std::move(t));
    }

    out.chat = in.chat;
    out.chat.prompt_title = sanitize_room_name(in.chat.prompt_title);
    out.chat.ghost_suffix = sanitize_untrusted_message(in.chat.ghost_suffix);
    out.chat.hint_line = sanitize_untrusted_message(in.chat.hint_line);
    const std::size_t match_n = std::min(in.chat.autocomplete_matches.size(), kMaxCommands);
    out.chat.autocomplete_matches.resize(match_n);
    for (std::size_t i = 0u; i < match_n; ++i) {
        out.chat.autocomplete_matches[i] = sanitize_untrusted_rule_text(in.chat.autocomplete_matches[i]);
    }
    const std::size_t line_n = std::min(in.chat.recent_lines.size(), kMaxMessages);
    out.chat.recent_lines.resize(line_n);
    out.chat.recent_kinds.resize(std::min(in.chat.recent_kinds.size(), line_n));
    out.chat.recent_senders.resize(std::min(in.chat.recent_senders.size(), line_n));
    for (std::size_t i = 0u; i < line_n; ++i) {
        out.chat.recent_lines[i] = sanitize_untrusted_message(in.chat.recent_lines[i]);
        if (i < out.chat.recent_senders.size()) {
            out.chat.recent_senders[i] = sanitize_player_name(out.chat.recent_senders[i]);
        }
    }

    const std::size_t zone_n = std::min(in.safe_zones.zones.size(), kMaxSafeZones);
    out.safe_zones.zones.clear();
    out.safe_zones.zones.reserve(zone_n);
    for (std::size_t i = 0u; i < zone_n; ++i) {
        SafeZone z = in.safe_zones.zones[i];
        z.name = sanitize_untrusted_rule_text(z.name);
        if (!std::isfinite(z.x_frac) || !std::isfinite(z.y_frac) ||
            !std::isfinite(z.w_frac) || !std::isfinite(z.h_frac)) {
            continue;
        }
        z.x_frac = std::clamp(z.x_frac, 0.0f, 1.0f);
        z.y_frac = std::clamp(z.y_frac, 0.0f, 1.0f);
        z.w_frac = std::clamp(z.w_frac, 0.0f, 1.0f);
        z.h_frac = std::clamp(z.h_frac, 0.0f, 1.0f);
        out.safe_zones.zones.push_back(std::move(z));
    }
    return out;
}

namespace {

std::string sanitize_single_line_token(std::string_view input, std::size_t max_cp = 128u) {
    TextSanitizeOptions opts;
    opts.max_codepoints = max_cp;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    return sanitize_untrusted_text(input, opts);
}

bool is_valid_endpoint_addr(std::string_view raw) {
    if (raw.empty() || raw.size() > 260u) return false;
    if (raw.find('/') != std::string_view::npos || raw.find('@') != std::string_view::npos ||
        raw.find('#') != std::string_view::npos || raw.find('?') != std::string_view::npos) {
        return false;
    }
    std::string candidate(raw);
    const std::size_t colon = candidate.find(':');
    if (colon == std::string::npos) {
        candidate.append(":27779");
    } else if (candidate.front() != '[' && candidate.find(':', colon + 1u) != std::string::npos) {
        candidate = "[" + candidate + "]:27779";
    }
    const InviteParseResult parsed = parse_invite(candidate);
    return parsed.ok && parsed.kind == InviteKind::DirectAddress && !parsed.host.empty() && parsed.port > 0u;
}

RoomEntry sanitize_room_entry(const RoomEntry& in) {
    RoomEntry out = in;
    out.code = sanitize_single_line_token(in.code, 32u);
    out.name = sanitize_room_name(in.name);
    out.host_name = sanitize_player_name(in.host_name);
    out.mode = sanitize_single_line_token(in.mode, 48u);
    out.world = sanitize_single_line_token(in.world, 48u);
    out.server_address = sanitize_single_line_token(in.server_address, 260u);
    if (!out.server_address.empty() && !is_valid_endpoint_addr(out.server_address)) {
        out.server_address.clear();
    }
    out.direct_address = sanitize_single_line_token(in.direct_address, 260u);
    if (!out.direct_address.empty() && !is_valid_endpoint_addr(out.direct_address)) {
        out.direct_address.clear();
    }
    out.fingerprint = sanitize_single_line_token(in.fingerprint, 128u);
    const PlayerCountBounds counts = clamp_player_counts(in.players, in.max_players);
    out.players = counts.players;
    out.max_players = counts.max_players;
    out.host_ping_ms = clamp_ping_ms(in.host_ping_ms);
    out.direct_ping_ms = clamp_ping_ms(in.direct_ping_ms);
    out.protocol_version = std::max(0, in.protocol_version);
    out.version_label = sanitize_single_line_token(in.version_label, 32u);
    return out;
}

} // namespace

LobbySnapshot sanitize_lobby_snapshot(const LobbySnapshot& in) {
    LobbySnapshot out;
    out.online_status = in.online_status;
    out.online_error_code = sanitize_single_line_token(in.online_error_code, 64u);
    out.online_error_message = sanitize_single_line_token(in.online_error_message, 160u);
    out.local_status = in.local_status;
    out.active_server = sanitize_single_line_token(in.active_server, 260u);
    if (!out.active_server.empty() && !is_valid_endpoint_addr(out.active_server)) {
        out.active_server.clear();
    }
    out.server_ping_ms = clamp_ping_ms(in.server_ping_ms);
    out.local_protocol_version = std::max(0, in.local_protocol_version);
    out.local_version_label = sanitize_single_line_token(in.local_version_label, 32u);

    const std::size_t online_n = std::min(in.online_rooms.size(), kMaxRooms);
    out.online_rooms.reserve(online_n);
    for (std::size_t i = 0u; i < online_n; ++i) {
        const bool had_srv = !in.online_rooms[i].server_address.empty();
        RoomEntry r = sanitize_room_entry(in.online_rooms[i]);
        if (had_srv && r.server_address.empty()) continue;
        r.is_local = false;
        out.online_rooms.push_back(std::move(r));
    }

    const std::size_t local_n = std::min(in.local_rooms.size(), kMaxRooms);
    out.local_rooms.reserve(local_n);
    for (std::size_t i = 0u; i < local_n; ++i) {
        const bool had_dir = !in.local_rooms[i].direct_address.empty();
        RoomEntry r = sanitize_room_entry(in.local_rooms[i]);
        if (had_dir && r.direct_address.empty()) continue;
        r.is_local = true;
        out.local_rooms.push_back(std::move(r));
    }

    const std::size_t srv_n = std::min(in.servers.size(), kMaxServers);
    out.servers.reserve(srv_n);
    for (std::size_t i = 0u; i < srv_n; ++i) {
        ServerEntry s = in.servers[i];
        s.address = sanitize_single_line_token(s.address, 260u);
        if (!s.address.empty() && !is_valid_endpoint_addr(s.address)) continue;
        s.name = sanitize_room_name(s.name);
        s.ping_ms = clamp_ping_ms(s.ping_ms);
        s.public_rooms = (s.public_rooms < 0) ? -1 : std::min(s.public_rooms, static_cast<int>(kMaxRooms));
        s.total_rooms = (s.total_rooms < 0) ? -1 : std::min(s.total_rooms, 9999);
        out.servers.push_back(std::move(s));
    }

    out.lookup.request_id = in.lookup.request_id;
    out.lookup.state = in.lookup.state;
    out.lookup.query_code = sanitize_single_line_token(in.lookup.query_code, 32u);
    out.lookup.server_address = sanitize_single_line_token(in.lookup.server_address, 260u);
    if (!out.lookup.server_address.empty() && !is_valid_endpoint_addr(out.lookup.server_address)) {
        out.lookup.server_address.clear();
    }
    out.lookup.room = sanitize_room_entry(in.lookup.room);
    out.lookup.error_code = sanitize_single_line_token(in.lookup.error_code, 64u);
    out.lookup.error_message = sanitize_single_line_token(in.lookup.error_message, 160u);
    return out;
}

OverlayFrameState sanitize_overlay_frame(const OverlayFrameState& in, const PrivacyOptions& privacy) {
    OverlayFrameState out = in;
    out.fps = std::clamp(in.fps, 0, kMaxFps);
    out.time_sec = std::isfinite(in.time_sec) ? std::max(0.0f, in.time_sec) : 0.0f;
    out.modal_open_sec = std::isfinite(in.modal_open_sec) ? std::max(0.0f, in.modal_open_sec) : 1.0f;
    out.status_line = sanitize_untrusted_message(in.status_line);
    if (privacy.hide_room_codes) {
        out.status_line = redact_labeled_room_codes(out.status_line);
    }

    const std::size_t toast_n = std::min(in.toasts.size(), kMaxMessages);
    out.toasts.clear();
    out.toasts.reserve(toast_n);
    const std::size_t toast_start = in.toasts.size() - toast_n;
    for (std::size_t i = toast_start; i < in.toasts.size(); ++i) {
        HudToast t = in.toasts[i];
        t.text = sanitize_untrusted_message(t.text);
        t.sender = sanitize_player_name(t.sender);
        t.age_sec = std::isfinite(t.age_sec) ? std::max(0.0f, t.age_sec) : 0.0f;
        t.duration_sec = std::isfinite(t.duration_sec) ? std::max(0.1f, t.duration_sec) : 10.0f;
        out.toasts.push_back(std::move(t));
    }

    const std::size_t roster_n = std::min(in.roster_lines.size(), kMaxPlayers + 1u);
    out.roster_lines.resize(roster_n);
    for (std::size_t i = 0u; i < roster_n; ++i) {
        out.roster_lines[i] = sanitize_untrusted_message(in.roster_lines[i]);
    }

    out.mode_panel.title = sanitize_room_name(in.mode_panel.title);
    out.mode_panel.subtitle = sanitize_untrusted_message(in.mode_panel.subtitle);
    out.mode_panel.role_banner = sanitize_room_name(in.mode_panel.role_banner);
    out.mode_panel.center_alert = sanitize_untrusted_message(in.mode_panel.center_alert);
    out.mode_panel.progress_fraction =
        std::isfinite(in.mode_panel.progress_fraction)
            ? (in.mode_panel.progress_fraction < 0.0f ? -1.0f : std::min(in.mode_panel.progress_fraction, 1.0f))
            : -1.0f;
    out.mode_panel.progress_label = sanitize_room_name(in.mode_panel.progress_label);
    out.mode_panel.hotkey_strip = sanitize_untrusted_message(in.mode_panel.hotkey_strip);
    out.mode_panel.radar_footer = sanitize_room_name(in.mode_panel.radar_footer);
    if (!std::isfinite(out.mode_panel.radar_heading_x) || !std::isfinite(out.mode_panel.radar_heading_y)) {
        out.mode_panel.radar_heading_x = 0.0f;
        out.mode_panel.radar_heading_y = 1.0f;
    }
    const std::size_t score_n = std::min(in.mode_panel.scoreboard_lines.size(), kMaxScoreboardLines);
    out.mode_panel.scoreboard_lines.resize(score_n);
    for (std::size_t i = 0u; i < score_n; ++i) {
        out.mode_panel.scoreboard_lines[i] = sanitize_untrusted_message(in.mode_panel.scoreboard_lines[i]);
    }
    out.mode_panel.radar_blips.clear();
    for (const RadarBlip& b : in.mode_panel.radar_blips) {
        if (out.mode_panel.radar_blips.size() >= kMaxRadarBlips) break;
        RadarBlip clean;
        if (sanitize_radar_blip(b, clean)) {
            out.mode_panel.radar_blips.push_back(std::move(clean));
        }
    }

    out.chat_overlay.prompt_title = sanitize_room_name(in.chat_overlay.prompt_title);
    out.chat_overlay.input_text = sanitize_untrusted_message(in.chat_overlay.input_text);
    if (out.chat_overlay.cursor_pos >= 0) {
        std::size_t pos = std::min<std::size_t>(static_cast<std::size_t>(out.chat_overlay.cursor_pos),
                                                out.chat_overlay.input_text.size());
        while (pos > 0u &&
               (static_cast<unsigned char>(out.chat_overlay.input_text[pos]) & 0xC0u) == 0x80u) {
            --pos;
        }
        out.chat_overlay.cursor_pos = static_cast<int>(pos);
    } else {
        out.chat_overlay.cursor_pos = -1;
    }
    out.chat_overlay.ghost_suffix = sanitize_untrusted_message(in.chat_overlay.ghost_suffix);
    out.chat_overlay.hint_line = sanitize_untrusted_message(in.chat_overlay.hint_line);
    const std::size_t match_n = std::min(in.chat_overlay.autocomplete_matches.size(), kMaxCommands);
    out.chat_overlay.autocomplete_matches.resize(match_n);
    for (std::size_t i = 0u; i < match_n; ++i) {
        out.chat_overlay.autocomplete_matches[i] = sanitize_untrusted_rule_text(in.chat_overlay.autocomplete_matches[i]);
    }
    const std::size_t line_n = std::min(in.chat_overlay.recent_lines.size(), kMaxMessages);
    const std::size_t line_start = in.chat_overlay.recent_lines.size() - line_n;
    out.chat_overlay.recent_lines.clear();
    out.chat_overlay.recent_kinds.clear();
    out.chat_overlay.recent_senders.clear();
    for (std::size_t i = line_start; i < in.chat_overlay.recent_lines.size(); ++i) {
        out.chat_overlay.recent_lines.push_back(sanitize_untrusted_message(in.chat_overlay.recent_lines[i]));
        if (i < in.chat_overlay.recent_kinds.size()) {
            out.chat_overlay.recent_kinds.push_back(in.chat_overlay.recent_kinds[i]);
        }
        if (i < in.chat_overlay.recent_senders.size()) {
            out.chat_overlay.recent_senders.push_back(sanitize_player_name(in.chat_overlay.recent_senders[i]));
        }
    }

    out.quick_menu.title = sanitize_room_name(in.quick_menu.title);
    out.quick_menu.subtitle = sanitize_untrusted_message(in.quick_menu.subtitle);
    if (privacy.hide_room_codes) {
        out.quick_menu.subtitle = redact_labeled_room_codes(out.quick_menu.subtitle);
    }
    out.quick_menu.footer_hint = sanitize_untrusted_message(in.quick_menu.footer_hint);
    const std::size_t tab_n = std::min(in.quick_menu.tabs.size(), kMaxMenuTabs);
    out.quick_menu.tabs.resize(tab_n);
    for (std::size_t i = 0u; i < tab_n; ++i) {
        out.quick_menu.tabs[i] = sanitize_room_name(in.quick_menu.tabs[i]);
    }
    const std::size_t row_n = std::min(in.quick_menu.rows.size(), kMaxMenuRowsPerTab);
    out.quick_menu.rows.resize(row_n);
    for (std::size_t i = 0u; i < row_n; ++i) {
        MenuRow& r = out.quick_menu.rows[i];
        r.label = sanitize_untrusted_rule_text(r.label);
        r.description = sanitize_untrusted_message(r.description);
        r.value_text = sanitize_untrusted_rule_text(r.value_text);
        r.group = sanitize_room_name(r.group);
        r.shortcut = sanitize_untrusted_rule_text(r.shortcut);
        r.disabled_reason = sanitize_untrusted_message(r.disabled_reason);
    }
    const std::size_t item_n = std::min(in.quick_menu.items.size(), kMaxMenuRowsPerTab);
    out.quick_menu.items.resize(item_n);
    for (std::size_t i = 0u; i < item_n; ++i) {
        out.quick_menu.items[i] = sanitize_untrusted_rule_text(in.quick_menu.items[i]);
    }
    const std::size_t sc_n = std::min(in.quick_menu.shortcuts.size(), kMaxMenuRowsPerTab);
    out.quick_menu.shortcuts.resize(sc_n);
    for (std::size_t i = 0u; i < sc_n; ++i) {
        out.quick_menu.shortcuts[i] = sanitize_untrusted_rule_text(in.quick_menu.shortcuts[i]);
    }
    const std::size_t br_n = std::min(in.quick_menu.section_breaks.size(), kMaxMenuRowsPerTab);
    out.quick_menu.section_breaks.resize(br_n);
    for (std::size_t i = 0u; i < br_n; ++i) {
        out.quick_menu.section_breaks[i] = sanitize_room_name(in.quick_menu.section_breaks[i]);
    }

    out.rules_popup.title = sanitize_room_name(in.rules_popup.title);
    out.rules_popup.subtitle = sanitize_untrusted_message(in.rules_popup.subtitle);
    out.rules_popup.footer_hint = sanitize_untrusted_message(in.rules_popup.footer_hint);
    if (privacy.hide_room_codes) {
        out.rules_popup.title = redact_labeled_room_codes(out.rules_popup.title);
        out.rules_popup.subtitle = redact_labeled_room_codes(out.rules_popup.subtitle);
        out.rules_popup.footer_hint = redact_labeled_room_codes(out.rules_popup.footer_hint);
    }
    const std::size_t popup_row_n = std::min(in.rules_popup.rows.size(), kMaxMenuRowsPerTab);
    out.rules_popup.rows.resize(popup_row_n);
    for (std::size_t i = 0u; i < popup_row_n; ++i) {
        MenuRow& r = out.rules_popup.rows[i];
        r.label = sanitize_untrusted_rule_text(r.label);
        r.description = sanitize_untrusted_message(r.description);
        r.value_text = sanitize_untrusted_rule_text(r.value_text);
        r.group = sanitize_room_name(r.group);
        if (privacy.hide_room_codes) {
            r.label = redact_labeled_room_codes(r.label);
            r.description = redact_labeled_room_codes(r.description);
            r.value_text = redact_labeled_room_codes(r.value_text);
            r.group = redact_labeled_room_codes(r.group);
        }
    }

    out.radial_wheel.title = sanitize_room_name(in.radial_wheel.title);
    out.radial_wheel.center_subtitle = sanitize_untrusted_message(in.radial_wheel.center_subtitle);
    out.radial_wheel.footer_hint = sanitize_untrusted_message(in.radial_wheel.footer_hint);
    if (privacy.hide_room_codes) {
        out.radial_wheel.title = redact_labeled_room_codes(out.radial_wheel.title);
        out.radial_wheel.center_subtitle = redact_labeled_room_codes(out.radial_wheel.center_subtitle);
        out.radial_wheel.footer_hint = redact_labeled_room_codes(out.radial_wheel.footer_hint);
    }
    const std::size_t wheel_n = std::min(in.radial_wheel.items.size(), kMaxWheelItems);
    out.radial_wheel.items.resize(wheel_n);
    for (std::size_t i = 0u; i < wheel_n; ++i) {
        RadialWheelItem& item = out.radial_wheel.items[i];
        item.label = sanitize_untrusted_rule_text(item.label);
        item.subtitle = sanitize_untrusted_message(item.subtitle);
        item.badge = sanitize_untrusted_rule_text(item.badge);
        item.shortcut = sanitize_untrusted_rule_text(item.shortcut);
        item.disabled_reason = sanitize_untrusted_message(item.disabled_reason);
        if (privacy.hide_room_codes) {
            item.label = redact_labeled_room_codes(item.label);
            item.subtitle = redact_labeled_room_codes(item.subtitle);
            item.badge = redact_labeled_room_codes(item.badge);
            item.shortcut = redact_labeled_room_codes(item.shortcut);
            item.disabled_reason = redact_labeled_room_codes(item.disabled_reason);
        }
    }

    const std::size_t cp_n = std::min(in.custom_panels.size(), kMaxCustomHudPanels);
    out.custom_panels.resize(cp_n);
    for (std::size_t i = 0u; i < cp_n; ++i) {
        CustomHudPanel& p = out.custom_panels[i];
        p.title = sanitize_room_name(p.title);
        p.subtitle = sanitize_untrusted_message(p.subtitle);
        p.progress_label = sanitize_room_name(p.progress_label);
        p.progress_fraction =
            std::isfinite(p.progress_fraction)
                ? (p.progress_fraction < 0.0f ? -1.0f : std::min(p.progress_fraction, 1.0f))
                : -1.0f;
        if (privacy.hide_room_codes) {
            p.title = redact_labeled_room_codes(p.title);
            p.subtitle = redact_labeled_room_codes(p.subtitle);
            p.progress_label = redact_labeled_room_codes(p.progress_label);
        }
        const std::size_t r_n = std::min(p.rows.size(), std::size_t{16u});
        p.rows.resize(r_n);
        for (std::size_t ri = 0u; ri < r_n; ++ri) {
            MenuRow& r = p.rows[ri];
            r.label = sanitize_untrusted_rule_text(r.label);
            r.description = sanitize_untrusted_message(r.description);
            r.value_text = sanitize_untrusted_rule_text(r.value_text);
            r.group = sanitize_room_name(r.group);
            if (privacy.hide_room_codes) {
                r.label = redact_labeled_room_codes(r.label);
                r.description = redact_labeled_room_codes(r.description);
                r.value_text = redact_labeled_room_codes(r.value_text);
                r.group = redact_labeled_room_codes(r.group);
            }
        }
    }

    ThemePreviewOverlayState& tp = out.theme_preview;
    tp.title = sanitize_room_name(tp.title);
    tp.message_text = sanitize_untrusted_message(tp.message_text);
    tp.card_title = sanitize_room_name(tp.card_title);
    tp.card_body = sanitize_untrusted_message(tp.card_body);
    tp.selected_row_label = sanitize_untrusted_rule_text(tp.selected_row_label);
    tp.selected_row_value = sanitize_untrusted_rule_text(tp.selected_row_value);
    tp.font_sample = sanitize_untrusted_message(tp.font_sample);
    tp.contrast_summary = sanitize_untrusted_message(tp.contrast_summary);
    tp.revert_banner = sanitize_untrusted_message(tp.revert_banner);
    tp.editing_label = sanitize_room_name(tp.editing_label);
    tp.editing_hex = sanitize_untrusted_rule_text(tp.editing_hex);
    tp.slider_r = std::clamp(tp.slider_r, 0, 255);
    tp.slider_g = std::clamp(tp.slider_g, 0, 255);
    tp.slider_b = std::clamp(tp.slider_b, 0, 255);
    tp.slider_a = std::clamp(tp.slider_a, 0, 255);
    if (privacy.hide_room_codes) {
        tp.title = redact_labeled_room_codes(tp.title);
        tp.message_text = redact_labeled_room_codes(tp.message_text);
        tp.card_title = redact_labeled_room_codes(tp.card_title);
        tp.card_body = redact_labeled_room_codes(tp.card_body);
        tp.selected_row_label = redact_labeled_room_codes(tp.selected_row_label);
        tp.selected_row_value = redact_labeled_room_codes(tp.selected_row_value);
        tp.font_sample = redact_labeled_room_codes(tp.font_sample);
        tp.contrast_summary = redact_labeled_room_codes(tp.contrast_summary);
        tp.revert_banner = redact_labeled_room_codes(tp.revert_banner);
        tp.editing_label = redact_labeled_room_codes(tp.editing_label);
        tp.editing_hex = redact_labeled_room_codes(tp.editing_hex);
    }

    out.accessibility.text_scale = std::isfinite(in.accessibility.text_scale)
                                       ? std::clamp(in.accessibility.text_scale, 0.75f, 2.0f)
                                       : 1.0f;

    const std::size_t zone_n = std::min(in.safe_zones.zones.size(), kMaxSafeZones);
    out.safe_zones.zones.clear();
    for (std::size_t i = 0u; i < zone_n; ++i) {
        SafeZone z = in.safe_zones.zones[i];
        z.name = sanitize_untrusted_rule_text(z.name);
        if (!std::isfinite(z.x_frac) || !std::isfinite(z.y_frac) ||
            !std::isfinite(z.w_frac) || !std::isfinite(z.h_frac)) {
            continue;
        }
        z.x_frac = std::clamp(z.x_frac, 0.0f, 1.0f);
        z.y_frac = std::clamp(z.y_frac, 0.0f, 1.0f);
        z.w_frac = std::clamp(z.w_frac, 0.0f, 1.0f);
        z.h_frac = std::clamp(z.h_frac, 0.0f, 1.0f);
        out.safe_zones.zones.push_back(std::move(z));
    }
    return out;
}

bool is_link_open_allowed(LinkOrigin origin, std::string_view url) noexcept {
    if (origin != LinkOrigin::TrustedGameAction) return false;
    if (url.size() <= 8u || url.size() > 1024u) return false;
    if (!istarts_with(url, "https://")) return false;
    for (char raw : url) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (c <= 0x20u || c == 0x7Fu) return false;
    }
    const std::string_view rest = url.substr(8u);
    const std::size_t slash = rest.find('/');
    const std::string_view host = (slash == std::string_view::npos) ? rest : rest.substr(0u, slash);
    return !host.empty();
}

bool try_open_trusted_link(const HostServices& services, LinkOrigin origin, std::string_view url) {
    if (!services.has_open_link() || !is_link_open_allowed(origin, url)) return false;
    const std::string copy(url);
    return services.open_link(copy.c_str(), services.user_data);
}

InviteParseResult parse_invite(std::string_view input) {
    InviteParseResult res;
    if (input.empty()) {
        res.error = "Invite input is empty.";
        return res;
    }
    if (input.size() > kMaxInviteBytes) {
        res.error = "Invite input exceeds maximum length.";
        return res;
    }
    for (char raw : input) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (c <= 0x20u || c >= 0x7Fu) {
            res.error = "Invite input contains invalid characters.";
            return res;
        }
    }
    if (input.front() == '-') {
        res.error = "Invite input cannot start with a flag prefix.";
        return res;
    }
    if (input.find('?') != std::string_view::npos) {
        res.error = "Invite input cannot contain query parameters.";
        return res;
    }

    std::string_view base = input;
    std::string_view fragment;
    bool has_fragment = false;
    const std::size_t hash = input.find('#');
    if (hash != std::string_view::npos) {
        has_fragment = true;
        fragment = input.substr(hash + 1u);
        base = input.substr(0u, hash);
        if (fragment.empty() || fragment.size() > 128u) {
            res.error = "Invite fingerprint fragment is invalid.";
            return res;
        }
        for (char ch : fragment) {
            if (!is_ascii_alnum(ch) && ch != '-' && ch != '_' && ch != ':') {
                res.error = "Invite fingerprint contains invalid characters.";
                return res;
            }
        }
        if (base.empty()) {
            res.error = "Invite input is empty.";
            return res;
        }
    }

    // URI form: <scheme>://host[:port]/CODE[#FINGERPRINT]
    const std::size_t sep = base.find("://");
    if (sep != std::string_view::npos) {
        const std::string_view scheme = base.substr(0u, sep);
        if (scheme.empty() || !is_ascii_alpha(scheme.front())) {
            res.error = "Invite URI scheme is invalid.";
            return res;
        }
        for (char ch : scheme) {
            if (!is_ascii_alnum(ch) && ch != '+' && ch != '-' && ch != '.') {
                res.error = "Invite URI scheme contains invalid characters.";
                return res;
            }
        }
        if (iequals(scheme, "javascript") || iequals(scheme, "file") || iequals(scheme, "data")) {
            res.error = "Unsupported invite URI scheme.";
            return res;
        }

        const std::string_view rest = base.substr(sep + 3u);
        const std::size_t slash = rest.find('/');
        if (slash == std::string_view::npos || slash == 0u || slash + 1u >= rest.size()) {
            res.error = "Invite URI must include host and room code.";
            return res;
        }
        const std::string_view authority = rest.substr(0u, slash);
        const std::string_view code = rest.substr(slash + 1u);
        if (code.find('/') != std::string_view::npos || code.size() > 32u) {
            res.error = "Invite URI room code is invalid.";
            return res;
        }
        for (char ch : code) {
            if (!is_valid_code_char(ch)) {
                res.error = "Invite URI room code contains invalid characters.";
                return res;
            }
        }
        std::string host;
        std::uint16_t port = 0u;
        if (!parse_host_and_optional_port(authority, false, host, port)) {
            res.error = "Invite URI host or port is invalid.";
            return res;
        }
        res.ok = true;
        res.kind = InviteKind::UriInvite;
        res.scheme.assign(scheme);
        res.host = std::move(host);
        res.port = port;
        res.room_code.assign(code);
        res.fingerprint.assign(fragment);
        return res;
    }

    // CODE@host[:port][#FINGERPRINT]
    const std::size_t at = base.find('@');
    if (at != std::string_view::npos) {
        if (base.find('@', at + 1u) != std::string_view::npos) {
            res.error = "Invite contains multiple '@' separators.";
            return res;
        }
        const std::string_view code = base.substr(0u, at);
        const std::string_view authority = base.substr(at + 1u);
        if (code.empty() || code.size() > 32u) {
            res.error = "Invite room code length is invalid.";
            return res;
        }
        for (char ch : code) {
            if (!is_valid_code_char(ch)) {
                res.error = "Invite room code contains invalid characters.";
                return res;
            }
        }
        std::string host;
        std::uint16_t port = 0u;
        if (!parse_host_and_optional_port(authority, false, host, port)) {
            res.error = "Invite host or port is invalid.";
            return res;
        }
        res.ok = true;
        res.kind = InviteKind::CodeAtHost;
        res.room_code.assign(code);
        res.host = std::move(host);
        res.port = port;
        res.fingerprint.assign(fragment);
        return res;
    }

    // Direct address: host:port[#FINGERPRINT] or [ipv6]:port[#FINGERPRINT]
    if (base.find(':') != std::string_view::npos) {
        std::string host;
        std::uint16_t port = 0u;
        if (!parse_host_and_optional_port(base, true, host, port)) {
            res.error = "Direct address host or port is invalid.";
            return res;
        }
        res.ok = true;
        res.kind = InviteKind::DirectAddress;
        res.host = std::move(host);
        res.port = port;
        res.fingerprint.assign(fragment);
        return res;
    }

    // Plain room code (no fragment allowed without host or invite URI).
    if (has_fragment) {
        res.error = "Room code cannot include a fingerprint fragment without a host.";
        return res;
    }
    if (base.size() > 32u) {
        res.error = "Room code exceeds maximum length.";
        return res;
    }
    for (char ch : base) {
        if (!is_valid_code_char(ch)) {
            res.error = "Room code contains invalid characters.";
            return res;
        }
    }
    res.ok = true;
    res.kind = InviteKind::RoomCode;
    res.room_code.assign(base);
    return res;
}

InviteParseResult parse_invite(std::string_view input, const std::vector<std::string>& allowed_schemes) {
    InviteParseResult res = parse_invite(input);
    if (res.ok && res.kind == InviteKind::UriInvite && !allowed_schemes.empty()) {
        bool allowed = false;
        for (const std::string& candidate : allowed_schemes) {
            if (iequals(res.scheme, candidate)) {
                allowed = true;
                break;
            }
        }
        if (!allowed) {
            InviteParseResult denied;
            denied.error = "Unsupported invite URI scheme.";
            return denied;
        }
    }
    return res;
}

void secure_wipe(void* ptr, std::size_t len) noexcept {
    if (ptr == nullptr || len == 0u) return;
    volatile unsigned char* p = static_cast<volatile unsigned char*>(ptr);
    for (std::size_t i = 0u; i < len; ++i) {
        p[i] = 0u;
    }
}

void secure_wipe(std::string& text) noexcept {
    if (!text.empty()) {
        secure_wipe(text.data(), text.size());
    }
    text.clear();
}

SecretTextField::~SecretTextField() {
    close();
}

SecretTextField::SecretTextField(SecretTextField&& other) noexcept
    : open_(other.open_), value_(std::move(other.value_)) {
    other.open_ = false;
    secure_wipe(other.value_);
}

SecretTextField& SecretTextField::operator=(SecretTextField&& other) noexcept {
    if (this != &other) {
        clear();
        open_ = other.open_;
        value_ = std::move(other.value_);
        other.open_ = false;
        secure_wipe(other.value_);
    }
    return *this;
}

void SecretTextField::open() noexcept {
    open_ = true;
}

void SecretTextField::close() noexcept {
    open_ = false;
    clear();
}

std::size_t SecretTextField::codepoint_count() const noexcept {
    return utf8_codepoint_count(value_);
}

void SecretTextField::append_utf8(std::string_view text) {
    if (!open_ || text.empty()) return;
    value_.append(sanitize_untrusted_message(text));
}

void SecretTextField::backspace() {
    if (!open_ || value_.empty()) return;
    const std::size_t cut = utf8_prev_boundary(value_, value_.size());
    if (cut < value_.size()) {
        secure_wipe(value_.data() + cut, value_.size() - cut);
        value_.resize(cut);
    }
}

void SecretTextField::clear() noexcept {
    secure_wipe(value_);
}

std::string SecretTextField::display_for_draw_list() const {
    return std::string(utf8_codepoint_count(value_), '*');
}

bool SecretTextField::copy_if_explicit(const HostServices& services, bool explicit_user_action) const {
    if (!explicit_user_action || !services.has_clipboard() || value_.empty()) {
        return false;
    }
    return services.copy_text(value_.c_str(), services.user_data);
}

std::string mask_room_code_for_display(std::string_view code, const PrivacyOptions& privacy) {
    if (code.empty() || !privacy.hide_room_codes) return std::string(code);
    return "****";
}

std::string mask_address_for_display(std::string_view addr, const PrivacyOptions& privacy) {
    if (addr.empty() || !privacy.hide_direct_addresses) return std::string(addr);
    return "[hidden address]";
}

std::string redact_for_bug_report(std::string_view text, const RedactionContext& ctx) {
    std::string out(text);
    for (const std::string& pw : ctx.passwords) {
        replace_all_exact(out, pw, "[REDACTED]");
    }
    for (const std::string& inv : ctx.invites) {
        replace_all_exact(out, inv, "[REDACTED_INVITE]");
    }
    for (const std::string& code : ctx.room_codes) {
        replace_all_exact(out, code, "****");
    }
    scrub_slash_password_args(out);
    scrub_kv_secrets(out);
    scrub_invites_and_uris(out);
    out = redact_labeled_room_codes(out);
    scrub_ip_addresses(out);
    return out;
}

} // namespace psynet_ui
