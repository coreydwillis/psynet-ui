#include "check.h"

#include "psynet_directory/directory.h"
#include "psynet_directory/protocol.h"
#include "psynet_ui/host_interface.h"

#include "json_mini.h"

#include <fstream>
#include <sstream>
#include <string>

using namespace psynet_directory;

namespace {

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void test_protocol_fixture() {
    const std::string raw = read_text(source_path("tests/fixtures/psynet_protocol.json"));
    CHECK(!raw.empty());
    psynet_ui::detail::JsonValue root;
    std::string err;
    CHECK(psynet_ui::detail::JsonParser(raw, 16).parse(root, err));

    // valid_lobbies
    const auto* valid = root.find("valid_lobbies");
    CHECK(valid != nullptr && valid->kind == psynet_ui::detail::JsonValue::Kind::Array);
    if (valid && valid->kind == psynet_ui::detail::JsonValue::Kind::Array) {
        CHECK(valid->array.size() >= 2u);
        for (const auto& entry : valid->array) {
            const auto* pkt = entry.find("packet");
            const auto* exp = entry.find("expected");
            CHECK(pkt != nullptr && exp != nullptr);
            if (!pkt || !exp) continue;
            const ParsedPacket parsed = parse_server_packet(pkt->text);
            CHECK(parsed.kind == PacketKind::Lobby);
            CHECK(parsed.lobby.code == exp->find("code")->text);
            CHECK(parsed.lobby.host_ip == exp->find("host_ip")->text);
            CHECK(parsed.lobby.port == static_cast<std::uint16_t>(exp->find("port")->number));
            CHECK(parsed.lobby.players == static_cast<int>(exp->find("players")->number));
            CHECK(parsed.lobby.max_players == static_cast<int>(exp->find("max_players")->number));
            CHECK(parsed.lobby.mode == exp->find("mode")->text);
            CHECK(parsed.lobby.level == exp->find("level")->text);
            CHECK(parsed.lobby.host_name == exp->find("host_name")->text);
            CHECK(parsed.lobby.has_password == exp->find("has_password")->boolean);
            CHECK(parsed.lobby.server_name == exp->find("server_name")->text);
            CHECK(parsed.lobby.version == static_cast<std::uint32_t>(exp->find("version")->number));
            const auto* pm = exp->find("ping_ms");
            const int expected_ping =
                (pm && pm->kind == psynet_ui::detail::JsonValue::Kind::Number) ? static_cast<int>(pm->number) : -1;
            CHECK(parsed.lobby.ping_ms == expected_ping);

            const psynet_ui::RoomEntry re = to_room_entry(parsed.lobby, "relay.example.org:27779", 2u);
            CHECK(re.code == parsed.lobby.code);
            CHECK(!re.is_local);
            CHECK(re.host_ping_ms == parsed.lobby.ping_ms);
        }
    }

    // invalid_packets
    const auto* invalid = root.find("invalid_packets");
    CHECK(invalid != nullptr && invalid->kind == psynet_ui::detail::JsonValue::Kind::Array);
    if (invalid && invalid->kind == psynet_ui::detail::JsonValue::Kind::Array) {
        CHECK(invalid->array.size() >= 10u);
        for (const auto& entry : invalid->array) {
            const ParsedPacket parsed = parse_server_packet(entry.text);
            CHECK(parsed.kind == PacketKind::Invalid);
        }
    }

    // error_packets
    const auto* errs = root.find("error_packets");
    CHECK(errs != nullptr && errs->kind == psynet_ui::detail::JsonValue::Kind::Array);
    if (errs && errs->kind == psynet_ui::detail::JsonValue::Kind::Array) {
        CHECK(errs->array.size() >= 3u);
        for (const auto& entry : errs->array) {
            const auto* pkt = entry.find("packet");
            const auto* kind = entry.find("kind");
            CHECK(pkt != nullptr && kind != nullptr);
            if (!pkt || !kind) continue;
            const ParsedPacket parsed = parse_server_packet(pkt->text);
            CHECK(std::string(error_code_string(parsed.error_kind)) == kind->text);
            if (const auto* mv = entry.find("min_version")) {
                CHECK(parsed.min_version == mv->text);
            }
        }
    }
}

void test_other_packets_and_builders() {
    // ROOM + NOTFOUND
    const ParsedPacket rm =
        parse_server_packet("PSYRELAY1|ROOM|CODE9|demo_game|3|2|6|1|coop|hub|Alice|Main Server|55");
    CHECK(rm.kind == PacketKind::Room);
    CHECK(rm.room.code == "CODE9");
    CHECK(rm.room.game == "demo_game");
    CHECK(rm.room.version == 3u);
    CHECK(rm.room.players == 2 && rm.room.max_players == 6);
    CHECK(rm.room.has_password);
    CHECK(rm.room.host_ping_ms == 55);
    const psynet_ui::RoomEntry re = to_room_entry(rm.room, "relay.example.org:27779", 2u);
    CHECK(re.version_status == psynet_ui::RoomVersionStatus::ClientNeedsUpdate);

    const ParsedPacket nf = parse_server_packet("PSYRELAY1|NOTFOUND|CODE9");
    CHECK(nf.kind == PacketKind::NotFound);
    CHECK(nf.error_kind == DirectoryErrorKind::NotFound);
    CHECK(nf.code == "CODE9");

    // PONG
    const ParsedPacket pong = parse_server_packet("PSYRELAY1|PONG|4|9|Sample Relay|Welcome!");
    CHECK(pong.kind == PacketKind::Pong);
    CHECK(pong.pong.public_rooms == 4 && pong.pong.total_rooms == 9);
    CHECK(pong.pong.server_name == "Sample Relay");
    CHECK(pong.pong.motd == "Welcome!");

    // MENU
    const ParsedPacket menu = parse_server_packet("PSYRELAY1|MENU|101|Bob|hero:1.5,-2|102|Eve|scout:0,0");
    CHECK(menu.kind == PacketKind::Menu);
    CHECK(menu.menu_players.size() == 2u);
    CHECK(menu.menu_players[0].id == "101");
    CHECK(menu.menu_players[0].name == "Bob");
    CHECK(menu.menu_players[1].state == "scout:0,0");
    CHECK(parse_server_packet("PSYRELAY1|MENU").kind == PacketKind::Menu);
    CHECK(parse_server_packet("PSYRELAY1|MENU|only_one").kind == PacketKind::Invalid);

    // Extra server errors
    CHECK(parse_server_packet("PSYRELAY1|ROOM_CLOSED|ABC1").error_kind == DirectoryErrorKind::RoomClosed);
    CHECK(parse_server_packet("PSYRELAY1|TAKEN|ABC1").error_kind == DirectoryErrorKind::Taken);
    CHECK(parse_server_packet("PSYRELAY1|FULL").error_kind == DirectoryErrorKind::Full);
    CHECK(parse_server_packet("PSYRELAY1|ROOM_BUSY|ABC1").error_kind == DirectoryErrorKind::RoomBusy);
    CHECK(parse_server_packet("PSYRELAY1|INVALID_NAME|ABC1").error_kind == DirectoryErrorKind::InvalidName);
    CHECK(parse_server_packet("PSYRELAY1|INVALID_ROOM|ABC1").error_kind == DirectoryErrorKind::InvalidRoom);
    CHECK(parse_server_packet("PSYRELAY1|BLOCKED_NAME|ABC1").error_kind == DirectoryErrorKind::BlockedName);
    CHECK(parse_server_packet("PSYRELAY1|FUTURE_OP|1").kind == PacketKind::Unknown);

    // Overlong identifier fields must be rejected instead of silently truncated.
    CHECK(parse_server_packet("PSYRELAY1|LOBBY|" + std::string(33u, 'A') +
                              "|198.51.100.10|27777|1|4|coop|hub|Alice|0|Srv|1")
              .kind == PacketKind::Invalid);
    CHECK(parse_server_packet("PSYRELAY1|ROOM|" + std::string(33u, 'A') +
                              "|demo_game|1|1|4|0|coop|hub|Alice|Srv")
              .kind == PacketKind::Invalid);
    CHECK(parse_server_packet("PSYRELAY1|ROOM|CODE9|" + std::string(17u, 'g') +
                              "|1|1|4|0|coop|hub|Alice|Srv")
              .kind == PacketKind::Invalid);

    // Endpoint parsing IPv4 + IPv6
    std::string host;
    std::uint16_t port = 0u;
    CHECK(parse_endpoint("relay.example.org:27780", host, port));
    CHECK(host == "relay.example.org" && port == 27780u);
    CHECK(parse_endpoint("[2001:db8::1]:27781", host, port));
    CHECK(host == "2001:db8::1" && port == 27781u);
    CHECK(format_endpoint(host, port) == "[2001:db8::1]:27781");
    CHECK(parse_endpoint("::1", host, port));
    CHECK(host == "::1" && port == kDefaultPort);
    CHECK(!parse_endpoint("bad host:27779", host, port));
    CHECK(!parse_endpoint("127.0.0.1:99999", host, port));

    // Request builders
    CHECK(build_list3_request("demo_game") == "PSYRELAY1|LIST3|demo_game");
    CHECK(build_list3_request("demo_game", "123-456") == "PSYRELAY1|LIST3|demo_game|123-456");
    CHECK(build_list3_request("BAD GAME").empty());
    CHECK(build_list3_request("demo_game", "not-a-token").empty());
    CHECK(build_lookup3_request("demo_game", "ROOM1", "1-2") == "PSYRELAY1|LOOKUP3|demo_game|ROOM1|1-2");
    CHECK(build_ping_request("demo_game") == "PSYRELAY1|PING|demo_game");
    CHECK(build_menu_request("demo_game", 2u, "Alice", "idle:0", "9-8") == "PSYRELAY1|MENU|demo_game|2|Alice|idle:0|9-8");
    CHECK(build_menu_leave_request() == "PSYRELAY1|MENU_LEAVE");
}

void test_zero_traffic_when_closed() {
    DirectoryConfig cfg;
    cfg.game_id = "demo_game";
    cfg.protocol_version = 1u;
    DirectoryClient client(cfg);
    CHECK(!client.join_panel_open());
    CHECK(!client.background_polling_enabled());
    CHECK(!client.menu_presence_enabled());
    CHECK(client.request_list("127.0.0.1:27779") == 0u);
    CHECK(client.queued_request_count() == 0u);
    CHECK(client.poll_results().empty());
    client.shutdown();
}

} // namespace

int main() {
    test_protocol_fixture();
    test_other_packets_and_builders();
    test_zero_traffic_when_closed();
    return failures ? 1 : 0;
}
