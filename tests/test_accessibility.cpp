#include "check.h"

#include "psynet_ui/accessibility.h"
#include "psynet_ui/chat_console.h"
#include "psynet_ui/draw_list.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/hud_controller.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/pad_input.h"
#include "psynet_ui/quick_menu.h"
#include "psynet_ui/radial_wheel.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/theme_settings.h"
#include "psynet_ui/untrusted.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

struct FakeHost : IOverlayHost {
    std::vector<OverlayAction> actions;
    ActionStatus next_status{};

    FakeHost() { next_status.state = ActionResultState::Succeeded; }

    ActionStatus dispatch(const OverlayAction& action) override {
        actions.push_back(action);
        return next_status;
    }
};

struct FakeHostServices {
    std::map<std::string, std::string> settings;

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
        hs.load_setting = &load_cb;
        hs.save_setting = &save_cb;
        hs.user_data = this;
        return hs;
    }
};

HudToast make_toast(const std::string& text, MessageKind kind, float age_sec = 0.0f, float duration_sec = 10.0f,
                    const std::string& sender = {}) {
    HudToast t;
    t.text = text;
    t.kind = kind;
    t.age_sec = age_sec;
    t.duration_sec = duration_sec;
    t.sender = sender;
    return t;
}

RadarBlip make_blip(float rx, float ry, RadarBlipKind kind, const std::string& label, bool is_seeker = false) {
    RadarBlip b;
    b.rel_x = rx;
    b.rel_y = ry;
    b.kind = kind;
    b.is_seeker = is_seeker;
    b.label = label;
    return b;
}

Rect role_bounds(const DrawList& list, const std::string& role) {
    bool found = false;
    float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role != role) continue;
        if (cmd.kind != DrawCommandKind::FillRect && cmd.kind != DrawCommandKind::OutlineRect) continue;
        if (!found) {
            min_x = cmd.rect.x;
            min_y = cmd.rect.y;
            max_x = cmd.rect.right();
            max_y = cmd.rect.bottom();
            found = true;
        } else {
            min_x = std::min(min_x, cmd.rect.x);
            min_y = std::min(min_y, cmd.rect.y);
            max_x = std::max(max_x, cmd.rect.right());
            max_y = std::max(max_y, cmd.rect.bottom());
        }
    }
    return found ? Rect{min_x, min_y, max_x - min_x, max_y - min_y} : Rect{};
}

void tap_key(ThemeSettingsController& ctrl, PhysicalKey key, const HostServices& hs) {
    InputFrame down;
    down.dt_sec = 0.016f;
    down.keys.set(key, true);
    (void)ctrl.handle_input(down, hs);
    InputFrame up;
    up.dt_sec = 0.016f;
    (void)ctrl.handle_input(up, hs);
}

void navigate_tab(ThemeSettingsController& ctrl, const std::string& tab_id, const HostServices& hs) {
    for (int i = 0; i < 6 && ctrl.selected_tab_id() != tab_id; ++i) {
        tap_key(ctrl, PhysicalKey::BracketRight, hs);
    }
    CHECK(ctrl.selected_tab_id() == tab_id);
}

void navigate_row(ThemeSettingsController& ctrl, const std::string& row_id, const HostServices& hs) {
    for (int i = 0; i < 16 && ctrl.selected_row_id() != row_id; ++i) {
        tap_key(ctrl, PhysicalKey::ArrowDown, hs);
    }
    CHECK(ctrl.selected_row_id() == row_id);
}

OverlayFrameState make_rich_hud_frame(float time_sec) {
    OverlayFrameState f;
    f.screen_w = 1280;
    f.screen_h = 720;
    f.time_sec = time_sec;
    f.status_line = "Online";
    f.status_state = StatusState::Connected;
    f.toasts.push_back(make_toast("Joined room", MessageKind::Info, 1.0f, 10.0f));
    f.toasts.push_back(make_toast("Alert notice", MessageKind::Alert, 0.1f, 10.0f));
    f.mode_panel.visible = true;
    f.mode_panel.title = "Capture";
    f.mode_panel.subtitle = "Round 1";
    f.mode_panel.show_radar = true;
    f.mode_panel.radar_blips.push_back(make_blip(0.2f, 0.3f, RadarBlipKind::Teammate, "Ally"));
    f.mode_panel.radar_blips.push_back(make_blip(-0.3f, 0.1f, RadarBlipKind::Objective, "Flag"));
    f.mode_panel.radar_blips.push_back(make_blip(0.0f, -0.4f, RadarBlipKind::Seeker, "Seeker", true));
    f.chat_overlay.open = true;
    f.chat_overlay.input_text = "hello";
    f.chat_overlay.recent_lines.push_back("Hi");
    f.chat_overlay.recent_kinds.push_back(MessageKind::Chat);
    f.chat_overlay.recent_senders.push_back("Alex");
    return f;
}

ProcessedInput make_triggered(UiAction action) {
    ProcessedInput p;
    p.triggered[static_cast<std::size_t>(action)] = true;
    return p;
}

void test_high_contrast_and_focus_ring() {
    const Theme hc = high_contrast_theme();
    CHECK(validate_high_contrast_theme(hc).empty());
    CHECK(is_reduced_motion_theme(hc));

    Theme translucent = hc;
    Color panel = translucent.color(ColorToken::SurfacePanel);
    panel.a = 200;
    translucent.set_color(ColorToken::SurfacePanel, panel);
    CHECK(!validate_high_contrast_theme(translucent).empty());

    Theme thin_border = hc;
    thin_border.shape.border_width = 1.0f;
    CHECK(!validate_high_contrast_theme(thin_border).empty());

    Theme animated = hc;
    animated.motion.modal_enter_ms = 120.0f;
    CHECK(!validate_high_contrast_theme(animated).empty());

    OverlayFrameState f;
    f.screen_w = 1280;
    f.screen_h = 720;
    f.quick_menu.open = true;
    f.quick_menu.title = "Menu";
    f.quick_menu.tabs = {"Room", "Settings"};
    f.quick_menu.tab_index = 0;
    MenuRow r0;
    r0.id = "r0";
    r0.label = "Option";
    f.quick_menu.rows.push_back(r0);
    f.quick_menu.selected_index = 0;
    f.accessibility.high_visibility_focus = true;

    const DrawList dl_focus = build_overlay_draw_list(f, hc);
    int focus_outlines = 0;
    for (const DrawCommand& cmd : dl_focus.commands) {
        if (cmd.kind == DrawCommandKind::OutlineRect && (cmd.role == "menu_tab" || cmd.role == "menu_row") &&
            cmd.color.token == ColorToken::BorderFocus) {
            ++focus_outlines;
        }
    }
    CHECK(focus_outlines >= 2);
}

void test_grayscale_and_non_color_cues() {
    const Color black{0, 0, 0, 255};
    const Color white{255, 255, 255, 255};
    const Color green{0, 255, 0, 255};
    const Color blue{0, 0, 255, 255};
    CHECK(color_to_grayscale_luma(black) == 0);
    CHECK(color_to_grayscale_luma(white) == 255);
    CHECK(color_to_grayscale_luma(green) > color_to_grayscale_luma(blue));

    OverlayFrameState f;
    f.screen_w = 1280;
    f.screen_h = 720;
    f.quick_menu.open = true;
    f.quick_menu.title = "Menu";
    MenuRow on_row;
    on_row.id = "on";
    on_row.label = "Enabled";
    on_row.value_text = "On";
    MenuRow off_row;
    off_row.id = "off";
    off_row.label = "Off item";
    off_row.value_text = "Off";
    MenuRow risky_row;
    risky_row.id = "risky";
    risky_row.label = "Danger item";
    risky_row.tone = MenuRowTone::Danger;
    MenuRow dis_row;
    dis_row.id = "dis";
    dis_row.label = "Locked item";
    dis_row.disabled = true;
    f.quick_menu.rows = {on_row, off_row, risky_row, dis_row};
    f.quick_menu.selected_index = 0;

    const DrawList dl = build_overlay_draw_list(f, default_theme());
    std::string all_text;
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun) {
            all_text += cmd.text;
            all_text += '\n';
        }
    }
    CHECK(all_text.find("On") != std::string::npos);
    CHECK(all_text.find("Off") != std::string::npos);
    CHECK(all_text.find("[!]") != std::string::npos);
    CHECK(all_text.find("Unavailable") != std::string::npos);

    // Distinct status indicator shapes for Connected vs Problem vs Off vs Connecting.
    auto status_sig = [](StatusState st) {
        OverlayFrameState sf;
        sf.screen_w = 1280;
        sf.screen_h = 720;
        sf.status_line = "State";
        sf.status_state = st;
        const DrawList sdl = build_overlay_draw_list(sf, default_theme());
        std::string s;
        for (const DrawCommand& cmd : sdl.commands) {
            if (cmd.role == "status" && cmd.kind != DrawCommandKind::TextRun) {
                s += std::to_string(static_cast<int>(cmd.kind));
                s += ',';
            }
        }
        return s;
    };
    CHECK(status_sig(StatusState::Connected) != status_sig(StatusState::Problem));
    CHECK(status_sig(StatusState::Connecting) != status_sig(StatusState::Off));

    // Distinct toast tags and radar blip markers.
    CHECK(std::string(message_kind_tag(MessageKind::Info)) != message_kind_tag(MessageKind::Alert));
    CHECK(std::string(message_kind_tag(MessageKind::Success)) != message_kind_tag(MessageKind::Whisper));

    OverlayFrameState rf;
    rf.screen_w = 1280;
    rf.screen_h = 720;
    rf.mode_panel.visible = true;
    rf.mode_panel.show_radar = true;
    rf.mode_panel.radar_blips.push_back(make_blip(0.2f, 0.2f, RadarBlipKind::Teammate, "Ally"));
    rf.mode_panel.radar_blips.push_back(make_blip(-0.2f, 0.2f, RadarBlipKind::Seeker, "Seeker", true));
    rf.mode_panel.radar_blips.push_back(make_blip(0.0f, -0.3f, RadarBlipKind::Objective, "Obj"));
    const DrawList rdl = build_overlay_draw_list(rf, default_theme());
    int radar_shapes = 0;
    for (const DrawCommand& cmd : rdl.commands) {
        if (cmd.role == "radar" && (cmd.kind == DrawCommandKind::FillCircle || cmd.kind == DrawCommandKind::FillRect ||
                                    cmd.kind == DrawCommandKind::OutlineRect || cmd.kind == DrawCommandKind::Line ||
                                    cmd.kind == DrawCommandKind::OutlineCircle)) {
            ++radar_shapes;
        }
    }
    CHECK(radar_shapes >= 4);
}

void test_colorblindness_simulation() {
    const Color red{255, 0, 0, 255};
    const Color green{0, 255, 0, 255};
    const float raw_d = color_perceptual_distance(red, green);
    const float deutan_d = color_perceptual_distance(simulate_color_blindness(red, ColorBlindnessKind::Deuteranopia),
                                                     simulate_color_blindness(green, ColorBlindnessKind::Deuteranopia));
    CHECK(deutan_d < raw_d);

    const std::vector<ColorBlindnessIssue> def_issues = check_accent_color_blindness(default_theme());
    bool found_deutan_lime_gold = false;
    for (const auto& iss : def_issues) {
        if (iss.kind == ColorBlindnessKind::Deuteranopia &&
            ((iss.first == ColorToken::AccentLime && iss.second == ColorToken::AccentGold) ||
             (iss.first == ColorToken::AccentGold && iss.second == ColorToken::AccentLime))) {
            found_deutan_lime_gold = true;
        }
    }
    CHECK(found_deutan_lime_gold);

    const std::vector<ColorBlindnessIssue> cb_issues = check_accent_color_blindness(colorblind_safe_theme());
    CHECK(cb_issues.empty());
}

void test_reduced_motion_and_flash_cap() {
    CHECK(detect_system_reduced_motion_env("1"));
    CHECK(detect_system_reduced_motion_env("true"));
    CHECK(detect_system_reduced_motion_env("YES"));
    CHECK(!detect_system_reduced_motion_env("0"));
    CHECK(!detect_system_reduced_motion_env("false"));

    AccessibilitySettings a11y;
    a11y.reduced_motion = ReducedMotionChoice::On;
    const Theme reduced_theme = apply_accessibility_to_theme(default_theme(), a11y);
    CHECK(is_reduced_motion_theme(reduced_theme));

    OverlayFrameState f0 = make_rich_hud_frame(0.0f);
    OverlayFrameState f1 = make_rich_hud_frame(1.0f);
    f0.accessibility.reduced_motion = true;
    f1.accessibility.reduced_motion = true;
    const std::string dl0 = format_draw_list(build_overlay_draw_list(f0, default_theme()));
    const std::string dl1 = format_draw_list(build_overlay_draw_list(f1, default_theme()));
    CHECK(dl0 == dl1);

    // Pulse periods faster than 334 ms are clamped to 334 ms (<= 3 Hz).
    Theme fast = default_theme();
    fast.motion.pulse_period_ms = 100.0f;
    Theme capped = default_theme();
    capped.motion.pulse_period_ms = kMinSafePulsePeriodMs;
    const float times[] = {0.0f, 0.08f, 0.167f, 0.25f};
    for (float t : times) {
        const OverlayFrameState tf = make_rich_hud_frame(t);
        CHECK(format_draw_list(build_overlay_draw_list(tf, fast)) ==
              format_draw_list(build_overlay_draw_list(tf, capped)));
    }
}

void test_message_duration_and_recent_messages() {
    HudController hud;
    AccessibilityAnnouncer ann;
    hud.set_announcer(&ann);
    hud.set_message_duration_sec(20.0f);
    CHECK(hud.message_duration_sec() == 20.0f);

    OverlayHostSnapshot snap;
    snap.hud.toasts.push_back(make_toast("Snapshot note", MessageKind::Info, 0.0f, 1.0f));
    hud.push_toast(make_toast("Local alert", MessageKind::Alert, 0.0f, 2.0f), 0.0f);
    CHECK(ann.pending_count() == 1u);
    CHECK(ann.peek().front().priority == AnnouncementPriority::Assertive);

    // At t = 15s, custom 20s duration keeps the 2s local toast alive and scales snapshot toast too.
    hud.prune_expired(15.0f);
    CHECK(hud.toast_count() == 1u);
    const OverlayFrameState alive_frame = hud.build_frame(snap, 1280, 720, 100, 15.0f);
    CHECK(alive_frame.toasts.size() == 2u);

    // Repeated build_frame with the same snapshot does not duplicate the recent message.
    (void)hud.build_frame(snap, 1280, 720, 100, 15.5f);
    // At t = 21s, local toast expires, but recent messages still hold both local and snapshot toasts.
    hud.prune_expired(21.0f);
    CHECK(hud.toast_count() == 0u);
    CHECK(hud.recent_messages().size() == 2u);

    // Empty state page.
    HudController empty_hud;
    const QuickMenuOverlayState empty_page = empty_hud.build_recent_messages_page();
    CHECK(empty_page.rows.size() == 1u);
    CHECK(empty_page.rows.front().id == "recent_empty");
    CHECK(!empty_page.rows.front().label.empty());

    // Cap at 64 entries and order newest-first in build_recent_messages_page().
    for (int i = 0; i < 70; ++i) {
        hud.record_recent_message(make_toast("Msg " + std::to_string(i), MessageKind::Info, 0.0f, 5.0f),
                                  static_cast<float>(i));
    }
    CHECK(hud.recent_messages().size() == kMaxRecentMessages);
    const QuickMenuOverlayState page = hud.build_recent_messages_page();
    CHECK(page.rows.size() == kMaxRecentMessages);
    CHECK(page.rows.front().label.find("Msg 69") != std::string::npos);

    // QuickMenuView::RecentMessages integration.
    QuickMenuController qm;
    QuickMenuOptions opts;
    opts.include_recent_messages_row = true;
    qm.set_options(opts);
    const std::vector<HudToast> msgs = {
        make_toast("Older", MessageKind::Info, 0.0f, 5.0f),
        make_toast("Newest", MessageKind::Alert, 0.0f, 5.0f),
    };
    qm.set_recent_messages(msgs);
    qm.open_recent_messages();
    CHECK(qm.view() == QuickMenuView::RecentMessages);
    const OverlayFrameState qm_frame = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(qm_frame.quick_menu.rows.size() == 2u);
    CHECK(qm_frame.quick_menu.rows.front().label.find("Newest") != std::string::npos);
}

void test_bold_and_large_text_bounds() {
    OverlayFrameState base_frame = make_rich_hud_frame(0.0f);
    base_frame.accessibility.text_scale = 1.0f;
    OverlayFrameState big_frame = base_frame;
    big_frame.accessibility.bold_text = true;
    big_frame.accessibility.text_scale = 1.4f;

    const DrawList dl_base = build_overlay_draw_list(base_frame, default_theme());
    const DrawList dl_big = build_overlay_draw_list(big_frame, default_theme());

    bool saw_bold = false;
    float base_font = 0.0f;
    float big_font = 0.0f;
    for (const DrawCommand& cmd : dl_base.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "mode_card") {
            base_font = cmd.font_size;
            break;
        }
    }
    for (const DrawCommand& cmd : dl_big.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "mode_card") {
            big_font = cmd.font_size;
            saw_bold = cmd.bold;
            break;
        }
    }
    CHECK(saw_bold);
    CHECK(big_font > base_font * 1.3f);

    const Rect card_base = role_bounds(dl_base, "mode_card");
    const Rect card_big = role_bounds(dl_big, "mode_card");
    const Rect radar_base = role_bounds(dl_base, "radar");
    const Rect radar_big = role_bounds(dl_big, "radar");
    const Rect chat_base = role_bounds(dl_base, "chat");
    const Rect chat_big = role_bounds(dl_big, "chat");
    CHECK(std::fabs(card_big.w - card_base.w) < 0.5f);
    CHECK(std::fabs(radar_big.w - radar_base.w) < 0.5f);
    CHECK(std::fabs(chat_big.w - chat_base.w) < 0.5f);

    // sanitize_overlay_frame clamps text_scale to [0.75, 2.0] and replaces NaN with 1.0.
    OverlayFrameState dirty;
    dirty.accessibility.text_scale = 5.0f;
    CHECK(sanitize_overlay_frame(dirty).accessibility.text_scale == 2.0f);
    dirty.accessibility.text_scale = 0.1f;
    CHECK(sanitize_overlay_frame(dirty).accessibility.text_scale == 0.75f);
    dirty.accessibility.text_scale = std::numeric_limits<float>::quiet_NaN();
    CHECK(sanitize_overlay_frame(dirty).accessibility.text_scale == 1.0f);
}

void test_hold_to_confirm_mode() {
    QuickMenuController qm;
    QuickMenuOptions opts;
    opts.confirm_mode = ConfirmMode::Hold;
    opts.confirm_hold_sec = 0.5f;
    qm.set_options(opts);

    OverlayHostSnapshot snap;
    snap.session.is_host = true;
    PlayerEntry p;
    p.id = "p2";
    p.name = "Riley";
    snap.session.players.push_back(p);
    MenuTab tab;
    tab.id = "room";
    tab.label = "Room";
    MenuRow risky;
    risky.id = "reset";
    risky.label = "Reset match";
    risky.needs_confirm = true;
    risky.risky = true;
    tab.rows.push_back(risky);
    snap.tabs.push_back(tab);

    FakeHost host;
    qm.set_open(true);
    qm.sync_state(snap, nullptr);

    const ProcessedInput press = make_triggered(UiAction::Pick);
    const ProcessedInput idle;
    const ProcessedInput move_down = make_triggered(UiAction::Down);
    const ProcessedInput move_up = make_triggered(UiAction::Up);

    // Ensure "reset" row is selected before pressing Pick.
    for (int i = 0; i < 8 && qm.selected_row_id() != "reset"; ++i) {
        (void)qm.handle_processed_input(move_up, false, 0.016f, snap, host);
    }
    CHECK(qm.selected_row_id() == "reset");

    // Arm on press frame (elapsed starts at 0), advance halfway, then release early: must NOT dispatch.
    const QuickMenuStepResult r_arm = qm.handle_processed_input(press, true, 0.016f, snap, host);
    CHECK(!r_arm.action_dispatched);
    CHECK(r_arm.confirm_armed);
    const QuickMenuStepResult r_half = qm.handle_processed_input(idle, true, 0.25f, snap, host);
    CHECK(!r_half.action_dispatched);
    CHECK(qm.confirm_hold_progress() > 0.4f && qm.confirm_hold_progress() < 0.6f);

    const OverlayFrameState hold_frame = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(hold_frame.quick_menu.footer_hint.find("Hold") != std::string::npos);

    const QuickMenuStepResult r_cancel = qm.handle_processed_input(idle, false, 0.016f, snap, host);
    CHECK(!r_cancel.action_dispatched);
    CHECK(!qm.confirm_armed());
    CHECK(host.actions.empty());

    // Moving down cancels hold without dispatching.
    (void)qm.handle_processed_input(press, true, 0.016f, snap, host);
    (void)qm.handle_processed_input(idle, true, 0.2f, snap, host);
    (void)qm.handle_processed_input(move_down, true, 0.1f, snap, host);
    CHECK(!qm.confirm_armed());
    CHECK(host.actions.empty());

    // Re-select reset row and hold full duration (0.25s + 0.30s >= 0.50s): dispatches with confirmed = true.
    qm.sync_state(snap, nullptr);
    for (int i = 0; i < 8 && qm.selected_row_id() != "reset"; ++i) {
        (void)qm.handle_processed_input(move_up, false, 0.016f, snap, host);
    }
    CHECK(qm.selected_row_id() == "reset");
    (void)qm.handle_processed_input(press, true, 0.016f, snap, host);
    (void)qm.handle_processed_input(idle, true, 0.25f, snap, host);
    CHECK(host.actions.empty());
    const QuickMenuStepResult r_done = qm.handle_processed_input(idle, true, 0.30f, snap, host);
    CHECK(r_done.action_dispatched);
    CHECK(!host.actions.empty());
    CHECK(host.actions.back().confirmed);

    // PlayerActions hold-to-confirm (kick).
    host.actions.clear();
    qm.open_players();
    qm.sync_state(snap, nullptr);
    (void)qm.handle_processed_input(press, true, 0.016f, snap, host); // open Riley actions
    (void)qm.handle_processed_input(idle, false, 0.016f, snap, host);
    (void)qm.handle_processed_input(move_down, false, 0.016f, snap, host);
    const OverlayFrameState pa_frame = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(pa_frame.quick_menu.selected_index >= 0 &&
          static_cast<std::size_t>(pa_frame.quick_menu.selected_index) < pa_frame.quick_menu.rows.size());
    CHECK(pa_frame.quick_menu.rows[static_cast<std::size_t>(pa_frame.quick_menu.selected_index)].id == "kick");

    const QuickMenuStepResult r_kick_arm = qm.handle_processed_input(press, true, 0.016f, snap, host);
    CHECK(!r_kick_arm.action_dispatched && r_kick_arm.confirm_armed);
    const QuickMenuStepResult r_kick_half = qm.handle_processed_input(idle, true, 0.25f, snap, host);
    CHECK(!r_kick_half.action_dispatched && host.actions.empty());
    const QuickMenuStepResult r_kick = qm.handle_processed_input(idle, true, 0.30f, snap, host);
    CHECK(r_kick.action_dispatched);
    CHECK(!host.actions.empty() && host.actions.back().kind == OverlayActionKind::KickPlayer &&
          host.actions.back().confirmed);
}

void test_announcer_and_plain_text() {
    AccessibilityAnnouncer ann;
    for (int i = 0; i < 70; ++i) {
        ann.push(AnnouncementKind::Notice, AnnouncementPriority::Polite,
                 "Line " + std::to_string(i) + "\x1b[31m!");
    }
    CHECK(ann.pending_count() == kMaxAnnouncements);
    const auto drained = ann.drain();
    CHECK(drained.size() == kMaxAnnouncements);
    CHECK(ann.pending_count() == 0u);
    CHECK(drained.back().text.find('\x1b') == std::string::npos);

    StringCatalog qps;
    CHECK(qps.load_locale_file(source_path("strings/qps-ploc.strings.json"), false).ok);
    qps.set_locale("qps-ploc");

    MenuRow row;
    row.label = "Friendly fire";
    row.value_text = "On";
    row.risky = true;
    row.confirming = true;
    row.description = "Hurts teammates";
    const std::string row_en = describe_menu_row_plain_text(row, 1, 4);
    CHECK(row_en.find("Friendly fire") != std::string::npos);
    CHECK(row_en.find("2 of 4") != std::string::npos);
    CHECK(row_en.find("risky") != std::string::npos);
    const std::string row_qps = describe_menu_row_plain_text(row, 1, 4, &qps);
    CHECK(row_qps != row_en);

    const HudToast toast = make_toast("Watch out", MessageKind::Alert, 0.0f, 3.0f, "Alex");
    const std::string toast_en = describe_toast_plain_text(toast);
    CHECK(toast_en.find("Alert") != std::string::npos);
    CHECK(toast_en.find("Alex") != std::string::npos);
    CHECK(describe_toast_plain_text(toast, &qps) != toast_en);

    RadialWheelItem item;
    item.label = "Shield";
    item.equipped = true;
    item.subtitle = "Blocks hits";
    const std::string rad_en = describe_radial_item_plain_text(item, 0, 3);
    CHECK(rad_en.find("Shield") != std::string::npos);
    CHECK(rad_en.find("1 of 3") != std::string::npos);
    CHECK(describe_radial_item_plain_text(item, 0, 3, &qps) != rad_en);

    OverlayFrameState f;
    f.quick_menu.open = true;
    f.quick_menu.rows.push_back(row);
    f.quick_menu.selected_index = 0;
    CHECK(!describe_frame_focus_plain_text(f).empty());
}

void test_one_handed_bindings_and_help() {
    const InputBindings std_b = make_one_handed_bindings(OneHandedPreset::Standard);
    const InputBindings left_b = make_one_handed_bindings(OneHandedPreset::LeftHandKeyboard);
    const InputBindings right_b = make_one_handed_bindings(OneHandedPreset::RightHandKeyboard);

    auto has_key = [](const InputBindings& b, UiAction a, PhysicalKey k) {
        for (PhysicalKey entry : b.keys[static_cast<std::size_t>(a)]) {
            if (entry == k) return true;
        }
        return false;
    };
    auto non_kbd_keys = [](const InputBindings& b, UiAction a) {
        std::vector<PhysicalKey> out;
        for (PhysicalKey entry : b.keys[static_cast<std::size_t>(a)]) {
            if (!is_keyboard_key(entry)) out.push_back(entry);
        }
        return out;
    };

    CHECK(has_key(left_b, UiAction::Up, PhysicalKey::KeyW));
    CHECK(has_key(left_b, UiAction::Pick, PhysicalKey::KeyE));
    CHECK(has_key(left_b, UiAction::PrevTab, PhysicalKey::KeyZ));
    CHECK(has_key(right_b, UiAction::Up, PhysicalKey::ArrowUp));
    CHECK(has_key(right_b, UiAction::ToggleQuickMenu, PhysicalKey::Backslash));
    CHECK(has_key(right_b, UiAction::ToggleChat, PhysicalKey::Semicolon));
    // Gamepad and mouse bindings preserved identically across presets.
    CHECK(non_kbd_keys(left_b, UiAction::Pick) == non_kbd_keys(std_b, UiAction::Pick));
    CHECK(non_kbd_keys(right_b, UiAction::Back) == non_kbd_keys(std_b, UiAction::Back));

    const std::vector<std::string> left_help =
        build_one_handed_help_lines(left_b, InputDevice::KeyboardMouse, GamepadStyle::Xbox);
    const std::vector<std::string> right_help =
        build_one_handed_help_lines(right_b, InputDevice::KeyboardMouse, GamepadStyle::Xbox);
    CHECK(left_help.size() == 4u && right_help.size() == 4u);
    CHECK(left_help != right_help);
}

void test_theme_settings_accessibility_tab_and_persistence() {
    FakeHostServices fake;
    const HostServices hs = fake.make();
    AccessibilityAnnouncer ann;
    ThemeSettingsController ctrl;
    ThemeSettingsConfig cfg;
    cfg.game_theme = default_theme();
    ctrl.configure(cfg);
    ctrl.set_announcer(&ann);
    ctrl.set_open(true);
    InputFrame idle;
    idle.dt_sec = 0.016f;
    (void)ctrl.handle_input(idle, hs);

    // HexInput kb* rows must not be marked disabled.
    navigate_tab(ctrl, "colors", hs);
    navigate_row(ctrl, "color.accent_lime", hs);
    tap_key(ctrl, PhysicalKey::Enter, hs);
    for (int i = 0; i < 3; ++i) tap_key(ctrl, PhysicalKey::ArrowDown, hs);
    InputFrame pad_down;
    pad_down.dt_sec = 0.016f;
    pad_down.pad_buttons = kPadA;
    (void)ctrl.handle_input(pad_down, hs);
    InputFrame pad_up;
    pad_up.dt_sec = 0.016f;
    (void)ctrl.handle_input(pad_up, hs);
    CHECK(ctrl.view() == ThemeSettingsView::HexInput);
    const OverlayFrameState hex_frame = ctrl.build_frame(1280, 720, 0.0f);
    bool saw_kb = false;
    for (const MenuRow& r : hex_frame.quick_menu.rows) {
        if (r.id.rfind("kb", 0) == 0) {
            saw_kb = true;
            CHECK(!r.disabled);
        }
    }
    CHECK(saw_kb);
    tap_key(ctrl, PhysicalKey::Escape, hs);
    tap_key(ctrl, PhysicalKey::Escape, hs);

    // Step accessibility settings and verify bold_text syncs across tabs.
    navigate_tab(ctrl, "accessibility", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs); // reduced_motion: System -> Off
    tap_key(ctrl, PhysicalKey::ArrowRight, hs); // On
    CHECK(ctrl.accessibility().reduced_motion == ReducedMotionChoice::On);

    navigate_row(ctrl, "a11y.bold_text", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.accessibility().bold_text);
    CHECK(ctrl.active_theme().typography.bold_text);

    navigate_row(ctrl, "a11y.message_duration", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.accessibility().message_duration_sec == 15);

    navigate_row(ctrl, "a11y.confirm_mode", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.accessibility().confirm_mode == ConfirmMode::Hold);

    navigate_row(ctrl, "a11y.one_handed", hs);
    tap_key(ctrl, PhysicalKey::ArrowRight, hs);
    CHECK(ctrl.accessibility().one_handed == OneHandedPreset::LeftHandKeyboard);
    CHECK(ann.pending_count() > 0u);

    // Verify sparse persistence round-trip into a fresh controller.
    CHECK(!fake.settings[kSettingA11yReducedMotion].empty());
    CHECK(!fake.settings[kSettingA11yBoldText].empty());
    CHECK(fake.settings[kSettingA11yMessageDuration] == "15");
    CHECK(!fake.settings[kSettingA11yConfirmMode].empty());
    CHECK(!fake.settings[kSettingA11yOneHanded].empty());

    ThemeSettingsController loaded;
    loaded.configure(cfg);
    loaded.load_from_host(hs);
    CHECK(loaded.accessibility().reduced_motion == ReducedMotionChoice::On);
    CHECK(loaded.accessibility().bold_text);
    CHECK(loaded.accessibility().message_duration_sec == 15);
    CHECK(loaded.accessibility().confirm_mode == ConfirmMode::Hold);
    CHECK(loaded.accessibility().one_handed == OneHandedPreset::LeftHandKeyboard);

    // Reset all restores default accessibility settings and clears sparse keys.
    CHECK(ctrl.reset_all_to_default(hs));
    CHECK(ctrl.accessibility().reduced_motion == ReducedMotionChoice::System);
    CHECK(!ctrl.accessibility().bold_text);
    CHECK(ctrl.accessibility().message_duration_sec == kDefaultMessageDurationSec);
    CHECK(ctrl.accessibility().confirm_mode == ConfirmMode::PressTwice);
    CHECK(ctrl.accessibility().one_handed == OneHandedPreset::Standard);
}

void test_copilot_review_regressions() {
    // 1. Danger tone without risky=true is announced in plain-text focus descriptions.
    MenuRow danger_only;
    danger_only.id = "danger_only";
    danger_only.label = "Delete save";
    danger_only.tone = MenuRowTone::Danger;
    danger_only.risky = false;
    const std::string danger_desc = describe_menu_row_plain_text(danger_only, 0, 1);
    CHECK(danger_desc.find("risky") != std::string::npos);

    // 2 & 3. Chat toast duration override extends 10s chat toasts to 20s and deduplicates recent/announcer entries.
    ChatController chat;
    chat.push_system_message("Chat hello", MessageKind::Info, 0.0f, true);
    HudController hud;
    AccessibilityAnnouncer ann;
    hud.set_announcer(&ann);
    hud.set_message_duration_sec(20.0f);
    OverlayHostSnapshot snap;
    snap.hud.toasts.push_back(make_toast("Snap hello", MessageKind::Alert, 0.0f, 10.0f));
    const OverlayFrameState f1 = hud.build_frame(snap, 1280, 720, 100, 15.0f, false, &chat);
    CHECK(f1.toasts.size() == 2u);
    CHECK(hud.recent_messages().size() == 2u);
    CHECK(ann.pending_count() == 2u);
    // Repeated build_frame with advancing time must not duplicate either toast.
    const OverlayFrameState f2 = hud.build_frame(snap, 1280, 720, 100, 15.5f, false, &chat);
    CHECK(f2.toasts.size() == 2u);
    CHECK(hud.recent_messages().size() == 2u);
    CHECK(ann.pending_count() == 2u);

    // Clearing the snapshot toast and showing it again later records it once more.
    OverlayHostSnapshot empty_snap;
    (void)hud.build_frame(empty_snap, 1280, 720, 100, 16.0f, false, &chat);
    (void)hud.build_frame(snap, 1280, 720, 100, 16.5f, false, &chat);
    CHECK(hud.recent_messages().size() == 3u);

    // 4. Reduced motion omits shrinking toast progress bar so advancing toast.age_sec yields identical draw lists.
    OverlayFrameState t_early;
    t_early.screen_w = 1280;
    t_early.screen_h = 720;
    t_early.accessibility.reduced_motion = true;
    t_early.toasts.push_back(make_toast("Static toast", MessageKind::Info, 0.5f, 10.0f));
    OverlayFrameState t_late = t_early;
    t_late.toasts.front().age_sec = 5.0f;
    CHECK(format_draw_list(build_overlay_draw_list(t_early, default_theme())) ==
          format_draw_list(build_overlay_draw_list(t_late, default_theme())));

    // 5. Pills preserve danger and unavailable cues alongside value_text.
    OverlayFrameState pill_frame;
    pill_frame.screen_w = 1280;
    pill_frame.screen_h = 720;
    pill_frame.quick_menu.open = true;
    pill_frame.quick_menu.title = "Pills";
    MenuRow danger_val;
    danger_val.id = "dv";
    danger_val.label = "Fire mode";
    danger_val.value_text = "On";
    danger_val.tone = MenuRowTone::Danger;
    MenuRow dis_val;
    dis_val.id = "xv";
    dis_val.label = "Locked mode";
    dis_val.value_text = "Off";
    dis_val.disabled = true;
    pill_frame.quick_menu.rows = {danger_val, dis_val};
    const DrawList pill_dl = build_overlay_draw_list(pill_frame, default_theme());
    std::string pill_text;
    for (const DrawCommand& cmd : pill_dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "menu_pill") {
            pill_text += cmd.text;
            pill_text += '\n';
        }
    }
    CHECK(pill_text.find("[!] On") != std::string::npos);
    CHECK(pill_text.find("Off | Unavailable") != std::string::npos);

    // 6. High-contrast preset draws hotkey strip and custom panel surfaces at alpha_scale 1.0.
    OverlayFrameState hc_frame;
    hc_frame.screen_w = 1280;
    hc_frame.screen_h = 720;
    hc_frame.accessibility.high_visibility_focus = true;
    hc_frame.mode_panel.visible = true;
    hc_frame.mode_panel.hotkey_strip = "F2 Menu";
    CustomHudPanel cp;
    cp.id = "cp";
    cp.visible = true;
    cp.title = "Stats";
    cp.subtitle = "Solid";
    hc_frame.custom_panels.push_back(cp);
    const DrawList hc_dl = build_overlay_draw_list(hc_frame, high_contrast_theme());
    bool saw_hotkey = false;
    bool saw_custom = false;
    for (const DrawCommand& cmd : hc_dl.commands) {
        if (cmd.kind == DrawCommandKind::FillRect && cmd.role == "hotkey_strip") {
            saw_hotkey = true;
            CHECK(std::fabs(cmd.color.alpha_scale - 1.0f) < 0.001f);
        }
        if (cmd.kind == DrawCommandKind::FillRect && cmd.role == "custom_panel" &&
            (cmd.color.token == ColorToken::SurfacePanel || cmd.color.token == ColorToken::SurfaceHeader ||
             cmd.color.token == ColorToken::SurfaceCard)) {
            saw_custom = true;
            CHECK(std::fabs(cmd.color.alpha_scale - 1.0f) < 0.001f);
        }
    }
    CHECK(saw_hotkey && saw_custom);

    // 7. Out-of-range quick_menu.selected_index returns empty focus description (no clamping to row 0).
    OverlayFrameState no_focus;
    no_focus.quick_menu.open = true;
    no_focus.quick_menu.rows.push_back(danger_only);
    no_focus.quick_menu.selected_index = -1;
    CHECK(describe_frame_focus_plain_text(no_focus).empty());
    no_focus.quick_menu.selected_index = 5;
    CHECK(describe_frame_focus_plain_text(no_focus).empty());
    OverlayFrameState no_focus_items;
    no_focus_items.quick_menu.open = true;
    no_focus_items.quick_menu.items.push_back("Legacy item");
    no_focus_items.quick_menu.selected_index = -1;
    CHECK(describe_frame_focus_plain_text(no_focus_items).empty());

    // 8. Switching confirm_mode from Hold to PressTwice while armed cancels hold instead of dispatching immediately.
    QuickMenuController switch_qm;
    QuickMenuOptions hold_opts;
    hold_opts.confirm_mode = ConfirmMode::Hold;
    hold_opts.confirm_hold_sec = 1.0f;
    switch_qm.set_options(hold_opts);
    OverlayHostSnapshot sw_snap;
    sw_snap.session.is_host = true;
    PlayerEntry p2;
    p2.id = "p2";
    p2.name = "Riley";
    sw_snap.session.players.push_back(p2);
    MenuTab sw_tab;
    sw_tab.id = "room";
    sw_tab.label = "Room";
    MenuRow sw_row;
    sw_row.id = "reset";
    sw_row.label = "Reset match";
    sw_row.needs_confirm = true;
    sw_tab.rows.push_back(sw_row);
    sw_snap.tabs.push_back(sw_tab);
    FakeHost sw_host;
    switch_qm.set_open(true);
    switch_qm.sync_state(sw_snap, nullptr);
    const ProcessedInput sw_press = make_triggered(UiAction::Pick);
    const ProcessedInput sw_up = make_triggered(UiAction::Up);
    for (int i = 0; i < 8 && switch_qm.selected_row_id() != "reset"; ++i) {
        (void)switch_qm.handle_processed_input(sw_up, false, 0.016f, sw_snap, sw_host);
    }
    CHECK(switch_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, sw_host).confirm_armed);
    QuickMenuOptions press_opts = hold_opts;
    press_opts.confirm_mode = ConfirmMode::PressTwice;
    switch_qm.set_options(press_opts);
    CHECK(!switch_qm.confirm_armed());
    const QuickMenuStepResult sw_after = switch_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, sw_host);
    CHECK(!sw_after.action_dispatched && sw_after.confirm_armed && sw_host.actions.empty());

    // Same transition in PlayerActions.
    switch_qm.set_options(hold_opts);
    switch_qm.open_players();
    switch_qm.sync_state(sw_snap, nullptr);
    (void)switch_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, sw_host);
    const ProcessedInput sw_idle;
    const ProcessedInput sw_down = make_triggered(UiAction::Down);
    (void)switch_qm.handle_processed_input(sw_idle, false, 0.016f, sw_snap, sw_host);
    (void)switch_qm.handle_processed_input(sw_down, false, 0.016f, sw_snap, sw_host);
    CHECK(switch_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, sw_host).confirm_armed);
    switch_qm.set_options(press_opts);
    CHECK(!switch_qm.confirm_armed());
    const QuickMenuStepResult pa_after = switch_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, sw_host);
    CHECK(!pa_after.action_dispatched && pa_after.confirm_armed && sw_host.actions.empty());

    // 9. High-contrast validator catches low-contrast disabled text and header accent text.
    Theme bad_disabled = high_contrast_theme();
    bad_disabled.set_color(ColorToken::TextDisabled, Color{40, 40, 40, 255});
    CHECK(!validate_high_contrast_theme(bad_disabled).empty());
    Theme bad_hdr_accent = high_contrast_theme();
    bad_hdr_accent.set_color(ColorToken::SurfaceHeader, Color{200, 220, 240, 255});
    CHECK(!validate_high_contrast_theme(bad_hdr_accent).empty());

    // 10. Incoming snapshot/chat messages are captured even when toasts are hidden or photo mode is on.
    HudController hidden_hud;
    AccessibilityAnnouncer hidden_ann;
    hidden_hud.set_announcer(&hidden_ann);
    hidden_hud.set_visibility(HudVisibility::photo_mode_preset());
    ChatController hidden_chat;
    hidden_chat.push_system_message("Photo chat", MessageKind::Info, 0.0f, true);
    OverlayHostSnapshot hidden_snap;
    hidden_snap.hud.toasts.push_back(make_toast("Photo snap", MessageKind::Alert, 0.0f, 10.0f));
    const OverlayFrameState photo_frame = hidden_hud.build_frame(hidden_snap, 1280, 720, 100, 1.0f, false, &hidden_chat);
    CHECK(photo_frame.toasts.empty());
    CHECK(hidden_hud.recent_messages().size() == 2u);
    CHECK(hidden_ann.pending_count() == 2u);

    // 11. Simultaneous duplicate snapshot toasts are both ingested once each.
    HudController dup_hud;
    OverlayHostSnapshot dup_snap;
    dup_snap.hud.toasts.push_back(make_toast("Same line", MessageKind::Info, 0.0f, 10.0f));
    (void)dup_hud.build_frame(dup_snap, 1280, 720, 100, 1.0f);
    CHECK(dup_hud.recent_messages().size() == 1u);
    dup_snap.hud.toasts.push_back(make_toast("Same line", MessageKind::Info, 0.0f, 10.0f));
    (void)dup_hud.build_frame(dup_snap, 1280, 720, 100, 1.5f);
    CHECK(dup_hud.recent_messages().size() == 2u);
    (void)dup_hud.build_frame(dup_snap, 1280, 720, 100, 2.0f);
    CHECK(dup_hud.recent_messages().size() == 2u);

    // 12. Confirming + disabled row keeps both Confirm and Unavailable cues.
    OverlayFrameState cd_frame;
    cd_frame.screen_w = 1280;
    cd_frame.screen_h = 720;
    cd_frame.quick_menu.open = true;
    cd_frame.quick_menu.title = "Confirm";
    MenuRow cd_row;
    cd_row.id = "cd";
    cd_row.label = "Action";
    cd_row.confirming = true;
    cd_row.disabled = true;
    cd_frame.quick_menu.rows.push_back(cd_row);
    const DrawList cd_dl = build_overlay_draw_list(cd_frame, default_theme());
    std::string cd_text;
    for (const DrawCommand& cmd : cd_dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "menu_pill") cd_text += cmd.text;
    }
    CHECK(cd_text.find("Confirm | Unavailable") != std::string::npos);

    // 13. Unselected disabled radial item renders an Unavailable badge; rules_popup and custom_panel reuse pill cues.
    OverlayFrameState cue_frame;
    cue_frame.screen_w = 1280;
    cue_frame.screen_h = 720;
    cue_frame.radial_wheel.open = true;
    cue_frame.radial_wheel.selected_index = 0;
    RadialWheelItem active_item;
    active_item.id = "a";
    active_item.label = "Sword";
    RadialWheelItem locked_item;
    locked_item.id = "b";
    locked_item.label = "Bow";
    locked_item.disabled = true;
    cue_frame.radial_wheel.items = {active_item, locked_item};
    const DrawList rad_dl = build_overlay_draw_list(cue_frame, default_theme());
    bool saw_rad_unavail = false;
    for (const DrawCommand& cmd : rad_dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "radial_slice_badge" &&
            cmd.text.find("Unavailable") != std::string::npos) {
            saw_rad_unavail = true;
        }
    }
    CHECK(saw_rad_unavail);

    OverlayFrameState pc_frame;
    pc_frame.screen_w = 1280;
    pc_frame.screen_h = 720;
    pc_frame.rules_popup.visible = true;
    pc_frame.rules_popup.title = "Rules";
    MenuRow r_danger;
    r_danger.id = "rd";
    r_danger.label = "Hazard";
    r_danger.tone = MenuRowTone::Danger;
    MenuRow r_dis;
    r_dis.id = "rx";
    r_dis.label = "Locked";
    r_dis.disabled = true;
    pc_frame.rules_popup.rows = {r_danger, r_dis};
    CustomHudPanel cp_cue;
    cp_cue.id = "cpc";
    cp_cue.visible = true;
    cp_cue.title = "Panel";
    cp_cue.rows = {r_danger, r_dis};
    pc_frame.custom_panels.push_back(cp_cue);
    const DrawList pc_dl = build_overlay_draw_list(pc_frame, default_theme());
    std::string rp_text, cp_text;
    for (const DrawCommand& cmd : pc_dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "rules_popup_row") rp_text += cmd.text + '\n';
        if (cmd.kind == DrawCommandKind::TextRun && cmd.role == "custom_panel_row") cp_text += cmd.text + '\n';
    }
    CHECK(rp_text.find("[!]") != std::string::npos && rp_text.find("Unavailable") != std::string::npos);
    CHECK(cp_text.find("[!]") != std::string::npos && cp_text.find("Unavailable") != std::string::npos);

    // 14. High-contrast validator checks BorderFocus against SurfaceInput.
    Theme bad_focus_input = high_contrast_theme();
    bad_focus_input.set_color(ColorToken::BorderFocus, Color{40, 40, 40, 255});
    bool saw_focus_input = false;
    for (const HighContrastIssue& iss : validate_high_contrast_theme(bad_focus_input)) {
        if (iss.key == "border.focus on surface.input") saw_focus_input = true;
    }
    CHECK(saw_focus_input);

    // 15. Stalled frames (dt >= 0.5s) and capture interruption cancel hold-to-confirm in Tabs and PlayerActions.
    QuickMenuController stall_qm;
    QuickMenuOptions stall_opts;
    stall_opts.confirm_mode = ConfirmMode::Hold;
    stall_opts.confirm_hold_sec = 0.5f;
    stall_qm.set_options(stall_opts);
    FakeHost stall_host;
    stall_qm.set_open(true);
    stall_qm.sync_state(sw_snap, nullptr);
    for (int i = 0; i < 8 && stall_qm.selected_row_id() != "reset"; ++i) {
        (void)stall_qm.handle_processed_input(sw_up, false, 0.016f, sw_snap, stall_host);
    }
    ProcessedInput stop_input;
    stop_input.stop_capture_reason_focus_or_menu = true;

    // Tabs stall
    CHECK(stall_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, stall_host).confirm_armed);
    const QuickMenuStepResult tab_stall = stall_qm.handle_processed_input(sw_idle, true, 0.6f, sw_snap, stall_host);
    CHECK(!tab_stall.action_dispatched && !stall_qm.confirm_armed() && stall_host.actions.empty());
    // Tabs capture stop
    CHECK(stall_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, stall_host).confirm_armed);
    const QuickMenuStepResult tab_stop = stall_qm.handle_processed_input(stop_input, true, 0.1f, sw_snap, stall_host);
    CHECK(!tab_stop.action_dispatched && !stall_qm.confirm_armed() && stall_host.actions.empty());

    // PlayerActions stall & capture stop
    stall_qm.open_players();
    stall_qm.sync_state(sw_snap, nullptr);
    (void)stall_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, stall_host);
    (void)stall_qm.handle_processed_input(sw_idle, false, 0.016f, sw_snap, stall_host);
    (void)stall_qm.handle_processed_input(sw_down, false, 0.016f, sw_snap, stall_host);
    CHECK(stall_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, stall_host).confirm_armed);
    const QuickMenuStepResult pa_stall = stall_qm.handle_processed_input(sw_idle, true, 0.6f, sw_snap, stall_host);
    CHECK(!pa_stall.action_dispatched && !stall_qm.confirm_armed() && stall_host.actions.empty());
    CHECK(stall_qm.handle_processed_input(sw_press, true, 0.016f, sw_snap, stall_host).confirm_armed);
    const QuickMenuStepResult pa_stop = stall_qm.handle_processed_input(stop_input, true, 0.1f, sw_snap, stall_host);
    CHECK(!pa_stop.action_dispatched && !stall_qm.confirm_armed() && stall_host.actions.empty());
}

} // namespace

int main() {
    test_high_contrast_and_focus_ring();
    test_grayscale_and_non_color_cues();
    test_colorblindness_simulation();
    test_reduced_motion_and_flash_cap();
    test_message_duration_and_recent_messages();
    test_bold_and_large_text_bounds();
    test_hold_to_confirm_mode();
    test_announcer_and_plain_text();
    test_one_handed_bindings_and_help();
    test_theme_settings_accessibility_tab_and_persistence();
    test_copilot_review_regressions();
    return failures == 0 ? 0 : 1;
}
