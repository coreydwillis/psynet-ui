#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace psynet_ui {

// What a color is for. Layout names these, and a palette says what they look like, so a theme can change
// them in one place. Only the colors in use so far are here. #5 replaces the palette with theme files.
enum class Color : std::uint8_t {
    Panel,           // the fill behind a panel or message
    Text,
    TextShadow,
    FrameRate,
    StatusOff,
    StatusConnecting,
    StatusConnected,
    StatusProblem,
    MessageInfo,
    MessageSuccess,
    MessageAlert,
    MessageCelebrate,
    MessageWhisper,
};
inline constexpr std::size_t kColorCount = static_cast<std::size_t>(Color::MessageWhisper) + 1;

// The name in theme files and draw lists, such as "status_connected"
const char* color_name(Color color);

struct Rgba {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
};

struct Palette {
    std::array<Rgba, kColorCount> colors{};

    // The color with its own opacity times `alpha`
    Rgba get(Color color, std::uint8_t alpha = 255) const;
};

// Brain Tumbler's colors, until there are themes
const Palette& stand_in_palette();

} // namespace psynet_ui
