#pragma once

// Direct3D 9 backend for psynet-ui DrawList rendering.
//
// Features:
// - Reuses TriangleHandoff so geometry, clipping, glyph atlas, and theme colors match
//   OpenGL 2.1 and Metal/Vulkan exactly.
// - Applies the Direct3D 9 half-pixel offset (-0.5, -0.5) so text and 1px lines stay sharp.
// - Uses an abstract ID3d9Adapter so tests run on all OSes with a strict test double,
//   while Windows hosts wrap IDirect3DDevice9 / IDirect3DDevice9Ex directly.
// - Saves and restores device state through a state block (render target, viewport,
//   shaders, vertex format, stream sources, scissor, blend, sampler states).
// - Handles device loss and reset for both IDirect3DDevice9 (Managed textures) and
//   IDirect3DDevice9Ex (Default/Dynamic textures, since Managed is unsupported on Ex).
// - Deduplicates repeated Present calls within the same frame via frame_id.
// - Uses zero GDI text APIs.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/triangle_handoff.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace psynet_ui {

enum class D3d9TexturePool : std::uint8_t {
    Managed = 0,        // Valid on IDirect3DDevice9.
    DefaultDynamic = 1, // Required on IDirect3DDevice9Ex (Managed is unavailable).
};

struct D3d9Vertex {
    float x = 0.0f; // Already offset by -0.5f for D3D9 pixel-center alignment.
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    std::uint32_t bgra = 0xFFFFFFFFu; // D3DCOLOR (0xAARRGGBB packed).
};

struct D3d9ClipRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

struct D3d9TextureHandle {
    std::uint64_t id = 0u;
    bool valid() const noexcept { return id != 0u; }
};

struct D3d9StateBlockHandle {
    std::uint64_t id = 0u;
    bool valid() const noexcept { return id != 0u; }
};

// Minimal device abstraction implemented by real IDirect3DDevice9/9Ex wrappers on Windows
// and by deterministic test doubles in cross-platform CI.
class ID3d9Adapter {
public:
    virtual ~ID3d9Adapter() = default;

    // Returns true when wrapping IDirect3DDevice9Ex (disallows D3DPOOL_MANAGED).
    virtual bool is_device_ex() const noexcept = 0;

    virtual D3d9StateBlockHandle capture_state_block() = 0;
    virtual void apply_and_release_state_block(D3d9StateBlockHandle block) = 0;

    virtual D3d9TextureHandle create_rgba_texture(int width, int height, D3d9TexturePool pool) = 0;
    virtual bool upload_rgba_texture(D3d9TextureHandle tex, int width, int height,
                                     const std::uint8_t* rgba_pixels) = 0;
    virtual void release_texture(D3d9TextureHandle tex) = 0;

    virtual void setup_overlay_pipeline(int viewport_w, int viewport_h) = 0;
    virtual void set_scissor(D3d9ClipRect rect) = 0;
    virtual void bind_texture(D3d9TextureHandle tex) = 0;
    virtual void draw_indexed_triangles(const D3d9Vertex* vertices, std::size_t vertex_count,
                                        const std::uint32_t* indices, std::size_t index_count) = 0;
};

struct D3d9BackendConfig {
    bool apply_half_pixel_offset = true;
    HandoffColorEncoding color_encoding = HandoffColorEncoding::SrgbBytes;
    TriangleHandoffLimits limits{};
};

struct D3d9FrameStats {
    bool rendered = false;
    bool skipped_duplicate_frame = false;
    bool atlas_uploaded = false;
    D3d9TexturePool texture_pool = D3d9TexturePool::Managed;
    std::size_t vertex_count = 0u;
    std::size_t index_count = 0u;
    std::size_t draw_call_count = 0u;
};

// Packs straight RGBA bytes into D3DCOLOR (0xAARRGGBB).
inline std::uint32_t d3d9_pack_color(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) noexcept {
    return (static_cast<std::uint32_t>(a) << 24u) |
           (static_cast<std::uint32_t>(r) << 16u) |
           (static_cast<std::uint32_t>(g) << 8u) |
           static_cast<std::uint32_t>(b);
}

class D3d9Backend {
public:
    D3d9Backend(ID3d9Adapter* adapter, const D3d9BackendConfig& config = {});
    ~D3d9Backend();

    D3d9Backend(const D3d9Backend&) = delete;
    D3d9Backend& operator=(const D3d9Backend&) = delete;

    // Renders a frame into the active device backbuffer.
    // Pass a monotonically increasing frame_id to avoid double-drawing when the game
    // calls Present more than once in a single frame. Pass 0 to disable deduplication.
    D3d9FrameStats render(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                          int viewport_w, int viewport_h, float device_pixel_ratio = 1.0f,
                          std::uint64_t frame_id = 0u);

    // Call before IDirect3DDevice9::Reset to release default-pool resources cleanly.
    void on_device_lost() noexcept;

    // Call after IDirect3DDevice9::Reset succeeds to allow rebuilding textures on the next frame.
    void on_device_reset() noexcept;

    // Releases all adapter textures cleanly.
    void release_resources() noexcept;

    D3d9TexturePool active_texture_pool() const noexcept { return pool_; }
    bool is_device_lost() const noexcept { return device_lost_; }

private:
    bool ensure_textures(const TriangleHandoffFrame& frame);

    ID3d9Adapter* adapter_ = nullptr;
    D3d9BackendConfig config_{};
    TriangleHandoff handoff_;
    D3d9TexturePool pool_ = D3d9TexturePool::Managed;
    bool device_lost_ = false;

    D3d9TextureHandle white_tex_{};
    D3d9TextureHandle atlas_tex_{};
    std::uint64_t atlas_version_ = 0u;
    int atlas_w_ = 0;
    int atlas_h_ = 0;

    std::uint64_t last_frame_id_ = 0u;
    std::vector<D3d9Vertex> vertices_;
    std::vector<std::uint8_t> rgba_scratch_;
};

} // namespace psynet_ui
