#include "psynet_ui/screen_keyboard.h"

#include "psynet_ui/layout.h"
#include "psynet_ui/strings.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace psynet_ui {

namespace {

constexpr int kGridRows = 5;
constexpr int kGridCols = 10;

constexpr std::array<std::array<const char*, kGridCols>, kGridRows> kLower = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "-"},
    {"z", "x", "c", "v", "b", "n", "m", ".", "_", "/"},
    {"@", "#", ":", ";", ",", "'", "!", "?", "&", "+"},
}};

constexpr std::array<std::array<const char*, kGridCols>, kGridRows> kUpper = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "-"},
    {"Z", "X", "C", "V", "B", "N", "M", ".", "_", "/"},
    {"(", ")", "$", "%", "^", "*", "\"", "<", ">", "~"},
}};

constexpr std::array<std::array<const char*, kGridCols>, kGridRows> kSymbols = {{
    {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"},
    {"-", "_", "=", "+", "[", "]", "{", "}", "\\", "|"},
    {";", ":", "'", "\"", ",", ".", "<", ">", "/", "?"},
    {"`", "~", "1", "2", "3", "4", "5", "6", "7", "8"},
    {"9", "0", " ", " ", " ", " ", " ", " ", " ", " "},
}};

constexpr std::array<std::array<const char*, kGridCols>, kGridRows> kAccentsLower = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"\xC3\xA4", "\xC3\xB6", "\xC3\xBC", "\xC3\x9F", "\xC3\xA9", "\xC3\xA8", "\xC3\xAA", "\xC3\xAB", "\xC3\xA0",
     "\xC3\xA2"}, // ä ö ü ß é è ê ë à â
    {"\xC3\xA7", "\xC3\xB9", "\xC3\xBB", "\xC3\xAE", "\xC3\xAF", "\xC3\xB4", "\xC5\x93", "\xC3\xB1", "\xC3\xA1",
     "\xC3\xAD"}, // ç ù û î ï ô œ ñ á í
    {"\xC3\xB3", "\xC3\xBA", "\xC5\x82", "\xC5\x9B", "\xC4\x87", "\xC5\xBA", "\xC5\xBC", "\xC5\x84", "\xC4\x85",
     "\xC4\x99"}, // ó ú ł ś ć ź ż ń ą ę
    {"@", "#", ":", ";", ",", "'", "!", "?", ".", "-"},
}};

constexpr std::array<std::array<const char*, kGridCols>, kGridRows> kAccentsUpper = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"\xC3\x84", "\xC3\x96", "\xC3\x9C", "\xE1\xBA\x9E", "\xC3\x89", "\xC3\x88", "\xC3\x8A", "\xC3\x8B", "\xC3\x80",
     "\xC3\x82"}, // Ä Ö Ü ẞ É È Ê Ë À Â
    {"\xC3\x87", "\xC3\x99", "\xC3\x9B", "\xC3\x8E", "\xC3\x8F", "\xC3\x94", "\xC5\x92", "\xC3\x91", "\xC3\x81",
     "\xC3\x8D"}, // Ç Ù Û Î Ï Ô Œ Ñ Á Í
    {"\xC3\x93", "\xC3\x9A", "\xC5\x81", "\xC5\x9A", "\xC4\x86", "\xC5\xB9", "\xC5\xBB", "\xC5\x83", "\xC4\x84",
     "\xC4\x98"}, // Ó Ú Ł Ś Ć Ź Ż Ń Ą Ę
    {"(", ")", "$", "%", "^", "*", "\"", "<", ">", "~"},
}};

constexpr std::array<std::array<const char*, kGridCols>, 4> kRoomCode = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "-"},
    {"Z", "X", "C", "V", "B", "N", "M", "-", "-", "-"},
}};

constexpr std::array<std::array<const char*, kGridCols>, 4> kAddress = {{
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", ":"},
    {"z", "x", "c", "v", "b", "n", "m", ".", "-", "/"},
}};

} // namespace

const char* ScreenKeyboard::hint_string_id() noexcept {
    return str_id::kKeyboardHint;
}

std::string ScreenKeyboard::hint_template(const StringCatalog* strings) {
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    return tr.get(str_id::kKeyboardHint);
}

void ScreenKeyboard::set_field_kind(KeyboardFieldKind kind, bool system_keyboard_available) {
    field_kind_ = kind;
    system_keyboard_available_ = system_keyboard_available;
    reset();
    if (kind == KeyboardFieldKind::RoomCode) {
        page_ = KeyboardPage::Upper;
        shift_ = true;
    }
}

void ScreenKeyboard::set_page(KeyboardPage page) {
    page_ = page;
    shift_ = (page == KeyboardPage::Upper);
}

void ScreenKeyboard::cycle_page(int delta) {
    if (field_kind_ == KeyboardFieldKind::RoomCode || field_kind_ == KeyboardFieldKind::Address) return;
    constexpr int kPages = 4;
    const int cur = static_cast<int>(page_);
    const int next = ((cur + delta) % kPages + kPages) % kPages;
    set_page(static_cast<KeyboardPage>(next));
}

std::string ScreenKeyboard::format_field_display(const std::string& raw_text) const {
    if (field_kind_ != KeyboardFieldKind::Password || reveal_password_) return raw_text;
    return std::string(utf8_codepoint_count(raw_text), '*');
}

void ScreenKeyboard::reset() {
    row_ = 1;
    col_ = 0;
    shift_ = (field_kind_ == KeyboardFieldKind::RoomCode);
    page_ = shift_ ? KeyboardPage::Upper : KeyboardPage::Lower;
    reveal_password_ = false;
    held_ = 0;
    held_sec_ = 0.0f;
}

int ScreenKeyboard::key_row_count() const {
    return (field_kind_ == KeyboardFieldKind::RoomCode || field_kind_ == KeyboardFieldKind::Address) ? 4 : kGridRows;
}

int ScreenKeyboard::key_col_count() const { return kGridCols; }

std::vector<ScreenKeyboard::KeyAction> ScreenKeyboard::action_row() const {
    if (field_kind_ == KeyboardFieldKind::RoomCode) {
        return {KeyAction::Delete, KeyAction::Done};
    }
    if (field_kind_ == KeyboardFieldKind::Address) {
        return {KeyAction::Underscore, KeyAction::Delete, KeyAction::Done};
    }
    if (field_kind_ == KeyboardFieldKind::Password) {
        return {KeyAction::Shift, KeyAction::Page, KeyAction::ToggleReveal,
                KeyAction::Space, KeyAction::Delete, KeyAction::Done};
    }
    return {KeyAction::Shift, KeyAction::Page, KeyAction::Space, KeyAction::Delete, KeyAction::Done};
}

std::string ScreenKeyboard::action_label(KeyAction action, const StringCatalog& strings) const {
    switch (action) {
    case KeyAction::Shift:
        return strings.get(shift_ ? str_id::kKeyboardActionShiftOn : str_id::kKeyboardActionShift);
    case KeyAction::Page:
        return strings.get(str_id::kKeyboardActionPage);
    case KeyAction::ToggleReveal:
        return strings.get(reveal_password_ ? str_id::kKeyboardActionHide : str_id::kKeyboardActionShow);
    case KeyAction::Space:
        return strings.get(str_id::kKeyboardActionSpace);
    case KeyAction::Underscore:
        return "_";
    case KeyAction::Delete:
        return strings.get(str_id::kKeyboardActionDelete);
    case KeyAction::Done:
    default:
        return strings.get(str_id::kKeyboardActionDone);
    }
}

std::string ScreenKeyboard::cell_at(int row, int col) const {
    const auto r = static_cast<std::size_t>(row);
    const auto c = static_cast<std::size_t>(col);
    if (field_kind_ == KeyboardFieldKind::RoomCode) return kRoomCode[r][c];
    if (field_kind_ == KeyboardFieldKind::Address) return kAddress[r][c];
    switch (page_) {
    case KeyboardPage::Symbols: return kSymbols[r][c];
    case KeyboardPage::Accents: return (shift_ ? kAccentsUpper : kAccentsLower)[r][c];
    case KeyboardPage::Upper: return kUpper[r][c];
    case KeyboardPage::Lower:
    default: return (shift_ ? kUpper : kLower)[r][c];
    }
}

std::string ScreenKeyboard::mark(const std::string& text, bool on) { return on ? "[" + text + "]" : " " + text + " "; }

void ScreenKeyboard::emit_cell(const std::string& cell, Result& out) const {
    out.text = cell;
    out.typed = (cell.size() == 1u) ? cell[0] : '\0';
}

ScreenKeyboard::Result ScreenKeyboard::tick(std::uint32_t pad, std::uint32_t before, float dt) {
    Result out;
    if (system_keyboard_available_) {
        if ((pad & ~before) != 0u) out.request_system_keyboard = true;
        return out;
    }

    const std::uint32_t pressed = pad & ~before;
    if (pressed & kPadLB) {
        cycle_page(-1);
        return out;
    }
    if (pressed & kPadRB) {
        cycle_page(1);
        return out;
    }

    move(pad & (kPadUp | kPadDown | kPadLeft | kPadRight), before, dt);
    if (pressed & kPadX) {
        out.erase = true;
        return out;
    }
    if ((pressed & kPadY) && field_kind_ != KeyboardFieldKind::RoomCode) {
        emit_cell(" ", out);
        return out;
    }
    if (pressed & kPadA) {
        const int key_rows = key_row_count();
        if (row_ < key_rows) {
            emit_cell(cell_at(row_, col_), out);
        } else {
            const std::vector<KeyAction> acts = action_row();
            const KeyAction act = acts[static_cast<std::size_t>(col_)];
            switch (act) {
            case KeyAction::Shift:
                shift_ = !shift_;
                if (page_ == KeyboardPage::Lower && shift_) page_ = KeyboardPage::Upper;
                else if (page_ == KeyboardPage::Upper && !shift_) page_ = KeyboardPage::Lower;
                break;
            case KeyAction::Page:
                cycle_page(1);
                break;
            case KeyAction::ToggleReveal:
                reveal_password_ = !reveal_password_;
                out.toggle_reveal = true;
                break;
            case KeyAction::Space:
                emit_cell(" ", out);
                break;
            case KeyAction::Underscore:
                emit_cell("_", out);
                break;
            case KeyAction::Delete:
                out.erase = true;
                break;
            case KeyAction::Done:
            default:
                out.done = true;
                break;
            }
        }
    }
    return out;
}

std::vector<std::string> ScreenKeyboard::lines(const StringCatalog* strings) const {
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    std::vector<std::string> out;
    const int key_rows = key_row_count();
    const int cols = key_col_count();
    for (int r = 0; r < key_rows; ++r) {
        std::string line;
        for (int c = 0; c < cols; ++c) {
            line += mark(cell_at(r, c), r == row_ && c == col_);
        }
        out.push_back(std::move(line));
    }
    std::string last;
    const std::vector<KeyAction> acts = action_row();
    for (std::size_t c = 0u; c < acts.size(); ++c) {
        last += mark(action_label(acts[c], tr), row_ == key_rows && static_cast<int>(c) == col_);
    }
    out.push_back(std::move(last));
    return out;
}

void ScreenKeyboard::move(std::uint32_t way, std::uint32_t before, float dt) {
    if (way == 0u || (way & ~before) != 0u || way != held_) {
        held_sec_ = 0.0f;
        held_ = way;
        step(way & ~before);
        return;
    }
    held_sec_ += dt;
    if (held_sec_ < 0.35f) return;
    held_sec_ -= 0.09f;
    step(way);
}

void ScreenKeyboard::step(std::uint32_t way) {
    const int key_rows = key_row_count();
    const int total_rows = key_rows + 1;
    const int cols = key_col_count();
    const int act_count = static_cast<int>(action_row().size());
    const int before = row_;
    if (way & kPadUp) row_ = (row_ + total_rows - 1) % total_rows;
    if (way & kPadDown) row_ = (row_ + 1) % total_rows;
    if (before != key_rows && row_ == key_rows) {
        col_ = col_ * act_count / cols;
    } else if (before == key_rows && row_ != key_rows) {
        col_ = (col_ * cols + cols / 2) / act_count;
    }
    const int n = (row_ == key_rows) ? act_count : cols;
    if (way & kPadLeft) col_ = (col_ + n - 1) % n;
    if (way & kPadRight) col_ = (col_ + 1) % n;
}

} // namespace psynet_ui
