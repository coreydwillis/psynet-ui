#include "psynet_ui/triangle_handoff.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

psynet_ui::DrawList make_scene() {
    psynet_ui::DrawList list;
    list.screen_w = 1280;
    list.screen_h = 720;
    list.ui_scale = 1.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.fill_rect({10, 20, 200, 100}, psynet_ui::ColorToken::SurfaceCard, 1.0f, "card");
    list.outline_rect({10, 20, 200, 100}, 2.0f, psynet_ui::ColorToken::BorderDefault, 1.0f, "border");
    list.push_clip({-10, 25, 160, 80}, "clip"); // intentionally extends past left edge to test clamping
    list.fill_circle(60, 60, 15, 16, psynet_ui::ColorToken::AccentCyan, 1.0f, "dot");
    list.outline_circle(60, 60, 18, 2.0f, 16, psynet_ui::ColorToken::AccentLime, 1.0f, "ring");
    list.line(80, 50, 140, 50, 2.0f, psynet_ui::ColorToken::AccentGold, 1.0f, "line");
    list.triangle(90, 80, 110, 80, 100, 60, psynet_ui::ColorToken::AccentRed, 1.0f, "tri");
    list.text_run({16, 32, 130, 24}, "Handoff 123", 14.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "txt");
    list.pop_clip();
    return list;
}

void test_handoff_basics_and_caching() {
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    psynet_ui::TriangleHandoff handoff;
    const psynet_ui::DrawList list = make_scene();

    // Frame 1: builds geometry, marks atlas dirty with full rect.
    const auto f1 = handoff.build(list, theme, atlas, 2560, 1440, 2.0f, psynet_ui::HandoffColorEncoding::SrgbBytes);
    CHECK(f1.frame_changed);
    CHECK(!f1.truncated);
    CHECK(f1.atlas_dirty);
    CHECK(f1.atlas_dirty_rect.x == 0 && f1.atlas_dirty_rect.y == 0);
    CHECK(f1.atlas_dirty_rect.w == f1.atlas_width && f1.atlas_dirty_rect.h == f1.atlas_height);
    CHECK(f1.atlas_alpha_pixels != nullptr);
    CHECK(f1.vertices != nullptr && !f1.vertices->empty());
    CHECK(f1.indices != nullptr && !f1.indices->empty() && f1.indices->size() % 3u == 0u);
    CHECK(f1.commands != nullptr && !f1.commands->empty());

    // First quad is scaled 2x from (10,20) to (20,40) in top-left physical pixels.
    CHECK((*f1.vertices)[0].x == 20.0f);
    CHECK((*f1.vertices)[0].y == 40.0f);

    // Clamped clip rect must stay within [0, 2560] x [0, 1440].
    bool saw_clipped_textured = false;
    for (const auto& c : *f1.commands) {
        CHECK(c.clip_x >= 0 && c.clip_y >= 0);
        CHECK(c.clip_x + c.clip_w <= 2560);
        CHECK(c.clip_y + c.clip_h <= 1440);
        if (c.textured) saw_clipped_textured = true;
    }
    CHECK(saw_clipped_textured);

    // Frame 2: identical inputs must skip rebuilding and report atlas_dirty = false.
    const auto f2 = handoff.build(list, theme, atlas, 2560, 1440, 2.0f, psynet_ui::HandoffColorEncoding::SrgbBytes);
    CHECK(!f2.frame_changed);
    CHECK(!f2.atlas_dirty);
    CHECK(f2.vertices->size() == f1.vertices->size());

    // Frame 3: switching to LinearBytes must rebuild with linear-encoded colors.
    const auto f3 = handoff.build(list, theme, atlas, 2560, 1440, 2.0f, psynet_ui::HandoffColorEncoding::LinearBytes);
    CHECK(f3.frame_changed);
    CHECK(f3.encoding == psynet_ui::HandoffColorEncoding::LinearBytes);
    CHECK(psynet_ui::handoff_srgb_to_linear(0u) == 0u);
    CHECK(psynet_ui::handoff_srgb_to_linear(255u) == 255u);
    CHECK(psynet_ui::handoff_srgb_to_linear(128u) < 128u);
}

void test_handoff_limits() {
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    psynet_ui::TriangleHandoffLimits lim;
    lim.max_vertices = 12u;
    lim.max_indices = 18u;
    lim.max_commands = 2u;
    psynet_ui::TriangleHandoff handoff(lim);

    const auto f = handoff.build(make_scene(), theme, atlas, 1280, 720, 1.0f);
    CHECK(f.frame_changed);
    CHECK(f.truncated);
    CHECK(f.vertices->size() <= lim.max_vertices);
    CHECK(f.indices->size() <= lim.max_indices);
    CHECK(f.commands->size() <= lim.max_commands);
}

} // namespace

int main() {
    test_handoff_basics_and_caching();
    test_handoff_limits();
    if (g_failures > 0) {
        std::fprintf(stderr, "test_triangle_handoff: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_triangle_handoff: ok\n");
    return 0;
}
