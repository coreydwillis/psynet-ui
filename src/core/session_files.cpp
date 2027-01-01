#include "psynet_ui/session_files.h"

#include "json_file_util.h"
#include "json_mini.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

std::atomic<std::uint64_t> g_temp_seq{1u};

bool parse_session_action(const std::string& s, SessionAction& out) {
    if (s == "menu") {
        out = SessionAction::Menu;
        return true;
    }
    if (s == "host") {
        out = SessionAction::Host;
        return true;
    }
    if (s == "join") {
        out = SessionAction::Join;
        return true;
    }
    return false;
}

const char* connection_state_name(ConnectionState state) {
    switch (state) {
    case ConnectionState::Connecting: return "connecting";
    case ConnectionState::Connected: return "connected";
    case ConnectionState::Failed: return "failed";
    case ConnectionState::Disconnected:
    default: return "disconnected";
    }
}

bool parse_connection_state_name(const std::string& s, ConnectionState& out) {
    if (s == "disconnected") {
        out = ConnectionState::Disconnected;
        return true;
    }
    if (s == "connecting") {
        out = ConnectionState::Connecting;
        return true;
    }
    if (s == "connected") {
        out = ConnectionState::Connected;
        return true;
    }
    if (s == "failed") {
        out = ConnectionState::Failed;
        return true;
    }
    return false;
}

bool find_forbidden_key(const detail::JsonValue& obj, const std::string& prefix, std::string& found_key) {
    if (obj.kind != detail::JsonValue::Kind::Object) return false;
    for (const auto& entry : obj.object) {
        const std::string full = prefix.empty() ? entry.first : (prefix + "." + entry.first);
        if (detail::is_forbidden_secret_key(entry.first)) {
            found_key = full;
            return true;
        }
    }
    return false;
}

bool parse_optional_bounded_string(const detail::JsonValue& obj, const char* key, std::size_t max_len,
                                   std::string& dst, std::vector<ConfigDiagnostic>& diags) {
    const detail::JsonValue* val = obj.find(key);
    if (!val) return true;
    if (val->kind != detail::JsonValue::Kind::String || val->text.size() > max_len) {
        detail::push_diag(diags, DiagnosticSeverity::Error, key,
                          "expected string (max " + std::to_string(max_len) + " bytes)");
        return false;
    }
    dst = val->text;
    return true;
}

} // namespace

SessionLoadResult parse_session_request_json(const std::string& json, std::int64_t now_unix) {
    SessionLoadResult res;
    res.open_normal_menu = true;

    if (json.size() > kMaxSessionFileBytes) {
        res.status = SessionLoadStatus::Oversized;
        res.user_message = "Launcher session file was ignored because it exceeded the size limit.";
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$",
                          "session file exceeds maximum size of " + std::to_string(kMaxSessionFileBytes) + " bytes");
        return res;
    }

    detail::JsonValue root;
    std::string parse_err;
    detail::JsonParser parser(json, kMaxSessionJsonDepth);
    if (!parser.parse(root, parse_err)) {
        res.status = SessionLoadStatus::Malformed;
        res.user_message = "Launcher session file was incomplete or invalid; opening normal menu.";
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", "invalid JSON: " + parse_err);
        return res;
    }

    if (root.kind != detail::JsonValue::Kind::Object) {
        res.status = SessionLoadStatus::Malformed;
        res.user_message = "Launcher session file was invalid; opening normal menu.";
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", "expected top-level JSON object");
        return res;
    }

    bool unsupported = false;
    if (!detail::validate_schema_version_1(root, kSessionFileSchemaVersion, res.diagnostics, &unsupported)) {
        res.status = unsupported ? SessionLoadStatus::UnsupportedVersion : SessionLoadStatus::Malformed;
        res.user_message = unsupported ? "Launcher session file uses an unsupported version; opening normal menu."
                                       : "Launcher session file is missing a valid version; opening normal menu.";
        return res;
    }

    std::string secret_key;
    if (find_forbidden_key(root, "", secret_key)) {
        res.status = SessionLoadStatus::ForbiddenSecret;
        res.user_message = "Launcher session file was rejected because it contained a forbidden secret field.";
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, secret_key,
                          "passwords and secrets must never appear in psynet-session.json");
        return res;
    }
    if (const detail::JsonValue* rules = root.find("rules")) {
        if (find_forbidden_key(*rules, "rules", secret_key)) {
            res.status = SessionLoadStatus::ForbiddenSecret;
            res.user_message = "Launcher session file was rejected because a rule contained a forbidden secret field.";
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, secret_key,
                              "passwords and secrets must never appear in psynet-session.json");
            return res;
        }
    }

    static constexpr const char* kTopKeys[] = {
        "schemaVersion", "game_id", "protocol_version", "action", "created_at_unix", "ttl_seconds",
        "server",        "room_code", "room_name",      "mode_id", "world_id",       "rules",
    };
    detail::warn_unknown_object_keys(root, kTopKeys, sizeof(kTopKeys) / sizeof(kTopKeys[0]), "", res.diagnostics);

    SessionRequest req;
    req.schema_version = kSessionFileSchemaVersion;
    bool ok = true;

    if (const detail::JsonValue* gid = root.find("game_id")) {
        if (gid->kind != detail::JsonValue::Kind::String || !detail::is_lower_slug_id(gid->text, 2u, 32u)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "game_id", "expected valid game_id");
            ok = false;
        } else {
            req.game_id = gid->text;
        }
    } else {
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "game_id", "missing required string");
        ok = false;
    }

    if (const detail::JsonValue* pv = root.find("protocol_version")) {
        std::int64_t parsed = 0;
        if (!detail::extract_int64(*pv, 1, std::numeric_limits<int>::max(), parsed)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "protocol_version",
                              "expected positive integer");
            ok = false;
        } else {
            req.protocol_version = static_cast<int>(parsed);
        }
    } else {
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "protocol_version",
                          "missing required integer");
        ok = false;
    }

    if (const detail::JsonValue* act = root.find("action")) {
        if (act->kind != detail::JsonValue::Kind::String || !parse_session_action(act->text, req.action)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "action",
                              "expected 'host', 'join', or 'menu'");
            ok = false;
        }
    } else {
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "action", "missing required string");
        ok = false;
    }

    if (const detail::JsonValue* created = root.find("created_at_unix")) {
        if (!detail::extract_int64(*created, 0, 9007199254740991LL, req.created_at_unix)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "created_at_unix",
                              "expected non-negative integer timestamp");
            ok = false;
        }
    } else {
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "created_at_unix",
                          "missing required integer timestamp");
        ok = false;
    }

    if (const detail::JsonValue* ttl = root.find("ttl_seconds")) {
        if (!detail::extract_int64(*ttl, 1, 86400, req.ttl_seconds)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "ttl_seconds",
                              "expected integer in range [1, 86400]");
            ok = false;
        }
    }

    ok = parse_optional_bounded_string(root, "server", 255u, req.server, res.diagnostics) && ok;
    ok = parse_optional_bounded_string(root, "room_code", 32u, req.room_code, res.diagnostics) && ok;
    ok = parse_optional_bounded_string(root, "room_name", 80u, req.room_name, res.diagnostics) && ok;
    if (const detail::JsonValue* mid = root.find("mode_id")) {
        if (mid->kind != detail::JsonValue::Kind::String || !detail::is_alpha_slug_id(mid->text, 1u, 24u)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "mode_id", "expected valid mode_id");
            ok = false;
        } else {
            req.mode_id = mid->text;
        }
    }
    if (const detail::JsonValue* wid = root.find("world_id")) {
        if (wid->kind != detail::JsonValue::Kind::String || !detail::is_alpha_slug_id(wid->text, 1u, 32u)) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "world_id", "expected valid world_id");
            ok = false;
        } else {
            req.world_id = wid->text;
        }
    }

    if (const detail::JsonValue* rules = root.find("rules")) {
        if (rules->kind != detail::JsonValue::Kind::Object) {
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "rules", "expected object");
            ok = false;
        } else {
            for (const auto& entry : rules->object) {
                const std::string rkey = "rules." + entry.first;
                HostingValue hv;
                if (entry.second.kind == detail::JsonValue::Kind::Bool) {
                    hv = HostingValue::make_bool(entry.second.boolean);
                } else if (entry.second.kind == detail::JsonValue::Kind::String) {
                    hv = HostingValue::make_string(entry.second.text);
                } else {
                    double num = 0.0;
                    if (!detail::extract_number(entry.second, num)) {
                        detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, rkey,
                                          "expected boolean, number, or string");
                        ok = false;
                        continue;
                    }
                    hv = HostingValue::make_number(num);
                }
                req.rules[entry.first] = std::move(hv);
            }
        }
    }

    if (!ok) {
        res.status = SessionLoadStatus::Malformed;
        res.user_message = "Launcher session file contained invalid fields; opening normal menu.";
        return res;
    }

    const std::int64_t ttl = req.ttl_seconds > 0 ? req.ttl_seconds : kDefaultSessionTtlSeconds;
    const bool expired =
        (req.created_at_unix <= std::numeric_limits<std::int64_t>::max() - ttl) &&
        (now_unix > req.created_at_unix + ttl);
    const bool far_future = (now_unix <= std::numeric_limits<std::int64_t>::max() - 60) &&
                            (req.created_at_unix > now_unix + 60);
    if (expired || far_future) {
        res.status = SessionLoadStatus::Stale;
        res.user_message = "Launcher session request was expired; opening normal menu.";
        detail::push_diag(res.diagnostics, DiagnosticSeverity::Warning, "created_at_unix",
                          "session request timestamp is outside the valid TTL window");
        return res;
    }

    res.status = SessionLoadStatus::Ok;
    res.session = std::move(req);
    res.open_normal_menu = (res.session.action == SessionAction::Menu);
    return res;
}

SessionLoadResult load_session_request_file(const std::string& path, std::int64_t now_unix) {
    std::string text;
    std::string err;
    bool missing = false;
    bool oversized = false;
    if (!detail::read_text_file_bounded(path, kMaxSessionFileBytes, text, err, &missing, &oversized)) {
        SessionLoadResult res;
        res.open_normal_menu = true;
        if (missing) {
            // Normal standalone startup without a launcher.
            res.status = SessionLoadStatus::Missing;
            res.user_message.clear();
        } else if (oversized) {
            res.status = SessionLoadStatus::Oversized;
            res.user_message = "Launcher session file was ignored because it exceeded the size limit.";
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", err);
        } else {
            res.status = SessionLoadStatus::IoError;
            res.user_message = "Could not read launcher session file; opening normal menu.";
            detail::push_diag(res.diagnostics, DiagnosticSeverity::Error, "$", err);
        }
        return res;
    }
    return parse_session_request_json(text, now_unix);
}

std::string serialize_session_status_json(const SessionStatusFile& status) {
    std::ostringstream out;
    out << "{\n";
    out << "  \"schemaVersion\": " << kSessionFileSchemaVersion << ",\n";
    out << "  \"game_id\": \"" << detail::json_escape_str(status.game_id) << "\",\n";
    out << "  \"state\": \"" << connection_state_name(status.state) << "\",\n";
    if (!status.room_code.empty()) {
        out << "  \"room_code\": \"" << detail::json_escape_str(status.room_code) << "\",\n";
    }
    out << "  \"players\": " << status.players << ",\n";
    out << "  \"max_players\": " << status.max_players << ",\n";
    if (!status.error_code.empty()) {
        out << "  \"error_code\": \"" << detail::json_escape_str(status.error_code) << "\",\n";
    }
    out << "  \"updated_at_unix\": " << status.updated_at_unix << "\n";
    out << "}\n";
    return out.str();
}

bool parse_session_status_json(const std::string& json, SessionStatusFile& out,
                               std::vector<ConfigDiagnostic>& diagnostics) {
    if (json.size() > kMaxSessionFileBytes) {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "$", "status file exceeds maximum size");
        return false;
    }
    detail::JsonValue root;
    std::string err;
    detail::JsonParser parser(json, kMaxSessionJsonDepth);
    if (!parser.parse(root, err) || root.kind != detail::JsonValue::Kind::Object) {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "$",
                          err.empty() ? "expected top-level JSON object" : ("invalid JSON: " + err));
        return false;
    }
    if (!detail::validate_schema_version_1(root, kSessionFileSchemaVersion, diagnostics)) return false;

    std::string secret_key;
    if (find_forbidden_key(root, "", secret_key)) {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, secret_key,
                          "passwords and secrets must never appear in psynet-status.json");
        return false;
    }

    static constexpr const char* kKeys[] = {
        "schemaVersion", "game_id", "state", "room_code", "players", "max_players", "error_code", "updated_at_unix",
    };
    detail::warn_unknown_object_keys(root, kKeys, sizeof(kKeys) / sizeof(kKeys[0]), "", diagnostics);

    SessionStatusFile parsed;
    parsed.schema_version = kSessionFileSchemaVersion;
    bool ok = true;

    if (const detail::JsonValue* gid = root.find("game_id")) {
        if (gid->kind != detail::JsonValue::Kind::String || !detail::is_lower_slug_id(gid->text, 2u, 32u)) {
            detail::push_diag(diagnostics, DiagnosticSeverity::Error, "game_id", "expected valid game_id");
            ok = false;
        } else {
            parsed.game_id = gid->text;
        }
    } else {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "game_id", "missing required string");
        ok = false;
    }

    if (const detail::JsonValue* st = root.find("state")) {
        if (st->kind != detail::JsonValue::Kind::String || !parse_connection_state_name(st->text, parsed.state)) {
            detail::push_diag(diagnostics, DiagnosticSeverity::Error, "state",
                              "expected 'disconnected', 'connecting', 'connected', or 'failed'");
            ok = false;
        }
    } else {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "state", "missing required string");
        ok = false;
    }

    ok = parse_optional_bounded_string(root, "room_code", 32u, parsed.room_code, diagnostics) && ok;
    ok = parse_optional_bounded_string(root, "error_code", 64u, parsed.error_code, diagnostics) && ok;

    if (const detail::JsonValue* pl = root.find("players")) {
        std::int64_t val = 0;
        if (!detail::extract_int64(*pl, 0, std::numeric_limits<int>::max(), val)) {
            detail::push_diag(diagnostics, DiagnosticSeverity::Error, "players", "expected non-negative integer");
            ok = false;
        } else {
            parsed.players = static_cast<int>(val);
        }
    } else {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "players", "missing required integer");
        ok = false;
    }

    if (const detail::JsonValue* mp = root.find("max_players")) {
        std::int64_t val = 0;
        if (!detail::extract_int64(*mp, 0, std::numeric_limits<int>::max(), val)) {
            detail::push_diag(diagnostics, DiagnosticSeverity::Error, "max_players",
                              "expected non-negative integer");
            ok = false;
        } else {
            parsed.max_players = static_cast<int>(val);
        }
    } else {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "max_players", "missing required integer");
        ok = false;
    }

    if (const detail::JsonValue* ts = root.find("updated_at_unix")) {
        if (!detail::extract_int64(*ts, 0, 9007199254740991LL, parsed.updated_at_unix)) {
            detail::push_diag(diagnostics, DiagnosticSeverity::Error, "updated_at_unix",
                              "expected non-negative integer timestamp");
            ok = false;
        }
    } else {
        detail::push_diag(diagnostics, DiagnosticSeverity::Error, "updated_at_unix",
                          "missing required integer timestamp");
        ok = false;
    }

    if (ok) out = std::move(parsed);
    return ok;
}

bool write_session_status_file(const std::string& path, const SessionStatusFile& status, std::string& error) {
    if (path.empty()) {
        error = "status file path is empty";
        return false;
    }
    if (!detail::is_lower_slug_id(status.game_id, 2u, 32u)) {
        error = "status game_id is invalid";
        return false;
    }
    if (status.players < 0 || status.max_players < 0 || status.updated_at_unix < 0) {
        error = "status counts and timestamp must be non-negative";
        return false;
    }

    const std::string payload = serialize_session_status_json(status);
    if (payload.size() > kMaxSessionFileBytes) {
        error = "serialized status file exceeds maximum size";
        return false;
    }

    const std::uint64_t seq = g_temp_seq.fetch_add(1u, std::memory_order_relaxed);
    const std::filesystem::path target_path(path);
    const std::filesystem::path tmp_path(path + ".tmp." + std::to_string(seq));

    {
        std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "could not create temporary status file";
            return false;
        }
        out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        out.flush();
        out.close();
        if (!out) {
            std::error_code rm_ec;
            std::filesystem::remove(tmp_path, rm_ec);
            error = "failed writing temporary status file";
            return false;
        }
    }

    // Set owner-only permissions where supported by the OS (ignored on filesystems without POSIX modes).
    std::error_code perm_ec;
    std::filesystem::permissions(tmp_path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                 std::filesystem::perm_options::replace, perm_ec);

    std::error_code ren_ec;
    std::filesystem::rename(tmp_path, target_path, ren_ec);
    if (ren_ec) {
        std::error_code rm_ec;
        std::filesystem::remove(tmp_path, rm_ec);
        error = "failed replacing status file: " + ren_ec.message();
        return false;
    }
    return true;
}

} // namespace psynet_ui
