#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_recorder.h"

using namespace psynet_ui;

namespace {

template <typename Function>
Function gl_fn(const char* name) {
    return reinterpret_cast<Function>(TriangleRecorder::find(name));
}

} // namespace

int main() {
    auto& recorder = TriangleRecorder::instance();
    const auto begin = gl_fn<void (*)(unsigned)>("glBegin");
    const auto end = gl_fn<void (*)()>("glEnd");
    const auto vertex = gl_fn<void (*)(float, float)>("glVertex2f");
    const auto color = gl_fn<void (*)(float, float, float, float)>("glColor4f");
    const auto ortho = gl_fn<void (*)(double, double, double, double, double, double)>("glOrtho");
    const auto get = gl_fn<void (*)(unsigned, int*)>("glGetIntegerv");

    // Legacy OpenGL-name shim
    recorder.start(1280, 960);
    int viewport[4] = {-1, -1, -1, -1};
    get(0x0BA2u, viewport);
    CHECK(viewport[0] == 0 && viewport[1] == 0 && viewport[2] == 1280 && viewport[3] == 960);
    ortho(0.0, 640.0, 480.0, 0.0, -1.0, 1.0);
    color(1.0f, 0.5f, -1.0f, 2.0f);
    begin(0x0007u);
    vertex(10.0f, 20.0f);
    vertex(30.0f, 20.0f);
    vertex(30.0f, 40.0f);
    vertex(10.0f, 40.0f);
    end();
    CHECK(recorder.corners().size() == 6u);
    CHECK(recorder.corners()[0].x == 20.0f && recorder.corners()[0].y == 40.0f);
    CHECK(recorder.corners()[5].x == 20.0f && recorder.corners()[5].y == 80.0f);
    CHECK(recorder.corners()[0].red == 255 && recorder.corners()[0].green == 128 &&
          recorder.corners()[0].blue == 0 && recorder.corners()[0].alpha == 255);

    recorder.start(640, 480);
    ortho(0.0, 640.0, 480.0, 0.0, -1.0, 1.0);
    CHECK(recorder.corners().empty());
    begin(0x0001u);
    vertex(0.0f, 10.0f);
    vertex(100.0f, 10.0f);
    end();
    CHECK(recorder.corners().size() == 6u);
    begin(0x0002u);
    vertex(5.0f, 5.0f);
    vertex(9.0f, 5.0f);
    vertex(9.0f, 9.0f);
    end();
    CHECK(recorder.corners().size() == 24u);
    CHECK(TriangleRecorder::find("glCompileShader") == nullptr);

    // DrawList tessellation with clip rect clamping
    const Theme theme = default_theme();
    DrawList list;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.push_clip(Rect{100.0f, 100.0f, 50.0f, 50.0f});
    list.fill_rect(Rect{80.0f, 80.0f, 100.0f, 100.0f}, ColorToken::AccentCyan, 1.0f);
    list.pop_clip();
    list.outline_rect(Rect{10.0f, 10.0f, 40.0f, 20.0f}, 2.0f, ColorToken::BorderDefault, 1.0f);
    list.fill_circle(200.0f, 200.0f, 12.0f, 12, ColorToken::AccentLime, 1.0f);
    list.outline_circle(250.0f, 200.0f, 12.0f, 1.0f, 12, ColorToken::AccentGold, 1.0f);
    list.text_run(Rect{0.0f, 0.0f, 50.0f, 14.0f}, "skipped", 14.0f, false, false, ColorToken::TextPrimary, 1.0f);

    recorder.record(list, theme, 1280, 720);
    CHECK(recorder.corners().size() % 3u == 0u);
    CHECK(recorder.corners().size() >= 6u + 24u + 36u);
    // Clipped quad should lie strictly inside [100, 150] x [100, 150]
    for (std::size_t i = 0; i < 6u; ++i) {
        const auto& c = recorder.corners()[i];
        CHECK(c.x >= 100.0f && c.x <= 150.0f && c.y >= 100.0f && c.y <= 150.0f);
        CHECK(c.red == theme.color(ColorToken::AccentCyan).r &&
              c.green == theme.color(ColorToken::AccentCyan).g &&
              c.blue == theme.color(ColorToken::AccentCyan).b);
    }

    return failures == 0 ? 0 : 1;
}
