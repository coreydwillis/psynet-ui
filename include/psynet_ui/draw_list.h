#pragma once

// Backend-agnostic draw list produced by the headless layout engine.
// All coordinates are in layout space (1280x720 reference, scaled by ui_scale).
// All colors reference theme tokens rather than raw RGBA values.

#include "psynet_ui/hud_layout.h"
#include "psynet_ui/theme.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

enum class DrawCommandKind : std::uint8_t {
    FillRect = 0,
    OutlineRect,
    FillCircle,
    OutlineCircle,
    Line,
    Triangle,
    TextRun,
    PushClip,
    PopClip,
};

struct ColorRef {
    ColorToken token = ColorToken::TextPrimary;
    float alpha_scale = 1.0f;
};

struct DrawCommand {
    DrawCommandKind kind = DrawCommandKind::FillRect;
    Rect rect{};
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    float radius = 0.0f;
    float thickness = 1.0f;
    int segments = 24;
    ColorRef color{};
    std::string text;
    float font_size = 14.0f;
    bool bold = false;
    bool shadow = true;
    std::string role;
};

struct DrawList {
    int screen_w = 1280;
    int screen_h = 720;
    float ui_scale = 1.0f;
    float layout_w = 1280.0f;
    float layout_h = 720.0f;
    std::vector<DrawCommand> commands;

    void fill_rect(Rect rect, ColorToken token, float alpha_scale = 1.0f, const char* role = "");
    void outline_rect(Rect rect, float thickness, ColorToken token, float alpha_scale = 1.0f, const char* role = "");
    void fill_circle(float cx, float cy, float radius, int segments, ColorToken token, float alpha_scale = 1.0f,
                     const char* role = "");
    void outline_circle(float cx, float cy, float radius, float thickness, int segments, ColorToken token,
                        float alpha_scale = 1.0f, const char* role = "");
    void line(float x0, float y0, float x1, float y1, float thickness, ColorToken token, float alpha_scale = 1.0f,
              const char* role = "");
    void triangle(float x0, float y0, float x1, float y1, float x2, float y2, ColorToken token,
                  float alpha_scale = 1.0f, const char* role = "");
    void text_run(Rect box, const std::string& text, float font_size, bool bold, bool shadow, ColorToken token,
                  float alpha_scale = 1.0f, const char* role = "");
    void push_clip(Rect rect, const char* role = "");
    void pop_clip();
};

// Resolves a token reference and alpha multiplier against the active theme.
Color resolve_color(ColorRef ref, const Theme& theme);

// Formats a DrawList into canonical readable text (coordinates rounded to integer tenths)
// for golden tests and cross-OS parity diffs.
std::string format_draw_list(const DrawList& list);

} // namespace psynet_ui
