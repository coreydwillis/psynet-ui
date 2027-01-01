#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace psynet_ui {

// How long the character at the start of `text` is in bytes, and whether it's valid UTF-8. An invalid byte
// counts as one character, so nothing is skipped or read past the end. Zero bytes when `text` is empty.
struct TextStep {
    std::size_t bytes = 0;
    bool valid = false;
};
TextStep next_character(std::string_view text);

// How wide text is. Layout asks only this, so every backend gets the same boxes and line ends.
class Font {
public:
    virtual ~Font() = default;
    // In layout pixels, for one line of UTF-8
    virtual float width(std::string_view text, float size, bool bold) const = 0;
};

// Every character has the same width, 9 pixels at size 16, about the same as Consolas. #6 replaces it with
// the real widths of a bundled font.
class StandInFont final : public Font {
public:
    float width(std::string_view text, float size, bool bold) const override;
};

// `text`, or as much of its start as fits in `max_width` with "..." after it. Characters are never split.
// Empty when not even the dots fit.
std::string fit_text(std::string_view text, float max_width, const Font& font, float size, bool bold);

} // namespace psynet_ui
