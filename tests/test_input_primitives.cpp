#include "check.h"

#include "psynet_ui/clipboard.h"
#include "psynet_ui/overlay_mouse.h"
#include "psynet_ui/pad_input.h"
#include "psynet_ui/screen_keyboard.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace psynet_ui;

namespace {

struct DiEvent {
    std::uint32_t offset;
    std::uint32_t data;
    std::uint32_t time;
    std::uint32_t sequence;
    std::uint32_t app_data;
};

void test_pad_and_filters() {
    CHECK(pad_stick(0, -30000) == kPadUp);
    CHECK(pad_stick(30000, 9000) == kPadRight);
    CHECK(pad_stick(9000, 9000) == 0u);
    CHECK(pad_hat(1) == kPadUp && pad_hat(6) == (kPadRight | kPadDown));

    PadInput input;
    input.set(0, kPadA);
    input.set(2, kPadY);
    CHECK(input.held() == (kPadA | kPadY));
    input.set_look(1, 20000, -10000, true);
    const PadInput::Look lk = input.look();
    CHECK(lk.x == 20000 && lk.y == -10000 && lk.trigger);

    PadButtonFilter hat;
    CHECK(hat.apply_hat(false, 1) == 1 && hat.apply_hat(true, 1) == 1);
    CHECK(hat.apply_hat(true, 4) == 0 && hat.apply_hat(false, 4) == 0);
    CHECK(hat.apply_hat(false, 0) == 0 && hat.apply_hat(false, 4) == 4);

    XInputFilter xinput;
    std::uint32_t packet = 10;
    XInputFilter::Gamepad pad{0x1000u, 200, 0, 0, 32000, 0, 0};
    CHECK(XInputFilter::read(pad) == (kPadA | kPadUp));
    xinput.apply(false, packet, pad);
    CHECK(packet == 10 && pad.buttons == 0x1000u && pad.ly == 32000);
    pad.buttons = 0x1010u;
    xinput.apply(true, packet, pad);
    CHECK(packet != 10 && pad.buttons == 0x1000u && pad.ly == 0 && pad.left_trigger == 0);
    packet = 11;
    pad = {0x0010u, 0, 0, 0, 0, 0, 0};
    xinput.apply(false, packet, pad);
    CHECK(pad.buttons == 0u);
    const std::uint32_t before = packet;
    packet = 11;
    pad = {};
    xinput.apply(false, packet, pad);
    CHECK(packet != before);

    PadButtonFilter buttons;
    CHECK(buttons.apply_one(false, 7, true) && buttons.apply_one(true, 7, true) && !buttons.apply_one(true, 0, true));
    CHECK(!buttons.apply_one(false, 0, true) && !buttons.apply_one(false, 0, false) && buttons.apply_one(false, 0, true));

    PadAxisFilter axes;
    CHECK(axes.apply(false, 2, -32768) == -32768 && axes.apply(true, 2, 20000) == -32768);
    CHECK(axes.apply(false, 0, 30000) == 30000 && axes.apply(true, 0, 100) == 100 && axes.apply(true, 0, -30000) == 100);

    std::uint8_t press[8] = {10, 0, 1, 1};
    std::uint8_t release[8] = {11, 0, 1, 0};
    std::uint8_t push[8] = {7, 0, 0, 0, 0x30, 0x75, 0, 0};
    std::uint8_t rest[8] = {7, 0, 0, 0, 0, 0, 0, 0};
    CHECK(filter_sdl12_pad_event(true, press) && !filter_sdl12_pad_event(true, release) && !filter_sdl12_pad_event(false, press));
    CHECK(filter_sdl12_pad_event(true, push) && !filter_sdl12_pad_event(true, rest));
}

void test_screen_keyboard() {
    ScreenKeyboard k;
    CHECK(k.lines().size() == 6u && k.lines()[1].rfind("[q]", 0) == 0);
    std::string typed;
    const auto push = [&](std::uint32_t button) {
        const auto out = k.tick(button, 0, 0.05f);
        k.tick(0, button, 0.05f);
        if (out.typed) typed.push_back(out.typed);
        return out;
    };
    push(kPadA);
    push(kPadRight);
    push(kPadA);
    push(kPadY);
    CHECK(typed == "qw " && push(kPadX).erase);
    push(kPadUp);
    push(kPadUp);
    CHECK(k.lines()[5].rfind("[SHIFT]", 0) == 0);
    push(kPadA);
    push(kPadLeft);
    CHECK(k.lines()[5].find("[DONE]") != std::string::npos && push(kPadA).done);
    push(kPadUp);
    CHECK(k.lines()[4].find('[') != std::string::npos && k.lines()[1].find('Q') != std::string::npos);
    k.reset();
    k.tick(kPadRight, 0, 0.05f);
    for (int i = 0; i < 12; ++i) k.tick(kPadRight, kPadRight, 0.05f);
    CHECK(k.lines()[1].find("[r]") == std::string::npos && k.lines()[1].find("[w]") == std::string::npos);
}

void test_overlay_mouse() {
    constexpr float kTurn = 6.2831853f;
    for (int slot = 0; slot < 8; ++slot) {
        WheelPointer pointer;
        const float angle = kTurn * static_cast<float>(slot) / 8.0f;
        CHECK(pointer.move(std::sin(angle) * 40.0f, -std::cos(angle) * 40.0f, 8, (slot + 4) % 8) == slot);
    }

    OverlayMouse mouse;
    std::vector<DiEvent> events{{0, 7, 0, 1, 0}, {4, static_cast<std::uint32_t>(-3), 0, 1, 0},
                                {12, 0x80, 0, 2, 0}, {12, 0, 0, 3, 0}, {8, 120, 0, 4, 0}};
    CHECK(filter_dinput_mouse_events(mouse, reinterpret_cast<std::uint8_t*>(events.data()), sizeof(DiEvent),
                                     static_cast<std::uint32_t>(events.size())) == 5u);
    mouse.set_capturing(true);
    CHECK(filter_dinput_mouse_events(mouse, reinterpret_cast<std::uint8_t*>(events.data()), sizeof(DiEvent),
                                     static_cast<std::uint32_t>(events.size())) == 1u);
    CHECK(events[0].offset == 12u && events[0].data == 0u);
    const MouseInput in = mouse.take();
    CHECK(in.dx == 7.0f && in.dy == -3.0f && in.clicked && !in.held && in.scroll == -1);

    std::uint8_t keys[256] = {};
    KeyboardStateFilter kb;
    keys[17] = 0x80;
    kb.apply(false, keys);
    keys[28] = 0x80;
    kb.apply(true, keys);
    CHECK(keys[17] == 0x80 && keys[28] == 0);
    keys[28] = 0x80;
    kb.apply(false, keys);
    CHECK(keys[28] == 0);
    kb.apply(false, keys);
    keys[28] = 0x80;
    kb.apply(false, keys);
    CHECK(keys[28] == 0x80);

    OverlayMouse sdl_mouse;
    std::uint8_t motion[12] = {4};
    const std::int16_t rel[2] = {9, -4};
    std::memcpy(motion + 8, rel, sizeof(rel));
    const std::uint8_t down[8] = {5, 0, 1};
    const std::uint8_t up[8] = {6, 0, 1};
    const std::uint8_t key_down[12] = {2, 0, 1, 0, 0, 0, 0, 0, 101};
    const std::uint8_t key_up[12] = {3, 0, 0, 0, 0, 0, 0, 0, 101};
    sdl_mouse.set_capturing(true);
    CHECK(filter_sdl12_event(sdl_mouse, motion) && filter_sdl12_event(sdl_mouse, down));
    CHECK(filter_sdl12_event(sdl_mouse, key_down));
    CHECK(!filter_sdl12_event(sdl_mouse, up) && !filter_sdl12_event(sdl_mouse, key_up));

    OverlayMouse ns_mouse;
    ns_mouse.set_capturing(true);
    CHECK(filter_ns_event(ns_mouse, 5, 6.0, 2.0, false, false));
    CHECK(filter_ns_event(ns_mouse, 10, 0.0, 0.0, false, false, 0x24, true, false));
    CHECK(!filter_ns_event(ns_mouse, 10, 0.0, 0.0, true, false, 0x0C));
    CHECK(!filter_ns_event(ns_mouse, 11, 0.0, 0.0, false, false, 0x24, true, false));
    const auto snap = ns_mouse.take_ns_keys();
    CHECK(snap.down[0x24] && snap.shift && snap.recent_input);

    OverlayMouse timeout_mouse;
    timeout_mouse.set_capturing(true);
    CHECK(timeout_mouse.capturing());
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    CHECK(!timeout_mouse.capturing());
}

void test_clipboard() {
    set_clipboard_callbacks(ClipboardCallbacks{});
    CHECK(!copy_to_clipboard("hello"));
    CHECK(read_clipboard().empty());

    std::string stored;
    ClipboardCallbacks cb;
    cb.user_data = &stored;
    cb.copy = +[](const std::string& text, void* user_data) {
        *static_cast<std::string*>(user_data) = text;
        return true;
    };
    cb.read = +[](void* user_data) { return *static_cast<std::string*>(user_data); };
    set_clipboard_callbacks(cb);
    CHECK(clipboard_callbacks().copy == cb.copy && clipboard_callbacks().read == cb.read);
    CHECK(copy_to_clipboard("SKY-482"));
    CHECK(read_clipboard() == "SKY-482");

    set_clipboard_callbacks(ClipboardCallbacks{});
    CHECK(!copy_to_clipboard("cleared"));
    CHECK(read_clipboard().empty());
}

} // namespace

int main() {
    test_pad_and_filters();
    test_screen_keyboard();
    test_overlay_mouse();
    test_clipboard();
    return failures == 0 ? 0 : 1;
}
