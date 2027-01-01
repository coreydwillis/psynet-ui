#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/hosting_options.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/quick_menu.h"
#include "psynet_ui/rules_viewer.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/untrusted.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);                                       \
            ++g_failures;                                                                                              \
        }                                                                                                              \
    } while (false)

struct RecordingHost final : psynet_ui::IOverlayHost {
    std::vector<psynet_ui::OverlayAction> received;
    psynet_ui::ActionResultState next_state = psynet_ui::ActionResultState::Succeeded;
    std::string next_message;
    std::string next_error_code;

    psynet_ui::ActionStatus dispatch(const psynet_ui::OverlayAction& action) override {
        received.push_back(action);
        psynet_ui::ActionStatus st;
        st.request_id = action.request_id;
        st.action_id = action.action_id;
        st.state = next_state;
        st.message = next_message;
        st.error_code = next_error_code;
        return st;
    }
};

bool dummy_copy(const char*, void*) { return true; }

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

psynet_ui::PlayerEntry make_player(const std::string& id, const std::string& name, int ping_ms, bool is_host,
                                   bool is_local, bool alive = true, bool ready = true) {
    psynet_ui::PlayerEntry p;
    p.id = id;
    p.name = name;
    p.ping_ms = ping_ms;
    p.is_host = is_host;
    p.is_local = is_local;
    p.alive = alive;
    p.ready = ready;
    return p;
}

psynet_ui::MenuRow make_row(const std::string& id, const std::string& label, const std::string& action_id,
                            const std::string& group = "", bool host_only = false, bool risky = false,
                            bool needs_confirm = false, const std::string& desc = "") {
    psynet_ui::MenuRow r;
    r.id = id;
    r.label = label;
    r.action_id = action_id;
    r.group = group;
    r.host_only = host_only;
    r.risky = risky;
    r.needs_confirm = needs_confirm;
    r.description = desc;
    return r;
}

psynet_ui::InputFrame key_frame(psynet_ui::PhysicalKey key, bool down, float dt = 0.05f) {
    psynet_ui::InputFrame f;
    f.dt_sec = dt;
    if (key != psynet_ui::PhysicalKey::None) {
        f.keys.set(key, down);
    }
    return f;
}

psynet_ui::ProcessedInput action_input(psynet_ui::UiAction act) {
    psynet_ui::ProcessedInput p;
    p.triggered[static_cast<std::size_t>(act)] = true;
    return p;
}

psynet_ui::Rect find_first_role_rect(const psynet_ui::DrawList& dl, const std::string& role) {
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.role == role && cmd.kind == psynet_ui::DrawCommandKind::FillRect) {
            return cmd.rect;
        }
    }
    return psynet_ui::Rect{};
}

bool draw_list_contains(const psynet_ui::DrawList& dl, const std::string& needle) {
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.text.find(needle) != std::string::npos) return true;
    }
    return false;
}

bool draw_list_has_role(const psynet_ui::DrawList& dl, const std::string& role) {
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.role == role) return true;
    }
    return false;
}

bool rect_equal(const psynet_ui::Rect& a, const psynet_ui::Rect& b) {
    return std::fabs(a.x - b.x) < 0.01f && std::fabs(a.y - b.y) < 0.01f && std::fabs(a.w - b.w) < 0.01f &&
           std::fabs(a.h - b.h) < 0.01f;
}

bool draw_list_inside_layout(const psynet_ui::DrawList& dl) {
    constexpr float kEps = 1.5f;
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.kind == psynet_ui::DrawCommandKind::FillRect || cmd.kind == psynet_ui::DrawCommandKind::OutlineRect) {
            if (cmd.rect.x < -kEps || cmd.rect.y < -kEps || cmd.rect.right() > dl.layout_w + kEps ||
                cmd.rect.bottom() > dl.layout_h + kEps) {
                return false;
            }
        }
    }
    return true;
}

void add_demo_hosting_strings(psynet_ui::StringCatalog& tr) {
    tr.set_string("en", "hosting.group.match", "Match rules");
    tr.set_string("en", "hosting.mode.coop.name", "Co-op adventure");
    tr.set_string("en", "hosting.mode.coop.help", "Team up to reach the summit together.");
    tr.set_string("en", "hosting.mode.time_trial.name", "Time trial");
    tr.set_string("en", "hosting.mode.time_trial.help", "Finish the course before the clock hits zero.");
    tr.set_string("en", "hosting.world.station_hub", "Station hub");
    tr.set_string("en", "hosting.world.cloud_deck", "Cloud deck");
    tr.set_string("en", "hosting.rule.friendly_fire", "Friendly fire");
    tr.set_string("en", "hosting.rule.round_seconds", "Round length (seconds)");
    tr.set_string("en", "hosting.rule.round_60", "1 minute");
    tr.set_string("en", "hosting.rule.round_180", "3 minutes");
    tr.set_string("en", "hosting.rule.weather", "Weather style");
    tr.set_string("en", "hosting.rule.weather.clear", "Clear skies");
    tr.set_string("en", "hosting.rule.weather.volumetric", "Volumetric mist");
}

void test_two_games_shared_code_and_steady_size() {
    psynet_ui::HostingOptionsLoadResult loaded =
        psynet_ui::load_hosting_options_file(source_path("examples/hosting/demo-game.hosting-options.json"));
    CHECK(loaded.ok);

    psynet_ui::StringCatalog tr;
    add_demo_hosting_strings(tr);

    psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::TextMeasurer measurer;

    // Game A: co-op adventure with optional Emotes, Portals, Radio rows and a host_only row mixed into a shared tab.
    psynet_ui::OverlayHostSnapshot snap_a;
    snap_a.session.connection = psynet_ui::ConnectionState::Connected;
    snap_a.session.is_host = true;
    snap_a.session.room_code = "STAR42";
    snap_a.session.max_players = 4;
    snap_a.session.players = {
        make_player("p1", "Alex", 20, true, true),
        make_player("p2", "Maya", 45, false, false),
    };
    snap_a.services.copy_text = dummy_copy;

    psynet_ui::MenuTab tab_play;
    tab_play.id = "play";
    tab_play.label = "Play";
    tab_play.rows = {
        make_row("respawn", "Return to checkpoint", "game.respawn", "Actions"),
        make_row("portal", "Warp to hub portal", "game.portal", "Actions"),
        make_row("reset_map", "Reset stage for all", "game.reset_stage", "Host", true, true, true,
                 "Resets progress in this stage for everyone."),
    };
    psynet_ui::MenuTab tab_fun;
    tab_fun.id = "fun";
    tab_fun.label = "Fun";
    tab_fun.rows = {
        make_row("emotes", "Emote wheel", "game.emotes", "Extras"),
        make_row("radio", "Station radio", "game.radio", "Extras"),
    };
    psynet_ui::MenuTab tab_empty;
    tab_empty.id = "empty_tab";
    tab_empty.label = "Empty";
    snap_a.tabs = {tab_play, tab_fun, tab_empty};

    psynet_ui::RulesSnapshot rules_a;
    rules_a.hosting_options = &loaded.options;
    rules_a.active_mode_id = "coop";

    psynet_ui::QuickMenuController qm_a;
    qm_a.set_strings(&tr);
    const std::vector<psynet_ui::MenuTab> tabs_a = qm_a.resolve_tabs(snap_a, &rules_a);

    // Empty tab must be hidden; host_only row must be separated into the host tab.
    bool saw_empty = false;
    bool saw_play_host_row = false;
    bool saw_host_tab_reset = false;
    bool saw_room = false, saw_invite = false, saw_settings = false, saw_host = false;
    for (const psynet_ui::MenuTab& t : tabs_a) {
        if (t.id == "empty_tab") saw_empty = true;
        if (t.id == "room") saw_room = true;
        if (t.id == "invite") saw_invite = true;
        if (t.id == "settings") saw_settings = true;
        if (t.id == "host") {
            saw_host = true;
            for (const psynet_ui::MenuRow& r : t.rows) {
                if (r.id == "reset_map") saw_host_tab_reset = true;
            }
        }
        if (t.id == "play") {
            for (const psynet_ui::MenuRow& r : t.rows) {
                if (r.id == "reset_map") saw_play_host_row = true;
            }
        }
    }
    CHECK(!saw_empty);
    CHECK(!saw_play_host_row);
    CHECK(saw_host_tab_reset);
    CHECK(saw_room && saw_invite && saw_settings && saw_host);

    // Verify steady panel rect across every visible tab of Game A.
    RecordingHost host_a;
    qm_a.set_open(true);
    qm_a.sync_state(snap_a, &rules_a);
    const psynet_ui::OverlayFrameState f0 = qm_a.build_frame(snap_a, &rules_a, 1280, 720, 100, 1.0f);
    const psynet_ui::Rect base_rect =
        find_first_role_rect(psynet_ui::build_overlay_draw_list(f0, theme, measurer, &tr), "quick_menu");
    CHECK(!base_rect.empty());
    for (std::size_t i = 1u; i < tabs_a.size(); ++i) {
        qm_a.handle_processed_input(action_input(psynet_ui::UiAction::Right), false, 0.05f, snap_a, host_a, &rules_a);
        const psynet_ui::OverlayFrameState fi = qm_a.build_frame(snap_a, &rules_a, 1280, 720, 100, 1.0f);
        const psynet_ui::Rect ri =
            find_first_role_rect(psynet_ui::build_overlay_draw_list(fi, theme, measurer, &tr), "quick_menu");
        CHECK(rect_equal(base_rect, ri));
    }

    // Game B: completely different arena racer tabs, no emotes/portals/radio, guest (not host).
    psynet_ui::HostingOptions racer_opts;
    psynet_ui::HostingGroup rg;
    rg.id = "race";
    rg.title_key = "racer.group.race";
    racer_opts.groups.push_back(rg);
    psynet_ui::HostingMode rm;
    rm.id = "circuit";
    rm.name_key = "racer.mode.circuit";
    rm.help_key = "racer.mode.circuit.help";
    racer_opts.modes.push_back(rm);
    tr.set_string("en", "racer.group.race", "Race setup");
    tr.set_string("en", "racer.mode.circuit", "Grand circuit");
    tr.set_string("en", "racer.mode.circuit.help", "Complete three laps ahead of the pack.");

    psynet_ui::OverlayHostSnapshot snap_b;
    snap_b.session.connection = psynet_ui::ConnectionState::Connected;
    snap_b.session.is_host = false;
    snap_b.session.players = {make_player("r1", "Kai", 30, true, false), make_player("r2", "Nia", 18, false, true)};
    snap_b.services.copy_text = dummy_copy;

    psynet_ui::MenuTab tab_track;
    tab_track.id = "track";
    tab_track.label = "Track";
    tab_track.rows = {make_row("ghost", "Toggle pace ghost", "racer.ghost", "Course")};
    psynet_ui::MenuTab tab_garage;
    tab_garage.id = "garage";
    tab_garage.label = "Garage";
    tab_garage.rows = {make_row("tires", "Tire compound", "racer.tires", "Car")};
    snap_b.tabs = {tab_track, tab_garage};

    psynet_ui::RulesSnapshot rules_b;
    rules_b.hosting_options = &racer_opts;
    rules_b.active_mode_id = "circuit";

    psynet_ui::QuickMenuController qm_b;
    qm_b.set_strings(&tr);
    const std::vector<psynet_ui::MenuTab> tabs_b = qm_b.resolve_tabs(snap_b, &rules_b);
    bool b_has_host = false, b_has_track = false, b_has_garage = false, b_has_room = false;
    for (const psynet_ui::MenuTab& t : tabs_b) {
        if (t.id == "host") b_has_host = true;
        if (t.id == "track") b_has_track = true;
        if (t.id == "garage") b_has_garage = true;
        if (t.id == "room") b_has_room = true;
    }
    CHECK(!b_has_host);
    CHECK(b_has_track && b_has_garage && b_has_room);
}

void test_live_mutations_host_player_round() {
    psynet_ui::StringCatalog tr;
    RecordingHost host;

    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Connected;
    snap.session.is_host = true;
    snap.session.players = {
        make_player("p1", "Alex", 15, true, true),
        make_player("p2", "Bea", 35, false, false),
        make_player("p3", "Cam", 62, false, false),
    };
    snap.services.copy_text = dummy_copy;

    psynet_ui::MenuTab match;
    match.id = "match";
    match.label = "Match";
    match.rows = {
        make_row("round_restart", "Restart round", "game.restart", "Round", false, true, true),
        make_row("camera_mode", "Camera view", "game.camera", "Play"),
    };
    psynet_ui::MenuTab host_tab;
    host_tab.id = "host";
    host_tab.label = "Host";
    host_tab.host_only = true;
    host_tab.rows = {
        make_row("force_end", "End match now", "game.end_match", "Host", true, true, true),
    };
    snap.tabs = {match, host_tab};

    psynet_ui::QuickMenuController qm;
    qm.set_strings(&tr);
    qm.set_open(true);
    qm.sync_state(snap, nullptr);
    CHECK(qm.selected_tab_id() == "match");
    CHECK(qm.selected_row_id() == "round_restart");

    // 1. Move down to camera_mode, then round ends and removes round_restart above it.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host);
    CHECK(qm.selected_row_id() == "camera_mode");
    snap.tabs[0].rows.erase(snap.tabs[0].rows.begin()); // remove round_restart
    qm.sync_state(snap, nullptr);
    CHECK(qm.selected_row_id() == "camera_mode");

    // Now remove the selected row itself; selection clears (-1) and Pick dispatches nothing.
    snap.tabs[0].rows.clear();
    snap.tabs[0].rows.push_back(make_row("fallback", "Safe row", "game.safe", "Play"));
    qm.sync_state(snap, nullptr);
    CHECK(qm.selected_row_id().empty());
    CHECK(qm.notice_text() == tr.get(psynet_ui::str_id::kQmenuNoticeRowGone));
    const auto f_gone = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(f_gone.quick_menu.selected_index == -1);
    const auto pick_none = qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(!pick_none.action_dispatched);
    CHECK(host.received.empty());

    // 2. Switch to Host tab, arm confirm on End match now, then lose host status.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Right), false, 0.05f, snap, host);
    CHECK(qm.selected_tab_id() == "host");
    CHECK(qm.selected_row_id() == "force_end");
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(qm.confirm_armed());
    // Release button, then flip host -> false before pressing again.
    qm.handle_processed_input({}, false, 0.05f, snap, host);
    snap.session.is_host = false;
    qm.sync_state(snap, nullptr);
    CHECK(!qm.confirm_armed());
    CHECK(qm.selected_tab_id() != "host");
    CHECK(qm.selected_row_id().empty());
    CHECK(qm.notice_text() == tr.get(psynet_ui::str_id::kQmenuNoticeHostChanged));
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(host.received.empty());

    // 3. Player leaves while viewing Players and while viewing PlayerActions with armed kick.
    snap.session.is_host = true;
    qm.open_players();
    qm.sync_state(snap, nullptr);
    CHECK(qm.selected_player_id() == "p1");
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host);
    CHECK(qm.selected_player_id() == "p3");
    // Player p2 leaves -> selection stays pinned to p3.
    snap.session.players.erase(snap.session.players.begin() + 1);
    qm.sync_state(snap, nullptr);
    CHECK(qm.selected_player_id() == "p3");

    // Open PlayerActions for p3, arm Kick confirm, then p3 leaves.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(qm.view() == psynet_ui::QuickMenuView::PlayerActions);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host); // kick
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(qm.confirm_armed());
    qm.handle_processed_input({}, false, 0.05f, snap, host);
    snap.session.players.pop_back(); // p3 leaves
    qm.sync_state(snap, nullptr);
    CHECK(qm.view() == psynet_ui::QuickMenuView::Players);
    CHECK(!qm.confirm_armed());
    CHECK(qm.selected_player_id().empty());
    CHECK(qm.notice_text() == tr.get(psynet_ui::str_id::kQmenuNoticePlayerLeft));
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(host.received.empty());
}

void test_non_holdable_confirm_and_consequences() {
    psynet_ui::StringCatalog tr;
    RecordingHost host;
    psynet_ui::InputBindings bindings = psynet_ui::InputBindings::default_bindings();

    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Connected;
    snap.session.is_host = true;
    snap.session.host_migration_enabled = false;
    snap.session.players = {make_player("p1", "Host", 10, true, true), make_player("p2", "Guest", 20, false, false)};
    snap.services.copy_text = dummy_copy;

    psynet_ui::QuickMenuController qm;
    qm.set_strings(&tr);
    psynet_ui::InputFrame f_open_combo = key_frame(psynet_ui::PhysicalKey::F2, true);
    f_open_combo.keys.set(psynet_ui::PhysicalKey::Enter, true);
    auto r_open = qm.handle_input(f_open_combo, snap, host, nullptr, bindings);
    CHECK(qm.open());
    CHECK(!r_open.action_dispatched);
    CHECK(host.received.empty());
    qm.handle_input(key_frame(psynet_ui::PhysicalKey::None, false), snap, host, nullptr, bindings);
    // Navigate to Leave session on Room tab (players, chat, leave).
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host, nullptr, bindings);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host, nullptr, bindings);
    CHECK(qm.selected_row_id() == "psynet.room.leave");

    // Hold Enter for 20 consecutive frames via raw InputFrame + InputProcessor.
    auto r1 = qm.handle_input(key_frame(psynet_ui::PhysicalKey::Enter, true), snap, host, nullptr, bindings);
    CHECK(r1.confirm_armed);
    CHECK(!r1.action_dispatched);
    const auto f_host_end = qm.build_frame(snap, nullptr, 1280, 720, 100, 0.0f, bindings);
    CHECK(f_host_end.quick_menu.subtitle.find("end the game for everyone") != std::string::npos);

    for (int i = 0; i < 20; ++i) {
        auto rh = qm.handle_input(key_frame(psynet_ui::PhysicalKey::Enter, true), snap, host, nullptr, bindings);
        CHECK(!rh.action_dispatched);
        CHECK(rh.confirm_armed);
    }
    // Even tapping a second binding (PadSouth) while Enter is held must not bypass release gating.
    psynet_ui::InputFrame combo = key_frame(psynet_ui::PhysicalKey::Enter, true);
    combo.keys.set(psynet_ui::PhysicalKey::PadSouth, true);
    auto rc = qm.handle_input(combo, snap, host, nullptr, bindings);
    CHECK(!rc.action_dispatched);

    // Direct handle_processed_input held-state test.
    auto r_direct =
        qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), true, 0.05f, snap, host, nullptr, bindings);
    CHECK(!r_direct.action_dispatched);

    // Release for 1 frame, then fresh press dispatches with confirmed == true.
    qm.handle_input(key_frame(psynet_ui::PhysicalKey::None, false), snap, host, nullptr, bindings);
    auto r_ok = qm.handle_input(key_frame(psynet_ui::PhysicalKey::Enter, true), snap, host, nullptr, bindings);
    CHECK(r_ok.action_dispatched);
    CHECK(host.received.size() == 1u);
    CHECK(host.received[0].kind == psynet_ui::OverlayActionKind::LeaveSession);
    CHECK(host.received[0].confirmed);

    // Check host-migration and guest leave consequence messages.
    qm.handle_input(key_frame(psynet_ui::PhysicalKey::None, false), snap, host, nullptr, bindings);
    snap.session.host_migration_enabled = true;
    qm.handle_input(key_frame(psynet_ui::PhysicalKey::Enter, true), snap, host, nullptr, bindings);
    const auto f_migrate = qm.build_frame(snap, nullptr, 1280, 720, 100, 0.0f, bindings);
    CHECK(f_migrate.quick_menu.subtitle.find("Another player will become host") != std::string::npos);

    // Back disarms confirm without closing menu.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Back), false, 0.05f, snap, host, nullptr, bindings);
    CHECK(!qm.confirm_armed());
    CHECK(qm.open());

    snap.session.is_host = false;
    qm.sync_state(snap, nullptr, bindings);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host, nullptr, bindings);
    const auto f_guest = qm.build_frame(snap, nullptr, 1280, 720, 100, 0.0f, bindings);
    CHECK(f_guest.quick_menu.subtitle.find("others keep playing") != std::string::npos);
}

void test_invite_copy_password_safety_and_player_actions() {
    psynet_ui::StringCatalog tr;
    RecordingHost host;
    const std::string canary_pw = "ULTRA_SECRET_CANARY_991";

    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Connected;
    snap.session.is_host = false;
    snap.session.has_password = false;
    snap.session.players = {
        make_player("p1", "Self", 12, false, true),
        make_player("p2", "Jordan", 42, true, false, true, true),
        make_player("p3", "Taylor", -1, false, false, false, false),
    };
    snap.services.copy_text = dummy_copy;

    psynet_ui::QuickMenuController qm;
    qm.set_strings(&tr);
    qm.set_open(true);
    qm.sync_state(snap, nullptr);

    // Without password: only one invite copy row.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Right), false, 0.05f, snap, host);
    CHECK(qm.selected_tab_id() == "invite");
    auto tabs_no_pw = qm.resolve_tabs(snap, nullptr);
    int inv_rows = 0;
    for (const auto& t : tabs_no_pw) {
        if (t.id == "invite") inv_rows = static_cast<int>(t.rows.size());
    }
    CHECK(inv_rows == 1);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(host.received.back().kind == psynet_ui::OverlayActionKind::CopyInvite);
    CHECK(qm.build_frame(snap, nullptr, 1280, 720).quick_menu.subtitle ==
          tr.get(psynet_ui::str_id::kQmenuInviteCopiedNoPw));

    // With password: both rows appear; even if a buggy host puts the password in status.message, UI must never show it.
    snap.session.has_password = true;
    host.next_message = "copied pw=" + canary_pw;
    qm.sync_state(snap, nullptr);
    auto tabs_pw = qm.resolve_tabs(snap, nullptr);
    inv_rows = 0;
    for (const auto& t : tabs_pw) {
        if (t.id == "invite") inv_rows = static_cast<int>(t.rows.size());
    }
    CHECK(inv_rows == 2);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host);
    CHECK(qm.selected_row_id() == "psynet.invite.copy_with_password");
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(host.received.back().kind == psynet_ui::OverlayActionKind::CopyInviteWithPassword);
    const auto frame_pw = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(frame_pw.quick_menu.subtitle == tr.get(psynet_ui::str_id::kQmenuInviteCopiedWithPw));
    const auto dl_pw = psynet_ui::build_overlay_draw_list(frame_pw, psynet_ui::default_theme(), {}, &tr);
    CHECK(!draw_list_contains(dl_pw, canary_pw));

    // Missing clipboard disables invite rows with localized reason.
    snap.services.copy_text = nullptr;
    auto tabs_noclip = qm.resolve_tabs(snap, nullptr);
    for (const auto& t : tabs_noclip) {
        if (t.id == "invite") {
            for (const auto& r : t.rows) {
                CHECK(r.disabled);
                CHECK(r.disabled_reason == tr.get(psynet_ui::str_id::kServiceMissingClipboard));
            }
        }
    }

    // Player list & player actions: non-host only sees Mute/Unmute; cannot target self.
    host.next_message.clear();
    qm.open_players();
    qm.sync_state(snap, nullptr);
    const auto pf = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(pf.quick_menu.rows.size() == 3u);
    CHECK(pf.quick_menu.rows[0].label.find("[You]") != std::string::npos);
    CHECK(pf.quick_menu.rows[1].label.find("[Host]") != std::string::npos);
    CHECK(pf.quick_menu.rows[1].value_text == "42 ms");
    CHECK(pf.quick_menu.rows[2].value_text == tr.get(psynet_ui::str_id::kQmenuPlayersPingUnknown));
    CHECK(pf.quick_menu.rows[2].description.find("[Down]") != std::string::npos);

    // Self cannot be targeted.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(qm.view() == psynet_ui::QuickMenuView::Players);
    CHECK(qm.notice_text() == tr.get(psynet_ui::str_id::kQmenuPlayerSelfActionDisabled));

    // Non-host on p2 sees only Mute, toggles to Unmute after succeeding.
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, snap, host);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(qm.view() == psynet_ui::QuickMenuView::PlayerActions);
    CHECK(qm.build_frame(snap, nullptr, 1280, 720).quick_menu.rows.size() == 1u);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, snap, host);
    CHECK(host.received.back().kind == psynet_ui::OverlayActionKind::MutePlayer);
    CHECK(qm.build_frame(snap, nullptr, 1280, 720).quick_menu.rows[0].id == "unmute");

    // Host sees Mute/Unmute plus Kick and Ban separated into Host controls.
    snap.session.is_host = true;
    qm.sync_state(snap, nullptr);
    const auto hf = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(hf.quick_menu.rows.size() == 3u);
    CHECK(hf.quick_menu.rows[1].id == "kick");
    CHECK(hf.quick_menu.rows[2].id == "ban");
    CHECK(hf.quick_menu.rows[1].group != hf.quick_menu.rows[0].group);
}

void test_rules_viewer_and_popup() {
    psynet_ui::HostingOptionsLoadResult loaded =
        psynet_ui::load_hosting_options_file(source_path("examples/hosting/demo-game.hosting-options.json"));
    CHECK(loaded.ok);

    psynet_ui::StringCatalog tr;
    add_demo_hosting_strings(tr);
    RecordingHost host;

    psynet_ui::RulesSnapshot rules;
    rules.hosting_options = &loaded.options;
    rules.active_mode_id = "coop";
    rules.platform = "linux";
    rules.connected = true;
    rules.popup_enabled = true;

    // 1. Default rules: 4 tabs, Changed explains nothing is changed, hosting-options names resolved.
    const auto rtabs0 = psynet_ui::build_rules_tabs(rules, tr);
    CHECK(rtabs0.size() == 4u);
    CHECK(rtabs0[0].id == "how_to_play");
    CHECK(rtabs0[1].id == "changed");
    CHECK(rtabs0[2].id == "this_mode");
    CHECK(rtabs0[3].id == "everyone");
    CHECK(rtabs0[1].rows.size() == 1u);
    CHECK(rtabs0[1].rows[0].label == tr.get(psynet_ui::str_id::kRulesChangedNone));
    CHECK(rtabs0[2].rows[0].label == "Friendly fire");
    CHECK(rtabs0[3].rows[0].label == "Weather style");

    // 2. Open Read the Rules inside QuickMenuController and apply live host edits while open.
    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Connected;
    snap.session.is_host = false;
    snap.hud.safe_zones = psynet_ui::SafeZones::standard_hud_example();

    psynet_ui::QuickMenuController qm;
    qm.set_strings(&tr);
    qm.open_rules_viewer();
    qm.sync_state(snap, &rules);
    qm.handle_processed_input(action_input(psynet_ui::UiAction::Right), false, 0.05f, snap, host, &rules);
    CHECK(qm.rules_tab_id() == "changed");

    rules.current_values["friendly_fire"] = psynet_ui::HostingValue::make_bool(true);
    rules.current_values["weather_mode"] = psynet_ui::HostingValue::make_string("volumetric");
    const auto rf = qm.build_frame(snap, &rules, 1280, 720);
    CHECK(rf.quick_menu.rows.size() == 2u);
    CHECK(rf.quick_menu.rows[0].label == "Friendly fire");
    CHECK(rf.quick_menu.rows[0].value_text == "On");
    CHECK(rf.quick_menu.rows[0].description.find("Normally Off.") != std::string::npos);
    CHECK(rf.quick_menu.rows[1].label == "Weather style");
    CHECK(rf.quick_menu.rows[1].value_text == "Volumetric mist");

    // 3. Rules Pop-Up: does not capture input, closes when menu opens, settles on mode switch, auto-hides after 15s,
    // respects relaxed mode & local disable, and responds to host_show_counter.
    psynet_ui::RulesPopupController popup;
    rules.current_values.clear();
    rules.relaxed_mode = true;
    popup.tick(rules, true, false, 0.1f, &tr);
    CHECK(!popup.visible()); // relaxed + unchanged stays quiet

    // Host force-show overrides relaxed mode and popup_enabled == false.
    rules.popup_enabled = false;
    rules.host_show_counter = 1;
    popup.tick(rules, true, false, 0.1f, &tr);
    CHECK(popup.visible());

    psynet_ui::OverlayFrameState pframe;
    pframe.screen_w = 1280;
    pframe.screen_h = 720;
    pframe.safe_zones = psynet_ui::SafeZones::standard_hud_example();
    pframe.rules_popup = popup.build_overlay_state(rules, &tr, "Press F2 for menu.");
    const psynet_ui::InputCaptureRequest cap = psynet_ui::compute_input_capture(pframe);
    CHECK(!cap.keyboard && !cap.mouse && !cap.controller && !cap.text_input);

    const auto pdl = psynet_ui::build_overlay_draw_list(pframe, psynet_ui::default_theme(), {}, &tr);
    CHECK(draw_list_has_role(pdl, "rules_popup"));
    CHECK(!draw_list_has_role(pdl, "quick_menu_scrim"));

    // Auto-hides after 15 seconds.
    popup.tick(rules, true, false, 14.5f, &tr);
    CHECK(popup.visible());
    popup.tick(rules, true, false, 0.6f, &tr);
    CHECK(!popup.visible());

    // Mode change with changed rules waits 1.5s settle delay.
    rules.popup_enabled = true;
    rules.relaxed_mode = false;
    rules.active_mode_id = "time_trial";
    rules.current_values["round_seconds"] = psynet_ui::HostingValue::make_number(60.0);
    popup.tick(rules, true, false, 0.1f, &tr);
    CHECK(!popup.visible());
    popup.tick(rules, true, false, 1.0f, &tr);
    CHECK(!popup.visible());
    popup.tick(rules, true, false, 0.6f, &tr);
    CHECK(popup.visible());

    // Opening a menu immediately closes the pop-up.
    popup.tick(rules, true, true, 0.1f, &tr);
    CHECK(!popup.visible());

    // Simultaneous mode change + host force-show displays immediately without waiting 1.5s.
    rules.active_mode_id = "coop";
    rules.host_show_counter = 2;
    popup.tick(rules, true, false, 0.05f, &tr);
    CHECK(popup.visible());

    // Local disable keeps pop-up off even on host force-show.
    popup.set_enabled(false);
    rules.host_show_counter = 3;
    popup.tick(rules, true, false, 0.1f, &tr);
    CHECK(!popup.visible());

    // Sanitizer strips control chars and redacts room codes across all rendered rules_popup fields.
    psynet_ui::OverlayFrameState dirty;
    dirty.hide_room_codes = true;
    dirty.rules_popup.visible = true;
    dirty.rules_popup.title = "Rules\x07! Room: TITL01";
    dirty.rules_popup.subtitle = "Room: ABCD12";
    dirty.rules_popup.footer_hint = "Room: FOOT02";
    psynet_ui::MenuRow dirty_row = make_row("r1", "Rule\x1b[31m Room: LABL03", "act", "Room: GRP004", false, false, false,
                                            "Room: DESC05");
    dirty_row.value_text = "Room: VAL006";
    dirty.rules_popup.rows = {dirty_row};
    const auto clean = psynet_ui::sanitize_overlay_frame(dirty, psynet_ui::PrivacyOptions{true, false});
    CHECK(clean.rules_popup.title.find('\x07') == std::string::npos);
    CHECK(clean.rules_popup.title.find("TITL01") == std::string::npos);
    CHECK(clean.rules_popup.subtitle.find("ABCD12") == std::string::npos);
    CHECK(clean.rules_popup.footer_hint.find("FOOT02") == std::string::npos);
    CHECK(clean.rules_popup.rows[0].label.find('\x1b') == std::string::npos);
    CHECK(clean.rules_popup.rows[0].label.find("LABL03") == std::string::npos);
    CHECK(clean.rules_popup.rows[0].description.find("DESC05") == std::string::npos);
    CHECK(clean.rules_popup.rows[0].value_text.find("VAL006") == std::string::npos);
    CHECK(clean.rules_popup.rows[0].group.find("GRP004") == std::string::npos);

    // Rules pop-up avoids SafeZoneKind::Custom and suppresses when no clear placement exists.
    psynet_ui::OverlayFrameState zframe = pframe;
    zframe.safe_zones.zones.clear();
    zframe.safe_zones.zones.push_back(
        psynet_ui::SafeZone{"left_custom", psynet_ui::SafeZoneKind::Custom, 0.0f, 0.0f, 0.45f, 1.0f});
    const auto zdl = psynet_ui::build_overlay_draw_list(zframe, psynet_ui::default_theme(), {}, &tr);
    const psynet_ui::Rect moved_rect = find_first_role_rect(zdl, "rules_popup");
    CHECK(!moved_rect.empty());
    CHECK(!zframe.safe_zones.overlaps_any(moved_rect, zdl.layout_w, zdl.layout_h));

    zframe.safe_zones.zones.push_back(
        psynet_ui::SafeZone{"all_custom", psynet_ui::SafeZoneKind::Custom, 0.0f, 0.0f, 1.0f, 1.0f});
    const auto suppressed_dl = psynet_ui::build_overlay_draw_list(zframe, psynet_ui::default_theme(), {}, &tr);
    CHECK(!draw_list_has_role(suppressed_dl, "rules_popup"));

    // Async Pending -> Succeeded updates via snapshot.action_updates update invite feedback (never leaking password)
    // and mute state.
    psynet_ui::OverlayHostSnapshot async_snap;
    async_snap.session.connection = psynet_ui::ConnectionState::Connected;
    async_snap.session.is_host = false;
    async_snap.session.has_password = true;
    async_snap.session.players = {make_player("p1", "Self", 10, false, true),
                                  make_player("p2", "Riley", 33, true, false)};
    async_snap.services.copy_text = dummy_copy;

    RecordingHost async_host;
    async_host.next_state = psynet_ui::ActionResultState::Pending;
    async_host.next_message = "pw=SECRET_ASYNC_77";
    psynet_ui::QuickMenuController async_qm;
    async_qm.set_strings(&tr);
    async_qm.set_open(true);
    async_qm.sync_state(async_snap, nullptr);
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Right), false, 0.05f, async_snap, async_host);
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, async_snap, async_host);
    CHECK(async_qm.selected_row_id() == "psynet.invite.copy_with_password");
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, async_snap, async_host);
    const std::uint64_t inv_req_id = async_host.received.back().request_id;
    CHECK(async_qm.build_frame(async_snap, nullptr, 1280, 720).quick_menu.subtitle.find("SECRET_ASYNC_77") ==
          std::string::npos);

    psynet_ui::ActionStatus inv_done;
    inv_done.request_id = inv_req_id;
    inv_done.state = psynet_ui::ActionResultState::Succeeded;
    inv_done.message = "pw=SECRET_ASYNC_77";
    async_snap.action_updates = {inv_done};
    async_qm.sync_state(async_snap, nullptr);
    const std::string done_sub = async_qm.build_frame(async_snap, nullptr, 1280, 720).quick_menu.subtitle;
    CHECK(done_sub == tr.get(psynet_ui::str_id::kQmenuInviteCopiedWithPw));
    CHECK(done_sub.find("SECRET_ASYNC_77") == std::string::npos);

    async_snap.action_updates.clear();
    async_qm.open_players();
    async_qm.sync_state(async_snap, nullptr);
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Down), false, 0.05f, async_snap, async_host);
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, async_snap, async_host);
    async_qm.handle_processed_input(action_input(psynet_ui::UiAction::Pick), false, 0.05f, async_snap, async_host);
    const std::uint64_t mute_req_id = async_host.received.back().request_id;
    CHECK(async_host.received.back().kind == psynet_ui::OverlayActionKind::MutePlayer);
    psynet_ui::ActionStatus mute_done;
    mute_done.request_id = mute_req_id;
    mute_done.state = psynet_ui::ActionResultState::Succeeded;
    async_snap.action_updates = {mute_done};
    async_qm.sync_state(async_snap, nullptr);
    CHECK(async_qm.build_frame(async_snap, nullptr, 1280, 720).quick_menu.rows[0].id == "unmute");
}

void test_pseudolocale_layout_sweep() {
    psynet_ui::HostingOptionsLoadResult loaded =
        psynet_ui::load_hosting_options_file(source_path("examples/hosting/demo-game.hosting-options.json"));
    CHECK(loaded.ok);

    psynet_ui::StringCatalog tr;
    const auto loc_res = tr.load_locale_file(source_path("strings/qps-ploc.strings.json"));
    CHECK(loc_res.ok);
    add_demo_hosting_strings(tr);
    tr.set_locale("qps-ploc");

    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Connected;
    snap.session.is_host = true;
    snap.session.has_password = true;
    snap.session.players = {
        make_player("p1", "Zoë", 18, true, true),
        make_player("p2", "Łukasz", 55, false, false),
    };
    snap.services.copy_text = dummy_copy;

    psynet_ui::RulesSnapshot rules;
    rules.hosting_options = &loaded.options;
    rules.active_mode_id = "coop";
    rules.current_values["friendly_fire"] = psynet_ui::HostingValue::make_bool(true);

    psynet_ui::FontAtlasConfig font_cfg;
    font_cfg.atlas_width = 1024;
    font_cfg.atlas_height = 1024;
    psynet_ui::FontAtlas atlas(font_cfg);
    if (!psynet_ui::has_bundled_font()) {
        const std::string font_dir = source_path("third_party/fonts");
        atlas.add_trusted_game_dir(font_dir);
        CHECK(atlas.add_font_file("Liberation Mono", psynet_ui::FontWeight::Regular,
                                  font_dir + "/LiberationMono-Regular.ttf", psynet_ui::FontSource::GameAsset,
                                  psynet_ui::FontTier::BundledFont)
                  .ok);
        CHECK(atlas.add_font_file("Liberation Mono", psynet_ui::FontWeight::Bold,
                                  font_dir + "/LiberationMono-Bold.ttf", psynet_ui::FontSource::GameAsset,
                                  psynet_ui::FontTier::BundledFont)
                  .ok);
    }
    const psynet_ui::TextMeasurer measurer = atlas.make_text_measurer();
    const psynet_ui::Theme theme = psynet_ui::default_theme();

    const int sizes[][2] = {{800, 600}, {1280, 720}, {1920, 1080}};
    const int scales[] = {50, 100, 150, 200};
    for (const auto& sz : sizes) {
        for (int scale : scales) {
            // Quick menu tabs
            psynet_ui::QuickMenuController qm;
            qm.set_strings(&tr);
            qm.set_open(true);
            qm.sync_state(snap, &rules);
            const auto f_tabs = qm.build_frame(snap, &rules, sz[0], sz[1], scale, 1.0f);
            CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(f_tabs, theme, measurer, &tr)));

            // Players view
            qm.open_players();
            qm.sync_state(snap, &rules);
            const auto f_players = qm.build_frame(snap, &rules, sz[0], sz[1], scale, 1.0f);
            CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(f_players, theme, measurer, &tr)));

            // Rules viewer tabs
            qm.open_rules_viewer();
            qm.sync_state(snap, &rules);
            const auto f_rules = qm.build_frame(snap, &rules, sz[0], sz[1], scale, 1.0f);
            CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(f_rules, theme, measurer, &tr)));

            // Rules pop-up
            qm.set_open(false);
            qm.rules_popup().tick(rules, true, false, 0.1f, &tr);
            const auto f_popup = qm.build_frame(snap, &rules, sz[0], sz[1], scale, 1.0f);
            CHECK(f_popup.rules_popup.visible);
            CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(f_popup, theme, measurer, &tr)));
        }
    }
}

} // namespace

int main() {
    test_two_games_shared_code_and_steady_size();
    test_live_mutations_host_player_round();
    test_non_holdable_confirm_and_consequences();
    test_invite_copy_password_safety_and_player_actions();
    test_rules_viewer_and_popup();
    test_pseudolocale_layout_sweep();

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("test_quick_menu_and_rules: all checks passed\n");
    return 0;
}
