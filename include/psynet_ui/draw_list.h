#pragma once

#include "psynet_ui/colors.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

// In layout pixels, from the top left
struct Rect {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
};

// One thing to draw. What `rect` and `size` mean depends on the kind.
struct DrawCommand {
    enum class Kind : std::uint8_t {
        Fill,         // a filled rectangle
        Outline,      // a rectangle's edge, `size` thick and inside `rect`
        Circle,       // a filled circle that touches the sides of `rect`
        CircleLine,   // its edge, `size` thick and inside `rect`
        Line,         // from (x, y) to (x + w, y + h), `size` thick
        Text,         // one line of UTF-8 in a font of `size`, from the left and centered in `rect`'s height
        Clip,         // only what's in `rect` shows from here on
    };
    Kind kind = Kind::Fill;
    Rect rect;
    float size = 0.0f;
    Color color = Color::Panel;
    std::uint8_t alpha = 255; // times the color's own opacity
    bool bold = false;
    std::string text;
};

// Everything the overlay shows in one frame, in the order it's drawn. Backends draw this and decide nothing
// about places, colors or text. Multiply by `scale` to get real pixels.
class DrawList {
public:
    DrawList() = default;
    // For a screen in real pixels and the UI Scale setting, see ui_scale.h. Empty when the screen has no size.
    DrawList(int screen_w, int screen_h, int ui_scale_percent);

    float width() const { return width_; }
    float height() const { return height_; }
    float scale() const { return scale_; }
    Rect screen() const { return {0.0f, 0.0f, width_, height_}; }
    const std::vector<DrawCommand>& commands() const { return commands_; }

    // Nothing is added when it couldn't be seen: no size, no opacity or no text
    void fill(const Rect& rect, Color color, std::uint8_t alpha = 255);
    void outline(const Rect& rect, float thickness, Color color, std::uint8_t alpha = 255);
    void circle(float center_x, float center_y, float radius, Color color, std::uint8_t alpha = 255);
    void circle_line(float center_x, float center_y, float radius, float thickness, Color color, std::uint8_t alpha = 255);
    void line(float x1, float y1, float x2, float y2, float thickness, Color color, std::uint8_t alpha = 255);
    void text(const Rect& rect, std::string_view text, float size, bool bold, Color color, std::uint8_t alpha = 255);

    // Shows only what's in `rect`, and in the clip around it, until the pop_clip that goes with it
    void push_clip(const Rect& rect);
    void pop_clip();

private:
    float width_ = 0.0f, height_ = 0.0f, scale_ = 1.0f;
    std::vector<DrawCommand> commands_;
    std::vector<Rect> clips_;
};

// The list as readable text, one line for each command, for tests and bug reports. It's the same on every
// system and in every language. It shows the text on screen, so a report has to leave out secrets first.
std::string to_text(const DrawList& list);

} // namespace psynet_ui
