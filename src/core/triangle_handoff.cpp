#include "psynet_ui/triangle_handoff.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace psynet_ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

void fnv1a_bytes(std::uint64_t& h, const void* data, std::size_t n) noexcept {
    const auto* p = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0u; i < n; ++i) {
        h ^= static_cast<std::uint64_t>(p[i]);
        h *= 1099511628211ull;
    }
}

template <typename T>
void fnv1a_val(std::uint64_t& h, const T& v) noexcept {
    fnv1a_bytes(h, &v, sizeof(T));
}

std::uint64_t compute_frame_hash(const DrawList& list, const Theme& theme,
                                 int pixel_w, int pixel_h, float dpr,
                                 HandoffColorEncoding encoding) noexcept {
    std::uint64_t h = 14695981039346656037ull;
    fnv1a_val(h, pixel_w);
    fnv1a_val(h, pixel_h);
    fnv1a_val(h, dpr);
    fnv1a_val(h, encoding);
    fnv1a_val(h, list.layout_w);
    fnv1a_val(h, list.layout_h);
    fnv1a_val(h, list.ui_scale);
    const std::size_t n_cmds = list.commands.size();
    fnv1a_val(h, n_cmds);

    for (const DrawCommand& cmd : list.commands) {
        fnv1a_val(h, cmd.kind);
        fnv1a_val(h, cmd.rect.x);
        fnv1a_val(h, cmd.rect.y);
        fnv1a_val(h, cmd.rect.w);
        fnv1a_val(h, cmd.rect.h);
        fnv1a_val(h, cmd.x0);
        fnv1a_val(h, cmd.y0);
        fnv1a_val(h, cmd.x1);
        fnv1a_val(h, cmd.y1);
        fnv1a_val(h, cmd.x2);
        fnv1a_val(h, cmd.y2);
        fnv1a_val(h, cmd.radius);
        fnv1a_val(h, cmd.thickness);
        fnv1a_val(h, cmd.segments);
        const Color col = resolve_color(cmd.color, theme);
        fnv1a_val(h, col.r);
        fnv1a_val(h, col.g);
        fnv1a_val(h, col.b);
        fnv1a_val(h, col.a);
        fnv1a_val(h, cmd.font_size);
        fnv1a_val(h, cmd.bold);
        fnv1a_val(h, cmd.shadow);
        const std::size_t tlen = cmd.text.size();
        fnv1a_val(h, tlen);
        if (tlen > 0u) {
            fnv1a_bytes(h, cmd.text.data(), tlen);
        }
    }
    return h;
}

Color encode_color(Color c, HandoffColorEncoding encoding) noexcept {
    if (encoding == HandoffColorEncoding::LinearBytes) {
        c.r = handoff_srgb_to_linear(c.r);
        c.g = handoff_srgb_to_linear(c.g);
        c.b = handoff_srgb_to_linear(c.b);
    }
    return c;
}

struct PxClip {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

PxClip intersect_px_clip(const PxClip& a, const PxClip& b) noexcept {
    const int x0 = std::max(a.x, b.x);
    const int y0 = std::max(a.y, b.y);
    const int x1 = std::min(a.x + a.w, b.x + b.w);
    const int y1 = std::min(a.y + a.h, b.y + b.h);
    return PxClip{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

struct HandoffBuilder {
    std::vector<HandoffVertex>& verts;
    std::vector<std::uint32_t>& indices;
    std::vector<HandoffDrawCmd>& cmds;
    const TriangleHandoffLimits& limits;
    std::vector<PxClip> clip_stack;
    int pixel_w = 0;
    int pixel_h = 0;
    bool truncated = false;

    bool can_add(std::size_t nv, std::size_t ni) noexcept {
        if (verts.size() + nv > limits.max_vertices || indices.size() + ni > limits.max_indices) {
            truncated = true;
            return false;
        }
        return true;
    }

    bool ensure_cmd(bool textured) {
        const PxClip cr = clip_stack.empty() ? PxClip{0, 0, pixel_w, pixel_h} : clip_stack.back();
        if (cr.w <= 0 || cr.h <= 0) return false;
        if (!cmds.empty()) {
            HandoffDrawCmd& back = cmds.back();
            if (back.textured == textured && back.clip_x == cr.x && back.clip_y == cr.y &&
                back.clip_w == cr.w && back.clip_h == cr.h) {
                return true;
            }
        }
        if (cmds.size() >= limits.max_commands) {
            truncated = true;
            return false;
        }
        HandoffDrawCmd nc;
        nc.textured = textured;
        nc.clip_x = cr.x;
        nc.clip_y = cr.y;
        nc.clip_w = cr.w;
        nc.clip_h = cr.h;
        nc.first_index = static_cast<std::uint32_t>(indices.size());
        nc.index_count = 0u;
        cmds.push_back(nc);
        return true;
    }

    void push_tri(float x0, float y0, float u0, float v0, float x1, float y1, float u1, float v1,
                  float x2, float y2, float u2, float v2, Color c, bool textured) {
        if (c.a == 0u) return;
        if (!can_add(3u, 3u) || !ensure_cmd(textured)) return;
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(HandoffVertex{x0, y0, u0, v0, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x1, y1, u1, v1, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x2, y2, u2, v2, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        cmds.back().index_count += 3u;
    }

    void push_quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
                   Color c, bool textured) {
        if (c.a == 0u || x1 <= x0 || y1 <= y0) return;
        if (!can_add(4u, 6u) || !ensure_cmd(textured)) return;
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(HandoffVertex{x0, y0, u0, v0, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x1, y0, u1, v0, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x1, y1, u1, v1, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x0, y1, u0, v1, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        indices.push_back(base);
        indices.push_back(base + 2u);
        indices.push_back(base + 3u);
        cmds.back().index_count += 6u;
    }

    void push_line(float x0, float y0, float x1, float y1, float thickness, Color c) {
        if (c.a == 0u || thickness <= 0.0f) return;
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0001f) return;
        if (!can_add(4u, 6u) || !ensure_cmd(false)) return;
        const float half = thickness * 0.5f;
        const float nx = (-dy / len) * half;
        const float ny = (dx / len) * half;
        const auto base = static_cast<std::uint32_t>(verts.size());
        verts.push_back(HandoffVertex{x0 + nx, y0 + ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x1 + nx, y1 + ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x1 - nx, y1 - ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        verts.push_back(HandoffVertex{x0 - nx, y0 - ny, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        indices.push_back(base);
        indices.push_back(base + 1u);
        indices.push_back(base + 2u);
        indices.push_back(base);
        indices.push_back(base + 2u);
        indices.push_back(base + 3u);
        cmds.back().index_count += 6u;
    }

    void push_fill_circle(float cx, float cy, float r, int segments, Color c) {
        if (c.a == 0u || r <= 0.0f) return;
        const int segs = std::max(8, std::min(segments, 128));
        const auto nv = static_cast<std::size_t>(segs + 2);
        const auto ni = static_cast<std::size_t>(segs * 3);
        if (!can_add(nv, ni) || !ensure_cmd(false)) return;
        const auto center = static_cast<std::uint32_t>(verts.size());
        verts.push_back(HandoffVertex{cx, cy, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
        for (int i = 0; i <= segs; ++i) {
            const float ang = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
            verts.push_back(HandoffVertex{cx + std::cos(ang) * r, cy + std::sin(ang) * r,
                                          0.5f, 0.5f, c.r, c.g, c.b, c.a});
        }
        for (int i = 0; i < segs; ++i) {
            indices.push_back(center);
            indices.push_back(center + 1u + static_cast<std::uint32_t>(i));
            indices.push_back(center + 2u + static_cast<std::uint32_t>(i));
        }
        cmds.back().index_count += static_cast<std::uint32_t>(segs * 3);
    }

    void push_outline_circle(float cx, float cy, float r, float thickness, int segments, Color c) {
        if (c.a == 0u || r <= 0.0f || thickness <= 0.0f) return;
        const int segs = std::max(8, std::min(segments, 128));
        const auto nv = static_cast<std::size_t>((segs + 1) * 2);
        const auto ni = static_cast<std::size_t>(segs * 6);
        if (!can_add(nv, ni) || !ensure_cmd(false)) return;
        const float r_in = std::max(0.0f, r - thickness * 0.5f);
        const float r_out = r + thickness * 0.5f;
        const auto base = static_cast<std::uint32_t>(verts.size());
        for (int i = 0; i <= segs; ++i) {
            const float ang = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
            const float ca = std::cos(ang);
            const float sa = std::sin(ang);
            verts.push_back(HandoffVertex{cx + ca * r_in, cy + sa * r_in, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
            verts.push_back(HandoffVertex{cx + ca * r_out, cy + sa * r_out, 0.5f, 0.5f, c.r, c.g, c.b, c.a});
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
        cmds.back().index_count += static_cast<std::uint32_t>(segs * 6);
    }
};

} // namespace

std::uint8_t handoff_srgb_to_linear(std::uint8_t srgb) noexcept {
    const float c = static_cast<float>(srgb) / 255.0f;
    const float lin = (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
    const int v = static_cast<int>(std::lround(std::clamp(lin, 0.0f, 1.0f) * 255.0f));
    return static_cast<std::uint8_t>(std::clamp(v, 0, 255));
}

TriangleHandoff::TriangleHandoff(const TriangleHandoffLimits& limits) : limits_(limits) {}

void TriangleHandoff::set_limits(const TriangleHandoffLimits& limits) {
    limits_ = limits;
    reset();
}

void TriangleHandoff::reset() noexcept {
    vertices_.clear();
    indices_.clear();
    commands_.clear();
    has_cached_frame_ = false;
    cached_hash_ = 0u;
    last_atlas_ptr_ = nullptr;
    last_atlas_data_ = nullptr;
    last_atlas_version_ = 0u;
    last_atlas_w_ = 0;
    last_atlas_h_ = 0;
    last_pixel_w_ = 0;
    last_pixel_h_ = 0;
    last_truncated_ = false;
}

TriangleHandoffFrame TriangleHandoff::build(const DrawList& list, const Theme& theme, FontAtlas& atlas,
                                            int pixel_w, int pixel_h, float device_pixel_ratio,
                                            HandoffColorEncoding encoding) {
    TriangleHandoffFrame out;
    out.pixel_w = pixel_w;
    out.pixel_h = pixel_h;
    out.encoding = encoding;
    out.vertices = &vertices_;
    out.indices = &indices_;
    out.commands = &commands_;

    if (pixel_w <= 0 || pixel_h <= 0 || list.layout_w <= 0.0f || list.layout_h <= 0.0f) {
        vertices_.clear();
        indices_.clear();
        commands_.clear();
        out.frame_changed = has_cached_frame_;
        has_cached_frame_ = false;
        return out;
    }

    const float dpr = std::max(0.5f, device_pixel_ratio);
    const std::uint64_t hash = compute_frame_hash(list, theme, pixel_w, pixel_h, dpr, encoding);

    if (has_cached_frame_ && hash == cached_hash_ && pixel_w == last_pixel_w_ && pixel_h == last_pixel_h_ &&
        encoding == last_encoding_ && last_atlas_ptr_ == &atlas &&
        last_atlas_data_ == atlas.atlas_pixels().data() &&
        atlas.atlas_generation() == last_atlas_version_ &&
        atlas.atlas_width() == last_atlas_w_ && atlas.atlas_height() == last_atlas_h_) {
        const bool atlas_size_ok = (last_atlas_w_ <= limits_.max_atlas_size &&
                                    last_atlas_h_ <= limits_.max_atlas_size);
        out.frame_changed = false;
        out.truncated = last_truncated_ || !atlas_size_ok;
        out.atlas_version = last_atlas_version_;
        out.atlas_dirty = false;
        out.atlas_width = last_atlas_w_;
        out.atlas_height = last_atlas_h_;
        out.atlas_alpha_pixels = atlas_size_ok ? atlas.atlas_pixels().data() : nullptr;
        out.atlas_alpha_size = atlas_size_ok ? atlas.atlas_pixels().size() : 0u;
        return out;
    }

    const float sx = static_cast<float>(pixel_w) / list.layout_w;
    const float sy = static_cast<float>(pixel_h) / list.layout_h;
    const float thickness_scale = std::min(sx, sy);
    const float layout_to_font_px = std::max(0.5f, list.ui_scale * dpr);

    bool truncated = false;
    bool evicted_final_pass = false;
    for (int pass = 0; pass < 2; ++pass) {
        vertices_.clear();
        indices_.clear();
        commands_.clear();
        HandoffBuilder b{vertices_, indices_, commands_, limits_, {}, pixel_w, pixel_h, false};
        const std::size_t evictions_start = atlas.eviction_count();
        bool evicted_mid_frame = false;

        for (const DrawCommand& cmd : list.commands) {
            const Color col = encode_color(resolve_color(cmd.color, theme), encoding);
            switch (cmd.kind) {
            case DrawCommandKind::PushClip: {
                const int x0 = std::max(0, static_cast<int>(std::floor(cmd.rect.x * sx)));
                const int y0 = std::max(0, static_cast<int>(std::floor(cmd.rect.y * sy)));
                const int x1 = std::min(pixel_w, static_cast<int>(std::ceil((cmd.rect.x + cmd.rect.w) * sx)));
                const int y1 = std::min(pixel_h, static_cast<int>(std::ceil((cmd.rect.y + cmd.rect.h) * sy)));
                PxClip next{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
                if (!b.clip_stack.empty()) {
                    next = intersect_px_clip(b.clip_stack.back(), next);
                }
                b.clip_stack.push_back(next);
                break;
            }
            case DrawCommandKind::PopClip:
                if (!b.clip_stack.empty()) b.clip_stack.pop_back();
                break;
            case DrawCommandKind::FillRect:
                b.push_quad(cmd.rect.x * sx, cmd.rect.y * sy,
                            (cmd.rect.x + cmd.rect.w) * sx, (cmd.rect.y + cmd.rect.h) * sy,
                            0.5f, 0.5f, 0.5f, 0.5f, col, false);
                break;
            case DrawCommandKind::OutlineRect: {
                const float t = std::max(1.0f, cmd.thickness * thickness_scale);
                const float x0 = cmd.rect.x * sx;
                const float y0 = cmd.rect.y * sy;
                const float x1 = (cmd.rect.x + cmd.rect.w) * sx;
                const float y1 = (cmd.rect.y + cmd.rect.h) * sy;
                b.push_quad(x0, y0, x1, y0 + t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x0, y1 - t, x1, y1, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x0, y0 + t, x0 + t, y1 - t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                b.push_quad(x1 - t, y0 + t, x1, y1 - t, 0.5f, 0.5f, 0.5f, 0.5f, col, false);
                break;
            }
            case DrawCommandKind::FillCircle:
                b.push_fill_circle(cmd.x0 * sx, cmd.y0 * sy, cmd.radius * thickness_scale, cmd.segments, col);
                break;
            case DrawCommandKind::OutlineCircle:
                b.push_outline_circle(cmd.x0 * sx, cmd.y0 * sy, cmd.radius * thickness_scale,
                                      std::max(1.0f, cmd.thickness * thickness_scale), cmd.segments, col);
                break;
            case DrawCommandKind::Line:
                b.push_line(cmd.x0 * sx, cmd.y0 * sy, cmd.x1 * sx, cmd.y1 * sy,
                            std::max(1.0f, cmd.thickness * thickness_scale), col);
                break;
            case DrawCommandKind::Triangle:
                b.push_tri(cmd.x0 * sx, cmd.y0 * sy, 0.5f, 0.5f,
                           cmd.x1 * sx, cmd.y1 * sy, 0.5f, 0.5f,
                           cmd.x2 * sx, cmd.y2 * sy, 0.5f, 0.5f, col, false);
                break;
            case DrawCommandKind::TextRun: {
                if (cmd.text.empty() || col.a == 0u) break;
                const float px_size = std::clamp(cmd.font_size * layout_to_font_px, 6.0f, 128.0f);
                const ShapedRun run = atlas.shape_text(cmd.text, px_size, cmd.bold);
                if (atlas.eviction_count() != evictions_start) {
                    evicted_mid_frame = true;
                    break;
                }
                const float glyph_scale_x = sx / layout_to_font_px;
                const float glyph_scale_y = sy / layout_to_font_px;
                const float origin_x = cmd.rect.x * sx;
                const float origin_y = cmd.rect.y * sy + static_cast<float>(run.baseline_px) * glyph_scale_y;
                auto emit_run = [&](float dx, float dy, Color tc) {
                    for (const PositionedGlyph& pg : run.glyphs) {
                        const GlyphQuad& g = pg.glyph;
                        if (g.width <= 0 || g.height <= 0) continue;
                        const float gx0 = origin_x + (pg.x + static_cast<float>(g.bearing_x)) * glyph_scale_x + dx;
                        const float gy0 = origin_y + static_cast<float>(g.bearing_y) * glyph_scale_y + dy;
                        const float gx1 = gx0 + static_cast<float>(g.width) * glyph_scale_x;
                        const float gy1 = gy0 + static_cast<float>(g.height) * glyph_scale_y;
                        b.push_quad(gx0, gy0, gx1, gy1, g.u0, g.v0, g.u1, g.v1, tc, true);
                    }
                };
                if (cmd.shadow) {
                    const Color sc{0u, 0u, 0u, static_cast<std::uint8_t>((static_cast<unsigned>(col.a) * 3u) / 4u)};
                    emit_run(1.0f, 1.0f, sc);
                }
                emit_run(0.0f, 0.0f, col);
                break;
            }
            }
            if (evicted_mid_frame) break;
        }
        evicted_final_pass = evicted_mid_frame && (pass == 1);
        truncated = b.truncated || evicted_final_pass;
        if (!evicted_mid_frame) break;
    }

    const int aw = atlas.atlas_width();
    const int ah = atlas.atlas_height();
    const std::uint64_t atlas_ver = atlas.atlas_generation();
    const std::uint8_t* atlas_data = atlas.atlas_pixels().data();
    const bool atlas_size_ok = (aw <= limits_.max_atlas_size && ah <= limits_.max_atlas_size);
    const bool atlas_dirty = atlas_size_ok &&
                             (last_atlas_ptr_ != &atlas || last_atlas_data_ != atlas_data ||
                              atlas_ver != last_atlas_version_ || aw != last_atlas_w_ || ah != last_atlas_h_);

    out.frame_changed = true;
    out.truncated = truncated || !atlas_size_ok;
    out.atlas_version = atlas_ver;
    out.atlas_dirty = atlas_dirty;
    if (atlas_dirty) {
        out.atlas_dirty_rect = HandoffAtlasRect{0, 0, aw, ah};
    }
    out.atlas_width = aw;
    out.atlas_height = ah;
    out.atlas_alpha_pixels = atlas_size_ok ? atlas_data : nullptr;
    out.atlas_alpha_size = atlas_size_ok ? atlas.atlas_pixels().size() : 0u;

    has_cached_frame_ = !evicted_final_pass;
    cached_hash_ = hash;
    last_atlas_ptr_ = &atlas;
    last_atlas_data_ = atlas_data;
    last_atlas_version_ = atlas_ver;
    last_atlas_w_ = aw;
    last_atlas_h_ = ah;
    last_pixel_w_ = pixel_w;
    last_pixel_h_ = pixel_h;
    last_encoding_ = encoding;
    last_truncated_ = out.truncated;
    return out;
}

} // namespace psynet_ui
