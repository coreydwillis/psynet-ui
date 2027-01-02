#include "check.h"

#include "psynet_ui/accessibility.h"
#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/host_profile_panels.h"
#include "psynet_ui/hosting_options.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/lobby_panels.h"
#include "psynet_ui/pad_input.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"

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

bool is_valid_utf8_text(std::string_view text) {
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const Utf8Step step = decode_utf8_next(text, pos);
        if (!step.valid || step.next <= pos) return false;
        pos = step.next;
    }
    return true;
}

struct FakeHostServices {
    std::map<std::string, std::string> settings;
    std::string clipboard;

    static bool copy_cb(const char* text, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
        self->clipboard = text ? text : "";
        return true;
    }

    static bool read_cb(char* out_buf, std::size_t out_cap, std::size_t* out_len, void* ud) {
        auto* self = static_cast<FakeHostServices*>(ud);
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

HostProfileConfig make_demo_config(const char* platform = "linux") {
    HostProfileConfig cfg;
    const HostingOptionsLoadResult loaded =
        load_hosting_options_file(source_path("examples/hosting/demo-game.hosting-options.json"));
    CHECK(loaded.ok);
    CHECK(loaded.diagnostics.empty());
    cfg.hosting_options = loaded.options;
    cfg.platform = platform;
    cfg.environment = "release";
    cfg.room_code_words = {"ORBIT", "CLOUD", "HARBOR", "SIGNAL"};
    cfg.blocked_names = {"badword", "admin_fake"};
    cfg.default_player_name = "Pilot";
    cfg.random_seed = 0x123456789ABCDEF0ull;
    cfg.game_strings = {
        {"hosting.group.match", "Match"},
        {"hosting.mode.coop.name", "Co-op"},
        {"hosting.mode.coop.help", "Play through missions together."},
        {"hosting.mode.time_trial.name", "Time Trial"},
        {"hosting.mode.time_trial.help", "Race the clock with friends."},
        {"hosting.world.station_hub", "Station Hub"},
        {"hosting.world.cloud_deck", "Cloud Deck"},
        {"hosting.rule.friendly_fire", "Friendly Fire"},
        {"hosting.rule.round_seconds", "Round Seconds"},
        {"hosting.rule.round_60", "60 seconds"},
        {"hosting.rule.round_180", "180 seconds"},
        {"hosting.rule.weather", "Weather"},
        {"hosting.rule.weather.clear", "Clear"},
        {"hosting.rule.weather.volumetric", "Volumetric"},
    };
    return cfg;
}

OverlayHostSnapshot make_sample_snapshot(FakeHostServices& fhs) {
    OverlayHostSnapshot snap;
    snap.services = fhs.make();
    snap.lobby.active_server = "relay.example.org:27779";
    snap.catalog.save_slots = {
        {"slot1", "Slot 1", "Chapter 2, 42% complete", false},
        {"slot2", "Slot 2", "Empty slot", true},
        {"slot3", "Slot 3", "Chapter 5, 88% complete", false},
    };
    snap.catalog.characters = {
        {"char_alpha", "Alpha Runner", "Scouts", true},
        {"char_bravo", "Bravo Engineer", "Support", false},
        {"char_charlie", "Charlie Scout", "Scouts", false},
        {"char_delta", "Delta Guard", "Vanguard", false},
    };
    return snap;
}

void tick_idle(HostProfilePanelsController& ctrl, const OverlayHostSnapshot& snap, FakeOverlayHost& host,
               float dt = 0.016f) {
    InputFrame idle;
    idle.dt_sec = dt;
    ctrl.handle_input(idle, snap, host);
}

HostProfileStepResult tap_key(HostProfilePanelsController& ctrl, PhysicalKey key, const OverlayHostSnapshot& snap,
                              FakeOverlayHost& host, float dt = 0.016f) {
    InputFrame down;
    down.keys.set(key, true);
    down.dt_sec = dt;
    HostProfileStepResult res = ctrl.handle_input(down, snap, host);
    InputFrame up;
    up.dt_sec = dt;
    ctrl.handle_input(up, snap, host);
    return res;
}

HostProfileStepResult type_text(HostProfilePanelsController& ctrl, const std::string& utf8,
                                const OverlayHostSnapshot& snap, FakeOverlayHost& host) {
    InputFrame f;
    f.utf8_text = utf8;
    f.text_from_os = true;
    f.dt_sec = 0.016f;
    return ctrl.handle_input(f, snap, host);
}

HostProfileStepResult tap_pad(HostProfilePanelsController& ctrl, std::uint32_t btn, const OverlayHostSnapshot& snap,
                              FakeOverlayHost& host, float dt = 0.016f) {
    InputFrame down;
    down.pad_buttons = btn;
    down.dt_sec = dt;
    HostProfileStepResult res = ctrl.handle_input(down, snap, host);
    InputFrame up;
    up.dt_sec = dt;
    ctrl.handle_input(up, snap, host);
    return res;
}

void select_row(HostProfilePanelsController& ctrl, const char* target_id, PhysicalKey dir_key,
                const OverlayHostSnapshot& snap, FakeOverlayHost& host) {
    for (int i = 0; i < 32 && ctrl.selected_row_id() != target_id; ++i) {
        tap_key(ctrl, dir_key, snap, host);
    }
    CHECK(ctrl.selected_row_id() == target_id);
}

bool frame_has_row(const OverlayFrameState& frame, const char* id) {
    for (const MenuRow& r : frame.quick_menu.rows) {
        if (r.id == id) return true;
    }
    return false;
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

void check_golden(const char* name, const HostProfilePanelsController& ctrl, const OverlayHostSnapshot& snap,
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

bool draw_list_contains(const DrawList& dl, const std::string& needle) {
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.text.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool draw_list_has_role(const DrawList& dl, const std::string& role) {
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.role == role) return true;
    }
    return false;
}

void test_validation_and_code_gen() {
    // Room code validation.
    CHECK(validate_host_room_code("").ok);
    CHECK(validate_host_room_code("   ").normalized.empty());

    RoomCodeValidation short_c = validate_host_room_code("AB");
    CHECK(!short_c.ok && short_c.error == RoomCodeError::TooShort);

    RoomCodeValidation long_c = validate_host_room_code(std::string(33u, 'A'));
    CHECK(!long_c.ok && long_c.error == RoomCodeError::TooLong);

    RoomCodeValidation bad_c = validate_host_room_code("AB CD");
    CHECK(!bad_c.ok && bad_c.error == RoomCodeError::InvalidChars);

    RoomCodeValidation dash_c = validate_host_room_code("-ABCD");
    CHECK(!dash_c.ok && dash_c.error == RoomCodeError::LeadingDash);

    RoomCodeValidation dig_c = validate_host_room_code("123456");
    CHECK(!dig_c.ok && dig_c.error == RoomCodeError::AllDigits);

    RoomCodeValidation res_c = validate_host_room_code("localhost");
    CHECK(!res_c.ok && res_c.error == RoomCodeError::Reserved);

    RoomCodeValidation blk_c = validate_host_room_code("bad_word1", {"badword"});
    CHECK(!blk_c.ok && blk_c.error == RoomCodeError::Blocked);

    RoomCodeValidation ok_c = validate_host_room_code("sky_123-a");
    CHECK(ok_c.ok && ok_c.normalized == "SKY_123-A");

    // Room code generation: custom words and neutral fallback, plus parse_invite round-trip.
    const std::string pub_custom = generate_random_room_code(true, {"ORBIT", "CLOUD"}, 42u);
    CHECK(pub_custom.rfind("ORBIT-", 0u) == 0u || pub_custom.rfind("CLOUD-", 0u) == 0u);
    CHECK(validate_host_room_code(pub_custom).ok);
    const InviteParseResult inv_pub = parse_invite(pub_custom, {"demo"});
    CHECK(inv_pub.ok && inv_pub.kind == InviteKind::RoomCode && inv_pub.room_code == pub_custom);

    const std::string unl_fallback = generate_random_room_code(false, {"1", "a", "bad word"}, 99u);
    const std::size_t dash = unl_fallback.find('-');
    CHECK(dash != std::string::npos);
    CHECK(unl_fallback.size() - dash - 1u == 8u);
    CHECK(validate_host_room_code(unl_fallback).ok);
    bool has_digit = false;
    for (std::size_t i = dash + 1u; i < unl_fallback.size(); ++i) {
        if (unl_fallback[i] >= '2' && unl_fallback[i] <= '9') has_digit = true;
    }
    CHECK(has_digit);
    const InviteParseResult inv_unl = parse_invite(unl_fallback, {"demo"});
    CHECK(inv_unl.ok && inv_unl.kind == InviteKind::RoomCode && inv_unl.room_code == unl_fallback);

    // Player name validation.
    CHECK(!validate_player_name("").ok);
    CHECK(validate_player_name("   ").error == PlayerNameError::Empty);
    CHECK(validate_player_name(std::string(33u, 'x')).error == PlayerNameError::TooLong);
    CHECK(validate_player_name("bad|name").error == PlayerNameError::InvalidChars);
    CHECK(validate_player_name(std::string("a\nb", 3u)).error == PlayerNameError::InvalidChars);
    CHECK(validate_player_name("AdminFake!", {"admin_fake"}).error == PlayerNameError::Blocked);

    // Multi-byte UTF-8: 16 2-byte chars = 32 bytes (ok); 17 = 34 bytes (too long).
    std::string utf8_32;
    for (int i = 0; i < 16; ++i) utf8_32.append("\xC3\xA9"); // e-acute
    CHECK(utf8_32.size() == 32u);
    CHECK(validate_player_name(utf8_32).ok);
    utf8_32.append("\xC3\xA9");
    CHECK(utf8_32.size() == 34u);
    CHECK(validate_player_name(utf8_32).error == PlayerNameError::TooLong);
}

void test_goldens_and_host_flows() {
    const Theme theme = default_theme();
    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);
    AccessibilityAnnouncer announcer;

    HostProfilePanelsController ctrl;
    ctrl.configure(make_demo_config("linux"));
    ctrl.set_announcer(&announcer);

    // 1. Host Quick golden.
    ctrl.open_host_quick(snap);
    tick_idle(ctrl, snap, host);
    check_golden("lobby_host_quick", ctrl, snap, theme);

    // Enter Host Advanced via All Settings row.
    select_row(ctrl, "host:adv", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostAdvanced);
    check_golden("lobby_host_advanced", ctrl, snap, theme);

    // LocalNetwork visibility hides room code row; switching back shows it again.
    select_row(ctrl, "host:vis", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.visibility() == HostVisibility::FriendsInviteOnly);
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.visibility() == HostVisibility::LocalNetwork);
    CHECK(!frame_has_row(ctrl.build_frame(snap, 1280, 720), "host:code"));
    tap_key(ctrl, PhysicalKey::ArrowLeft, snap, host);
    CHECK(ctrl.visibility() == HostVisibility::FriendsInviteOnly);
    tap_key(ctrl, PhysicalKey::ArrowLeft, snap, host);
    CHECK(ctrl.visibility() == HostVisibility::PublicOnline);
    CHECK(frame_has_row(ctrl.build_frame(snap, 1280, 720), "host:code"));

    // 3. Rules view: mode filter + platform filter + edit + reset to default.
    select_row(ctrl, "host:rules", PhysicalKey::ArrowUp, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostRules);
    // On coop mode, friendly_fire and weather_mode appear, round_seconds does not.
    const OverlayFrameState rules_frame_coop = ctrl.build_frame(snap, 1280, 720);
    CHECK(frame_has_row(rules_frame_coop, "rule:friendly_fire"));
    CHECK(!frame_has_row(rules_frame_coop, "rule:round_seconds"));
    CHECK(frame_has_row(rules_frame_coop, "rule:weather_mode"));
    // Toggle friendly_fire on and save golden showing active changed rule.
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.rule_values().at("friendly_fire").bool_val);
    check_golden("lobby_host_rules", ctrl, snap, theme);
    // Reset rule to default with Extra (KeyF).
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    CHECK(!ctrl.rule_values().at("friendly_fire").bool_val);

    // Platform filter check on weather_mode (linux allows volumetric; macos hides it).
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    CHECK(ctrl.selected_row_id() == "rule:weather_mode");
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.rule_values().at("weather_mode").string_val == "volumetric");
    tap_key(ctrl, PhysicalKey::Escape, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostAdvanced);

    // Switch to macos and verify weather_mode only offers "clear".
    {
        HostProfilePanelsController mac_ctrl;
        mac_ctrl.configure(make_demo_config("macos"));
        mac_ctrl.open_host_advanced(snap);
        tick_idle(mac_ctrl, snap, host);
        select_row(mac_ctrl, "host:rules", PhysicalKey::ArrowDown, snap, host);
        tap_key(mac_ctrl, PhysicalKey::Enter, snap, host);
        select_row(mac_ctrl, "rule:weather_mode", PhysicalKey::ArrowDown, snap, host);
        tap_key(mac_ctrl, PhysicalKey::ArrowRight, snap, host);
        CHECK(mac_ctrl.rule_values().at("weather_mode").string_val == "clear");
    }

    // Switch mode to time_trial and check round_seconds appears.
    select_row(ctrl, "host:mode", PhysicalKey::ArrowUp, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostModes);
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.mode_id() == "time_trial");
    CHECK(ctrl.view() == HostProfileView::HostAdvanced);
    select_row(ctrl, "host:rules", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.selected_row_id() == "rule:round_seconds");
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.rule_values().at("round_seconds").number_val == 60.0);
    tap_key(ctrl, PhysicalKey::Escape, snap, host);

    // 4. Save Slots view + two-step release-gated clear.
    select_row(ctrl, "host:slot", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostSaveSlots);
    CHECK(ctrl.selected_row_id() == "slot:slot1");
    // Arm clear with KeyF (Extra).
    {
        InputFrame hold;
        hold.keys.set(PhysicalKey::KeyF, true);
        hold.dt_sec = 0.016f;
        ctrl.handle_input(hold, snap, host);
        // Holding across another frame must NOT dispatch clear.
        ctrl.handle_input(hold, snap, host);
        CHECK(host.actions.empty());
        // Check golden while slot clear is armed.
        check_golden("lobby_host_save_slots", ctrl, snap, theme);
        // Release.
        InputFrame rel;
        rel.dt_sec = 0.016f;
        ctrl.handle_input(rel, snap, host);
    }
    // Second press dispatches ClearSaveSlot with confirmed=true.
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    CHECK(host.actions.size() == 1u);
    if (!host.actions.empty()) {
        CHECK(host.actions.back().kind == OverlayActionKind::ClearSaveSlot);
        CHECK(host.actions.back().target_id == "slot1");
        CHECK(host.actions.back().confirmed);
    }
    // Empty slot ignores clear.
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    CHECK(ctrl.selected_row_id() == "slot:slot2");
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    tap_key(ctrl, PhysicalKey::KeyF, snap, host);
    CHECK(host.actions.size() == 1u);
    tap_key(ctrl, PhysicalKey::Escape, snap, host);

    // 5. Room code TAKEN error golden + password masking / zero leak / 128B cap.
    select_row(ctrl, "host:code", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostRoomCodeInput);
    type_text(ctrl, "ORBIT-777", snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.room_code() == "ORBIT-777");
    CHECK(ctrl.view() == HostProfileView::HostAdvanced);

    // Enter password view, verify masking + 128-byte UTF-8 cap + golden.
    select_row(ctrl, "host:pw", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostPasswordInput);
    const std::string secret = "SuperSecretPw!";
    type_text(ctrl, secret, snap, host);
    const DrawList pw_dl = build_overlay_draw_list(ctrl.build_frame(snap, 1280, 720), theme);
    CHECK(!draw_list_contains(pw_dl, secret));
    check_golden("lobby_host_password", ctrl, snap, theme);

    // Verify ConfirmDiscard when pressing Esc on dirty password input.
    tap_key(ctrl, PhysicalKey::Escape, snap, host);
    CHECK(ctrl.view() == HostProfileView::ConfirmDiscard);
    check_golden("lobby_host_confirm_discard", ctrl, snap, theme);
    // Keep editing (first choice).
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostPasswordInput);
    // Commit password with Enter.
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::HostAdvanced);
    CHECK(ctrl.has_host_password());

    // Start room -> simulate TAKEN error -> verify golden, active-mode rules filtering, and zero password leak.
    select_row(ctrl, "host:start", PhysicalKey::ArrowDown, snap, host);
    host.next_state = ActionResultState::Failed;
    host.next_error_code = "TAKEN";
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(!host.actions.empty());
    if (!host.actions.empty()) {
        CHECK(host.actions.back().kind == OverlayActionKind::HostRoom);
        CHECK(host.actions.back().value == secret);
        CHECK(host.actions.back().target_id == "ORBIT-777");
    }
    CHECK(ctrl.last_host_request().has_password);
    CHECK(ctrl.last_host_request().rules.count("round_seconds") == 1u);
    CHECK(ctrl.last_host_request().rules.count("weather_mode") == 1u);
    CHECK(ctrl.last_host_request().rules.count("friendly_fire") == 0u);
    check_golden("lobby_host_room_code_taken", ctrl, snap, theme);

    for (const auto& kv : fhs.settings) {
        CHECK(kv.second.find(secret) == std::string::npos);
        CHECK(kv.first.find("password") == std::string::npos);
    }
    for (const AccessibilityAnnouncement& ann : announcer.peek()) {
        CHECK(ann.text.find(secret) == std::string::npos);
    }

    // Verify HostRoom failure message fallback redacts the host password.
    {
        ActionStatus fail_msg;
        fail_msg.request_id = host.actions.empty() ? 0u : host.actions.back().request_id;
        fail_msg.state = ActionResultState::Failed;
        fail_msg.message = "Rejected password SuperSecretPw!";
        OverlayHostSnapshot fail_snap = snap;
        fail_snap.action_updates = {fail_msg};
        ctrl.sync_state(fail_snap);
        CHECK(!ctrl.notice_text().empty());
        CHECK(ctrl.notice_text().find(secret) == std::string::npos);
    }

    // Check 128-byte UTF-8 password cap (2-byte chars).
    select_row(ctrl, "host:pw", PhysicalKey::ArrowUp, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    for (int i = 0; i < 16; ++i) tap_key(ctrl, PhysicalKey::Backspace, snap, host);
    std::string long_pw;
    for (int i = 0; i < 80; ++i) long_pw.append("\xC3\xA9"); // 160 bytes
    type_text(ctrl, long_pw, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    select_row(ctrl, "host:start", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(!host.actions.empty());
    if (!host.actions.empty()) {
        CHECK(host.actions.back().kind == OverlayActionKind::HostRoom);
        CHECK(host.actions.back().value.size() == 128u);
        CHECK(is_valid_utf8_text(host.actions.back().value));
    }

    // Profile goldens & flows.
    ctrl.open_profile(snap);
    tick_idle(ctrl, snap, host);
    check_golden("lobby_profile", ctrl, snap, theme);

    // Invalid name error golden.
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::ProfileNameInput);
    type_text(ctrl, "|bad", snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::ProfileNameInput);
    check_golden("lobby_profile_name_error", ctrl, snap, theme);

    // Discard dirty profile name via ConfirmDiscard -> Discard.
    tap_key(ctrl, PhysicalKey::Escape, snap, host);
    CHECK(ctrl.view() == HostProfileView::ConfirmDiscard);
    tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.view() == HostProfileView::Profile);
    CHECK(ctrl.player_name() == "Pilot");

    // Immediate SaveProfile BLOCKED_NAME failure does not overwrite or persist player_name_.
    {
        fhs.settings[kSettingProfileName] = "Pilot";
        tap_key(ctrl, PhysicalKey::Enter, snap, host);
        CHECK(ctrl.view() == HostProfileView::ProfileNameInput);
        for (int i = 0; i < 8; ++i) tap_key(ctrl, PhysicalKey::Backspace, snap, host);
        type_text(ctrl, "BlockedUser", snap, host);
        host.next_state = ActionResultState::Failed;
        host.next_error_code = "BLOCKED_NAME";
        tap_key(ctrl, PhysicalKey::Enter, snap, host);
        CHECK(ctrl.view() == HostProfileView::ProfileNameInput);
        CHECK(ctrl.player_name() == "Pilot");
        CHECK(fhs.settings[kSettingProfileName] == "Pilot");
        CHECK(!ctrl.notice_text().empty());
        // Discard dirty edit back to Profile.
        tap_key(ctrl, PhysicalKey::Escape, snap, host);
        CHECK(ctrl.view() == HostProfileView::ConfirmDiscard);
        tap_key(ctrl, PhysicalKey::ArrowDown, snap, host);
        tap_key(ctrl, PhysicalKey::Enter, snap, host);
        CHECK(ctrl.view() == HostProfileView::Profile);
    }

    // Dock-left Character picker golden + behaviors.
    ctrl.open_characters(snap);
    tick_idle(ctrl, snap, host);
    const OverlayFrameState ch_frame = ctrl.build_frame(snap, 1280, 720);
    CHECK(ch_frame.quick_menu.dock_left);
    const DrawList ch_dl = build_overlay_draw_list(ch_frame, theme);
    CHECK(!draw_list_has_role(ch_dl, "quick_menu_scrim"));
    for (const DrawCommand& cmd : ch_dl.commands) {
        if (cmd.kind == DrawCommandKind::FillRect && cmd.role == "quick_menu") {
            CHECK(cmd.rect.x <= 80.0f);
            CHECK(cmd.rect.w <= 1280.0f * 0.44f);
        }
    }
    // Dwell preview settle check (<0.25s not ready, >=0.25s ready).
    CHECK(!ctrl.preview_ready());
    tick_idle(ctrl, snap, host, 0.20f);
    CHECK(!ctrl.preview_ready());
    tick_idle(ctrl, snap, host, 0.10f);
    CHECK(ctrl.preview_ready());
    CHECK(ctrl.preview_character_id() == "char_alpha");
    check_golden("lobby_characters_dock_left", ctrl, snap, theme);

    // Left/Right jumps groups; live search filters; first Esc clears, second Esc closes.
    const std::string before_jump = ctrl.selected_row_id();
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    CHECK(ctrl.selected_row_id() != before_jump);
    type_text(ctrl, "delta", snap, host);
    CHECK(ctrl.character_search() == "delta");
    CHECK(ctrl.selected_row_id() == "char:char_delta");
    tap_key(ctrl, PhysicalKey::Escape, snap, host);
    CHECK(ctrl.character_search().empty());
    CHECK(ctrl.view() == HostProfileView::Characters);

    // Pick character -> updates recent_characters and dispatches PickCharacter.
    type_text(ctrl, "delta", snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.character_id() == "char_delta");
    CHECK(!ctrl.recent_characters().empty() && ctrl.recent_characters().front() == "char_delta");
    CHECK(!host.actions.empty());
    if (!host.actions.empty()) {
        CHECK(host.actions.back().kind == OverlayActionKind::PickCharacter);
        CHECK(host.actions.back().target_id == "char_delta");
    }
    CHECK(!ctrl.open());
}

void test_gamepad_and_persistence_and_qps_ploc() {
    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    // Persistence round-trip (non-secret keys only; secret rule key dropped).
    {
        HostProfilePanelsController a;
        a.configure(make_demo_config("linux"));
        fhs.settings[kSettingHostMode] = "time_trial";
        fhs.settings[kSettingHostWorld] = "cloud_deck";
        fhs.settings[kSettingHostVisibility] = "unlisted";
        fhs.settings[kSettingHostRoomName] = "Weekend Crew";
        fhs.settings[kSettingHostRoomCode] = "ORBIT-AB23CD45";
        fhs.settings[kSettingHostSaveSlot] = "slot3";
        fhs.settings[kSettingHostRules] = "friendly_fire\tb:1\napi_secret\ts:shh\nround_seconds\tn:120";
        fhs.settings[kSettingProfileName] = "Commander";
        fhs.settings[kSettingProfileCharacter] = "char_bravo";
        fhs.settings[kSettingProfileRecentChars] = "char_bravo\nchar_delta";
        a.load_from_host(fhs.make());
        CHECK(a.mode_id() == "time_trial");
        CHECK(a.world_id() == "cloud_deck");
        CHECK(a.visibility() == HostVisibility::FriendsInviteOnly);
        CHECK(a.room_name() == "Weekend Crew");
        CHECK(a.room_code() == "ORBIT-AB23CD45");
        CHECK(a.save_slot_id() == "slot3");
        CHECK(a.rule_values().count("api_secret") == 0u);
        CHECK(a.rule_values().at("round_seconds").number_val == 120.0);
        CHECK(a.player_name() == "Commander");
        CHECK(a.character_id() == "char_bravo");
        CHECK(a.recent_characters().size() == 2u);
        CHECK(a.save_to_host(fhs.make()));
        CHECK(fhs.settings[kSettingHostRules].find("api_secret") == std::string::npos);
        CHECK(fhs.settings[kSettingHostRules].find("shh") == std::string::npos);
    }

    // Pure gamepad check in Characters: X toggles on-screen keyboard, B closes kb, second B closes view.
    {
        HostProfilePanelsController gp;
        gp.configure(make_demo_config("linux"));
        gp.open_characters(snap);
        tick_idle(gp, snap, host);
        tap_pad(gp, kPadX, snap, host);
        const OverlayFrameState kb_frame = gp.build_frame(snap, 1280, 720);
        bool has_kb = false;
        for (const MenuRow& r : kb_frame.quick_menu.rows) {
            if (r.id.rfind("kb:", 0u) == 0u) has_kb = true;
        }
        CHECK(has_kb);
        tap_pad(gp, kPadB, snap, host);
        tap_pad(gp, kPadB, snap, host);
        CHECK(!gp.open());
    }

    // Profile server row dispatches lobby.open_servers.
    {
        HostProfilePanelsController p;
        p.configure(make_demo_config("linux"));
        p.open_profile(snap);
        tick_idle(p, snap, host);
        tap_pad(p, kPadDown, snap, host);
        tap_pad(p, kPadDown, snap, host);
        CHECK(p.selected_row_id() == "prof:server");
        const HostProfileStepResult r = tap_pad(p, kPadA, snap, host);
        CHECK(r.open_servers_requested);
        CHECK(!host.actions.empty());
        if (!host.actions.empty()) {
            CHECK(host.actions.back().action_id == "lobby.open_servers");
        }
    }

    // Pseudolocale (qps-ploc) rendering invariants across key views.
    {
        StringCatalog ploc;
        CHECK(ploc.load_locale_file(source_path("strings/qps-ploc.strings.json"), false).ok);
        ploc.set_locale("qps-ploc");
        HostProfilePanelsController c;
        c.configure(make_demo_config("linux"));
        c.set_strings(&ploc);
        const Theme theme = default_theme();
        c.open_host_quick(snap);
        verify_draw_list_invariants(build_overlay_draw_list(c.build_frame(snap, 1280, 720), theme, {}, &ploc));
        c.open_host_advanced(snap);
        verify_draw_list_invariants(build_overlay_draw_list(c.build_frame(snap, 1280, 720), theme, {}, &ploc));
        c.open_profile(snap);
        verify_draw_list_invariants(build_overlay_draw_list(c.build_frame(snap, 1280, 720), theme, {}, &ploc));
        c.open_characters(snap);
        verify_draw_list_invariants(build_overlay_draw_list(c.build_frame(snap, 1280, 720), theme, {}, &ploc));
    }
}

static void test_mode_defaults_switch() {
    const std::string json = R"({
        "schemaVersion": 1,
        "modes": [
            {
                "id": "coop",
                "nameKey": "m.coop",
                "picksWorld": true,
                "worldVisibleWhen": {"rule": "start_mode", "equals": "custom"}
            },
            {
                "id": "arena",
                "nameKey": "m.arena",
                "picksWorld": true,
                "worldVisibleWhen": {"rule": "start_mode", "equals": "custom"}
            }
        ],
        "worlds": [{"id": "w1", "nameKey": "w.one"}],
        "rules": [
            {
                "key": "start_mode",
                "labelKey": "r.start",
                "type": "choice",
                "default": "lobby",
                "choices": [
                    {"value": "lobby", "labelKey": "c.lobby"},
                    {"value": "custom", "labelKey": "c.custom"}
                ],
                "modeDefaults": {"arena": "custom", "*": "lobby"}
            },
            {
                "key": "score_limit",
                "labelKey": "r.score",
                "type": "number",
                "default": 10,
                "min": 5,
                "max": 50,
                "step": 5,
                "whole": true,
                "modeDefaults": {"arena": 25}
            }
        ]
    })";
    const HostingOptionsLoadResult loaded = parse_hosting_options_json(json);
    CHECK(loaded.ok);

    HostProfileConfig cfg = make_demo_config("linux");
    cfg.hosting_options = loaded.options;
    FakeHostServices fhs;
    FakeOverlayHost host;
    OverlayHostSnapshot snap = make_sample_snapshot(fhs);

    HostProfilePanelsController ctrl;
    ctrl.configure(cfg);
    ctrl.open_host_quick(snap);
    // Initial mode is coop: start_mode="lobby", world hidden, score_limit=10.
    select_row(ctrl, "host:start", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.last_host_request().mode_id == "coop");
    CHECK(ctrl.last_host_request().world_id.empty());
    CHECK(ctrl.last_host_request().rules.at("start_mode") == HostingValue::make_string("lobby"));
    CHECK(ctrl.last_host_request().rules.at("score_limit") == HostingValue::make_number(10.0));

    // Edit score_limit in coop (10 -> 15) so it is user-modified.
    ctrl.open_host_advanced(snap);
    select_row(ctrl, "host:rules", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    select_row(ctrl, "rule:score_limit", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    tap_key(ctrl, PhysicalKey::Escape, snap, host);

    // Switch mode from coop -> arena via host:mode.
    select_row(ctrl, "host:mode", PhysicalKey::ArrowUp, snap, host);
    tap_key(ctrl, PhysicalKey::ArrowRight, snap, host);
    select_row(ctrl, "host:start", PhysicalKey::ArrowDown, snap, host);
    tap_key(ctrl, PhysicalKey::Enter, snap, host);
    CHECK(ctrl.last_host_request().mode_id == "arena");
    // Untouched start_mode adopts arena's modeDefault ("custom"), making world visible.
    CHECK(ctrl.last_host_request().rules.at("start_mode") == HostingValue::make_string("custom"));
    CHECK(!ctrl.last_host_request().world_id.empty());
    // User-edited score_limit stays at 15.
    CHECK(ctrl.last_host_request().rules.at("score_limit") == HostingValue::make_number(15.0));
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--update") == 0) {
            g_update_goldens = true;
        }
    }
    test_validation_and_code_gen();
    test_goldens_and_host_flows();
    test_gamepad_and_persistence_and_qps_ploc();
    test_mode_defaults_switch();
    return failures ? 1 : 0;
}
