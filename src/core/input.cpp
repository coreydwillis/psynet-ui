#include "psynet_ui/input.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace psynet_ui {

namespace {

struct KeyNameEntry {
    PhysicalKey key;
    const char* name;
};

constexpr KeyNameEntry kKeyNames[] = {
    {PhysicalKey::None, "None"},
    {PhysicalKey::KeyA, "KeyA"},
    {PhysicalKey::KeyB, "KeyB"},
    {PhysicalKey::KeyC, "KeyC"},
    {PhysicalKey::KeyD, "KeyD"},
    {PhysicalKey::KeyE, "KeyE"},
    {PhysicalKey::KeyF, "KeyF"},
    {PhysicalKey::KeyG, "KeyG"},
    {PhysicalKey::KeyH, "KeyH"},
    {PhysicalKey::KeyI, "KeyI"},
    {PhysicalKey::KeyJ, "KeyJ"},
    {PhysicalKey::KeyK, "KeyK"},
    {PhysicalKey::KeyL, "KeyL"},
    {PhysicalKey::KeyM, "KeyM"},
    {PhysicalKey::KeyN, "KeyN"},
    {PhysicalKey::KeyO, "KeyO"},
    {PhysicalKey::KeyP, "KeyP"},
    {PhysicalKey::KeyQ, "KeyQ"},
    {PhysicalKey::KeyR, "KeyR"},
    {PhysicalKey::KeyS, "KeyS"},
    {PhysicalKey::KeyT, "KeyT"},
    {PhysicalKey::KeyU, "KeyU"},
    {PhysicalKey::KeyV, "KeyV"},
    {PhysicalKey::KeyW, "KeyW"},
    {PhysicalKey::KeyX, "KeyX"},
    {PhysicalKey::KeyY, "KeyY"},
    {PhysicalKey::KeyZ, "KeyZ"},
    {PhysicalKey::Digit0, "Digit0"},
    {PhysicalKey::Digit1, "Digit1"},
    {PhysicalKey::Digit2, "Digit2"},
    {PhysicalKey::Digit3, "Digit3"},
    {PhysicalKey::Digit4, "Digit4"},
    {PhysicalKey::Digit5, "Digit5"},
    {PhysicalKey::Digit6, "Digit6"},
    {PhysicalKey::Digit7, "Digit7"},
    {PhysicalKey::Digit8, "Digit8"},
    {PhysicalKey::Digit9, "Digit9"},
    {PhysicalKey::F1, "F1"},
    {PhysicalKey::F2, "F2"},
    {PhysicalKey::F3, "F3"},
    {PhysicalKey::F4, "F4"},
    {PhysicalKey::F5, "F5"},
    {PhysicalKey::F6, "F6"},
    {PhysicalKey::F7, "F7"},
    {PhysicalKey::F8, "F8"},
    {PhysicalKey::F9, "F9"},
    {PhysicalKey::F10, "F10"},
    {PhysicalKey::F11, "F11"},
    {PhysicalKey::F12, "F12"},
    {PhysicalKey::Enter, "Enter"},
    {PhysicalKey::Escape, "Escape"},
    {PhysicalKey::Backspace, "Backspace"},
    {PhysicalKey::Delete, "Delete"},
    {PhysicalKey::Tab, "Tab"},
    {PhysicalKey::Space, "Space"},
    {PhysicalKey::ArrowUp, "ArrowUp"},
    {PhysicalKey::ArrowDown, "ArrowDown"},
    {PhysicalKey::ArrowLeft, "ArrowLeft"},
    {PhysicalKey::ArrowRight, "ArrowRight"},
    {PhysicalKey::Home, "Home"},
    {PhysicalKey::End, "End"},
    {PhysicalKey::PageUp, "PageUp"},
    {PhysicalKey::PageDown, "PageDown"},
    {PhysicalKey::Minus, "Minus"},
    {PhysicalKey::Equal, "Equal"},
    {PhysicalKey::BracketLeft, "BracketLeft"},
    {PhysicalKey::BracketRight, "BracketRight"},
    {PhysicalKey::Backslash, "Backslash"},
    {PhysicalKey::Semicolon, "Semicolon"},
    {PhysicalKey::Quote, "Quote"},
    {PhysicalKey::Backquote, "Backquote"},
    {PhysicalKey::Comma, "Comma"},
    {PhysicalKey::Period, "Period"},
    {PhysicalKey::Slash, "Slash"},
    {PhysicalKey::ShiftLeft, "ShiftLeft"},
    {PhysicalKey::ShiftRight, "ShiftRight"},
    {PhysicalKey::ControlLeft, "ControlLeft"},
    {PhysicalKey::ControlRight, "ControlRight"},
    {PhysicalKey::AltLeft, "AltLeft"},
    {PhysicalKey::AltRight, "AltRight"},
    {PhysicalKey::MouseLeft, "MouseLeft"},
    {PhysicalKey::MouseRight, "MouseRight"},
    {PhysicalKey::MouseMiddle, "MouseMiddle"},
    {PhysicalKey::WheelUp, "WheelUp"},
    {PhysicalKey::WheelDown, "WheelDown"},
    {PhysicalKey::PadUp, "PadUp"},
    {PhysicalKey::PadDown, "PadDown"},
    {PhysicalKey::PadLeft, "PadLeft"},
    {PhysicalKey::PadRight, "PadRight"},
    {PhysicalKey::PadSouth, "PadSouth"},
    {PhysicalKey::PadEast, "PadEast"},
    {PhysicalKey::PadWest, "PadWest"},
    {PhysicalKey::PadNorth, "PadNorth"},
    {PhysicalKey::PadLB, "PadLB"},
    {PhysicalKey::PadRB, "PadRB"},
    {PhysicalKey::PadLT, "PadLT"},
    {PhysicalKey::PadRT, "PadRT"},
    {PhysicalKey::PadBack, "PadBack"},
    {PhysicalKey::PadStart, "PadStart"},
    {PhysicalKey::PadL3, "PadL3"},
    {PhysicalKey::PadR3, "PadR3"},
    {PhysicalKey::PadSticks, "PadSticks"},
};

std::string ascii_lower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char raw : s) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

bool is_repeatable(UiAction action) {
    return action == UiAction::Up || action == UiAction::Down || action == UiAction::Left ||
           action == UiAction::Right || action == UiAction::Backspace || action == UiAction::Delete;
}

bool is_text_typing_key(PhysicalKey key) {
    const int k = static_cast<int>(key);
    if (k >= static_cast<int>(PhysicalKey::KeyA) && k <= static_cast<int>(PhysicalKey::KeyZ)) return true;
    if (k >= static_cast<int>(PhysicalKey::Digit0) && k <= static_cast<int>(PhysicalKey::Digit9)) return true;
    return key == PhysicalKey::Space || key == PhysicalKey::Minus || key == PhysicalKey::Equal ||
           key == PhysicalKey::BracketLeft || key == PhysicalKey::BracketRight || key == PhysicalKey::Backslash ||
           key == PhysicalKey::Semicolon || key == PhysicalKey::Quote || key == PhysicalKey::Backquote ||
           key == PhysicalKey::Comma || key == PhysicalKey::Period || key == PhysicalKey::Slash;
}

bool pad_bit_for_key(PhysicalKey key, std::uint32_t& out) {
    switch (key) {
    case PhysicalKey::PadUp: out = kPadUp; return true;
    case PhysicalKey::PadDown: out = kPadDown; return true;
    case PhysicalKey::PadLeft: out = kPadLeft; return true;
    case PhysicalKey::PadRight: out = kPadRight; return true;
    case PhysicalKey::PadSouth: out = kPadA; return true;
    case PhysicalKey::PadEast: out = kPadB; return true;
    case PhysicalKey::PadWest: out = kPadX; return true;
    case PhysicalKey::PadNorth: out = kPadY; return true;
    case PhysicalKey::PadLB: out = kPadLB; return true;
    case PhysicalKey::PadRB: out = kPadRB; return true;
    case PhysicalKey::PadSticks: out = kPadSticks; return true;
    default: return false;
    }
}

std::size_t utf8_next_pos(const std::string& text, std::size_t pos) {
    if (pos >= text.size()) return text.size();
    const unsigned char lead = static_cast<unsigned char>(text[pos]);
    std::size_t len = 1u;
    if ((lead & 0xE0u) == 0xC0u) len = 2u;
    else if ((lead & 0xF0u) == 0xE0u) len = 3u;
    else if ((lead & 0xF8u) == 0xF0u) len = 4u;
    if (pos + len > text.size()) return pos + 1u;
    for (std::size_t i = 1u; i < len; ++i) {
        if ((static_cast<unsigned char>(text[pos + i]) & 0xC0u) != 0x80u) return pos + 1u;
    }
    return pos + len;
}

std::string short_label_for_key(PhysicalKey key) {
    if (key >= PhysicalKey::KeyA && key <= PhysicalKey::KeyZ) {
        const char ch = static_cast<char>('A' + (static_cast<int>(key) - static_cast<int>(PhysicalKey::KeyA)));
        return std::string(1u, ch);
    }
    if (key >= PhysicalKey::Digit0 && key <= PhysicalKey::Digit9) {
        const char ch = static_cast<char>('0' + (static_cast<int>(key) - static_cast<int>(PhysicalKey::Digit0)));
        return std::string(1u, ch);
    }
    switch (key) {
    case PhysicalKey::Escape: return "Esc";
    case PhysicalKey::ArrowUp: return "Up";
    case PhysicalKey::ArrowDown: return "Down";
    case PhysicalKey::ArrowLeft: return "Left";
    case PhysicalKey::ArrowRight: return "Right";
    case PhysicalKey::BracketLeft: return "[";
    case PhysicalKey::BracketRight: return "]";
    case PhysicalKey::Slash: return "/";
    case PhysicalKey::Backspace: return "Bksp";
    case PhysicalKey::Delete: return "Del";
    default: return physical_key_name(key);
    }
}

} // namespace

const char* physical_key_name(PhysicalKey key) {
    for (const KeyNameEntry& entry : kKeyNames) {
        if (entry.key == key) return entry.name;
    }
    return "None";
}

bool parse_physical_key(const std::string& name, PhysicalKey& out) {
    if (name.empty()) return false;
    const std::string low = ascii_lower(name);
    for (const KeyNameEntry& entry : kKeyNames) {
        if (ascii_lower(entry.name) == low) {
            out = entry.key;
            return true;
        }
    }
    // Friendly aliases for manifest default_keys.
    if (low.size() == 1u) {
        const unsigned char c = static_cast<unsigned char>(low[0]);
        if (c >= 'a' && c <= 'z') {
            out = static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::KeyA) + static_cast<int>(c - 'a'));
            return true;
        }
        if (c >= '0' && c <= '9') {
            out = static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::Digit0) + static_cast<int>(c - '0'));
            return true;
        }
        if (c == '/') {
            out = PhysicalKey::Slash;
            return true;
        }
        if (c == '[') {
            out = PhysicalKey::BracketLeft;
            return true;
        }
        if (c == ']') {
            out = PhysicalKey::BracketRight;
            return true;
        }
    }
    if (low == "esc") {
        out = PhysicalKey::Escape;
        return true;
    }
    if (low == "return") {
        out = PhysicalKey::Enter;
        return true;
    }
    if (low == "up") {
        out = PhysicalKey::ArrowUp;
        return true;
    }
    if (low == "down") {
        out = PhysicalKey::ArrowDown;
        return true;
    }
    if (low == "left") {
        out = PhysicalKey::ArrowLeft;
        return true;
    }
    if (low == "right") {
        out = PhysicalKey::ArrowRight;
        return true;
    }
    if (low == "del") {
        out = PhysicalKey::Delete;
        return true;
    }
    return false;
}

bool is_keyboard_key(PhysicalKey key) {
    return key >= PhysicalKey::KeyA && key <= PhysicalKey::AltRight;
}

bool is_gamepad_key(PhysicalKey key) {
    return key >= PhysicalKey::PadUp && key <= PhysicalKey::PadSticks;
}

bool is_mouse_key(PhysicalKey key) {
    return key >= PhysicalKey::MouseLeft && key <= PhysicalKey::WheelDown;
}

bool KeyStateSet::any_keyboard_down() const {
    for (int i = static_cast<int>(PhysicalKey::KeyA); i <= static_cast<int>(PhysicalKey::AltRight); ++i) {
        if (states[static_cast<std::size_t>(i)]) return true;
    }
    return false;
}

bool KeyStateSet::any_gamepad_down() const {
    for (int i = static_cast<int>(PhysicalKey::PadUp); i <= static_cast<int>(PhysicalKey::PadSticks); ++i) {
        if (states[static_cast<std::size_t>(i)]) return true;
    }
    return false;
}

InputBindings InputBindings::default_bindings() {
    InputBindings b;
    b.bind(UiAction::Up, PhysicalKey::ArrowUp);
    b.bind(UiAction::Up, PhysicalKey::KeyW);
    b.bind(UiAction::Up, PhysicalKey::PadUp);

    b.bind(UiAction::Down, PhysicalKey::ArrowDown);
    b.bind(UiAction::Down, PhysicalKey::KeyS);
    b.bind(UiAction::Down, PhysicalKey::PadDown);

    b.bind(UiAction::Left, PhysicalKey::ArrowLeft);
    b.bind(UiAction::Left, PhysicalKey::KeyA);
    b.bind(UiAction::Left, PhysicalKey::PadLeft);

    b.bind(UiAction::Right, PhysicalKey::ArrowRight);
    b.bind(UiAction::Right, PhysicalKey::KeyD);
    b.bind(UiAction::Right, PhysicalKey::PadRight);

    b.bind(UiAction::Pick, PhysicalKey::Enter);
    b.bind(UiAction::Pick, PhysicalKey::Space);
    b.bind(UiAction::Pick, PhysicalKey::MouseLeft);
    b.bind(UiAction::Pick, PhysicalKey::PadSouth);

    b.bind(UiAction::Back, PhysicalKey::Escape);
    b.bind(UiAction::Back, PhysicalKey::MouseRight);
    b.bind(UiAction::Back, PhysicalKey::PadEast);

    b.bind(UiAction::Extra, PhysicalKey::KeyF);
    b.bind(UiAction::Extra, PhysicalKey::PadNorth);

    b.bind(UiAction::Secondary, PhysicalKey::PadWest);

    b.bind(UiAction::PrevTab, PhysicalKey::BracketLeft);
    b.bind(UiAction::PrevTab, PhysicalKey::PadLB);

    b.bind(UiAction::NextTab, PhysicalKey::BracketRight);
    b.bind(UiAction::NextTab, PhysicalKey::PadRB);

    b.bind(UiAction::ToggleQuickMenu, PhysicalKey::F2);
    b.bind(UiAction::ToggleQuickMenu, PhysicalKey::PadSticks);

    b.bind(UiAction::ToggleChat, PhysicalKey::F3);
    b.bind(UiAction::ToggleChat, PhysicalKey::Slash);

    b.bind(UiAction::ToggleRoster, PhysicalKey::Tab);
    b.bind(UiAction::OpenInvite, PhysicalKey::F4);
    b.bind(UiAction::Backspace, PhysicalKey::Backspace);
    b.bind(UiAction::Delete, PhysicalKey::Delete);

    b.bind(UiAction::Confirm, PhysicalKey::Enter);
    b.bind(UiAction::Confirm, PhysicalKey::PadSouth);
    return b;
}

void InputBindings::clear_action(UiAction action) {
    const std::size_t idx = static_cast<std::size_t>(action);
    if (idx < kUiActionCount) keys[idx].clear();
}

void InputBindings::bind(UiAction action, PhysicalKey key, bool replace_device_bindings) {
    const std::size_t idx = static_cast<std::size_t>(action);
    if (idx >= kUiActionCount || key == PhysicalKey::None) return;
    auto& list = keys[idx];
    if (replace_device_bindings) {
        const bool want_kb = is_keyboard_key(key);
        const bool want_pad = is_gamepad_key(key);
        const bool want_mouse = is_mouse_key(key);
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [&](PhysicalKey existing) {
                                      return (want_kb && is_keyboard_key(existing)) ||
                                             (want_pad && is_gamepad_key(existing)) ||
                                             (want_mouse && is_mouse_key(existing));
                                  }),
                   list.end());
    }
    if (std::find(list.begin(), list.end(), key) == list.end()) {
        list.push_back(key);
    }
}

void InputBindings::apply_manifest_keys(const std::map<std::string, std::string>& manifest_keys) {
    for (const auto& entry : manifest_keys) {
        PhysicalKey key = PhysicalKey::None;
        if (!parse_physical_key(entry.second, key)) continue;
        const std::string low = ascii_lower(entry.first);
        if (low == "quick_menu") bind(UiAction::ToggleQuickMenu, key, true);
        else if (low == "chat") bind(UiAction::ToggleChat, key, true);
        else if (low == "roster") bind(UiAction::ToggleRoster, key, true);
        else if (low == "invite") bind(UiAction::OpenInvite, key, true);
        else if (low == "pick") bind(UiAction::Pick, key, true);
        else if (low == "back") bind(UiAction::Back, key, true);
        else if (low == "extra") bind(UiAction::Extra, key, true);
        else if (low == "prev_tab") bind(UiAction::PrevTab, key, true);
        else if (low == "next_tab") bind(UiAction::NextTab, key, true);
    }
}

std::string InputBindings::primary_keyboard_label(UiAction action) const {
    const std::size_t idx = static_cast<std::size_t>(action);
    if (idx >= kUiActionCount) return {};
    for (PhysicalKey k : keys[idx]) {
        if (is_keyboard_key(k)) return short_label_for_key(k);
    }
    return {};
}

bool InputBindings::is_action_held(UiAction action, const KeyStateSet& key_states, std::uint32_t pad_bits,
                                   const MouseInput& mouse, bool text_field_active) const {
    const std::size_t idx = static_cast<std::size_t>(action);
    if (idx >= kUiActionCount) return false;
    for (PhysicalKey k : keys[idx]) {
        if (text_field_active && is_text_typing_key(k)) continue;
        if (key_states.down(k)) return true;
        std::uint32_t bit = 0u;
        if (pad_bit_for_key(k, bit) && (pad_bits & bit) != 0u) return true;
        if (!text_field_active) {
            if (k == PhysicalKey::MouseLeft && mouse.clicked) return true;
            if (k == PhysicalKey::MouseRight && mouse.cancelled) return true;
        }
    }
    return false;
}

std::string us_layout_fallback_text(const KeyStateSet& now, const KeyStateSet& prev) {
    std::string out;
    const bool shift = now.down(PhysicalKey::ShiftLeft) || now.down(PhysicalKey::ShiftRight);
    for (int i = 0; i < 26; ++i) {
        const auto key = static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::KeyA) + i);
        if (now.down(key) && !prev.down(key)) {
            out.push_back(static_cast<char>((shift ? 'A' : 'a') + i));
        }
    }
    static constexpr const char* kShiftDigits = ")!@#$%^&*(";
    for (int i = 0; i < 10; ++i) {
        const auto key = static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::Digit0) + i);
        if (now.down(key) && !prev.down(key)) {
            out.push_back(shift ? kShiftDigits[i] : static_cast<char>('0' + i));
        }
    }
    const auto emit_pair = [&](PhysicalKey key, char lo, char hi) {
        if (now.down(key) && !prev.down(key)) out.push_back(shift ? hi : lo);
    };
    emit_pair(PhysicalKey::Space, ' ', ' ');
    emit_pair(PhysicalKey::Minus, '-', '_');
    emit_pair(PhysicalKey::Equal, '=', '+');
    emit_pair(PhysicalKey::BracketLeft, '[', '{');
    emit_pair(PhysicalKey::BracketRight, ']', '}');
    emit_pair(PhysicalKey::Backslash, '\\', '|');
    emit_pair(PhysicalKey::Semicolon, ';', ':');
    emit_pair(PhysicalKey::Quote, '\'', '"');
    emit_pair(PhysicalKey::Backquote, '`', '~');
    emit_pair(PhysicalKey::Comma, ',', '<');
    emit_pair(PhysicalKey::Period, '.', '>');
    emit_pair(PhysicalKey::Slash, '/', '?');
    return out;
}

void erase_last_utf8_codepoint(std::string& text) {
    if (text.empty()) return;
    std::size_t pos = text.size() - 1u;
    while (pos > 0u && (static_cast<unsigned char>(text[pos]) & 0xC0u) == 0x80u) {
        --pos;
    }
    text.erase(pos);
}

std::string sanitize_paste_text(const std::string& raw, std::size_t max_bytes) {
    std::string cleaned;
    cleaned.reserve(std::min(raw.size(), max_bytes));
    std::size_t pos = 0u;
    while (pos < raw.size()) {
        const std::size_t next = utf8_next_pos(raw, pos);
        const std::size_t len = next - pos;
        if (cleaned.size() + len > max_bytes) break;
        if (len == 1u) {
            const unsigned char c = static_cast<unsigned char>(raw[pos]);
            if (c == '\r' || c == '\n' || c == '\t') {
                cleaned.push_back(' ');
            } else if (c >= 0x20u && c != 0x7Fu) {
                cleaned.push_back(static_cast<char>(c));
            }
        } else {
            cleaned.append(raw, pos, len);
        }
        pos = next;
    }
    return cleaned;
}

void append_utf8_bounded(std::string& dst, const std::string& add, std::size_t max_bytes) {
    std::size_t pos = 0u;
    while (pos < add.size()) {
        const std::size_t next = utf8_next_pos(add, pos);
        const std::size_t len = next - pos;
        if (dst.size() + len > max_bytes) break;
        dst.append(add, pos, len);
        pos = next;
    }
}

void InputProcessor::reset() {
    was_panel_open_ = false;
    prev_held_.fill(false);
    ignored_until_release_.fill(false);
    hold_sec_.fill(0.0f);
    prev_keys_.clear();
}

ProcessedInput InputProcessor::process(const InputFrame& frame, bool panel_open, bool text_field_active,
                                       const InputBindings& bindings, const RepeatConfig& repeat) {
    ProcessedInput out;
    const bool stopped_for_state = !frame.focused || frame.game_menu_open;
    const bool stalled = frame.dt_sec <= 0.0f || frame.dt_sec >= 0.5f;
    out.stop_capture_reason_focus_or_menu = stopped_for_state || stalled;
    out.hide_input_from_game = panel_open && !out.stop_capture_reason_focus_or_menu;

    const std::uint32_t combined_pad = frame.pad_buttons | pad_stick(frame.stick_lx, frame.stick_ly);
    const bool panel_just_opened = panel_open && !was_panel_open_;

    std::array<bool, kUiActionCount> held{};
    for (std::size_t i = 0u; i < kUiActionCount; ++i) {
        const auto act = static_cast<UiAction>(i);
        held[i] = bindings.is_action_held(act, frame.keys, combined_pad, frame.mouse, text_field_active);
        if (panel_just_opened && held[i]) {
            ignored_until_release_[i] = true;
        }
        if (!held[i]) {
            ignored_until_release_[i] = false;
            hold_sec_[i] = 0.0f;
            continue;
        }
        if (ignored_until_release_[i]) {
            continue;
        }
        if (!prev_held_[i]) {
            out.triggered[i] = true;
            hold_sec_[i] = 0.0f;
        } else if (is_repeatable(act) && frame.dt_sec > 0.0f && frame.dt_sec < 0.5f) {
            hold_sec_[i] += frame.dt_sec;
            if (hold_sec_[i] >= repeat.initial_delay_sec) {
                const float interval = repeat.repeat_interval_sec > 0.01f ? repeat.repeat_interval_sec : 0.09f;
                hold_sec_[i] -= interval;
                out.triggered[i] = true;
            }
        }
    }

    // Mouse wheel scrolls lists without touching text fields.
    if (panel_open && !text_field_active) {
        if (frame.mouse.scroll < 0) out.triggered[static_cast<std::size_t>(UiAction::Up)] = true;
        else if (frame.mouse.scroll > 0) out.triggered[static_cast<std::size_t>(UiAction::Down)] = true;
    }

    const bool ctrl_held = frame.keys.down(PhysicalKey::ControlLeft) || frame.keys.down(PhysicalKey::ControlRight);
    const bool ctrl_v = ctrl_held && frame.keys.down(PhysicalKey::KeyV) && !prev_keys_.down(PhysicalKey::KeyV);
    if (text_field_active && (frame.paste_requested || ctrl_v)) {
        out.paste_triggered = true;
        out.triggered[static_cast<std::size_t>(UiAction::Paste)] = true;
        out.pasted_utf8 = sanitize_paste_text(frame.pasted_utf8, 256u);
    }

    if (text_field_active && frame.focused && !frame.game_menu_open) {
        if (frame.text_from_os || !frame.utf8_text.empty()) {
            out.typed_utf8 = frame.utf8_text;
        } else if (frame.allow_us_fallback && !ctrl_held) {
            out.typed_utf8 = us_layout_fallback_text(frame.keys, prev_keys_);
        }
    }

    was_panel_open_ = panel_open;
    prev_held_ = held;
    prev_keys_ = frame.keys;
    return out;
}

void InputGate::reset() {
    prev_raw_.clear();
    hidden_.clear();
}

KeyStateSet InputGate::filter_for_game(bool hide_new_presses, bool focused, bool game_menu_open, float dt_sec,
                                       const KeyStateSet& raw_keys) {
    const bool stalled = dt_sec < 0.0f || dt_sec >= 0.5f;
    const bool effective_hide = hide_new_presses && focused && !game_menu_open && !stalled;
    KeyStateSet out;
    for (std::size_t i = 1u; i < kPhysicalKeyCount; ++i) {
        const bool down = raw_keys.states[i];
        if (!down) {
            hidden_.states[i] = false;
        } else if (effective_hide && !prev_raw_.states[i]) {
            hidden_.states[i] = true;
        }
        out.states[i] = down && !hidden_.states[i];
    }
    prev_raw_ = raw_keys;
    return out;
}

} // namespace psynet_ui
