#include "psynet_ui/text.h"

#include <cstdint>

namespace psynet_ui {

TextStep next_character(std::string_view text) {
    if (text.empty()) return {};
    const auto at = [&](std::size_t i) { return static_cast<std::uint8_t>(text[i]); };
    const std::uint8_t first = at(0);
    if (first < 0x80) return {1, true};
    const std::size_t bytes = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
    if (first < 0xC2 || first > 0xF4 || text.size() < bytes) return {1, false};
    for (std::size_t i = 1; i < bytes; ++i) {
        if ((at(i) & 0xC0) != 0x80) return {1, false};
    }
    // Longer than it needs to be, half of a UTF-16 pair, or past the last character
    const std::uint8_t second = at(1);
    if ((first == 0xE0 && second < 0xA0) || (first == 0xED && second > 0x9F) || (first == 0xF0 && second < 0x90) ||
        (first == 0xF4 && second > 0x8F)) {
        return {1, false};
    }
    return {bytes, true};
}

float StandInFont::width(std::string_view text, float size, bool) const {
    std::size_t characters = 0;
    while (!text.empty()) {
        text.remove_prefix(next_character(text).bytes);
        ++characters;
    }
    return static_cast<float>(characters) * size * 0.5625f;
}

std::string fit_text(std::string_view text, float max_width, const Font& font, float size, bool bold) {
    if (font.width(text, size, bold) <= max_width) return std::string(text);
    std::string fitted;
    std::size_t end = 0;
    std::string next = "...";
    while (font.width(next, size, bold) <= max_width) {
        fitted = next;
        if (end == text.size()) break;
        end += next_character(text.substr(end)).bytes;
        next = std::string(text.substr(0, end)) + "...";
    }
    return fitted;
}

} // namespace psynet_ui
