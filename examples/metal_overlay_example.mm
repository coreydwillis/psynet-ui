// Reference Metal integration snippet for psynet_ui::TriangleHandoff.
// Not built by default on non-Apple CI runners; copy into a Metal host app/engine.
#if defined(__APPLE__)
#import <Metal/Metal.h>
#include "psynet_ui/triangle_handoff.h"

static void encode_psynet_overlay_metal(
    id<MTLRenderCommandEncoder> enc,
    id<MTLRenderPipelineState> pso_solid,
    id<MTLRenderPipelineState> pso_textured,
    id<MTLTexture> atlas_tex,
    id<MTLBuffer> vbuf,
    id<MTLBuffer> ibuf,
    const psynet_ui::TriangleHandoffFrame& frame) {
    if (!frame.vertices || !frame.indices || !frame.commands || frame.commands->empty()) {
        return;
    }

    if (frame.atlas_dirty && frame.atlas_alpha_pixels && atlas_tex) {
        const auto& r = frame.atlas_dirty_rect;
        MTLRegion region = MTLRegionMake2D(
            static_cast<NSUInteger>(r.x), static_cast<NSUInteger>(r.y),
            static_cast<NSUInteger>(r.w), static_cast<NSUInteger>(r.h));
        [atlas_tex replaceRegion:region
                     mipmapLevel:0
                       withBytes:frame.atlas_alpha_pixels
                     bytesPerRow:static_cast<NSUInteger>(frame.atlas_width)];
    }

    [enc setVertexBuffer:vbuf offset:0 atIndex:0];
    [enc setFragmentTexture:atlas_tex atIndex:0];

    bool last_textured = false;
    bool have_pso = false;
    for (const psynet_ui::HandoffDrawCmd& cmd : *frame.commands) {
        if (cmd.index_count == 0u || cmd.clip_w <= 0 || cmd.clip_h <= 0) continue;
        if (!have_pso || cmd.textured != last_textured) {
            [enc setRenderPipelineState:(cmd.textured ? pso_textured : pso_solid)];
            last_textured = cmd.textured;
            have_pso = true;
        }
        MTLScissorRect sc{
            static_cast<NSUInteger>(cmd.clip_x),
            static_cast<NSUInteger>(cmd.clip_y),
            static_cast<NSUInteger>(cmd.clip_w),
            static_cast<NSUInteger>(cmd.clip_h)};
        [enc setScissorRect:sc];
        [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                        indexCount:cmd.index_count
                         indexType:MTLIndexTypeUInt32
                       indexBuffer:ibuf
                 indexBufferOffset:static_cast<NSUInteger>(cmd.first_index) * sizeof(std::uint32_t)];
    }
}
#endif
