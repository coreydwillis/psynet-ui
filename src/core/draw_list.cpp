#include "psynet_ui/draw_list.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace psynet_ui {

namespace {

long tenths(float v) { return std::lround(static_cast<double>(v) * 10.0); }

std::string fmt_tenths(float v) {
    const long t = tenths(v);
    const long abs_t = t < 0 ? -t : t;
    std::string out;
    if (t < 0) out.push_back('-');
    out += std::to_string(abs_t / 10);
    out.push_back('.');
    out.push_back(static_cast<char>('0' + (abs_t % 10)));
    return out;
}

const char* kind_name(DrawCommandKind kind) {
    switch (kind) {
    case DrawCommandKind::FillRect: return "fill_rect";
    case DrawCommandKind::OutlineRect: return "outline_rect";
    case DrawCommandKind::FillCircle: return "fill_circle";
    case DrawCommandKind::OutlineCircle: return "outline_circle";
    case DrawCommandKind::Line: return "line";
    case DrawCommandKind::Triangle: return "triangle";
    case DrawCommandKind::TextRun: return "text";
    case DrawCommandKind::PushClip: return "push_clip";
    case DrawCommandKind::PopClip: return "pop_clip";
    }
    return "unknown";
}

std::string escape_text(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char raw : text) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

} // namespace

void DrawList::fill_rect(Rect rect, ColorToken token, float alpha_scale, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::FillRect;
    cmd.rect = rect;
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::outline_rect(Rect rect, float thickness, ColorToken token, float alpha_scale, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::OutlineRect;
    cmd.rect = rect;
    cmd.thickness = thickness;
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::fill_circle(float cx, float cy, float radius, int segments, ColorToken token, float alpha_scale,
                           const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::FillCircle;
    cmd.x0 = cx;
    cmd.y0 = cy;
    cmd.radius = radius;
    cmd.segments = segments;
    cmd.rect = Rect{cx - radius, cy - radius, radius * 2.0f, radius * 2.0f};
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::outline_circle(float cx, float cy, float radius, float thickness, int segments, ColorToken token,
                              float alpha_scale, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::OutlineCircle;
    cmd.x0 = cx;
    cmd.y0 = cy;
    cmd.radius = radius;
    cmd.thickness = thickness;
    cmd.segments = segments;
    cmd.rect = Rect{cx - radius, cy - radius, radius * 2.0f, radius * 2.0f};
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::line(float x0, float y0, float x1, float y1, float thickness, ColorToken token, float alpha_scale,
                    const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::Line;
    cmd.x0 = x0;
    cmd.y0 = y0;
    cmd.x1 = x1;
    cmd.y1 = y1;
    cmd.thickness = thickness;
    const float min_x = std::min(x0, x1);
    const float min_y = std::min(y0, y1);
    cmd.rect = Rect{min_x, min_y, std::max(x0, x1) - min_x, std::max(y0, y1) - min_y};
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::triangle(float x0, float y0, float x1, float y1, float x2, float y2, ColorToken token,
                        float alpha_scale, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::Triangle;
    cmd.x0 = x0;
    cmd.y0 = y0;
    cmd.x1 = x1;
    cmd.y1 = y1;
    cmd.x2 = x2;
    cmd.y2 = y2;
    const float min_x = std::min({x0, x1, x2});
    const float min_y = std::min({y0, y1, y2});
    cmd.rect = Rect{min_x, min_y, std::max({x0, x1, x2}) - min_x, std::max({y0, y1, y2}) - min_y};
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::text_run(Rect box, const std::string& text, float font_size, bool bold, bool shadow,
                        ColorToken token, float alpha_scale, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::TextRun;
    cmd.rect = box;
    cmd.x0 = box.x;
    cmd.y0 = box.y;
    cmd.text = text;
    cmd.font_size = font_size;
    cmd.bold = bold;
    cmd.shadow = shadow;
    cmd.color = ColorRef{token, alpha_scale};
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::push_clip(Rect rect, const char* role) {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::PushClip;
    cmd.rect = rect;
    if (role && role[0] != '\0') cmd.role = role;
    commands.push_back(std::move(cmd));
}

void DrawList::pop_clip() {
    DrawCommand cmd;
    cmd.kind = DrawCommandKind::PopClip;
    commands.push_back(std::move(cmd));
}

Color resolve_color(ColorRef ref, const Theme& theme) {
    Color c = theme.color(ref.token);
    const float scale = std::clamp(ref.alpha_scale, 0.0f, 1.0f);
    c.a = static_cast<std::uint8_t>(std::lround(static_cast<double>(c.a) * static_cast<double>(scale)));
    return c;
}

std::string format_draw_list(const DrawList& list) {
    std::ostringstream out;
    out << "draw_list screen=" << list.screen_w << "x" << list.screen_h
        << " scale=" << fmt_tenths(list.ui_scale)
        << " layout=" << fmt_tenths(list.layout_w) << "x" << fmt_tenths(list.layout_h)
        << " count=" << list.commands.size() << "\n";
    for (const DrawCommand& cmd : list.commands) {
        out << kind_name(cmd.kind);
        switch (cmd.kind) {
        case DrawCommandKind::FillRect:
        case DrawCommandKind::PushClip:
            out << " rect=" << fmt_tenths(cmd.rect.x) << "," << fmt_tenths(cmd.rect.y) << ","
                << fmt_tenths(cmd.rect.w) << "," << fmt_tenths(cmd.rect.h);
            break;
        case DrawCommandKind::OutlineRect:
            out << " rect=" << fmt_tenths(cmd.rect.x) << "," << fmt_tenths(cmd.rect.y) << ","
                << fmt_tenths(cmd.rect.w) << "," << fmt_tenths(cmd.rect.h)
                << " w=" << fmt_tenths(cmd.thickness);
            break;
        case DrawCommandKind::FillCircle:
            out << " c=" << fmt_tenths(cmd.x0) << "," << fmt_tenths(cmd.y0)
                << " r=" << fmt_tenths(cmd.radius) << " seg=" << cmd.segments;
            break;
        case DrawCommandKind::OutlineCircle:
            out << " c=" << fmt_tenths(cmd.x0) << "," << fmt_tenths(cmd.y0)
                << " r=" << fmt_tenths(cmd.radius) << " w=" << fmt_tenths(cmd.thickness)
                << " seg=" << cmd.segments;
            break;
        case DrawCommandKind::Line:
            out << " p=" << fmt_tenths(cmd.x0) << "," << fmt_tenths(cmd.y0)
                << "->" << fmt_tenths(cmd.x1) << "," << fmt_tenths(cmd.y1)
                << " w=" << fmt_tenths(cmd.thickness);
            break;
        case DrawCommandKind::Triangle:
            out << " p=" << fmt_tenths(cmd.x0) << "," << fmt_tenths(cmd.y0)
                << ";" << fmt_tenths(cmd.x1) << "," << fmt_tenths(cmd.y1)
                << ";" << fmt_tenths(cmd.x2) << "," << fmt_tenths(cmd.y2);
            break;
        case DrawCommandKind::TextRun:
            out << " rect=" << fmt_tenths(cmd.rect.x) << "," << fmt_tenths(cmd.rect.y) << ","
                << fmt_tenths(cmd.rect.w) << "," << fmt_tenths(cmd.rect.h)
                << " size=" << fmt_tenths(cmd.font_size)
                << (cmd.bold ? " bold" : "")
                << " \"" << escape_text(cmd.text) << "\"";
            break;
        case DrawCommandKind::PopClip:
            break;
        }
        if (cmd.kind != DrawCommandKind::PushClip && cmd.kind != DrawCommandKind::PopClip) {
            out << " color=" << color_token_name(cmd.color.token) << "@" << fmt_tenths(cmd.color.alpha_scale);
        }
        if (!cmd.role.empty()) {
            out << " role=" << cmd.role;
        }
        out << "\n";
    }
    return out.str();
}

} // namespace psynet_ui
