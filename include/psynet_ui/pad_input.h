#pragma once

// Core platform-independent controller input state and press filter.
// XInput and SDL 1.2 helpers live separately in psynet_ui/pad_platform_helpers.h.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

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
    kPadSticks = 1u << 8, // both sticks pressed in at once, which opens the quick menu
    kPadLB = 1u << 9,
    kPadRB = 1u << 10,
};

// How far a stick must go to count as a direction, out of 32767
constexpr int kPadStickPush = 18000;

// Stick directions. Up is negative, as in SDL; XInput has it the other way round.
inline std::uint32_t pad_stick(int x, int y) {
    std::uint32_t out = 0;
    if (y <= -kPadStickPush) out |= kPadUp;
    if (y >= kPadStickPush) out |= kPadDown;
    if (x <= -kPadStickPush) out |= kPadLeft;
    if (x >= kPadStickPush) out |= kPadRight;
    return out;
}

// What the controllers hold now. The hooks write it, the frame reads it.
class PadInput {
public:
    static constexpr std::size_t kPads = 4;
    void set(std::size_t pad, std::uint32_t buttons) {
        if (pad < kPads) held_[pad].store(buttons, std::memory_order_relaxed);
    }
    // The right stick and right trigger, for first person. Up is negative, and the trigger rests at 0.
    struct Look {
        std::int16_t x = 0, y = 0;
        bool trigger = false;
    };
    void set_look(std::size_t pad, int x, int y, bool trigger) {
        if (pad >= kPads) return;
        const auto part = [](int v) {
            return static_cast<std::uint32_t>((v < -32767 ? -32767 : v > 32767 ? 32767 : v) + 32768);
        };
        look_[pad].store(part(x) << 16 | (part(y) & 0xFFFEu) | (trigger ? 1u : 0u), std::memory_order_relaxed);
    }
    // The controller whose stick is pushed furthest. Any controller's trigger counts.
    Look look() const {
        Look best;
        long most = -1;
        bool trigger = false;
        for (const auto& l : look_) {
            const std::uint32_t v = l.load(std::memory_order_relaxed);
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
    // Off in single player, where pressing both sticks in is the game's own business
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

// Buttons pressed while a panel is open stay hidden until they're released. Buttons that were
// already down keep working, so the game never misses a release.
class PadButtonFilter {
public:
    std::uint32_t apply(bool hide, std::uint32_t buttons, std::uint32_t always_hide = 0) {
        const std::uint32_t pressed = buttons & ~down_;
        hidden_ &= buttons;
        hidden_ |= hide ? pressed : pressed & always_hide;
        down_ = buttons;
        return buttons & ~hidden_;
    }
    // The same for a game that asks for one button at a time
    bool apply_one(bool hide, unsigned button, bool down) {
        const std::uint32_t bit = 1u << (button & 31u);
        return (apply(hide, down ? (down_ | bit) : (down_ & ~bit)) & bit) != 0;
    }

    // A D-pad that reports all its directions at once
    std::uint8_t apply_hat(bool hide, std::uint8_t directions) {
        return static_cast<std::uint8_t>(apply(hide, directions));
    }

private:
    std::uint32_t down_ = 0;
    std::uint32_t hidden_ = 0;
};

} // namespace psynet_ui
