#include "check.h"

#include "psynet_ui/overlay_mouse.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <thread>
#include <vector>

using namespace psynet_ui;

static void test_pointer() {
    // Moving toward each slice from the center picks it, clockwise from the top
    constexpr float kTurn = 6.2831853f;
    for (int slot = 0; slot < 8; ++slot) {
        WheelPointer pointer;
        const float angle = kTurn * static_cast<float>(slot) / 8.0f;
        CHECK(pointer.move(std::sin(angle) * 40.0f, -std::cos(angle) * 40.0f, 8, (slot + 4) % 8) == slot);
    }
    WheelPointer pointer;
    CHECK(pointer.move(5.0f, 0.0f, 8, 6) == 6);     // a small nudge changes nothing
    CHECK(pointer.move(5000.0f, 0.0f, 8, 6) == 2);  // a fast flick
    CHECK(pointer.move(-120.0f, 0.0f, 8, 2) == 6);  // turns back at once
    CHECK(pointer.move(0.0f, 0.0f, 8, 3) == 3);     // still mouse keeps the keyboard's choice
}

struct DiEvent { // DIDEVICEOBJECTDATA on 32-bit Windows
    std::uint32_t offset, data, time, sequence, app_data;
};

static void test_windows() {
    OverlayMouse mouse;
    const std::vector<DiEvent> all{{0, 7, 0, 1, 0}, {4, static_cast<std::uint32_t>(-3), 0, 1, 0},
                                   {12, 0x80, 0, 2, 0}, {12, 0, 0, 3, 0}, {8, 120, 0, 4, 0}};
    auto events = all;
    const auto run = [&] {
        return filter_dinput_mouse_events(mouse, reinterpret_cast<std::uint8_t*>(events.data()), sizeof(DiEvent),
                                          static_cast<std::uint32_t>(events.size()));
    };
    CHECK(run() == 5); // closed: the game gets everything
    MouseInput in = mouse.take();
    CHECK(in.dx == 0.0f && !in.clicked);

    mouse.set_capturing(true);
    events = all;
    CHECK(run() == 1 && events[0].offset == 12 && events[0].data == 0); // only the release is left
    in = mouse.take();
    CHECK(in.dx == 7.0f && in.dy == -3.0f && in.clicked && !in.held);
    CHECK(!mouse.take().clicked);

    std::uint8_t keys[256] = {};
    KeyboardStateFilter filter;
    keys[17] = 0x80; // held before the wheel opened
    filter.apply(false, keys);
    keys[28] = 0x80; // pressed while it's open
    filter.apply(true, keys);
    CHECK(keys[17] == 0x80 && keys[28] == 0);
    keys[28] = 0x80; // still held after it closed
    filter.apply(false, keys);
    CHECK(keys[28] == 0);
    filter.apply(false, keys); // released
    keys[28] = 0x80;
    filter.apply(false, keys);
    CHECK(keys[28] == 0x80);
}

static void test_linux() {
    OverlayMouse mouse;
    std::uint8_t motion[12] = {4};
    const std::int16_t rel[2] = {9, -4};
    std::memcpy(motion + 8, rel, sizeof(rel));
    const std::uint8_t down[8] = {5, 0, 1}, up[8] = {6, 0, 1}, quit[8] = {12};
    const std::uint8_t key_down[12] = {2, 0, 1, 0, 0, 0, 0, 0, 101}, key_up[12] = {3, 0, 0, 0, 0, 0, 0, 0, 101};
    const std::uint8_t other_key[12] = {2, 0, 1, 0, 0, 0, 0, 0, 102};
    for (const std::uint8_t* e : std::initializer_list<const std::uint8_t*>{motion, down, up, key_down, key_up, quit}) {
        CHECK(!filter_sdl12_event(mouse, e));
    }
    mouse.set_capturing(true);
    CHECK(filter_sdl12_event(mouse, motion) && filter_sdl12_event(mouse, down));
    CHECK(filter_sdl12_event(mouse, key_down));
    CHECK(mouse.take().held);
    CHECK(!filter_sdl12_event(mouse, up) && !filter_sdl12_event(mouse, key_up) && !filter_sdl12_event(mouse, quit));
    filter_sdl12_event(mouse, motion);
    const MouseInput in = mouse.take();
    CHECK(in.dx == 9.0f && in.dy == -4.0f && !in.held);

    // A hidden key that repeats after the wheel closes stays hidden until it's released
    CHECK(filter_sdl12_event(mouse, key_down));
    mouse.set_capturing(false);
    CHECK(filter_sdl12_event(mouse, key_down) && !filter_sdl12_event(mouse, other_key));
    CHECK(!filter_sdl12_event(mouse, key_up) && !filter_sdl12_event(mouse, key_down));

    // Switching to another window closes the wheel. The mouse only leaving the window doesn't.
    const std::uint8_t blur[4] = {1, 0, 2}, mouse_left[4] = {1, 0, 1}, focus[4] = {1, 1, 2};
    mouse.set_capturing(true);
    (void)filter_sdl12_event(mouse, down);
    (void)filter_sdl12_event(mouse, key_down);
    (void)mouse.take();
    CHECK(!filter_sdl12_event(mouse, mouse_left) && !filter_sdl12_event(mouse, focus));
    CHECK(!mouse.take().cancelled && mouse.app_focused());
    CHECK(!filter_sdl12_event(mouse, blur)); // the game still hears about it
    CHECK(!mouse.app_focused()); // the brain menu stops hiding keys
    const MouseInput lost = mouse.take();
    CHECK(lost.lost_focus && !lost.cancelled && !lost.held);
    mouse.set_capturing(false);
    CHECK(!filter_sdl12_event(mouse, blur) && !mouse.take().cancelled); // the wheel isn't open
    CHECK(!filter_sdl12_event(mouse, key_down));
    CHECK(!filter_sdl12_event(mouse, mouse_left) && !mouse.app_focused());
    CHECK(!filter_sdl12_event(mouse, focus) && mouse.app_focused());
}

static void test_macos() {
    OverlayMouse mouse;
    CHECK(!filter_ns_event(mouse, 1, 0, 0, false, false) && !filter_ns_event(mouse, 10, 0, 0, false, false));
    mouse.set_capturing(true);
    CHECK(filter_ns_event(mouse, 5, 6.0, 2.0, false, false) && filter_ns_event(mouse, 1, 0, 0, false, false));
    CHECK(!filter_ns_event(mouse, 2, 0, 0, false, false));  // release
    CHECK(!filter_ns_event(mouse, 10, 0, 0, true, false));  // Command-Q
    CHECK(!filter_ns_event(mouse, 13, 0, 0, false, false)); // app events
    const MouseInput in = mouse.take();
    CHECK(in.dx == 6.0f && in.dy == 2.0f && in.clicked);
    CHECK(filter_ns_event(mouse, 10, 0, 0, false, false));
    mouse.set_capturing(false);
    CHECK(filter_ns_event(mouse, 10, 0, 0, false, true));   // the same key repeating
    CHECK(!filter_ns_event(mouse, 10, 0, 0, false, false)); // a new press

    // Another key, or a Command shortcut, doesn't bring a hidden key back
    mouse.set_capturing(true);
    CHECK(filter_ns_event(mouse, 10, 0, 0, false, false, 14));
    CHECK(!filter_ns_event(mouse, 10, 0, 0, true, false, 12));
    CHECK(filter_ns_event(mouse, 10, 0, 0, false, true, 14));
    mouse.set_capturing(false);
    CHECK(filter_ns_event(mouse, 10, 0, 0, false, true, 14));
    CHECK(!filter_ns_event(mouse, 11, 0, 0, false, false, 14)); // released
    CHECK(!filter_ns_event(mouse, 10, 0, 0, false, true, 14));

    // In-process NSEvent key & modifier tracking (works without Input Monitoring TCC permission)
    OverlayMouse ns_keys_mouse;
    ns_keys_mouse.set_capturing(true);
    // Fast tap (keyDown + keyUp between frames) is still caught by take_ns_keys() once
    CHECK(filter_ns_event(ns_keys_mouse, 10, 0, 0, false, false, 0x24, true, false)); // Return + Shift
    CHECK(!filter_ns_event(ns_keys_mouse, 11, 0, 0, false, false, 0x24, true, false));
    auto snap1 = ns_keys_mouse.take_ns_keys();
    CHECK(snap1.down[0x24] && snap1.shift && !snap1.option && snap1.recent_input);
    auto snap2 = ns_keys_mouse.take_ns_keys();
    CHECK(!snap2.down[0x24] && snap2.shift);
    // Held key stays down across frames until keyUp or clear_ns_keys()
    CHECK(filter_ns_event(ns_keys_mouse, 10, 0, 0, false, false, 0x7D, false, true)); // Down + Option
    CHECK(ns_keys_mouse.take_ns_keys().down[0x7D]);
    CHECK(ns_keys_mouse.take_ns_keys().down[0x7D]);
    // NSFlagsChanged (type 12) updates modifier flags without swallowing
    CHECK(!filter_ns_event(ns_keys_mouse, 12, 0, 0, false, false, 0, false, false));
    auto snap3 = ns_keys_mouse.take_ns_keys();
    CHECK(snap3.down[0x7D] && !snap3.shift && !snap3.option);
    // Fast chord tap (Option+2 pressed and released, then Option released before flush) keeps Option latched
    CHECK(filter_ns_event(ns_keys_mouse, 10, 0, 0, false, false, 0x13, false, true)); // 2 + Option
    CHECK(!filter_ns_event(ns_keys_mouse, 11, 0, 0, false, false, 0x13, false, true));
    CHECK(!filter_ns_event(ns_keys_mouse, 12, 0, 0, false, false, 0, false, false)); // Option released
    auto snap_chord = ns_keys_mouse.take_ns_keys();
    CHECK(snap_chord.down[0x13] && snap_chord.option);
    auto snap_after_chord = ns_keys_mouse.take_ns_keys();
    CHECK(!snap_after_chord.down[0x13] && !snap_after_chord.option);
    // clear_ns_keys() immediately drops recent_input too so deactivation does not linger
    ns_keys_mouse.clear_ns_keys();
    auto snap4 = ns_keys_mouse.take_ns_keys();
    CHECK(!snap4.down[0x7D] && !snap4.recent_input);
}

static void test_never_stuck() {
    OverlayMouse mouse;
    mouse.set_capturing(true);
    CHECK(mouse.capturing());
    std::this_thread::sleep_for(std::chrono::milliseconds(650)); // the game stopped drawing frames
    CHECK(!mouse.capturing());
    mouse.focus_lost(); // the wheel still closes once frames resume
    mouse.set_capturing(true);
    const MouseInput in = mouse.take();
    CHECK(in.lost_focus && !in.cancelled); // a panel stays open, since it wasn't a right click
}

static void test_scroll() {
    OverlayMouse mouse;
    mouse.set_capturing(true);
    const std::uint8_t up[12] = {5, 0, 4}, down[12] = {5, 0, 5};
    CHECK(filter_sdl12_event(mouse, down) && filter_sdl12_event(mouse, down) && filter_sdl12_event(mouse, up));
    CHECK(mouse.take().scroll == 1);
    CHECK(filter_ns_event(mouse, 22, 0, 3.0, false, false) && mouse.take().scroll == -1);
    std::uint8_t wheel[20] = {8}; // DIMOFS_Z, then -120
    const std::int32_t back = -120;
    std::memcpy(wheel + 4, &back, 4);
    CHECK(filter_dinput_mouse_events(mouse, wheel, 20, 1) == 0 && mouse.take().scroll == 1);
}

// First person takes movement and the left button, until a menu opens
static void test_looking() {
    OverlayMouse mouse;
    std::uint8_t motion[12] = {4};
    const std::int16_t rel[2] = {9, -4};
    std::memcpy(motion + 8, rel, sizeof(rel));
    const std::uint8_t down[8] = {5, 0, 1}, up[8] = {6, 0, 1}, right[8] = {5, 0, 3}, key[12] = {2, 0, 1, 0, 0, 0, 0, 0, 101};
    mouse.set_looking(true);
    CHECK(filter_sdl12_event(mouse, motion) && filter_sdl12_event(mouse, down));
    LookInput in = mouse.take_look();
    CHECK(in.dx == 9.0f && in.dy == -4.0f && in.held && mouse.take_look().dx == 0.0f);
    CHECK(!filter_sdl12_event(mouse, up) && !mouse.take_look().held);
    CHECK(!filter_sdl12_event(mouse, right) && !filter_sdl12_event(mouse, key));   // powers and keys still work
    mouse.set_capturing(true);   // a menu takes the mouse, and the view stays put
    CHECK(!mouse.looking() && filter_sdl12_event(mouse, motion) && mouse.take_look().dx == 0.0f);
    mouse.set_capturing(false);
    mouse.set_looking(false);
    CHECK(!filter_sdl12_event(mouse, motion) && !filter_sdl12_event(mouse, down));
}

int main() {
    test_pointer();
    test_windows();
    test_linux();
    test_macos();
    test_never_stuck();
    test_scroll();
    test_looking();
    return failures == 0 ? 0 : 1;
}
