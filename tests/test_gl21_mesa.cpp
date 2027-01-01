#include "psynet_ui/gl21_backend.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <vector>

namespace {

using EglDisplay = void*;
using EglConfig = void*;
using EglContext = void*;
using EglSurface = void*;
using EglEnum = unsigned int;
using EglInt = int;
using EglBool = unsigned int;

constexpr EglEnum kEglOpenGlApi = 0x30A2u;
constexpr EglEnum kEglRenderableType = 0x3040u;
constexpr EglEnum kEglOpenGlBit = 0x0008u;
constexpr EglEnum kEglSurfaceType = 0x3033u;
constexpr EglEnum kEglPbufferBit = 0x0001u;
constexpr EglEnum kEglRedSize = 0x3024u;
constexpr EglEnum kEglGreenSize = 0x3023u;
constexpr EglEnum kEglBlueSize = 0x3022u;
constexpr EglEnum kEglAlphaSize = 0x3021u;
constexpr EglEnum kEglWidth = 0x3057u;
constexpr EglEnum kEglHeight = 0x3056u;
constexpr EglEnum kEglNone = 0x3038u;
constexpr EglEnum kEglContextMajorVersion = 0x3098u;
constexpr EglEnum kEglContextMinorVersion = 0x30FB;
constexpr EglEnum kEglPlatformSurfacelessMesa = 0x31DDu;

constexpr unsigned int kGlColorBufferBit = 0x00004000u;
constexpr unsigned int kGlRgba = 0x1908u;
constexpr unsigned int kGlUnsignedByte = 0x1401u;
constexpr unsigned int kGlDepthTest = 0x0B71u;
constexpr unsigned int kGlBlend = 0x0BE2u;
constexpr unsigned int kGlScissorTest = 0x0C11u;
constexpr unsigned int kGlViewport = 0x0BA2u;
constexpr unsigned int kGlProjectionMatrix = 0x0BA7u;
constexpr unsigned int kGlModelviewMatrix = 0x0BA6u;

template <typename Fn>
bool load_sym(void* lib, const char* name, Fn& out) {
    void* p = ::dlsym(lib, name);
    if (!p) return false;
    std::memcpy(&out, &p, sizeof(out));
    return true;
}

template <typename Fn>
bool load_egl_proc(void* (*get_proc)(const char*), void* lib, const char* name, Fn& out) {
    void* p = get_proc ? get_proc(name) : nullptr;
    if (!p) p = ::dlsym(lib, name);
    if (!p) return false;
    std::memcpy(&out, &p, sizeof(out));
    return true;
}

struct GlStateSnap {
    int vp[4] = {};
    float proj[16] = {};
    float mv[16] = {};
    unsigned char depth = 0;
    unsigned char blend = 0;
    unsigned char scissor = 0;
};

int g_failures = 0;
void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        ++g_failures;
    }
}
#define CHECK(expr) check((expr), #expr, __LINE__)

void* (*g_egl_get_proc)(const char*) = nullptr;
void* g_gl_lib = nullptr;

void* mesa_gl_loader(const char* name, void*) {
    if (g_egl_get_proc) {
        void* p = g_egl_get_proc(name);
        if (p) return p;
    }
    return g_gl_lib ? ::dlsym(g_gl_lib, name) : nullptr;
}

} // namespace

int main() {
    void* egl_lib = ::dlopen("libEGL.so.1", RTLD_LAZY | RTLD_LOCAL);
    g_gl_lib = ::dlopen("libGL.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!egl_lib || !g_gl_lib) {
        std::printf("test_gl21_mesa: skipped (libEGL.so.1 or libGL.so.1 not available)\n");
        return 0;
    }

    if (!load_sym(egl_lib, "eglGetProcAddress", g_egl_get_proc)) {
        std::printf("test_gl21_mesa: skipped (eglGetProcAddress missing)\n");
        return 0;
    }

    EglDisplay (*egl_get_display)(void*) = nullptr;
    EglDisplay (*egl_get_platform_display)(EglEnum, void*, const EglInt*) = nullptr;
    EglBool (*egl_initialize)(EglDisplay, EglInt*, EglInt*) = nullptr;
    EglBool (*egl_terminate)(EglDisplay) = nullptr;
    EglBool (*egl_bind_api)(EglEnum) = nullptr;
    EglBool (*egl_choose_config)(EglDisplay, const EglInt*, EglConfig*, EglInt, EglInt*) = nullptr;
    EglSurface (*egl_create_pbuffer)(EglDisplay, EglConfig, const EglInt*) = nullptr;
    EglBool (*egl_destroy_surface)(EglDisplay, EglSurface) = nullptr;
    EglContext (*egl_create_context)(EglDisplay, EglConfig, EglContext, const EglInt*) = nullptr;
    EglBool (*egl_destroy_context)(EglDisplay, EglContext) = nullptr;
    EglBool (*egl_make_current)(EglDisplay, EglSurface, EglSurface, EglContext) = nullptr;

    if (!load_sym(egl_lib, "eglGetDisplay", egl_get_display) ||
        !load_sym(egl_lib, "eglInitialize", egl_initialize) ||
        !load_sym(egl_lib, "eglTerminate", egl_terminate) ||
        !load_sym(egl_lib, "eglBindAPI", egl_bind_api) ||
        !load_sym(egl_lib, "eglChooseConfig", egl_choose_config) ||
        !load_sym(egl_lib, "eglCreatePbufferSurface", egl_create_pbuffer) ||
        !load_sym(egl_lib, "eglDestroySurface", egl_destroy_surface) ||
        !load_sym(egl_lib, "eglCreateContext", egl_create_context) ||
        !load_sym(egl_lib, "eglDestroyContext", egl_destroy_context) ||
        !load_sym(egl_lib, "eglMakeCurrent", egl_make_current)) {
        std::printf("test_gl21_mesa: skipped (incomplete EGL)\n");
        return 0;
    }
    load_egl_proc(g_egl_get_proc, egl_lib, "eglGetPlatformDisplayEXT", egl_get_platform_display);

    EglDisplay dpy = nullptr;
    if (egl_get_platform_display) {
        dpy = egl_get_platform_display(kEglPlatformSurfacelessMesa, nullptr, nullptr);
    }
    if (!dpy) {
        dpy = egl_get_display(nullptr);
    }
    EglInt maj = 0, min = 0;
    if (!dpy || !egl_initialize(dpy, &maj, &min)) {
        std::printf("test_gl21_mesa: skipped (no headless EGL display)\n");
        return 0;
    }
    if (!egl_bind_api(kEglOpenGlApi)) {
        egl_terminate(dpy);
        std::printf("test_gl21_mesa: skipped (desktop OpenGL API unavailable)\n");
        return 0;
    }

    const EglInt cfg_attribs[] = {
        static_cast<EglInt>(kEglRenderableType), static_cast<EglInt>(kEglOpenGlBit),
        static_cast<EglInt>(kEglSurfaceType), static_cast<EglInt>(kEglPbufferBit),
        static_cast<EglInt>(kEglRedSize), 8,
        static_cast<EglInt>(kEglGreenSize), 8,
        static_cast<EglInt>(kEglBlueSize), 8,
        static_cast<EglInt>(kEglAlphaSize), 8,
        static_cast<EglInt>(kEglNone)
    };
    EglConfig cfg = nullptr;
    EglInt num_cfg = 0;
    if (!egl_choose_config(dpy, cfg_attribs, &cfg, 1, &num_cfg) || num_cfg < 1) {
        egl_terminate(dpy);
        std::printf("test_gl21_mesa: skipped (no matching EGL pbuffer config)\n");
        return 0;
    }

    const int kW = 320;
    const int kH = 180;
    const EglInt pb_attribs[] = {
        static_cast<EglInt>(kEglWidth), kW,
        static_cast<EglInt>(kEglHeight), kH,
        static_cast<EglInt>(kEglNone)
    };
    EglSurface surf = egl_create_pbuffer(dpy, cfg, pb_attribs);
    const EglInt ctx_attribs[] = {
        static_cast<EglInt>(kEglContextMajorVersion), 2,
        static_cast<EglInt>(kEglContextMinorVersion), 1,
        static_cast<EglInt>(kEglNone)
    };
    EglContext ctx = egl_create_context(dpy, cfg, nullptr, ctx_attribs);
    if (!surf || !ctx || !egl_make_current(dpy, surf, surf, ctx)) {
        if (ctx) egl_destroy_context(dpy, ctx);
        if (surf) egl_destroy_surface(dpy, surf);
        egl_terminate(dpy);
        std::printf("test_gl21_mesa: skipped (failed to create OpenGL 2.1 context)\n");
        return 0;
    }

    void (*gl_clear_color)(float, float, float, float) = nullptr;
    void (*gl_clear)(unsigned int) = nullptr;
    void (*gl_read_pixels)(int, int, int, int, unsigned int, unsigned int, void*) = nullptr;
    void (*gl_enable)(unsigned int) = nullptr;
    void (*gl_disable)(unsigned int) = nullptr;
    unsigned char (*gl_is_enabled)(unsigned int) = nullptr;
    void (*gl_get_integerv)(unsigned int, int*) = nullptr;
    void (*gl_get_floatv)(unsigned int, float*) = nullptr;
    void (*gl_viewport)(int, int, int, int) = nullptr;
    unsigned int (*gl_get_error)() = nullptr;

    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glClearColor", gl_clear_color));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glClear", gl_clear));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glReadPixels", gl_read_pixels));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glEnable", gl_enable));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glDisable", gl_disable));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glIsEnabled", gl_is_enabled));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glGetIntegerv", gl_get_integerv));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glGetFloatv", gl_get_floatv));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glViewport", gl_viewport));
    CHECK(load_egl_proc(g_egl_get_proc, g_gl_lib, "glGetError", gl_get_error));

    gl_viewport(0, 0, kW, kH);
    gl_enable(kGlDepthTest);
    gl_disable(kGlBlend);
    gl_enable(kGlScissorTest);
    gl_clear_color(0.0f, 0.0f, 0.0f, 1.0f);
    gl_disable(kGlScissorTest);
    gl_clear(kGlColorBufferBit);
    gl_enable(kGlScissorTest);

    GlStateSnap before;
    gl_get_integerv(kGlViewport, before.vp);
    gl_get_floatv(kGlProjectionMatrix, before.proj);
    gl_get_floatv(kGlModelviewMatrix, before.mv);
    before.depth = gl_is_enabled(kGlDepthTest);
    before.blend = gl_is_enabled(kGlBlend);
    before.scissor = gl_is_enabled(kGlScissorTest);

    psynet_ui::Gl21BackendConfig bcfg;
    bcfg.proc_loader = &mesa_gl_loader;
    psynet_ui::Gl21Backend backend(bcfg);

    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    psynet_ui::DrawList list;
    list.screen_w = kW;
    list.screen_h = kH;
    list.ui_scale = 1.0f;
    list.layout_w = static_cast<float>(kW);
    list.layout_h = static_cast<float>(kH);
    list.fill_rect({20, 20, 120, 60}, psynet_ui::ColorToken::AccentLime, 1.0f, "card");
    list.text_run({30, 35, 100, 20}, "GL21", 16.0f, true, false, psynet_ui::ColorToken::SurfaceCard, 1.0f, "txt");

    const auto stats = backend.render(list, theme, atlas, kW, kH, 1.0f);
    CHECK(stats.rendered);
    CHECK(stats.gl_error == 0u);
    CHECK(gl_get_error() == 0u);

    GlStateSnap after;
    gl_get_integerv(kGlViewport, after.vp);
    gl_get_floatv(kGlProjectionMatrix, after.proj);
    gl_get_floatv(kGlModelviewMatrix, after.mv);
    after.depth = gl_is_enabled(kGlDepthTest);
    after.blend = gl_is_enabled(kGlBlend);
    after.scissor = gl_is_enabled(kGlScissorTest);
    CHECK(std::memcmp(&before, &after, sizeof(GlStateSnap)) == 0);

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kW) * static_cast<std::size_t>(kH) * 4u, 0u);
    gl_read_pixels(0, 0, kW, kH, kGlRgba, kGlUnsignedByte, pixels.data());

    const psynet_ui::Color lime = theme.color(psynet_ui::ColorToken::AccentLime);
    // Check a pixel inside the filled AccentLime rect (x=100, y=50 top-down => y=129 bottom-up).
    const std::size_t idx = (static_cast<std::size_t>(kH - 1 - 50) * static_cast<std::size_t>(kW) + 100u) * 4u;
    CHECK(pixels[idx + 0u] == lime.r);
    CHECK(pixels[idx + 1u] == lime.g);
    CHECK(pixels[idx + 2u] == lime.b);

    // Render an uppercase 'L' onto black background to verify glyph orientation (bearing_y + UV v0/v1).
    gl_disable(kGlScissorTest);
    gl_clear(kGlColorBufferBit);
    psynet_ui::DrawList text_list;
    text_list.screen_w = kW;
    text_list.screen_h = kH;
    text_list.ui_scale = 1.0f;
    text_list.layout_w = static_cast<float>(kW);
    text_list.layout_h = static_cast<float>(kH);
    text_list.text_run({20, 20, 100, 60}, "L", 40.0f, true, false, psynet_ui::ColorToken::TextPrimary, 1.0f, "glyph_L");
    const auto ts = backend.render(text_list, theme, atlas, kW, kH, 1.0f);
    CHECK(ts.rendered);
    CHECK(ts.gl_error == 0u);
    gl_read_pixels(0, 0, kW, kH, kGlRgba, kGlUnsignedByte, pixels.data());
    int min_y = kH, max_y = -1;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < 120; ++x) {
            const std::size_t pi = (static_cast<std::size_t>(kH - 1 - y) * static_cast<std::size_t>(kW) +
                                    static_cast<std::size_t>(x)) * 4u;
            if (pixels[pi] > 128u) {
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }
    CHECK(min_y >= 20 && max_y > min_y);
    const int mid_y = (min_y + max_y) / 2;
    int top_lit = 0, bot_lit = 0;
    for (int y = min_y; y <= max_y; ++y) {
        for (int x = 0; x < 120; ++x) {
            const std::size_t pi = (static_cast<std::size_t>(kH - 1 - y) * static_cast<std::size_t>(kW) +
                                    static_cast<std::size_t>(x)) * 4u;
            if (pixels[pi] > 128u) {
                if (y <= mid_y) ++top_lit;
                else ++bot_lit;
            }
        }
    }
    std::printf("test_gl21_mesa: glyph 'L' y=[%d..%d] top_lit=%d bot_lit=%d\n", min_y, max_y, top_lit, bot_lit);
    CHECK(bot_lit > top_lit);

    backend.release_resources();
    egl_make_current(dpy, nullptr, nullptr, nullptr);
    egl_destroy_context(dpy, ctx);
    egl_destroy_surface(dpy, surf);
    egl_terminate(dpy);

    if (g_failures > 0) {
        std::fprintf(stderr, "test_gl21_mesa: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_gl21_mesa: ok\n");
    return 0;
}
