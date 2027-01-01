#pragma once

// Ready-to-draw indexed triangle handoff interface for external Metal, Vulkan,
// and recompiled game renderers.
//
// Coordinate & color contract:
// - Positions (x, y) are in real physical pixels with origin (0, 0) at top-left.
// - Clip rectangles (clip_x, clip_y, clip_w, clip_h) are in physical pixels from top-left,
//   clamped to [0, pixel_w] x [0, pixel_h].
// - Alpha is straight (non-premultiplied) 0..255.
// - RGB encoding is controlled by HandoffColorEncoding (SrgbBytes for SDR targets,
//   LinearBytes for linear/HDR or hardware sRGB-encoded targets).
// - Glyph atlas pixels are 8-bit single-channel coverage alpha, row 0 at top (v = 0).
//
// Lifetime contract:
// - All vectors and pointers returned in TriangleHandoffFrame remain valid until the next
//   call to build() or reset() on the owning TriangleHandoff instance. Hosts that submit
//   GPU work a frame later must copy or upload the data before the next build().
//
// No Metal, Vulkan, OpenGL, or Direct3D headers are required.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/theme.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace psynet_ui {

enum class HandoffColorEncoding : std::uint8_t {
    SrgbBytes = 0,   // Standard SDR backbuffer (no gamma conversion).
    LinearBytes = 1, // Linear/HDR or sRGB-converting target (sRGB -> linear 0..255).
};

struct TriangleHandoffLimits {
    std::size_t max_vertices = 65536u;
    std::size_t max_indices = 196608u;
    std::size_t max_commands = 1024u;
    int max_atlas_size = 2048;
};

struct HandoffVertex {
    float x = 0.0f;
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    std::uint8_t r = 255u;
    std::uint8_t g = 255u;
    std::uint8_t b = 255u;
    std::uint8_t a = 255u;
};

struct HandoffDrawCmd {
    bool textured = false;
    int clip_x = 0;
    int clip_y = 0;
    int clip_w = 0;
    int clip_h = 0;
    std::uint32_t first_index = 0u;
    std::uint32_t index_count = 0u;
};

struct HandoffAtlasRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool empty() const noexcept { return w <= 0 || h <= 0; }
};

struct TriangleHandoffFrame {
    bool frame_changed = true;
    bool truncated = false;
    int pixel_w = 0;
    int pixel_h = 0;
    HandoffColorEncoding encoding = HandoffColorEncoding::SrgbBytes;

    // Indexed triangles (valid until next build()/reset()).
    const std::vector<HandoffVertex>* vertices = nullptr;
    const std::vector<std::uint32_t>* indices = nullptr;
    const std::vector<HandoffDrawCmd>* commands = nullptr;

    // Glyph atlas state (single-channel 8-bit coverage alpha, row 0 at top).
    std::uint64_t atlas_version = 0u;
    bool atlas_dirty = false;
    HandoffAtlasRect atlas_dirty_rect{};
    int atlas_width = 0;
    int atlas_height = 0;
    const std::uint8_t* atlas_alpha_pixels = nullptr;
    std::size_t atlas_alpha_size = 0u;
};

// Converts an 8-bit sRGB channel (0..255) to linear (0..255 rounded).
std::uint8_t handoff_srgb_to_linear(std::uint8_t srgb) noexcept;

class TriangleHandoff {
public:
    explicit TriangleHandoff(const TriangleHandoffLimits& limits = {});

    void set_limits(const TriangleHandoffLimits& limits);
    const TriangleHandoffLimits& limits() const noexcept { return limits_; }

    // Clears cached geometry and forces the next build() to emit frame_changed = true.
    void reset() noexcept;

    // Converts list + theme + atlas into ready-to-draw triangles in physical pixels.
    // Returns frame_changed = false (without clearing or rebuilding geometry) when
    // the inputs match the previous call.
    TriangleHandoffFrame build(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                               int pixel_w, int pixel_h, float device_pixel_ratio = 1.0f,
                               HandoffColorEncoding encoding = HandoffColorEncoding::SrgbBytes);

private:
    TriangleHandoffLimits limits_{};
    std::vector<HandoffVertex> vertices_;
    std::vector<std::uint32_t> indices_;
    std::vector<HandoffDrawCmd> commands_;

    bool has_cached_frame_ = false;
    std::uint64_t cached_hash_ = 0u;
    const FontAtlas* last_atlas_ptr_ = nullptr;
    const std::uint8_t* last_atlas_data_ = nullptr;
    std::uint64_t last_atlas_version_ = 0u;
    int last_atlas_w_ = 0;
    int last_atlas_h_ = 0;
    int last_pixel_w_ = 0;
    int last_pixel_h_ = 0;
    HandoffColorEncoding last_encoding_ = HandoffColorEncoding::SrgbBytes;
    bool last_truncated_ = false;
};

} // namespace psynet_ui
