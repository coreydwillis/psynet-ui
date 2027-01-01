// Reference Vulkan integration snippet for psynet_ui::TriangleHandoff.
// Not linked against libvulkan by default; copy into a Vulkan host renderer.
#if defined(PSYNET_UI_COMPILE_VULKAN_EXAMPLE)
#include <vulkan/vulkan.h>
#include "psynet_ui/triangle_handoff.h"

static void record_psynet_overlay_vulkan(
    VkCommandBuffer cmd_buf,
    VkPipeline pipeline_solid,
    VkPipeline pipeline_textured,
    VkPipelineLayout layout,
    VkDescriptorSet atlas_set,
    VkBuffer vbuf,
    VkBuffer ibuf,
    const psynet_ui::TriangleHandoffFrame& frame) {
    if (!frame.vertices || !frame.indices || !frame.commands || frame.commands->empty()) {
        return;
    }

    // Upload frame.atlas_alpha_pixels into the R8_UNORM atlas image when frame.atlas_dirty is true.
    // Vertex buffer holds HandoffVertex (float2 pos, float2 uv, uchar4 rgba).
    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd_buf, 0, 1, &vbuf, &offset);
    vkCmdBindIndexBuffer(cmd_buf, ibuf, 0, VK_INDEX_TYPE_UINT32);
    vkCmdBindDescriptorSets(cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &atlas_set, 0, nullptr);

    const float push_viewport[2] = {
        static_cast<float>(frame.pixel_w),
        static_cast<float>(frame.pixel_h)};
    vkCmdPushConstants(cmd_buf, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push_viewport), push_viewport);

    bool last_textured = false;
    bool have_pipeline = false;
    for (const psynet_ui::HandoffDrawCmd& cmd : *frame.commands) {
        if (cmd.index_count == 0u || cmd.clip_w <= 0 || cmd.clip_h <= 0) continue;
        if (!have_pipeline || cmd.textured != last_textured) {
            vkCmdBindPipeline(cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS,
                              cmd.textured ? pipeline_textured : pipeline_solid);
            last_textured = cmd.textured;
            have_pipeline = true;
        }
        VkRect2D scissor{};
        scissor.offset.x = cmd.clip_x;
        scissor.offset.y = cmd.clip_y;
        scissor.extent.width = static_cast<uint32_t>(cmd.clip_w);
        scissor.extent.height = static_cast<uint32_t>(cmd.clip_h);
        vkCmdSetScissor(cmd_buf, 0, 1, &scissor);
        vkCmdDrawIndexed(cmd_buf, cmd.index_count, 1, cmd.first_index, 0, 0);
    }
}
#endif
