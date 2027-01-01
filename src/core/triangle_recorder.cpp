#include "psynet_ui/triangle_recorder.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace psynet_ui {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

void gl_get_integerv(unsigned what, int* out) {
    if (what != 0x0BA2u || !out) return; // GL_VIEWPORT
    auto& r = TriangleRecorder::instance();
    out[0] = 0;
    out[1] = 0;
    out[2] = r.width();
    out[3] = r.height();
}

// Clips a convex polygon against one axis-aligned half-plane.
std::vector<TriangleCorner> clip_edge(const std::vector<TriangleCorner>& poly, int edge, float bound) {
    std::vector<TriangleCorner> out;
    if (poly.empty()) return out;
    auto inside = [edge, bound](const TriangleCorner& p) {
        switch (edge) {
        case 0: return p.x >= bound; // left
        case 1: return p.x <= bound; // right
        case 2: return p.y >= bound; // top
        default: return p.y <= bound; // bottom
        }
    };
    auto intersect = [edge, bound](const TriangleCorner& a, const TriangleCorner& b) {
        float t = 0.0f;
        if (edge == 0 || edge == 1) {
            const float dx = b.x - a.x;
            t = std::fabs(dx) > 1e-6f ? (bound - a.x) / dx : 0.0f;
        } else {
            const float dy = b.y - a.y;
            t = std::fabs(dy) > 1e-6f ? (bound - a.y) / dy : 0.0f;
        }
        t = std::clamp(t, 0.0f, 1.0f);
        TriangleCorner res;
        res.x = a.x + (b.x - a.x) * t;
        res.y = a.y + (b.y - a.y) * t;
        res.red = a.red;
        res.green = a.green;
        res.blue = a.blue;
        res.alpha = a.alpha;
        return res;
    };
    TriangleCorner prev = poly.back();
    bool prev_in = inside(prev);
    for (const TriangleCorner& curr : poly) {
        const bool curr_in = inside(curr);
        if (curr_in) {
            if (!prev_in) out.push_back(intersect(prev, curr));
            out.push_back(curr);
        } else if (prev_in) {
            out.push_back(intersect(prev, curr));
        }
        prev = curr;
        prev_in = curr_in;
    }
    return out;
}

Rect intersect_rect(Rect a, Rect b) {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.right(), b.right());
    const float y1 = std::min(a.bottom(), b.bottom());
    return Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

} // namespace

TriangleRecorder& TriangleRecorder::instance() {
    static TriangleRecorder recorder;
    return recorder;
}

void TriangleRecorder::start(int width, int height) {
    width_ = width;
    height_ = height;
    scale_x_ = 1.0f;
    scale_y_ = 1.0f;
    shape_ = 0;
    color_ = Corner{};
    points_.clear();
    corners_.clear();
    clip_stack_.clear();
}

std::uint8_t TriangleRecorder::to_byte(float v) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}

void TriangleRecorder::push_triangle(const Corner& a, const Corner& b, const Corner& c) {
    corners_.push_back(a);
    corners_.push_back(b);
    corners_.push_back(c);
}

void TriangleRecorder::push_clipped_triangle(const Corner& a, const Corner& b, const Corner& c) {
    if (clip_stack_.empty()) {
        push_triangle(a, b, c);
        return;
    }
    const Rect clip = clip_stack_.back();
    if (clip.empty()) return;
    std::vector<Corner> poly{a, b, c};
    poly = clip_edge(poly, 0, clip.x);
    poly = clip_edge(poly, 1, clip.right());
    poly = clip_edge(poly, 2, clip.y);
    poly = clip_edge(poly, 3, clip.bottom());
    if (poly.size() < 3u) return;
    for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
        push_triangle(poly[0], poly[i], poly[i + 1]);
    }
}

void TriangleRecorder::push_clipped_quad(float x, float y, float w, float h, std::uint8_t r, std::uint8_t g,
                                         std::uint8_t b, std::uint8_t a) {
    if (w <= 0.0f || h <= 0.0f || a == 0u) return;
    Rect rect{x, y, w, h};
    if (!clip_stack_.empty()) rect = intersect_rect(rect, clip_stack_.back());
    if (rect.empty()) return;
    const Corner c0{rect.x, rect.y, r, g, b, a};
    const Corner c1{rect.right(), rect.y, r, g, b, a};
    const Corner c2{rect.right(), rect.bottom(), r, g, b, a};
    const Corner c3{rect.x, rect.bottom(), r, g, b, a};
    push_triangle(c0, c1, c2);
    push_triangle(c0, c2, c3);
}

void TriangleRecorder::push_line(const Corner& a, const Corner& b, float thickness) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::hypot(dx, dy);
    if (length <= 0.0f) return;
    const float half = std::max(0.5f, thickness * 0.5f);
    const float nx = -dy / length * half;
    const float ny = dx / length * half;
    const auto moved = [](Corner c, float ox, float oy) {
        c.x += ox;
        c.y += oy;
        return c;
    };
    const Corner p0 = moved(a, nx, ny);
    const Corner p1 = moved(b, nx, ny);
    const Corner p2 = moved(b, -nx, -ny);
    const Corner p3 = moved(a, -nx, -ny);
    push_clipped_triangle(p0, p1, p2);
    push_clipped_triangle(p0, p2, p3);
}

void TriangleRecorder::record(const DrawList& list, const Theme& theme, int pixel_w, int pixel_h) {
    start(pixel_w, pixel_h);
    if (pixel_w <= 0 || pixel_h <= 0 || list.layout_w <= 0.0f || list.layout_h <= 0.0f) return;
    const float sx = static_cast<float>(pixel_w) / list.layout_w;
    const float sy = static_cast<float>(pixel_h) / list.layout_h;
    scale_x_ = sx;
    scale_y_ = sy;

    for (const DrawCommand& cmd : list.commands) {
        const Color col = resolve_color(cmd.color, theme);
        switch (cmd.kind) {
        case DrawCommandKind::PushClip: {
            const Rect scaled{cmd.rect.x * sx, cmd.rect.y * sy, cmd.rect.w * sx, cmd.rect.h * sy};
            if (clip_stack_.empty()) clip_stack_.push_back(scaled);
            else clip_stack_.push_back(intersect_rect(clip_stack_.back(), scaled));
            break;
        }
        case DrawCommandKind::PopClip:
            if (!clip_stack_.empty()) clip_stack_.pop_back();
            break;
        case DrawCommandKind::FillRect:
            push_clipped_quad(cmd.rect.x * sx, cmd.rect.y * sy, cmd.rect.w * sx, cmd.rect.h * sy, col.r, col.g, col.b,
                              col.a);
            break;
        case DrawCommandKind::OutlineRect: {
            if (col.a == 0u) break;
            const float rx = cmd.rect.x * sx;
            const float ry = cmd.rect.y * sy;
            const float rw = cmd.rect.w * sx;
            const float rh = cmd.rect.h * sy;
            const float t = std::max(1.0f, cmd.thickness * std::min(sx, sy));
            push_clipped_quad(rx, ry, rw, t, col.r, col.g, col.b, col.a);
            push_clipped_quad(rx, ry + rh - t, rw, t, col.r, col.g, col.b, col.a);
            push_clipped_quad(rx, ry + t, t, std::max(0.0f, rh - t * 2.0f), col.r, col.g, col.b, col.a);
            push_clipped_quad(rx + rw - t, ry + t, t, std::max(0.0f, rh - t * 2.0f), col.r, col.g, col.b, col.a);
            break;
        }
        case DrawCommandKind::FillCircle: {
            if (col.a == 0u || cmd.radius <= 0.0f) break;
            const int segs = std::max(6, cmd.segments);
            const float cx = cmd.x0 * sx;
            const float cy = cmd.y0 * sy;
            const float rx = cmd.radius * sx;
            const float ry = cmd.radius * sy;
            const Corner center{cx, cy, col.r, col.g, col.b, col.a};
            for (int i = 0; i < segs; ++i) {
                const float a0 = kTwoPi * static_cast<float>(i) / static_cast<float>(segs);
                const float a1 = kTwoPi * static_cast<float>(i + 1) / static_cast<float>(segs);
                const Corner p0{cx + std::cos(a0) * rx, cy + std::sin(a0) * ry, col.r, col.g, col.b, col.a};
                const Corner p1{cx + std::cos(a1) * rx, cy + std::sin(a1) * ry, col.r, col.g, col.b, col.a};
                push_clipped_triangle(center, p0, p1);
            }
            break;
        }
        case DrawCommandKind::OutlineCircle: {
            if (col.a == 0u || cmd.radius <= 0.0f) break;
            const int segs = std::max(6, cmd.segments);
            const float cx = cmd.x0 * sx;
            const float cy = cmd.y0 * sy;
            const float rx = cmd.radius * sx;
            const float ry = cmd.radius * sy;
            const float t = std::max(1.0f, cmd.thickness * std::min(sx, sy));
            for (int i = 0; i < segs; ++i) {
                const float a0 = kTwoPi * static_cast<float>(i) / static_cast<float>(segs);
                const float a1 = kTwoPi * static_cast<float>(i + 1) / static_cast<float>(segs);
                const Corner p0{cx + std::cos(a0) * rx, cy + std::sin(a0) * ry, col.r, col.g, col.b, col.a};
                const Corner p1{cx + std::cos(a1) * rx, cy + std::sin(a1) * ry, col.r, col.g, col.b, col.a};
                push_line(p0, p1, t);
            }
            break;
        }
        case DrawCommandKind::Line: {
            if (col.a == 0u) break;
            const Corner p0{cmd.x0 * sx, cmd.y0 * sy, col.r, col.g, col.b, col.a};
            const Corner p1{cmd.x1 * sx, cmd.y1 * sy, col.r, col.g, col.b, col.a};
            push_line(p0, p1, std::max(1.0f, cmd.thickness * std::min(sx, sy)));
            break;
        }
        case DrawCommandKind::Triangle: {
            if (col.a == 0u) break;
            const Corner p0{cmd.x0 * sx, cmd.y0 * sy, col.r, col.g, col.b, col.a};
            const Corner p1{cmd.x1 * sx, cmd.y1 * sy, col.r, col.g, col.b, col.a};
            const Corner p2{cmd.x2 * sx, cmd.y2 * sy, col.r, col.g, col.b, col.a};
            push_clipped_triangle(p0, p1, p2);
            break;
        }
        case DrawCommandKind::TextRun:
            // Text runs are rasterized by font backends or the preview tool.
            break;
        }
    }
}

void TriangleRecorder::finish_gl_shape() {
    const auto& p = points_;
    switch (shape_) {
    case 0x0001u: // GL_LINES
        for (std::size_t i = 0; i + 1u < p.size(); i += 2u) push_line(p[i], p[i + 1u], 1.0f);
        break;
    case 0x0002u: // GL_LINE_LOOP
        for (std::size_t i = 0; i < p.size(); ++i) push_line(p[i], p[(i + 1u) % p.size()], 1.0f);
        break;
    case 0x0004u: // GL_TRIANGLES
        for (std::size_t i = 0; i + 2u < p.size(); i += 3u) push_triangle(p[i], p[i + 1u], p[i + 2u]);
        break;
    case 0x0007u: // GL_QUADS
        for (std::size_t i = 0; i + 3u < p.size(); i += 4u) {
            push_triangle(p[i], p[i + 1u], p[i + 2u]);
            push_triangle(p[i], p[i + 2u], p[i + 3u]);
        }
        break;
    default:
        break;
    }
}

TriangleRecorder::ProcAddress TriangleRecorder::find(const char* name) {
    if (!name) return nullptr;
    struct Entry {
        const char* name;
        ProcAddress fn;
    };
    static const Entry kEntries[] = {
        {"glGetIntegerv", reinterpret_cast<ProcAddress>(&gl_get_integerv)},
        {"glOrtho", reinterpret_cast<ProcAddress>(+[](double, double right, double bottom, double, double, double) {
             auto& r = instance();
             if (right != 0.0) r.scale_x_ = static_cast<float>(static_cast<double>(r.width_) / right);
             if (bottom != 0.0) r.scale_y_ = static_cast<float>(static_cast<double>(r.height_) / bottom);
         })},
        {"glColor4f", reinterpret_cast<ProcAddress>(+[](float red, float green, float blue, float alpha) {
             instance().color_ = Corner{0.0f, 0.0f, to_byte(red), to_byte(green), to_byte(blue), to_byte(alpha)};
         })},
        {"glBegin", reinterpret_cast<ProcAddress>(+[](unsigned shape) {
             auto& r = instance();
             r.shape_ = shape;
             r.points_.clear();
         })},
        {"glVertex2f", reinterpret_cast<ProcAddress>(+[](float x, float y) {
             auto& r = instance();
             Corner c = r.color_;
             c.x = x * r.scale_x_;
             c.y = y * r.scale_y_;
             r.points_.push_back(c);
         })},
        {"glEnd", reinterpret_cast<ProcAddress>(+[]() { instance().finish_gl_shape(); })},
        {"glPushAttrib", reinterpret_cast<ProcAddress>(+[](unsigned) {})},
        {"glPopAttrib", reinterpret_cast<ProcAddress>(+[]() {})},
        {"glEnable", reinterpret_cast<ProcAddress>(+[](unsigned) {})},
        {"glDisable", reinterpret_cast<ProcAddress>(+[](unsigned) {})},
        {"glBlendFunc", reinterpret_cast<ProcAddress>(+[](unsigned, unsigned) {})},
        {"glMatrixMode", reinterpret_cast<ProcAddress>(+[](unsigned) {})},
        {"glPushMatrix", reinterpret_cast<ProcAddress>(+[]() {})},
        {"glPopMatrix", reinterpret_cast<ProcAddress>(+[]() {})},
        {"glLoadIdentity", reinterpret_cast<ProcAddress>(+[]() {})},
    };
    for (const auto& entry : kEntries) {
        if (std::strcmp(entry.name, name) == 0) return entry.fn;
    }
    return nullptr;
}

} // namespace psynet_ui
