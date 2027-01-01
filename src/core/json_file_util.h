#pragma once

// Internal helpers shared by manifest, hosting-options, and session-file parsers.

#include "json_mini.h"
#include "psynet_ui/manifest.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui::detail {

inline void push_diag(std::vector<ConfigDiagnostic>& diags, DiagnosticSeverity sev, const std::string& key,
                      const std::string& message) {
    diags.push_back(ConfigDiagnostic{sev, key, message});
}

inline bool read_text_file_bounded(const std::string& path, std::size_t max_bytes, std::string& out,
                                   std::string& error, bool* out_missing = nullptr, bool* out_oversized = nullptr) {
    if (out_missing) *out_missing = false;
    if (out_oversized) *out_oversized = false;

    std::error_code ec;
    const std::filesystem::path fspath(path);
    const std::filesystem::file_status st = std::filesystem::status(fspath, ec);
    if (ec || !std::filesystem::exists(st)) {
        if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(st))) {
            if (out_missing) *out_missing = true;
            error = "file not found";
        } else {
            error = "could not inspect file";
        }
        return false;
    }
    if (std::filesystem::is_directory(st)) {
        error = "path is a directory";
        return false;
    }

    std::ifstream in(fspath, std::ios::binary);
    if (!in) {
        error = "could not open file";
        return false;
    }

    std::string buf;
    buf.resize(max_bytes + 1u);
    in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    const std::streamsize got = in.gcount();
    if (got < 0) {
        error = "failed to read file";
        return false;
    }
    if (static_cast<std::size_t>(got) > max_bytes) {
        if (out_oversized) *out_oversized = true;
        error = "file exceeds maximum size of " + std::to_string(max_bytes) + " bytes";
        return false;
    }
    buf.resize(static_cast<std::size_t>(got));
    out = std::move(buf);
    return true;
}

inline bool extract_int64(const JsonValue& val, std::int64_t min_v, std::int64_t max_v, std::int64_t& out) {
    constexpr double kMaxExactDoubleInt = 9007199254740991.0; // 2^53 - 1
    if (val.kind != JsonValue::Kind::Number || !val.is_integer || !std::isfinite(val.number)) return false;
    if (std::fabs(val.number) > kMaxExactDoubleInt) return false;
    if (val.number < static_cast<double>(min_v) || val.number > static_cast<double>(max_v)) return false;
    const std::int64_t parsed = static_cast<std::int64_t>(val.number);
    if (parsed < min_v || parsed > max_v) return false;
    out = parsed;
    return true;
}

inline bool extract_number(const JsonValue& val, double& out) {
    if (val.kind != JsonValue::Kind::Number || !std::isfinite(val.number)) return false;
    out = val.number;
    return true;
}

inline bool validate_schema_version_1(const JsonValue& root, int expected_major,
                                      std::vector<ConfigDiagnostic>& diags, bool* out_unsupported = nullptr) {
    if (out_unsupported) *out_unsupported = false;
    const JsonValue* version = root.find("schemaVersion");
    if (!version) {
        push_diag(diags, DiagnosticSeverity::Error, "schemaVersion", "missing required integer schemaVersion");
        return false;
    }
    if (version->kind != JsonValue::Kind::Number || !version->is_integer || !std::isfinite(version->number)) {
        push_diag(diags, DiagnosticSeverity::Error, "schemaVersion", "schemaVersion must be an integer");
        return false;
    }
    if (version->number != static_cast<double>(expected_major)) {
        if (out_unsupported) *out_unsupported = true;
        char buf[64] = {};
        std::snprintf(buf, sizeof(buf), "%.0f", version->number);
        const std::string ver_str(buf);
        if (version->number > static_cast<double>(expected_major)) {
            push_diag(diags, DiagnosticSeverity::Error, "schemaVersion",
                      "unsupported newer schemaVersion " + ver_str + " (max supported is " +
                          std::to_string(expected_major) + ")");
        } else {
            push_diag(diags, DiagnosticSeverity::Error, "schemaVersion",
                      "unsupported schemaVersion " + ver_str + " (expected " + std::to_string(expected_major) + ")");
        }
        return false;
    }
    return true;
}

inline void warn_unknown_object_keys(const JsonValue& obj, const char* const* known, std::size_t count,
                                     const std::string& prefix, std::vector<ConfigDiagnostic>& diags) {
    for (const auto& entry : obj.object) {
        bool found = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (entry.first == known[i]) {
                found = true;
                break;
            }
        }
        if (!found) {
            const std::string full_key = prefix.empty() ? entry.first : (prefix + "." + entry.first);
            push_diag(diags, DiagnosticSeverity::Warning, full_key, "unknown key ignored");
        }
    }
}

inline std::string ascii_lower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

inline bool is_forbidden_secret_key(const std::string& key) {
    const std::string low = ascii_lower(key);
    static constexpr const char* kForbidden[] = {
        "password", "passwd", "secret", "token", "passphrase", "auth_key", "api_key",
    };
    for (const char* needle : kForbidden) {
        if (low.find(needle) != std::string::npos) return true;
    }
    return false;
}

inline std::string json_escape_str(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2u);
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20u) {
                char buf[8] = {};
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    return out;
}

inline std::string format_double_invariant(double v) {
    if (!std::isfinite(v)) return "0";
    constexpr double kMaxExactDoubleInt = 9007199254740991.0;
    if (std::fabs(v) <= kMaxExactDoubleInt && std::floor(v) == v) {
        return std::to_string(static_cast<std::int64_t>(v));
    }
    char buf[64] = {};
    std::snprintf(buf, sizeof(buf), "%.15g", v);
    std::string out(buf);
    for (char& ch : out) {
        if (ch == ',') ch = '.';
    }
    return out;
}

inline bool is_lower_slug_id(const std::string& s, std::size_t min_len, std::size_t max_len) {
    if (s.size() < min_len || s.size() > max_len) return false;
    const unsigned char first = static_cast<unsigned char>(s[0]);
    if (!((first >= 'a' && first <= 'z') || (first >= '0' && first <= '9'))) return false;
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

inline bool is_alpha_slug_id(const std::string& s, std::size_t min_len, std::size_t max_len) {
    if (s.size() < min_len || s.size() > max_len) return false;
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        const bool ok =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

inline bool is_string_key(const std::string& s) {
    if (s.empty()) return false;
    const unsigned char first = static_cast<unsigned char>(s[0]);
    if (!(first >= 'a' && first <= 'z')) return false;
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
        if (!ok) return false;
    }
    return true;
}

inline bool is_lower_snake_key(const std::string& s) {
    if (s.empty()) return false;
    const unsigned char first = static_cast<unsigned char>(s[0]);
    if (!(first >= 'a' && first <= 'z')) return false;
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

} // namespace psynet_ui::detail
