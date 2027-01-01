#pragma once

// Zero-dependency OpenGL 2.1 backend for DrawList rendering.
//
// Features:
// - Batched indexed triangles with a single RGBA glyph atlas texture + 1x1 white texture.
// - Dynamic OpenGL function loading via a caller-supplied callback, with system fallback
//   (libGL.so.1 on Linux, OpenGL.framework on macOS, opengl32.dll on Windows).
// - Full OpenGL state save and restore around every frame, including shader programs,
//   ARB vertex/fragment programs, active texture unit and bound 2D textures, FBO binding,
//   array/element buffers, pixel store unpack state, projection/modelview matrices
//   (saved via glGetFloatv instead of glPushMatrix because GL 2.1 projection depth can be 2),
//   viewport, scissor, blend, color mask, polygon mode, and sRGB framebuffer state.
// - Explicit context loss handling (on_context_lost) and graceful shutdown (release_resources).
// - HiDPI/Retina pixel-ratio support and sRGB framebuffer color conversion.
//
// No OpenGL or OS headers are required to include this header.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace psynet_ui {

using GlProcLoader = void* (*)(const char* name, void* user_data);
using Gl21LogCallback = void (*)(const char* message, void* user_data);

enum class Gl21SrgbMode : std::uint8_t {
    Auto = 0, // Enable sRGB linear conversion when GL_FRAMEBUFFER_SRGB is already enabled.
    Off = 1,  // Always emit theme sRGB byte values directly.
    On = 2,   // Convert theme sRGB values to linear (for sRGB-encoded framebuffers).
};

struct Gl21BackendConfig {
    GlProcLoader proc_loader = nullptr;
    void* proc_loader_user_data = nullptr;
    bool use_system_fallback = true;
    Gl21LogCallback log_callback = nullptr;
    void* log_user_data = nullptr;
    Gl21SrgbMode srgb_mode = Gl21SrgbMode::Auto;
};

struct Gl21Vertex {
    float x = 0.0f;
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    std::uint8_t r = 255u;
    std::uint8_t g = 255u;
    std::uint8_t b = 255u;
    std::uint8_t a = 255u;
};

struct Gl21Batch {
    bool textured = false;
    bool has_clip = false;
    int clip_x = 0;
    int clip_y = 0;
    int clip_w = 0;
    int clip_h = 0;
    std::uint32_t first_index = 0u;
    std::uint32_t index_count = 0u;
};

struct Gl21FrameStats {
    bool rendered = false;
    bool atlas_uploaded = false;
    std::uint32_t gl_error = 0u;
    std::size_t vertex_count = 0u;
    std::size_t index_count = 0u;
    std::size_t batch_count = 0u;
};

// Pure CPU conversion helper exposed for parity checks and triangle handoff.
// Converts an 8-bit sRGB channel (0..255) to linear (0..255 rounded) when linearize is true.
std::uint8_t gl21_srgb_channel_to_linear(std::uint8_t srgb) noexcept;

// Builds batched indexed triangles in layout coordinates from a DrawList, Theme, and FontAtlas.
// Does not touch OpenGL.
void build_gl21_geometry(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                         float device_pixel_ratio, bool linearize_colors,
                         std::vector<Gl21Vertex>& out_vertices,
                         std::vector<std::uint32_t>& out_indices,
                         std::vector<Gl21Batch>& out_batches);

class Gl21Backend {
public:
    explicit Gl21Backend(const Gl21BackendConfig& config = {});
    ~Gl21Backend();

    Gl21Backend(const Gl21Backend&) = delete;
    Gl21Backend& operator=(const Gl21Backend&) = delete;
    Gl21Backend(Gl21Backend&&) noexcept;
    Gl21Backend& operator=(Gl21Backend&&) noexcept;

    // Resolves OpenGL 2.1 entry points. Safe to call multiple times.
    // Returns false and logs once if any required entry point is missing.
    bool initialize();

    bool is_ready() const noexcept;
    const std::string& missing_function() const noexcept;

    // Renders list into the currently bound framebuffer of size viewport_w_px x viewport_h_px.
    // device_pixel_ratio is physical pixels per logical point (e.g. 2.0 on Retina displays).
    // Returns frame statistics including any GL error reported after drawing.
    Gl21FrameStats render(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                          int viewport_w_px, int viewport_h_px, float device_pixel_ratio = 1.0f);

    // Drops cached OpenGL object handles without calling glDelete*, for use after
    // the GL context has been destroyed or replaced. Textures rebuild on the next render().
    void on_context_lost() noexcept;

    // Deletes OpenGL resources while the context is still current.
    void release_resources() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace psynet_ui
