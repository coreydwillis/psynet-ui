#include "check.h"

#include "psynet_ui/session_files.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace psynet_ui;

static void test_example_files() {
    const std::string root = PSYNET_UI_SOURCE_DIR;

    const SessionLoadResult req =
        load_session_request_file(root + "/examples/session/psynet-session.example.json", 1767225610);
    CHECK(req.status == SessionLoadStatus::Ok);
    CHECK(!req.open_normal_menu);
    CHECK(req.session.game_id == "skyline_sample");
    CHECK(req.session.action == SessionAction::Host);
    CHECK(req.session.mode_id == "coop");
    CHECK(req.session.world_id == "station_hub");
    CHECK(req.session.rules.at("friendly_fire") == HostingValue::make_bool(false));

    std::ifstream in(root + "/examples/session/psynet-status.example.json", std::ios::binary);
    std::string status_json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    SessionStatusFile st;
    std::vector<ConfigDiagnostic> diags;
    CHECK(parse_session_status_json(status_json, st, diags));
    CHECK(st.game_id == "skyline_sample");
    CHECK(st.state == ConnectionState::Connected);
    CHECK(st.room_code == "SKY-482");
    CHECK(st.players == 4);
    CHECK(st.max_players == 8);
}

static void test_session_error_and_secret_handling() {
    // Missing file works silently without Psylaunch.
    const SessionLoadResult missing =
        load_session_request_file("/nonexistent_psynet_ui_test_dir/psynet-session.json", 1767225600);
    CHECK(missing.status == SessionLoadStatus::Missing);
    CHECK(missing.open_normal_menu);
    CHECK(missing.user_message.empty());

    // Stale file opens normal menu with a message.
    const std::string valid_base = R"({
        "schemaVersion": 1,
        "game_id": "skyline_sample",
        "protocol_version": 1,
        "action": "join",
        "created_at_unix": 1767225600,
        "ttl_seconds": 60
    })";
    const SessionLoadResult stale = parse_session_request_json(valid_base, 1767225900);
    CHECK(stale.status == SessionLoadStatus::Stale);
    CHECK(stale.open_normal_menu);
    CHECK(!stale.user_message.empty());

    // Half-written and malformed JSON.
    const SessionLoadResult half = parse_session_request_json("{\"schemaVersion\":1,\"game_id\":\"sky", 1767225600);
    CHECK(half.status == SessionLoadStatus::Malformed);
    CHECK(half.open_normal_menu);
    CHECK(!half.user_message.empty());

    // Newer major version.
    const SessionLoadResult newer = parse_session_request_json(R"({"schemaVersion":2})", 1767225600);
    CHECK(newer.status == SessionLoadStatus::UnsupportedVersion);
    CHECK(newer.open_normal_menu);
    CHECK(!newer.user_message.empty());

    // Oversized file.
    std::string big = "{\"schemaVersion\":1,\"pad\":\"";
    big.append(kMaxSessionFileBytes + 32u, 'z');
    big += "\"}";
    const SessionLoadResult over = parse_session_request_json(big, 1767225600);
    CHECK(over.status == SessionLoadStatus::Oversized);
    CHECK(over.open_normal_menu);
    CHECK(!over.user_message.empty());

    // Forbidden secret keys at top level and inside rules.
    const std::string top_pw = R"({
        "schemaVersion": 1,
        "game_id": "skyline_sample",
        "protocol_version": 1,
        "action": "join",
        "created_at_unix": 1767225600,
        "room_password": "do-not-accept"
    })";
    const SessionLoadResult r_pw = parse_session_request_json(top_pw, 1767225605);
    CHECK(r_pw.status == SessionLoadStatus::ForbiddenSecret);
    CHECK(r_pw.open_normal_menu);
    CHECK(!r_pw.user_message.empty());

    const std::string rule_secret = R"({
        "schemaVersion": 1,
        "game_id": "skyline_sample",
        "protocol_version": 1,
        "action": "host",
        "created_at_unix": 1767225600,
        "rules": {"api_token": "do-not-accept"}
    })";
    const SessionLoadResult r_sec = parse_session_request_json(rule_secret, 1767225605);
    CHECK(r_sec.status == SessionLoadStatus::ForbiddenSecret);
    CHECK(r_sec.open_normal_menu);
    CHECK(!r_sec.user_message.empty());
}

static void test_atomic_status_write_and_permissions() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "psynet_ui_session_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const fs::path target = dir / "psynet-status.json";

    SessionStatusFile first;
    first.game_id = "skyline_sample";
    first.state = ConnectionState::Connecting;
    first.players = 1;
    first.max_players = 8;
    first.updated_at_unix = 1767225600;

    std::string err;
    CHECK(write_session_status_file(target.string(), first, err));

    SessionStatusFile second = first;
    second.state = ConnectionState::Connected;
    second.room_code = "SKY-901";
    second.players = 3;
    second.updated_at_unix = 1767225620;
    CHECK(write_session_status_file(target.string(), second, err));

    // Only the final status file should remain (no leftover .tmp.* files).
    int file_count = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        (void)entry;
        ++file_count;
    }
    CHECK(file_count == 1);

    std::ifstream in(target, std::ios::binary);
    std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    SessionStatusFile parsed;
    std::vector<ConfigDiagnostic> diags;
    CHECK(parse_session_status_json(json, parsed, diags));
    CHECK(parsed.state == ConnectionState::Connected);
    CHECK(parsed.room_code == "SKY-901");
    CHECK(parsed.players == 3);
    CHECK(json.find("password") == std::string::npos);

#ifndef _WIN32
    const fs::perms p = fs::status(target, ec).permissions();
    CHECK((p & fs::perms::group_read) == fs::perms::none);
    CHECK((p & fs::perms::others_read) == fs::perms::none);
#endif

    // Reject status JSON containing a secret field.
    std::vector<ConfigDiagnostic> bad_diags;
    SessionStatusFile ignored;
    CHECK(!parse_session_status_json(
        R"({"schemaVersion":1,"game_id":"skyline_sample","state":"connected","players":1,"max_players":4,"updated_at_unix":1,"password":"x"})",
        ignored, bad_diags));

    fs::remove_all(dir, ec);
}

int main() {
    test_example_files();
    test_session_error_and_secret_handling();
    test_atomic_status_write_and_permissions();
    return failures == 0 ? 0 : 1;
}
