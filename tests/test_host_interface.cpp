#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/theme.h"

#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

struct MockHost : IOverlayHost {
    bool is_host = false;
    bool return_pending = false;
    std::vector<OverlayAction> received;

    ActionStatus dispatch(const OverlayAction& action) override {
        received.push_back(action);
        if (action.action_id == "host.reset_scores" && !is_host) {
            return ActionStatus{action.request_id, action.action_id, ActionResultState::Denied,
                                "Only the host can reset scores.", {}};
        }
        if (return_pending) {
            return ActionStatus{action.request_id, action.action_id, ActionResultState::Pending,
                                "Waiting for relay...", {}};
        }
        return ActionStatus{action.request_id, action.action_id, ActionResultState::Succeeded, "Done.", {}};
    }
};

bool dummy_copy_text(const char*, void*) { return true; }

void verify_bounds_and_clips(const DrawList& list) {
    constexpr float kEps = 0.5f;
    int depth = 0;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            ++depth;
            continue;
        }
        if (cmd.kind == DrawCommandKind::PopClip) {
            CHECK(depth > 0);
            --depth;
            continue;
        }
        if (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect ||
            cmd.kind == DrawCommandKind::TextRun) {
            CHECK(cmd.rect.x >= -kEps);
            CHECK(cmd.rect.y >= -kEps);
            CHECK(cmd.rect.right() <= list.layout_w + kEps);
            CHECK(cmd.rect.bottom() <= list.layout_h + kEps);
        }
    }
    CHECK(depth == 0);
}

const DrawCommand* find_text(const DrawList& list, const char* role, const char* needle) {
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role == role && cmd.kind == DrawCommandKind::TextRun && cmd.text.find(needle) != std::string::npos) {
            return &cmd;
        }
    }
    return nullptr;
}

// Synthetic clean-room game ("Orbital Relay") exercising every catalog, HUD, service, and tab field.
OverlayHostSnapshot make_orbital_relay_snapshot(bool is_host, bool has_clipboard) {
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Connected;
    snap.session.is_host = is_host;
    snap.session.room_code = "ORB-204";
    snap.session.relay_ping_ms = 32;
    snap.session.max_players = 6;
    snap.session.players = {
        PlayerEntry{"p1", "Kestrel", "Navigator", "Dock A", 1, 240, 28, true, is_host, true, true},
        PlayerEntry{"p2", "Vesper", "Mechanic", "Bay 2", 1, 180, 41, false, !is_host, true, true},
    };

    snap.catalog.modes = {
        ModeEntry{"dock_sprint", "Docking Sprint", "Race through three docking rings.", 2, 6, ModeHudAccent::Cyan},
        ModeEntry{"cargo_drift", "Cargo Drift", "Keep the crate intact across zero-g vents.", 2, 6, ModeHudAccent::Gold},
    };
    snap.catalog.worlds = {
        WorldEntry{"ring_alpha", "Ring Alpha", "Core", true},
        WorldEntry{"solar_yard", "Solar Yard", "Outer", false},
    };
    snap.catalog.characters = {
        CharacterEntry{"nav", "Navigator", "Crew", true},
        CharacterEntry{"mech", "Mechanic", "Crew", false},
    };
    snap.catalog.save_slots = {
        SaveSlotEntry{"slot1", "Slot 1", "Cycle 4 - Ring Alpha", false},
        SaveSlotEntry{"slot2", "Slot 2", "Empty", true},
    };
    snap.catalog.rules = {
        RuleEntry{"low_g", "Thruster Drift", "ON", "Extra momentum in zero-g.", MenuRowTone::Positive, true, false},
        RuleEntry{"hull_dmg", "Hull Breaches", "ON", "Instant depressurization on collision.", MenuRowTone::Positive,
                  true, true},
    };

    snap.hud.fps = 60;
    snap.hud.roster_title = "ORBITAL CREW (2/6)";
    snap.hud.safe_zones = SafeZones::standard_hud_example();
    snap.hud.mode_panel.visible = true;
    snap.hud.mode_panel.accent = ModeHudAccent::Cyan;
    snap.hud.mode_panel.title = "DOCKING SPRINT";
    snap.hud.mode_panel.subtitle = "Ring Alpha";
    snap.hud.mode_panel.role_banner = "ROLE: NAVIGATOR";
    snap.hud.mode_panel.progress_fraction = 0.45f;
    snap.hud.mode_panel.progress_label = "2:10 LEFT";
    snap.hud.mode_panel.local_rank_index = 0;
    snap.hud.mode_panel.scoreboard_lines = {"Kestrel 240", "Vesper 180"};
    snap.hud.mode_panel.show_radar = true;
    snap.hud.mode_panel.radar_footer = "DOCK 42M";
    snap.hud.mode_panel.radar_blips = {
        RadarBlip{0.25f, 0.5f, 42.0f, RadarBlipKind::Objective, false, false, false, "DCK"},
    };
    snap.hud.mode_panel.hotkey_strip = "[F2] Menu  [F3] Chat  [Tab] Crew";
    snap.hud.toasts = {
        HudToast{"Vesper docked at Bay 2", MessageKind::Event, 1.0f, 10.0f, ""},
        HudToast{"Kestrel", MessageKind::Chat, 1.0f, 10.0f, "Vesper"},
    };
    snap.hud.chat.open = true;
    snap.hud.chat.prompt_title = "COMMS";
    snap.hud.chat.input_text = "Copy";
    snap.hud.chat.recent_lines = {"Clear for burn"};
    snap.hud.chat.recent_kinds = {MessageKind::Chat};
    snap.hud.chat.recent_senders = {"Kestrel"};

    if (has_clipboard) {
        snap.services.copy_text = &dummy_copy_text;
    }

    MenuTab play;
    play.id = "play";
    play.label = "PLAY";
    MenuRow copy_row;
    copy_row.id = "copy_invite";
    copy_row.label = "Copy Invite Link";
    copy_row.description = "Copies room invite to clipboard.";
    copy_row.action_id = "invite.copy";
    copy_row.required_service = "clipboard";
    copy_row.hide_if_service_missing = false;

    MenuRow open_link_row;
    open_link_row.id = "open_docs";
    open_link_row.label = "Open Crew Guide";
    open_link_row.action_id = "docs.open";
    open_link_row.required_service = "open_link";
    open_link_row.hide_if_service_missing = true;

    MenuRow leave_row;
    leave_row.id = "leave";
    leave_row.label = "Leave Station";
    leave_row.description = "Disconnect from Orbital Relay.";
    leave_row.action_id = "session.leave";
    leave_row.needs_confirm = true;
    leave_row.group = "EXIT";
    play.rows = {copy_row, open_link_row, leave_row};

    MenuTab match;
    match.id = "match";
    match.label = "MATCH";
    match.host_only = true;
    MenuRow reset_row;
    reset_row.id = "reset";
    reset_row.label = "Reset Scores";
    reset_row.value_text = "ACTION";
    reset_row.tone = MenuRowTone::Danger;
    reset_row.risky = true;
    reset_row.host_only = true;
    reset_row.action_id = "host.reset_scores";
    match.rows = {reset_row};

    snap.tabs = {play, match};
    return snap;
}

} // namespace

static void test_multi_tab_game_renders_and_enforces_services() {
    const Theme theme = default_theme();
    OverlayHostBridge bridge;
    bridge.set_menu_open(true);
    bridge.set_roster_open(true);

    // Without clipboard or open_link services, client sees disabled clipboard row and hidden link row, no host tab.
    const OverlayHostSnapshot client_snap = make_orbital_relay_snapshot(false, false);
    const std::vector<MenuTab> client_tabs = bridge.visible_tabs(client_snap);
    CHECK(client_tabs.size() == 1u);
    CHECK(client_tabs[0].rows.size() == 2u);
    CHECK(client_tabs[0].rows[0].id == "copy_invite");
    CHECK(client_tabs[0].rows[0].disabled);
    CHECK(!client_tabs[0].rows[0].disabled_reason.empty());

    MockHost host;
    host.is_host = false;
    const ActionStatus blocked = bridge.activate_selected(client_snap, host, OverlayActionKind::CopyInvite);
    CHECK(blocked.state == ActionResultState::Denied);
    CHECK(host.received.empty());

    // Host still enforces permissions even when dispatch_action is called directly.
    OverlayAction direct_host_act;
    direct_host_act.kind = OverlayActionKind::CustomGameAction;
    direct_host_act.action_id = "host.reset_scores";
    const ActionStatus denied = bridge.dispatch_action(direct_host_act, host);
    CHECK(denied.state == ActionResultState::Denied);
    CHECK(host.received.size() == 1u);

    // Moving selection clears stale non-pending status banners.
    bridge.move_selection(1, client_snap);
    CHECK(bridge.latest_status().state == ActionResultState::Idle);

    // With clipboard service and host privileges, both tabs appear and copy_invite is enabled.
    const OverlayHostSnapshot host_snap = make_orbital_relay_snapshot(true, true);
    const std::vector<MenuTab> host_tabs = bridge.visible_tabs(host_snap);
    CHECK(host_tabs.size() == 2u);
    CHECK(!host_tabs[0].rows[0].disabled);

    const OverlayFrameState frame = bridge.build_frame(host_snap, 1280, 720, 100, 0.5f);
    CHECK(frame.status_state == StatusState::Connected);
    CHECK(frame.roster_lines.size() == 3u);
    CHECK(frame.local_roster_index == 1);
    verify_bounds_and_clips(build_overlay_draw_list(frame, theme));

    // Confirm input capture requests across HUD-only, menu, wheel, and chat states.
    OverlayFrameState hud_only = frame;
    hud_only.quick_menu.open = false;
    hud_only.quick_menu.emote_wheel.open = false;
    hud_only.chat_overlay.open = false;
    const InputCaptureRequest cap_hud = compute_input_capture(hud_only);
    CHECK(!cap_hud.keyboard && !cap_hud.mouse && !cap_hud.controller && !cap_hud.text_input);

    OverlayFrameState menu_only = hud_only;
    menu_only.quick_menu.open = true;
    const InputCaptureRequest cap_menu = compute_input_capture(menu_only);
    CHECK(cap_menu.keyboard && cap_menu.mouse && cap_menu.controller && !cap_menu.text_input);

    OverlayFrameState wheel_only = hud_only;
    wheel_only.quick_menu.emote_wheel.open = true;
    wheel_only.quick_menu.emote_wheel.labels = {"Wave", "Wait"};
    const InputCaptureRequest cap_wheel = compute_input_capture(wheel_only);
    CHECK(cap_wheel.keyboard && cap_wheel.mouse && cap_wheel.controller && !cap_wheel.text_input);

    OverlayFrameState chat_only = hud_only;
    chat_only.chat_overlay.open = true;
    const InputCaptureRequest cap_chat = compute_input_capture(chat_only);
    CHECK(cap_chat.keyboard && cap_chat.mouse && !cap_chat.controller && cap_chat.text_input);
}

static void test_catalog_panels_and_readonly_rules() {
    const Theme theme = default_theme();
    const OverlayHostSnapshot host_snap = make_orbital_relay_snapshot(true, true);
    const OverlayHostSnapshot client_snap = make_orbital_relay_snapshot(false, true);
    OverlayHostBridge bridge;
    MockHost host;
    host.is_host = true;

    // Modes panel
    bridge.set_active_panel(OverlayPanelKind::Modes);
    CHECK(bridge.active_panel() == OverlayPanelKind::Modes);
    const DrawList modes_dl = build_overlay_draw_list(bridge.build_frame(host_snap, 1280, 720), theme);
    verify_bounds_and_clips(modes_dl);
    CHECK(find_text(modes_dl, "menu_row", "Docking Sprint") != nullptr);
    CHECK(find_text(modes_dl, "menu_pill", "2-6p") != nullptr);
    CHECK(bridge.activate_selected(host_snap, host).state == ActionResultState::Succeeded);
    CHECK(host.received.back().kind == OverlayActionKind::SelectMode);
    CHECK(host.received.back().target_id == "dock_sprint");

    // Worlds panel (second entry unavailable)
    bridge.set_active_panel(OverlayPanelKind::Worlds);
    const OverlayFrameState worlds_frame = bridge.build_frame(host_snap, 1280, 720);
    verify_bounds_and_clips(build_overlay_draw_list(worlds_frame, theme));
    CHECK(worlds_frame.quick_menu.rows.size() == 2u);
    CHECK(worlds_frame.quick_menu.rows[1].disabled);

    // Characters panel (picks Mechanic)
    bridge.set_active_panel(OverlayPanelKind::Characters);
    const DrawList chars_dl = build_overlay_draw_list(bridge.build_frame(host_snap, 1280, 720), theme);
    verify_bounds_and_clips(chars_dl);
    CHECK(find_text(chars_dl, "menu_pill", "Active") != nullptr);
    bridge.move_selection(1, host_snap);
    CHECK(bridge.activate_selected(host_snap, host).state == ActionResultState::Succeeded);
    CHECK(host.received.back().kind == OverlayActionKind::PickCharacter);
    CHECK(host.received.back().target_id == "mech");

    // Save slots panel
    bridge.set_active_panel(OverlayPanelKind::SaveSlots);
    const DrawList slots_dl = build_overlay_draw_list(bridge.build_frame(host_snap, 1280, 720), theme);
    verify_bounds_and_clips(slots_dl);
    CHECK(find_text(slots_dl, "menu_pill", "Ready") != nullptr);
    CHECK(find_text(slots_dl, "menu_pill", "Empty") != nullptr);

    // Rules panel: host can change rules, client sees them read-only (disabled with reason)
    bridge.set_active_panel(OverlayPanelKind::Rules);
    const DrawList rules_host_dl = build_overlay_draw_list(bridge.build_frame(host_snap, 1280, 720), theme);
    verify_bounds_and_clips(rules_host_dl);
    CHECK(find_text(rules_host_dl, "menu_pill", "[!] ON") != nullptr);
    CHECK(bridge.activate_selected(host_snap, host).state == ActionResultState::Succeeded);
    CHECK(host.received.back().kind == OverlayActionKind::ChangeRule);
    CHECK(host.received.back().target_id == "low_g");

    const OverlayFrameState rules_client = bridge.build_frame(client_snap, 1280, 720);
    CHECK(rules_client.quick_menu.rows.size() == 2u);
    CHECK(rules_client.quick_menu.rows[0].disabled);
    CHECK(rules_client.quick_menu.rows[0].disabled_reason == "Only the host can change this rule.");
    const std::size_t before = host.received.size();
    CHECK(bridge.activate_selected(client_snap, host).state == ActionResultState::Denied);
    CHECK(host.received.size() == before);
}

static void test_single_tab_confirm_and_nonblocking_updates() {
    const Theme theme = default_theme();
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Connected;
    snap.session.is_host = true;
    snap.session.room_code = "SOLO-7";

    MenuTab single;
    single.id = "quick";
    single.label = "Quick Menu";
    MenuRow tp;
    tp.id = "tp";
    tp.label = "Teleport to Player";
    tp.action_id = "player.teleport";
    MenuRow leave;
    leave.id = "leave";
    leave.label = "Leave Session";
    leave.action_id = "session.leave";
    leave.needs_confirm = true;
    MenuRow ff;
    ff.id = "ff";
    ff.label = "Friendly Fire";
    ff.value_text = "OFF";
    ff.tone = MenuRowTone::Negative;
    ff.risky = true;
    ff.host_only = true;
    ff.action_id = "rule.ff";
    single.rows = {tp, leave, ff};
    snap.tabs = {single};

    OverlayHostBridge bridge;
    bridge.set_menu_open(true);
    MockHost host;
    host.is_host = true;
    host.return_pending = true;

    // Move to Leave Session and arm two-step confirm.
    bridge.move_selection(1, snap);
    const ActionStatus first_press = bridge.activate_selected(snap, host, OverlayActionKind::LeaveSession);
    CHECK(first_press.state == ActionResultState::Idle);
    CHECK(bridge.armed_confirm_row_id() == "leave");
    CHECK(host.received.empty());

    const OverlayFrameState armed_frame = bridge.build_frame(snap, 1280, 720, 100, 0.0f);
    CHECK(armed_frame.quick_menu.rows[1].confirming);
    CHECK(armed_frame.quick_menu.subtitle.find("[Confirm]") != std::string::npos);
    verify_bounds_and_clips(build_overlay_draw_list(armed_frame, theme));

    // Moving away disarms confirmation.
    bridge.move_selection(1, snap);
    CHECK(bridge.armed_confirm_row_id().empty());
    bridge.move_selection(-1, snap);
    CHECK(bridge.activate_selected(snap, host, OverlayActionKind::LeaveSession).state == ActionResultState::Idle);
    CHECK(bridge.armed_confirm_row_id() == "leave");

    // Second consecutive press dispatches non-blocking Pending action.
    const ActionStatus second_press = bridge.activate_selected(snap, host, OverlayActionKind::LeaveSession);
    CHECK(second_press.state == ActionResultState::Pending);
    CHECK(host.received.size() == 1u);
    CHECK(host.received[0].confirmed);
    const std::uint64_t req_id = second_press.request_id;
    CHECK(bridge.status_for(req_id).state == ActionResultState::Pending);

    // Moving selection must NOT clear Pending status.
    bridge.move_selection(1, snap);
    const OverlayFrameState pending_frame = bridge.build_frame(snap, 1280, 720, 100, 0.0f);
    CHECK(pending_frame.quick_menu.subtitle.find("[Pending]") != std::string::npos);

    // Async update marks it Failed, then Succeeded.
    bridge.apply_action_updates({ActionStatus{req_id, "session.leave", ActionResultState::Failed, "Timeout.", {}}});
    CHECK(bridge.status_for(req_id).state == ActionResultState::Failed);
    const OverlayFrameState failed_frame = bridge.build_frame(snap, 1280, 720, 100, 0.0f);
    CHECK(failed_frame.quick_menu.subtitle.find("[Failed] Timeout.") != std::string::npos);

    snap.action_updates = {ActionStatus{req_id, "session.leave", ActionResultState::Succeeded, "Left room.", {}}};
    bridge.apply_action_updates(snap.action_updates);
    CHECK(bridge.status_for(req_id).state == ActionResultState::Succeeded);
}

int main() {
    test_multi_tab_game_renders_and_enforces_services();
    test_catalog_panels_and_readonly_rules();
    test_single_tab_confirm_and_nonblocking_updates();
    return failures == 0 ? 0 : 1;
}
