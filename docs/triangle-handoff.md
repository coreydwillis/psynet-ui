# Textured Triangle Handoff (Metal and Vulkan)

`TriangleHandoff` ([`include/psynet_ui/triangle_handoff.h`](../include/psynet_ui/triangle_handoff.h)) converts a `DrawList`, `Theme`, and `FontAtlas` into ready-to-draw indexed triangles so external Metal, Vulkan, and recompiled game renderers do not need to pretend to be OpenGL.

## Contract

- **Origin and units:** vertex positions `(x, y)` and clip rectangles `(clip_x, clip_y, clip_w, clip_h)` are in real physical pixels with `(0, 0)` at the top left, clamped to `[0, pixel_w] x [0, pixel_h]`.
- **Color and alpha:** alpha is straight (non-premultiplied) `0..255`. Use `HandoffColorEncoding::SrgbBytes` for standard SDR targets and `HandoffColorEncoding::LinearBytes` for linear, HDR, or hardware sRGB-converting render targets.
- **Glyph atlas:** `atlas_alpha_pixels` points to 8-bit single-channel coverage alpha, row 0 at the top (`v = 0`). Upload whenever `atlas_dirty` is true using `atlas_dirty_rect` and track `atlas_version`. For untextured draw commands (`textured == false`), sample a 1x1 opaque white pixel or skip the texture fetch in the shader.
- **Lifetime:** all pointers inside `TriangleHandoffFrame` stay valid until the next `build()` or `reset()` call on the same `TriangleHandoff` instance. Hosts that encode GPU commands a frame after building must copy or upload before the next `build()`.
- **Limits:** `TriangleHandoffLimits` caps vertices (default 65,536), indices (196,608), commands (1,024), and atlas dimensions (2,048). When exceeded, `frame.truncated` is set instead of growing unboundedly.
- **Unchanged frames:** when the `DrawList`, resolved `Theme` colors, viewport, DPR, color encoding, and `atlas_generation()` match the previous call, `frame_changed` is `false` and the previous vertex/index/command vectors are reused without rebuilding.
- **Untextured fallback:** `TriangleRecorder` remains available for existing hosts that only consume colored untextured triangles.

## Examples

- Metal reference snippet: [`examples/metal_overlay_example.mm`](../examples/metal_overlay_example.mm)
- Vulkan reference snippet: [`examples/vulkan_overlay_example.cpp`](../examples/vulkan_overlay_example.cpp)

## Recompiled Host Notes

- Hosts that already draw with Direct3D 9 on Linux can use the Direct3D 9 backend directly (`#19`).
- Hosts that draw via Metal on macOS or Vulkan on Linux/Windows consume `TriangleHandoffFrame` directly in their overlay pass.
