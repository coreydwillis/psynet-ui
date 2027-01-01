#include "psynet_ui/hints.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace psynet_ui {

InputDevice HintDeviceTracker::update(const InputFrame& frame) {
    const bool pad_stick_active =
        std::abs(frame.stick_lx) >= kStickSwitchDeadzone || std::abs(frame.stick_ly) >= kStickSwitchDeadzone;
    const bool pad_active = frame.pad_buttons != 0u || frame.keys.any_gamepad_down() || pad_stick_active;
    const float mouse_motion = std::fabs(frame.mouse.dx) + std::fabs(frame.mouse.dy);
    const bool kb_mouse_active = frame.keys.any_keyboard_down() || !frame.utf8_text.empty() || frame.mouse.clicked ||
                                 frame.mouse.cancelled || frame.mouse.scroll != 0 ||
                                 mouse_motion >= kMouseSwitchThreshold;

    if (pad_active) {
        device_ = InputDevice::Gamepad;
    } else if (kb_mouse_active) {
        device_ = InputDevice::KeyboardMouse;
    }
    return device_;
}

ActionGlyph glyph_for_placeholder(const std::string& name, InputDevice device, GamepadStyle style,
                                  const InputBindings& bindings) {
    if (device == InputDevice::Gamepad) {
        const auto pick_label = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation: return "Cross";
            case GamepadStyle::Nintendo:
            case GamepadStyle::SteamDeck:
            case GamepadStyle::Xbox:
            default: return "A";
            }
        };
        const auto back_label = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation: return "Circle";
            case GamepadStyle::Nintendo:
            case GamepadStyle::SteamDeck:
            case GamepadStyle::Xbox:
            default: return "B";
            }
        };
        const auto extra_label = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation: return "Triangle";
            case GamepadStyle::Nintendo: return "X";
            case GamepadStyle::SteamDeck:
            case GamepadStyle::Xbox:
            default: return "Y";
            }
        };
        const auto sec_label = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation: return "Square";
            case GamepadStyle::Nintendo: return "Y";
            case GamepadStyle::SteamDeck:
            case GamepadStyle::Xbox:
            default: return "X";
            }
        };
        const auto prev_tab = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation:
            case GamepadStyle::SteamDeck: return "L1";
            case GamepadStyle::Nintendo: return "L";
            case GamepadStyle::Xbox:
            default: return "LB";
            }
        };
        const auto next_tab = [&]() -> const char* {
            switch (style) {
            case GamepadStyle::PlayStation:
            case GamepadStyle::SteamDeck: return "R1";
            case GamepadStyle::Nintendo: return "R";
            case GamepadStyle::Xbox:
            default: return "RB";
            }
        };
        const char* sticks = (style == GamepadStyle::Xbox) ? "LS+RS" : "L3+R3";

        if (name == "nav" || name == "nav_lr") return ActionGlyph{"D-Pad", ButtonGlyphShape::DPad};
        if (name == "up") return ActionGlyph{"Up", ButtonGlyphShape::DPad};
        if (name == "down") return ActionGlyph{"Down", ButtonGlyphShape::DPad};
        if (name == "left") return ActionGlyph{"Left", ButtonGlyphShape::DPad};
        if (name == "right") return ActionGlyph{"Right", ButtonGlyphShape::DPad};
        if (name == "pick") {
            return ActionGlyph{pick_label(), style == GamepadStyle::PlayStation ? ButtonGlyphShape::Pill
                                                                                : ButtonGlyphShape::Circle};
        }
        if (name == "back") {
            return ActionGlyph{back_label(), style == GamepadStyle::PlayStation ? ButtonGlyphShape::Pill
                                                                                : ButtonGlyphShape::Circle};
        }
        if (name == "extra") {
            return ActionGlyph{extra_label(), style == GamepadStyle::PlayStation ? ButtonGlyphShape::Diamond
                                                                                 : ButtonGlyphShape::Circle};
        }
        if (name == "secondary" || name == "erase") {
            return ActionGlyph{sec_label(), style == GamepadStyle::PlayStation ? ButtonGlyphShape::Pill
                                                                               : ButtonGlyphShape::Circle};
        }
        if (name == "space") {
            return ActionGlyph{extra_label(), ButtonGlyphShape::Circle};
        }
        if (name == "prev_tab") return ActionGlyph{prev_tab(), ButtonGlyphShape::Pill};
        if (name == "next_tab") return ActionGlyph{next_tab(), ButtonGlyphShape::Pill};
        if (name == "tabs") {
            return ActionGlyph{std::string(prev_tab()) + "/" + next_tab(), ButtonGlyphShape::Pill};
        }
        if (name == "quick_menu") return ActionGlyph{sticks, ButtonGlyphShape::Pill};
        if (name == "chat") return ActionGlyph{"View", ButtonGlyphShape::Pill};
        if (name == "roster") return ActionGlyph{"Menu", ButtonGlyphShape::Pill};
        if (name == "invite") return ActionGlyph{extra_label(), ButtonGlyphShape::Circle};
        if (name == "paste") return ActionGlyph{sec_label(), ButtonGlyphShape::Circle};
        return ActionGlyph{};
    }

    auto kb = [&](UiAction act, const char* fallback) -> ActionGlyph {
        const std::string lbl = bindings.primary_keyboard_label(act);
        return ActionGlyph{lbl.empty() ? fallback : lbl, ButtonGlyphShape::KeyCap};
    };

    if (name == "nav") return ActionGlyph{"Up/Down", ButtonGlyphShape::KeyCap};
    if (name == "nav_lr") return ActionGlyph{"Left/Right", ButtonGlyphShape::KeyCap};
    if (name == "up") return kb(UiAction::Up, "Up");
    if (name == "down") return kb(UiAction::Down, "Down");
    if (name == "left") return kb(UiAction::Left, "Left");
    if (name == "right") return kb(UiAction::Right, "Right");
    if (name == "pick") return kb(UiAction::Pick, "Enter");
    if (name == "back") return kb(UiAction::Back, "Esc");
    if (name == "extra") return kb(UiAction::Extra, "F");
    if (name == "secondary") return kb(UiAction::Secondary, "X");
    if (name == "prev_tab") return kb(UiAction::PrevTab, "[");
    if (name == "next_tab") return kb(UiAction::NextTab, "]");
    if (name == "tabs") {
        const std::string l = bindings.primary_keyboard_label(UiAction::PrevTab);
        const std::string r = bindings.primary_keyboard_label(UiAction::NextTab);
        return ActionGlyph{(l.empty() ? "[" : l) + "/" + (r.empty() ? "]" : r), ButtonGlyphShape::KeyCap};
    }
    if (name == "quick_menu") return kb(UiAction::ToggleQuickMenu, "F2");
    if (name == "chat") return kb(UiAction::ToggleChat, "F3");
    if (name == "roster") return kb(UiAction::ToggleRoster, "Tab");
    if (name == "invite") return kb(UiAction::OpenInvite, "F4");
    if (name == "paste") return ActionGlyph{"Ctrl+V", ButtonGlyphShape::KeyCap};
    if (name == "erase") return kb(UiAction::Backspace, "Bksp");
    if (name == "space") return ActionGlyph{"Space", ButtonGlyphShape::KeyCap};
    return ActionGlyph{};
}

std::vector<HintSegment> parse_hint_segments(const std::string& tmpl, InputDevice device, GamepadStyle style,
                                             const InputBindings& bindings) {
    std::vector<HintSegment> out;
    std::string literal;
    std::size_t i = 0u;
    while (i < tmpl.size()) {
        if (tmpl[i] == '{') {
            const std::size_t close = tmpl.find('}', i + 1u);
            if (close != std::string::npos && close > i + 1u) {
                const std::string name = tmpl.substr(i + 1u, close - i - 1u);
                const ActionGlyph glyph = glyph_for_placeholder(name, device, style, bindings);
                if (!glyph.label.empty()) {
                    if (!literal.empty()) {
                        out.push_back(HintSegment{false, std::move(literal), ActionGlyph{}});
                        literal.clear();
                    }
                    out.push_back(HintSegment{true, {}, glyph});
                    i = close + 1u;
                    continue;
                }
            }
        }
        literal.push_back(tmpl[i]);
        ++i;
    }
    if (!literal.empty()) {
        out.push_back(HintSegment{false, std::move(literal), ActionGlyph{}});
    }
    return out;
}

std::string format_hint_template(const std::string& tmpl, InputDevice device, GamepadStyle style,
                                 const InputBindings& bindings) {
    const std::vector<HintSegment> segs = parse_hint_segments(tmpl, device, style, bindings);
    std::string out;
    for (const HintSegment& seg : segs) {
        if (seg.is_glyph) {
            out += "[";
            out += seg.glyph.label;
            out += "]";
        } else {
            out += seg.text;
        }
    }
    return out;
}

void draw_button_glyph(DrawList& list, Rect box, const ActionGlyph& glyph, const Theme& theme, float font_size,
                       float alpha_scale, const TextMeasurer& measurer, const char* role) {
    if (box.empty() || glyph.label.empty()) return;
    const float bw = theme.shape.border_width;
    const float cx = box.x + box.w * 0.5f;
    const float cy = box.y + box.h * 0.5f;
    const float r = std::min(box.w, box.h) * 0.46f;

    switch (glyph.shape) {
    case ButtonGlyphShape::Circle:
        list.fill_circle(cx, cy, r, 16, ColorToken::SurfaceInput, alpha_scale, role);
        list.outline_circle(cx, cy, r, bw, 16, ColorToken::BorderFocus, alpha_scale, role);
        break;
    case ButtonGlyphShape::Diamond:
        list.triangle(cx, cy - r, cx + r, cy, cx, cy + r, ColorToken::SurfaceInput, alpha_scale, role);
        list.triangle(cx, cy - r, cx, cy + r, cx - r, cy, ColorToken::SurfaceInput, alpha_scale, role);
        list.line(cx, cy - r, cx + r, cy, bw, ColorToken::BorderFocus, alpha_scale, role);
        list.line(cx + r, cy, cx, cy + r, bw, ColorToken::BorderFocus, alpha_scale, role);
        list.line(cx, cy + r, cx - r, cy, bw, ColorToken::BorderFocus, alpha_scale, role);
        list.line(cx - r, cy, cx, cy - r, bw, ColorToken::BorderFocus, alpha_scale, role);
        break;
    case ButtonGlyphShape::DPad: {
        const float arm = r * 0.45f;
        list.fill_rect(Rect{cx - arm, cy - r, arm * 2.0f, r * 2.0f}, ColorToken::SurfaceInput, alpha_scale, role);
        list.fill_rect(Rect{cx - r, cy - arm, r * 2.0f, arm * 2.0f}, ColorToken::SurfaceInput, alpha_scale, role);
        list.outline_rect(Rect{cx - arm, cy - r, arm * 2.0f, r * 2.0f}, bw, ColorToken::BorderDefault, alpha_scale,
                          role);
        break;
    }
    case ButtonGlyphShape::Pill:
    case ButtonGlyphShape::KeyCap:
    default:
        list.fill_rect(box, ColorToken::SurfaceInput, alpha_scale, role);
        list.outline_rect(box, bw, ColorToken::BorderDefault, alpha_scale, role);
        break;
    }

    const float pad = bw + 2.0f;
    const float max_tw = std::max(0.0f, box.w - pad * 2.0f);
    const std::string fitted = fit_text_utf8(glyph.label, max_tw, font_size, true, measurer);
    if (!fitted.empty()) {
        const float tw = measurer.measure(fitted, font_size, true).width;
        const float tx = box.x + std::max(pad, (box.w - tw) * 0.5f);
        const float ty = box.y + std::max(0.0f, (box.h - font_size) * 0.5f);
        list.text_run(Rect{tx, ty, std::max(0.0f, box.right() - tx), font_size + 2.0f}, fitted, font_size, true, true,
                      ColorToken::TextPrimary, alpha_scale, role);
    }
}

} // namespace psynet_ui
