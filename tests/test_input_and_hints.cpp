#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/theme.h"

#include <map>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

struct NoopHost : IOverlayHost {
    int count = 0;
    ActionStatus dispatch(const OverlayAction& action) override {
        ++count;
        return ActionStatus{action.request_id, action.action_id, ActionResultState::Succeeded, "OK", {}};
    }
};

OverlayHostSnapshot make_nav_snapshot() {
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Connected;
    snap.session.is_host = true;
    MenuTab t1;
    t1.id = "t1";
    t1.label = "Play";
    t1.rows = {
        MenuRow{"r1", "One", "", "", "", "", MenuRowTone::None, false, false, false, false, false, "", "a1", "", "",
                false},
        MenuRow{"r2", "Two", "", "", "", "", MenuRowTone::None, false, false, false, false, false, "", "a2", "", "",
                false},
    };
    MenuTab t2;
    t2.id = "t2";
    t2.label = "Match";
    t2.rows = {
        MenuRow{"r3", "Three", "", "", "", "", MenuRowTone::None, false, false, false, false, false, "", "a3", "", "",
                false},
    };
    snap.tabs = {t1, t2};
    return snap;
}

void drive_bridge(const ProcessedInput& in, const OverlayHostSnapshot& snap, OverlayHostBridge& bridge,
                  NoopHost& host) {
    if (in.is_triggered(UiAction::Down)) bridge.move_selection(1, snap);
    if (in.is_triggered(UiAction::Up)) bridge.move_selection(-1, snap);
    if (in.is_triggered(UiAction::NextTab)) bridge.select_tab(bridge.active_tab_index() + 1, snap);
    if (in.is_triggered(UiAction::PrevTab)) bridge.select_tab(bridge.active_tab_index() - 1, snap);
    if (in.is_triggered(UiAction::Pick)) (void)bridge.activate_selected(snap, host);
    if (in.is_triggered(UiAction::Back)) bridge.set_menu_open(false);
}

} // namespace

static void test_keyboard_mouse_and_controller_navigation() {
    const OverlayHostSnapshot snap = make_nav_snapshot();
    const InputBindings bindings = InputBindings::default_bindings();

    // Keyboard-only
    {
        OverlayHostBridge bridge;
        NoopHost host;
        InputProcessor proc;
        bridge.set_menu_open(true);

        InputFrame f;
        f.dt_sec = 0.016f;
        (void)proc.process(f, true, false, bindings); // panel opens with no keys down
        f.keys.set(PhysicalKey::ArrowDown, true);
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(bridge.selected_row_index() == 1);

        f.keys.clear();
        f.keys.set(PhysicalKey::BracketRight, true);
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(bridge.active_tab_index() == 1);

        f.keys.clear();
        f.keys.set(PhysicalKey::Enter, true);
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(host.count == 1);
    }

    // Mouse-only
    {
        OverlayHostBridge bridge;
        NoopHost host;
        InputProcessor proc;
        bridge.set_menu_open(true);

        InputFrame f;
        f.dt_sec = 0.016f;
        f.mouse.scroll = 1;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(bridge.selected_row_index() == 1);

        f.mouse.scroll = 0;
        f.mouse.clicked = true;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(host.count == 1);

        f.mouse.clicked = false;
        f.mouse.cancelled = true;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(!bridge.menu_open());
    }

    // Controller-only
    {
        OverlayHostBridge bridge;
        NoopHost host;
        InputProcessor proc;
        bridge.set_menu_open(true);

        InputFrame f;
        f.dt_sec = 0.016f;
        (void)proc.process(f, true, false, bindings); // panel opens with no buttons down
        f.pad_buttons = kPadDown;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(bridge.selected_row_index() == 1);

        f.pad_buttons = kPadRB;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(bridge.active_tab_index() == 1);

        f.pad_buttons = kPadA;
        drive_bridge(proc.process(f, true, false, bindings), snap, bridge, host);
        CHECK(host.count == 1);
    }
}

static void test_input_gate_open_close_focus_and_stall() {
    InputGate gate;
    KeyStateSet raw;

    // KeyW held BEFORE panel opens keeps reaching the game.
    raw.set(PhysicalKey::KeyW, true);
    CHECK(gate.filter_for_game(false, true, false, 0.016f, raw).down(PhysicalKey::KeyW));

    // Panel opens; Space pressed while open is hidden, KeyW stays passed through.
    raw.set(PhysicalKey::Space, true);
    KeyStateSet to_game = gate.filter_for_game(true, true, false, 0.016f, raw);
    CHECK(to_game.down(PhysicalKey::KeyW));
    CHECK(!to_game.down(PhysicalKey::Space));

    // Panel closes while Space is still held: Space stays hidden until released.
    to_game = gate.filter_for_game(false, true, false, 0.016f, raw);
    CHECK(!to_game.down(PhysicalKey::Space));
    CHECK(to_game.down(PhysicalKey::KeyW));

    // Release reaches the game cleanly, then a fresh press works.
    raw.set(PhysicalKey::Space, false);
    CHECK(!gate.filter_for_game(false, true, false, 0.016f, raw).down(PhysicalKey::Space));
    raw.set(PhysicalKey::Space, true);
    CHECK(gate.filter_for_game(false, true, false, 0.016f, raw).down(PhysicalKey::Space));

    // Focus loss, game menu, and frame stall stop hiding new presses immediately.
    raw.clear();
    (void)gate.filter_for_game(true, true, false, 0.016f, raw);
    raw.set(PhysicalKey::KeyE, true);
    CHECK(gate.filter_for_game(true, false, false, 0.016f, raw).down(PhysicalKey::KeyE));

    raw.clear();
    (void)gate.filter_for_game(true, true, false, 0.016f, raw);
    raw.set(PhysicalKey::KeyQ, true);
    CHECK(gate.filter_for_game(true, true, true, 0.016f, raw).down(PhysicalKey::KeyQ));

    raw.clear();
    (void)gate.filter_for_game(true, true, false, 0.016f, raw);
    raw.set(PhysicalKey::KeyR, true);
    CHECK(gate.filter_for_game(true, true, false, 0.6f, raw).down(PhysicalKey::KeyR));
}

static void test_open_latch_repeat_and_rebind() {
    InputBindings bindings = InputBindings::default_bindings();
    bindings.apply_manifest_keys(std::map<std::string, std::string>{{"quick_menu", "F8"}});
    CHECK(bindings.primary_keyboard_label(UiAction::ToggleQuickMenu) == "F8");

    InputProcessor proc;
    InputFrame f;
    f.dt_sec = 0.016f;
    // Key already down when panel opens must be ignored until released.
    f.keys.set(PhysicalKey::ArrowDown, true);
    f.keys.set(PhysicalKey::F8, true);
    ProcessedInput p0 = proc.process(f, true, false, bindings);
    CHECK(!p0.is_triggered(UiAction::Down));
    CHECK(!p0.is_triggered(UiAction::ToggleQuickMenu));

    // Release and press again triggers normally, then repeats after initial delay.
    f.keys.clear();
    (void)proc.process(f, true, false, bindings);
    f.keys.set(PhysicalKey::ArrowDown, true);
    CHECK(proc.process(f, true, false, bindings).is_triggered(UiAction::Down));

    int repeats = 0;
    f.dt_sec = 0.05f;
    for (int i = 0; i < 12; ++i) {
        if (proc.process(f, true, false, bindings).is_triggered(UiAction::Down)) ++repeats;
    }
    CHECK(repeats >= 2);
}

static void test_utf8_text_paste_and_fallback() {
    const InputBindings bindings = InputBindings::default_bindings();
    InputProcessor proc;

    // German and French OS-translated text passes through untouched even while holding W/A/S/D keys.
    InputFrame f;
    f.dt_sec = 0.016f;
    f.text_from_os = true;
    f.utf8_text = "J\xC3\xBCrgen & Zo\xC3\xAB \xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F \xC3\xA9\xC3\xA8\xC3\xAA\xC3\xA7";
    f.keys.set(PhysicalKey::KeyW, true);
    const ProcessedInput out = proc.process(f, true, true, bindings);
    CHECK(out.typed_utf8 == f.utf8_text);
    CHECK(!out.is_triggered(UiAction::Up)); // Typing W does not navigate!

    std::string field = out.typed_utf8;
    erase_last_utf8_codepoint(field);
    CHECK(field.back() != static_cast<char>(0xC3)); // Whole codepoint removed

    // Paste via Ctrl+V sanitizes control characters and newlines.
    InputFrame pf;
    pf.dt_sec = 0.016f;
    pf.keys.set(PhysicalKey::ControlLeft, true);
    pf.keys.set(PhysicalKey::KeyV, true);
    pf.pasted_utf8 = "hi\nthere\t!\x01";
    const ProcessedInput pasted = proc.process(pf, true, true, bindings);
    CHECK(pasted.paste_triggered);
    CHECK(pasted.pasted_utf8 == "hi there !");

    // Explicit US-layout fallback works when OS text is absent.
    InputFrame fb;
    fb.dt_sec = 0.016f;
    fb.allow_us_fallback = true;
    fb.text_from_os = false;
    fb.keys.clear();
    (void)proc.process(fb, true, true, bindings);
    fb.keys.set(PhysicalKey::ShiftLeft, true);
    fb.keys.set(PhysicalKey::KeyA, true);
    CHECK(proc.process(fb, true, true, bindings).typed_utf8 == "A");
}

static void test_hints_device_switch_and_glyphs() {
    HintDeviceTracker tracker;
    InputBindings bindings = InputBindings::default_bindings();
    bindings.apply_manifest_keys(std::map<std::string, std::string>{{"quick_menu", "F8"}});

    // Stick drift and tiny mouse jitter do NOT switch device.
    InputFrame drift;
    drift.stick_lx = 12000;
    drift.stick_ly = -15000;
    CHECK(tracker.update(drift) == InputDevice::KeyboardMouse);

    InputFrame pad;
    pad.pad_buttons = kPadA;
    CHECK(tracker.update(pad) == InputDevice::Gamepad); // Switches in 1 frame!

    InputFrame jitter;
    jitter.mouse.dx = 1.0f;
    jitter.mouse.dy = 1.0f;
    CHECK(tracker.update(jitter) == InputDevice::Gamepad);

    const std::string de_tmpl = "{pick} Beitreten  {back} Schliessen  {quick_menu} Menue";
    CHECK(format_hint_template(de_tmpl, InputDevice::KeyboardMouse, GamepadStyle::Xbox, bindings) ==
          "[Enter] Beitreten  [Esc] Schliessen  [F8] Menue");
    CHECK(format_hint_template(de_tmpl, InputDevice::Gamepad, GamepadStyle::Xbox, bindings) ==
          "[A] Beitreten  [B] Schliessen  [LS+RS] Menue");
    CHECK(format_hint_template(de_tmpl, InputDevice::Gamepad, GamepadStyle::PlayStation, bindings) ==
          "[Cross] Beitreten  [Circle] Schliessen  [L3+R3] Menue");
    CHECK(format_hint_template(de_tmpl, InputDevice::Gamepad, GamepadStyle::Nintendo, bindings) ==
          "[A] Beitreten  [B] Schliessen  [L3+R3] Menue");
    CHECK(format_hint_template(de_tmpl, InputDevice::Gamepad, GamepadStyle::SteamDeck, bindings) ==
          "[A] Beitreten  [B] Schliessen  [L3+R3] Menue");

    // Draw vector button glyph into a DrawList and verify non-empty bounds.
    DrawList list;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    const Theme theme = default_theme();
    const TextMeasurer measurer{};
    draw_button_glyph(list, Rect{20.0f, 20.0f, 36.0f, 24.0f},
                      glyph_for_placeholder("extra", InputDevice::Gamepad, GamepadStyle::PlayStation, bindings),
                      theme, 12.0f, 1.0f, measurer);
    CHECK(!list.commands.empty());

    // Switch back to KB/mouse in 1 frame.
    InputFrame kb;
    kb.keys.set(PhysicalKey::Escape, true);
    CHECK(tracker.update(kb) == InputDevice::KeyboardMouse);
}

static void test_multipage_screen_keyboard() {
    ScreenKeyboard kb;
    CHECK(!kb.should_show_on_screen(InputDevice::KeyboardMouse));
    CHECK(kb.should_show_on_screen(InputDevice::Gamepad));

    // Accents page emits UTF-8 German 'ä' at (row 1, col 0).
    kb.set_page(KeyboardPage::Accents);
    const ScreenKeyboard::Result acc = kb.tick(kPadA, 0, 0.05f);
    CHECK(acc.text == "\xC3\xA4");
    CHECK(acc.typed == '\0');

    // Symbols page cycles cleanly with LB/RB.
    kb.set_page(KeyboardPage::Symbols);
    CHECK(kb.tick(kPadA, 0, 0.05f).text == "-");
    (void)kb.tick(kPadRB, 0, 0.05f);
    CHECK(kb.page() == KeyboardPage::Accents);

    // RoomCode layout uses uppercase only with no space bar.
    kb.set_field_kind(KeyboardFieldKind::RoomCode);
    CHECK(kb.lines().size() == 5u);
    CHECK(kb.tick(kPadA, 0, 0.05f).text == "Q");
    CHECK(kb.tick(kPadY, 0, 0.05f).text.empty());

    // Address layout exposes colon and slash.
    kb.set_field_kind(KeyboardFieldKind::Address);
    CHECK(kb.lines()[2].find(":") != std::string::npos);

    // Password layout masks UTF-8 display text and toggles reveal.
    kb.set_field_kind(KeyboardFieldKind::Password);
    CHECK(kb.format_field_display("ab\xC3\xA4") == "***");
    kb.set_reveal_password(true);
    CHECK(kb.format_field_display("ab\xC3\xA4") == "ab\xC3\xA4");

    // Steam Deck system keyboard deferral.
    kb.set_field_kind(KeyboardFieldKind::Text, true);
    CHECK(!kb.should_show_on_screen(InputDevice::Gamepad));
    CHECK(kb.should_request_system_keyboard(InputDevice::Gamepad));
    CHECK(kb.tick(kPadA, 0, 0.05f).request_system_keyboard);
}

int main() {
    test_keyboard_mouse_and_controller_navigation();
    test_input_gate_open_close_focus_and_stall();
    test_open_latch_repeat_and_rebind();
    test_utf8_text_paste_and_fallback();
    test_hints_device_switch_and_glyphs();
    test_multipage_screen_keyboard();
    return failures == 0 ? 0 : 1;
}
