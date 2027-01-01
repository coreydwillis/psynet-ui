#include "check.h"

#include "psynet_ui/pad_input.h"
#include "psynet_ui/pad_platform_helpers.h"

#include <cstdint>

using namespace psynet_ui;

static void test_pads() {
    CHECK(pad_stick(0, -30000) == kPadUp && pad_stick(30000, 9000) == kPadRight && pad_stick(9000, 9000) == 0);
    CHECK(pad_hat(1) == kPadUp && pad_hat(6) == (kPadRight | kPadDown));

    // XInput: held when the panel opens keeps working, new presses stay hidden until let go
    XInputFilter xinput;
    std::uint32_t packet = 10;
    XInputFilter::Gamepad pad{0x1000, 200, 0, 0, 32000, 0, 0};
    CHECK(XInputFilter::read(pad) == (kPadA | kPadUp));
    xinput.apply(false, packet, pad);
    CHECK(packet == 10 && pad.buttons == 0x1000 && pad.ly == 32000);
    pad.buttons = 0x1010; // A still held, and Start
    xinput.apply(true, packet, pad);
    CHECK(packet != 10 && pad.buttons == 0x1000 && pad.ly == 0 && pad.left_trigger == 0);
    packet = 11;
    pad = {0x0010, 0, 0, 0, 0, 0, 0};
    xinput.apply(false, packet, pad); // the panel closed with Start still down
    CHECK(pad.buttons == 0);
    const std::uint32_t before = packet;
    packet = 11;
    pad = {0, 0, 0, 0, 0, 0, 0};
    xinput.apply(false, packet, pad);
    CHECK(packet != before);
    pad.buttons = 0x0010;
    xinput.apply(false, packet, pad);
    CHECK(pad.buttons == 0x0010);

    // The second stick of the quick menu's shortcut never reaches the game, before the menu has opened
    pad.buttons = 0x0040;
    xinput.apply(false, packet, pad);
    CHECK(pad.buttons == 0x0040);
    pad.buttons = 0x00C0;
    CHECK((XInputFilter::read(pad) & kPadSticks) != 0);
    xinput.apply(false, packet, pad);
    CHECK(pad.buttons == 0x0040);
    pad.buttons = 0x00C0;
    xinput.apply(true, packet, pad);
    CHECK(pad.buttons == 0x0040);
    pad.buttons = 0;
    xinput.apply(true, packet, pad);
    pad.buttons = 0x0080;
    xinput.apply(false, packet, pad);
    CHECK(pad.buttons == 0x0080);

    // SDL 1.2: one button at a time, and axes that rest at -32768
    PadButtonFilter buttons;
    CHECK(buttons.apply_one(false, 7, true) && buttons.apply_one(true, 7, true) && !buttons.apply_one(true, 0, true));
    CHECK(!buttons.apply_one(false, 0, true) && !buttons.apply_one(false, 0, false) && buttons.apply_one(false, 0, true));
    PadAxisFilter axes;
    CHECK(axes.apply(false, 2, -32768) == -32768 && axes.apply(true, 2, 20000) == -32768);
    CHECK(axes.apply(false, 0, 30000) == 30000 && axes.apply(true, 0, 100) == 100 && axes.apply(true, 0, -30000) == 100);
    std::uint8_t press[8] = {10, 0, 1, 1}, release[8] = {11, 0, 1, 0}, push[8] = {7, 0, 0, 0, 0x30, 0x75}, rest[8] = {7, 0, 0};
    CHECK(filter_sdl12_pad_event(true, press) && !filter_sdl12_pad_event(true, release) && !filter_sdl12_pad_event(false, press));
    CHECK(filter_sdl12_pad_event(true, push) && !filter_sdl12_pad_event(true, rest));
}

// A D-pad held while a panel closes stays hidden until it's let go
static void test_hat_filter() {
    PadButtonFilter hat;
    CHECK(hat.apply_hat(false, 1) == 1 && hat.apply_hat(true, 1) == 1); // held from before keeps working
    CHECK(hat.apply_hat(true, 4) == 0 && hat.apply_hat(false, 4) == 0);
    CHECK(hat.apply_hat(false, 0) == 0 && hat.apply_hat(false, 4) == 4);
}

// Both sticks pressed in open the quick menu in multiplayer. In single player the game gets them.
static void test_sticks() {
    for (const bool on : {true, false}) {
        pad_input().set_listening(on);
        XInputFilter filter;
        XInputFilter::Gamepad pad{};
        pad.buttons = 0x00C0;
        std::uint32_t packet = 1;
        filter.apply(false, packet, pad);
        CHECK(pad.buttons == (on ? 0 : 0x00C0));
    }
    pad_input().set_listening(true);
}

// The stick pushed furthest is the one that counts, and any controller's trigger does
static void test_look() {
    PadInput pads;
    CHECK(pads.look().x == 0 && pads.look().y == 0 && !pads.look().trigger && pads.held() == 0);
    pads.set_look(0, 4000, 0, true);
    pads.set_look(1, -40000, 20000, false);
    CHECK(pads.look().x == -32767 && pads.look().y == 20000 && pads.look().trigger);
    pads.set(0, kPadA);
    pads.set(3, kPadUp);
    pads.set(PadInput::kPads, kPadB); // there's no fifth controller
    CHECK(pads.held() == (kPadA | kPadUp));
}

int main() {
    test_pads();
    test_hat_filter();
    test_sticks();
    test_look();
    return failures == 0 ? 0 : 1;
}
