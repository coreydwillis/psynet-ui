#pragma once

// Optional XInput (Windows) and SDL 1.2 (Linux) controller filter helpers, kept outside the core API.

#include "psynet_ui/pad_input.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace psynet_ui {

// Windows: one XINPUT_STATE, as a packet number then XINPUT_GAMEPAD. The game may skip a state
// whose packet number it has seen, so the number also moves on when hiding starts or stops.
class XInputFilter {
public:
    struct Gamepad {
        std::uint16_t buttons;
        std::uint8_t left_trigger;
        std::uint8_t right_trigger;
        std::int16_t lx, ly, rx, ry;
    };
    static std::uint32_t read(const Gamepad& pad) {
        std::uint32_t out = pad_stick(pad.lx, -static_cast<int>(pad.ly));
        if (pad.buttons & 0x0001) out |= kPadUp;
        if (pad.buttons & 0x0002) out |= kPadDown;
        if (pad.buttons & 0x0004) out |= kPadLeft;
        if (pad.buttons & 0x0008) out |= kPadRight;
        if (pad.buttons & 0x0100) out |= kPadLB;
        if (pad.buttons & 0x0200) out |= kPadRB;
        if (pad.buttons & 0x1000) out |= kPadA;
        if (pad.buttons & 0x2000) out |= kPadB;
        if (pad.buttons & 0x4000) out |= kPadX;
        if (pad.buttons & 0x8000) out |= kPadY;
        if ((pad.buttons & 0x00C0) == 0x00C0) out |= kPadSticks;
        return out;
    }
    // How far a trigger must be pulled to count, out of 255
    static constexpr int kTriggerPull = 60;
    static void read_look(PadInput& out, std::size_t index, const Gamepad& pad) {
        out.set_look(index, pad.rx, -static_cast<int>(pad.ry), pad.right_trigger >= kTriggerPull);
    }
    // look is first person, which has the right stick and trigger to itself
    void apply(bool hide, std::uint32_t& packet, Gamepad& pad, bool look = false) {
        const std::uint16_t before = pad.buttons;
        pad.buttons = static_cast<std::uint16_t>(buttons_.apply(
            hide, pad.buttons,
            pad_input().listening() && (pad.buttons & 0x00C0) == 0x00C0 ? 0x00C0u : 0u)); // the quick menu's shortcut
        if (hide) {
            pad.left_trigger = pad.right_trigger = 0;
            pad.lx = pad.ly = pad.rx = pad.ry = 0;
        }
        if (look) {
            pad.right_trigger = 0;
            pad.rx = pad.ry = 0;
        }
        const bool changing = hide || look || before != pad.buttons;
        if (changing != changing_) ++shift_;
        changing_ = changing;
        packet += shift_;
    }

private:
    PadButtonFilter buttons_;
    bool changing_ = false;
    std::uint32_t shift_ = 0;
};

// Linux: an Xbox controller's axes in SDL 1.2, which the game expects. First person has these to itself.
constexpr int kLinuxLookX = 3, kLinuxLookY = 4, kLinuxLookTrigger = 5;
inline bool linux_look_axis(int axis) { return axis >= kLinuxLookX && axis <= kLinuxLookTrigger; }
inline std::int16_t linux_axis_at_rest(int axis) {
    return axis == kLinuxLookTrigger ? static_cast<std::int16_t>(-32768) : static_cast<std::int16_t>(0);
}

// Linux: SDL 1.2 joystick axes the game asks for. While a panel is open it keeps getting the value
// from before, except that letting go of a stick or trigger always gets through. Triggers rest at
// -32768 on many controllers, so 0 would read as half pressed.
class PadAxisFilter {
public:
    static bool at_rest(std::size_t axis, int value) {
        return (value > -8000 && value < 8000) || (axis >= 2 && value <= -32767);
    }
    std::int16_t apply(bool hide, std::size_t axis, std::int16_t value) {
        if (axis >= last_.size()) return hide ? std::int16_t{0} : value;
        if (!hide || at_rest(axis, value)) last_[axis] = value;
        return last_[axis];
    }

private:
    std::array<std::int16_t, 16> last_{};
};

// Linux: one SDL 1.2 joystick event. Returns whether to hide it. Letting go always gets through.
inline bool filter_sdl12_pad_event(bool hide, const std::uint8_t* event, bool look = false) {
    if (look && event[0] == 7 && linux_look_axis(event[2])) {
        std::int16_t value = 0;
        std::memcpy(&value, event + 4, sizeof(value));
        return !PadAxisFilter::at_rest(event[2], value);
    }
    if (!hide) return false;
    switch (event[0]) {
    case 7: { // SDL_JOYAXISMOTION: type, which, axis, pad, value
        std::int16_t value = 0;
        for (int i = 0; i < 2; ++i) reinterpret_cast<std::uint8_t*>(&value)[i] = event[4 + i];
        return !PadAxisFilter::at_rest(event[2], value);
    }
    case 9: return event[3] != 0; // SDL_JOYHATMOTION: type, which, hat, value
    case 10: return true;         // SDL_JOYBUTTONDOWN
    default: return false;
    }
}

// SDL's hat bits, the same in 1.2 and 2
inline std::uint32_t pad_hat(std::uint8_t hat) {
    return ((hat & 1) ? kPadUp : 0u) | ((hat & 2) ? kPadRight : 0u) | ((hat & 4) ? kPadDown : 0u) |
           ((hat & 8) ? kPadLeft : 0u);
}

} // namespace psynet_ui
