#pragma once

// Action-template input hints, 1-frame device switching with stick-drift rejection,
// multi-vendor gamepad names, and simple theme-colored vector button shapes.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/theme.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

enum class GamepadStyle : std::uint8_t {
    Xbox = 0,
    PlayStation = 1,
    Nintendo = 2,
    SteamDeck = 3,
};

enum class ButtonGlyphShape : std::uint8_t {
    KeyCap = 0,
    Circle = 1,
    Pill = 2,
    DPad = 3,
    Diamond = 4,
};

struct ActionGlyph {
    std::string label;
    ButtonGlyphShape shape = ButtonGlyphShape::KeyCap;
};

class HintDeviceTracker {
public:
    static constexpr int kStickSwitchDeadzone = kPadStickPush;
    static constexpr float kMouseSwitchThreshold = 4.0f;

    InputDevice update(const InputFrame& frame);

    InputDevice device() const { return device_; }
    GamepadStyle gamepad_style() const { return style_; }
    void set_gamepad_style(GamepadStyle style) { style_ = style; }

private:
    InputDevice device_ = InputDevice::KeyboardMouse;
    GamepadStyle style_ = GamepadStyle::Xbox;
};

ActionGlyph glyph_for_placeholder(const std::string& name, InputDevice device, GamepadStyle style,
                                  const InputBindings& bindings);

std::string format_hint_template(const std::string& tmpl, InputDevice device, GamepadStyle style,
                                 const InputBindings& bindings);

struct HintSegment {
    bool is_glyph = false;
    std::string text;
    ActionGlyph glyph;
};

std::vector<HintSegment> parse_hint_segments(const std::string& tmpl, InputDevice device, GamepadStyle style,
                                             const InputBindings& bindings);

void draw_button_glyph(DrawList& list, Rect box, const ActionGlyph& glyph, const Theme& theme, float font_size,
                       float alpha_scale, const TextMeasurer& measurer, const char* role = "hint_glyph");

} // namespace psynet_ui
