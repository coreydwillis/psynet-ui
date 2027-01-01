#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/quick_menu.h"
#include "psynet_ui/radial_wheel.h"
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

    psynet_ui::ActionStatus dispatch(const psynet_ui::OverlayAction& action) override {
        received.push_back(action);
        psynet_ui::ActionStatus st;
        st.request_id = action.request_id;
        st.action_id = action.action_id;
        st.state = psynet_ui::ActionResultState::Succeeded;
        return st;
    }
};

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

psynet_ui::RadialWheelItem make_weapon(const std::string& id, const std::string& label, const std::string& badge = "",
                                       bool equipped = false, bool disabled = false,
                                       const std::string& disabled_reason = "", const std::string& subtitle = "",
                                       const std::string& action_id = "", const std::string& action_arg = "") {
    psynet_ui::RadialWheelItem item;
    item.id = id;
    item.label = label;
    item.badge = badge;
    item.equipped = equipped;
    item.disabled = disabled;
    item.disabled_reason = disabled_reason;
    item.subtitle = subtitle;
    item.action_id = action_id;
    item.action_arg = action_arg;
    return item;
}

std::vector<psynet_ui::RadialWheelItem> make_weapon_wheel() {
    return {
        make_weapon("pistol", "Sidearm", "12/36", true, false, "", "Reliable backup"),
        make_weapon("shotgun", "Shotgun", "8/24", false, false, "", "Close quarters"),
        make_weapon("rifle", "Rifle", "30/90", false, false, "", "Mid-range burst"),
        make_weapon("launcher", "Launcher", "0/0", false, true, "No ammo", "Heavy splash"),
        make_weapon("medkit", "Medkit", "x2", false, false, "", "Restore health"),
        make_weapon("flashlight", "Flashlight", "", false, false, "", "Light dark rooms"),
    };
}

bool draw_list_has_role(const psynet_ui::DrawList& dl, const std::string& role) {
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.role == role) return true;
    }
    return false;
}

psynet_ui::Rect first_role_rect(const psynet_ui::DrawList& dl, const std::string& role) {
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.role == role && cmd.kind == psynet_ui::DrawCommandKind::FillRect) {
            return cmd.rect;
        }
    }
    return psynet_ui::Rect{};
}

bool draw_list_inside_layout(const psynet_ui::DrawList& dl) {
    constexpr float kEps = 1.5f;
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.kind == psynet_ui::DrawCommandKind::FillRect || cmd.kind == psynet_ui::DrawCommandKind::OutlineRect) {
            if (cmd.rect.x < -kEps || cmd.rect.y < -kEps || cmd.rect.right() > dl.layout_w + kEps ||
                cmd.rect.bottom() > dl.layout_h + kEps) {
                return false;
            }
        } else if (cmd.kind == psynet_ui::DrawCommandKind::FillCircle ||
                   cmd.kind == psynet_ui::DrawCommandKind::OutlineCircle) {
            if (cmd.x0 - cmd.radius < -kEps || cmd.y0 - cmd.radius < -kEps ||
                cmd.x0 + cmd.radius > dl.layout_w + kEps || cmd.y0 + cmd.radius > dl.layout_h + kEps) {
                return false;
            }
        }
    }
    return true;
}

psynet_ui::InputFrame idle_frame(float dt = 0.05f) {
    psynet_ui::InputFrame f;
    f.dt_sec = dt;
    return f;
}

void test_single_player_hold_weapon_wheel() {
    psynet_ui::StringCatalog tr;
    std::vector<psynet_ui::RadialWheelItem> weapons = make_weapon_wheel();

    psynet_ui::RadialWheelConfig cfg;
    cfg.wheel_id = "weapons";
    cfg.title = "Weapons";
    cfg.action_id = "weapon.equip";
    cfg.trigger_mode = psynet_ui::RadialWheelTriggerMode::HoldToSelect;
    cfg.preselect_equipped = true;
    cfg.show_slot_numbers = true;
    cfg.use_custom_accent = true;
    cfg.accent = psynet_ui::ModeHudAccent::Gold;

    psynet_ui::RadialWheelController wheel;
    wheel.set_strings(&tr);
    wheel.set_config(cfg);

    // 1. Hold trigger opens with equipped weapon (pistol) selected.
    auto r0 = wheel.handle_input(idle_frame(), true, weapons);
    CHECK(r0.open);
    CHECK(!r0.committed);
    CHECK(r0.selected_index == 0);
    CHECK(r0.selected_item_id == "pistol");
    CHECK(r0.hide_input_from_game);

    // 2. Relative mouse aim down-right selects Rifle (slot 2 at 120 degrees clockwise).
    psynet_ui::InputFrame f_aim = idle_frame();
    f_aim.mouse.dx = 45.0f;
    f_aim.mouse.dy = 26.0f;
    auto r_aim = wheel.handle_input(f_aim, true, weapons);
    CHECK(r_aim.open);
    CHECK(r_aim.selected_index == 2);
    CHECK(r_aim.selected_item_id == "rifle");

    // 3. Releasing trigger commits rifle and activates brief post-close release guard.
    psynet_ui::InputFrame f_rel = idle_frame(0.02f);
    f_rel.mouse.held = true;
    auto r_rel = wheel.handle_input(f_rel, false, weapons);
    CHECK(!r_rel.open);
    CHECK(r_rel.committed);
    CHECK(r_rel.committed_item_id == "rifle");
    CHECK(r_rel.committed_action_id == "weapon.equip");
    CHECK(r_rel.hide_input_from_game);

    // Releasing mouse clears the guard immediately.
    auto r_after = wheel.handle_input(idle_frame(0.02f), false, weapons);
    CHECK(!r_after.hide_input_from_game);

    // 4. Aiming at disabled item (launcher, slot 3 at bottom / 180 deg) never commits.
    wheel.handle_input(idle_frame(), true, weapons);
    psynet_ui::InputFrame f_down = idle_frame();
    f_down.mouse.dy = 50.0f;
    auto r_dis = wheel.handle_input(f_down, true, weapons);
    CHECK(r_dis.selected_index == 3);
    CHECK(r_dis.selected_item_id == "launcher");
    auto r_dis_rel = wheel.handle_input(idle_frame(), false, weapons);
    CHECK(!r_dis_rel.open);
    CHECK(!r_dis_rel.committed);
    CHECK(r_dis_rel.blocked_disabled);
    CHECK(r_dis_rel.cancelled);

    // 5. Pressing Esc cancels safely and latches until trigger is released.
    wheel.handle_input(idle_frame(), true, weapons);
    psynet_ui::InputFrame f_esc = idle_frame();
    f_esc.keys.set(psynet_ui::PhysicalKey::Escape, true);
    auto r_esc = wheel.handle_input(f_esc, true, weapons);
    CHECK(!r_esc.open);
    CHECK(r_esc.cancelled);
    CHECK(!r_esc.committed);
    // Holding trigger stays closed.
    auto r_still_held = wheel.handle_input(idle_frame(), true, weapons);
    CHECK(!r_still_held.open);
    // Release and press again reopens.
    wheel.handle_input(idle_frame(), false, weapons);
    auto r_reopen = wheel.handle_input(idle_frame(), true, weapons);
    CHECK(r_reopen.open);

    // 6. Focus loss and game_menu_open cancel safely without committing.
    psynet_ui::InputFrame f_blur = idle_frame();
    f_blur.focused = false;
    auto r_blur = wheel.handle_input(f_blur, true, weapons);
    CHECK(!r_blur.open && r_blur.cancelled && !r_blur.committed);
    wheel.handle_input(idle_frame(), false, weapons);

    wheel.handle_input(idle_frame(), true, weapons);
    psynet_ui::InputFrame f_menu = idle_frame();
    f_menu.game_menu_open = true;
    auto r_menu = wheel.handle_input(f_menu, true, weapons);
    CHECK(!r_menu.open && r_menu.cancelled && !r_menu.committed);
    wheel.handle_input(idle_frame(), false, weapons);

    // 7. Analog stick aiming (up = negative Y per pad_input.h) + deadzone check + gamepad footer glyphs.
    wheel.set_gamepad_style(psynet_ui::GamepadStyle::PlayStation);
    wheel.handle_input(idle_frame(), true, weapons);
    psynet_ui::InputFrame f_drift = idle_frame();
    f_drift.stick_lx = 3000;
    f_drift.stick_ly = 3000;
    CHECK(wheel.handle_input(f_drift, true, weapons).selected_index == 0);

    psynet_ui::InputFrame f_stick_down = idle_frame();
    f_stick_down.stick_ly = 28000; // straight down -> launcher (slot 3)
    CHECK(wheel.handle_input(f_stick_down, true, weapons).selected_index == 3);
    const auto ov_pad = wheel.build_overlay_state(weapons);
    CHECK(ov_pad.footer_hint.find("No ammo") != std::string::npos);
    CHECK(ov_pad.footer_hint.find("Circle") != std::string::npos);

    psynet_ui::InputFrame f_stick_left = idle_frame();
    f_stick_left.stick_lx = -28000;
    f_stick_left.stick_ly = -16000; // up-left -> flashlight (slot 5)
    CHECK(wheel.handle_input(f_stick_left, true, weapons).selected_index == 5);
    const auto ov_ok = wheel.build_overlay_state(weapons);
    CHECK(ov_ok.footer_hint.find("D-Pad") != std::string::npos);
}

void test_toggle_mode_number_keys_and_live_item_removal() {
    psynet_ui::StringCatalog tr;
    std::vector<psynet_ui::RadialWheelItem> weapons = make_weapon_wheel();

    psynet_ui::RadialWheelConfig cfg;
    cfg.trigger_mode = psynet_ui::RadialWheelTriggerMode::Toggle;
    cfg.preselect_equipped = true;

    psynet_ui::RadialWheelController wheel;
    wheel.set_strings(&tr);
    wheel.set_config(cfg);

    // Open with rising edge, keep closed when toggling again.
    CHECK(wheel.handle_input(idle_frame(), true, weapons).open);
    wheel.handle_input(idle_frame(), false, weapons);

    // Scroll forward -> shotgun, Right -> rifle.
    psynet_ui::InputFrame f_scroll = idle_frame();
    f_scroll.mouse.scroll = 1;
    CHECK(wheel.handle_input(f_scroll, false, weapons).selected_item_id == "shotgun");
    psynet_ui::InputFrame f_right = idle_frame();
    f_right.keys.set(psynet_ui::PhysicalKey::ArrowRight, true);
    CHECK(wheel.handle_input(f_right, false, weapons).selected_item_id == "rifle");
    wheel.handle_input(idle_frame(), false, weapons);

    // Dynamic item removal above selected item keeps selection locked to "rifle".
    weapons.erase(weapons.begin()); // remove pistol
    auto r_sync = wheel.handle_input(idle_frame(), false, weapons);
    CHECK(r_sync.selected_item_id == "rifle");
    CHECK(r_sync.selected_index == 1);

    // Removing the selected item itself clears selection (-1) so Pick cancels instead of committing a neighbor.
    weapons.erase(weapons.begin() + 1); // remove rifle
    auto r_cleared = wheel.handle_input(idle_frame(), false, weapons);
    CHECK(r_cleared.selected_index == -1);
    CHECK(r_cleared.selected_item_id.empty());
    psynet_ui::InputFrame f_pick = idle_frame();
    f_pick.keys.set(psynet_ui::PhysicalKey::Enter, true);
    auto r_cancel = wheel.handle_input(f_pick, false, weapons);
    CHECK(!r_cancel.open);
    CHECK(!r_cancel.committed);
    CHECK(r_cancel.cancelled);

    // Direct number keys 1..9: enabled commits immediately; disabled stays open and warns.
    weapons = make_weapon_wheel();
    wheel.handle_input(idle_frame(), false, weapons);
    wheel.handle_input(idle_frame(), true, weapons);
    wheel.handle_input(idle_frame(), false, weapons);

    psynet_ui::InputFrame f_d4 = idle_frame();
    f_d4.keys.set(psynet_ui::PhysicalKey::Digit4, true); // launcher (disabled)
    auto r_d4 = wheel.handle_input(f_d4, false, weapons);
    CHECK(r_d4.open);
    CHECK(!r_d4.committed);
    CHECK(r_d4.blocked_disabled);
    CHECK(r_d4.selected_item_id == "launcher");

    psynet_ui::InputFrame f_d3 = idle_frame();
    f_d3.keys.set(psynet_ui::PhysicalKey::Digit3, true); // rifle (enabled)
    auto r_d3 = wheel.handle_input(f_d3, false, weapons);
    CHECK(!r_d3.open);
    CHECK(r_d3.committed);
    CHECK(r_d3.committed_item_id == "rifle");
}

void test_multiplayer_host_dispatch_and_input_capture() {
    psynet_ui::StringCatalog tr;
    RecordingHost host;
    std::vector<psynet_ui::RadialWheelItem> emotes = {
        make_weapon("wave", "Wave", "", false, false, "", "Say hello", "emote.play", "wave"),
        make_weapon("cheer", "Cheer", "", false, false, "", "Celebrate", "emote.play", "cheer"),
    };

    psynet_ui::RadialWheelConfig cfg;
    cfg.trigger_mode = psynet_ui::RadialWheelTriggerMode::HoldToSelect;
    cfg.preselect_equipped = false;
    cfg.allow_center_cancel = false;

    psynet_ui::RadialWheelController wheel;
    wheel.set_strings(&tr);
    wheel.set_config(cfg);

    wheel.handle_input(idle_frame(), true, emotes, host);
    psynet_ui::OverlayFrameState frame;
    frame.radial_wheel = wheel.build_overlay_state(emotes);
    const auto cap_open = psynet_ui::compute_input_capture(frame);
    CHECK(cap_open.keyboard && cap_open.mouse && cap_open.controller && !cap_open.text_input);

    psynet_ui::InputFrame f_down = idle_frame();
    f_down.mouse.dy = 40.0f;
    wheel.handle_input(f_down, true, emotes, host);
    auto r_done = wheel.handle_input(idle_frame(), false, emotes, host);
    CHECK(r_done.committed);
    CHECK(host.received.size() == 1u);
    CHECK(host.received[0].kind == psynet_ui::OverlayActionKind::SelectWheelItem);
    CHECK(host.received[0].action_id == "emote.play");
    CHECK(host.received[0].target_id == "cheer");
    CHECK(host.received[0].arg == "cheer");

    frame.radial_wheel = wheel.build_overlay_state(emotes);
    const auto cap_closed = psynet_ui::compute_input_capture(frame);
    CHECK(!cap_closed.keyboard && !cap_closed.mouse && !cap_closed.controller && !cap_closed.text_input);
}

void test_single_player_quick_menu_and_custom_hud_panels() {
    psynet_ui::StringCatalog tr;
    psynet_ui::Theme theme = psynet_ui::default_theme();

    psynet_ui::OverlayHostSnapshot snap;
    snap.session.connection = psynet_ui::ConnectionState::Disconnected;
    psynet_ui::MenuTab loadout;
    loadout.id = "loadout";
    loadout.label = "Loadout";
    psynet_ui::MenuRow rw;
    rw.id = "primary";
    rw.label = "Primary weapon";
    rw.value_text = "Rifle";
    loadout.rows.push_back(rw);
    psynet_ui::MenuTab gameplay;
    gameplay.id = "gameplay";
    gameplay.label = "Gameplay";
    psynet_ui::MenuRow rg;
    rg.id = "difficulty";
    rg.label = "Difficulty";
    rg.value_text = "Hard";
    gameplay.rows.push_back(rg);
    snap.tabs = {loadout, gameplay};

    psynet_ui::QuickMenuController qm;
    qm.set_strings(&tr);
    psynet_ui::QuickMenuOptions opts = psynet_ui::QuickMenuOptions::single_player();
    opts.title_override = "Pause menu";
    qm.set_options(opts);
    qm.set_open(true);
    qm.sync_state(snap, nullptr);

    const auto tabs = qm.resolve_tabs(snap, nullptr);
    bool has_mp_tab = false;
    bool has_settings = false;
    for (const auto& t : tabs) {
        if (t.id == "room" || t.id == "invite" || t.id == "host") has_mp_tab = true;
        if (t.id == "settings") {
            has_settings = true;
            for (const auto& r : t.rows) {
                CHECK(r.id != "psynet.settings.rules_popup");
            }
        }
    }
    CHECK(!has_mp_tab);
    CHECK(has_settings);

    const auto sp_frame = qm.build_frame(snap, nullptr, 1280, 720);
    CHECK(sp_frame.status_line.empty());
    CHECK(sp_frame.quick_menu.title == "Pause menu");
    const auto sp_dl = psynet_ui::build_overlay_draw_list(sp_frame, theme, {}, &tr);
    CHECK(!draw_list_has_role(sp_dl, "status"));

    // CustomHudPanel mini-card works standalone with zero input capture, safe-zone avoidance, and photo mode.
    psynet_ui::CustomHudPanel weapon_card;
    weapon_card.id = "weapon_hud";
    weapon_card.visible = true;
    weapon_card.anchor = psynet_ui::CustomHudAnchor::BottomRight;
    weapon_card.accent = psynet_ui::ModeHudAccent::Gold;
    weapon_card.title = "Rifle";
    weapon_card.subtitle = "Burst fire";
    weapon_card.progress_fraction = 0.75f;
    weapon_card.progress_label = "30 / 40";
    psynet_ui::MenuRow ammo_row;
    ammo_row.id = "reserve";
    ammo_row.label = "Reserve";
    ammo_row.value_text = "90";
    ammo_row.tone = psynet_ui::MenuRowTone::Positive;
    weapon_card.rows.push_back(ammo_row);

    psynet_ui::OverlayFrameState hud_frame;
    hud_frame.screen_w = 1280;
    hud_frame.screen_h = 720;
    hud_frame.custom_panels.push_back(weapon_card);
    const auto cap = psynet_ui::compute_input_capture(hud_frame);
    CHECK(!cap.keyboard && !cap.mouse && !cap.controller && !cap.text_input);

    const auto hud_dl = psynet_ui::build_overlay_draw_list(hud_frame, theme, {}, &tr);
    CHECK(draw_list_has_role(hud_dl, "custom_panel"));
    CHECK(draw_list_has_role(hud_dl, "custom_panel_row"));

    // Safe zone covering the bottom-right pushes custom panel to a clear slot.
    hud_frame.safe_zones.zones.push_back(
        psynet_ui::SafeZone{"br_block", psynet_ui::SafeZoneKind::Custom, 0.5f, 0.5f, 0.5f, 0.5f});
    const auto moved_dl = psynet_ui::build_overlay_draw_list(hud_frame, theme, {}, &tr);
    const auto moved_rect = first_role_rect(moved_dl, "custom_panel");
    CHECK(!moved_rect.empty());
    CHECK(!hud_frame.safe_zones.overlaps_any(moved_rect, moved_dl.layout_w, moved_dl.layout_h));

    // Photo mode hides panel unless persist_in_photo_mode is true.
    hud_frame.safe_zones.zones.clear();
    hud_frame.mode_panel.photo_mode = true;
    CHECK(!draw_list_has_role(psynet_ui::build_overlay_draw_list(hud_frame, theme, {}, &tr), "custom_panel"));
    hud_frame.custom_panels[0].persist_in_photo_mode = true;
    CHECK(draw_list_has_role(psynet_ui::build_overlay_draw_list(hud_frame, theme, {}, &tr), "custom_panel"));

    // Sanitization strips control chars and redacts room codes across radial_wheel and custom_panels.
    psynet_ui::OverlayFrameState dirty;
    dirty.hide_room_codes = true;
    dirty.radial_wheel.open = true;
    dirty.radial_wheel.title = "Wheel\x07 Room: WHL001";
    dirty.radial_wheel.center_subtitle = "Room: CTR002";
    dirty.radial_wheel.footer_hint = "Room: FTR003";
    dirty.radial_wheel.items = {make_weapon("w1", "Item\x1b[31m Room: ITM004", "Room: BDG005", false, true,
                                            "Room: DIS006", "Room: SUB007")};
    dirty.radial_wheel.items[0].shortcut = "Room: SHC008";
    dirty.custom_panels.push_back(weapon_card);
    dirty.custom_panels[0].title = "Card\x07 Room: CRD009";
    dirty.custom_panels[0].subtitle = "Room: CSB010";
    dirty.custom_panels[0].progress_label = "Room: CPL011";
    dirty.custom_panels[0].progress_fraction = 2.5f;
    dirty.custom_panels[0].rows[0].label = "Row Room: CRL012";
    dirty.custom_panels[0].rows[0].value_text = "Room: CRV013";
    const auto clean = psynet_ui::sanitize_overlay_frame(dirty, psynet_ui::PrivacyOptions{true, false});
    CHECK(clean.radial_wheel.title.find("WHL001") == std::string::npos);
    CHECK(clean.radial_wheel.title.find('\x07') == std::string::npos);
    CHECK(clean.radial_wheel.center_subtitle.find("CTR002") == std::string::npos);
    CHECK(clean.radial_wheel.footer_hint.find("FTR003") == std::string::npos);
    CHECK(clean.radial_wheel.items[0].label.find("ITM004") == std::string::npos);
    CHECK(clean.radial_wheel.items[0].badge.find("BDG005") == std::string::npos);
    CHECK(clean.radial_wheel.items[0].disabled_reason.find("DIS006") == std::string::npos);
    CHECK(clean.radial_wheel.items[0].subtitle.find("SUB007") == std::string::npos);
    CHECK(clean.radial_wheel.items[0].shortcut.find("SHC008") == std::string::npos);
    CHECK(clean.custom_panels[0].title.find("CRD009") == std::string::npos);
    CHECK(clean.custom_panels[0].subtitle.find("CSB010") == std::string::npos);
    CHECK(clean.custom_panels[0].progress_label.find("CPL011") == std::string::npos);
    CHECK(clean.custom_panels[0].progress_fraction <= 1.0f);
    CHECK(clean.custom_panels[0].rows[0].label.find("CRL012") == std::string::npos);
    CHECK(clean.custom_panels[0].rows[0].value_text.find("CRV013") == std::string::npos);
}

void test_pseudolocale_layout_sweep() {
    psynet_ui::StringCatalog tr;
    CHECK(tr.load_locale_file(source_path("strings/qps-ploc.strings.json")).ok);
    tr.set_locale("qps-ploc");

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

    const int sizes[][2] = {{800, 600}, {1280, 720}, {1920, 1080}};
    const int scales[] = {50, 100, 150, 200};
    const int counts[] = {2, 4, 6, 8};
    const psynet_ui::CustomHudAnchor anchors[] = {
        psynet_ui::CustomHudAnchor::TopLeft,
        psynet_ui::CustomHudAnchor::TopRight,
        psynet_ui::CustomHudAnchor::BottomLeft,
        psynet_ui::CustomHudAnchor::BottomRight,
    };

    for (bool upper : {false, true}) {
        psynet_ui::Theme theme = psynet_ui::default_theme();
        theme.typography.uppercase_labels = upper;
        for (const auto& sz : sizes) {
            for (int scale : scales) {
                for (int cnt : counts) {
                    std::vector<psynet_ui::RadialWheelItem> items;
                    for (int i = 0; i < cnt; ++i) {
                        items.push_back(make_weapon("w" + std::to_string(i), "Wéápöñ " + std::to_string(i + 1),
                                                    "8/24", i == 0, i == cnt - 1, "Ñö ámmö"));
                    }
                    psynet_ui::RadialWheelController wheel;
                    wheel.set_strings(&tr);
                    wheel.open(items);
                    psynet_ui::OverlayFrameState f;
                    f.screen_w = sz[0];
                    f.screen_h = sz[1];
                    f.ui_scale_percent = scale;
                    f.radial_wheel = wheel.build_overlay_state(items);
                    CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(f, theme, measurer, &tr)));
                }

                psynet_ui::OverlayFrameState hf;
                hf.screen_w = sz[0];
                hf.screen_h = sz[1];
                hf.ui_scale_percent = scale;
                for (psynet_ui::CustomHudAnchor anchor : anchors) {
                    psynet_ui::CustomHudPanel cp;
                    cp.visible = true;
                    cp.anchor = anchor;
                    cp.title = "Géár štátüš";
                    cp.subtitle = "Šîñgłé płáyér çárd";
                    cp.progress_fraction = 0.6f;
                    cp.progress_label = "60%";
                    psynet_ui::MenuRow row;
                    row.label = "Çhárgéš";
                    row.value_text = "3/5";
                    cp.rows.push_back(row);
                    hf.custom_panels.push_back(cp);
                }
                CHECK(draw_list_inside_layout(psynet_ui::build_overlay_draw_list(hf, theme, measurer, &tr)));
            }
        }
    }
}

void test_wheel_caps_items_at_max() {
    psynet_ui::StringCatalog tr;
    std::vector<psynet_ui::RadialWheelItem> items;
    for (int i = 0; i < 20; ++i) {
        items.push_back(make_weapon("w" + std::to_string(i), "Weapon " + std::to_string(i), "", i == 18));
    }

    psynet_ui::RadialWheelConfig cfg;
    cfg.preselect_equipped = true;
    cfg.allow_center_cancel = false;

    psynet_ui::RadialWheelController wheel;
    wheel.set_strings(&tr);
    wheel.set_config(cfg);
    wheel.open(items);

    // Item 18 is past kMaxWheelItems (16), so open falls back to slot 0.
    CHECK(wheel.selected_index() == 0);
    CHECK(wheel.build_overlay_state(items).items.size() == psynet_ui::kMaxWheelItems);

    // Stepping backward wraps to slot 15 (kMaxWheelItems - 1), not slot 19.
    psynet_ui::InputFrame f_left = idle_frame();
    f_left.keys.set(psynet_ui::PhysicalKey::ArrowLeft, true);
    auto r_left = wheel.handle_input(f_left, false, items);
    CHECK(r_left.selected_index == static_cast<int>(psynet_ui::kMaxWheelItems) - 1);
    CHECK(r_left.selected_item_id == "w15");

    // Stepping forward wraps back to slot 0.
    psynet_ui::InputFrame f_right = idle_frame();
    f_right.keys.set(psynet_ui::PhysicalKey::ArrowRight, true);
    auto r_right = wheel.handle_input(f_right, false, items);
    CHECK(r_right.selected_index == 0);
    CHECK(r_right.selected_item_id == "w0");

    // Stepping back to slot 15 and shifting 4 new items ahead of it pushes w15 past kMaxWheelItems,
    // which clears selection via sync_items().
    wheel.handle_input(idle_frame(), false, items);
    auto r_back = wheel.handle_input(f_left, false, items);
    CHECK(r_back.selected_index == static_cast<int>(psynet_ui::kMaxWheelItems) - 1);
    CHECK(r_back.selected_item_id == "w15");
    for (int i = 0; i < 4; ++i) {
        items.insert(items.begin(), make_weapon("pre" + std::to_string(i), "Pre " + std::to_string(i)));
    }
    auto r_shifted = wheel.handle_input(idle_frame(), false, items);
    CHECK(r_shifted.selected_index == -1);
    CHECK(r_shifted.selected_item_id.empty());
    CHECK(wheel.build_overlay_state(items).selected_index == -1);
}

void test_custom_hud_fallback_corner_advances_cursor() {
    psynet_ui::StringCatalog tr;
    psynet_ui::Theme theme = psynet_ui::default_theme();

    psynet_ui::OverlayFrameState frame;
    frame.screen_w = 1280;
    frame.screen_h = 720;
    frame.safe_zones.zones.push_back(
        psynet_ui::SafeZone{"tl_block", psynet_ui::SafeZoneKind::Custom, 0.0f, 0.0f, 0.45f, 0.45f});

    psynet_ui::CustomHudPanel panel_a;
    panel_a.id = "panel_a";
    panel_a.visible = true;
    panel_a.anchor = psynet_ui::CustomHudAnchor::TopLeft;
    panel_a.title = "Panel A";
    panel_a.subtitle = "Displaced to top right";

    psynet_ui::CustomHudPanel panel_b;
    panel_b.id = "panel_b";
    panel_b.visible = true;
    panel_b.anchor = psynet_ui::CustomHudAnchor::TopRight;
    panel_b.title = "Panel B";
    panel_b.subtitle = "Stacks below panel A";

    frame.custom_panels = {panel_a, panel_b};

    const auto dl = psynet_ui::build_overlay_draw_list(frame, theme, {}, &tr);
    std::vector<psynet_ui::Rect> rects;
    for (const psynet_ui::DrawCommand& cmd : dl.commands) {
        if (cmd.kind == psynet_ui::DrawCommandKind::PushClip && cmd.role == "custom_panel") {
            rects.push_back(cmd.rect);
        }
    }
    CHECK(rects.size() == 2u);
    if (rects.size() == 2u) {
        CHECK(!frame.safe_zones.overlaps_any(rects[0], dl.layout_w, dl.layout_h));
        CHECK(!frame.safe_zones.overlaps_any(rects[1], dl.layout_w, dl.layout_h));
        const bool intersects = rects[0].x < rects[1].right() && rects[0].right() > rects[1].x &&
                                rects[0].y < rects[1].bottom() && rects[0].bottom() > rects[1].y;
        CHECK(!intersects);
    }
}

} // namespace

int main() {
    test_single_player_hold_weapon_wheel();
    test_toggle_mode_number_keys_and_live_item_removal();
    test_multiplayer_host_dispatch_and_input_capture();
    test_single_player_quick_menu_and_custom_hud_panels();
    test_pseudolocale_layout_sweep();
    test_wheel_caps_items_at_max();
    test_custom_hud_fallback_corner_advances_cursor();

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("test_radial_wheel_and_single_player: all checks passed\n");
    return 0;
}
