#include "psynet_ui/d3d9_backend.h"

#include <algorithm>

namespace psynet_ui {

D3d9Backend::D3d9Backend(ID3d9Adapter* adapter, const D3d9BackendConfig& config)
    : adapter_(adapter),
      config_(config),
      handoff_(config.limits),
      pool_((adapter && adapter->is_device_ex()) ? D3d9TexturePool::DefaultDynamic : D3d9TexturePool::Managed) {}

D3d9Backend::~D3d9Backend() {
    release_resources();
}

void D3d9Backend::release_resources() noexcept {
    if (adapter_) {
        if (white_tex_.valid()) {
            adapter_->release_texture(white_tex_);
        }
        if (atlas_tex_.valid()) {
            adapter_->release_texture(atlas_tex_);
        }
    }
    white_tex_ = D3d9TextureHandle{};
    atlas_tex_ = D3d9TextureHandle{};
    atlas_version_ = 0u;
    atlas_w_ = 0;
    atlas_h_ = 0;
    handoff_.reset();
}

void D3d9Backend::on_device_lost() noexcept {
    device_lost_ = true;
    release_resources();
}

void D3d9Backend::on_device_reset() noexcept {
    device_lost_ = false;
    last_frame_id_ = 0u;
    if (adapter_) {
        pool_ = adapter_->is_device_ex() ? D3d9TexturePool::DefaultDynamic : D3d9TexturePool::Managed;
    }
}

bool D3d9Backend::ensure_textures(const TriangleHandoffFrame& frame) {
    if (!adapter_) return false;
    bool uploaded = false;

    if (!white_tex_.valid()) {
        white_tex_ = adapter_->create_rgba_texture(1, 1, pool_);
        if (white_tex_.valid()) {
            static const std::uint8_t kWhite[4] = {255u, 255u, 255u, 255u};
            if (!adapter_->upload_rgba_texture(white_tex_, 1, 1, kWhite)) {
                adapter_->release_texture(white_tex_);
                white_tex_ = D3d9TextureHandle{};
            }
        }
    }

    const bool need_atlas = (!atlas_tex_.valid() || frame.atlas_dirty ||
                             atlas_version_ != frame.atlas_version ||
                             atlas_w_ != frame.atlas_width || atlas_h_ != frame.atlas_height);
    if (need_atlas) {
        if (!frame.atlas_alpha_pixels || frame.atlas_width <= 0 || frame.atlas_height <= 0) {
            if (atlas_tex_.valid()) {
                adapter_->release_texture(atlas_tex_);
                atlas_tex_ = D3d9TextureHandle{};
            }
            atlas_version_ = 0u;
            atlas_w_ = 0;
            atlas_h_ = 0;
        } else {
            if (atlas_tex_.valid() && (atlas_w_ != frame.atlas_width || atlas_h_ != frame.atlas_height)) {
                adapter_->release_texture(atlas_tex_);
                atlas_tex_ = D3d9TextureHandle{};
            }
            if (!atlas_tex_.valid()) {
                atlas_tex_ = adapter_->create_rgba_texture(frame.atlas_width, frame.atlas_height, pool_);
            }
            if (atlas_tex_.valid()) {
                const std::size_t count =
                    static_cast<std::size_t>(frame.atlas_width) * static_cast<std::size_t>(frame.atlas_height);
                rgba_scratch_.resize(count * 4u);
                for (std::size_t i = 0u; i < count; ++i) {
                    const std::uint8_t a = (i < frame.atlas_alpha_size) ? frame.atlas_alpha_pixels[i] : 0u;
                    rgba_scratch_[i * 4u + 0u] = 255u;
                    rgba_scratch_[i * 4u + 1u] = 255u;
                    rgba_scratch_[i * 4u + 2u] = 255u;
                    rgba_scratch_[i * 4u + 3u] = a;
                }
                if (adapter_->upload_rgba_texture(atlas_tex_, frame.atlas_width, frame.atlas_height,
                                                  rgba_scratch_.data())) {
                    atlas_version_ = frame.atlas_version;
                    atlas_w_ = frame.atlas_width;
                    atlas_h_ = frame.atlas_height;
                    uploaded = true;
                } else {
                    adapter_->release_texture(atlas_tex_);
                    atlas_tex_ = D3d9TextureHandle{};
                    atlas_version_ = 0u;
                    atlas_w_ = 0;
                    atlas_h_ = 0;
                }
            }
        }
    }
    return uploaded;
}

D3d9FrameStats D3d9Backend::render(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                                   int viewport_w, int viewport_h, float device_pixel_ratio,
                                   std::uint64_t frame_id) {
    D3d9FrameStats stats;
    stats.texture_pool = pool_;
    if (!adapter_ || device_lost_ || viewport_w < 1 || viewport_h < 1 || list.commands.empty()) {
        return stats;
    }

    if (frame_id != 0u && frame_id == last_frame_id_) {
        stats.skipped_duplicate_frame = true;
        return stats;
    }

    const TriangleHandoffFrame frame =
        handoff_.build(list, theme, atlas, viewport_w, viewport_h, device_pixel_ratio, config_.color_encoding);
    if (!frame.vertices || !frame.indices || !frame.commands || frame.indices->empty() || frame.commands->empty()) {
        return stats;
    }

    // Apply D3D9 half-pixel offset (-0.5, -0.5) so texel centers align with pixel centers.
    const float offset = config_.apply_half_pixel_offset ? -0.5f : 0.0f;
    vertices_.resize(frame.vertices->size());
    for (std::size_t i = 0u; i < frame.vertices->size(); ++i) {
        const HandoffVertex& src = (*frame.vertices)[i];
        vertices_[i] = D3d9Vertex{
            src.x + offset,
            src.y + offset,
            src.u,
            src.v,
            d3d9_pack_color(src.r, src.g, src.b, src.a),
        };
    }

    stats.vertex_count = vertices_.size();
    stats.index_count = frame.indices->size();

    const D3d9StateBlockHandle state = adapter_->capture_state_block();
    if (!state.valid()) {
        return stats;
    }
    adapter_->setup_overlay_pipeline(viewport_w, viewport_h);
    stats.atlas_uploaded = ensure_textures(frame);

    std::uint64_t bound_tex_id = 0u;
    for (const HandoffDrawCmd& cmd : *frame.commands) {
        if (cmd.index_count == 0u || cmd.clip_w <= 0 || cmd.clip_h <= 0) continue;
        const D3d9TextureHandle want = cmd.textured ? atlas_tex_ : white_tex_;
        if (!want.valid()) continue;
        if (want.id != bound_tex_id) {
            adapter_->bind_texture(want);
            bound_tex_id = want.id;
        }
        adapter_->set_scissor(D3d9ClipRect{
            cmd.clip_x,
            cmd.clip_y,
            cmd.clip_x + cmd.clip_w,
            cmd.clip_y + cmd.clip_h,
        });
        adapter_->draw_indexed_triangles(vertices_.data(), vertices_.size(),
                                         frame.indices->data() + cmd.first_index, cmd.index_count);
        ++stats.draw_call_count;
    }

    adapter_->apply_and_release_state_block(state);
    if (frame_id != 0u) {
        last_frame_id_ = frame_id;
    }
    stats.rendered = (stats.draw_call_count > 0u);
    return stats;
}

} // namespace psynet_ui
