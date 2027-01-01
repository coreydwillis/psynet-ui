#include "psynet_ui/d3d9_backend.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cstdio>
#include <unordered_set>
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

class MockD3d9Adapter final : public psynet_ui::ID3d9Adapter {
public:
    explicit MockD3d9Adapter(bool ex) : is_ex_(ex) {}

    bool is_device_ex() const noexcept override { return is_ex_; }

    psynet_ui::D3d9StateBlockHandle capture_state_block() override {
        const std::uint64_t id = next_sb_++;
        live_state_blocks.insert(id);
        ++captures;
        return psynet_ui::D3d9StateBlockHandle{id};
    }

    void apply_and_release_state_block(psynet_ui::D3d9StateBlockHandle block) override {
        CHECK(live_state_blocks.erase(block.id) == 1u);
        ++restores;
    }

    psynet_ui::D3d9TextureHandle create_rgba_texture(int, int, psynet_ui::D3d9TexturePool pool) override {
        last_pool = pool;
        const std::uint64_t id = next_tex_++;
        live_textures.insert(id);
        ++tex_creates;
        return psynet_ui::D3d9TextureHandle{id};
    }

    bool upload_rgba_texture(psynet_ui::D3d9TextureHandle tex, int, int, const std::uint8_t*) override {
        ++tex_uploads;
        return live_textures.count(tex.id) == 1u;
    }

    void release_texture(psynet_ui::D3d9TextureHandle tex) override {
        CHECK(live_textures.erase(tex.id) == 1u);
        ++tex_releases;
    }

    void setup_overlay_pipeline(int, int) override { ++pipeline_setups; }
    void set_scissor(psynet_ui::D3d9ClipRect rect) override { last_scissor = rect; }
    void bind_texture(psynet_ui::D3d9TextureHandle) override { ++binds; }

    void draw_indexed_triangles(const psynet_ui::D3d9Vertex* vertices, std::size_t vertex_count,
                                const std::uint32_t*, std::size_t index_count) override {
        CHECK(vertex_count > 0u);
        CHECK(index_count > 0u && index_count % 3u == 0u);
        if (first_draw_vertices.empty()) {
            first_draw_vertices.assign(vertices, vertices + vertex_count);
        }
        ++draws;
    }

    bool is_ex_ = false;
    std::uint64_t next_sb_ = 1u;
    std::uint64_t next_tex_ = 1u;
    std::unordered_set<std::uint64_t> live_state_blocks;
    std::unordered_set<std::uint64_t> live_textures;
    psynet_ui::D3d9TexturePool last_pool = psynet_ui::D3d9TexturePool::Managed;
    psynet_ui::D3d9ClipRect last_scissor{};
    std::vector<psynet_ui::D3d9Vertex> first_draw_vertices;
    int captures = 0;
    int restores = 0;
    int tex_creates = 0;
    int tex_uploads = 0;
    int tex_releases = 0;
    int pipeline_setups = 0;
    int binds = 0;
    int draws = 0;
};

psynet_ui::DrawList make_list() {
    psynet_ui::DrawList list;
    list.screen_w = 1280;
    list.screen_h = 720;
    list.ui_scale = 1.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.fill_rect({10, 20, 120, 40}, psynet_ui::ColorToken::AccentCyan, 1.0f, "card");
    list.text_run({16, 28, 100, 20}, "D3D9 Test", 14.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "txt");
    return list;
}

void test_d3d9_standard_and_half_pixel() {
    MockD3d9Adapter adapter(false);
    psynet_ui::D3d9Backend backend(&adapter);
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    const psynet_ui::DrawList list = make_list();

    CHECK(backend.active_texture_pool() == psynet_ui::D3d9TexturePool::Managed);

    const auto s1 = backend.render(list, theme, atlas, 1280, 720, 1.0f, 100u);
    CHECK(s1.rendered);
    CHECK(!s1.skipped_duplicate_frame);
    CHECK(s1.atlas_uploaded);
    CHECK(s1.texture_pool == psynet_ui::D3d9TexturePool::Managed);
    CHECK(adapter.captures == 1 && adapter.restores == 1);
    CHECK(adapter.live_state_blocks.empty());
    CHECK(adapter.last_pool == psynet_ui::D3d9TexturePool::Managed);
    CHECK(!adapter.first_draw_vertices.empty());
    // First quad top-left (10, 20) shifted by (-0.5, -0.5).
    CHECK(adapter.first_draw_vertices[0].x == 9.5f);
    CHECK(adapter.first_draw_vertices[0].y == 19.5f);
    const psynet_ui::Color cyan = theme.color(psynet_ui::ColorToken::AccentCyan);
    CHECK(adapter.first_draw_vertices[0].bgra == psynet_ui::d3d9_pack_color(cyan.r, cyan.g, cyan.b, cyan.a));

    // Repeated Present within same frame_id must be skipped.
    const int draws_before = adapter.draws;
    const auto s_dup = backend.render(list, theme, atlas, 1280, 720, 1.0f, 100u);
    CHECK(!s_dup.rendered);
    CHECK(s_dup.skipped_duplicate_frame);
    CHECK(adapter.draws == draws_before);

    // Next frame_id draws cleanly without re-uploading atlas.
    const auto s2 = backend.render(list, theme, atlas, 1280, 720, 1.0f, 101u);
    CHECK(s2.rendered);
    CHECK(!s2.atlas_uploaded);
    CHECK(adapter.captures == 2 && adapter.restores == 2);

    backend.release_resources();
    CHECK(adapter.live_textures.empty());
}

void test_d3d9_ex_and_device_reset_cycles() {
    MockD3d9Adapter adapter(true);
    psynet_ui::D3d9Backend backend(&adapter);
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    const psynet_ui::DrawList list = make_list();

    CHECK(backend.active_texture_pool() == psynet_ui::D3d9TexturePool::DefaultDynamic);

    for (int i = 0; i < 1000; ++i) {
        const auto s = backend.render(list, theme, atlas, 1280, 720, 1.0f, static_cast<std::uint64_t>(i + 1));
        CHECK(s.rendered);
        CHECK(adapter.last_pool == psynet_ui::D3d9TexturePool::DefaultDynamic);
        backend.on_device_lost();
        CHECK(backend.is_device_lost());
        CHECK(adapter.live_textures.empty());
        CHECK(adapter.live_state_blocks.empty());

        // Rendering while lost does nothing.
        const auto s_lost = backend.render(list, theme, atlas, 1280, 720, 1.0f, static_cast<std::uint64_t>(i + 1000));
        CHECK(!s_lost.rendered);
        backend.on_device_reset();
        CHECK(!backend.is_device_lost());
    }
    CHECK(adapter.live_textures.empty());
    CHECK(adapter.live_state_blocks.empty());
}

} // namespace

int main() {
    test_d3d9_standard_and_half_pixel();
    test_d3d9_ex_and_device_reset_cycles();
    if (g_failures > 0) {
        std::fprintf(stderr, "test_d3d9_backend: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_d3d9_backend: ok\n");
    return 0;
}
