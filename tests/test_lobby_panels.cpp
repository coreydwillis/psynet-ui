#include "check.h"

#include "psynet_ui/accessibility.h"
#include "psynet_ui/draw_list.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/lobby_panels.h"
#include "psynet_ui/pad_input.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/untrusted.h"

#include "json_mini.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

bool g_update_goldens = false;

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

void write_text(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

struct FakeHostServices {
    std::map<std::string, std::string> settings;
    std::string clipboard;
    int read_calls = 0;
    int copy_calls = 0;

    static bool copy_cb(const char* text, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        ++self->copy_calls;
        self->clipboard = text ? text : "";
        return true;
    }

    static bool read_cb(char* out_buf, std::size_t out_cap, std::size_t* out_len, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        ++self->read_calls;
        const std::size_t n = self->clipboard.size();
        if (out_len) *out_len = n;
        if (n > out_cap) return false;
        if (n > 0u) std::memcpy(out_buf, self->clipboard.data(), n);
        return true;
    }

    static bool load_cb(const char* key, char* out_buf, std::size_t out_cap, std::size_t* out_len, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        auto it = self->settings.find(key ? key : "");
        if (it == self->settings.end()) return false;
        const std::size_t n = it->second.size();
        if (out_len) *out_len = n;
        if (n > out_cap) return false;
        if (n > 0u) std::memcpy(out_buf, it->second.data(), n);
        return true;
    }

    static bool save_cb(const char* key, const char* value, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        self->settings[key ? key : ""] = value ? value : "";
        return true;
    }

    HostServices make() {
        HostServices hs;
        hs.copy_text = &copy_cb;
        hs.read_text = &read_cb;
        hs.load_setting = &load_cb;
        hs.save_setting = &save_cb;
        hs.user_data = this;
        return hs;
    }
};

struct FakeOverlayHost : IOverlayHost {
    std::vector<OverlayAction> actions;
    std::string next_error_code;
    ActionResultState next_state = ActionResultState::Pending;

    ActionStatus dispatch(const OverlayAction& action) override {
        actions.push_back(action);
        ActionStatus st;
        st.request_id = action.request_id;
        st.action_id = action.action_id;
        st.state = next_state;
        st.error_code = next_error_code;
        next_error_code.clear();
        next_state = ActionResultState::Pending;
        return st;
    }
};

bool fake_invite_has_pw(std::string_view raw, void* /*ud*/) {
    return raw.find(".pw_") != std::string_view::npos;
}

LobbyPanelConfig default_cfg() {
    LobbyPanelConfig cfg;
    cfg.default_server = "relay.example.org:27779";
    cfg.allowed_invite_schemes = {"braintumbler"};
    cfg.invite_has_password_fn = &fake_invite_has_pw;
    return cfg;
}

RoomEntry make_room(const char* code, const char* name, const char* host, const char* mode, const char* world,
                    int players, int max_players, bool has_pw, int host_ping_ms,
                    const char* server = "relay.example.org:27779", int proto = 2,
                    const char* ver_label = "1.2.0", const char* fp = "") {
    RoomEntry r;
    r.code = code;
    r.name = name;
    r.host_name = host;
    r.mode = mode;
    r.world = world;
    r.players = players;
    r.max_players = max_players;
    r.has_password = has_pw;
    r.host_ping_ms = host_ping_ms;
    r.server_address = server;
    r.protocol_version = proto;
    r.version_label = ver_label;
    r.fingerprint = fp;
    return r;
}

OverlayHostSnapshot make_sample_snapshot(FakeHostServices& fhs) {
    OverlayHostSnapshot snap;
    snap.services = fhs.make();
    snap.lobby.online_status = DirectoryStatus::Ready;
    snap.lobby.local_status = DirectoryStatus::Ready;
    snap.lobby.active_server = "relay.example.org:27779";
    snap.lobby.server_ping_ms = 24;
    snap.lobby.local_protocol_version = 2;
    snap.lobby.local_version_label = "1.2.0";
    snap.lobby.online_rooms = {
        make_room("SKY-101", "Skyline Patrol", "Alex", "coop", "station_hub", 3, 8, false, 18),
        make_room("CLD-202", "Cloud Run", "Sam", "time_trial", "cloud_deck", 2, 6, true, 30),
        make_room("FUL-303", "Packed Room", "Lee", "coop", "station_hub", 4, 4, false, 12),
        make_room("OLD-404", "Old Build", "Pat", "coop", "cloud_deck", 1, 4, false, 10,
                  "relay.example.org:27779", 1, "1.1.0"),
        make_room("NOP-505", "No Host Ping", "Kai", "coop", "station_hub", 1, 8, false, -1),
    };
    RoomEntry lan = make_room("LAN-1", "Living Room LAN", "Casey", "coop", "station_hub", 2, 4, false, -1, "", 2,
                              "1.2.0");
    lan.is_local = true;
    lan.direct_address = "192.0.2.10:27777";
    lan.direct_ping_ms = 3;
    snap.lobby.local_rooms.push_back(lan);

    ServerEntry s1;
    s1.address = "relay.example.org:27779";
    s1.name = "Primary US";
    s1.ping_ms = 24;
    s1.is_default = true;
    s1.reachable = true;
    s1.public_rooms = 5;
    ServerEntry s2;
    s2.address = "eu.example.org:27779";
    s2.name = "EU West";
    s2.ping_ms = -1;
    s2.reachable = false;
    ServerEntry s3;
    s3.address = "ap.example.org:27779";
    s3.name = "AP Checking";
    s3.pinging = true;
    snap.lobby.servers = {s1, s2, s3};
    return snap;
}

void tick_idle(LobbyPanelsController& ctrl, const OverlayHostSnapshot& snap, FakeOverlayHost& host) {
    InputFrame idle;
    idle.dt_sec = 0.016f;
    ctrl.handle_input(idle, snap, host);
}

LobbyStepResult tap_key(LobbyPanelsController& ctrl, PhysicalKey key, const OverlayHostSnapshot& snap,
                        FakeOverlayHost& host, float dt = 0.016f) {
    InputFrame down;
    down.keys.set(key, true);
    down.dt_sec = dt;
    LobbyStepResult res = ctrl.handle_input(down, snap, host);
    InputFrame up;
    up.dt_sec = dt;
    ctrl.handle_input(up, snap, host);
    return res;
}

LobbyStepResult type_text(LobbyPanelsController& ctrl, const std::string& utf8, const OverlayHostSnapshot& snap,
                          FakeOverlayHost& host) {
    InputFrame f;
    f.utf8_text = utf8;
    f.text_from_os = true;
    f.dt_sec = 0.016f;
    return ctrl.handle_input(f, snap, host);
}

LobbyStepResult tap_pad(LobbyPanelsController& ctrl, std::uint32_t btn, const OverlayHostSnapshot& snap,
                        FakeOverlayHost& host, float dt = 0.016f) {
    InputFrame down;
    down.pad_buttons = btn;
    down.dt_sec = dt;
    LobbyStepResult res = ctrl.handle_input(down, snap, host);
    InputFrame up;
    up.dt_sec = dt;
    ctrl.handle_input(up, snap, host);
    return res;
}

void verify_draw_list_invariants(const DrawList& list) {
    constexpr float kEps = 0.5f;
    int clip_depth = 0;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            ++clip_depth;
        } else if (cmd.kind == DrawCommandKind::PopClip) {
            CHECK(clip_depth > 0);
            --clip_depth;
        } else if (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect) {
            CHECK(cmd.rect.x >= -kEps);
            CHECK(cmd.rect.y >= -kEps);
            CHECK(cmd.rect.right() <= list.layout_w + kEps);
            CHECK(cmd.rect.bottom() <= list.layout_h + kEps);
        }
    }
    CHECK(clip_depth == 0);
}

void check_golden(const char* name, const LobbyPanelsController& ctrl, const OverlayHostSnapshot& snap,
                  const Theme& theme) {
    const OverlayFrameState frame = ctrl.build_frame(snap, 1280, 720, 100, 0.0f);
    const DrawList dl = build_overlay_draw_list(frame, theme);
    verify_draw_list_invariants(dl);
    const std::string formatted = format_draw_list(dl);
    const std::string path = source_path(("tests/golden/" + std::string(name) + ".txt").c_str());
    if (g_update_goldens) {
        write_text(path, formatted);
        return;
    }
    const std::string expected = read_text(path);
    CHECK(!expected.empty());
    CHECK(formatted == expected);
}

void test_goldens_and_states() {
    const Theme theme = default_theme();
    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    ctrl.open_join(snap, host);
    tick_idle(ctrl, snap, host);
    // Favorite Skyline Patrol so Favorites + Rooms groups both render.
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    check_golden("lobby_join_online", ctrl, snap, theme);

    tap_key(ctrl, PhysicalKey::BracketRight, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Local);
    check_golden("lobby_join_local", ctrl, snap, theme);

    tap_key(ctrl, PhysicalKey::BracketRight, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Saved);
    // Add an unlisted saved room via a temporary session reload.
    fhs.settings[kSettingLobbyRecentRooms] = "OLD-CODE@relay.example.org:27779\tMissing Friends";
    ctrl.load_from_host(fhs.make());
    check_golden("lobby_join_saved", ctrl, snap, theme);

    // Loading / Empty / Offline / Slow on Online tab.
    tap_key(ctrl, PhysicalKey::BracketLeft, snap, host);
    tap_key(ctrl, PhysicalKey::BracketLeft, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Online);

    OverlayHostSnapshot loading = make_sample_snapshot(fhs);
    loading.lobby.online_rooms.clear();
    loading.lobby.online_status = DirectoryStatus::Loading;
    check_golden("lobby_join_loading", ctrl, loading, theme);

    OverlayHostSnapshot empty = make_sample_snapshot(fhs);
    empty.lobby.online_rooms.clear();
    empty.lobby.online_status = DirectoryStatus::Ready;
    check_golden("lobby_join_empty", ctrl, empty, theme);

    OverlayHostSnapshot offline = make_sample_snapshot(fhs);
    offline.lobby.online_rooms.clear();
    offline.lobby.online_status = DirectoryStatus::Offline;
    offline.lobby.server_ping_ms = -1;
    check_golden("lobby_join_offline", ctrl, offline, theme);

    OverlayHostSnapshot slow = make_sample_snapshot(fhs);
    slow.lobby.online_rooms.clear();
    slow.lobby.online_status = DirectoryStatus::Slow;
    check_golden("lobby_join_slow", ctrl, slow, theme);

    // Join by Code with clipboard invite offer.
    fhs.clipboard = "braintumbler://other.example.org:27779/XYZ789#SHA256:deadbeef";
    ctrl.open_join_by_code(fhs.make());
    check_golden("lobby_join_by_code", ctrl, snap, theme);

    // Room Details: other server warning.
    OverlayHostSnapshot other_srv = make_sample_snapshot(fhs);
    other_srv.lobby.lookup.state = RoomLookupState::Found;
    other_srv.lobby.lookup.query_code = "XYZ789";
    other_srv.lobby.lookup.server_address = "other.example.org:27779";
    other_srv.lobby.lookup.room =
        make_room("XYZ789", "Other Server Room", "Alex", "coop", "station_hub", 2, 8, false, 40,
                  "other.example.org:27779", 2, "1.2.0", "SHA256:deadbeef");
    ctrl.open_room_preview("XYZ789", "other.example.org:27779", "SHA256:deadbeef", false, other_srv, host);
    other_srv.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(other_srv);
    check_golden("lobby_room_details_other_server", ctrl, other_srv, theme);
    const std::string det_text = format_draw_list(build_overlay_draw_list(ctrl.build_frame(other_srv, 1280, 720), theme));
    CHECK(det_text.find("Unavailable") == std::string::npos);
    CHECK(det_text.find("On other.example.org:27779") != std::string::npos);
    CHECK(det_text.find("~64 ms (you + host)") != std::string::npos);

    // Room Details: client needs update.
    OverlayHostSnapshot ver_snap = make_sample_snapshot(fhs);
    ver_snap.lobby.lookup.state = RoomLookupState::Found;
    ver_snap.lobby.lookup.room =
        make_room("NEW-999", "Newer Host", "Sam", "coop", "cloud_deck", 1, 4, false, 20,
                  "relay.example.org:27779", 3, "1.3.0");
    ctrl.open_room_preview("NEW-999", "relay.example.org:27779", "", false, ver_snap, host);
    ver_snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(ver_snap);
    check_golden("lobby_room_details_version_mismatch", ctrl, ver_snap, theme);

    // Room Details: fingerprint mismatch stops join.
    OverlayHostSnapshot fp_snap = make_sample_snapshot(fhs);
    fp_snap.lobby.lookup.state = RoomLookupState::Found;
    fp_snap.lobby.lookup.room =
        make_room("FP-1", "Spoofed Host", "Eve", "coop", "station_hub", 1, 4, false, 15,
                  "relay.example.org:27779", 2, "1.2.0", "SHA256:bad000");
    ctrl.open_room_preview("FP-1", "relay.example.org:27779", "SHA256:good111", false, fp_snap, host);
    fp_snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(fp_snap);
    check_golden("lobby_room_details_fingerprint_mismatch", ctrl, fp_snap, theme);

    // Password Prompt (masked only).
    OverlayHostSnapshot pw_snap = make_sample_snapshot(fhs);
    pw_snap.lobby.lookup.state = RoomLookupState::Found;
    pw_snap.lobby.lookup.room =
        make_room("CLD-202", "Cloud Run", "Sam", "time_trial", "cloud_deck", 2, 6, true, 30);
    ctrl.open_room_preview("CLD-202", "relay.example.org:27779", "", false, pw_snap, host);
    pw_snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(pw_snap);
    tap_key(ctrl, PhysicalKey::Enter, pw_snap, host);
    CHECK(ctrl.view() == LobbyView::PasswordPrompt);
    type_text(ctrl, "s3cr3t", pw_snap, host);
    check_golden("lobby_password_prompt", ctrl, pw_snap, theme);

    // Confirm Discard after typing in Password Prompt.
    tap_key(ctrl, PhysicalKey::Escape, pw_snap, host);
    CHECK(ctrl.view() == LobbyView::ConfirmDiscard);
    check_golden("lobby_confirm_discard", ctrl, pw_snap, theme);

    // Server Picker.
    ctrl.open_servers();
    check_golden("lobby_servers", ctrl, snap, theme);
}

void test_join_filter_sort_fav_and_selection_stability() {
    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    ctrl.open_join(snap, host);
    tick_idle(ctrl, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Online);

    // Sort defaults to Ping: incompatible version (OLD-404) and missing host ping (NOP-505) come after known ping.
    const std::string dl_ping = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_ping.find("Packed Room") < dl_ping.find("Skyline Patrol"));
    CHECK(dl_ping.find("Skyline Patrol") < dl_ping.find("No Host Ping"));
    CHECK(dl_ping.find("No Host Ping") < dl_ping.find("Old Build"));
    CHECK(dl_ping.find("Server ping: 24 ms") != std::string::npos);
    CHECK(dl_ping.find("coop / station_hub") != std::string::npos);
    CHECK(dl_ping.find("Locked") != std::string::npos);
    CHECK(dl_ping.find("2/6 | ~54 ms") != std::string::npos);
    CHECK(dl_ping.find("\"42 ms\"") == std::string::npos);
    // Ensure [Locked] pill and Locked value never duplicate on the same row.
    const std::size_t lock_pos = dl_ping.find("Locked");
    CHECK(lock_pos != std::string::npos && dl_ping.find("Locked", lock_pos + 6u) == std::string::npos);

    // Select Skyline Patrol, favorite it, reorder list, and confirm selection stays on Skyline Patrol.
    // Order by ping: Packed Room (36), Skyline Patrol (42), Cloud Run (54), No Host Ping (-1), Old Build (incompat).
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    const std::string sel_before = ctrl.selected_row_id();
    CHECK(sel_before.find("sky-101") != std::string::npos);
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    CHECK(ctrl.favorites().size() == 1u);
    CHECK(ctrl.selected_row_id() == sel_before);

    // Reverse online_rooms vector to simulate refresh reordering.
    std::reverse(snap.lobby.online_rooms.begin(), snap.lobby.online_rooms.end());
    ctrl.sync_state(snap);
    CHECK(ctrl.selected_row_id() == sel_before);

    // Cycle Filter to HideFull and OpenNoPassword via options.
    while (ctrl.selected_row_id() != "opt:filter") {
        tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    }
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.join_filter() == JoinFilter::HideFull);
    const std::string dl_hf = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_hf.find("Packed Room") == std::string::npos);

    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.join_filter() == JoinFilter::OpenNoPassword);
    const std::string dl_open = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_open.find("Cloud Run") == std::string::npos);

    // Cycle Sort to Players and Name.
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    CHECK(ctrl.selected_row_id() == "opt:sort");
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.join_sort() == JoinSort::Players);
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.join_sort() == JoinSort::Name);

    // Persistence round-trip (no password keys ever written).
    LobbyPanelsController reloaded;
    reloaded.configure(default_cfg());
    reloaded.load_from_host(fhs.make());
    CHECK(reloaded.favorites().size() == 1u);
    CHECK(reloaded.join_filter() == JoinFilter::OpenNoPassword);
    CHECK(reloaded.join_sort() == JoinSort::Name);
    for (const auto& kv : fhs.settings) {
        CHECK(kv.first.find("pass") == std::string::npos);
        CHECK(kv.second.find("s3cr3t") == std::string::npos);
    }
}

void test_invite_fixture_parity_and_clipboard_timing() {
    const std::string fixture_text = read_text(source_path("tests/fixtures/psynet_protocol.json"));
    detail::JsonValue root;
    std::string err;
    detail::JsonParser parser(fixture_text, 16);
    CHECK(parser.parse(root, err));
    const detail::JsonValue* valid_invites = root.find("valid_invites");
    const detail::JsonValue* invalid_invites = root.find("invalid_invites");
    CHECK(valid_invites && invalid_invites);

    FakeHostServices fhs;
    fhs.clipboard = "braintumbler://relay.example.org:27779/CLIP1#SHA256:cafe";
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    // Opening Join and Servers must NEVER read the clipboard.
    ctrl.open_join(snap, host);
    tick_idle(ctrl, snap, host);
    ctrl.open_servers();
    CHECK(fhs.read_calls == 0);

    // Opening Join by Code reads clipboard exactly once.
    ctrl.open_join_by_code(fhs.make());
    CHECK(fhs.read_calls == 1);
    // Subsequent frames must NOT re-read the clipboard.
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    CHECK(fhs.read_calls == 1);

    // Validate all valid_invites from the shared fixture.
    for (const detail::JsonValue& entry : valid_invites->array) {
        const detail::JsonValue* raw = entry.find("raw");
        const detail::JsonValue* code = entry.find("code");
        const detail::JsonValue* server = entry.find("server");
        const detail::JsonValue* fp = entry.find("fingerprint");
        CHECK(raw && code && server && fp);
        fhs.clipboard.clear();
        ctrl.open_join_by_code(fhs.make());
        type_text(ctrl, raw->text, snap, host);
        tap_key(ctrl, PhysicalKey::Enter, snap, host);
        CHECK(ctrl.view() == LobbyView::RoomDetails);
        CHECK(host.actions.back().kind == OverlayActionKind::LookupRoom);
        CHECK(host.actions.back().target_id == code->text);
        CHECK(host.actions.back().server_address == server->text);
        const std::string exp_fp = (fp->kind == detail::JsonValue::Kind::String) ? fp->text : std::string();
        CHECK(host.actions.back().fingerprint == exp_fp);
        tap_key(ctrl, PhysicalKey::Escape, snap, host);
    }

    // Validate all invalid_invites are rejected and stay in JoinByCode.
    for (const detail::JsonValue& entry : invalid_invites->array) {
        if (entry.text.empty()) continue;
        fhs.clipboard.clear();
        ctrl.open_join_by_code(fhs.make());
        type_text(ctrl, entry.text, snap, host);
        const std::size_t before = host.actions.size();
        tap_key(ctrl, PhysicalKey::Enter, snap, host);
        CHECK(ctrl.view() == LobbyView::JoinByCode);
        CHECK(host.actions.size() == before);
    }
}

void test_password_security_and_fingerprint_mismatch() {
    FakeHostServices fhs;
    FakeOverlayHost host;
    AccessibilityAnnouncer announcer;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    ctrl.set_announcer(&announcer);

    // 1. Invite without password -> RoomDetails -> PasswordPrompt.
    snap.lobby.lookup.state = RoomLookupState::Found;
    snap.lobby.lookup.room = make_room("CLD-202", "Cloud Run", "Sam", "time_trial", "cloud_deck", 2, 6, true, 30,
                                       "relay.example.org:27779", 2, "1.2.0", "SHA256:fp123");
    ctrl.open_room_preview("CLD-202", "relay.example.org:27779", "SHA256:fp123", false, snap, host);
    tick_idle(ctrl, snap, host);
    snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(snap);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == LobbyView::PasswordPrompt);

    type_text(ctrl, "UltraSecret99", snap, host);
    const std::string dl = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl.find("UltraSecret99") == std::string::npos);
    CHECK(dl.find("*************") != std::string::npos);
    for (const auto& a : announcer.peek()) {
        CHECK(a.text.find("UltraSecret99") == std::string::npos);
    }

    // Back -> Keep editing preserves typed password; Discard wipes it.
    tap_key(ctrl, PhysicalKey::Escape, snap, host);
    CHECK(ctrl.view() == LobbyView::ConfirmDiscard);
    tap_key(ctrl, PhysicalKey::Enter, snap, host); // Keep editing
    CHECK(ctrl.view() == LobbyView::PasswordPrompt);
    const std::string dl_kept = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_kept.find("*************") != std::string::npos);

    // Submit password -> dispatched once, wiped from settings and draw lists.
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(host.actions.back().kind == OverlayActionKind::JoinRoom);
    CHECK(host.actions.back().value == "UltraSecret99");
    CHECK(host.actions.back().fingerprint == "SHA256:fp123");
    for (const auto& kv : fhs.settings) {
        CHECK(kv.second.find("UltraSecret99") == std::string::npos);
    }

    // Action update FINGERPRINT_MISMATCH stops join and returns to RoomDetails.
    ActionStatus mismatch;
    mismatch.request_id = host.actions.back().request_id;
    mismatch.state = ActionResultState::Failed;
    mismatch.error_code = "FINGERPRINT_MISMATCH";
    snap.action_updates = {mismatch};
    ctrl.sync_state(snap);
    CHECK(ctrl.view() == LobbyView::RoomDetails);
    const std::string dl_mm = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_mm.find("fingerprint does not match") != std::string::npos);

    // 2. Invite WITH password skips PasswordPrompt completely.
    snap.action_updates.clear();
    fhs.clipboard.clear();
    ctrl.open_join_by_code(fhs.make());
    type_text(ctrl, "braintumbler://relay.example.org:27779/CLD-202#SHA256:fp123.pw_abc", snap, host);
    // Note: dot in fragment is invalid in parse_invite; invoke open_room_preview with invite_has_password=true.
    ctrl.open_room_preview("CLD-202", "relay.example.org:27779", "SHA256:fp123", true, snap, host);
    snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(snap);
    const std::size_t before = host.actions.size();
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == LobbyView::RoomDetails);
    CHECK(host.actions.size() == before + 1u);
    CHECK(host.actions.back().kind == OverlayActionKind::JoinRoom);

    // 3. Pinned invite whose lookup omits room.fingerprint is flagged as mismatch and blocked.
    OverlayHostSnapshot missing_fp = make_sample_snapshot(fhs);
    missing_fp.lobby.lookup.state = RoomLookupState::Found;
    missing_fp.lobby.lookup.room = make_room("PIN-1", "Missing FP", "Eve", "coop", "station_hub", 1, 4, false, 15,
                                             "relay.example.org:27779", 2, "1.2.0", "");
    ctrl.open_room_preview("PIN-1", "relay.example.org:27779", "SHA256:expected", false, missing_fp, host);
    missing_fp.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(missing_fp);
    const std::string dl_missing_fp =
        format_draw_list(build_overlay_draw_list(ctrl.build_frame(missing_fp, 1280, 720), default_theme()));
    CHECK(dl_missing_fp.find("fingerprint does not match") != std::string::npos);

    // 4. Immediate WRONG_PASSWORD leaves PasswordPrompt open for retry, and enforces 128-byte UTF-8 cap.
    OverlayHostSnapshot retry_snap = make_sample_snapshot(fhs);
    retry_snap.lobby.lookup.state = RoomLookupState::Found;
    retry_snap.lobby.lookup.room = make_room("CLD-202", "Cloud Run", "Sam", "time_trial", "cloud_deck", 2, 6, true, 30);
    ctrl.open_room_preview("CLD-202", "relay.example.org:27779", "", false, retry_snap, host);
    retry_snap.lobby.lookup.request_id = host.actions.back().request_id;
    ctrl.sync_state(retry_snap);
    tap_key(ctrl, PhysicalKey::Enter, retry_snap, host);
    CHECK(ctrl.view() == LobbyView::PasswordPrompt);
    type_text(ctrl, "wrong1", retry_snap, host);
    host.next_state = ActionResultState::Failed;
    host.next_error_code = "WRONG_PASSWORD";
    tap_key(ctrl, PhysicalKey::Enter, retry_snap, host);
    CHECK(ctrl.view() == LobbyView::PasswordPrompt);
    // Repeated multibyte UTF-8 text (2 bytes per char) must stay <= 128 bytes.
    std::string multibyte;
    for (int i = 0; i < 80; ++i) multibyte.append("\xC3\xA9");
    type_text(ctrl, multibyte, retry_snap, host);
    type_text(ctrl, "tail", retry_snap, host);
    tap_key(ctrl, PhysicalKey::Enter, retry_snap, host);
    CHECK(host.actions.back().kind == OverlayActionKind::JoinRoom);
    CHECK(host.actions.back().value.size() == 128u);

    // 5. Malformed saved-room server addresses are rejected on load_from_host().
    fhs.settings[kSettingLobbyFavorites] =
        "BAD1@bad host:99999\tBad\nGOOD@relay.example.org:27779\tGood";
    LobbyPanelsController check_saved;
    check_saved.configure(default_cfg());
    check_saved.load_from_host(fhs.make());
    CHECK(check_saved.favorites().size() == 1u);
    CHECK(check_saved.favorites()[0].code == "GOOD");

    // 6. Local rooms with same address/name but different codes have unique stable keys.
    RoomEntry l1;
    l1.is_local = true;
    l1.direct_address = "192.0.2.10:27777";
    l1.name = "Couch Co-op";
    l1.code = "LAN-A";
    RoomEntry l2 = l1;
    l2.code = "LAN-B";
    CHECK(l1.stable_key() != l2.stable_key());

    // 7. Lookup with request_id == 0 is ignored; matching lookup on another server warns.
    OverlayHostSnapshot stale_lk = make_sample_snapshot(fhs);
    stale_lk.lobby.lookup.request_id = 0u;
    stale_lk.lobby.lookup.state = RoomLookupState::Found;
    stale_lk.lobby.lookup.room = make_room("STALE", "Stale Room", "Eve", "coop", "station_hub", 1, 4, false, 10);
    ctrl.open_room_preview("REAL-1", "relay.example.org:27779", "", false, stale_lk, host);
    const std::uint64_t req_id = host.actions.back().request_id;
    ctrl.sync_state(stale_lk);
    const std::string dl_stale =
        format_draw_list(build_overlay_draw_list(ctrl.build_frame(stale_lk, 1280, 720), default_theme()));
    CHECK(dl_stale.find("Stale Room") == std::string::npos);

    stale_lk.lobby.lookup.request_id = req_id;
    stale_lk.lobby.lookup.server_address = "alt.example.org:27779";
    stale_lk.lobby.lookup.room = make_room("REAL-1", "Redirected Room", "Alex", "coop", "station_hub", 2, 4, false,
                                           20, "alt.example.org:27779");
    ctrl.sync_state(stale_lk);
    const std::string dl_redir =
        format_draw_list(build_overlay_draw_list(ctrl.build_frame(stale_lk, 1280, 720), default_theme()));
    CHECK(dl_redir.find("On alt.example.org:27779") != std::string::npos);
}

void test_gamepad_reachability_and_unresponsive_server() {
    FakeHostServices fhs;
    fhs.clipboard = "braintumbler://relay.example.org:27779/SKY-101";
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);
    snap.lobby.lookup.state = RoomLookupState::NoAnswer;

    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    ctrl.open_join(snap, host);
    tick_idle(ctrl, snap, host);

    // Gamepad-only navigation across all tabs.
    tap_pad(ctrl, kPadRB, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Local);
    tap_pad(ctrl, kPadRB, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Saved);
    tap_pad(ctrl, kPadLB, snap, host);
    tap_pad(ctrl, kPadLB, snap, host);
    CHECK(ctrl.active_join_tab() == JoinTab::Online);

    // Navigate down to opt:code using D-pad and press A.
    while (ctrl.selected_row_id() != "opt:code") {
        tap_pad(ctrl, kPadDown, snap, host);
    }
    tap_pad(ctrl, kPadA, snap, host);
    CHECK(ctrl.view() == LobbyView::JoinByCode);
    CHECK(ctrl.device() == InputDevice::Gamepad);

    // Accept clipboard offer with LB on gamepad -> RoomDetails with NoAnswer still lets player Join anyway!
    tap_pad(ctrl, kPadLB, snap, host);
    CHECK(ctrl.view() == LobbyView::RoomDetails);
    const std::string dl_noans = format_draw_list(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme()));
    CHECK(dl_noans.find("Join anyway") != std::string::npos);

    // Navigate back with B, enter Server picker, then custom ServerInput.
    tap_pad(ctrl, kPadB, snap, host);
    tap_pad(ctrl, kPadB, snap, host);
    CHECK(ctrl.view() == LobbyView::Join);
    while (ctrl.selected_row_id() != "opt:server") {
        tap_pad(ctrl, kPadDown, snap, host);
    }
    tap_pad(ctrl, kPadA, snap, host);
    CHECK(ctrl.view() == LobbyView::Servers);
    while (ctrl.selected_row_id() != "srv:custom") {
        tap_pad(ctrl, kPadDown, snap, host);
    }
    tap_pad(ctrl, kPadA, snap, host);
    CHECK(ctrl.view() == LobbyView::ServerInput);

    // Type one char via ScreenKeyboard (A) then press B -> ConfirmDiscard.
    tap_pad(ctrl, kPadA, snap, host);
    tap_pad(ctrl, kPadB, snap, host);
    CHECK(ctrl.view() == LobbyView::ConfirmDiscard);
    // Discard changes -> back to Servers.
    tap_pad(ctrl, kPadDown, snap, host);
    tap_pad(ctrl, kPadA, snap, host);
    CHECK(ctrl.view() == LobbyView::Servers);
}

void test_pseudolocale_rendering() {
    StringCatalog ploc;
    CHECK(ploc.load_locale_file(source_path("strings/qps-ploc.strings.json"), false).ok);
    ploc.set_locale("qps-ploc");

    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);
    LobbyPanelsController ctrl;
    ctrl.configure(default_cfg());
    ctrl.set_strings(&ploc);
    ctrl.open_join(snap, host);
    verify_draw_list_invariants(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme(), {}, &ploc));
    ctrl.open_servers();
    verify_draw_list_invariants(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme(), {}, &ploc));
    ctrl.open_join_by_code(fhs.make());
    verify_draw_list_invariants(build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), default_theme(), {}, &ploc));
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--update") == 0) g_update_goldens = true;
    }
    test_goldens_and_states();
    test_join_filter_sort_fav_and_selection_stability();
    test_invite_fixture_parity_and_clipboard_timing();
    test_password_security_and_fingerprint_mismatch();
    test_gamepad_reachability_and_unresponsive_server();
    test_pseudolocale_rendering();
    return failures ? 1 : 0;
}
