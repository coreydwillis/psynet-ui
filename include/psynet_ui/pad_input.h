#pragma once

// Controller input primitives for overlay panels, shared by Windows, Linux and macOS hooks.
//
// Panels accept standard directional navigation, confirm and back buttons. While a panel is open,
// new presses are hidden from the game so confirm does not also trigger gameplay actions.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace psynet_ui {

enum PadButton : std::uint32_t {
    kPadUp = 1u << 0,
    kPadDown = 1u << 1,
    kPadLeft = 1u << 2,
    kPadRight = 1u << 3,
    kPadA = 1u << 4,
    kPadB = 1u << 5,
    kPadX = 1u << 6,
    kPadY = 1u << 7,
    kPadSticks = 1u << 8, // Both sticks pressed in at once (quick menu shortcut)
};

// How far a stick must move to count as a direction, out of 32767.
inline constexpr int kPadStickPush = 18000;

// Stick directions. Up is negative (as in SDL; XInput flips Y before calling this).
inline std::uint32_t pad_stick(int x, int y) {
    std::uint32_t out = 0;
    if (y <= -kPadStickPush) out |= kPadUp;
    if (y >= kPadStickPush) out |= kPadDown;
    if (x <= -kPadStickPush) out |= kPadLeft;
    if (x >= kPadStickPush) out |= kPadRight;
    return out;
}

// Current state of up to four controllers. Hooks write it, the overlay frame reads it.
class PadInput {
public:
    static constexpr std::size_t kPads = 4;

    void set(std::size_t pad, std::uint32_t buttons) {
        if (pad < kPads) held_[pad].store(buttons, std::memory_order_relaxed);
    }

    // Right stick and right trigger for optional first-person view. Up is negative; trigger rests at 0.
    struct Look {
        std::int16_t x = 0;
        std::int16_t y = 0;
        bool trigger = false;
    };

    void set_look(std::size_t pad, int x, int y, bool trigger) {
        if (pad >= kPads) return;
        const auto part = [](int v) -> std::uint32_t {
            const int clamped = v < -32767 ? -32767 : (v > 32767 ? 32767 : v);
            return static_cast<std::uint32_t>(clamped + 32768);
        };
        look_[pad].store((part(x) << 16) | (part(y) & 0xFFFEu) | (trigger ? 1u : 0u), std::memory_order_relaxed);
    }

    // Returns the controller whose stick is pushed furthest; any controller's trigger counts.
    Look look() const {
        Look best;
        long most = -1;
        bool trigger = false;
        for (const auto& entry : look_) {
            const std::uint32_t v = entry.load(std::memory_order_relaxed);
            const long x = static_cast<long>(v >> 16) - 32768;
            const long y = static_cast<long>(v & 0xFFFEu) - 32768;
            trigger = trigger || (v & 1u) != 0;
            const long push = (x < 0 ? -x : x) + (y < 0 ? -y : y);
            if (push <= most) continue;
            most = push;
            best.x = static_cast<std::int16_t>(x);
            best.y = static_cast<std::int16_t>(y);
        }
        best.trigger = trigger;
        return best;
    }

    std::uint32_t held() const {
        std::uint32_t all = 0;
        for (const auto& h : held_) all |= h.load(std::memory_order_relaxed);
        return all;
    }

    void set_listening(bool on) { listening_.store(on, std::memory_order_relaxed); }
    bool listening() const { return listening_.load(std::memory_order_relaxed); }

private:
    std::array<std::atomic<std::uint32_t>, kPads> held_{};
    static constexpr std::uint32_t kCentered = 0x80008000u;
    std::array<std::atomic<std::uint32_t>, kPads> look_{kCentered, kCentered, kCentered, kCentered};
    std::atomic<bool> listening_{true};
};

inline PadInput& pad_input() {
    static PadInput pad;
    return pad;
}

// Buttons pressed while a panel is open stay hidden until released. Buttons already held keep
// reaching the game so it never misses a release event.
class PadButtonFilter {
public:
    std::uint32_t apply(bool hide, std::uint32_t buttons, std::uint32_t always_hide = 0) {
        const std::uint32_t pressed = buttons & ~down_;
        hidden_ &= buttons;
        hidden_ |= hide ? pressed : (pressed & always_hide);
        down_ = buttons;
        return buttons & ~hidden_;
    }

    bool apply_one(bool hide, unsigned button, bool down) {
        const std::uint32_t bit = 1u << (button & 31u);
        return (apply(hide, down ? (down_ | bit) : (down_ & ~bit)) & bit) != 0;
    }

    std::uint8_t apply_hat(bool hide, std::uint8_t directions) {
        return static_cast<std::uint8_t>(apply(hide, directions));
    }

private:
    std::uint32_t down_ = 0;
    std::uint32_t hidden_ = 0;
};

// XInput gamepad state filter. Moves the packet number forward whenever hiding changes so a game
// polling by packet number sees the update immediately.
class XInputFilter {
public:
    struct Gamepad {
        std::uint16_t buttons = 0;
        std::uint8_t left_trigger = 0;
        std::uint8_t right_trigger = 0;
        std::int16_t lx = 0;
        std::int16_t ly = 0;
        std::int16_t rx = 0;
        std::int16_t ry = 0;
    };

    static std::uint32_t read(const Gamepad& pad) {
        std::uint32_t out = pad_stick(pad.lx, -static_cast<int>(pad.ly));
        if (pad.buttons & 0x0001u) out |= kPadUp;
        if (pad.buttons & 0x0002u) out |= kPadDown;
        if (pad.buttons & 0x0004u) out |= kPadLeft;
        if (pad.buttons & 0x0008u) out |= kPadRight;
        if (pad.buttons & 0x1000u) out |= kPadA;
        if (pad.buttons & 0x2000u) out |= kPadB;
        if (pad.buttons & 0x4000u) out |= kPadX;
        if (pad.buttons & 0x8000u) out |= kPadY;
        if ((pad.buttons & 0x00C0u) == 0x00C0u) out |= kPadSticks;
        return out;
    }

    static constexpr int kTriggerPull = 60;

    static void read_look(PadInput& out, std::size_t index, const Gamepad& pad) {
        out.set_look(index, pad.rx, -static_cast<int>(pad.ry), pad.right_trigger >= kTriggerPull);
    }

    void apply(bool hide, std::uint32_t& packet, Gamepad& pad, bool look = false) {
        const std::uint16_t before = pad.buttons;
        const std::uint32_t always_hide =
            (pad_input().listening() && (pad.buttons & 0x00C0u) == 0x00C0u) ? 0x00C0u : 0u;
        pad.buttons = static_cast<std::uint16_t>(buttons_.apply(hide, pad.buttons, always_hide));
        if (hide) {
            pad.left_trigger = 0;
            pad.right_trigger = 0;
            pad.lx = 0;
            pad.ly = 0;
            pad.rx = 0;
            pad.ry = 0;
        }
        if (look) {
            pad.right_trigger = 0;
            pad.rx = 0;
            pad.ry = 0;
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

// SDL 1.2 axis indices for right stick and trigger.
inline constexpr int kLinuxLookX = 3;
inline constexpr int kLinuxLookY = 4;
inline constexpr int kLinuxLookTrigger = 5;

inline bool linux_look_axis(int axis) { return axis >= kLinuxLookX && axis <= kLinuxLookTrigger; }

inline std::int16_t linux_axis_at_rest(int axis) {
    return axis == kLinuxLookTrigger ? static_cast<std::int16_t>(-32768) : static_cast<std::int16_t>(0);
}

// Holds previous joystick axis values while hiding input, while letting release-to-rest through.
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

// Returns whether to hide an SDL 1.2 joystick event from the game. Releases always pass through.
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
        std::memcpy(&value, event + 4, sizeof(value));
        return !PadAxisFilter::at_rest(event[2], value);
    }
    case 9: return event[3] != 0; // SDL_JOYHATMOTION: type, which, hat, value
    case 10: return true;         // SDL_JOYBUTTONDOWN
    default: return false;
    }
}

// SDL hat bits (shared by SDL 1.2 and SDL 2).
inline std::uint32_t pad_hat(std::uint8_t hat) {
    return ((hat & 1u) ? kPadUp : 0u) | ((hat & 2u) ? kPadRight : 0u) | ((hat & 4u) ? kPadDown : 0u) |
           ((hat & 8u) ? kPadLeft : 0u);
}

} // namespace psynet_ui
