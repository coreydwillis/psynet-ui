#include "psynet_ui/draw_list.h"

#include "psynet_ui/text.h"
#include "psynet_ui/ui_scale.h"

#include <algorithm>
#include <cmath>

namespace psynet_ui {

DrawList::DrawList(int screen_w, int screen_h, int ui_scale_percent) {
    if (screen_w <= 0 || screen_h <= 0) return;
    scale_ = ui_scale_factor(screen_w, screen_h, ui_scale_percent);
    width_ = static_cast<float>(screen_w) / scale_;
    height_ = static_cast<float>(screen_h) / scale_;
}

void DrawList::fill(const Rect& rect, Color color, std::uint8_t alpha) {
    if (alpha == 0 || !(rect.w > 0.0f) || !(rect.h > 0.0f)) return;
    commands_.push_back({DrawCommand::Kind::Fill, rect, 0.0f, color, alpha, false, {}});
}

void DrawList::outline(const Rect& rect, float thickness, Color color, std::uint8_t alpha) {
    if (alpha == 0 || !(rect.w > 0.0f) || !(rect.h > 0.0f) || !(thickness > 0.0f)) return;
    commands_.push_back({DrawCommand::Kind::Outline, rect, thickness, color, alpha, false, {}});
}

void DrawList::circle(float center_x, float center_y, float radius, Color color, std::uint8_t alpha) {
    if (alpha == 0 || !(radius > 0.0f)) return;
    const Rect rect{center_x - radius, center_y - radius, radius * 2.0f, radius * 2.0f};
    commands_.push_back({DrawCommand::Kind::Circle, rect, 0.0f, color, alpha, false, {}});
}

void DrawList::circle_line(float center_x, float center_y, float radius, float thickness, Color color, std::uint8_t alpha) {
    if (alpha == 0 || !(radius > 0.0f) || !(thickness > 0.0f)) return;
    const Rect rect{center_x - radius, center_y - radius, radius * 2.0f, radius * 2.0f};
    commands_.push_back({DrawCommand::Kind::CircleLine, rect, thickness, color, alpha, false, {}});
}

void DrawList::line(float x1, float y1, float x2, float y2, float thickness, Color color, std::uint8_t alpha) {
    if (alpha == 0 || !(thickness > 0.0f) || (x1 == x2 && y1 == y2)) return;
    commands_.push_back({DrawCommand::Kind::Line, {x1, y1, x2 - x1, y2 - y1}, thickness, color, alpha, false, {}});
}

void DrawList::text(const Rect& rect, std::string_view text, float size, bool bold, Color color, std::uint8_t alpha) {
    if (alpha == 0 || text.empty() || !(size > 0.0f)) return;
    commands_.push_back({DrawCommand::Kind::Text, rect, size, color, alpha, bold, std::string(text)});
}

void DrawList::push_clip(const Rect& rect) {
    const Rect around = clips_.empty() ? screen() : clips_.back();
    const float x = std::max(rect.x, around.x), y = std::max(rect.y, around.y);
    const Rect both{x, y, std::max(0.0f, std::min(rect.right(), around.right()) - x), std::max(0.0f, std::min(rect.bottom(), around.bottom()) - y)};
    clips_.push_back(both);
    commands_.push_back({DrawCommand::Kind::Clip, both, 0.0f, Color::Panel, 255, false, {}});
}

void DrawList::pop_clip() {
    if (clips_.empty()) return;
    clips_.pop_back();
    commands_.push_back({DrawCommand::Kind::Clip, clips_.empty() ? screen() : clips_.back(), 0.0f, Color::Panel, 255, false, {}});
}

namespace {

// Up to two decimals. Not printf, which writes a comma in some languages once the game has set its locale.
std::string number(float value) {
    if (!std::isfinite(value)) return "invalid";
    const long long hundredths = std::llround(static_cast<double>(value) * 100.0);
    const long long size = hundredths < 0 ? -hundredths : hundredths;
    std::string out = (hundredths < 0 ? "-" : "") + std::to_string(size / 100);
    if (const long long rest = size % 100; rest != 0) {
        out += '.';
        out += static_cast<char>('0' + rest / 10);
        if (rest % 10 != 0) out += static_cast<char>('0' + rest % 10);
    }
    return out;
}

// In quotes, on one line, and always valid UTF-8
std::string quoted(std::string_view text) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out = "\"";
    while (!text.empty()) {
        const TextStep step = next_character(text);
        const auto first = static_cast<unsigned char>(text[0]);
        if (!step.valid || first < 0x20 || first == 0x7F) {
            out += "\\x";
            out += kHex[first >> 4];
            out += kHex[first & 15];
        } else {
            if (first == '"' || first == '\\') out += '\\';
            out += text.substr(0, step.bytes);
        }
        text.remove_prefix(step.bytes);
    }
    return out + "\"";
}

const char* kind_name(DrawCommand::Kind kind) {
    switch (kind) {
    case DrawCommand::Kind::Fill: return "fill";
    case DrawCommand::Kind::Outline: return "outline";
    case DrawCommand::Kind::Circle: return "circle";
    case DrawCommand::Kind::CircleLine: return "circle_line";
    case DrawCommand::Kind::Line: return "line";
    case DrawCommand::Kind::Text: return "text";
    case DrawCommand::Kind::Clip: return "clip";
    }
    return "unknown";
}

} // namespace

std::string to_text(const DrawList& list) {
    std::string out = "screen " + number(list.width()) + " " + number(list.height()) + " scale " + number(list.scale()) + "\n";
    for (const DrawCommand& c : list.commands()) {
        out += kind_name(c.kind);
        for (const float v : {c.rect.x, c.rect.y, c.rect.w, c.rect.h}) out += " " + number(v);
        if (c.kind != DrawCommand::Kind::Clip) {
            if (c.size > 0.0f) out += " size " + number(c.size);
            out += std::string(" ") + color_name(c.color);
            if (c.alpha != 255) out += " alpha " + std::to_string(c.alpha);
            if (c.bold) out += " bold";
            if (c.kind == DrawCommand::Kind::Text) out += " " + quoted(c.text);
        }
        out += "\n";
    }
    return out;
}

} // namespace psynet_ui
