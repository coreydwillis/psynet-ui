// Headless software sample renderer for psynet-ui.
// Renders clean-room preview scenes from DrawList through TriangleRecorder plus a minimal
// mixed-case 5x7 ASCII preview font (kept strictly inside tools/ until #6 bundles a real TTF font).

#include "psynet_ui/draw_list.h"
#include "psynet_ui/hud_layout.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_recorder.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace psynet_ui;

// Mixed-case 5x7 ASCII bitmap font used ONLY by the headless preview tool.
void preview_glyph_5x7(char raw, std::uint8_t rows[7]) {
    auto set = [&](std::uint8_t r0, std::uint8_t r1, std::uint8_t r2, std::uint8_t r3,
                   std::uint8_t r4, std::uint8_t r5, std::uint8_t r6) {
        rows[0] = r0;
        rows[1] = r1;
        rows[2] = r2;
        rows[3] = r3;
        rows[4] = r4;
        rows[5] = r5;
        rows[6] = r6;
    };
    switch (raw) {
    case 'A': set(0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11); break;
    case 'B': set(0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E); break;
    case 'C': set(0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E); break;
    case 'D': set(0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C); break;
    case 'E': set(0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F); break;
    case 'F': set(0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10); break;
    case 'G': set(0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F); break;
    case 'H': set(0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11); break;
    case 'I': set(0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E); break;
    case 'J': set(0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C); break;
    case 'K': set(0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11); break;
    case 'L': set(0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F); break;
    case 'M': set(0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11); break;
    case 'N': set(0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11); break;
    case 'O': set(0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E); break;
    case 'P': set(0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10); break;
    case 'Q': set(0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D); break;
    case 'R': set(0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11); break;
    case 'S': set(0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E); break;
    case 'T': set(0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04); break;
    case 'U': set(0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E); break;
    case 'V': set(0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04); break;
    case 'W': set(0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11); break;
    case 'X': set(0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11); break;
    case 'Y': set(0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04); break;
    case 'Z': set(0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F); break;
    case 'a': set(0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F); break;
    case 'b': set(0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x1E); break;
    case 'c': set(0x00, 0x00, 0x0E, 0x11, 0x10, 0x11, 0x0E); break;
    case 'd': set(0x01, 0x01, 0x0F, 0x11, 0x11, 0x11, 0x0F); break;
    case 'e': set(0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E); break;
    case 'f': set(0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08); break;
    case 'g': set(0x00, 0x0F, 0x11, 0x0F, 0x01, 0x11, 0x0E); break;
    case 'h': set(0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x11); break;
    case 'i': set(0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E); break;
    case 'j': set(0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C); break;
    case 'k': set(0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12); break;
    case 'l': set(0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E); break;
    case 'm': set(0x00, 0x00, 0x1A, 0x15, 0x15, 0x15, 0x15); break;
    case 'n': set(0x00, 0x00, 0x1E, 0x11, 0x11, 0x11, 0x11); break;
    case 'o': set(0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E); break;
    case 'p': set(0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10); break;
    case 'q': set(0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x01); break;
    case 'r': set(0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10); break;
    case 's': set(0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E); break;
    case 't': set(0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06); break;
    case 'u': set(0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D); break;
    case 'v': set(0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04); break;
    case 'w': set(0x00, 0x00, 0x11, 0x15, 0x15, 0x15, 0x0A); break;
    case 'x': set(0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11); break;
    case 'y': set(0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E); break;
    case 'z': set(0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F); break;
    case '0': set(0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E); break;
    case '1': set(0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E); break;
    case '2': set(0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F); break;
    case '3': set(0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E); break;
    case '4': set(0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02); break;
    case '5': set(0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E); break;
    case '6': set(0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E); break;
    case '7': set(0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08); break;
    case '8': set(0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E); break;
    case '9': set(0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E); break;
    case ':': set(0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00); break;
    case '.': set(0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C); break;
    case ',': set(0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08); break;
    case '!': set(0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04); break;
    case '?': set(0x0E, 0x11, 0x02, 0x04, 0x04, 0x00, 0x04); break;
    case '-': set(0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00); break;
    case '_': set(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F); break;
    case '/': set(0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10); break;
    case '|': set(0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04); break;
    case '[': set(0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E); break;
    case ']': set(0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E); break;
    case '(': set(0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02); break;
    case ')': set(0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08); break;
    case '\'': set(0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00); break;
    case '"': set(0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00); break;
    case '=': set(0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00); break;
    case '+': set(0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00); break;
    case '*': set(0x00, 0x15, 0x0E, 0x1F, 0x0E, 0x15, 0x00); break;
    case '#': set(0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A); break;
    case '@': set(0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E); break;
    case '&': set(0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D); break;
    case '>': set(0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10); break;
    case '<': set(0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02); break;
    case '^': set(0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00); break;
    case '%': set(0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03); break;
    case ';': set(0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x08); break;
    case '$': set(0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04); break;
    case ' ': set(0, 0, 0, 0, 0, 0, 0); break;
    default: set(0x1F, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1F); break;
    }
}

struct Image {
    int w = 0;
    int h = 0;
    std::vector<std::uint8_t> rgb;

    Image(int width, int height)
        : w(width), h(height), rgb(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u, 0u) {}

    void blend_pixel(int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a == 0u) return;
        const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                 static_cast<std::size_t>(x)) *
                                3u;
        const float af = static_cast<float>(a) / 255.0f;
        const float inv = 1.0f - af;
        rgb[idx + 0u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(r) * af + static_cast<float>(rgb[idx + 0u]) * inv));
        rgb[idx + 1u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(g) * af + static_cast<float>(rgb[idx + 1u]) * inv));
        rgb[idx + 2u] = static_cast<std::uint8_t>(std::lround(static_cast<float>(b) * af + static_cast<float>(rgb[idx + 2u]) * inv));
    }
};

void draw_synthetic_backdrop(Image& img, bool warm_palette) {
    const int horizon = img.h * 56 / 100;
    for (int y = 0; y < img.h; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(std::max(1, img.h - 1));
        for (int x = 0; x < img.w; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(std::max(1, img.w - 1));
            float r = 0.0f;
            float g = 0.0f;
            float b = 0.0f;
            if (y < horizon) {
                const float sky = static_cast<float>(y) / static_cast<float>(std::max(1, horizon));
                if (warm_palette) {
                    r = 24.0f + 54.0f * sky + 18.0f * (1.0f - std::fabs(u - 0.5f) * 2.0f);
                    g = 20.0f + 36.0f * sky;
                    b = 48.0f + 68.0f * sky;
                } else {
                    r = 18.0f + 24.0f * sky;
                    g = 30.0f + 54.0f * sky;
                    b = 48.0f + 78.0f * sky + 14.0f * (1.0f - std::fabs(u - 0.5f) * 2.0f);
                }
                const float ridge_a = static_cast<float>(horizon) - (28.0f + 22.0f * std::sin(u * 9.0f) + 14.0f * std::cos(u * 21.0f));
                const float ridge_b = static_cast<float>(horizon) - (12.0f + 16.0f * std::sin(u * 13.0f + 1.2f));
                if (static_cast<float>(y) >= ridge_a) {
                    r *= 0.62f;
                    g *= 0.65f;
                    b *= 0.72f;
                }
                if (static_cast<float>(y) >= ridge_b) {
                    r *= 0.68f;
                    g *= 0.70f;
                    b *= 0.75f;
                }
            } else {
                const float ground = (static_cast<float>(y - horizon)) / static_cast<float>(std::max(1, img.h - horizon));
                r = (warm_palette ? 22.0f : 16.0f) + 14.0f * (1.0f - ground);
                g = (warm_palette ? 18.0f : 26.0f) + 20.0f * (1.0f - ground);
                b = (warm_palette ? 36.0f : 38.0f) + 24.0f * (1.0f - ground);
                // Perspective grid lines on the synthetic floor plane.
                const float z = 1.0f / (0.12f + ground * 0.88f);
                const float gx = (u - 0.5f) * z * 8.0f;
                const float gz = z * 3.5f;
                const bool grid_line = std::fabs(gx - std::round(gx)) < 0.045f ||
                                       std::fabs(gz - std::round(gz)) < 0.045f;
                if (grid_line) {
                    const float glow = (1.0f - ground * 0.55f) * 28.0f;
                    r += glow * (warm_palette ? 0.9f : 0.4f);
                    g += glow * (warm_palette ? 0.6f : 0.9f);
                    b += glow;
                }
            }
            const float vig = 1.0f - 0.25f * ((u - 0.5f) * (u - 0.5f) + (t - 0.5f) * (t - 0.5f)) * 2.0f;
            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(img.w) +
                                     static_cast<std::size_t>(x)) *
                                    3u;
            img.rgb[idx + 0u] = static_cast<std::uint8_t>(std::clamp(r * vig, 0.0f, 255.0f));
            img.rgb[idx + 1u] = static_cast<std::uint8_t>(std::clamp(g * vig, 0.0f, 255.0f));
            img.rgb[idx + 2u] = static_cast<std::uint8_t>(std::clamp(b * vig, 0.0f, 255.0f));
        }
    }
}

float edge_fn(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void rasterize_triangle(Image& img, const TriangleCorner& a, const TriangleCorner& b, const TriangleCorner& c) {
    const float area = edge_fn(a.x, a.y, b.x, b.y, c.x, c.y);
    if (std::fabs(area) < 0.001f) return;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))));
    const int max_x = std::min(img.w - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))));
    const int max_y = std::min(img.h - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))));
    const bool pos = area > 0.0f;
    for (int y = min_y; y <= max_y; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float w0 = edge_fn(b.x, b.y, c.x, c.y, px, py);
            const float w1 = edge_fn(c.x, c.y, a.x, a.y, px, py);
            const float w2 = edge_fn(a.x, a.y, b.x, b.y, px, py);
            const bool inside = pos ? (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f)
                                    : (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f);
            if (inside) {
                img.blend_pixel(x, y, a.red, a.green, a.blue, a.alpha);
            }
        }
    }
}

void draw_bitmap_text(Image& img, const Rect& clip, float x, float y, float font_size, bool bold, bool shadow,
                      const std::string& text, Color col) {
    if (col.a == 0u) return;
    const float dot_f = std::max(1.0f, font_size / 8.0f);
    const float adv = dot_f * 6.0f;
    const int dot_w = std::max(1, static_cast<int>(std::ceil(dot_f)));
    const int dot_h = std::max(1, static_cast<int>(std::ceil(dot_f)));
    const int extra_x = bold ? 1 : 0;

    auto paint_pass = [&](float ox, float oy, Color pass_col) {
        float cx = x + ox;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const unsigned char ch = static_cast<unsigned char>(text[i]);
            if (ch >= 0x80u) {
                // Skip UTF-8 continuation bytes so non-ASCII displays one placeholder box per codepoint.
                if ((ch & 0xC0u) == 0x80u) continue;
            }
            std::uint8_t rows[7] = {};
            preview_glyph_5x7(ch < 0x80u ? static_cast<char>(ch) : '?', rows);
            for (int r = 0; r < 7; ++r) {
                for (int c = 0; c < 5; ++c) {
                    if ((rows[r] & (1u << (4 - c))) == 0u) continue;
                    const int px0 = static_cast<int>(std::lround(cx + static_cast<float>(c) * dot_f));
                    const int py0 = static_cast<int>(std::lround(y + oy + static_cast<float>(r) * dot_f));
                    for (int dy = 0; dy < dot_h; ++dy) {
                        for (int dx = 0; dx < dot_w + extra_x; ++dx) {
                            const int px = px0 + dx;
                            const int py = py0 + dy;
                            if (static_cast<float>(px) >= clip.x && static_cast<float>(px) <= clip.right() &&
                                static_cast<float>(py) >= clip.y && static_cast<float>(py) <= clip.bottom()) {
                                img.blend_pixel(px, py, pass_col.r, pass_col.g, pass_col.b, pass_col.a);
                            }
                        }
                    }
                }
            }
            cx += adv;
        }
    };

    if (shadow) {
        const float off = std::max(1.0f, dot_f * 0.6f);
        paint_pass(off, off, Color{0, 0, 0, static_cast<std::uint8_t>(col.a * 3u / 4u)});
    }
    paint_pass(0.0f, 0.0f, col);
}

void render_draw_list(Image& img, const DrawList& list, const Theme& theme, bool warm_backdrop) {
    draw_synthetic_backdrop(img, warm_backdrop);

    // Draw background geometry per layer and text in exact command order by tessellating single commands.
    auto& recorder = TriangleRecorder::instance();
    const float sx = static_cast<float>(img.w) / list.layout_w;
    const float sy = static_cast<float>(img.h) / list.layout_h;
    std::vector<Rect> clip_stack;
    clip_stack.push_back(Rect{0.0f, 0.0f, static_cast<float>(img.w), static_cast<float>(img.h)});

    DrawList single;
    single.screen_w = list.screen_w;
    single.screen_h = list.screen_h;
    single.ui_scale = list.ui_scale;
    single.layout_w = list.layout_w;
    single.layout_h = list.layout_h;

    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            const Rect scaled{cmd.rect.x * sx, cmd.rect.y * sy, cmd.rect.w * sx, cmd.rect.h * sy};
            const Rect prev = clip_stack.back();
            const float x0 = std::max(prev.x, scaled.x);
            const float y0 = std::max(prev.y, scaled.y);
            const float x1 = std::min(prev.right(), scaled.right());
            const float y1 = std::min(prev.bottom(), scaled.bottom());
            clip_stack.push_back(Rect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)});
            continue;
        }
        if (cmd.kind == DrawCommandKind::PopClip) {
            if (clip_stack.size() > 1u) clip_stack.pop_back();
            continue;
        }
        if (cmd.kind == DrawCommandKind::TextRun) {
            const Color col = resolve_color(cmd.color, theme);
            draw_bitmap_text(img, clip_stack.back(), cmd.rect.x * sx, cmd.rect.y * sy, cmd.font_size * sy, cmd.bold,
                             cmd.shadow, cmd.text, col);
            continue;
        }
        single.commands.clear();
        const Rect active_px = clip_stack.back();
        const Rect active_layout{active_px.x / sx, active_px.y / sy, active_px.w / sx, active_px.h / sy};
        single.push_clip(active_layout);
        single.commands.push_back(cmd);
        single.pop_clip();
        recorder.record(single, theme, img.w, img.h);
        const auto& corners = recorder.corners();
        for (std::size_t i = 0; i + 2u < corners.size(); i += 3u) {
            rasterize_triangle(img, corners[i], corners[i + 1u], corners[i + 2u]);
        }
    }
}

bool write_ppm(const std::string& path, const Image& img) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << "P6\n" << img.w << " " << img.h << "\n255\n";
    out.write(reinterpret_cast<const char*>(img.rgb.data()), static_cast<std::streamsize>(img.rgb.size()));
    return out.good();
}

TextMetrics bitmap_measure(const std::string& text, float font_size, bool bold, void*) {
    const float dot_f = std::max(1.0f, font_size / 8.0f);
    const std::size_t cps = utf8_codepoint_count(text);
    const float extra = (bold && cps > 0u) ? 1.5f : 0.0f;
    return TextMetrics{static_cast<float>(cps) * (dot_f * 6.0f) + extra, font_size};
}

OverlayFrameState make_hud_base() {
    OverlayFrameState s;
    s.screen_w = 1280;
    s.screen_h = 720;
    s.ui_scale_percent = 100;
    s.time_sec = 0.2f;
    s.modal_open_sec = 1.0f;
    s.fps = 60;
    s.status_line = "ONLINE | ROOM: SKY-482 | 4/8 | RELAY 28ms";
    s.status_state = StatusState::Connected;
    s.safe_zones = SafeZones::standard_hud_example();

    s.toasts.push_back(HudToast{"Host verified via fingerprint ABCD-EFGH", MessageKind::Success, 1.0f, 10.0f, ""});
    s.toasts.push_back(HudToast{"Alex claimed the Beacon at Cloud Deck", MessageKind::Celebrate, 2.0f, 10.0f, ""});
    s.toasts.push_back(HudToast{"Meet near the north relay", MessageKind::Whisper, 3.0f, 10.0f, "Sam"});
    s.toasts.push_back(HudToast{"High latency warning on peer 3", MessageKind::Alert, 4.0f, 10.0f, ""});

    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Cyan;
    s.mode_panel.title = "SKYLINE BEACON RUN";
    s.mode_panel.subtitle = "Round 2 - Cloud Deck";
    s.mode_panel.role_banner = "ROLE: RUNNER";
    s.mode_panel.progress_fraction = 0.64f;
    s.mode_panel.progress_label = "1:42 LEFT";
    s.mode_panel.local_rank_index = 1;
    s.mode_panel.scoreboard_lines = {
        "1. Alex      420 pts",
        "2. You       380 pts",
        "3. Sam       310 pts",
        "4. Taylor    245 pts",
    };
    s.mode_panel.show_radar = true;
    s.mode_panel.radar_heading_x = 0.0f;
    s.mode_panel.radar_heading_y = 1.0f;
    s.mode_panel.radar_footer = "BEACON: 18M";
    s.mode_panel.radar_blips = {
        RadarBlip{0.35f, 0.55f, 18.0f, RadarBlipKind::Ping, true, false, false, "BCN"},
        RadarBlip{-0.45f, 0.25f, 14.0f, RadarBlipKind::Seeker, false, true, false, "TAG"},
        RadarBlip{0.20f, -0.35f, 9.0f, RadarBlipKind::Teammate, false, false, true, ""},
        RadarBlip{-0.22f, -0.50f, 12.0f, RadarBlipKind::Objective, false, false, false, "OBJ"},
    };
    s.mode_panel.hotkey_strip = "[F2] Menu  [F3] Chat  [Tab] Roster  |  [E] Ping  [R] Ready";
    return s;
}

MenuRow make_sample_row(const char* id, const char* label, const char* group, const char* value_text,
                        const char* shortcut, MenuRowTone tone = MenuRowTone::None, bool risky = false) {
    MenuRow r;
    r.id = id;
    r.label = label;
    r.group = group;
    r.value_text = value_text;
    r.shortcut = shortcut;
    r.tone = tone;
    r.risky = risky;
    return r;
}

OverlayFrameState make_join_scene() {
    OverlayFrameState s;
    s.screen_w = 1280;
    s.screen_h = 720;
    s.ui_scale_percent = 100;
    s.time_sec = 0.0f;
    s.modal_open_sec = 1.0f;
    s.fps = 60;
    s.status_line = "DIRECTORY: play.example.org (34ms)";
    s.status_state = StatusState::Connected;
    s.safe_zones = SafeZones::standard_hud_example();
    s.mode_panel.visible = true;
    s.mode_panel.accent = ModeHudAccent::Lime;

    auto& m = s.quick_menu;
    m.open = true;
    m.steady = true;
    m.show_row_numbers = false;
    m.title = "JOIN A GAME (ONLINE)";
    m.tabs = {"Online (6)", "LAN (1)", "Favorites (2)", "By Code"};
    m.tab_index = 0;
    m.subtitle = "Search: (all) | Show: Open + Password | Sort: Lowest Ping";
    m.rows = {
        make_sample_row("r1", "* Skyline Weekend Patrol - Station Hub (3/8)", "FAVORITES", "", "34 ms"),
        make_sample_row("r2", "* Cloud Deck Time Trial - Cloud Deck (2/6)", "FAVORITES", "", "48 ms"),
        make_sample_row("r3", "Friendly Co-op Run - Harbor Yard (4/8)", "PUBLIC ROOMS", "", "62 ms"),
        make_sample_row("r4", "Night Relay Challenge - Orbit Relay (5/8)", "PUBLIC ROOMS", "", "PASS"),
        make_sample_row("r5", "Private Practice Room - Station Hub (1/4)", "PUBLIC ROOMS", "", "PASS"),
        make_sample_row("r6", "Open Hangout Lobby - Cloud Deck (6/6)", "PUBLIC ROOMS", "", "FULL"),
        make_sample_row("r7", "Refresh Directory", "ACTIONS", "", "R"),
        make_sample_row("r8", "Join by Code or Invite", "ACTIONS", "", "C"),
    };
    m.selected_index = 0;
    m.footer_hint = "UP/DOWN SELECT | L/R TAB | F FAVORITE | ENTER JOIN | ESC BACK";
    return s;
}

OverlayFrameState make_quick_menu_scene() {
    OverlayFrameState s = make_hud_base();
    s.mode_panel.accent = ModeHudAccent::Lime;
    auto& m = s.quick_menu;
    m.open = true;
    m.steady = true;
    m.show_row_numbers = true;
    m.title = "QUICK MENU";
    m.tabs = {"Play", "Invite", "Profile", "View", "Match", "Rules"};
    m.tab_index = 0;
    m.subtitle = "Room SKY-482 | Host controls enabled";
    m.rows = {
        make_sample_row("rules", "Read the Rules", "SESSION", "", ""),
        make_sample_row("invite", "Invite Friends", "SESSION", "", "F4"),
        make_sample_row("ready", "Ready Check", "SESSION", "READY", "", MenuRowTone::Positive),
        make_sample_row("ff", "Friendly Fire", "MATCH OPTIONS", "ON", "", MenuRowTone::Positive, true),
        make_sample_row("col", "Player Collision", "MATCH OPTIONS", "OFF", "", MenuRowTone::Negative),
        make_sample_row("radar", "Compass Radar", "MATCH OPTIONS", "ON", "", MenuRowTone::Positive),
        make_sample_row("theme", "Theme: Skyline / Default", "APPEARANCE", "", ""),
        make_sample_row("leave", "Leave Multiplayer Session", "EXIT", "", "ESC"),
    };
    m.selected_index = 2;
    m.footer_hint = "UP/DOWN SELECT | L/R TAB | ENTER PICK | F2 CLOSE";
    return s;
}

OverlayFrameState make_hud_chat_scene() {
    OverlayFrameState s = make_hud_base();
    auto& c = s.chat_overlay;
    c.open = true;
    c.is_command_mode = true;
    c.prompt_title = "SLASH COMMAND CONSOLE";
    c.input_text = "/mo";
    c.ghost_suffix = "de beacon_run";
    c.autocomplete_matches = {"/mode", "/mute", "/mods", "/match"};
    c.autocomplete_index = 0;
    c.hint_line = "TAB COMPLETE | UP/DOWN HISTORY | ENTER SEND | ESC CLOSE";
    c.recent_lines = {
        "Connected to psynet-server 2.6 relay",
        "All players are ready for Round 2",
        "Watch the west ramp near the beacon!",
        "Timer under 2 minutes remaining",
    };
    c.recent_kinds = {
        MessageKind::Info,
        MessageKind::Success,
        MessageKind::Chat,
        MessageKind::Alert,
    };
    c.recent_senders = {
        "",
        "",
        "Alex",
        "",
    };
    return s;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: psynet_ui_render_samples <repo_root> <output_dir>\n";
        return 1;
    }
    const std::string repo_root = argv[1];
    const std::string out_dir = argv[2];

    const ThemeLoadResult def_res = resolve_theme_files(repo_root + "/themes/default.theme.json", "");
    const ThemeLoadResult sky_res =
        resolve_theme_files(repo_root + "/examples/themes/skyline-sample.theme.json", "");
    const ThemeLoadResult hc_res = resolve_theme_files(repo_root + "/themes/high-contrast.theme.json", "");
    if (!def_res.ok || !sky_res.ok || !hc_res.ok) {
        std::cerr << "Failed to load one or more theme files\n";
        return 1;
    }

    TextMeasurer measurer{&bitmap_measure, nullptr};
    struct SceneSpec {
        const char* name;
        OverlayFrameState state;
        const Theme* theme;
        bool warm_backdrop;
    };
    const std::vector<SceneSpec> scenes = {
        {"sample-join-default", make_join_scene(), &def_res.theme, false},
        {"sample-quick-menu-default", make_quick_menu_scene(), &def_res.theme, false},
        {"sample-hud-chat-default", make_hud_chat_scene(), &def_res.theme, false},
        {"sample-quick-menu-skyline", make_quick_menu_scene(), &sky_res.theme, true},
        {"sample-hud-high-contrast", make_quick_menu_scene(), &hc_res.theme, false},
    };

    for (const SceneSpec& spec : scenes) {
        const DrawList list = build_overlay_draw_list(spec.state, *spec.theme, measurer);
        Image img(spec.state.screen_w, spec.state.screen_h);
        render_draw_list(img, list, *spec.theme, spec.warm_backdrop);
        const std::string ppm_path = out_dir + "/" + spec.name + ".ppm";
        if (!write_ppm(ppm_path, img)) {
            std::cerr << "Failed to write " << ppm_path << "\n";
            return 1;
        }
        std::cout << "rendered " << spec.name << " (" << list.commands.size() << " commands)\n";
    }
    return 0;
}
