#pragma once

// Headless triangle recorder that converts either a DrawList or legacy OpenGL immediate-mode calls
// into pixel-space colored triangles for CI parity diffs and software/external renderers.

#include "psynet_ui/hud_layout.h"

#include <cstdint>
#include <vector>

namespace psynet_ui {

struct DrawList;
struct Theme;

struct TriangleCorner {
    float x = 0.0f;
    float y = 0.0f;
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = 0;
};

class TriangleRecorder {
public:
    using Corner = TriangleCorner;
    using ProcAddress = void (*)();

    static TriangleRecorder& instance();

    // Clears recorded triangles for a frame of the given pixel dimensions.
    void start(int width, int height);

    // Tessellates all geometric commands in a DrawList into pixel-space triangles.
    // TextRun commands are skipped here (glyph rendering belongs to font/raster backends).
    void record(const DrawList& list, const Theme& theme, int pixel_w, int pixel_h);

    const std::vector<Corner>& corners() const { return corners_; }
    int width() const { return width_; }
    int height() const { return height_; }

    // Legacy compatibility shim mirroring glXGetProcAddress/wglGetProcAddress.
    // Callers must cast the returned ProcAddress back to the exact original function-pointer signature
    // before invoking it (valid in C++17 [expr.reinterpret.cast]/6). New callers should use the typed
    // record(const DrawList&, const Theme&, int, int) method instead.
    // Returns nullptr for names the recorder does not emulate.
    static ProcAddress find(const char* name);

private:
    static std::uint8_t to_byte(float v);

    void push_triangle(const Corner& a, const Corner& b, const Corner& c);
    void push_clipped_triangle(const Corner& a, const Corner& b, const Corner& c);
    void push_clipped_quad(float x, float y, float w, float h, std::uint8_t r, std::uint8_t g,
                           std::uint8_t b, std::uint8_t a);
    void push_line(const Corner& a, const Corner& b, float thickness);
    void finish_gl_shape();

    int width_ = 0;
    int height_ = 0;
    float scale_x_ = 1.0f;
    float scale_y_ = 1.0f;
    unsigned shape_ = 0;
    Corner color_{};
    std::vector<Corner> points_;
    std::vector<Corner> corners_;
    std::vector<Rect> clip_stack_;
};

} // namespace psynet_ui
