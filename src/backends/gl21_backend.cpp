#include "psynet_ui/gl21_backend.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define PSYNET_GL_API __stdcall
#else
#include <dlfcn.h>
#define PSYNET_GL_API
#endif

namespace psynet_ui {

namespace {

using GlEnum = unsigned int;
using GlBool = unsigned char;
using GlInt = int;
using GlUint = unsigned int;
using GlSizei = int;
using GlFloat = float;
using GlDouble = double;
using GlBitfield = unsigned int;

constexpr GlEnum kGlNoError = 0u;
constexpr GlEnum kGlTriangles = 0x0004u;
constexpr GlEnum kGlUnsignedByte = 0x1401u;
constexpr GlEnum kGlUnsignedInt = 0x1405u;
constexpr GlEnum kGlFloat = 0x1406u;

constexpr GlEnum kGlAlphaTest = 0x0BC0u;
constexpr GlEnum kGlDepthTest = 0x0B71u;
constexpr GlEnum kGlStencilTest = 0x0B90u;
constexpr GlEnum kGlCullFace = 0x0B44u;
constexpr GlEnum kGlLighting = 0x0B50u;
constexpr GlEnum kGlFog = 0x0B60u;
constexpr GlEnum kGlBlend = 0x0BE2u;
constexpr GlEnum kGlColorLogicOp = 0x0BF2u;
constexpr GlEnum kGlScissorTest = 0x0C11u;
constexpr GlEnum kGlTexture1D = 0x0DE0u;
constexpr GlEnum kGlTexture2D = 0x0DE1u;
constexpr GlEnum kGlTexture3D = 0x806Fu;
constexpr GlEnum kGlTextureCubeMap = 0x8513u;
constexpr GlEnum kGlTextureRectArb = 0x84F5u;
constexpr GlEnum kGlVertexProgramArb = 0x8620u;
constexpr GlEnum kGlFragmentProgramArb = 0x8804u;
constexpr GlEnum kGlFramebufferSrgb = 0x8DB9u;

constexpr GlEnum kGlVertexArray = 0x8074u;
constexpr GlEnum kGlColorArray = 0x8076u;
constexpr GlEnum kGlTextureCoordArray = 0x8078u;

constexpr GlEnum kGlSrcAlpha = 0x0302u;
constexpr GlEnum kGlOneMinusSrcAlpha = 0x0303u;
constexpr GlEnum kGlFuncAdd = 0x8006u;

constexpr GlEnum kGlFrontAndBack = 0x0408u;
constexpr GlEnum kGlFill = 0x1B02u;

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

constexpr GlEnum kGlTextureMagFilter = 0x2800u;
constexpr GlEnum kGlTextureMinFilter = 0x2801u;
constexpr GlEnum kGlTextureWrapS = 0x2802u;
constexpr GlEnum kGlTextureWrapT = 0x2803u;
constexpr GlEnum kGlLinear = 0x2601u;
constexpr GlEnum kGlClampToEdge = 0x812Fu;
constexpr GlEnum kGlRgba = 0x1908u;
constexpr GlEnum kGlRgba8 = 0x8058u;
constexpr GlEnum kGlTextureEnv = 0x2300u;
constexpr GlEnum kGlTextureEnvMode = 0x2200u;
constexpr GlEnum kGlModulate = 0x2100u;

constexpr GlBitfield kGlAllAttribBits = 0xFFFFFFFFu;
constexpr GlBitfield kGlClientAllAttribBits = 0xFFFFFFFFu;

constexpr float kPi = 3.14159265358979323846f;

struct GlProcs {
    GlEnum(PSYNET_GL_API* get_error)() = nullptr;
    const unsigned char*(PSYNET_GL_API* get_string)(GlEnum name) = nullptr;
    void(PSYNET_GL_API* get_integerv)(GlEnum pname, GlInt* params) = nullptr;
    void(PSYNET_GL_API* get_floatv)(GlEnum pname, GlFloat* params) = nullptr;
    GlBool(PSYNET_GL_API* is_enabled)(GlEnum cap) = nullptr;
    void(PSYNET_GL_API* enable)(GlEnum cap) = nullptr;
    void(PSYNET_GL_API* disable)(GlEnum cap) = nullptr;
    void(PSYNET_GL_API* push_attrib)(GlBitfield mask) = nullptr;
    void(PSYNET_GL_API* pop_attrib)() = nullptr;
    void(PSYNET_GL_API* push_client_attrib)(GlBitfield mask) = nullptr;
    void(PSYNET_GL_API* pop_client_attrib)() = nullptr;
    void(PSYNET_GL_API* matrix_mode)(GlEnum mode) = nullptr;
    void(PSYNET_GL_API* load_identity)() = nullptr;
    void(PSYNET_GL_API* load_matrixf)(const GlFloat* m) = nullptr;
    void(PSYNET_GL_API* ortho)(GlDouble l, GlDouble r, GlDouble b, GlDouble t, GlDouble n, GlDouble f) = nullptr;
    void(PSYNET_GL_API* viewport)(GlInt x, GlInt y, GlSizei w, GlSizei h) = nullptr;
    void(PSYNET_GL_API* scissor)(GlInt x, GlInt y, GlSizei w, GlSizei h) = nullptr;
    void(PSYNET_GL_API* blend_func)(GlEnum sfactor, GlEnum dfactor) = nullptr;
    void(PSYNET_GL_API* blend_equation)(GlEnum mode) = nullptr;
    void(PSYNET_GL_API* color_mask)(GlBool r, GlBool g, GlBool b, GlBool a) = nullptr;
    void(PSYNET_GL_API* polygon_mode)(GlEnum face, GlEnum mode) = nullptr;
    void(PSYNET_GL_API* tex_envi)(GlEnum target, GlEnum pname, GlInt param) = nullptr;
    void(PSYNET_GL_API* gen_textures)(GlSizei n, GlUint* textures) = nullptr;
    void(PSYNET_GL_API* delete_textures)(GlSizei n, const GlUint* textures) = nullptr;
    void(PSYNET_GL_API* bind_texture)(GlEnum target, GlUint texture) = nullptr;
    void(PSYNET_GL_API* tex_parameteri)(GlEnum target, GlEnum pname, GlInt param) = nullptr;
    void(PSYNET_GL_API* tex_image_2d)(GlEnum target, GlInt level, GlInt internal_format, GlSizei w, GlSizei h,
                                      GlInt border, GlEnum format, GlEnum type, const void* pixels) = nullptr;
    void(PSYNET_GL_API* pixel_storei)(GlEnum pname, GlInt param) = nullptr;
    void(PSYNET_GL_API* enable_client_state)(GlEnum array) = nullptr;
    void(PSYNET_GL_API* disable_client_state)(GlEnum array) = nullptr;
    void(PSYNET_GL_API* vertex_pointer)(GlInt size, GlEnum type, GlSizei stride, const void* ptr) = nullptr;
    void(PSYNET_GL_API* tex_coord_pointer)(GlInt size, GlEnum type, GlSizei stride, const void* ptr) = nullptr;
    void(PSYNET_GL_API* color_pointer)(GlInt size, GlEnum type, GlSizei stride, const void* ptr) = nullptr;
    void(PSYNET_GL_API* draw_elements)(GlEnum mode, GlSizei count, GlEnum type, const void* indices) = nullptr;

    // Optional extension / GL 1.3+ / GL 2.0+ entry points.
    void(PSYNET_GL_API* use_program)(GlUint program) = nullptr;
    void(PSYNET_GL_API* active_texture)(GlEnum texture) = nullptr;
    void(PSYNET_GL_API* bind_buffer)(GlEnum target, GlUint buffer) = nullptr;
    void(PSYNET_GL_API* bind_framebuffer)(GlEnum target, GlUint framebuffer) = nullptr;
};

struct SystemGlLib {
#ifdef _WIN32
    HMODULE opengl32 = nullptr;
    using WglGetProc = PROC(WINAPI*)(LPCSTR);
    WglGetProc wgl_get_proc = nullptr;
#else
    void* lib = nullptr;
#endif

    void* load(const char* name) {
#ifdef _WIN32
        if (!opengl32) {
            opengl32 = ::GetModuleHandleA("opengl32.dll");
            if (!opengl32) opengl32 = ::LoadLibraryA("opengl32.dll");
            if (opengl32) {
                wgl_get_proc =
                    reinterpret_cast<WglGetProc>(reinterpret_cast<void*>(::GetProcAddress(opengl32, "wglGetProcAddress")));
            }
        }
        if (wgl_get_proc) {
            PROC p = wgl_get_proc(name);
            const auto v = reinterpret_cast<std::uintptr_t>(p);
            if (v != 0 && v != 1 && v != 2 && v != 3 && v != static_cast<std::uintptr_t>(-1)) {
                return reinterpret_cast<void*>(p);
            }
        }
        if (opengl32) {
            return reinterpret_cast<void*>(::GetProcAddress(opengl32, name));
        }
        return nullptr;
#else
        void* sym = ::dlsym(RTLD_DEFAULT, name);
        if (sym) return sym;
        if (!lib) {
#ifdef __APPLE__
            lib = ::dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY | RTLD_LOCAL);
#else
            lib = ::dlopen("libGL.so.1", RTLD_LAZY | RTLD_LOCAL);
            if (!lib) lib = ::dlopen("libGL.so", RTLD_LAZY | RTLD_LOCAL);
#endif
        }
        return lib ? ::dlsym(lib, name) : nullptr;
#endif
    }
};

template <typename Fn>
void assign_proc(Fn& dst, void* ptr) noexcept {
    static_assert(sizeof(Fn) == sizeof(void*), "Function pointer size mismatch");
    std::memcpy(&dst, &ptr, sizeof(dst));
}

void log_message(const Gl21BackendConfig& cfg, const char* msg) {
    if (cfg.log_callback) {
        cfg.log_callback(msg, cfg.log_user_data);
    } else {
        std::fprintf(stderr, "[psynet_ui_gl21] %s\n", msg);
    }
}

Color maybe_linearize(Color c, bool linearize) noexcept {
    if (!linearize) return c;
    c.r = gl21_srgb_channel_to_linear(c.r);
    c.g = gl21_srgb_channel_to_linear(c.g);
    c.b = gl21_srgb_channel_to_linear(c.b);
    return c;
}

bool has_gl_extension(const char* ext_list, const char* target) noexcept {
    if (!ext_list || !target || target[0] == '\0') return false;
    const std::size_t tlen = std::strlen(target);
    const char* p = ext_list;
    while (*p != '\0') {
        while (*p == ' ') ++p;
        if (*p == '\0') break;
        const char* start = p;
        while (*p != '\0' && *p != ' ') ++p;
        const std::size_t len = static_cast<std::size_t>(p - start);
        if (len == tlen && std::memcmp(start, target, tlen) == 0) {
            return true;
        }
    }
    return false;
}

struct ClipRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

ClipRect intersect_clip(const ClipRect& a, const ClipRect& b) noexcept {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.x + a.w, b.x + b.w);
    const float y1 = std::min(a.y + a.h, b.y + b.h);
    return ClipRect{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

struct GeometryBuilder {
    std::vector<Gl21Vertex>& verts;
    std::vector<std::uint32_t>& indices;
    std::vector<Gl21Batch>& batches;
    std::vector<ClipRect> clip_stack;
    float layout_h = 720.0f;
    float scale_x = 1.0f;
    float scale_y = 1.0f;

    void ensure_batch(bool textured) {
        const bool has_clip = !clip_stack.empty();
        int cx = 0;
        int cy = 0;
        int cw = 0;
        int ch = 0;
        if (has_clip) {
            const ClipRect& cr = clip_stack.back();
            cx = static_cast<int>(std::floor(cr.x * scale_x));
            cw = static_cast<int>(std::ceil((cr.x + cr.w) * scale_x)) - cx;
            const float top_px = cr.y * scale_y;
            const float bot_px = (cr.y + cr.h) * scale_y;
            const int full_h = static_cast<int>(std::lround(layout_h * scale_y));
            cy = full_h - static_cast<int>(std::ceil(bot_px));
            ch = static_cast<int>(std::ceil(bot_px)) - static_cast<int>(std::floor(top_px));
            if (cw < 0) cw = 0;
            if (ch < 0) ch = 0;
        }
        if (!batches.empty()) {
            Gl21Batch& b = batches.back();
            if (b.textured == textured && b.has_clip == has_clip && b.clip_x == cx && b.clip_y == cy &&
                b.clip_w == cw && b.clip_h == ch) {
                return;
            }
        }
        Gl21Batch nb;
        nb.textured = textured;
        nb.has_clip = has_clip;
        nb.clip_x = cx;
        nb.clip_y = cy;
        nb.clip_w = cw;
        nb.clip_h = ch;
        nb.first_index = static_cast<std::uint32_t>(indices.size());
        nb.index_count = 0u;
        batches.push_back(nb);
    }

    void push_tri(float x0, float y0, float u0, float v0, float x1, float y1, float u1, float v1, float x2, float y2,
                  float u2, float v2, Color c, bool textured) {
        if (c.a == 0u) return;
        ensure_batch(textured);
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(Gl21Vertex{x0, y0, u0, v0, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x1, y1, u1, v1, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x2, y2, u2, v2, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        batches.back().index_count += 3u;
    }

    void push_quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, Color c,
                   bool textured) {
        if (c.a == 0u || x1 <= x0 || y1 <= y0) return;
        ensure_batch(textured);
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(Gl21Vertex{x0, y0, u0, v0, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x1, y0, u1, v0, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x1, y1, u1, v1, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x0, y1, u0, v1, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        indices.push_back(base);
        indices.push_back(base + 2u);
        indices.push_back(base + 3u);
        batches.back().index_count += 6u;
    }

    void push_line(float x0, float y0, float x1, float y1, float thickness, Color c) {
        if (c.a == 0u || thickness <= 0.0f) return;
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0001f) return;
        const float half = thickness * 0.5f;
        const float nx = (-dy / len) * half;
        const float ny = (dx / len) * half;
        ensure_batch(false);
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(Gl21Vertex{x0 + nx, y0 + ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x1 + nx, y1 + ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x1 - nx, y1 - ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(Gl21Vertex{x0 - nx, y0 - ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        indices.push_back(base);
        indices.push_back(base + 2u);
        indices.push_back(base + 3u);
        batches.back().index_count += 6u;
    }

    void push_fill_circle(float cx, float cy, float r, int segments, Color c) {
        if (c.a == 0u || r <= 0.0f) return;
        const int segs = std::max(8, std::min(segments, 128));
        ensure_batch(false);
        const auto center = static_cast<std::uint32_t>(verts.size());
        verts.push_back(Gl21Vertex{cx, cy, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        for (int i = 0; i <= segs; ++i) {
            const float ang = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
            verts.push_back(Gl21Vertex{cx + std::cos(ang) * r, cy + std::sin(ang) * r, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        }
        for (int i = 0; i < segs; ++i) {
            indices.push_back(center);
            indices.push_back(center + 1u + static_cast<std::uint32_t>(i));
            indices.push_back(center + 2u + static_cast<std::uint32_t>(i));
        }
        batches.back().index_count += static_cast<std::uint32_t>(segs * 3);
    }

    void push_outline_circle(float cx, float cy, float r, float thickness, int segments, Color c) {
        if (c.a == 0u || r <= 0.0f || thickness <= 0.0f) return;
        const int segs = std::max(8, std::min(segments, 128));
        const float r_in = std::max(0.0f, r - thickness * 0.5f);
        const float r_out = r + thickness * 0.5f;
        ensure_batch(false);
        const auto base = static_cast<std::uint32_t>(verts.size());
        for (int i = 0; i <= segs; ++i) {
            const float ang = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
            const float ca = std::cos(ang);
            const float sa = std::sin(ang);
            verts.push_back(Gl21Vertex{cx + ca * r_in, cy + sa * r_in, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
            verts.push_back(Gl21Vertex{cx + ca * r_out, cy + sa * r_out, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        }
        for (int i = 0; i < segs; ++i) {
            const auto i0 = base + static_cast<std::uint32_t>(i * 2);
            indices.push_back(i0);
            indices.push_back(i0 + 1u);
            indices.push_back(i0 + 3u);
            indices.push_back(i0);
            indices.push_back(i0 + 3u);
            indices.push_back(i0 + 2u);
        }
        batches.back().index_count += static_cast<std::uint32_t>(segs * 6);
    }
};

} // namespace

std::uint8_t gl21_srgb_channel_to_linear(std::uint8_t srgb) noexcept {
    const float c = static_cast<float>(srgb) / 255.0f;
    const float lin = (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
    const int v = static_cast<int>(std::lround(std::clamp(lin, 0.0f, 1.0f) * 255.0f));
    return static_cast<std::uint8_t>(std::clamp(v, 0, 255));
}

void build_gl21_geometry(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                         float device_pixel_ratio, bool linearize_colors,
                         std::vector<Gl21Vertex>& out_vertices,
                         std::vector<std::uint32_t>& out_indices,
                         std::vector<Gl21Batch>& out_batches) {
    const float dpr = std::max(0.5f, device_pixel_ratio);
    const float layout_to_px = std::max(0.5f, list.ui_scale * dpr);

    for (int pass = 0; pass < 2; ++pass) {
        out_vertices.clear();
        out_indices.clear();
        out_batches.clear();

        GeometryBuilder b{out_vertices, out_indices, out_batches, {}, list.layout_h,
                          list.ui_scale * dpr, list.ui_scale * dpr};
        const std::size_t evictions_start = atlas.eviction_count();
        bool shaped_any = false;
        bool evicted_mid_frame = false;

        for (const DrawCommand& cmd : list.commands) {
            const Color col = maybe_linearize(resolve_color(cmd.color, theme), linearize_colors);
            switch (cmd.kind) {
            case DrawCommandKind::FillRect:
                b.push_quad(cmd.rect.x, cmd.rect.y, cmd.rect.x + cmd.rect.w, cmd.rect.y + cmd.rect.h,
                            0.5f, 0.5f, 0.5f, 0.5f, col, false);
                break;
            case DrawCommandKind::OutlineRect: {
                const float t = std::max(0.5f, cmd.thickness);
                const float x0 = cmd.rect.x;
                const float y0 = cmd.rect.y;
                const float x1 = cmd.rect.x + cmd.rect.w;
                const float y1 = cmd.rect.y + cmd.rect.h;
                b.push_quad(x0, y0, x1, y0 + t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x0, y1 - t, x1, y1, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x0, y0 + t, x0 + t, y1 - t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x1 - t, y0 + t, x1, y1 - t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                break;
            }
            case DrawCommandKind::FillCircle:
                b.push_fill_circle(cmd.x0, cmd.y0, cmd.radius, cmd.segments, col);
                break;
            case DrawCommandKind::OutlineCircle:
                b.push_outline_circle(cmd.x0, cmd.y0, cmd.radius, cmd.thickness, cmd.segments, col);
                break;
            case DrawCommandKind::Line:
                b.push_line(cmd.x0, cmd.y0, cmd.x1, cmd.y1, cmd.thickness, col);
                break;
            case DrawCommandKind::Triangle:
                b.push_tri(cmd.x0, cmd.y0, 0.5f, 0.5f, cmd.x1, cmd.y1, 0.5f, 0.5f, cmd.x2, cmd.y2, 0.5f, 0.5f, col, false);
                break;
            case DrawCommandKind::TextRun: {
                if (cmd.text.empty() || col.a == 0u) break;
                const float px_size = std::clamp(cmd.font_size * layout_to_px, 6.0f, 128.0f);
                const ShapedRun run = atlas.shape_text(cmd.text, px_size, cmd.bold);
                if (shaped_any && atlas.eviction_count() != evictions_start && pass == 0) {
                    evicted_mid_frame = true;
                    break;
                }
                shaped_any = true;
                const float inv = 1.0f / layout_to_px;
                const float origin_x = cmd.rect.x;
                const float origin_y = cmd.rect.y + static_cast<float>(run.baseline_px) * inv;

                auto emit_run = [&](float dx, float dy, Color tc) {
                    for (const PositionedGlyph& pg : run.glyphs) {
                        const GlyphQuad& g = pg.glyph;
                        if (g.width <= 0 || g.height <= 0) continue;
                        const float gx0 = origin_x + (pg.x + static_cast<float>(g.bearing_x)) * inv + dx;
                        const float gy0 = origin_y + static_cast<float>(g.bearing_y) * inv + dy;
                        const float gx1 = gx0 + static_cast<float>(g.width) * inv;
                        const float gy1 = gy0 + static_cast<float>(g.height) * inv;
                        b.push_quad(gx0, gy0, gx1, gy1, g.u0, g.v0, g.u1, g.v1, tc, true);
                    }
                };

                if (cmd.shadow) {
                    Color sc = maybe_linearize(theme.color(ColorToken::SurfaceScrim), linearize_colors);
                    sc.a = static_cast<std::uint8_t>((static_cast<unsigned>(col.a) * 160u) / 255u);
                    emit_run(1.0f, 1.0f, sc);
                }
                emit_run(0.0f, 0.0f, col);
                break;
            }
            case DrawCommandKind::PushClip: {
                ClipRect cr{cmd.rect.x, cmd.rect.y, std::max(0.0f, cmd.rect.w), std::max(0.0f, cmd.rect.h)};
                if (!b.clip_stack.empty()) {
                    cr = intersect_clip(b.clip_stack.back(), cr);
                }
                b.clip_stack.push_back(cr);
                break;
            }
            case DrawCommandKind::PopClip:
                if (!b.clip_stack.empty()) {
                    b.clip_stack.pop_back();
                }
                break;
            }
            if (evicted_mid_frame) break;
        }
        if (!evicted_mid_frame) break;
    }
}

struct Gl21Backend::Impl {
    explicit Impl(const Gl21BackendConfig& cfg) : config(cfg) {}
    ~Impl() { release_resources(); }

    void* resolve(const char* name) {
        if (config.proc_loader) {
            void* p = config.proc_loader(name, config.proc_loader_user_data);
            if (p || !config.use_system_fallback) return p;
        }
        return config.use_system_fallback ? sys_lib.load(name) : nullptr;
    }

    bool initialize() {
        if (ready) return true;
        if (init_failed_logged) return false;

        auto req = [&](auto& dst, const char* name) -> bool {
            void* p = resolve(name);
            if (!p) {
                missing_fn = name;
                return false;
            }
            assign_proc(dst, p);
            return true;
        };
        auto opt = [&](auto& dst, const char* name) {
            void* p = resolve(name);
            if (p) assign_proc(dst, p);
        };

        const bool ok =
            req(gl.get_error, "glGetError") &&
            req(gl.get_string, "glGetString") &&
            req(gl.get_integerv, "glGetIntegerv") &&
            req(gl.get_floatv, "glGetFloatv") &&
            req(gl.is_enabled, "glIsEnabled") &&
            req(gl.enable, "glEnable") &&
            req(gl.disable, "glDisable") &&
            req(gl.push_attrib, "glPushAttrib") &&
            req(gl.pop_attrib, "glPopAttrib") &&
            req(gl.push_client_attrib, "glPushClientAttrib") &&
            req(gl.pop_client_attrib, "glPopClientAttrib") &&
            req(gl.matrix_mode, "glMatrixMode") &&
            req(gl.load_identity, "glLoadIdentity") &&
            req(gl.load_matrixf, "glLoadMatrixf") &&
            req(gl.ortho, "glOrtho") &&
            req(gl.viewport, "glViewport") &&
            req(gl.scissor, "glScissor") &&
            req(gl.blend_func, "glBlendFunc") &&
            req(gl.color_mask, "glColorMask") &&
            req(gl.polygon_mode, "glPolygonMode") &&
            req(gl.tex_envi, "glTexEnvi") &&
            req(gl.gen_textures, "glGenTextures") &&
            req(gl.delete_textures, "glDeleteTextures") &&
            req(gl.bind_texture, "glBindTexture") &&
            req(gl.tex_parameteri, "glTexParameteri") &&
            req(gl.tex_image_2d, "glTexImage2D") &&
            req(gl.pixel_storei, "glPixelStorei") &&
            req(gl.enable_client_state, "glEnableClientState") &&
            req(gl.disable_client_state, "glDisableClientState") &&
            req(gl.vertex_pointer, "glVertexPointer") &&
            req(gl.tex_coord_pointer, "glTexCoordPointer") &&
            req(gl.color_pointer, "glColorPointer") &&
            req(gl.draw_elements, "glDrawElements") &&
            req(gl.use_program, "glUseProgram");

        if (!ok) {
            init_failed_logged = true;
            std::string msg = "Missing required OpenGL function: " + missing_fn + "; overlay drawing disabled.";
            log_message(config, msg.c_str());
            return false;
        }

        opt(gl.blend_equation, "glBlendEquation");
        opt(gl.active_texture, "glActiveTexture");
        opt(gl.bind_buffer, "glBindBuffer");
        opt(gl.bind_framebuffer, "glBindFramebuffer");
        extensions_queried = false;
        ready = true;
        return true;
    }

    void on_context_lost() noexcept {
        white_tex = 0u;
        atlas_tex = 0u;
        atlas_generation = 0u;
        atlas_w = 0;
        atlas_h = 0;
        extensions_queried = false;
        has_ext_srgb = false;
        has_ext_arb_vp = false;
        has_ext_arb_fp = false;
        has_ext_tex_rect = false;
    }

    void release_resources() noexcept {
        if (ready && gl.delete_textures) {
            if (white_tex != 0u) {
                gl.delete_textures(1, &white_tex);
            }
            if (atlas_tex != 0u) {
                gl.delete_textures(1, &atlas_tex);
            }
        }
        on_context_lost();
    }

    bool ensure_textures(const FontAtlas& atlas) {
        bool uploaded = false;
        const bool need_white = (white_tex == 0u);
        const bool need_atlas = (atlas_tex == 0u || atlas_generation != atlas.atlas_generation() ||
                                 atlas_w != atlas.atlas_width() || atlas_h != atlas.atlas_height());
        if (!need_white && !need_atlas) {
            return false;
        }

        // Save pixel unpack state before uploading.
        GlInt prev_align = 4;
        GlInt prev_row_len = 0;
        GlInt prev_skip_rows = 0;
        GlInt prev_skip_pixels = 0;
        gl.get_integerv(kGlUnpackAlignment, &prev_align);
        gl.get_integerv(kGlUnpackRowLength, &prev_row_len);
        gl.get_integerv(kGlUnpackSkipRows, &prev_skip_rows);
        gl.get_integerv(kGlUnpackSkipPixels, &prev_skip_pixels);

        gl.pixel_storei(kGlUnpackAlignment, 1);
        gl.pixel_storei(kGlUnpackRowLength, 0);
        gl.pixel_storei(kGlUnpackSkipRows, 0);
        gl.pixel_storei(kGlUnpackSkipPixels, 0);

        if (need_white) {
            gl.gen_textures(1, &white_tex);
            gl.bind_texture(kGlTexture2D, white_tex);
            gl.tex_parameteri(kGlTexture2D, kGlTextureMinFilter, static_cast<GlInt>(kGlLinear));
            gl.tex_parameteri(kGlTexture2D, kGlTextureMagFilter, static_cast<GlInt>(kGlLinear));
            gl.tex_parameteri(kGlTexture2D, kGlTextureWrapS, static_cast<GlInt>(kGlClampToEdge));
            gl.tex_parameteri(kGlTexture2D, kGlTextureWrapT, static_cast<GlInt>(kGlClampToEdge));
            static const std::uint8_t kWhite[4] = {255u, 255u, 255u, 255u};
            gl.tex_image_2d(kGlTexture2D, 0, static_cast<GlInt>(kGlRgba8), 1, 1, 0, kGlRgba, kGlUnsignedByte, kWhite);
        }

        if (need_atlas) {
            const int w = std::max(1, atlas.atlas_width());
            const int h = std::max(1, atlas.atlas_height());
            const std::vector<std::uint8_t>& alpha = atlas.atlas_pixels();
            const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            rgba_scratch.resize(count * 4u);
            for (std::size_t i = 0u; i < count; ++i) {
                const std::uint8_t a = (i < alpha.size()) ? alpha[i] : 0u;
                rgba_scratch[i * 4u + 0u] = 255u;
                rgba_scratch[i * 4u + 1u] = 255u;
                rgba_scratch[i * 4u + 2u] = 255u;
                rgba_scratch[i * 4u + 3u] = a;
            }
            if (atlas_tex == 0u) {
                gl.gen_textures(1, &atlas_tex);
            }
            gl.bind_texture(kGlTexture2D, atlas_tex);
            gl.tex_parameteri(kGlTexture2D, kGlTextureMinFilter, static_cast<GlInt>(kGlLinear));
            gl.tex_parameteri(kGlTexture2D, kGlTextureMagFilter, static_cast<GlInt>(kGlLinear));
            gl.tex_parameteri(kGlTexture2D, kGlTextureWrapS, static_cast<GlInt>(kGlClampToEdge));
            gl.tex_parameteri(kGlTexture2D, kGlTextureWrapT, static_cast<GlInt>(kGlClampToEdge));
            gl.tex_image_2d(kGlTexture2D, 0, static_cast<GlInt>(kGlRgba8), w, h, 0, kGlRgba, kGlUnsignedByte,
                            rgba_scratch.data());
            atlas_generation = atlas.atlas_generation();
            atlas_w = w;
            atlas_h = h;
            uploaded = true;
        }

        // Restore pixel unpack state.
        gl.pixel_storei(kGlUnpackAlignment, prev_align);
        gl.pixel_storei(kGlUnpackRowLength, prev_row_len);
        gl.pixel_storei(kGlUnpackSkipRows, prev_skip_rows);
        gl.pixel_storei(kGlUnpackSkipPixels, prev_skip_pixels);
        return uploaded;
    }

    Gl21FrameStats render(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                          int viewport_w_px, int viewport_h_px, float device_pixel_ratio) {
        Gl21FrameStats stats;
        if (!initialize()) {
            return stats;
        }
        if (list.commands.empty() || viewport_w_px < 1 || viewport_h_px < 1) {
            return stats;
        }

        if (!extensions_queried) {
            const char* exts = reinterpret_cast<const char*>(gl.get_string(kGlExtensions));
            has_ext_srgb = has_gl_extension(exts, "GL_EXT_framebuffer_sRGB") ||
                           has_gl_extension(exts, "GL_ARB_framebuffer_sRGB");
            has_ext_arb_vp = has_gl_extension(exts, "GL_ARB_vertex_program");
            has_ext_arb_fp = has_gl_extension(exts, "GL_ARB_fragment_program");
            has_ext_tex_rect = has_gl_extension(exts, "GL_ARB_texture_rectangle") ||
                               has_gl_extension(exts, "GL_EXT_texture_rectangle");
            extensions_queried = true;
        }

        // Determine whether sRGB linearization should be applied.
        const bool prev_srgb = has_ext_srgb && (gl.is_enabled(kGlFramebufferSrgb) != 0);
        bool linearize = false;
        if (config.srgb_mode == Gl21SrgbMode::On) {
            linearize = true;
        } else if (config.srgb_mode == Gl21SrgbMode::Auto) {
            linearize = prev_srgb;
        }

        // Build geometry first (may update FontAtlas generation).
        build_gl21_geometry(list, theme, atlas, device_pixel_ratio, linearize, vertices, indices, batches);
        stats.vertex_count = vertices.size();
        stats.index_count = indices.size();
        stats.batch_count = batches.size();
        if (indices.empty() || batches.empty()) {
            return stats;
        }

        // Save OpenGL state.
        GlInt prev_prog = 0;
        gl.get_integerv(kGlCurrentProgram, &prev_prog);
        if (prev_prog != 0) gl.use_program(0);

        const bool prev_arb_vp = has_ext_arb_vp && (gl.is_enabled(kGlVertexProgramArb) != 0);
        const bool prev_arb_fp = has_ext_arb_fp && (gl.is_enabled(kGlFragmentProgramArb) != 0);
        if (prev_arb_vp) gl.disable(kGlVertexProgramArb);
        if (prev_arb_fp) gl.disable(kGlFragmentProgramArb);

        GlInt prev_active_tex = static_cast<GlInt>(kGlTexture0);
        GlInt max_units = 1;
        if (gl.active_texture) {
            gl.get_integerv(kGlActiveTexture, &prev_active_tex);
            gl.get_integerv(kGlMaxTextureUnits, &max_units);
            max_units = std::max(1, std::min(max_units, 8));
        }
        GlInt prev_tex_2d[8] = {};
        if (gl.active_texture) {
            for (int u = 0; u < max_units; ++u) {
                gl.active_texture(kGlTexture0 + static_cast<GlEnum>(u));
                gl.get_integerv(kGlTextureBinding2D, &prev_tex_2d[u]);
            }
            gl.active_texture(kGlTexture0);
        } else {
            gl.get_integerv(kGlTextureBinding2D, &prev_tex_2d[0]);
        }

        GlInt prev_fbo = 0;
        if (gl.bind_framebuffer) {
            gl.get_integerv(kGlFramebufferBinding, &prev_fbo);
        }

        GlInt prev_array_buf = 0;
        GlInt prev_elem_buf = 0;
        if (gl.bind_buffer) {
            gl.get_integerv(kGlArrayBufferBinding, &prev_array_buf);
            gl.get_integerv(kGlElementArrayBufferBinding, &prev_elem_buf);
        }

        GlInt prev_vp[4] = {0, 0, 0, 0};
        GlInt prev_scissor[4] = {0, 0, 0, 0};
        gl.get_integerv(kGlViewport, prev_vp);
        gl.get_integerv(kGlScissorBox, prev_scissor);

        GlInt prev_matrix_mode = static_cast<GlInt>(kGlModelview);
        gl.get_integerv(kGlMatrixMode, &prev_matrix_mode);
        GlFloat prev_proj[16] = {};
        GlFloat prev_mv[16] = {};
        gl.get_floatv(kGlProjectionMatrix, prev_proj);
        gl.get_floatv(kGlModelviewMatrix, prev_mv);

        gl.push_attrib(kGlAllAttribBits);
        gl.push_client_attrib(kGlClientAllAttribBits);

        // Disable extra texture units and conflicting fixed-function state.
        if (gl.active_texture) {
            for (int u = 0; u < max_units; ++u) {
                gl.active_texture(kGlTexture0 + static_cast<GlEnum>(u));
                gl.disable(kGlTexture1D);
                gl.disable(kGlTexture2D);
                gl.disable(kGlTexture3D);
                gl.disable(kGlTextureCubeMap);
                if (has_ext_tex_rect) {
                    gl.disable(kGlTextureRectArb);
                }
            }
            gl.active_texture(kGlTexture0);
        } else {
            gl.disable(kGlTexture1D);
            gl.disable(kGlTexture2D);
            gl.disable(kGlTexture3D);
        }

        gl.disable(kGlDepthTest);
        gl.disable(kGlCullFace);
        gl.disable(kGlScissorTest);
        gl.disable(kGlLighting);
        gl.disable(kGlFog);
        gl.disable(kGlStencilTest);
        gl.disable(kGlAlphaTest);
        gl.disable(kGlColorLogicOp);
        gl.enable(kGlBlend);
        if (gl.blend_equation) gl.blend_equation(kGlFuncAdd);
        gl.blend_func(kGlSrcAlpha, kGlOneMinusSrcAlpha);
        gl.color_mask(1u, 1u, 1u, 1u);
        gl.polygon_mode(kGlFrontAndBack, kGlFill);

        if (has_ext_srgb) {
            if (config.srgb_mode == Gl21SrgbMode::On && !prev_srgb) {
                gl.enable(kGlFramebufferSrgb);
            } else if (config.srgb_mode == Gl21SrgbMode::Off && prev_srgb) {
                gl.disable(kGlFramebufferSrgb);
            }
        }

        gl.enable(kGlTexture2D);
        gl.tex_envi(kGlTextureEnv, kGlTextureEnvMode, static_cast<GlInt>(kGlModulate));

        stats.atlas_uploaded = ensure_textures(atlas);

        // Set viewport and orthographic projection (without pushing GL_PROJECTION stack).
        gl.viewport(0, 0, viewport_w_px, viewport_h_px);
        gl.matrix_mode(kGlProjection);
        gl.load_identity();
        gl.ortho(0.0, static_cast<GlDouble>(list.layout_w), static_cast<GlDouble>(list.layout_h), 0.0, -1.0, 1.0);
        gl.matrix_mode(kGlModelview);
        gl.load_identity();

        if (gl.bind_buffer) {
            gl.bind_buffer(kGlArrayBuffer, 0u);
            gl.bind_buffer(kGlElementArrayBuffer, 0u);
        }

        gl.enable_client_state(kGlVertexArray);
        gl.enable_client_state(kGlTextureCoordArray);
        gl.enable_client_state(kGlColorArray);
        const auto stride = static_cast<GlSizei>(sizeof(Gl21Vertex));
        gl.vertex_pointer(2, kGlFloat, stride, &vertices[0].x);
        gl.tex_coord_pointer(2, kGlFloat, stride, &vertices[0].u);
        gl.color_pointer(4, kGlUnsignedByte, stride, &vertices[0].r);

        GlUint bound_tex = 0u;
        for (const Gl21Batch& batch : batches) {
            if (batch.index_count == 0u) continue;
            const GlUint want_tex = batch.textured ? atlas_tex : white_tex;
            if (want_tex != bound_tex) {
                gl.bind_texture(kGlTexture2D, want_tex);
                bound_tex = want_tex;
            }
            if (batch.has_clip) {
                gl.enable(kGlScissorTest);
                gl.scissor(batch.clip_x, batch.clip_y, batch.clip_w, batch.clip_h);
            } else {
                gl.disable(kGlScissorTest);
            }
            gl.draw_elements(kGlTriangles, static_cast<GlSizei>(batch.index_count), kGlUnsignedInt,
                             &indices[batch.first_index]);
        }

        // Check GL error before restoring state.
        const GlEnum err = gl.get_error();
        stats.gl_error = static_cast<std::uint32_t>(err);
        if (err != kGlNoError) {
            char msg[96];
            std::snprintf(msg, sizeof(msg), "OpenGL error after overlay draw: 0x%X", stats.gl_error);
            log_message(config, msg);
        }

        // Restore OpenGL state in reverse order.
        gl.disable_client_state(kGlColorArray);
        gl.disable_client_state(kGlTextureCoordArray);
        gl.disable_client_state(kGlVertexArray);

        if (gl.bind_buffer) {
            gl.bind_buffer(kGlArrayBuffer, static_cast<GlUint>(prev_array_buf));
            gl.bind_buffer(kGlElementArrayBuffer, static_cast<GlUint>(prev_elem_buf));
        }

        gl.pop_client_attrib();
        gl.pop_attrib();

        gl.matrix_mode(kGlProjection);
        gl.load_matrixf(prev_proj);
        gl.matrix_mode(kGlModelview);
        gl.load_matrixf(prev_mv);
        gl.matrix_mode(static_cast<GlEnum>(prev_matrix_mode));

        gl.viewport(prev_vp[0], prev_vp[1], prev_vp[2], prev_vp[3]);
        gl.scissor(prev_scissor[0], prev_scissor[1], prev_scissor[2], prev_scissor[3]);

        if (has_ext_srgb) {
            if (prev_srgb) {
                gl.enable(kGlFramebufferSrgb);
            } else {
                gl.disable(kGlFramebufferSrgb);
            }
        }

        if (gl.bind_framebuffer) {
            gl.bind_framebuffer(kGlFramebuffer, static_cast<GlUint>(prev_fbo));
        }

        if (gl.active_texture) {
            for (int u = 0; u < max_units; ++u) {
                gl.active_texture(kGlTexture0 + static_cast<GlEnum>(u));
                gl.bind_texture(kGlTexture2D, static_cast<GlUint>(prev_tex_2d[u]));
            }
            gl.active_texture(static_cast<GlEnum>(prev_active_tex));
        } else {
            gl.bind_texture(kGlTexture2D, static_cast<GlUint>(prev_tex_2d[0]));
        }

        if (prev_arb_vp) gl.enable(kGlVertexProgramArb);
        if (prev_arb_fp) gl.enable(kGlFragmentProgramArb);
        if (prev_prog != 0) {
            gl.use_program(static_cast<GlUint>(prev_prog));
        }

        stats.rendered = true;
        return stats;
    }

    Gl21BackendConfig config;
    SystemGlLib sys_lib;
    GlProcs gl;
    bool ready = false;
    bool init_failed_logged = false;
    std::string missing_fn;

    bool extensions_queried = false;
    bool has_ext_srgb = false;
    bool has_ext_arb_vp = false;
    bool has_ext_arb_fp = false;
    bool has_ext_tex_rect = false;

    GlUint white_tex = 0u;
    GlUint atlas_tex = 0u;
    std::uint64_t atlas_generation = 0u;
    int atlas_w = 0;
    int atlas_h = 0;

    std::vector<Gl21Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<Gl21Batch> batches;
    std::vector<std::uint8_t> rgba_scratch;
};

Gl21Backend::Gl21Backend(const Gl21BackendConfig& config) : impl_(std::make_unique<Impl>(config)) {}
Gl21Backend::~Gl21Backend() = default;
Gl21Backend::Gl21Backend(Gl21Backend&&) noexcept = default;
Gl21Backend& Gl21Backend::operator=(Gl21Backend&&) noexcept = default;

bool Gl21Backend::initialize() {
    return impl_->initialize();
}

bool Gl21Backend::is_ready() const noexcept {
    return impl_->ready;
}

const std::string& Gl21Backend::missing_function() const noexcept {
    return impl_->missing_fn;
}

Gl21FrameStats Gl21Backend::render(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                                   int viewport_w_px, int viewport_h_px, float device_pixel_ratio) {
    return impl_->render(list, theme, atlas, viewport_w_px, viewport_h_px, device_pixel_ratio);
}

void Gl21Backend::on_context_lost() noexcept {
    impl_->on_context_lost();
}

void Gl21Backend::release_resources() noexcept {
    impl_->release_resources();
}

} // namespace psynet_ui
