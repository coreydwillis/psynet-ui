#include "psynet_ui/gl21_backend.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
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

using GlEnum = unsigned int;
using GlBool = unsigned char;
using GlInt = int;
using GlUint = unsigned int;
using GlSizei = int;
using GlFloat = float;
using GlDouble = double;
using GlBitfield = unsigned int;

constexpr GlEnum kGlAlphaTest = 0x0BC0u;
constexpr GlEnum kGlDepthTest = 0x0B71u;
constexpr GlEnum kGlStencilTest = 0x0B90u;
constexpr GlEnum kGlCullFace = 0x0B44u;
constexpr GlEnum kGlLighting = 0x0B50u;
constexpr GlEnum kGlFog = 0x0B60u;
constexpr GlEnum kGlBlend = 0x0BE2u;
constexpr GlEnum kGlColorLogicOp = 0x0BF2u;
constexpr GlEnum kGlScissorTest = 0x0C11u;
constexpr GlEnum kGlTexture2D = 0x0DE1u;
constexpr GlEnum kGlVertexProgramArb = 0x8620u;
constexpr GlEnum kGlFragmentProgramArb = 0x8804u;
constexpr GlEnum kGlFramebufferSrgb = 0x8DB9u;
constexpr GlEnum kGlModelview = 0x1700u;
constexpr GlEnum kGlProjection = 0x1701u;
constexpr GlEnum kGlMatrixMode = 0x0BA0u;
constexpr GlEnum kGlModelviewMatrix = 0x0BA6u;
constexpr GlEnum kGlProjectionMatrix = 0x0BA7u;
constexpr GlEnum kGlExtensions = 0x1F03u;
constexpr GlEnum kGlViewport = 0x0BA2u;
constexpr GlEnum kGlScissorBox = 0x0C10u;
constexpr GlEnum kGlCurrentProgram = 0x8B8Du;
constexpr GlEnum kGlActiveTexture = 0x84E0u;
constexpr GlEnum kGlTexture0 = 0x84C0u;
constexpr GlEnum kGlTextureBinding2D = 0x8069u;
constexpr GlEnum kGlMaxTextureUnits = 0x84E2u;
constexpr GlEnum kGlArrayBuffer = 0x8892u;
constexpr GlEnum kGlElementArrayBuffer = 0x8893u;
constexpr GlEnum kGlArrayBufferBinding = 0x8894u;
constexpr GlEnum kGlElementArrayBufferBinding = 0x8895u;
constexpr GlEnum kGlFramebuffer = 0x8D40u;
constexpr GlEnum kGlFramebufferBinding = 0x8CA6u;
constexpr GlEnum kGlUnpackRowLength = 0x0CF2u;
constexpr GlEnum kGlUnpackSkipRows = 0x0CF3u;
constexpr GlEnum kGlUnpackSkipPixels = 0x0CF4u;
constexpr GlEnum kGlUnpackAlignment = 0x0CF5u;
constexpr GlEnum kGlVertexArray = 0x8074u;
constexpr GlEnum kGlColorArray = 0x8076u;
constexpr GlEnum kGlTextureCoordArray = 0x8078u;

struct MockGlState {
    GlUint current_program = 42u;
    GlEnum active_texture = kGlTexture0 + 2u;
    GlUint tex_2d[8] = {101u, 102u, 103u, 104u, 0u, 0u, 0u, 0u};
    GlUint fbo = 77u;
    GlUint array_buffer = 11u;
    GlUint element_buffer = 12u;
    GlInt viewport[4] = {5, 6, 800, 600};
    GlInt scissor_box[4] = {10, 20, 300, 200};
    GlInt unpack_alignment = 8;
    GlInt unpack_row_length = 64;
    GlInt unpack_skip_rows = 3;
    GlInt unpack_skip_pixels = 5;
    GlEnum matrix_mode = kGlProjection;
    GlFloat proj[16] = {2.f, 0.f, 0.f, 0.f, 0.f, 3.f, 0.f, 0.f, 0.f, 0.f, -1.f, 0.f, -1.f, -1.f, 0.f, 1.f};
    GlFloat mv[16] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 7.f, 8.f, 9.f, 1.f};
    std::unordered_map<GlEnum, bool> caps;
    std::vector<std::unordered_map<GlEnum, bool>> attrib_stack;
    std::vector<std::unordered_map<GlEnum, bool>> client_stack;
    std::unordered_map<GlEnum, bool> client_caps;

    GlUint next_tex_id = 500u;
    GlEnum injected_error = 0u;
    int draw_calls = 0;
    int tex_uploads = 0;
    int tex_deletes = 0;
    int proj_push_calls = 0;
    int last_atlas_w = 0;
    int last_atlas_h = 0;
    std::string omit_fn;

    bool is_eq(const MockGlState& o) const {
        return current_program == o.current_program &&
               active_texture == o.active_texture &&
               std::memcmp(tex_2d, o.tex_2d, sizeof(tex_2d)) == 0 &&
               fbo == o.fbo &&
               array_buffer == o.array_buffer &&
               element_buffer == o.element_buffer &&
               std::memcmp(viewport, o.viewport, sizeof(viewport)) == 0 &&
               std::memcmp(scissor_box, o.scissor_box, sizeof(scissor_box)) == 0 &&
               unpack_alignment == o.unpack_alignment &&
               unpack_row_length == o.unpack_row_length &&
               unpack_skip_rows == o.unpack_skip_rows &&
               unpack_skip_pixels == o.unpack_skip_pixels &&
               matrix_mode == o.matrix_mode &&
               std::memcmp(proj, o.proj, sizeof(proj)) == 0 &&
               std::memcmp(mv, o.mv, sizeof(mv)) == 0 &&
               caps == o.caps &&
               client_caps == o.client_caps &&
               attrib_stack.empty() &&
               client_stack.empty();
    }
};

MockGlState* g_mock = nullptr;

#ifdef _WIN32
#define MOCK_API __stdcall
#else
#define MOCK_API
#endif

GlEnum MOCK_API mock_get_error() {
    GlEnum e = g_mock->injected_error;
    g_mock->injected_error = 0u;
    return e;
}
const unsigned char* MOCK_API mock_get_string(GlEnum name) {
    if (name == kGlExtensions) {
        return reinterpret_cast<const unsigned char*>(
            "GL_EXT_framebuffer_sRGB GL_ARB_vertex_program GL_ARB_fragment_program GL_ARB_texture_rectangle");
    }
    return reinterpret_cast<const unsigned char*>("");
}
void MOCK_API mock_get_integerv(GlEnum pname, GlInt* params) {
    switch (pname) {
    case kGlCurrentProgram: params[0] = static_cast<GlInt>(g_mock->current_program); break;
    case kGlActiveTexture: params[0] = static_cast<GlInt>(g_mock->active_texture); break;
    case kGlMaxTextureUnits: params[0] = 4; break;
    case kGlTextureBinding2D: params[0] = static_cast<GlInt>(g_mock->tex_2d[g_mock->active_texture - kGlTexture0]); break;
    case kGlFramebufferBinding: params[0] = static_cast<GlInt>(g_mock->fbo); break;
    case kGlArrayBufferBinding: params[0] = static_cast<GlInt>(g_mock->array_buffer); break;
    case kGlElementArrayBufferBinding: params[0] = static_cast<GlInt>(g_mock->element_buffer); break;
    case kGlViewport: std::memcpy(params, g_mock->viewport, sizeof(g_mock->viewport)); break;
    case kGlScissorBox: std::memcpy(params, g_mock->scissor_box, sizeof(g_mock->scissor_box)); break;
    case kGlMatrixMode: params[0] = static_cast<GlInt>(g_mock->matrix_mode); break;
    case kGlUnpackAlignment: params[0] = g_mock->unpack_alignment; break;
    case kGlUnpackRowLength: params[0] = g_mock->unpack_row_length; break;
    case kGlUnpackSkipRows: params[0] = g_mock->unpack_skip_rows; break;
    case kGlUnpackSkipPixels: params[0] = g_mock->unpack_skip_pixels; break;
    default: params[0] = 0; break;
    }
}
void MOCK_API mock_get_floatv(GlEnum pname, GlFloat* params) {
    if (pname == kGlProjectionMatrix) std::memcpy(params, g_mock->proj, sizeof(g_mock->proj));
    else if (pname == kGlModelviewMatrix) std::memcpy(params, g_mock->mv, sizeof(g_mock->mv));
}
GlBool MOCK_API mock_is_enabled(GlEnum cap) {
    auto it = g_mock->caps.find(cap);
    return (it != g_mock->caps.end() && it->second) ? 1u : 0u;
}
void MOCK_API mock_enable(GlEnum cap) { g_mock->caps[cap] = true; }
void MOCK_API mock_disable(GlEnum cap) { g_mock->caps[cap] = false; }
void MOCK_API mock_push_attrib(GlBitfield) { g_mock->attrib_stack.push_back(g_mock->caps); }
void MOCK_API mock_pop_attrib() {
    if (!g_mock->attrib_stack.empty()) {
        g_mock->caps = g_mock->attrib_stack.back();
        g_mock->attrib_stack.pop_back();
    }
}
void MOCK_API mock_push_client_attrib(GlBitfield) { g_mock->client_stack.push_back(g_mock->client_caps); }
void MOCK_API mock_pop_client_attrib() {
    if (!g_mock->client_stack.empty()) {
        g_mock->client_caps = g_mock->client_stack.back();
        g_mock->client_stack.pop_back();
    }
}
void MOCK_API mock_matrix_mode(GlEnum mode) { g_mock->matrix_mode = mode; }
void MOCK_API mock_load_identity() {
    static const GlFloat kId[16] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f};
    if (g_mock->matrix_mode == kGlProjection) std::memcpy(g_mock->proj, kId, sizeof(kId));
    else std::memcpy(g_mock->mv, kId, sizeof(kId));
}
void MOCK_API mock_load_matrixf(const GlFloat* m) {
    if (g_mock->matrix_mode == kGlProjection) std::memcpy(g_mock->proj, m, sizeof(g_mock->proj));
    else std::memcpy(g_mock->mv, m, sizeof(g_mock->mv));
}
void MOCK_API mock_ortho(GlDouble l, GlDouble r, GlDouble b, GlDouble t, GlDouble, GlDouble) {
    mock_load_identity();
    if (g_mock->matrix_mode == kGlProjection && r != l && t != b) {
        g_mock->proj[0] = static_cast<GlFloat>(2.0 / (r - l));
        g_mock->proj[5] = static_cast<GlFloat>(2.0 / (t - b));
    }
}
void MOCK_API mock_push_matrix() {
    if (g_mock->matrix_mode == kGlProjection) ++g_mock->proj_push_calls;
}
void MOCK_API mock_viewport(GlInt x, GlInt y, GlSizei w, GlSizei h) {
    g_mock->viewport[0] = x; g_mock->viewport[1] = y; g_mock->viewport[2] = w; g_mock->viewport[3] = h;
}
void MOCK_API mock_scissor(GlInt x, GlInt y, GlSizei w, GlSizei h) {
    g_mock->scissor_box[0] = x; g_mock->scissor_box[1] = y; g_mock->scissor_box[2] = w; g_mock->scissor_box[3] = h;
}
void MOCK_API mock_blend_func(GlEnum, GlEnum) {}
void MOCK_API mock_blend_equation(GlEnum) {}
void MOCK_API mock_color_mask(GlBool, GlBool, GlBool, GlBool) {}
void MOCK_API mock_polygon_mode(GlEnum, GlEnum) {}
void MOCK_API mock_tex_envi(GlEnum, GlEnum, GlInt) {}
void MOCK_API mock_gen_textures(GlSizei n, GlUint* textures) {
    for (GlSizei i = 0; i < n; ++i) textures[i] = g_mock->next_tex_id++;
}
void MOCK_API mock_delete_textures(GlSizei n, const GlUint*) { g_mock->tex_deletes += n; }
void MOCK_API mock_bind_texture(GlEnum, GlUint tex) {
    g_mock->tex_2d[g_mock->active_texture - kGlTexture0] = tex;
}
void MOCK_API mock_tex_parameteri(GlEnum, GlEnum, GlInt) {}
void MOCK_API mock_tex_image_2d(GlEnum, GlInt, GlInt, GlSizei w, GlSizei h, GlInt, GlEnum, GlEnum, const void*) {
    ++g_mock->tex_uploads;
    if (w > 1 || h > 1) {
        g_mock->last_atlas_w = w;
        g_mock->last_atlas_h = h;
    }
}
void MOCK_API mock_pixel_storei(GlEnum pname, GlInt param) {
    if (pname == kGlUnpackAlignment) g_mock->unpack_alignment = param;
    else if (pname == kGlUnpackRowLength) g_mock->unpack_row_length = param;
    else if (pname == kGlUnpackSkipRows) g_mock->unpack_skip_rows = param;
    else if (pname == kGlUnpackSkipPixels) g_mock->unpack_skip_pixels = param;
}
void MOCK_API mock_enable_client_state(GlEnum a) { g_mock->client_caps[a] = true; }
void MOCK_API mock_disable_client_state(GlEnum a) { g_mock->client_caps[a] = false; }
void MOCK_API mock_vertex_pointer(GlInt, GlEnum, GlSizei, const void*) {}
void MOCK_API mock_tex_coord_pointer(GlInt, GlEnum, GlSizei, const void*) {}
void MOCK_API mock_color_pointer(GlInt, GlEnum, GlSizei, const void*) {}
void MOCK_API mock_draw_elements(GlEnum, GlSizei, GlEnum, const void*) { ++g_mock->draw_calls; }
void MOCK_API mock_use_program(GlUint p) { g_mock->current_program = p; }
void MOCK_API mock_active_texture(GlEnum t) { g_mock->active_texture = t; }
void MOCK_API mock_bind_buffer(GlEnum target, GlUint b) {
    if (target == kGlArrayBuffer) g_mock->array_buffer = b;
    else if (target == kGlElementArrayBuffer) g_mock->element_buffer = b;
}
void MOCK_API mock_bind_framebuffer(GlEnum target, GlUint fb) {
    if (target == kGlFramebuffer) g_mock->fbo = fb;
}

template <typename Fn>
void* fn_to_void(Fn fn) {
    void* p = nullptr;
    std::memcpy(&p, &fn, sizeof(p));
    return p;
}

void* mock_loader(const char* name, void*) {
    if (g_mock && !g_mock->omit_fn.empty() && g_mock->omit_fn == name) return nullptr;
    if (std::strcmp(name, "glGetError") == 0) return fn_to_void(&mock_get_error);
    if (std::strcmp(name, "glGetString") == 0) return fn_to_void(&mock_get_string);
    if (std::strcmp(name, "glGetIntegerv") == 0) return fn_to_void(&mock_get_integerv);
    if (std::strcmp(name, "glGetFloatv") == 0) return fn_to_void(&mock_get_floatv);
    if (std::strcmp(name, "glIsEnabled") == 0) return fn_to_void(&mock_is_enabled);
    if (std::strcmp(name, "glEnable") == 0) return fn_to_void(&mock_enable);
    if (std::strcmp(name, "glDisable") == 0) return fn_to_void(&mock_disable);
    if (std::strcmp(name, "glPushAttrib") == 0) return fn_to_void(&mock_push_attrib);
    if (std::strcmp(name, "glPopAttrib") == 0) return fn_to_void(&mock_pop_attrib);
    if (std::strcmp(name, "glPushClientAttrib") == 0) return fn_to_void(&mock_push_client_attrib);
    if (std::strcmp(name, "glPopClientAttrib") == 0) return fn_to_void(&mock_pop_client_attrib);
    if (std::strcmp(name, "glMatrixMode") == 0) return fn_to_void(&mock_matrix_mode);
    if (std::strcmp(name, "glLoadIdentity") == 0) return fn_to_void(&mock_load_identity);
    if (std::strcmp(name, "glLoadMatrixf") == 0) return fn_to_void(&mock_load_matrixf);
    if (std::strcmp(name, "glOrtho") == 0) return fn_to_void(&mock_ortho);
    if (std::strcmp(name, "glPushMatrix") == 0) return fn_to_void(&mock_push_matrix);
    if (std::strcmp(name, "glViewport") == 0) return fn_to_void(&mock_viewport);
    if (std::strcmp(name, "glScissor") == 0) return fn_to_void(&mock_scissor);
    if (std::strcmp(name, "glBlendFunc") == 0) return fn_to_void(&mock_blend_func);
    if (std::strcmp(name, "glBlendEquation") == 0) return fn_to_void(&mock_blend_equation);
    if (std::strcmp(name, "glColorMask") == 0) return fn_to_void(&mock_color_mask);
    if (std::strcmp(name, "glPolygonMode") == 0) return fn_to_void(&mock_polygon_mode);
    if (std::strcmp(name, "glTexEnvi") == 0) return fn_to_void(&mock_tex_envi);
    if (std::strcmp(name, "glGenTextures") == 0) return fn_to_void(&mock_gen_textures);
    if (std::strcmp(name, "glDeleteTextures") == 0) return fn_to_void(&mock_delete_textures);
    if (std::strcmp(name, "glBindTexture") == 0) return fn_to_void(&mock_bind_texture);
    if (std::strcmp(name, "glTexParameteri") == 0) return fn_to_void(&mock_tex_parameteri);
    if (std::strcmp(name, "glTexImage2D") == 0) return fn_to_void(&mock_tex_image_2d);
    if (std::strcmp(name, "glPixelStorei") == 0) return fn_to_void(&mock_pixel_storei);
    if (std::strcmp(name, "glEnableClientState") == 0) return fn_to_void(&mock_enable_client_state);
    if (std::strcmp(name, "glDisableClientState") == 0) return fn_to_void(&mock_disable_client_state);
    if (std::strcmp(name, "glVertexPointer") == 0) return fn_to_void(&mock_vertex_pointer);
    if (std::strcmp(name, "glTexCoordPointer") == 0) return fn_to_void(&mock_tex_coord_pointer);
    if (std::strcmp(name, "glColorPointer") == 0) return fn_to_void(&mock_color_pointer);
    if (std::strcmp(name, "glDrawElements") == 0) return fn_to_void(&mock_draw_elements);
    if (std::strcmp(name, "glUseProgram") == 0) return fn_to_void(&mock_use_program);
    if (std::strcmp(name, "glActiveTexture") == 0) return fn_to_void(&mock_active_texture);
    if (std::strcmp(name, "glBindBuffer") == 0) return fn_to_void(&mock_bind_buffer);
    if (std::strcmp(name, "glBindFramebuffer") == 0) return fn_to_void(&mock_bind_framebuffer);
    return nullptr;
}

std::vector<std::string> g_logs;
void mock_log(const char* msg, void*) {
    g_logs.emplace_back(msg);
}

psynet_ui::DrawList make_sample_list() {
    psynet_ui::DrawList list;
    list.screen_w = 1280;
    list.screen_h = 720;
    list.ui_scale = 1.0f;
    list.layout_w = 1280.0f;
    list.layout_h = 720.0f;
    list.fill_rect({10, 10, 200, 80}, psynet_ui::ColorToken::SurfaceCard, 1.0f, "card");
    list.outline_rect({10, 10, 200, 80}, 2.0f, psynet_ui::ColorToken::BorderDefault, 1.0f, "border");
    list.push_clip({20, 20, 180, 60}, "clip");
    list.fill_circle(60, 50, 12, 16, psynet_ui::ColorToken::AccentCyan, 1.0f, "dot");
    list.outline_circle(60, 50, 14, 1.5f, 16, psynet_ui::ColorToken::AccentLime, 1.0f, "ring");
    list.line(80, 40, 180, 40, 2.0f, psynet_ui::ColorToken::AccentGold, 1.0f, "line");
    list.triangle(90, 60, 110, 60, 100, 45, psynet_ui::ColorToken::AccentRed, 1.0f, "tri");
    list.text_run({24, 24, 160, 20}, "PsyNet GL21", 14.0f, true, true, psynet_ui::ColorToken::TextPrimary, 1.0f, "lbl");
    list.pop_clip();
    return list;
}

void test_geometry_and_srgb() {
    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    const psynet_ui::DrawList list = make_sample_list();

    std::vector<psynet_ui::Gl21Vertex> verts;
    std::vector<std::uint32_t> indices;
    std::vector<psynet_ui::Gl21Batch> batches;
    psynet_ui::build_gl21_geometry(list, theme, atlas, 1.0f, false, verts, indices, batches);

    CHECK(!verts.empty());
    CHECK(!indices.empty());
    CHECK(indices.size() % 3u == 0u);
    CHECK(batches.size() >= 3u); // unclipped solid, clipped solid, clipped textured

    // sRGB linearization sanity checks.
    CHECK(psynet_ui::gl21_srgb_channel_to_linear(0u) == 0u);
    CHECK(psynet_ui::gl21_srgb_channel_to_linear(255u) == 255u);
    const std::uint8_t mid = psynet_ui::gl21_srgb_channel_to_linear(128u);
    CHECK(mid >= 50u && mid <= 60u);

    // HiDPI clipping scales to physical viewport pixels.
    std::vector<psynet_ui::Gl21Vertex> verts_hd;
    std::vector<std::uint32_t> indices_hd;
    std::vector<psynet_ui::Gl21Batch> batches_hd;
    psynet_ui::build_gl21_geometry(list, theme, atlas, 2.0f, true, verts_hd, indices_hd, batches_hd);
    bool found_clip = false;
    for (const auto& b : batches_hd) {
        if (b.has_clip) {
            found_clip = true;
            CHECK(b.clip_x == 40);
            CHECK(b.clip_w == 360);
        }
    }
    CHECK(found_clip);
}

void test_missing_function_logs_once() {
    MockGlState state;
    state.omit_fn = "glVertexPointer";
    g_mock = &state;
    g_logs.clear();

    psynet_ui::Gl21BackendConfig cfg;
    cfg.proc_loader = &mock_loader;
    cfg.use_system_fallback = false;
    cfg.log_callback = &mock_log;
    psynet_ui::Gl21Backend backend(cfg);

    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    const psynet_ui::DrawList list = make_sample_list();

    CHECK(!backend.initialize());
    CHECK(!backend.is_ready());
    CHECK(backend.missing_function() == "glVertexPointer");
    CHECK(g_logs.size() == 1u);

    // Second render must stay silent and not touch GL.
    const auto stats = backend.render(list, theme, atlas, 1280, 720, 1.0f);
    CHECK(!stats.rendered);
    CHECK(g_logs.size() == 1u);
    CHECK(state.draw_calls == 0);
}

void test_state_save_restore_and_lifecycle() {
    MockGlState state;
    state.caps[kGlDepthTest] = true;
    state.caps[kGlCullFace] = true;
    state.caps[kGlScissorTest] = true;
    state.caps[kGlLighting] = true;
    state.caps[kGlFog] = true;
    state.caps[kGlStencilTest] = true;
    state.caps[kGlAlphaTest] = true;
    state.caps[kGlColorLogicOp] = true;
    state.caps[kGlBlend] = false;
    state.caps[kGlVertexProgramArb] = true;
    state.caps[kGlFragmentProgramArb] = true;
    state.caps[kGlFramebufferSrgb] = true;
    state.caps[kGlTexture2D] = true;
    state.client_caps[kGlVertexArray] = true;
    state.client_caps[kGlColorArray] = false;
    state.client_caps[kGlTextureCoordArray] = true;
    const MockGlState baseline = state;
    g_mock = &state;
    g_logs.clear();

    psynet_ui::Gl21BackendConfig cfg;
    cfg.proc_loader = &mock_loader;
    cfg.use_system_fallback = false;
    cfg.log_callback = &mock_log;
    psynet_ui::Gl21Backend backend(cfg);

    const psynet_ui::Theme theme = psynet_ui::default_theme();
    psynet_ui::FontAtlas atlas;
    const psynet_ui::DrawList list = make_sample_list();

    // Frame 1: initial upload + draw.
    const auto s1 = backend.render(list, theme, atlas, 1280, 720, 1.0f);
    CHECK(s1.rendered);
    CHECK(s1.atlas_uploaded);
    CHECK(s1.gl_error == 0u);
    CHECK(state.proj_push_calls == 0);
    CHECK(state.is_eq(baseline));
    CHECK(state.tex_uploads == 2); // white 1x1 + glyph atlas

    // Frame 2: same DPR with unchanged atlas should not re-upload atlas.
    const auto s2 = backend.render(list, theme, atlas, 1920, 1080, 1.0f);
    CHECK(s2.rendered);
    CHECK(!s2.atlas_uploaded);
    CHECK(state.is_eq(baseline));
    CHECK(state.tex_uploads == 2);

    // Frame 3: DPR change rasterizes larger glyphs and re-uploads the atlas once.
    const auto s2_hd = backend.render(list, theme, atlas, 1920, 1080, 1.5f);
    CHECK(s2_hd.rendered);
    CHECK(s2_hd.atlas_uploaded);
    CHECK(state.is_eq(baseline));
    CHECK(state.tex_uploads == 3);

    // Context loss: must NOT call glDeleteTextures, and next frame rebuilds both textures.
    const int prev_deletes = state.tex_deletes;
    backend.on_context_lost();
    CHECK(state.tex_deletes == prev_deletes);
    const auto s3 = backend.render(list, theme, atlas, 1280, 720, 1.0f);
    CHECK(s3.rendered);
    CHECK(s3.atlas_uploaded);
    CHECK(state.tex_uploads == 5);
    CHECK(state.is_eq(baseline));

    // Injected GL error must be logged and reported.
    state.injected_error = 0x0502u; // GL_INVALID_OPERATION
    const auto s4 = backend.render(list, theme, atlas, 1280, 720, 1.0f);
    CHECK(s4.rendered);
    CHECK(s4.gl_error == 0x0502u);
    CHECK(!g_logs.empty());
    CHECK(state.is_eq(baseline));

    // Graceful release while context is active deletes both textures.
    backend.release_resources();
    CHECK(state.tex_deletes == prev_deletes + 2);
}

} // namespace

int main() {
    test_geometry_and_srgb();
    test_missing_function_logs_once();
    test_state_save_restore_and_lifecycle();
    if (g_failures > 0) {
        std::fprintf(stderr, "test_gl21_backend: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_gl21_backend: ok\n");
    return 0;
}
