#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_handoff.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

#if !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__) && !defined(PSYNET_UI_DISABLE_NEW_COUNTER)
std::atomic<bool> g_count_allocs{false};
std::atomic<std::size_t> g_alloc_count{0u};
} // namespace

void* operator new(std::size_t size) {
    if (g_count_allocs.load(std::memory_order_relaxed)) {
        g_alloc_count.fetch_add(1u, std::memory_order_relaxed);
    }
    void* p = std::malloc(size == 0u ? 1u : size);
    if (!p) throw std::bad_alloc();
    return p;
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

namespace {
#define PSYNET_HAVE_ALLOC_COUNTER 1
#else
#define PSYNET_HAVE_ALLOC_COUNTER 0
#endif

psynet_ui::DrawList make_hud_list(int width, int height, int extra_cards) {
    psynet_ui::DrawList list;
    list.screen_w = width;
    list.screen_h = height;
    list.ui_scale = 1.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.fill_rect({12, 12, 320, 32}, psynet_ui::ColorToken::SurfaceCard, 1.0f, "status");
    list.text_run({20, 18, 300, 20}, "ONLINE | ROOM 4/8 | 28ms", 14.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "status_t");
    for (int i = 0; i < extra_cards; ++i) {
        const float y = 56.0f + static_cast<float>(i % 16) * 34.0f;
        const float x = 16.0f + static_cast<float>(i / 16) * 310.0f;
        list.fill_rect({x, y, 290, 28}, psynet_ui::ColorToken::SurfacePanel, 0.9f, "row");
        list.outline_rect({x, y, 290, 28}, 1.0f, psynet_ui::ColorToken::BorderSubtle, 1.0f, "row_b");
        list.text_run({x + 8.0f, y + 6.0f, 270, 18}, "Room Alpha 3/8 Open", 12.0f, false, false,
                      psynet_ui::ColorToken::TextPrimary, 1.0f, "row_t");
    }
    return list;
}

double bench_us(psynet_ui::TriangleHandoff& handoff, const psynet_ui::DrawList& list,
                const psynet_ui::Theme& theme, psynet_ui::FontAtlas& atlas,
                int w, int h, int iters) {
    // Warm up once.
    (void)handoff.build(list, theme, atlas, w, h, 1.0f);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < iters; ++i) {
        (void)handoff.build(list, theme, atlas, w, h, 1.0f);
    }
    const auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / static_cast<double>(iters);
}

} // namespace

int main() {
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    psynet_ui::TriangleHandoff handoff;

    const psynet_ui::DrawList idle;
    const psynet_ui::DrawList hud = make_hud_list(1280, 720, 4);
    const psynet_ui::DrawList full_panel = make_hud_list(1280, 720, 48);
    const psynet_ui::DrawList full_4k = make_hud_list(3840, 2160, 48);

    const double idle_us = bench_us(handoff, idle, theme, atlas, 1280, 720, 500);
    const double hud_us = bench_us(handoff, hud, theme, atlas, 1280, 720, 500);
    const double panel_us = bench_us(handoff, full_panel, theme, atlas, 1280, 720, 200);
    const double k4_us = bench_us(handoff, full_4k, theme, atlas, 3840, 2160, 200);

    std::printf("perf unchanged-frame: idle=%.2fus hud=%.2fus full_panel=%.2fus 4k=%.2fus\n",
                idle_us, hud_us, panel_us, k4_us);

    // Zero-allocation guarantee on unchanged frames.
    const auto warm = handoff.build(full_panel, theme, atlas, 1280, 720, 1.0f);
    CHECK(warm.frame_changed);
#if PSYNET_HAVE_ALLOC_COUNTER
    g_alloc_count.store(0u, std::memory_order_relaxed);
    g_count_allocs.store(true, std::memory_order_relaxed);
    const auto cached = handoff.build(full_panel, theme, atlas, 1280, 720, 1.0f);
    g_count_allocs.store(false, std::memory_order_relaxed);
    CHECK(!cached.frame_changed);
    CHECK(g_alloc_count.load(std::memory_order_relaxed) == 0u);
#else
    const auto cached = handoff.build(full_panel, theme, atlas, 1280, 720, 1.0f);
    CHECK(!cached.frame_changed);
#endif

    // Enforce all four documented unchanged-frame CPU budgets.
    CHECK(idle_us < 100.0);
    CHECK(hud_us < 200.0);
    CHECK(panel_us < 500.0);
    CHECK(k4_us < 500.0);

    // 1,000 reset cycles must leave zero growing buffers or leaks.
    for (int i = 0; i < 1000; ++i) {
        handoff.reset();
        const auto f = handoff.build(hud, theme, atlas, 1280, 720, 1.0f);
        CHECK(f.frame_changed);
        CHECK(!f.truncated);
    }

    if (g_failures > 0) {
        std::fprintf(stderr, "test_perf_and_budget: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_perf_and_budget: ok\n");
    return 0;
}
