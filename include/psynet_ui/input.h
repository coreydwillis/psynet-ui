#pragma once

// Core device-independent input model:
// - Splits input into semantic UiAction values and OS-translated UTF-8 text.
// - Uses canonical physical key names aligned with Psylaunch#28 so games and players can rebind any key.
// - Handles key repeat, ignoring keys already held when a panel opens, and paste sanitization.
// - InputGate ensures releases always reach the game and stops hiding input on focus loss, game menus, or stalls.

#include "psynet_ui/overlay_mouse.h"
#include "psynet_ui/pad_input.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

enum class InputDevice : std::uint8_t {
    KeyboardMouse = 0,
    Gamepad = 1,
};

enum class UiAction : std::uint8_t {
    Up = 0,
    Down,
    Left,
    Right,
    Pick,
    Back,
    Extra,
    Secondary,
    PrevTab,
    NextTab,
    ToggleQuickMenu,
    ToggleChat,
    ToggleRoster,
    OpenInvite,
    Paste,
    Backspace,
    Delete,
    Confirm,
    Count,
};

inline constexpr std::size_t kUiActionCount = static_cast<std::size_t>(UiAction::Count);

enum class PhysicalKey : std::uint16_t {
    None = 0,
    KeyA,
    KeyB,
    KeyC,
    KeyD,
    KeyE,
    KeyF,
    KeyG,
    KeyH,
    KeyI,
    KeyJ,
    KeyK,
    KeyL,
    KeyM,
    KeyN,
    KeyO,
    KeyP,
    KeyQ,
    KeyR,
    KeyS,
    KeyT,
    KeyU,
    KeyV,
    KeyW,
    KeyX,
    KeyY,
    KeyZ,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    Enter,
    Escape,
    Backspace,
    Delete,
    Tab,
    Space,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    Home,
    End,
    PageUp,
    PageDown,
    Minus,
    Equal,
    BracketLeft,
    BracketRight,
    Backslash,
    Semicolon,
    Quote,
    Backquote,
    Comma,
    Period,
    Slash,
    ShiftLeft,
    ShiftRight,
    ControlLeft,
    ControlRight,
    AltLeft,
    AltRight,
    MouseLeft,
    MouseRight,
    MouseMiddle,
    WheelUp,
    WheelDown,
    PadUp,
    PadDown,
    PadLeft,
    PadRight,
    PadSouth,
    PadEast,
    PadWest,
    PadNorth,
    PadLB,
    PadRB,
    PadLT,
    PadRT,
    PadBack,
    PadStart,
    PadL3,
    PadR3,
    PadSticks,
    Count,
};

inline constexpr std::size_t kPhysicalKeyCount = static_cast<std::size_t>(PhysicalKey::Count);

const char* physical_key_name(PhysicalKey key);
bool parse_physical_key(const std::string& name, PhysicalKey& out);
bool is_keyboard_key(PhysicalKey key);
bool is_gamepad_key(PhysicalKey key);
bool is_mouse_key(PhysicalKey key);

struct KeyStateSet {
    std::array<bool, kPhysicalKeyCount> states{};

    void set(PhysicalKey key, bool down) {
        const std::size_t idx = static_cast<std::size_t>(key);
        if (idx > 0u && idx < kPhysicalKeyCount) states[idx] = down;
    }
    bool down(PhysicalKey key) const {
        const std::size_t idx = static_cast<std::size_t>(key);
        return idx > 0u && idx < kPhysicalKeyCount && states[idx];
    }
    void clear() { states.fill(false); }
    bool any_keyboard_down() const;
    bool any_gamepad_down() const;
};

struct InputBindings {
    std::array<std::vector<PhysicalKey>, kUiActionCount> keys{};

    static InputBindings default_bindings();

    void clear_action(UiAction action);
    void bind(UiAction action, PhysicalKey key, bool replace_device_bindings = false);
    void apply_manifest_keys(const std::map<std::string, std::string>& manifest_keys);
    std::string primary_keyboard_label(UiAction action) const;

    bool is_action_held(UiAction action, const KeyStateSet& key_states, std::uint32_t pad_bits,
                        const MouseInput& mouse, bool text_field_active) const;
};

struct InputFrame {
    KeyStateSet keys;
    std::string utf8_text; // OS-translated UTF-8 text (WM_CHAR, SDL_TEXTINPUT, NSTextInputClient)
    bool text_from_os = false;
    bool paste_requested = false;
    std::string pasted_utf8;
    MouseInput mouse;
    std::uint32_t pad_buttons = 0;
    int stick_lx = 0;
    int stick_ly = 0;
    bool focused = true;
    bool game_menu_open = false;
    bool system_keyboard_available = false;
    float dt_sec = 0.0f;
    bool allow_us_fallback = false;
};

// Explicit US-layout fallback used ONLY when OS text events are unavailable (allow_us_fallback == true).
std::string us_layout_fallback_text(const KeyStateSet& now, const KeyStateSet& prev);

// UTF-8 text field editing helpers (always preserve whole codepoints).
void erase_last_utf8_codepoint(std::string& text);
std::string sanitize_paste_text(const std::string& raw, std::size_t max_bytes);
void append_utf8_bounded(std::string& dst, const std::string& add, std::size_t max_bytes);

struct RepeatConfig {
    float initial_delay_sec = 0.35f;
    float repeat_interval_sec = 0.09f;
};

struct ProcessedInput {
    std::array<bool, kUiActionCount> triggered{};
    std::string typed_utf8;
    bool paste_triggered = false;
    std::string pasted_utf8;
    bool hide_input_from_game = false;
    bool stop_capture_reason_focus_or_menu = false;

    bool is_triggered(UiAction action) const {
        const std::size_t idx = static_cast<std::size_t>(action);
        return idx < kUiActionCount && triggered[idx];
    }
};

class InputProcessor {
public:
    void reset();

    ProcessedInput process(const InputFrame& frame, bool panel_open, bool text_field_active,
                           const InputBindings& bindings, const RepeatConfig& repeat = {});

private:
    bool was_panel_open_ = false;
    std::array<bool, kUiActionCount> prev_held_{};
    std::array<bool, kUiActionCount> ignored_until_release_{};
    std::array<float, kUiActionCount> hold_sec_{};
    KeyStateSet prev_keys_;
};

// Filters raw physical key states before forwarding to the game.
// New presses while capturing are hidden until released (even after the panel closes).
// Keys already held when capturing begins keep working, and releases always reach the game.
class InputGate {
public:
    void reset();

    KeyStateSet filter_for_game(bool hide_new_presses, bool focused, bool game_menu_open, float dt_sec,
                                const KeyStateSet& raw_keys);

private:
    KeyStateSet prev_raw_;
    KeyStateSet hidden_;
};

} // namespace psynet_ui
