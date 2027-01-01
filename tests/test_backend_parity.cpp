#include "psynet_ui/d3d9_backend.h"
#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/gl21_backend.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_handoff.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

struct ParityDiff {
    bool ok = true;
    std::size_t first_vertex = 0u;
    int max_color_delta = 0;
    float max_pos_delta = 0.0f;
};

ParityDiff compare_gl_and_handoff(const std::vector<psynet_ui::Gl21Vertex>& gl_verts,
                                  const std::vector<std::uint32_t>& gl_idx,
                                  const psynet_ui::TriangleHandoffFrame& hf,
                                  float pos_tol = 0.01f,
                                  int color_tol = 0) {
    ParityDiff d;
    if (!hf.vertices || !hf.indices || gl_verts.size() != hf.vertices->size() ||
        gl_idx.size() != hf.indices->size()) {
        d.ok = false;
        return d;
    }
    for (std::size_t i = 0u; i < gl_idx.size(); ++i) {
        if (gl_idx[i] != (*hf.indices)[i]) {
            d.ok = false;
            d.first_vertex = i;
            return d;
        }
    }
    for (std::size_t i = 0u; i < gl_verts.size(); ++i) {
        const auto& a = gl_verts[i];
        const auto& b = (*hf.vertices)[i];
        const float pd = std::max(std::fabs(a.x - b.x), std::fabs(a.y - b.y));
        const int cd = std::max({std::abs(static_cast<int>(a.r) - static_cast<int>(b.r)),
                                 std::abs(static_cast<int>(a.g) - static_cast<int>(b.g)),
                                 std::abs(static_cast<int>(a.b) - static_cast<int>(b.b)),
                                 std::abs(static_cast<int>(a.a) - static_cast<int>(b.a))});
        if (pd > d.max_pos_delta) d.max_pos_delta = pd;
        if (cd > d.max_color_delta) d.max_color_delta = cd;
        if (pd > pos_tol || cd > color_tol) {
            if (d.ok) d.first_vertex = i;
            d.ok = false;
        }
    }
    return d;
}

class CaptureD3d9Adapter final : public psynet_ui::ID3d9Adapter {
public:
    bool is_device_ex() const noexcept override { return false; }
    psynet_ui::D3d9StateBlockHandle capture_state_block() override {
        ++captures;
        return psynet_ui::D3d9StateBlockHandle{1u};
    }
    void apply_and_release_state_block(psynet_ui::D3d9StateBlockHandle) override { ++restores; }
    psynet_ui::D3d9TextureHandle create_rgba_texture(int, int, psynet_ui::D3d9TexturePool) override {
        return psynet_ui::D3d9TextureHandle{next_tex++};
    }
    bool upload_rgba_texture(psynet_ui::D3d9TextureHandle, int, int, const std::uint8_t*) override { return true; }
    void release_texture(psynet_ui::D3d9TextureHandle) override {}
    void setup_overlay_pipeline(int, int) override {}
    void set_scissor(psynet_ui::D3d9ClipRect) override {}
    void bind_texture(psynet_ui::D3d9TextureHandle) override {}
    void draw_indexed_triangles(const psynet_ui::D3d9Vertex* verts, std::size_t nverts,
                                const std::uint32_t*, std::size_t) override {
        if (captured.empty() && verts && nverts > 0u) {
            captured.assign(verts, verts + nverts);
        }
    }

    int captures = 0;
    int restores = 0;
    std::uint64_t next_tex = 1u;
    std::vector<psynet_ui::D3d9Vertex> captured;
};

psynet_ui::DrawList make_parity_scene() {
    psynet_ui::DrawList list;
    list.screen_w = 1280;
    list.screen_h = 720;
    list.ui_scale = 1.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.fill_rect({16, 16, 360, 120}, psynet_ui::ColorToken::SurfaceCard, 1.0f, "card");
    list.outline_rect({16, 16, 360, 120}, 2.0f, psynet_ui::ColorToken::BorderDefault, 1.0f, "border");
    list.push_clip({24, 24, 344, 104}, "clip");
    list.fill_circle(56, 76, 18, 24, psynet_ui::ColorToken::AccentCyan, 1.0f, "dot");
    list.outline_circle(56, 76, 22, 2.0f, 24, psynet_ui::ColorToken::AccentLime, 1.0f, "ring");
    list.line(90, 62, 340, 62, 2.0f, psynet_ui::ColorToken::AccentGold, 1.0f, "line");
    list.triangle(92, 92, 112, 92, 102, 74, psynet_ui::ColorToken::AccentRed, 1.0f, "tri");
    list.text_run({92, 32, 250, 24}, "Parity Scene 123", 16.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "txt");
    list.pop_clip();
    return list;
}

void run_theme_parity(const psynet_ui::Theme& theme) {
    const psynet_ui::DrawList scene = make_parity_scene();

    psynet_ui::FontAtlas gl_atlas;
    std::vector<psynet_ui::Gl21Vertex> gl_verts;
    std::vector<std::uint32_t> gl_idx;
    std::vector<psynet_ui::Gl21Batch> gl_batches;
    psynet_ui::build_gl21_geometry(scene, theme, gl_atlas, 1.0f, false, gl_verts, gl_idx, gl_batches);

    psynet_ui::FontAtlas hf_atlas;
    psynet_ui::TriangleHandoff handoff;
    const auto hf = handoff.build(scene, theme, hf_atlas, 1280, 720, 1.0f,
                                  psynet_ui::HandoffColorEncoding::SrgbBytes);

    // Gates 1 & 2: exact vertex/index layout and token color parity.
    const ParityDiff diff = compare_gl_and_handoff(gl_verts, gl_idx, hf);
    CHECK(diff.ok);

    // Gate 3 & 4: D3D9 matches TriangleHandoff with exact -0.5px offset and balanced state block.
    CaptureD3d9Adapter d3d_adapter;
    psynet_ui::D3d9Backend d3d(&d3d_adapter);
    psynet_ui::FontAtlas d3d_atlas;
    const auto d3d_stats = d3d.render(scene, theme, d3d_atlas, 1280, 720, 1.0f, 1u);
    CHECK(d3d_stats.rendered);
    CHECK(d3d_adapter.captures == d3d_adapter.restores);
    CHECK(d3d_adapter.captured.size() == hf.vertices->size());
    for (std::size_t i = 0u; i < hf.vertices->size(); ++i) {
        const auto& hv = (*hf.vertices)[i];
        const auto& dv = d3d_adapter.captured[i];
        CHECK(std::fabs((dv.x + 0.5f) - hv.x) < 0.001f);
        CHECK(std::fabs((dv.y + 0.5f) - hv.y) < 0.001f);
        CHECK(dv.bgra == psynet_ui::d3d9_pack_color(hv.r, hv.g, hv.b, hv.a));
    }

    // Proof that moving a vertex by 1px fails the parity gate.
    auto moved_verts = gl_verts;
    moved_verts[0].x += 1.0f;
    CHECK(!compare_gl_and_handoff(moved_verts, gl_idx, hf).ok);

    // Proof that changing a color by 1 byte fails the parity gate.
    auto recolored_verts = gl_verts;
    recolored_verts[0].r = static_cast<std::uint8_t>(recolored_verts[0].r ^ 1u);
    CHECK(!compare_gl_and_handoff(recolored_verts, gl_idx, hf).ok);
}

} // namespace

int main() {
    run_theme_parity(psynet_ui::default_theme());
    run_theme_parity(psynet_ui::high_contrast_theme());

    psynet_ui::Theme game_theme = psynet_ui::default_theme();
    game_theme.set_color(psynet_ui::ColorToken::AccentCyan, psynet_ui::Color{0, 210, 180, 255});
    run_theme_parity(game_theme);

    if (g_failures > 0) {
        std::fprintf(stderr, "test_backend_parity: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_backend_parity: ok (default, high-contrast, game themes)\n");
    return 0;
}
