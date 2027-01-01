#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/untrusted.h"

#include "json_mini.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

bool g_link_opened = false;
std::string g_last_link;

bool fake_open_link(const char* url, void*) {
    g_link_opened = true;
    g_last_link = (url != nullptr) ? url : "";
    return true;
}

std::string g_last_clipboard;
bool fake_copy_text(const char* text, void*) {
    g_last_clipboard = (text != nullptr) ? text : "";
    return true;
}

void test_text_sanitization_and_literals() {
    // Invalid UTF-8 becomes U+FFFD.
    const std::string bad_utf8 = std::string("a") + std::string("\x80\xC0\xAF", 3) + "b";
    const std::string clean_bad = sanitize_untrusted_message(bad_utf8);
    CHECK(!clean_bad.empty());
    CHECK(decode_utf8_codepoints(clean_bad).front() == 'a');
    CHECK(decode_utf8_codepoints(clean_bad).back() == 'b');
    CHECK(decode_utf8_codepoints(clean_bad)[1] == kReplacementCodepoint);

    // Controls, newlines, BiDi overrides/isolates, and zero-width chars stripped in names.
    const std::string evil_name =
        std::string("\xE2\x80\xAE") +     // U+202E RLO
        "\xE2\x81\xA6" +                  // U+2066 LRI
        "\xE2\x80\x8F" +                  // U+200F RLM
        "\xD8\x9C" +                      // U+061C ALM
        "\xE2\x80\x8B" +                  // U+200B ZWSP
        "\xEF\xBB\xBF" +                  // U+FEFF BOM
        "\xE2\x80\x8D" +                  // U+200D ZWJ
        "Al\x07\x1B\r\nex";
    CHECK(sanitize_player_name(evil_name) == "Alex");

    // Zalgo combining marks capped to 2 and orphan leading combining marks dropped.
    std::string zalgo = "\xCC\x81"; // orphan leading acute
    zalgo += "A";
    for (int i = 0; i < 20; ++i) {
        zalgo += "\xCC\x81";
    }
    const std::string clean_zalgo = sanitize_player_name(zalgo);
    const auto zcps = decode_utf8_codepoints(clean_zalgo);
    CHECK(zcps.size() == 3u);
    CHECK(zcps[0] == 'A');
    CHECK(zcps[1] == 0x0301u);
    CHECK(zcps[2] == 0x0301u);

    // Codepoint length cap cuts on whole codepoints.
    std::string long_accent;
    for (int i = 0; i < 50; ++i) long_accent += "\xC3\xAB"; // e with diaeresis
    const std::string capped_name = sanitize_player_name(long_accent);
    CHECK(decode_utf8_codepoints(capped_name).size() == 32u);

    // Literal markup/tokens are preserved without expansion.
    CHECK(sanitize_player_name("{pick}") == "{pick}");
    CHECK(sanitize_player_name("{back}") == "{back}");
    CHECK(sanitize_untrusted_message("<b>Admin</b> [+] System #FF0000") == "<b>Admin</b> [+] System #FF0000");

    // Player named {pick} renders literally in DrawList without forging a system message.
    OverlayFrameState frame;
    frame.screen_w = 1280;
    frame.screen_h = 720;
    frame.toasts.push_back(HudToast{"hi", MessageKind::Chat, 0.0f, 10.0f, "{pick}"});
    const DrawList dl = build_overlay_draw_list(frame, default_theme());
    const std::string formatted = format_draw_list(dl);
    CHECK(formatted.find("[Chat] {pick}: hi") != std::string::npos);
}

void test_list_caps_and_numeric_bounds() {
    const auto b1 = clamp_player_counts(-5, -10);
    CHECK(b1.players == 0 && b1.max_players == 0);
    const auto b2 = clamp_player_counts(100, 8);
    CHECK(b2.players == 8 && b2.max_players == 8);
    CHECK(clamp_ping_ms(-50) == -1);
    CHECK(clamp_ping_ms(999999) == kMaxPingMs);

    RadarBlip bad_blip;
    bad_blip.rel_x = std::numeric_limits<float>::quiet_NaN();
    bad_blip.rel_y = 0.2f;
    RadarBlip out_blip;
    CHECK(!sanitize_radar_blip(bad_blip, out_blip));
    bad_blip.rel_x = std::numeric_limits<float>::infinity();
    CHECK(!sanitize_radar_blip(bad_blip, out_blip));

    bad_blip.rel_x = 1e9f;
    bad_blip.rel_y = -1e9f;
    bad_blip.dist_meters = 1e9f;
    CHECK(sanitize_radar_blip(bad_blip, out_blip));
    CHECK(out_blip.rel_x == 1.0f && out_blip.rel_y == -1.0f && out_blip.dist_meters == 99999.0f);

    // Worst-case frame with huge lists and NaN/Inf radar blips never crashes or overflows.
    OverlayFrameState frame;
    frame.fps = 999999;
    frame.mode_panel.visible = true;
    frame.mode_panel.show_radar = true;
    for (int i = 0; i < 500; ++i) {
        frame.toasts.push_back(HudToast{"msg " + std::to_string(i), MessageKind::Info, 0.0f, 10.0f, ""});
    }
    for (int i = 0; i < 200; ++i) {
        frame.roster_lines.push_back("player " + std::to_string(i));
        RadarBlip b;
        b.rel_x = (i % 3 == 0) ? std::numeric_limits<float>::quiet_NaN() : 10.0f;
        b.rel_y = (i % 5 == 0) ? std::numeric_limits<float>::infinity() : -10.0f;
        frame.mode_panel.radar_blips.push_back(b);
    }
    const OverlayFrameState clean = sanitize_overlay_frame(frame);
    CHECK(clean.fps == kMaxFps);
    CHECK(clean.toasts.size() == kMaxMessages);
    CHECK(clean.toasts.back().text == "msg 499");
    CHECK(clean.roster_lines.size() == kMaxPlayers + 1u);
    CHECK(clean.mode_panel.radar_blips.size() == kMaxRadarBlips);
    const DrawList dl = build_overlay_draw_list(frame, default_theme());
    CHECK(!dl.commands.empty());
}

void test_link_guard() {
    HostServices svc;
    svc.open_link = fake_open_link;
    g_link_opened = false;
    g_last_link.clear();

    CHECK(!try_open_trusted_link(svc, LinkOrigin::ChatMessage, "https://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::RoomName, "https://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::PlayerName, "https://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::RuleText, "https://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::InviteText, "https://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::TrustedGameAction, "http://example.org"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::TrustedGameAction, "javascript:alert(1)"));
    CHECK(!try_open_trusted_link(svc, LinkOrigin::TrustedGameAction, "https://example.org/a b"));
    CHECK(!g_link_opened);

    CHECK(try_open_trusted_link(svc, LinkOrigin::TrustedGameAction, "https://example.org/docs"));
    CHECK(g_link_opened && g_last_link == "https://example.org/docs");
}

void test_invite_parser() {
    const auto plain = parse_invite("SKY-482");
    CHECK(plain.ok && plain.kind == InviteKind::RoomCode && plain.room_code == "SKY-482");

    const auto at_host = parse_invite("SKY-482@play.example.org:7777");
    CHECK(at_host.ok && at_host.kind == InviteKind::CodeAtHost);
    CHECK(at_host.room_code == "SKY-482" && at_host.host == "play.example.org" && at_host.port == 7777u);

    const auto uri = parse_invite("skyline://relay.example.org:9000/SKY-482#ABCD-1234");
    CHECK(uri.ok && uri.kind == InviteKind::UriInvite);
    CHECK(uri.scheme == "skyline" && uri.host == "relay.example.org" && uri.port == 9000u);
    CHECK(uri.room_code == "SKY-482" && uri.fingerprint == "ABCD-1234");

    const auto ipv6 = parse_invite("[::1]:7777");
    CHECK(ipv6.ok && ipv6.kind == InviteKind::DirectAddress && ipv6.host == "::1" && ipv6.port == 7777u);

    const auto at_fp = parse_invite("SKY-482@play.example.org:27779#SHA256:abcd_1234");
    CHECK(at_fp.ok && at_fp.kind == InviteKind::CodeAtHost);
    CHECK(at_fp.room_code == "SKY-482" && at_fp.host == "play.example.org" && at_fp.port == 27779u);
    CHECK(at_fp.fingerprint == "SHA256:abcd_1234");

    const auto dir_v4_fp = parse_invite("198.51.100.10:27777#ABCD-1234");
    CHECK(dir_v4_fp.ok && dir_v4_fp.kind == InviteKind::DirectAddress);
    CHECK(dir_v4_fp.host == "198.51.100.10" && dir_v4_fp.port == 27777u && dir_v4_fp.fingerprint == "ABCD-1234");

    const auto dir_v6_fp = parse_invite("[2001:db8::1]:27778#FPRINT-01");
    CHECK(dir_v6_fp.ok && dir_v6_fp.kind == InviteKind::DirectAddress);
    CHECK(dir_v6_fp.host == "2001:db8::1" && dir_v6_fp.port == 27778u && dir_v6_fp.fingerprint == "FPRINT-01");

    // Rejected inputs.
    CHECK(!parse_invite("").ok);
    CHECK(!parse_invite(std::string(kMaxInviteBytes + 1u, 'A')).ok);
    CHECK(!parse_invite("SKY-482\n").ok);
    CHECK(!parse_invite("--exec").ok);
    CHECK(!parse_invite("skyline://host:9000/CODE?arg=1").ok);
    CHECK(!parse_invite("javascript://alert/1").ok);
    CHECK(!parse_invite("host:0").ok);
    CHECK(!parse_invite("host:70000").ok);
    CHECK(!parse_invite("SKY-482@play.example.org:27779#").ok);
    CHECK(!parse_invite("198.51.100.10:27777#bad!fp").ok);
    CHECK(!parse_invite("SKY-482#ABCD").ok);
    CHECK(!parse_invite("#ABCD").ok);
    CHECK(!parse_invite("host:27777#a#b").ok);

    // Lobby snapshot caps and untrusted text sanitization.
    LobbySnapshot raw_lobby;
    raw_lobby.server_ping_ms = 50000;
    raw_lobby.online_rooms.resize(kMaxRooms + 12u);
    for (std::size_t i = 0u; i < raw_lobby.online_rooms.size(); ++i) {
        raw_lobby.online_rooms[i].code = "RM-" + std::to_string(i);
        raw_lobby.online_rooms[i].name = std::string("Room\xE2\x80\xAE") + "\x07" + std::to_string(i);
        raw_lobby.online_rooms[i].host_name = "Host\nLine";
        raw_lobby.online_rooms[i].players = 10;
        raw_lobby.online_rooms[i].max_players = 4;
        raw_lobby.online_rooms[i].host_ping_ms = 25000;
        raw_lobby.online_rooms[i].is_local = true;
    }
    raw_lobby.local_rooms.resize(kMaxRooms + 5u);
    raw_lobby.servers.resize(kMaxServers + 4u);
    raw_lobby.servers[0].address = "relay.example.org:27779\r\n";
    raw_lobby.servers[0].ping_ms = -5;
    raw_lobby.servers[0].public_rooms = 100;
    const LobbySnapshot clean_lobby = sanitize_lobby_snapshot(raw_lobby);
    CHECK(clean_lobby.server_ping_ms == kMaxPingMs);
    CHECK(clean_lobby.online_rooms.size() == kMaxRooms);
    CHECK(!clean_lobby.online_rooms[0].is_local);
    CHECK(clean_lobby.local_rooms.size() == kMaxRooms);
    CHECK(clean_lobby.local_rooms[0].is_local);
    CHECK(clean_lobby.servers.size() == kMaxServers);
    CHECK(clean_lobby.online_rooms[0].name == "Room0");
    CHECK(clean_lobby.online_rooms[0].host_name == "HostLine");
    CHECK(clean_lobby.online_rooms[0].players == 4);
    CHECK(clean_lobby.online_rooms[0].host_ping_ms == kMaxPingMs);
    CHECK(clean_lobby.servers[0].address == "relay.example.org:27779");
    CHECK(clean_lobby.servers[0].ping_ms == -1);
    CHECK(clean_lobby.servers[0].public_rooms == static_cast<int>(kMaxRooms));

    LobbySnapshot bad_addr_lobby;
    RoomEntry bad_on;
    bad_on.code = "BAD1";
    bad_on.server_address = "relay.example/evil";
    bad_addr_lobby.online_rooms.push_back(bad_on);
    RoomEntry good_on;
    good_on.code = "OK1";
    good_on.server_address = "relay.example.org:27779";
    bad_addr_lobby.online_rooms.push_back(good_on);
    ServerEntry bad_srv;
    bad_srv.address = "bad host:99999";
    bad_addr_lobby.servers.push_back(bad_srv);
    const LobbySnapshot clean_bad = sanitize_lobby_snapshot(bad_addr_lobby);
    CHECK(clean_bad.online_rooms.size() == 1u);
    CHECK(clean_bad.online_rooms[0].code == "OK1");
    CHECK(clean_bad.servers.empty());
}

void test_secrets_privacy_and_redaction() {
    HostServices svc;
    svc.copy_text = fake_copy_text;
    g_last_clipboard.clear();

    SecretTextField pw;
    pw.open();
    pw.append_utf8("s\xC3\xA9" "cret!");
    CHECK(pw.codepoint_count() == 7u);
    CHECK(pw.display_for_draw_list() == "*******");
    CHECK(pw.display_for_draw_list().find("cret") == std::string::npos);

    // Non-explicit copy refused; explicit copy allowed.
    CHECK(!pw.copy_if_explicit(svc, false));
    CHECK(g_last_clipboard.empty());
    CHECK(pw.copy_if_explicit(svc, true));
    CHECK(g_last_clipboard == "s\xC3\xA9" "cret!");

    pw.backspace();
    CHECK(pw.codepoint_count() == 6u);
    pw.close();
    CHECK(pw.empty());
    CHECK(!pw.is_open());

    // Chat mask_input and /password command never leak raw password into DrawList.
    OverlayFrameState frame;
    frame.status_line = "ONLINE | ROOM: SKY-482";
    frame.hide_room_codes = true;
    frame.chat_overlay.open = true;
    frame.chat_overlay.mask_input = true;
    frame.chat_overlay.input_text = "TopSecretPW";
    const DrawList dl1 = build_overlay_draw_list(frame, default_theme());
    const std::string text1 = format_draw_list(dl1);
    CHECK(text1.find("TopSecretPW") == std::string::npos);
    CHECK(text1.find("SKY-482") == std::string::npos);
    CHECK(text1.find("ROOM: ****") != std::string::npos);

    frame.chat_overlay.mask_input = false;
    frame.chat_overlay.is_command_mode = true;
    frame.chat_overlay.input_text = "/password UltraSecret123";
    const DrawList dl2 = build_overlay_draw_list(frame, default_theme());
    const std::string text2 = format_draw_list(dl2);
    CHECK(text2.find("UltraSecret123") == std::string::npos);
    CHECK(text2.find("/password **************") != std::string::npos);

    // Privacy display masking.
    PrivacyOptions priv{true, true};
    CHECK(mask_room_code_for_display("SKY-482", priv) == "****");
    CHECK(mask_address_for_display("203.0.113.5:7777", priv) == "[hidden address]");

    // Bug-report redaction scrubs passwords, room codes, invites, IPv4, and IPv6.
    RedactionContext ctx;
    ctx.passwords = {"MyPass99!"};
    ctx.room_codes = {"ABC-789"};
    const std::string report =
        "pw=MyPass99! /password CmdSecret9 room=ABC-789 ROOM: XYZ-111 "
        "invite=skyline://relay.example.org:9000/XYZ-111#FPRINT "
        "join=XYZ-111@relay.example.org:9000 peer=203.0.113.42:7777 v6=[2001:db8::1]:7777";
    const std::string scrubbed = redact_for_bug_report(report, ctx);
    CHECK(scrubbed.find("MyPass99!") == std::string::npos);
    CHECK(scrubbed.find("CmdSecret9") == std::string::npos);
    CHECK(scrubbed.find("ABC-789") == std::string::npos);
    CHECK(scrubbed.find("XYZ-111") == std::string::npos);
    CHECK(scrubbed.find("FPRINT") == std::string::npos);
    CHECK(scrubbed.find("203.0.113.42") == std::string::npos);
    CHECK(scrubbed.find("2001:db8::1") == std::string::npos);
}

void test_shared_psynet_protocol_fixture() {
    const std::string path = std::string(PSYNET_UI_SOURCE_DIR) + "/tests/fixtures/psynet_protocol.json";
    std::ifstream in(path, std::ios::binary);
    CHECK(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string text = ss.str();

    detail::JsonValue root;
    std::string err;
    detail::JsonParser parser(text, 16);
    CHECK(parser.parse(root, err));

    const detail::JsonValue* valid_lobbies = root.find("valid_lobbies");
    const detail::JsonValue* invalid_packets = root.find("invalid_packets");
    const detail::JsonValue* error_packets = root.find("error_packets");
    const detail::JsonValue* valid_invites = root.find("valid_invites");
    const detail::JsonValue* invalid_invites = root.find("invalid_invites");
    CHECK(valid_lobbies && valid_lobbies->kind == detail::JsonValue::Kind::Array && !valid_lobbies->array.empty());
    CHECK(invalid_packets && invalid_packets->kind == detail::JsonValue::Kind::Array && !invalid_packets->array.empty());
    CHECK(error_packets && error_packets->kind == detail::JsonValue::Kind::Array && !error_packets->array.empty());
    CHECK(valid_invites && valid_invites->kind == detail::JsonValue::Kind::Array && !valid_invites->array.empty());
    CHECK(invalid_invites && invalid_invites->kind == detail::JsonValue::Kind::Array && !invalid_invites->array.empty());

    // Note: valid_lobbies and invalid_packets are pinned for the optional psynet_directory library (#44);
    // psynet_ui::core intentionally has no wire-protocol packet parser.
    for (const detail::JsonValue& entry : error_packets->array) {
        const detail::JsonValue* kind = entry.find("kind");
        CHECK(kind && kind->kind == detail::JsonValue::Kind::String);
        if (!kind || kind->kind != detail::JsonValue::Kind::String) continue;
        const std::string mapped = server_error_string_id(kind->text);
        CHECK(mapped != str_id::kServerErrorUnknown);
        if (kind->text == "UNSUPPORTED_GAME") {
            CHECK(mapped == str_id::kServerErrorUnsupportedGame);
        } else if (kind->text == "UPDATE_REQUIRED") {
            CHECK(mapped == str_id::kServerErrorUpdateRequired);
        } else if (kind->text == "RATE_LIMIT") {
            CHECK(mapped == str_id::kServerErrorRateLimit);
        }
    }

    const std::vector<std::string> allowed_schemes = {"BrainTumbler"};
    for (const detail::JsonValue& entry : valid_invites->array) {
        const detail::JsonValue* raw = entry.find("raw");
        const detail::JsonValue* code = entry.find("code");
        const detail::JsonValue* host = entry.find("host");
        const detail::JsonValue* port = entry.find("port");
        const detail::JsonValue* fp = entry.find("fingerprint");
        const detail::JsonValue* scheme = entry.find("scheme");
        CHECK(raw && code && host && port && fp && scheme);
        if (!raw || !code || !host || !port || !fp || !scheme) continue;
        const InviteParseResult res = parse_invite(raw->text, allowed_schemes);
        CHECK(res.ok);
        CHECK(res.room_code == code->text);
        CHECK(res.host == host->text);
        const std::uint16_t eff_port = res.port == 0u ? 27779u : res.port;
        CHECK(eff_port == static_cast<std::uint16_t>(port->number));
        const std::string exp_fp = (fp->kind == detail::JsonValue::Kind::String) ? fp->text : std::string();
        const std::string exp_scheme = (scheme->kind == detail::JsonValue::Kind::String) ? scheme->text : std::string();
        CHECK(res.fingerprint == exp_fp);
        CHECK(res.scheme == exp_scheme);
    }

    // Exercise uppercase URI scheme against mixed-case allowlist entry.
    const InviteParseResult upper_uri =
        parse_invite("BRAINTUMBLER://127.0.0.1/NOHASH", allowed_schemes);
    CHECK(upper_uri.ok);
    CHECK(upper_uri.kind == InviteKind::UriInvite);
    CHECK(upper_uri.room_code == "NOHASH");

    bool saw_evil = false;
    for (const detail::JsonValue& entry : invalid_invites->array) {
        CHECK(entry.kind == detail::JsonValue::Kind::String);
        const InviteParseResult res = parse_invite(entry.text, allowed_schemes);
        CHECK(!res.ok);
        if (entry.text == "evil://relay.example.com:27779/XYZ789") {
            saw_evil = true;
            CHECK(parse_invite(entry.text).ok); // rejected strictly by scheme allowlist
        }
    }
    CHECK(saw_evil);
}

} // namespace

int main() {
    test_text_sanitization_and_literals();
    test_list_caps_and_numeric_bounds();
    test_link_guard();
    test_invite_parser();
    test_secrets_privacy_and_redaction();
    test_shared_psynet_protocol_fixture();
    return failures ? 1 : 0;
}
