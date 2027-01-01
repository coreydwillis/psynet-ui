#pragma once

// Multi-page on-screen controller keyboard with field layouts (text, room code, address, password),
// accents (German, French, Spanish, Polish), symbols, password reveal toggle, and Steam Deck system
// keyboard deferral. Shows only while a controller is active; a real keyboard keeps working beside it.

#include "psynet_ui/input.h"
#include "psynet_ui/pad_input.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

enum class KeyboardFieldKind : std::uint8_t {
    Text = 0,
    RoomCode = 1,
    Address = 2,
    Password = 3,
};

enum class KeyboardPage : std::uint8_t {
    Lower = 0,
    Upper = 1,
    Symbols = 2,
    Accents = 3,
};

class ScreenKeyboard {
public:
    struct Result {
        char typed = 0;   // Set for single-byte ASCII chars (backwards compatibility)
        std::string text; // UTF-8 output (ASCII and multibyte accents)
        bool erase = false;
        bool done = false;
        bool toggle_reveal = false;
        bool request_system_keyboard = false;
    };

    static const char* hint_string_id() noexcept;
    static std::string hint_template(const StringCatalog* strings = nullptr);

    void set_field_kind(KeyboardFieldKind kind, bool system_keyboard_available = false);
    KeyboardFieldKind field_kind() const { return field_kind_; }

    void set_page(KeyboardPage page);
    KeyboardPage page() const { return page_; }
    void cycle_page(int delta = 1);

    void set_reveal_password(bool reveal) { reveal_password_ = reveal; }
    bool reveal_password() const { return reveal_password_; }

    bool should_show_on_screen(InputDevice device) const {
        return device == InputDevice::Gamepad && !system_keyboard_available_;
    }
    bool should_request_system_keyboard(InputDevice device) const {
        return device == InputDevice::Gamepad && system_keyboard_available_;
    }

    std::string format_field_display(const std::string& raw_text) const;

    // Call when a panel that takes text opens.
    void reset();

    // `pad` and `before` are the PadButton bits held now and on the last frame.
    Result tick(std::uint32_t pad, std::uint32_t before, float dt);

    std::vector<std::string> lines(const StringCatalog* strings = nullptr) const;

private:
    enum class KeyAction : std::uint8_t {
        Shift = 0,
        Page,
        ToggleReveal,
        Space,
        Underscore,
        Delete,
        Done,
    };

    int key_row_count() const;
    int key_col_count() const;
    std::vector<KeyAction> action_row() const;
    std::string action_label(KeyAction action, const StringCatalog& strings) const;
    std::string cell_at(int row, int col) const;
    static std::string mark(const std::string& text, bool on);
    void move(std::uint32_t way, std::uint32_t before, float dt);
    void step(std::uint32_t way);
    void emit_cell(const std::string& cell, Result& out) const;

    KeyboardFieldKind field_kind_ = KeyboardFieldKind::Text;
    KeyboardPage page_ = KeyboardPage::Lower;
    bool system_keyboard_available_ = false;
    bool reveal_password_ = false;
    bool shift_ = false;
    int row_ = 1;
    int col_ = 0;
    std::uint32_t held_ = 0;
    float held_sec_ = 0.0f;
};

} // namespace psynet_ui
