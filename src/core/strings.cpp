#include "psynet_ui/strings.h"

#include "json_file_util.h"
#include "json_mini.h"
#include "psynet_ui/font.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <locale>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace detail {

struct EmbeddedStringEntry {
    const char* id;
    const char* text;
};

const EmbeddedStringEntry* embedded_english_strings(std::size_t& out_count) noexcept;

} // namespace detail

namespace {

bool is_lower_ascii(char ch) noexcept { return ch >= 'a' && ch <= 'z'; }
bool is_upper_ascii(char ch) noexcept { return ch >= 'A' && ch <= 'Z'; }
bool is_alpha_ascii(char ch) noexcept { return is_lower_ascii(ch) || is_upper_ascii(ch); }
bool is_digit_ascii(char ch) noexcept { return ch >= '0' && ch <= '9'; }
bool is_alnum_ascii(char ch) noexcept { return is_alpha_ascii(ch) || is_digit_ascii(ch); }

char to_lower_ascii(char ch) noexcept {
    return is_upper_ascii(ch) ? static_cast<char>(ch - 'A' + 'a') : ch;
}

char to_upper_ascii(char ch) noexcept {
    return is_lower_ascii(ch) ? static_cast<char>(ch - 'a' + 'A') : ch;
}

bool iequals_ascii(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0u; i < a.size(); ++i) {
        if (to_lower_ascii(a[i]) != to_lower_ascii(b[i])) return false;
    }
    return true;
}

bool istarts_with_ascii(std::string_view s, std::string_view prefix) noexcept {
    if (s.size() < prefix.size()) return false;
    return iequals_ascii(s.substr(0u, prefix.size()), prefix);
}

bool is_valid_bcp47_locale(std::string_view tag) noexcept {
    if (tag.empty() || tag.size() > 64u) return false;
    std::size_t pos = 0u;
    std::size_t first_len = 0u;
    while (pos < tag.size() && tag[pos] != '-') {
        if (!is_lower_ascii(tag[pos])) return false;
        ++first_len;
        ++pos;
    }
    if (first_len < 2u || first_len > 3u) return false;
    while (pos < tag.size()) {
        if (tag[pos] != '-') return false;
        ++pos;
        std::size_t sub_len = 0u;
        while (pos < tag.size() && tag[pos] != '-') {
            if (!is_alnum_ascii(tag[pos])) return false;
            ++sub_len;
            ++pos;
        }
        if (sub_len < 2u || sub_len > 8u) return false;
    }
    return true;
}

bool is_valid_string_key(std::string_view key) noexcept {
    if (key.empty() || key.size() > 128u || !is_lower_ascii(key[0])) return false;
    for (char ch : key) {
        if (!is_lower_ascii(ch) && !is_digit_ascii(ch) && ch != '_' && ch != '.') return false;
    }
    return true;
}

std::string primary_language(std::string_view locale) {
    const std::size_t dash = locale.find('-');
    const std::string_view lang = (dash == std::string_view::npos) ? locale : locale.substr(0u, dash);
    std::string out;
    out.reserve(lang.size());
    for (char ch : lang) {
        out.push_back(to_lower_ascii(ch));
    }
    return out;
}

std::uint64_t abs_u64(std::int64_t count) noexcept {
    if (count >= 0) return static_cast<std::uint64_t>(count);
    return static_cast<std::uint64_t>(-(count + 1)) + 1u;
}

std::string read_env_var(const char* name) {
    if (!name || !*name) return {};
#if defined(_MSC_VER)
    char* buf = nullptr;
    std::size_t len = 0u;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string out(buf);
        std::free(buf);
        return out;
    }
    if (buf) std::free(buf);
    return {};
#else
    const char* val = std::getenv(name);
    return val ? std::string(val) : std::string{};
#endif
}

std::string format_int64_ascii(std::int64_t value) {
    const bool neg = value < 0;
    std::uint64_t mag = abs_u64(value);
    char buf[32] = {};
    std::size_t pos = sizeof(buf);
    if (mag == 0u) {
        buf[--pos] = '0';
    } else {
        while (mag > 0u) {
            buf[--pos] = static_cast<char>('0' + (mag % 10u));
            mag /= 10u;
        }
    }
    if (neg) buf[--pos] = '-';
    return std::string(buf + pos, sizeof(buf) - pos);
}

void append_utf8_cp(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6u)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12u)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18u)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

void append_upper_cp(std::string& out, std::uint32_t cp) {
    if (cp >= 'a' && cp <= 'z') {
        out.push_back(static_cast<char>(cp - 'a' + 'A'));
        return;
    }
    // Latin-1 Supplement
    if (cp == 0x00DFu) { // Sharp s -> SS
        out += "SS";
        return;
    }
    if (cp == 0x00FFu) {
        append_utf8_cp(out, 0x0178u);
        return;
    }
    if (cp >= 0x00E0u && cp <= 0x00FEu && cp != 0x00F7u) {
        append_utf8_cp(out, cp - 0x20u);
        return;
    }
    // Latin Extended-A alternating upper/lower pairs
    if ((cp >= 0x0101u && cp <= 0x012Fu && (cp & 1u) == 1u) ||
        (cp >= 0x0133u && cp <= 0x0137u && (cp & 1u) == 1u) ||
        (cp >= 0x013Au && cp <= 0x0148u && (cp & 1u) == 0u) ||
        (cp >= 0x014Bu && cp <= 0x0177u && (cp & 1u) == 1u) ||
        (cp >= 0x017Au && cp <= 0x017Eu && (cp & 1u) == 0u)) {
        append_utf8_cp(out, cp - 1u);
        return;
    }
    if (cp == 0x0131u) { // dotless i
        out.push_back('I');
        return;
    }
    if (cp == 0x017Fu) { // long s
        out.push_back('S');
        return;
    }
    // Common Latin Extended-B pairs
    if ((cp >= 0x01CEu && cp <= 0x01DCu && (cp & 1u) == 0u) ||
        (cp >= 0x01DFu && cp <= 0x01EFu && (cp & 1u) == 1u) ||
        (cp >= 0x01F9u && cp <= 0x021Fu && (cp & 1u) == 1u)) {
        append_utf8_cp(out, cp - 1u);
        return;
    }
    if (cp == 0x0259u) { // schwa
        append_utf8_cp(out, 0x018Fu);
        return;
    }
    // Greek (including final sigma)
    if (cp == 0x03C2u) {
        append_utf8_cp(out, 0x03A3u);
        return;
    }
    if (cp >= 0x03B1u && cp <= 0x03CBu) {
        append_utf8_cp(out, cp - 0x20u);
        return;
    }
    if (cp == 0x03ACu) {
        append_utf8_cp(out, 0x0386u);
        return;
    }
    if (cp >= 0x03ADu && cp <= 0x03AFu) {
        append_utf8_cp(out, cp - 0x25u);
        return;
    }
    if (cp == 0x03CCu) {
        append_utf8_cp(out, 0x038Cu);
        return;
    }
    if (cp == 0x03CDu || cp == 0x03CEu) {
        append_utf8_cp(out, cp - 0x3Fu);
        return;
    }
    // Cyrillic
    if (cp >= 0x0430u && cp <= 0x044Fu) {
        append_utf8_cp(out, cp - 0x20u);
        return;
    }
    if (cp >= 0x0450u && cp <= 0x045Fu) {
        append_utf8_cp(out, cp - 0x50u);
        return;
    }
    if (cp >= 0x0461u && cp <= 0x0481u && (cp & 1u) == 1u) {
        append_utf8_cp(out, cp - 1u);
        return;
    }
    if (cp >= 0x048Bu && cp <= 0x04BFu && (cp & 1u) == 1u) {
        append_utf8_cp(out, cp - 1u);
        return;
    }
    if (cp >= 0x04D1u && cp <= 0x052Fu && (cp & 1u) == 1u) {
        append_utf8_cp(out, cp - 1u);
        return;
    }
    append_utf8_cp(out, cp);
}

std::string_view extract_error_code_token(std::string_view raw) noexcept {
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.remove_prefix(1u);
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '\r' || raw.back() == '\n')) {
        raw.remove_suffix(1u);
    }
    if (istarts_with_ascii(raw, "PSYRELAY1|")) {
        raw.remove_prefix(10u);
    }
    const std::size_t pipe = raw.find('|');
    if (pipe != std::string_view::npos) {
        raw = raw.substr(0u, pipe);
    }
    return raw;
}

std::string sanitize_error_code_for_display(std::string_view raw) {
    const std::string_view tok = extract_error_code_token(raw);
    std::string out;
    out.reserve(std::min<std::size_t>(tok.size(), 32u));
    for (char ch : tok) {
        if (out.size() >= 32u) break;
        if (is_alnum_ascii(ch) || ch == '_' || ch == '-') {
            out.push_back(to_upper_ascii(ch));
        } else {
            break;
        }
    }
    return out.empty() ? std::string("UNKNOWN") : out;
}

void push_str_diag(std::vector<StringDiagnostic>& diags, const std::string& key, const std::string& msg) {
    diags.push_back(StringDiagnostic{key, msg});
}

std::string substitute_args(std::string_view tmpl, const StringArg* args, std::size_t arg_count) {
    std::string out;
    out.reserve(tmpl.size() + arg_count * 8u);
    std::size_t i = 0u;
    while (i < tmpl.size()) {
        if (tmpl[i] == '{') {
            const std::size_t close = tmpl.find('}', i + 1u);
            if (close != std::string_view::npos && close > i + 1u) {
                const std::string_view name = tmpl.substr(i + 1u, close - i - 1u);
                bool replaced = false;
                for (std::size_t a = 0u; a < arg_count; ++a) {
                    if (args[a].name == name) {
                        out.append(args[a].value);
                        replaced = true;
                        break;
                    }
                }
                if (replaced) {
                    i = close + 1u;
                    continue;
                }
            }
        }
        out.push_back(tmpl[i]);
        ++i;
    }
    return out;
}

} // namespace

std::string normalize_bcp47_locale(std::string_view raw) {
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.remove_prefix(1u);
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '\r' || raw.back() == '\n')) {
        raw.remove_suffix(1u);
    }
    if (raw.empty()) return "en";

    // Strip POSIX encoding (.UTF-8) and modifier (@euro).
    std::size_t end = raw.size();
    for (std::size_t i = 0u; i < raw.size(); ++i) {
        if (raw[i] == '.' || raw[i] == '@') {
            end = i;
            break;
        }
    }
    raw = raw.substr(0u, end);
    if (raw.empty() || iequals_ascii(raw, "C") || iequals_ascii(raw, "POSIX")) {
        return "en";
    }

    std::vector<std::string> parts;
    std::size_t pos = 0u;
    while (pos <= raw.size()) {
        std::size_t next = pos;
        while (next < raw.size() && raw[next] != '-' && raw[next] != '_') ++next;
        const std::string_view seg = raw.substr(pos, next - pos);
        if (!seg.empty()) {
            parts.emplace_back(seg);
        }
        if (next == raw.size()) break;
        pos = next + 1u;
    }
    if (parts.empty()) return "en";

    // Language subtag: 2-3 lowercase ASCII letters.
    std::string lang = parts[0];
    if (lang.size() < 2u || lang.size() > 3u) return "en";
    for (char& ch : lang) {
        if (!is_alpha_ascii(ch)) return "en";
        ch = to_lower_ascii(ch);
    }

    std::string out = lang;
    for (std::size_t idx = 1u; idx < parts.size(); ++idx) {
        std::string sub = parts[idx];
        if (sub.size() < 2u || sub.size() > 8u) return "en";
        bool all_alpha = true;
        for (char ch : sub) {
            if (!is_alnum_ascii(ch)) return "en";
            if (!is_alpha_ascii(ch)) all_alpha = false;
        }
        if (lang == "qps") {
            for (char& ch : sub) ch = to_lower_ascii(ch);
        } else if (sub.size() == 2u && all_alpha) {
            for (char& ch : sub) ch = to_upper_ascii(ch);
        } else if (sub.size() == 4u && all_alpha) {
            sub[0] = to_upper_ascii(sub[0]);
            for (std::size_t k = 1u; k < sub.size(); ++k) sub[k] = to_lower_ascii(sub[k]);
        } else {
            for (char& ch : sub) ch = to_lower_ascii(ch);
        }
        out.push_back('-');
        out.append(sub);
    }
    return is_valid_bcp47_locale(out) ? out : std::string("en");
}

std::vector<std::string> locale_fallback_chain(std::string_view locale) {
    std::vector<std::string> chain;
    std::string cur = normalize_bcp47_locale(locale);
    while (!cur.empty()) {
        chain.push_back(cur);
        const std::size_t dash = cur.rfind('-');
        if (dash == std::string::npos) break;
        cur.resize(dash);
    }
    if (std::find(chain.begin(), chain.end(), "en") == chain.end()) {
        chain.push_back("en");
    }
    return chain;
}

std::string detect_system_locale(std::string_view env_override) {
    if (!env_override.empty()) {
        return normalize_bcp47_locale(env_override);
    }
    static constexpr const char* kVars[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
    for (const char* var : kVars) {
        const std::string val = read_env_var(var);
        if (!val.empty()) {
            const std::string norm = normalize_bcp47_locale(val);
            if (!norm.empty()) {
                // Keep scanning if LC_ALL/LC_MESSAGES is explicitly "C" or "POSIX" unless all fail.
                if (!iequals_ascii(val, "C") && !iequals_ascii(val, "POSIX")) {
                    return norm;
                }
            }
        }
    }
    try {
        const std::string sys = std::locale("").name();
        if (!sys.empty() && sys != "*" && !iequals_ascii(sys, "C") && !iequals_ascii(sys, "POSIX")) {
            return normalize_bcp47_locale(sys);
        }
    } catch (...) {
    }
    return "en";
}

PluralCategory plural_category_for_locale(std::string_view locale, std::int64_t count) noexcept {
    const std::string lang = primary_language(normalize_bcp47_locale(locale));
    const std::uint64_t n = abs_u64(count);
    const std::uint64_t mod10 = n % 10u;
    const std::uint64_t mod100 = n % 100u;

    if (lang == "ja" || lang == "zh" || lang == "ko" || lang == "vi" || lang == "th" || lang == "id") {
        return PluralCategory::Other;
    }
    if (lang == "fr" || lang == "pt") {
        return (n == 0u || n == 1u) ? PluralCategory::One : PluralCategory::Other;
    }
    if (lang == "pl") {
        if (n == 1u) return PluralCategory::One;
        if (mod10 >= 2u && mod10 <= 4u && !(mod100 >= 12u && mod100 <= 14u)) return PluralCategory::Few;
        return PluralCategory::Many;
    }
    if (lang == "ru" || lang == "uk" || lang == "sr" || lang == "hr" || lang == "bs") {
        if (mod10 == 1u && mod100 != 11u) return PluralCategory::One;
        if (mod10 >= 2u && mod10 <= 4u && !(mod100 >= 12u && mod100 <= 14u)) return PluralCategory::Few;
        return PluralCategory::Many;
    }
    if (lang == "cs" || lang == "sk") {
        if (n == 1u) return PluralCategory::One;
        if (n >= 2u && n <= 4u) return PluralCategory::Few;
        return PluralCategory::Other;
    }
    // English, German, Spanish, and default Germanic/Romance fallback.
    return (n == 1u) ? PluralCategory::One : PluralCategory::Other;
}

const char* plural_category_suffix(PluralCategory category) noexcept {
    switch (category) {
    case PluralCategory::Zero: return "zero";
    case PluralCategory::One: return "one";
    case PluralCategory::Few: return "few";
    case PluralCategory::Many: return "many";
    case PluralCategory::Other:
    default: return "other";
    }
}

std::string apply_text_case(std::string_view text, bool uppercase) {
    if (!uppercase || text.empty()) return std::string(text);
    const std::string src(text);
    std::string out;
    out.reserve(src.size() + 4u);
    std::size_t pos = 0u;
    while (pos < src.size()) {
        const Utf8Step st = decode_utf8_next(src, pos);
        if (st.next <= pos) break;
        if (st.valid) {
            append_upper_cp(out, st.codepoint);
        } else {
            out.append(src, pos, st.next - pos);
        }
        pos = st.next;
    }
    return out;
}

std::string format_named_template(std::string_view tmpl, std::initializer_list<StringArg> args) {
    return substitute_args(tmpl, args.begin(), args.size());
}

const char* server_error_string_id(std::string_view error_code) noexcept {
    const std::string_view code = extract_error_code_token(error_code);
    if (iequals_ascii(code, "TAKEN") || iequals_ascii(code, "ROOM_CODE_TAKEN")) {
        return str_id::kServerErrorTaken;
    }
    if (iequals_ascii(code, "FULL") || iequals_ascii(code, "ROOM_FULL")) {
        return str_id::kServerErrorFull;
    }
    if (iequals_ascii(code, "UNSUPPORTED_GAME")) return str_id::kServerErrorUnsupportedGame;
    if (iequals_ascii(code, "ROOM_CLOSED")) return str_id::kServerErrorRoomClosed;
    if (iequals_ascii(code, "UPDATE_REQUIRED")) return str_id::kServerErrorUpdateRequired;
    if (iequals_ascii(code, "INVALID_NAME")) return str_id::kServerErrorInvalidName;
    if (iequals_ascii(code, "INVALID_ROOM")) return str_id::kServerErrorInvalidRoom;
    if (iequals_ascii(code, "BLOCKED_NAME")) return str_id::kServerErrorBlockedName;
    if (iequals_ascii(code, "RATE_LIMIT")) return str_id::kServerErrorRateLimit;
    if (iequals_ascii(code, "NOTFOUND") || iequals_ascii(code, "NOT_FOUND") ||
        iequals_ascii(code, "ROOM_NOT_FOUND")) {
        return str_id::kServerErrorNotFound;
    }
    if (iequals_ascii(code, "ROOM_BUSY")) return str_id::kServerErrorRoomBusy;
    if (iequals_ascii(code, "BAD_SIGNATURE")) return str_id::kServerErrorBadSignature;
    if (iequals_ascii(code, "WRONG_PASSWORD")) return str_id::kServerErrorWrongPassword;
    if (iequals_ascii(code, "FINGERPRINT_MISMATCH")) return str_id::kServerErrorFingerprintMismatch;
    if (iequals_ascii(code, "TIMEOUT")) return str_id::kServerErrorTimeout;
    if (iequals_ascii(code, "OFFLINE")) return str_id::kServerErrorOffline;
    if (iequals_ascii(code, "BANNED")) return str_id::kServerErrorBanned;
    if (iequals_ascii(code, "KICKED")) return str_id::kServerErrorKicked;
    return str_id::kServerErrorUnknown;
}

const char* message_kind_string_id(MessageKind kind) noexcept {
    switch (kind) {
    case MessageKind::Success: return str_id::kMessageTagSuccess;
    case MessageKind::Alert: return str_id::kMessageTagAlert;
    case MessageKind::Celebrate: return str_id::kMessageTagCelebrate;
    case MessageKind::Chat: return str_id::kMessageTagChat;
    case MessageKind::Whisper: return str_id::kMessageTagWhisper;
    case MessageKind::JoinLeave: return str_id::kMessageTagJoinLeave;
    case MessageKind::Event: return str_id::kMessageTagEvent;
    case MessageKind::Info:
    default: return str_id::kMessageTagInfo;
    }
}

const char* status_state_string_id(StatusState state) noexcept {
    switch (state) {
    case StatusState::Connecting: return str_id::kStatusConnecting;
    case StatusState::Connected: return str_id::kStatusOnline;
    case StatusState::Problem: return str_id::kStatusProblem;
    case StatusState::Off:
    default: return str_id::kStatusOff;
    }
}

StringCatalog::StringCatalog() {
    std::size_t count = 0u;
    const detail::EmbeddedStringEntry* entries = detail::embedded_english_strings(count);
    LocaleTable& en = base_locales_["en"];
    for (std::size_t i = 0u; i < count; ++i) {
        if (entries[i].id && entries[i].text) {
            en[entries[i].id] = StringEntry{entries[i].text, {}, {}};
        }
    }
}

StringCatalog StringCatalog::with_system_locale(std::string_view env_override) {
    StringCatalog cat;
    cat.set_locale(detect_system_locale(env_override));
    return cat;
}

StringLoadResult StringCatalog::load_locale_json(const std::string& json, bool is_game_override) {
    StringLoadResult res;
    if (json.size() > kMaxStringsFileBytes) {
        push_str_diag(res.diagnostics, "$", "strings catalog exceeds maximum file size");
        return res;
    }

    detail::JsonValue root;
    std::string parse_err;
    detail::JsonParser parser(json, kMaxStringsJsonDepth);
    if (!parser.parse(root, parse_err)) {
        push_str_diag(res.diagnostics, "$", "invalid JSON: " + parse_err);
        return res;
    }
    if (root.kind != detail::JsonValue::Kind::Object) {
        push_str_diag(res.diagnostics, "$", "expected top-level JSON object");
        return res;
    }

    for (const auto& entry : root.object) {
        if (entry.first != "schemaVersion" && entry.first != "locale" && entry.first != "strings") {
            push_str_diag(res.diagnostics, entry.first, "unknown top-level key");
            return res;
        }
    }

    const detail::JsonValue* ver = root.find("schemaVersion");
    if (!ver || ver->kind != detail::JsonValue::Kind::Number || !ver->is_integer ||
        ver->number != static_cast<double>(kStringsSchemaVersion)) {
        push_str_diag(res.diagnostics, "schemaVersion", "expected integer schemaVersion 1");
        return res;
    }

    const detail::JsonValue* loc_val = root.find("locale");
    if (!loc_val || loc_val->kind != detail::JsonValue::Kind::String || !is_valid_bcp47_locale(loc_val->text)) {
        push_str_diag(res.diagnostics, "locale", "expected valid BCP 47 locale tag");
        return res;
    }

    const detail::JsonValue* strings_val = root.find("strings");
    if (!strings_val || strings_val->kind != detail::JsonValue::Kind::Object) {
        push_str_diag(res.diagnostics, "strings", "expected 'strings' object");
        return res;
    }
    if (strings_val->object.size() > kMaxStringsEntries) {
        push_str_diag(res.diagnostics, "strings", "strings catalog exceeds maximum entry count");
        return res;
    }

    LocaleTable parsed;
    for (const auto& kv : strings_val->object) {
        if (!is_valid_string_key(kv.first)) {
            push_str_diag(res.diagnostics, kv.first, "invalid string ID (expected lowercase letters, digits, _, .)");
            return res;
        }
        StringEntry item;
        if (kv.second.kind == detail::JsonValue::Kind::String) {
            if (kv.second.text.empty()) {
                push_str_diag(res.diagnostics, kv.first, "string value must not be empty");
                return res;
            }
            item.text = kv.second.text;
        } else if (kv.second.kind == detail::JsonValue::Kind::Object) {
            for (const auto& prop : kv.second.object) {
                if (prop.first != "text" && prop.first != "keywords" && prop.first != "comment") {
                    push_str_diag(res.diagnostics, kv.first + "." + prop.first, "unknown string entry field");
                    return res;
                }
            }
            const detail::JsonValue* text_val = kv.second.find("text");
            if (!text_val || text_val->kind != detail::JsonValue::Kind::String || text_val->text.empty()) {
                push_str_diag(res.diagnostics, kv.first + ".text", "expected non-empty string 'text'");
                return res;
            }
            item.text = text_val->text;
            if (const detail::JsonValue* kw_val = kv.second.find("keywords")) {
                if (kw_val->kind != detail::JsonValue::Kind::Array) {
                    push_str_diag(res.diagnostics, kv.first + ".keywords", "expected array of strings");
                    return res;
                }
                std::set<std::string> seen;
                for (const auto& kw : kw_val->array) {
                    if (kw.kind != detail::JsonValue::Kind::String || kw.text.empty()) {
                        push_str_diag(res.diagnostics, kv.first + ".keywords", "keywords must be non-empty strings");
                        return res;
                    }
                    if (!seen.insert(kw.text).second) {
                        push_str_diag(res.diagnostics, kv.first + ".keywords", "duplicate keyword");
                        return res;
                    }
                    item.keywords.push_back(kw.text);
                }
            }
            if (const detail::JsonValue* cmt_val = kv.second.find("comment")) {
                if (cmt_val->kind != detail::JsonValue::Kind::String) {
                    push_str_diag(res.diagnostics, kv.first + ".comment", "expected string comment");
                    return res;
                }
                item.comment = cmt_val->text;
            }
        } else {
            push_str_diag(res.diagnostics, kv.first, "expected string or entry object");
            return res;
        }
        parsed[kv.first] = std::move(item);
    }

    const std::string norm_locale = normalize_bcp47_locale(loc_val->text);
    auto& dest = is_game_override ? override_locales_[norm_locale] : base_locales_[norm_locale];
    for (auto& kv : parsed) {
        dest[kv.first] = std::move(kv.second);
        ++res.loaded_count;
    }
    res.ok = true;
    res.locale = norm_locale;
    return res;
}

StringLoadResult StringCatalog::load_locale_file(const std::string& path, bool is_game_override) {
    StringLoadResult res;
    std::string content;
    std::string error;
    if (!detail::read_text_file_bounded(path, kMaxStringsFileBytes, content, error)) {
        push_str_diag(res.diagnostics, path, error);
        return res;
    }
    return load_locale_json(content, is_game_override);
}

bool StringCatalog::set_string(std::string_view locale, std::string_view id, std::string text) {
    if (text.empty() || !is_valid_string_key(id) || !is_valid_bcp47_locale(locale)) return false;
    const std::string norm = normalize_bcp47_locale(locale);
    override_locales_[norm][std::string(id)] = StringEntry{std::move(text), {}, {}};
    return true;
}

void StringCatalog::set_locale(std::string_view bcp47_locale) {
    active_locale_ = normalize_bcp47_locale(bcp47_locale);
}

std::vector<std::string> StringCatalog::available_locales() const {
    std::set<std::string> out;
    for (const auto& kv : base_locales_) out.insert(kv.first);
    for (const auto& kv : override_locales_) out.insert(kv.first);
    return std::vector<std::string>(out.begin(), out.end());
}

const StringEntry* StringCatalog::lookup_in_chain(const std::vector<std::string>& chain, std::string_view id) const {
    for (const std::string& loc : chain) {
        const auto oit = override_locales_.find(loc);
        if (oit != override_locales_.end()) {
            const auto eit = oit->second.find(id);
            if (eit != oit->second.end()) return &eit->second;
        }
        const auto bit = base_locales_.find(loc);
        if (bit != base_locales_.end()) {
            const auto eit = bit->second.find(id);
            if (eit != bit->second.end()) return &eit->second;
        }
    }
    return nullptr;
}

bool StringCatalog::has(std::string_view id) const {
    return find_entry(id) != nullptr;
}

const StringEntry* StringCatalog::find_entry(std::string_view id) const {
    return lookup_in_chain(locale_fallback_chain(active_locale_), id);
}

std::string StringCatalog::get(std::string_view id) const {
    const StringEntry* entry = find_entry(id);
    if (entry) return entry->text;
    return std::string(id);
}

std::string StringCatalog::format_with_args(std::string_view tmpl, const std::vector<StringArg>& args) const {
    return substitute_args(tmpl, args.data(), args.size());
}

std::string StringCatalog::format(std::string_view id, std::initializer_list<StringArg> args) const {
    return substitute_args(get(id), args.begin(), args.size());
}

std::string StringCatalog::format_plural(std::string_view base_id, std::int64_t count,
                                         std::initializer_list<StringArg> extra_args) const {
    const std::vector<std::string> chain = locale_fallback_chain(active_locale_);
    const StringEntry* chosen = nullptr;

    // For each locale in fallback order, prefer .zero (if count == 0), then CLDR category, then .other, then base.
    const PluralCategory cat = plural_category_for_locale(active_locale_, count);
    const std::string cat_key = std::string(base_id) + "." + plural_category_suffix(cat);
    const std::string zero_key = std::string(base_id) + ".zero";
    const std::string other_key = std::string(base_id) + ".other";

    for (const std::string& loc : chain) {
        auto try_loc = [&](std::string_view key) -> const StringEntry* {
            const auto oit = override_locales_.find(loc);
            if (oit != override_locales_.end()) {
                const auto eit = oit->second.find(key);
                if (eit != oit->second.end()) return &eit->second;
            }
            const auto bit = base_locales_.find(loc);
            if (bit != base_locales_.end()) {
                const auto eit = bit->second.find(key);
                if (eit != bit->second.end()) return &eit->second;
            }
            return nullptr;
        };
        if (count == 0) {
            chosen = try_loc(zero_key);
            if (chosen) break;
        }
        chosen = try_loc(cat_key);
        if (chosen) break;
        chosen = try_loc(other_key);
        if (chosen) break;
        chosen = try_loc(base_id);
        if (chosen) break;
    }

    const std::string count_str = format_int64_ascii(count);
    std::vector<StringArg> all_args;
    all_args.reserve(extra_args.size() + 1u);
    all_args.push_back(StringArg{"count", count_str});
    for (const StringArg& a : extra_args) {
        if (a.name != "count") all_args.push_back(a);
    }
    return format_with_args(chosen ? std::string_view(chosen->text) : base_id, all_args);
}

std::string StringCatalog::server_error_text(std::string_view error_code) const {
    const char* id = server_error_string_id(error_code);
    if (std::string_view(id) == str_id::kServerErrorUnknown) {
        const std::string code_tok = sanitize_error_code_for_display(error_code);
        return format(str_id::kServerErrorUnknown, {{"code", code_tok}});
    }
    return get(id);
}

const StringCatalog& default_english_catalog() {
    static const StringCatalog kEnglish;
    return kEnglish;
}

std::string status_state_text(StatusState state, const StringCatalog& strings) {
    return strings.get(status_state_string_id(state));
}

std::string format_hud_message(const HudToast& toast, const StringCatalog& strings, bool uppercase_tag) {
    const std::string tag = apply_text_case(strings.get(message_kind_string_id(toast.kind)), uppercase_tag);
    if (!toast.sender.empty()) {
        if (!toast.text.empty()) {
            return strings.format(str_id::kMessageFormatSender,
                                  {{"tag", tag}, {"sender", toast.sender}, {"text", toast.text}});
        }
        return strings.format(str_id::kMessageFormatSenderOnly, {{"tag", tag}, {"sender", toast.sender}});
    }
    if (!toast.text.empty()) {
        return strings.format(str_id::kMessageFormatPlain, {{"tag", tag}, {"text", toast.text}});
    }
    return tag;
}

// Out-of-line implementations of mode_hud_types.h convenience functions backed by the embedded catalog.
const char* message_kind_tag(MessageKind kind) {
    const StringCatalog& en = default_english_catalog();
    const StringEntry* entry = en.find_entry(message_kind_string_id(kind));
    return entry ? entry->text.c_str() : "";
}

std::string format_hud_message(const HudToast& toast) {
    return format_hud_message(toast, default_english_catalog(), false);
}

const char* status_state_label(StatusState state) {
    const StringCatalog& en = default_english_catalog();
    const StringEntry* entry = en.find_entry(status_state_string_id(state));
    return entry ? entry->text.c_str() : "";
}

} // namespace psynet_ui
