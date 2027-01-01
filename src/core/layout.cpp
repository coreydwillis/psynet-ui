#include "psynet_ui/layout.h"

#include "psynet_ui/font.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/ui_scale.h"
#include "psynet_ui/untrusted.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace psynet_ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kEdgeMargin = 14.0f;
constexpr float kDefaultGlyphAspect = 0.62f;

std::size_t utf8_next(const std::string& text, std::size_t pos) {
    return decode_utf8_next(text, pos).next;
}

float ease_out_cubic(float t) {
    const float c = std::clamp(t, 0.0f, 1.0f);
    const float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

float modal_ease(float open_sec, float duration_ms) {
    if (duration_ms <= 0.0f) return 1.0f;
    return ease_out_cubic(open_sec / (duration_ms * 0.001f));
}

float pulse_wave(float time_sec, float period_ms) {
    if (period_ms <= 0.0f) return 1.0f;
    const float safe_period = std::max(period_ms, kMinSafePulsePeriodMs);
    const float phase = (time_sec / (safe_period * 0.001f)) * kTwoPi;
    return 0.65f + 0.35f * std::sin(phase);
}

Rect clamp_rect(Rect r, float vw, float vh) {
    const float max_w = std::max(0.0f, vw);
    const float max_h = std::max(0.0f, vh);
    r.w = std::clamp(r.w, 0.0f, max_w);
    r.h = std::clamp(r.h, 0.0f, max_h);
    r.x = std::clamp(r.x, 0.0f, max_w - r.w);
    r.y = std::clamp(r.y, 0.0f, max_h - r.h);
    return r;
}

void draw_framed_panel(DrawList& list, Rect rect, const Theme& theme, ColorToken accent, float alpha_scale,
                       const char* role) {
    const float bw = theme.shape.border_width;
    const float bar = theme.shape.accent_bar_width;
    list.fill_rect(rect, ColorToken::SurfacePanel, alpha_scale, role);
    list.outline_rect(rect, bw, ColorToken::BorderDefault, alpha_scale, role);
    if (bar > 0.0f) {
        const float bar_w = std::min(bar, rect.w);
        list.fill_rect(Rect{rect.x, rect.y, bar_w, rect.h}, accent, alpha_scale, role);
    }
}

void draw_clipped_text(DrawList& list, Rect box, const std::string& text, float font_size, bool bold,
                       bool shadow, ColorToken token, float alpha_scale, const TextMeasurer& measurer,
                       const char* role) {
    if (text.empty() || box.w <= 0.0f || box.h <= 0.0f) return;
    const std::string fitted = fit_text_utf8(text, box.w, font_size, bold, measurer);
    if (!fitted.empty()) {
        list.text_run(box, fitted, font_size, bold, shadow, token, alpha_scale, role);
    }
}

float text_width(const TextMeasurer& measurer, const std::string& text, float font_size, bool bold = false) {
    return measurer.measure(text, font_size, bold).width;
}

bool overlaps_any_rect(const Rect& r, const std::vector<Rect>& rects) noexcept {
    for (const Rect& other : rects) {
        if (r.intersects(other)) return true;
    }
    return false;
}

bool shift_below_obstacles(Rect& r, const SafeZones& zones, const std::vector<Rect>& occ, float vw, float vh,
                           float gap, bool check_zones, float max_bottom) {
    for (int iter = 0; iter < 8; ++iter) {
        float push_y = r.y;
        bool hit = false;
        if (check_zones) {
            for (const SafeZone& z : zones.zones) {
                const Rect zr = z.to_layout_rect(vw, vh);
                if (r.intersects(zr)) {
                    push_y = std::max(push_y, zr.bottom() + gap);
                    hit = true;
                }
            }
        }
        for (const Rect& o : occ) {
            if (r.intersects(o)) {
                push_y = std::max(push_y, o.bottom() + gap);
                hit = true;
            }
        }
        if (!hit) return r.bottom() <= max_bottom + 0.01f;
        r.y = push_y;
        if (r.bottom() > max_bottom + 0.01f) return false;
    }
    if (check_zones && zones.overlaps_any(r, vw, vh)) return false;
    return !overlaps_any_rect(r, occ) && r.bottom() <= max_bottom + 0.01f;
}

} // namespace

TextMetrics TextMeasurer::measure(const std::string& text, float font_size, bool bold) const {
    if (fn) return fn(text, font_size, bold, user_data);
    const std::size_t cps = utf8_codepoint_count(text);
    const float char_w = font_size * kDefaultGlyphAspect * (bold ? 1.04f : 1.0f);
    return TextMetrics{static_cast<float>(cps) * char_w, font_size};
}

std::size_t utf8_codepoint_count(const std::string& text) {
    std::size_t count = 0;
    std::size_t pos = 0;
    while (pos < text.size()) {
        pos = utf8_next(text, pos);
        ++count;
    }
    return count;
}

std::string fit_text_utf8(const std::string& text, float max_width, float font_size, bool bold,
                          const TextMeasurer& measurer) {
    if (text.empty() || max_width <= 0.0f) return {};
    if (measurer.measure(text, font_size, bold).width <= max_width + 0.01f) return text;

    const std::string ellipsis = "...";
    const float ellipsis_w = measurer.measure(ellipsis, font_size, bold).width;
    if (ellipsis_w > max_width + 0.01f) {
        return {};
    }

    std::size_t best_end = 0;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t next = utf8_next(text, pos);
        const std::string candidate = text.substr(0, next) + ellipsis;
        if (measurer.measure(candidate, font_size, bold).width <= max_width + 0.01f) {
            best_end = next;
            pos = next;
        } else {
            break;
        }
    }
    return text.substr(0, best_end) + ellipsis;
}

std::string mask_chat_input_text(const ChatOverlayState& chat, bool& out_secret_cmd, std::size_t& out_mask_start) {
    out_secret_cmd = false;
    out_mask_start = 0u;
    if (chat.mask_input) {
        return std::string(utf8_codepoint_count(chat.input_text), '*');
    }
    if (!chat.input_text.empty() && chat.input_text[0] == '/') {
        auto starts_ci = [&](std::string_view prefix) {
            if (chat.input_text.size() < prefix.size()) return false;
            for (std::size_t i = 0u; i < prefix.size(); ++i) {
                const unsigned char a = static_cast<unsigned char>(chat.input_text[i]);
                const unsigned char b = static_cast<unsigned char>(prefix[i]);
                if (std::tolower(a) != std::tolower(b)) return false;
            }
            return true;
        };
        std::size_t cmd_len = 0u;
        if (starts_ci("/password ")) cmd_len = 10u;
        else if (starts_ci("/pass ")) cmd_len = 6u;
        if (cmd_len > 0u) {
            out_secret_cmd = true;
            out_mask_start = cmd_len;
            const std::string arg = chat.input_text.substr(cmd_len);
            return chat.input_text.substr(0u, cmd_len) + std::string(utf8_codepoint_count(arg), '*');
        }
    }
    return chat.input_text;
}

DrawList build_overlay_draw_list(const OverlayFrameState& raw_state, const Theme& theme,
                                 const TextMeasurer& measurer, const StringCatalog* strings) {
    const StringCatalog& tr = strings ? *strings : default_english_catalog();
    const bool upper = theme.typography.uppercase_labels;
    const OverlayFrameState state =
        sanitize_overlay_frame(raw_state, PrivacyOptions{raw_state.hide_room_codes, false});
    DrawList list;
    list.screen_w = state.screen_w > 0 ? state.screen_w : 1280;
    list.screen_h = state.screen_h > 0 ? state.screen_h : 720;
    list.ui_scale = ui_scale_factor(list.screen_w, list.screen_h, state.ui_scale_percent);
    list.layout_w = static_cast<float>(list.screen_w) / list.ui_scale;
    list.layout_h = static_cast<float>(list.screen_h) / list.ui_scale;
    if (state.game_menu_open) return list;

    const float vw = list.layout_w;
    const float vh = list.layout_h;
    const float pad = theme.shape.padding;
    const float gap = theme.shape.spacing;
    const float bw = theme.shape.border_width;
    const bool reduced_motion = state.accessibility.reduced_motion || is_reduced_motion_theme(theme);
    const bool force_bold = theme.typography.bold_text || state.accessibility.bold_text;
    const bool focus_ring = state.accessibility.high_visibility_focus || (bw >= 2.0f);
    const bool opaque_surfaces = state.accessibility.high_visibility_focus ||
                                 (theme.color(ColorToken::SurfacePanel).a == 255u &&
                                  theme.color(ColorToken::SurfaceCard).a == 255u &&
                                  theme.color(ColorToken::SurfaceHeader).a == 255u &&
                                  theme.color(ColorToken::SurfaceInput).a == 255u);
    const float a11y_text_scale = std::clamp(state.accessibility.text_scale, 0.75f, 2.0f);
    struct ForceBoldMeasurerCtx {
        const TextMeasurer* base = nullptr;
    };
    auto force_bold_fn = [](const std::string& text, float font_size, bool, void* ud) -> TextMetrics {
        return static_cast<const ForceBoldMeasurerCtx*>(ud)->base->measure(text, font_size, true);
    };
    ForceBoldMeasurerCtx fb_ctx{&measurer};
    const TextMeasurer eff_measurer = force_bold ? TextMeasurer{force_bold_fn, &fb_ctx} : measurer;
    auto draw_text_a11y = [&](DrawList& out_list, Rect box, const std::string& text, float font_size, bool bold,
                              bool shadow, ColorToken token, float alpha_scale, const TextMeasurer&,
                              const char* role) {
        draw_clipped_text(out_list, box, text, font_size, bold || force_bold, shadow, token, alpha_scale,
                          eff_measurer, role);
    };
    auto format_row_pill = [&](const MenuRow& row) -> std::string {
        std::string pill;
        if (row.confirming) {
            pill = tr.get(str_id::kMenuConfirmPill);
        } else if (!row.value_text.empty()) {
            const bool mark_risky = row.risky || row.tone == MenuRowTone::Danger;
            pill = mark_risky ? tr.format(str_id::kMenuRiskyValue, {{"value", row.value_text}})
                              : row.value_text;
        } else if (row.risky || row.tone == MenuRowTone::Danger) {
            pill = tr.get(str_id::kMenuRiskyBadge);
        }
        if (row.disabled) {
            const std::string unavail = tr.get(str_id::kMenuDisabledBadge);
            pill = pill.empty() ? unavail
                                : tr.format(str_id::kStatusJoin, {{"left", pill}, {"right", unavail}});
        }
        return pill.empty() ? pill : apply_text_case(pill, upper);
    };
    const float body_sz = std::max(10.0f, theme.typography.base_size * theme.typography.scale * a11y_text_scale);
    const float small_sz = std::max(9.0f, body_sz * 0.84f);
    const float tiny_sz = std::max(8.0f, body_sz * 0.72f);
    const float title_sz = std::max(11.0f, body_sz * 1.12f);
    const float line_h = std::max(body_sz + 2.0f, body_sz * theme.typography.line_height);
    const float small_lh = std::max(small_sz + 2.0f, small_sz * theme.typography.line_height);
    const float title_lh = std::max(title_sz + 2.0f, title_sz * theme.typography.line_height);
    const float pulse = reduced_motion ? 1.0f : pulse_wave(state.time_sec, theme.motion.pulse_period_ms);
    const float modal_t = reduced_motion ? 1.0f : modal_ease(state.modal_open_sec, theme.motion.modal_enter_ms);

    ModeHudPanel panel = state.mode_panel;
    int fps = state.fps;
    std::string status = state.status_line;
    std::vector<HudToast> toasts = state.toasts;
    std::vector<std::string> roster = state.roster_lines;
    const ChatOverlayState& chat = state.chat_overlay;
    const QuickMenuOverlayState& qmenu = state.quick_menu;

    if (panel.photo_mode) {
        fps = 0;
        status.clear();
        toasts.clear();
        roster.clear();
        const bool keep_alert = panel.center_alert_persist_in_photo_mode && !panel.center_alert.empty();
        if (!keep_alert) {
            panel.visible = false;
            panel.center_alert.clear();
        } else {
            panel.visible = true;
            panel.title.clear();
            panel.subtitle.clear();
            panel.role_banner.clear();
            panel.scoreboard_lines.clear();
            panel.progress_fraction = -1.0f;
        }
        panel.show_radar = false;
        panel.crosshair = 0;
        panel.hotkey_strip.clear();
    }

    const bool has_radial_wheel = state.radial_wheel.open && !state.radial_wheel.items.empty();
    const bool has_wheel = !has_radial_wheel && qmenu.emote_wheel.open && !qmenu.emote_wheel.labels.empty();
    const bool has_menu = qmenu.open && (!qmenu.rows.empty() || !qmenu.items.empty());
    const bool has_rules_popup = state.rules_popup.visible && !state.rules_popup.rows.empty() && !has_menu &&
                                 !has_wheel && !has_radial_wheel && !chat.open && !panel.photo_mode;
    bool has_custom_panels = false;
    for (const CustomHudPanel& cp : state.custom_panels) {
        const bool allowed = cp.visible && (!panel.photo_mode || cp.persist_in_photo_mode);
        const bool non_empty =
            !cp.title.empty() || !cp.subtitle.empty() || cp.progress_fraction >= 0.0f || !cp.rows.empty();
        if (allowed && non_empty) {
            has_custom_panels = true;
            break;
        }
    }
    const bool has_theme_preview = state.theme_preview.visible;
    if (fps <= 0 && status.empty() && toasts.empty() && roster.empty() && !panel.visible && !chat.open &&
        !has_menu && !has_wheel && !has_radial_wheel && !has_rules_popup && !has_custom_panels && !has_theme_preview) {
        return list;
    }

    Rect qmenu_drawn_rect{};
    bool qmenu_drawn = false;

    const ColorToken accent = panel.visible ? accent_color_token(panel.accent) : ColorToken::AccentLime;
    const float br_reserved = state.safe_zones.bottom_right_reserved_w(vw);
    const float bl_clear_y = state.safe_zones.bottom_left_clearance_y(vh);

    // Pre-compute top-right mode card dimensions so top-left pills and toasts avoid collision.
    float right_card_w = 0.0f;
    float right_card_h = 0.0f;
    const std::string mode_title = apply_text_case(panel.title, upper);
    const std::string mode_role = apply_text_case(panel.role_banner, upper);
    const bool has_mode_card = panel.visible && !mode_title.empty();
    const bool has_bar = has_mode_card && panel.progress_fraction >= 0.0f;
    const bool has_board = has_mode_card && !panel.scoreboard_lines.empty();
    if (has_mode_card) {
        float max_tw = text_width(eff_measurer, mode_title, title_sz, true);
        if (!panel.subtitle.empty()) max_tw = std::max(max_tw, text_width(eff_measurer, panel.subtitle, body_sz));
        if (!mode_role.empty()) {
            max_tw = std::max(max_tw, text_width(eff_measurer, mode_role, body_sz, true));
        }
        if (has_bar) {
            max_tw = std::max(max_tw, text_width(eff_measurer, panel.progress_label, small_sz, true) + pad * 2.0f);
        }
        for (const std::string& line : panel.scoreboard_lines) {
            max_tw = std::max(max_tw, text_width(eff_measurer, line, small_sz));
        }
        const float mc_max_w = std::max(0.0f, std::min(360.0f, vw - kEdgeMargin * 2.0f));
        const float mc_min_w = std::min(196.0f, mc_max_w);
        right_card_w = std::clamp(max_tw + pad * 2.0f + theme.shape.accent_bar_width + 6.0f, mc_min_w, mc_max_w);
        const float hdr_h = title_lh + pad * 0.7f;
        const float body_h = (panel.subtitle.empty() ? 0.0f : line_h) +
                             (mode_role.empty() ? 0.0f : line_h) +
                             (has_bar ? (small_lh + 10.0f) : 0.0f) +
                             (has_board ? (gap + static_cast<float>(panel.scoreboard_lines.size()) * small_lh) : 0.0f);
        right_card_h = std::min(vh - kEdgeMargin * 2.0f, hdr_h + body_h + pad * 1.1f);
    }
    const float left_max_w = has_mode_card ? std::max(180.0f, vw - right_card_w - kEdgeMargin * 2.0f - gap)
                                           : std::max(220.0f, vw - kEdgeMargin * 2.0f);

    // 1. Top-left FPS pill and session status pill.
    std::vector<Rect> hud_occupied;
    hud_occupied.reserve(16u);
    float cur_x = kEdgeMargin;
    float top_row_bottom = kEdgeMargin;
    float status_right = kEdgeMargin;
    if (fps > 0) {
        const std::string fps_text =
            apply_text_case(tr.format(str_id::kHudFps, {{"fps", std::to_string(fps)}}), upper);
        const std::string fps_max_text = apply_text_case(tr.format(str_id::kHudFps, {{"fps", "999"}}), upper);
        const float fps_w = std::min(left_max_w, std::max(text_width(eff_measurer, fps_max_text, small_sz, true),
                                                          text_width(eff_measurer, fps_text, small_sz, true)) +
                                                     pad * 2.0f);
        const float fps_h = small_lh + pad * 0.8f;
        Rect fps_rect = clamp_rect(Rect{cur_x, kEdgeMargin, fps_w, fps_h}, vw, vh);
        if (shift_below_obstacles(fps_rect, state.safe_zones, hud_occupied, vw, vh, gap * 0.75f, true,
                                  vh - kEdgeMargin)) {
            draw_framed_panel(list, fps_rect, theme, ColorToken::BorderDefault, 1.0f, "fps");
            draw_text_a11y(list,
                              Rect{fps_rect.x + pad, fps_rect.y + pad * 0.4f, std::max(0.0f, fps_rect.w - pad * 1.6f),
                                   small_lh},
                              fps_text, small_sz, true, true, ColorToken::TextPrimary, 1.0f, measurer, "fps");
            hud_occupied.push_back(fps_rect);
            cur_x = fps_rect.right() + gap * 0.75f;
            status_right = fps_rect.right();
            top_row_bottom = std::max(top_row_bottom, fps_rect.bottom());
        }
    }
    if (!status.empty()) {
        const float dot_r = std::max(3.0f, small_sz * 0.30f);
        const float dot_space = dot_r * 2.0f + gap;
        const float avail = std::max(60.0f, left_max_w - (cur_x - kEdgeMargin));
        const float wanted = text_width(eff_measurer, status, small_sz, true) + pad * 2.0f + dot_space;
        const float sw = std::min(avail, wanted);
        const float sh = small_lh + pad * 0.8f;
        Rect srect = clamp_rect(Rect{cur_x, kEdgeMargin, sw, sh}, vw, vh);
        if (shift_below_obstacles(srect, state.safe_zones, hud_occupied, vw, vh, gap * 0.75f, true,
                                  vh - kEdgeMargin)) {
            const ColorToken dot_tok = status_state_color_token(state.status_state);
            draw_framed_panel(list, srect, theme, dot_tok, 1.0f, "status");
            const float dot_cx = srect.x + pad + dot_r;
            const float dot_cy = srect.y + srect.h * 0.5f;
            if (state.status_state == StatusState::Connected) {
                list.fill_circle(dot_cx, dot_cy, dot_r * 1.45f, 14, dot_tok, 0.28f * pulse, "status");
                list.fill_circle(dot_cx, dot_cy, dot_r, 14, dot_tok, 1.0f, "status");
            } else if (state.status_state == StatusState::Connecting) {
                list.outline_circle(dot_cx, dot_cy, dot_r * 1.3f, std::max(1.2f, bw), 14, dot_tok, pulse, "status");
                list.fill_circle(dot_cx, dot_cy, dot_r * 0.45f, 10, dot_tok, 1.0f, "status");
            } else if (state.status_state == StatusState::Problem) {
                const float tri_r = dot_r * 1.25f;
                list.triangle(dot_cx, dot_cy - tri_r, dot_cx - tri_r, dot_cy + tri_r * 0.85f, dot_cx + tri_r,
                              dot_cy + tri_r * 0.85f, dot_tok, 1.0f, "status");
            } else {
                list.outline_circle(dot_cx, dot_cy, dot_r, std::max(1.2f, bw), 14, dot_tok, 1.0f, "status");
            }
            const float tx = dot_cx + dot_r + gap * 0.75f;
            draw_text_a11y(list,
                              Rect{tx, srect.y + pad * 0.4f, std::max(0.0f, srect.right() - tx - pad * 0.8f), small_lh},
                              status, small_sz, true, true, dot_tok, 1.0f, measurer, "status");
            hud_occupied.push_back(srect);
            status_right = std::max(status_right, srect.right());
            top_row_bottom = std::max(top_row_bottom, srect.bottom());
        }
    }
    float feed_y = (top_row_bottom > kEdgeMargin) ? (top_row_bottom + gap * 0.75f) : kEdgeMargin;

    // Pre-compute chat box bounds so the radar lifts above it when open.
    const float chat_right_limit = std::max(kEdgeMargin + 220.0f, vw - br_reserved - gap);
    const float chat_avail_w = std::max(220.0f, chat_right_limit - kEdgeMargin);
    const float chat_w = std::clamp(chat_avail_w, 220.0f, 820.0f);
    const float chat_hdr_h = small_lh + pad * 0.7f;
    const float chat_in_h = body_sz + pad * 0.9f;
    const bool has_chips = chat.open && !chat.mask_input && !chat.autocomplete_matches.empty();
    const float chips_h = has_chips ? (small_lh + 8.0f) : 0.0f;
    const float hint_h = small_lh + 4.0f;
    const std::size_t log_rows = std::clamp<std::size_t>(chat.recent_lines.size(), 1u, 6u);
    const float chat_h_raw = chat_hdr_h + static_cast<float>(log_rows) * small_lh + chat_in_h + chips_h + hint_h +
                             pad * 1.4f;
    float chat_h = std::min(chat_h_raw, std::max(110.0f, vh - kEdgeMargin * 2.0f));
    float chat_top = std::max(kEdgeMargin, vh - chat_h - kEdgeMargin);
    if (chat.open && top_row_bottom > kEdgeMargin && chat_top < top_row_bottom + gap) {
        const float max_below_top = vh - kEdgeMargin - (top_row_bottom + gap);
        if (max_below_top >= 60.0f) {
            chat_h = std::min(chat_h, max_below_top);
            chat_top = std::max(top_row_bottom + gap, vh - chat_h - kEdgeMargin);
        }
    }

    // Compute radar placement above bottom-left safe zone, hotkey strip, and chat when open.
    const bool will_draw_hotkey = panel.visible && roster.empty() && !chat.open && !has_menu && !has_wheel &&
                                  !has_radial_wheel && !panel.hotkey_strip.empty();
    const float hotkey_top_y = vh - (small_lh + pad * 0.8f) - kEdgeMargin;
    const float r_size = std::clamp(vh * 0.165f, 124.0f, 200.0f);
    const float r_footer_h = small_lh + 6.0f;
    const float r_total_h = r_size + r_footer_h;
    const float radar_below_y =
        chat.open ? std::min(chat_top, bl_clear_y) : std::min(bl_clear_y, will_draw_hotkey ? hotkey_top_y : vh);
    const float ry0 = radar_top(radar_below_y, r_total_h);
    const float card_left_edge = vw - kEdgeMargin - right_card_w;
    const float card_bottom_edge = kEdgeMargin + right_card_h;
    const bool radar_fits_v = ry0 >= feed_y + static_cast<float>(kMessageRoom) && ry0 >= kEdgeMargin;
    const bool radar_clear_card = !has_mode_card || !card_reaches_radar(card_left_edge, card_bottom_edge,
                                                                        kEdgeMargin + r_size, ry0);
    const bool radar_drawn = radar_shown(panel, qmenu) && radar_fits_v && radar_clear_card &&
                             !state.safe_zones.overlaps_any(Rect{kEdgeMargin, ry0, r_size, r_total_h}, vw, vh);

    // Toast feed below status pill (always keeps the newest up to 6 active messages).
    float toast_max_y = chat.open ? std::min(chat_top - gap, vh * 0.56f) : (vh - 56.0f);
    if (radar_drawn) toast_max_y = std::min(toast_max_y, ry0 - gap * 0.75f);
    std::vector<std::size_t> active_toasts;
    active_toasts.reserve(toasts.size());
    for (std::size_t i = 0; i < toasts.size(); ++i) {
        const float dur = toasts[i].duration_sec > 0.01f ? toasts[i].duration_sec : 10.0f;
        if (dur - toasts[i].age_sec > 0.0f) active_toasts.push_back(i);
    }
    const std::size_t toast_start = active_toasts.size() > 6u ? (active_toasts.size() - 6u) : 0u;
    for (std::size_t ti = toast_start; ti < active_toasts.size(); ++ti) {
        const HudToast& toast = toasts[active_toasts[ti]];
        const float dur = toast.duration_sec > 0.01f ? toast.duration_sec : 10.0f;
        const float remaining = dur - toast.age_sec;
        const float enter_s = reduced_motion ? 0.0f : (theme.motion.toast_enter_ms * 0.001f);
        const float exit_s = reduced_motion ? 0.0f : (theme.motion.toast_exit_ms * 0.001f);
        const float in_t = enter_s > 0.0f ? ease_out_cubic(toast.age_sec / enter_s) : 1.0f;
        const float out_t = exit_s > 0.0f ? std::clamp(remaining / exit_s, 0.0f, 1.0f) : 1.0f;
        const float alpha = std::min(in_t, out_t);
        const float life_frac = std::clamp(remaining / dur, 0.0f, 1.0f);
        const ColorToken tok = message_color_token(toast.kind);
        const std::string toast_text = format_hud_message(toast, tr, upper);
        const float tw = std::min(left_max_w, text_width(eff_measurer, toast_text, small_sz) + pad * 2.0f + 6.0f);
        const float th = small_lh + pad * 0.6f;
        if (feed_y + th > toast_max_y) break;
        const float slide = (enter_s > 0.0f ? (1.0f - in_t) * -10.0f : 0.0f);
        Rect trect = clamp_rect(Rect{kEdgeMargin + slide, feed_y, tw, th}, vw, vh);
        if (!shift_below_obstacles(trect, state.safe_zones, hud_occupied, vw, vh, 4.0f, true, toast_max_y)) {
            break;
        }
        feed_y = trect.y;
        list.fill_rect(trect, ColorToken::SurfaceCard, alpha, "toast");
        list.outline_rect(trect, bw, ColorToken::BorderSubtle, alpha, "toast");
        list.fill_rect(Rect{trect.x, trect.y, std::min(3.0f, trect.w), trect.h}, tok, alpha, "toast");
        if (!reduced_motion) {
            list.fill_rect(Rect{trect.x, trect.bottom() - 2.0f, trect.w * life_frac, 2.0f}, tok, 0.72f * alpha,
                           "toast");
        }
        draw_text_a11y(list,
                          Rect{trect.x + pad * 0.85f + 3.0f, trect.y + pad * 0.3f,
                               std::max(0.0f, trect.w - pad * 1.6f - 3.0f), small_lh},
                          toast_text, small_sz, false, true, tok, alpha, measurer, "toast");
        hud_occupied.push_back(trect);
        feed_y += th + 4.0f;
    }

    // 2. Top-right mode card.
    Rect mode_card_rect{};
    bool mode_card_drawn = false;
    if (has_mode_card) {
        const float mx = std::max(kEdgeMargin, vw - kEdgeMargin - right_card_w);
        const bool overlaps_chat_x = chat.open && mx < kEdgeMargin + chat_w + gap;
        const float mc_max_bottom = overlaps_chat_x ? (chat_top - gap) : (vh - kEdgeMargin);
        float mc_h = right_card_h;
        if (overlaps_chat_x) {
            mc_h = std::min(mc_h, std::max(0.0f, mc_max_bottom - kEdgeMargin));
        }
        const float hdr_h = title_lh + pad * 0.7f;
        Rect candidate = clamp_rect(Rect{mx, kEdgeMargin, right_card_w, mc_h}, vw, vh);
        if (mc_h >= title_lh + pad * 1.2f &&
            shift_below_obstacles(candidate, state.safe_zones, hud_occupied, vw, vh, gap, true, mc_max_bottom)) {
            mode_card_rect = candidate;
            mode_card_drawn = true;
            hud_occupied.push_back(mode_card_rect);
            draw_framed_panel(list, mode_card_rect, theme, accent, 1.0f, "mode_card");
            list.fill_rect(Rect{mode_card_rect.x + theme.shape.accent_bar_width, mode_card_rect.y + bw,
                                std::max(0.0f, mode_card_rect.w - theme.shape.accent_bar_width - bw), hdr_h},
                           ColorToken::SurfaceHeader, 1.0f, "mode_card");
            list.line(mode_card_rect.x, mode_card_rect.y + hdr_h, mode_card_rect.right(), mode_card_rect.y + hdr_h, bw,
                      ColorToken::BorderSubtle, 1.0f, "mode_card");

            const float inner_x = mode_card_rect.x + pad + theme.shape.accent_bar_width * 0.5f;
            const float inner_w = std::max(40.0f, mode_card_rect.right() - inner_x - pad);
            draw_text_a11y(list, Rect{inner_x, mode_card_rect.y + pad * 0.35f, inner_w, title_lh}, mode_title,
                              title_sz, true, true, accent, 1.0f, measurer, "mode_card");

            float cy = mode_card_rect.y + hdr_h + pad * 0.5f;
            if (!panel.subtitle.empty() && cy + line_h <= mode_card_rect.bottom()) {
                draw_text_a11y(list, Rect{inner_x, cy, inner_w, line_h}, panel.subtitle, body_sz, false, true,
                                  ColorToken::TextPrimary, 1.0f, measurer, "mode_card");
                cy += line_h;
            }
            if (!mode_role.empty() && cy + line_h <= mode_card_rect.bottom()) {
                draw_text_a11y(list, Rect{inner_x, cy, inner_w, line_h}, mode_role, body_sz, true, true,
                                  accent, 1.0f, measurer, "mode_card");
                cy += line_h;
            }
            if (has_bar && cy + small_lh + 6.0f <= mode_card_rect.bottom()) {
                const float bh = small_lh + 4.0f;
                const Rect track{inner_x, cy + 2.0f, inner_w, bh};
                const float frac = std::clamp(panel.progress_fraction, 0.0f, 1.0f);
                list.fill_rect(track, ColorToken::SurfaceInput, 1.0f, "mode_card");
                if (frac > 0.005f) {
                    list.fill_rect(Rect{track.x, track.y, track.w * frac, track.h}, accent, 0.85f, "mode_card");
                }
                list.outline_rect(track, bw, ColorToken::BorderDefault, 1.0f, "mode_card");
                if (!panel.progress_label.empty()) {
                    const float raw_lw = text_width(eff_measurer, panel.progress_label, small_sz, true);
                    const float lbl_w = std::min(track.w - bw * 2.0f - 4.0f, raw_lw + 12.0f);
                    const float pill_x = track.x + std::max(bw + 2.0f, (track.w - lbl_w) * 0.5f);
                    const float pill_h = std::max(0.0f, track.h - bw * 2.0f);
                    list.fill_rect(Rect{pill_x, track.y + bw, std::max(0.0f, lbl_w), pill_h},
                                   ColorToken::SurfaceCard, opaque_surfaces ? 1.0f : 0.92f, "mode_card");
                    const float text_box_w = std::max(0.0f, lbl_w - 8.0f);
                    const float text_x = pill_x + std::max(4.0f, (lbl_w - std::min(raw_lw, text_box_w)) * 0.5f);
                    const float text_y = track.y + (track.h - small_sz * 0.875f) * 0.5f;
                    draw_text_a11y(list, Rect{text_x, text_y, text_box_w, small_lh},
                                      panel.progress_label, small_sz, true, true, ColorToken::TextPrimary, 1.0f,
                                      measurer, "mode_card");
                }
                cy += bh + 8.0f;
            }
            if (has_board) {
                list.line(inner_x, cy, inner_x + inner_w, cy, bw, ColorToken::BorderSubtle, 1.0f, "mode_card");
                cy += gap * 0.75f;
                for (std::size_t idx = 0; idx < panel.scoreboard_lines.size(); ++idx) {
                    if (cy + small_lh > mode_card_rect.bottom()) break;
                    const bool is_local = static_cast<int>(idx) == panel.local_rank_index;
                    if (is_local) {
                        list.fill_rect(Rect{mode_card_rect.x + bw + 2.0f, cy - 1.0f,
                                            std::max(0.0f, mode_card_rect.w - bw * 2.0f - 4.0f), small_lh},
                                       ColorToken::SelectionFill, 1.0f, "mode_card");
                    }
                    ColorToken row_tok = ColorToken::TextPrimary;
                    const std::string& sline = panel.scoreboard_lines[idx];
                    if (idx == 0u) row_tok = ColorToken::AccentGold;
                    else if (is_local) row_tok = accent;
                    else if (idx == 1u || idx == 2u) row_tok = ColorToken::TextSecondary;
                    draw_text_a11y(list, Rect{inner_x, cy, inner_w, small_lh}, sline, small_sz, is_local, true,
                                      row_tok, 1.0f, measurer, "mode_card");
                    cy += small_lh;
                }
            }
        }
    }

    // 3. Left compass radar.
    if (radar_drawn) {
        const Rect rrect = clamp_rect(Rect{kEdgeMargin, ry0, r_size, r_total_h}, vw, vh);
        if (!overlaps_any_rect(rrect, hud_occupied)) {
            hud_occupied.push_back(rrect);
            const float rcx = rrect.x + r_size * 0.5f;
            const float rcy = rrect.y + r_size * 0.5f;
            const float rad = r_size * 0.42f;
            list.fill_rect(rrect, ColorToken::SurfaceCard, 1.0f, "radar");
            list.outline_rect(rrect, bw, ColorToken::BorderDefault, 1.0f, "radar");
            list.fill_rect(Rect{rrect.x, rrect.y, rrect.w, std::min(theme.shape.accent_bar_width, rrect.h)}, accent,
                           1.0f, "radar");
            list.fill_circle(rcx, rcy, rad, 32, ColorToken::SurfaceInput, opaque_surfaces ? 1.0f : 0.85f, "radar");
            // Forward 90-degree view cone.
            const int cone_segs = 6;
            for (int s = 0; s < cone_segs; ++s) {
                const float a0 = -kPi * 0.75f + (kPi * 0.5f) * (static_cast<float>(s) / static_cast<float>(cone_segs));
                const float a1 =
                    -kPi * 0.75f + (kPi * 0.5f) * (static_cast<float>(s + 1) / static_cast<float>(cone_segs));
                list.triangle(rcx, rcy, rcx + std::cos(a0) * rad, rcy + std::sin(a0) * rad, rcx + std::cos(a1) * rad,
                              rcy + std::sin(a1) * rad, accent, 0.14f, "radar");
            }
            list.outline_circle(rcx, rcy, rad, bw, 32, accent, 0.65f, "radar");
            list.outline_circle(rcx, rcy, rad * 0.52f, bw, 24, ColorToken::BorderSubtle, 0.7f, "radar");
            list.line(rcx - rad + 2.0f, rcy, rcx + rad - 2.0f, rcy, 1.0f, ColorToken::BorderSubtle, 0.65f, "radar");
            list.line(rcx, rcy - rad + 2.0f, rcx, rcy + rad - 2.0f, 1.0f, ColorToken::BorderSubtle, 0.65f, "radar");
            draw_text_a11y(list, Rect{rcx - 6.0f, rrect.y + 4.0f, 12.0f, tiny_sz + 2.0f}, "^", tiny_sz, true, true,
                              accent, 1.0f, measurer, "radar");
            const std::string range_text =
                apply_text_case(tr.format(str_id::kHudRadarRange, {{"meters", "24"}}), upper);
            const float range_max_w = std::max(0.0f, r_size * 0.44f - 4.0f);
            const float range_w =
                std::min(range_max_w, std::max(26.0f, text_width(eff_measurer, range_text, tiny_sz, false) + 4.0f));
            draw_text_a11y(list, Rect{rrect.right() - range_w - 4.0f, rrect.y + 4.0f, range_w, tiny_sz + 2.0f},
                              range_text, tiny_sz, false, true, ColorToken::TextSecondary, 1.0f, measurer, "radar");

            // Local player heading arrow.
            const float lp = std::clamp(body_sz * 0.48f, 5.0f, 8.0f);
            const float hx = panel.radar_heading_x;
            const float hy = panel.radar_heading_y;
            list.triangle(rcx + hx * lp * 1.25f, rcy - hy * lp * 1.25f,
                          rcx + (-hx * 0.85f - hy * 0.85f) * lp, rcy + (hy * 0.85f - hx * 0.85f) * lp,
                          rcx + (-hx * 0.85f + hy * 0.85f) * lp, rcy + (hy * 0.85f + hx * 0.85f) * lp,
                          ColorToken::AccentLime, 1.0f, "radar");

            const float blip_ellipsis_w = text_width(eff_measurer, "...", tiny_sz, true);
            for (const RadarBlip& blip : panel.radar_blips) {
                const float bx_rel = std::clamp(blip.rel_x, -1.0f, 1.0f);
                const float by_rel = std::clamp(blip.rel_y, -1.0f, 1.0f);
                const float bx = rcx + bx_rel * rad;
                const float by = rcy - by_rel * rad;
                const RadarBlipKind kind = blip.effective_kind();
                const ColorToken btok = radar_blip_color_token(kind);
                const float br =
                    (kind == RadarBlipKind::Ping || kind == RadarBlipKind::Seeker) ? (lp * 0.85f) : (lp * 0.65f);
                if (kind == RadarBlipKind::Ping || kind == RadarBlipKind::Seeker) {
                    list.outline_circle(bx, by, br * (1.4f + 0.35f * pulse), bw, 16, btok, 0.8f * pulse, "radar");
                }
                if (kind == RadarBlipKind::Ping) {
                    list.triangle(bx, by - br * 1.1f, bx + br * 1.1f, by, bx, by + br * 1.1f, btok, 1.0f, "radar");
                    list.triangle(bx, by - br * 1.1f, bx, by + br * 1.1f, bx - br * 1.1f, by, btok, 1.0f, "radar");
                } else if (kind == RadarBlipKind::Seeker) {
                    list.triangle(bx, by - br * 1.2f, bx - br * 1.0f, by + br * 0.85f, bx + br * 1.0f, by + br * 0.85f,
                                  btok, 1.0f, "radar");
                } else if (kind == RadarBlipKind::Objective) {
                    const Rect sq{bx - br * 0.95f, by - br * 0.95f, br * 1.9f, br * 1.9f};
                    list.fill_rect(sq, btok, 1.0f, "radar");
                    list.outline_rect(sq, 1.0f, ColorToken::TextPrimary, 0.7f, "radar");
                } else {
                    list.fill_circle(bx, by, br, 12, btok, 1.0f, "radar");
                    list.outline_circle(bx, by, br, 1.0f, 12, ColorToken::TextPrimary, 0.6f, "radar");
                }
                if (!blip.label.empty() && !blip.is_player) {
                    const float lw = std::max(0.0f, rrect.right() - (bx + br + 3.0f) - 4.0f);
                    if (lw >= std::max(tiny_sz * 2.0f, blip_ellipsis_w + 2.0f)) {
                        draw_text_a11y(list, Rect{bx + br + 3.0f, std::max(rrect.y + 10.0f, by - tiny_sz * 0.5f), lw,
                                                     tiny_sz + 2.0f},
                                          blip.label, tiny_sz, true, true, btok, 1.0f, measurer, "radar");
                    }
                }
            }

            const Rect frect{rrect.x + bw, rrect.y + r_size, std::max(0.0f, rrect.w - bw * 2.0f),
                             std::max(0.0f, r_footer_h - bw)};
            list.fill_rect(frect, ColorToken::SurfaceHeader, 1.0f, "radar");
            list.line(rrect.x, rrect.y + r_size, rrect.right(), rrect.y + r_size, bw, ColorToken::BorderSubtle, 1.0f,
                      "radar");
            const std::string foot =
                apply_text_case(panel.radar_footer.empty() ? tr.get(str_id::kHudRadarDefaultFooter)
                                                           : panel.radar_footer,
                                upper);
            draw_text_a11y(list,
                              Rect{frect.x + pad * 0.6f, frect.y + 3.0f, std::max(0.0f, frect.w - pad * 1.2f), small_lh},
                              foot, small_sz, true, true, accent, 1.0f, measurer, "radar");
        }
    }

    // 4. First-person crosshair.
    if (panel.visible && panel.crosshair > 0 && !has_menu && !chat.open && !has_radial_wheel) {
        const float cx = vw * 0.5f;
        const float cy = vh * 0.5f;
        const bool ready = panel.crosshair == 2;
        const ColorToken ctok = ready ? ColorToken::AccentGold : ColorToken::TextPrimary;
        const float cgap = ready ? 3.0f : 4.0f;
        const float clen = 6.0f;
        list.line(cx - cgap - clen, cy, cx - cgap, cy, 2.0f, ctok, 1.0f, "crosshair");
        list.line(cx + cgap, cy, cx + cgap + clen, cy, 2.0f, ctok, 1.0f, "crosshair");
        list.line(cx, cy - cgap - clen, cx, cy - cgap, 2.0f, ctok, 1.0f, "crosshair");
        list.line(cx, cy + cgap, cx, cy + cgap + clen, 2.0f, ctok, 1.0f, "crosshair");
        if (panel.crosshair_fill > 0.0f) {
            const float f = std::clamp(panel.crosshair_fill, 0.0f, 1.0f);
            list.fill_rect(Rect{cx - 18.0f, cy + 16.0f, 36.0f, 4.0f}, ColorToken::SurfaceCard,
                           opaque_surfaces ? 1.0f : 0.85f, "crosshair");
            list.fill_rect(Rect{cx - 18.0f, cy + 16.0f, 36.0f * f, 4.0f}, ctok, 1.0f, "crosshair");
        }
    }

    // 5. Urgent top-center alert banner.
    if (panel.visible && !panel.center_alert.empty()) {
        const std::string alert_text = apply_text_case(panel.center_alert, upper);
        const float a_sz = std::min(22.0f, body_sz * 1.25f);
        const float a_lh = a_sz * theme.typography.line_height;
        const float ab_max_w = std::max(0.0f, vw - kEdgeMargin * 2.0f);
        const float ab_min_w = std::min(140.0f, ab_max_w);
        const float aw = std::clamp(text_width(eff_measurer, alert_text, a_sz, true) + pad * 2.8f, ab_min_w, ab_max_w);
        const float ah = a_lh + pad * 1.0f;
        const float ax = std::max(kEdgeMargin, (vw - aw) * 0.5f);
        float ay = std::max(18.0f, vh * 0.085f);
        if (mode_card_drawn && ax + aw > mode_card_rect.x - gap) {
            ay = std::max(ay, mode_card_rect.bottom() + gap);
        }
        if (status_right > kEdgeMargin && ax < status_right + gap) {
            ay = std::max(ay, top_row_bottom + gap);
        }

        const Rect chat_reserved =
            chat.open ? clamp_rect(Rect{kEdgeMargin, chat_top, chat_w, chat_h}, vw, vh) : Rect{};
        auto alert_clear = [&](const Rect& r) noexcept {
            if (r.x < kEdgeMargin - 0.5f || r.y < kEdgeMargin - 0.5f ||
                r.right() > vw - kEdgeMargin + 0.5f || r.bottom() > vh - kEdgeMargin + 0.5f) {
                return false;
            }
            if (state.safe_zones.overlaps_any(r, vw, vh)) return false;
            if (overlaps_any_rect(r, hud_occupied)) return false;
            if (chat.open && r.intersects(chat_reserved)) return false;
            return true;
        };

        std::vector<Rect> alert_cands;
        alert_cands.push_back(clamp_rect(Rect{ax, ay, aw, ah}, vw, vh));
        if (mode_card_drawn) {
            const float mid_left = status_right > kEdgeMargin ? (status_right + gap) : kEdgeMargin;
            const float mid_right = mode_card_rect.x - gap;
            if (mid_right - mid_left >= aw) {
                const float cx = mid_left + (mid_right - mid_left - aw) * 0.5f;
                alert_cands.push_back(clamp_rect(Rect{cx, kEdgeMargin, aw, ah}, vw, vh));
                alert_cands.push_back(clamp_rect(Rect{cx, std::max(18.0f, vh * 0.085f), aw, ah}, vw, vh));
            }
            alert_cands.push_back(clamp_rect(Rect{ax, mode_card_rect.bottom() + gap, aw, ah}, vw, vh));
        }
        if (top_row_bottom > kEdgeMargin) {
            alert_cands.push_back(clamp_rect(Rect{ax, top_row_bottom + gap, aw, ah}, vw, vh));
        }
        if (chat.open) {
            alert_cands.push_back(clamp_rect(Rect{ax, std::max(kEdgeMargin, chat_top - ah - gap), aw, ah}, vw, vh));
            alert_cands.push_back(
                clamp_rect(Rect{std::max(kEdgeMargin, vw - kEdgeMargin - aw), std::max(kEdgeMargin, chat_top - ah - gap),
                                aw, ah},
                           vw, vh));
        }
        Rect shifted = clamp_rect(Rect{ax, ay, aw, ah}, vw, vh);
        std::vector<Rect> alert_occ = hud_occupied;
        if (chat.open) alert_occ.push_back(chat_reserved);
        if (shift_below_obstacles(shifted, state.safe_zones, alert_occ, vw, vh, gap, true, vh - kEdgeMargin)) {
            alert_cands.push_back(shifted);
        }

        Rect arect{};
        bool alert_placed = false;
        for (const Rect& cand : alert_cands) {
            if (alert_clear(cand)) {
                arect = cand;
                alert_placed = true;
                break;
            }
        }
        if (alert_placed) {
            hud_occupied.push_back(arect);
            draw_framed_panel(list, arect, theme, accent, 1.0f, "alert_banner");
            list.fill_rect(Rect{arect.x, arect.y, arect.w, 2.5f}, accent, pulse, "alert_banner");
            draw_text_a11y(list, Rect{arect.x + pad * 1.2f, arect.y + pad * 0.5f,
                                         std::max(0.0f, arect.w - pad * 2.4f), a_lh},
                              alert_text, a_sz, true, true, accent, 1.0f, measurer, "alert_banner");
        }
    }

    // 6. Bottom-left hotkey strip (respects bottom-right safe zone).
    float bl_stack_y = std::min(bl_clear_y, vh - kEdgeMargin);
    if (panel.visible && roster.empty() && !chat.open && !has_menu && !has_wheel && !has_radial_wheel &&
        !panel.hotkey_strip.empty()) {
        const float max_strip_w = std::max(80.0f, vw - br_reserved - kEdgeMargin - gap);
        auto fits = [&](const std::string& candidate) -> bool {
            return text_width(eff_measurer, candidate, small_sz, false) + pad * 2.0f <= max_strip_w;
        };
        std::string strip = fit_hotkeys(panel.hotkey_strip, fits);
        if (!fits(strip)) strip = fit_text_utf8(strip, std::max(40.0f, max_strip_w - pad * 2.0f), small_sz, false, measurer);
        if (!strip.empty()) {
            const float hw = std::min(max_strip_w, text_width(eff_measurer, strip, small_sz, false) + pad * 2.0f);
            const float hh = small_lh + pad * 0.8f;
            const Rect hrect = clamp_rect(Rect{kEdgeMargin, vh - hh - kEdgeMargin, hw, hh}, vw, vh);
            bool blocked_by_custom_zone = false;
            for (const SafeZone& z : state.safe_zones.zones) {
                if (z.kind != SafeZoneKind::BottomLeftHud && hrect.intersects(z.to_layout_rect(vw, vh))) {
                    blocked_by_custom_zone = true;
                    break;
                }
            }
            if (!blocked_by_custom_zone && !overlaps_any_rect(hrect, hud_occupied)) {
                hud_occupied.push_back(hrect);
                list.fill_rect(hrect, ColorToken::SurfaceCard, opaque_surfaces ? 1.0f : 0.94f, "hotkey_strip");
                list.outline_rect(hrect, bw, ColorToken::BorderDefault, opaque_surfaces ? 1.0f : 0.9f,
                                  "hotkey_strip");
                draw_text_a11y(list, Rect{hrect.x + pad, hrect.y + pad * 0.4f, std::max(0.0f, hrect.w - pad * 2.0f),
                                             small_lh},
                                  strip, small_sz, false, true, ColorToken::TextSecondary, 1.0f, measurer,
                                  "hotkey_strip");
                bl_stack_y = std::min(bl_stack_y, hrect.y - gap);
            }
        }
    }

    // 7. Centered player roster modal.
    if (!roster.empty()) {
        list.fill_rect(Rect{0.0f, 0.0f, vw, vh}, ColorToken::SurfaceScrim, modal_t, "roster");
        float max_rw = 360.0f;
        for (const std::string& line : roster) {
            max_rw = std::max(max_rw, text_width(eff_measurer, line, body_sz, false) + pad * 3.0f);
        }
        const float rw = std::min(vw - kEdgeMargin * 2.0f, max_rw);
        const float hdr_h = line_h + pad * 0.6f;
        const std::size_t vis_rows = std::min<std::size_t>(
            roster.size(), static_cast<std::size_t>(std::max<int>(2, static_cast<int>((vh - 80.0f) / line_h))));
        const float rh = std::min(vh - kEdgeMargin * 2.0f, hdr_h + static_cast<float>(vis_rows) * line_h + pad * 1.0f);
        const float rx = (vw - rw) * 0.5f;
        const float ry = (vh - rh) * 0.5f + (1.0f - modal_t) * 6.0f;
        const Rect rcard = clamp_rect(Rect{rx, ry, rw, rh}, vw, vh);
        draw_framed_panel(list, rcard, theme, accent, modal_t, "roster");
        list.push_clip(rcard, "roster");
        float cy = rcard.y + pad * 0.5f;
        const float ix = rcard.x + pad + theme.shape.accent_bar_width * 0.5f;
        const float iw = std::max(40.0f, rcard.right() - ix - pad);
        for (std::size_t idx = 0; idx < vis_rows; ++idx) {
            if (cy + line_h > rcard.bottom()) break;
            const bool is_hdr = idx == 0;
            const bool is_you = static_cast<int>(idx) == state.local_roster_index;
            if (is_hdr) {
                list.fill_rect(Rect{rcard.x + theme.shape.accent_bar_width, rcard.y + bw,
                                    std::max(0.0f, rcard.w - theme.shape.accent_bar_width - bw), hdr_h},
                               ColorToken::SurfaceHeader, modal_t, "roster");
                draw_text_a11y(list, Rect{ix, cy, iw, line_h}, roster[idx], body_sz, true, true, accent, modal_t,
                                  measurer, "roster");
                cy += hdr_h;
                continue;
            }
            if (is_you) {
                list.fill_rect(Rect{rcard.x + bw + 2.0f, cy - 1.0f,
                                    std::max(0.0f, rcard.w - bw * 2.0f - 4.0f), line_h},
                               ColorToken::SelectionFill, modal_t, "roster");
                list.fill_rect(Rect{rcard.x + bw + 2.0f, cy - 1.0f, 3.0f, line_h}, ColorToken::SelectionIndicator,
                               modal_t, "roster");
            } else if (idx % 2 == 0) {
                list.fill_rect(Rect{rcard.x + bw + 2.0f, cy - 1.0f,
                                    std::max(0.0f, rcard.w - bw * 2.0f - 4.0f), line_h},
                               ColorToken::SurfaceRowAlt, modal_t, "roster");
            }
            draw_text_a11y(list, Rect{ix, cy, iw, line_h}, roster[idx], body_sz, is_you, true,
                              ColorToken::TextPrimary, modal_t, measurer, "roster");
            cy += line_h;
        }
        list.pop_clip();
    }

    // 8. Bottom-left chat and slash-command console.
    if (chat.open) {
        const float cy0 = chat_top + (1.0f - modal_t) * 6.0f;
        const Rect crect = clamp_rect(Rect{kEdgeMargin, cy0, chat_w, chat_h}, vw, vh);
        hud_occupied.push_back(crect);
        const bool is_pw = chat.mask_input;
        const bool is_cmd = !is_pw && (chat.is_command_mode || (!chat.input_text.empty() && chat.input_text[0] == '/'));
        const ColorToken ctok = is_pw ? ColorToken::AccentGold : (is_cmd ? ColorToken::AccentCyan : accent);

        draw_framed_panel(list, crect, theme, ctok, modal_t, "chat");
        list.push_clip(crect, "chat");
        list.fill_rect(Rect{crect.x + theme.shape.accent_bar_width, crect.y + bw,
                            std::max(0.0f, crect.w - theme.shape.accent_bar_width - bw), chat_hdr_h},
                       ColorToken::SurfaceHeader, modal_t, "chat");
        list.line(crect.x, crect.y + chat_hdr_h, crect.right(), crect.y + chat_hdr_h, bw, ColorToken::BorderSubtle,
                  modal_t, "chat");

        const float ix = crect.x + pad + theme.shape.accent_bar_width * 0.5f;
        const float iw = std::max(40.0f, crect.right() - ix - pad);
        const std::string title = apply_text_case(
            !chat.prompt_title.empty()
                ? chat.prompt_title
                : tr.get(is_cmd ? str_id::kChatTitleCommand : str_id::kChatTitleDefault),
            upper);
        draw_text_a11y(list, Rect{ix, crect.y + pad * 0.35f, iw, small_lh}, title, small_sz, true, true, ctok,
                          modal_t, measurer, "chat");

        float y = crect.y + chat_hdr_h + pad * 0.4f;
        const float reserve_bottom = chat_in_h + chips_h + hint_h + pad * 0.7f;
        const float log_limit_y = crect.bottom() - reserve_bottom;
        if (chat.recent_lines.empty()) {
            draw_text_a11y(list, Rect{ix, y, iw, small_lh}, tr.get(str_id::kChatEmpty),
                              small_sz, false, true, ColorToken::TextSecondary, modal_t, measurer, "chat");
            y += small_lh;
        } else {
            const float avail_log_h = std::max(small_lh, (log_limit_y + 1.0f) - y);
            const std::size_t fit_rows = std::max<std::size_t>(1u, static_cast<std::size_t>(avail_log_h / small_lh));
            const std::size_t start_li =
                chat.recent_lines.size() > fit_rows ? (chat.recent_lines.size() - fit_rows) : 0u;
            for (std::size_t li = start_li; li < chat.recent_lines.size(); ++li) {
                if (y + small_lh > log_limit_y + 1.0f) break;
                const MessageKind kind = (li < chat.recent_kinds.size()) ? chat.recent_kinds[li] : MessageKind::Info;
                const std::string sender = (li < chat.recent_senders.size()) ? chat.recent_senders[li] : std::string{};
                const std::string formatted =
                    format_hud_message(HudToast{chat.recent_lines[li], kind, 0.0f, 1.0f, sender}, tr, upper);
                draw_text_a11y(list, Rect{ix, y, iw, small_lh}, formatted, small_sz, false, true,
                                  message_color_token(kind), modal_t, measurer, "chat");
                y += small_lh;
            }
        }

        const float input_y = std::max(y + 4.0f, crect.bottom() - reserve_bottom);
        const Rect ibox{ix, input_y, iw, chat_in_h};
        list.fill_rect(ibox, ColorToken::SurfaceInput, modal_t, "chat_input");
        list.outline_rect(ibox, bw, ColorToken::BorderFocus, modal_t, "chat_input");

        const bool caret_on = reduced_motion ? true : (std::fmod(std::max(0.0f, state.time_sec), 1.0f) < 0.55f);
        bool is_secret_cmd = false;
        std::size_t mask_start = 0u;
        const std::string shown = mask_chat_input_text(chat, is_secret_cmd, mask_start);
        std::size_t caret_byte = shown.size();
        if (chat.cursor_pos >= 0) {
            const std::size_t raw_pos =
                std::min<std::size_t>(static_cast<std::size_t>(chat.cursor_pos), chat.input_text.size());
            if (chat.mask_input) {
                caret_byte = utf8_codepoint_count(chat.input_text.substr(0u, raw_pos));
            } else if (is_secret_cmd) {
                caret_byte =
                    (raw_pos <= mask_start)
                        ? raw_pos
                        : (mask_start + utf8_codepoint_count(chat.input_text.substr(mask_start, raw_pos - mask_start)));
            } else {
                caret_byte = raw_pos;
            }
            caret_byte = std::min(caret_byte, shown.size());
        }
        const bool caret_at_end = (caret_byte == shown.size());
        const float in_text_w = std::max(20.0f, ibox.w - 16.0f);
        std::size_t cut = 0u;
        const std::string before_caret_full = "> " + shown.substr(0u, caret_byte);
        const bool clipped_left = text_width(eff_measurer, before_caret_full, body_sz) > in_text_w - 6.0f;
        if (clipped_left) {
            while (cut < caret_byte &&
                   text_width(eff_measurer, "> " + shown.substr(cut, caret_byte - cut), body_sz) > in_text_w - 6.0f) {
                cut = std::min(utf8_next(shown, cut), caret_byte);
            }
        }
        const std::string prompt = "> " + shown.substr(cut);
        const std::string visible_before = "> " + shown.substr(cut, caret_byte - cut);
        const float in_ty = ibox.y + (ibox.h - body_sz * 0.875f) * 0.5f;
        draw_text_a11y(list, Rect{ibox.x + 6.0f, in_ty, in_text_w, line_h}, prompt, body_sz, false, true,
                          is_cmd ? ColorToken::AccentCyan : ColorToken::TextPrimary, modal_t, measurer, "chat_input");
        const float caret_x =
            ibox.x + 6.0f + std::min(in_text_w - 3.0f, text_width(eff_measurer, visible_before, body_sz) + 1.0f);
        if (caret_on) {
            list.fill_rect(Rect{caret_x, ibox.y + 5.0f, 2.0f, std::max(8.0f, ibox.h - 10.0f)},
                           is_cmd ? ColorToken::AccentCyan : ColorToken::BorderFocus, modal_t, "chat_caret");
        }
        const float body_ellipsis_w = text_width(eff_measurer, "...", body_sz);
        if (chat.input_text.empty()) {
            const float px_off = text_width(eff_measurer, prompt, body_sz) + 8.0f;
            const float avail = in_text_w - px_off;
            if (avail > std::max(40.0f, body_ellipsis_w + 4.0f)) {
                draw_text_a11y(list, Rect{ibox.x + 6.0f + px_off, in_ty, avail, line_h},
                                  tr.get(is_pw ? str_id::kChatPlaceholderPassword : str_id::kChatPlaceholderDefault),
                                  body_sz, false, false, ColorToken::TextDisabled, modal_t, measurer, "chat_input");
            }
        } else if (caret_at_end && !is_pw && !is_secret_cmd && !clipped_left && !chat.ghost_suffix.empty()) {
            const float gx_off = text_width(eff_measurer, prompt, body_sz) + 4.0f;
            const float g_avail = in_text_w - gx_off;
            if (g_avail > std::max(16.0f, body_ellipsis_w + 4.0f)) {
                draw_text_a11y(list, Rect{ibox.x + 6.0f + gx_off, in_ty, g_avail, line_h}, chat.ghost_suffix,
                                  body_sz, false, false, ColorToken::TextSecondary, 0.72f * modal_t, measurer,
                                  "chat_input");
            }
        }

        float hint_y = ibox.bottom() + 4.0f;
        if (has_chips) {
            float chip_x = ix;
            const float chip_y = ibox.bottom() + 4.0f;
            const float chip_h = small_lh + 4.0f;
            for (std::size_t ci = 0; ci < chat.autocomplete_matches.size(); ++ci) {
                const std::string& cand = chat.autocomplete_matches[ci];
                const float chip_w = text_width(eff_measurer, cand, small_sz, true) + 12.0f;
                if (chip_x + chip_w > ix + iw) break;
                const bool act = static_cast<int>(ci) == chat.autocomplete_index;
                const Rect chip_rect{chip_x, chip_y, chip_w, chip_h};
                list.fill_rect(chip_rect, act ? ColorToken::SelectionFill : ColorToken::SurfaceInput, modal_t,
                               "chat_chip");
                list.outline_rect(chip_rect, bw, act ? ColorToken::BorderFocus : ColorToken::BorderSubtle, modal_t,
                                  "chat_chip");
                draw_text_a11y(list, Rect{chip_x + 6.0f, chip_y + 2.0f, chip_w - 12.0f, small_lh}, cand, small_sz,
                                  act, true, act ? ColorToken::AccentCyan : ColorToken::TextSecondary, modal_t,
                                  measurer, "chat_chip");
                chip_x += chip_w + 6.0f;
            }
            hint_y = chip_y + chip_h + 4.0f;
        }
        draw_text_a11y(list, Rect{ix, hint_y, iw, small_lh}, chat.hint_line, small_sz, false, true,
                          ColorToken::TextSecondary, modal_t, measurer, "chat");
        list.pop_clip();
    }

    // 9. Centered or left-docked Quick Menu / Lobby Browser / Rules Notice.
    if (has_menu) {
        const bool use_rows = !qmenu.rows.empty();
        const std::size_t total_items = use_rows ? qmenu.rows.size() : qmenu.items.size();
        auto row_group_header = [&](std::size_t idx) -> std::string {
            std::string raw;
            if (use_rows) {
                const std::string& g = qmenu.rows[idx].group;
                if (g.empty()) return {};
                if (idx == 0u || g != qmenu.rows[idx - 1u].group) raw = g;
                else return {};
            } else {
                raw = (idx < qmenu.section_breaks.size()) ? qmenu.section_breaks[idx] : std::string{};
            }
            return (raw.size() > 1u) ? apply_text_case(raw, upper) : raw;
        };

        const std::string qmenu_title = apply_text_case(qmenu.title, upper);
        const bool has_sub = !qmenu.subtitle.empty();
        const bool reserve_sub = has_sub || (qmenu.steady && qmenu.steady_reserve_subtitle);
        float tabs_w = 0.0f;
        for (const std::string& tab : qmenu.tabs) {
            tabs_w += text_width(eff_measurer, apply_text_case(tab, upper), small_sz, true) + 20.0f;
        }
        const bool use_fixed_steady_w = qmenu.steady && qmenu.steady_width > 0.0f;
        float wanted_w = use_fixed_steady_w ? qmenu.steady_width
                                            : (qmenu.steady ? 640.0f : (qmenu.notice ? 360.0f : 480.0f));
        wanted_w = std::max(wanted_w, tabs_w + pad * 3.0f);
        if (!use_fixed_steady_w) {
            wanted_w = std::max(wanted_w, text_width(eff_measurer, qmenu_title, title_sz, true) + pad * 3.0f);
            if (has_sub) wanted_w = std::max(wanted_w, text_width(eff_measurer, qmenu.subtitle, small_sz) + pad * 3.0f);
            wanted_w = std::max(wanted_w, text_width(eff_measurer, qmenu.footer_hint, small_sz) + pad * 4.0f + 72.0f);
            for (std::size_t idx = 0; idx < total_items; ++idx) {
                const std::string label = use_rows ? qmenu.rows[idx].label : qmenu.items[idx];
                const std::string num_pfx =
                    (qmenu.show_row_numbers && idx < 9u) ? (std::to_string(idx + 1u) + ". ") : "";
                const std::string shortcut =
                    use_rows ? qmenu.rows[idx].shortcut
                             : (idx < qmenu.shortcuts.size() ? qmenu.shortcuts[idx] : std::string{});
                float extra_w = qmenu.notice ? 16.0f : 112.0f;
                float exact_badges = 0.0f;
                if (!shortcut.empty()) {
                    exact_badges += text_width(eff_measurer, "[" + shortcut + "]", tiny_sz, true) + bw * 2.0f + 24.0f;
                }
                if (use_rows) {
                    const std::string pill = format_row_pill(qmenu.rows[idx]);
                    if (!pill.empty()) {
                        exact_badges += text_width(eff_measurer, pill, tiny_sz, true) + bw * 2.0f + 24.0f;
                    }
                }
                extra_w = std::max(extra_w, exact_badges + 24.0f);
                const float rw = text_width(eff_measurer, num_pfx + label, body_sz) + pad * 4.0f + extra_w;
                wanted_w = std::max(wanted_w, rw);
            }
        }

        float qw = std::min(vw - kEdgeMargin * 2.0f, wanted_w);
        if (qmenu.dock_left && !qmenu.notice) qw = std::min(qw, vw * 0.44f);
        qw = std::max(std::min(220.0f, std::max(0.0f, vw - kEdgeMargin * 2.0f)), qw);

        const float tabs_h = qmenu.tabs.empty() ? 0.0f : (small_lh + 10.0f);
        const float sub_h = reserve_sub ? (small_lh + 4.0f) : 0.0f;
        const float hdr_h = title_lh + tabs_h + sub_h + pad * 0.85f;
        const float ftr_h = small_lh + pad * 0.8f;
        const float avail_body_h = std::max(line_h * 4.0f, vh - hdr_h - ftr_h - pad * 2.2f - 40.0f);
        const int avail_rows = std::min(16, std::max(4, static_cast<int>(avail_body_h / line_h)));
        const std::size_t max_vis = std::min<std::size_t>(total_items, static_cast<std::size_t>(avail_rows));

        std::size_t win_start = 0;
        if (total_items > max_vis && qmenu.selected_index >= 0) {
            const int sel_c = std::clamp(qmenu.selected_index, 0, static_cast<int>(total_items) - 1);
            int start_i = sel_c - static_cast<int>(max_vis / 2u);
            if (start_i < 0) start_i = 0;
            if (start_i + static_cast<int>(max_vis) > static_cast<int>(total_items)) {
                start_i = static_cast<int>(total_items) - static_cast<int>(max_vis);
            }
            win_start = static_cast<std::size_t>(start_i);
        }
        const std::size_t win_end = win_start + max_vis;

        const float sec_title_h = small_lh + 2.0f;
        const float titles_h = static_cast<float>(qmenu.section_titles()) * sec_title_h;
        const float group_gap = line_h * 0.35f;
        const float gaps_h = static_cast<float>(qmenu.section_gaps()) * group_gap;
        const bool show_titles = titles_h > 0.0f && total_items == max_vis &&
                                 static_cast<float>(max_vis) * line_h + titles_h <= avail_body_h;
        const bool show_gaps = gaps_h > 0.0f && total_items == max_vis && (show_titles || titles_h <= 0.0f) &&
                               static_cast<float>(max_vis) * line_h + (show_titles ? titles_h : 0.0f) + gaps_h <=
                                   avail_body_h;
        const float note_gap = qmenu.notice ? (line_h * 0.3f) : 0.0f;
        const float note_indent = qmenu.notice ? 14.0f : 0.0f;
        const float notes_h = static_cast<float>(qmenu.notice_gaps()) * note_gap;

        float body_h = static_cast<float>(max_vis) * line_h + (show_titles ? titles_h : 0.0f) +
                       (show_gaps ? gaps_h : 0.0f) + notes_h;
        if (qmenu.steady && qmenu.steady_rows > 0) {
            const int eff_steady_rows = std::min(qmenu.steady_rows, avail_rows);
            float steady_body_h = static_cast<float>(eff_steady_rows) * line_h;
            if (qmenu.steady_rows <= avail_rows) {
                const float steady_titles_h = static_cast<float>(std::max(0, qmenu.steady_section_titles)) * sec_title_h;
                const float steady_gaps_h = static_cast<float>(std::max(0, qmenu.steady_section_gaps)) * group_gap;
                if (steady_body_h + steady_titles_h <= avail_body_h) {
                    steady_body_h += steady_titles_h;
                    if (steady_body_h + steady_gaps_h <= avail_body_h) {
                        steady_body_h += steady_gaps_h;
                    }
                }
            }
            steady_body_h = std::min(steady_body_h, avail_body_h);
            body_h = std::max(body_h, steady_body_h);
        }
        const float qh = std::min(vh - kEdgeMargin * 2.0f, hdr_h + body_h + ftr_h + pad * 1.4f);
        const float qx = qmenu.dock_left ? std::max(kEdgeMargin, vw * 0.04f) : std::max(kEdgeMargin, (vw - qw) * 0.5f);
        const float middle_y = (vh - qh) * 0.5f;
        const float qy = std::max(kEdgeMargin, qmenu.steady ? std::min(middle_y, vh * 0.16f) : middle_y) +
                         (1.0f - modal_t) * 6.0f;
        const Rect qrect = clamp_rect(Rect{qx, qy, qw, qh}, vw, vh);
        qmenu_drawn_rect = qrect;
        qmenu_drawn = true;

        if (!qmenu.dock_left) {
            list.fill_rect(Rect{0.0f, 0.0f, vw, vh}, ColorToken::SurfaceScrim, modal_t, "quick_menu_scrim");
        }
        draw_framed_panel(list, qrect, theme, accent, modal_t, "quick_menu");
        list.push_clip(qrect, "quick_menu");

        list.fill_rect(Rect{qrect.x + theme.shape.accent_bar_width, qrect.y + bw,
                            std::max(0.0f, qrect.w - theme.shape.accent_bar_width - bw), hdr_h},
                       ColorToken::SurfaceHeader, modal_t, "quick_menu");
        list.line(qrect.x, qrect.y + hdr_h, qrect.right(), qrect.y + hdr_h, bw, ColorToken::BorderSubtle, modal_t,
                  "quick_menu");

        const float ix = qrect.x + pad + theme.shape.accent_bar_width * 0.5f;
        const float iw = std::max(40.0f, qrect.right() - ix - pad);
        draw_text_a11y(list, Rect{ix, qrect.y + pad * 0.4f, iw, title_lh}, qmenu_title, title_sz, true, true,
                          accent, modal_t, measurer, "quick_menu");

        if (!qmenu.tabs.empty()) {
            const float ty = qrect.y + pad * 0.4f + title_lh;
            float tx = ix;
            for (std::size_t ti = 0; ti < qmenu.tabs.size(); ++ti) {
                const std::string tab = apply_text_case(qmenu.tabs[ti], upper);
                const bool on = static_cast<int>(ti) == qmenu.tab_index;
                float tw = text_width(eff_measurer, tab, small_sz, true) + 14.0f;
                if (ti == 0u && tw > iw) {
                    tw = iw;
                } else if (tx + tw > ix + iw) {
                    break;
                }
                const Rect tab_rect{tx, ty, tw, small_lh + 6.0f};
                if (on) {
                    list.fill_rect(tab_rect, ColorToken::SelectionFill, modal_t, "menu_tab");
                    list.fill_rect(Rect{tab_rect.x, tab_rect.bottom() - 2.0f, tab_rect.w, 2.0f},
                                   ColorToken::SelectionIndicator, modal_t, "menu_tab");
                    if (focus_ring) {
                        list.outline_rect(tab_rect, bw, ColorToken::BorderFocus, modal_t, "menu_tab");
                    }
                }
                draw_text_a11y(list, Rect{tx + 7.0f, ty + 2.0f, std::max(0.0f, tw - 14.0f), small_lh}, tab, small_sz,
                                  on, true, on ? ColorToken::TextPrimary : ColorToken::TextSecondary, modal_t, measurer,
                                  "menu_tab");
                tx += tw + 4.0f;
            }
        }

        if (has_sub) {
            draw_text_a11y(list, Rect{ix, qrect.y + pad * 0.4f + title_lh + tabs_h, iw, small_lh}, qmenu.subtitle,
                              small_sz, false, true, ColorToken::TextSecondary, modal_t, measurer, "quick_menu");
        }

        const float sb_reserve = (total_items > max_vis) ? 14.0f : 0.0f;
        const float footer_top_y = qrect.bottom() - ftr_h;
        float cy = qrect.y + hdr_h + pad * 0.45f;
        for (std::size_t idx = win_start; idx < win_end; ++idx) {
            const std::string grp = row_group_header(idx);
            const bool new_group = !grp.empty();
            if (new_group && show_gaps && idx > win_start) cy += group_gap;
            const bool continued = !use_rows && qmenu.notice && qmenu.items[idx].rfind("  ", 0) == 0;
            if (qmenu.notice && !continued && idx > win_start) cy += note_gap;

            if (new_group && show_titles && grp.size() > 1u) {
                if (cy + sec_title_h > footer_top_y) break;
                draw_text_a11y(list, Rect{ix, cy, std::max(20.0f, iw - sb_reserve), small_lh}, grp, small_sz, true,
                                  true, accent, modal_t, measurer, "menu_section");
                const float gw = std::min(iw - sb_reserve, text_width(eff_measurer, grp, small_sz, true) + 8.0f);
                if (ix + gw + 8.0f < ix + iw - sb_reserve) {
                    list.line(ix + gw, cy + small_lh * 0.55f, ix + iw - sb_reserve, cy + small_lh * 0.55f, 1.0f,
                              ColorToken::BorderSubtle, modal_t, "menu_section");
                }
                cy += sec_title_h;
            } else if (new_group && idx > win_start) {
                list.line(ix, cy - 2.0f, ix + iw - sb_reserve, cy - 2.0f, 1.0f, ColorToken::BorderSubtle, modal_t,
                          "menu_section");
            }

            if (cy + line_h > footer_top_y + 1.0f) break;
            const bool sel = static_cast<int>(idx) == qmenu.selected_index;
            const bool is_confirm = use_rows && qmenu.rows[idx].confirming;
            const bool is_disabled = use_rows && qmenu.rows[idx].disabled;
            const Rect row_bg{qrect.x + bw + 2.0f, cy - 1.0f,
                              std::max(0.0f, qrect.w - bw * 2.0f - 4.0f - sb_reserve), line_h};
            if (sel) {
                list.fill_rect(row_bg, ColorToken::SelectionFill, modal_t, "menu_row");
                const ColorToken ind_tok = is_confirm ? ColorToken::StatusBad
                                                      : (is_disabled ? ColorToken::StatusNeutral
                                                                     : ColorToken::SelectionIndicator);
                list.fill_rect(Rect{row_bg.x, row_bg.y, 3.0f, row_bg.h}, ind_tok, modal_t, "menu_row");
                if (focus_ring) {
                    const ColorToken ring_tok = is_confirm ? ColorToken::StatusBad
                                                           : (is_disabled ? ColorToken::StatusNeutral
                                                                          : ColorToken::BorderFocus);
                    list.outline_rect(row_bg, bw, ring_tok, modal_t, "menu_row");
                }
            } else if (idx % 2 == 1 && !qmenu.notice) {
                list.fill_rect(row_bg, ColorToken::SurfaceRowAlt, modal_t, "menu_row");
            }

            float badge_reserve = sb_reserve;
            const float pill_h = std::min(line_h - 2.0f, std::max(small_lh, tiny_sz * 0.875f + bw * 2.0f + 4.0f));
            const float pill_y = cy + (line_h - pill_h) * 0.5f - 1.0f;
            const float pill_text_y = pill_y + (pill_h - tiny_sz * 0.875f) * 0.5f;
            const std::string shortcut =
                use_rows ? qmenu.rows[idx].shortcut
                         : (idx < qmenu.shortcuts.size() ? qmenu.shortcuts[idx] : std::string{});
            if (!shortcut.empty()) {
                const std::string badge = "[" + shortcut + "]";
                const float badge_pad = bw + 6.0f;
                const float badge_w = text_width(eff_measurer, badge, tiny_sz, true) + badge_pad * 2.0f;
                const float bx = ix + iw - badge_w - badge_reserve;
                if (bx > ix + 80.0f) {
                    const Rect brect{bx, pill_y, badge_w, pill_h};
                    const ColorToken b_border = is_disabled ? ColorToken::BorderSubtle
                                                            : (sel ? ColorToken::BorderFocus
                                                                   : ColorToken::BorderDefault);
                    const ColorToken b_text = is_disabled ? ColorToken::TextDisabled
                                                          : (sel ? accent : ColorToken::TextSecondary);
                    list.fill_rect(brect, ColorToken::SurfaceInput, modal_t, "menu_badge");
                    list.outline_rect(brect, bw, b_border, modal_t, "menu_badge");
                    draw_text_a11y(list, Rect{bx + badge_pad, pill_text_y, badge_w - badge_pad * 2.0f, small_lh},
                                      badge, tiny_sz, true, true, b_text, modal_t, measurer, "menu_badge");
                    badge_reserve += badge_w + 8.0f;
                }
            }

            if (use_rows) {
                const MenuRow& row = qmenu.rows[idx];
                const std::string pill_text = format_row_pill(row);
                if (!pill_text.empty()) {
                    const float pill_pad = bw + 6.0f;
                    const float raw_pill_w = text_width(eff_measurer, pill_text, tiny_sz, true) + pill_pad * 2.0f;
                    const float pill_cap_w = std::max(48.0f, iw * 0.42f);
                    const float pill_w = std::min(raw_pill_w, pill_cap_w);
                    const float px_pill = ix + iw - pill_w - badge_reserve;
                    if (px_pill > ix + 90.0f) {
                        const ColorToken ptok = row.confirming
                                                    ? ColorToken::StatusBad
                                                    : (row.disabled
                                                           ? ColorToken::TextDisabled
                                                           : menu_row_tone_color_token(row.tone, row.risky));
                        const Rect prect{px_pill, pill_y, pill_w, pill_h};
                        list.fill_rect(prect, ColorToken::SurfaceInput, modal_t, "menu_pill");
                        list.outline_rect(prect, bw, ptok, modal_t, "menu_pill");
                        draw_text_a11y(
                            list, Rect{px_pill + pill_pad, pill_text_y, std::max(0.0f, pill_w - pill_pad * 2.0f), small_lh},
                            pill_text, tiny_sz, true, true, ptok, modal_t, measurer, "menu_pill");
                        badge_reserve += pill_w + 8.0f;
                    }
                }
            }

            if (qmenu.notice && !continued) {
                list.fill_rect(Rect{ix + 2.0f, cy + line_h * 0.35f, 5.0f, 5.0f}, accent, modal_t, "notice_bullet");
            }
            const std::string num_pfx =
                (qmenu.show_row_numbers && idx < 9u) ? (std::to_string(idx + 1u) + ". ") : "";
            const std::string raw_lbl = use_rows ? qmenu.rows[idx].label : qmenu.items[idx];
            std::string row_text = num_pfx + raw_lbl;
            if (continued && row_text.size() >= 2u && row_text[0] == ' ' && row_text[1] == ' ') {
                row_text.erase(0, 2);
            }
            const float text_x = ix + note_indent;
            const float text_w = std::max(0.0f, ix + iw - badge_reserve - text_x);
            const ColorToken txt_tok = is_confirm ? ColorToken::StatusBad
                                                  : (is_disabled ? ColorToken::TextDisabled : ColorToken::TextPrimary);
            draw_text_a11y(list, Rect{text_x, cy + (line_h - body_sz * 0.875f) * 0.5f - 1.0f, text_w, line_h},
                              row_text, body_sz, sel, true, txt_tok, modal_t, measurer, "menu_row");
            cy += line_h;
        }

        if (total_items > max_vis) {
            const float sb_x = qrect.right() - 10.0f;
            const float sb_y = qrect.y + hdr_h + pad * 0.45f + 6.0f;
            const float sb_h = std::max(24.0f, footer_top_y - sb_y - 10.0f);
            list.fill_rect(Rect{sb_x, sb_y, 4.0f, sb_h}, ColorToken::SurfaceInput, modal_t, "scrollbar");
            const float ratio = static_cast<float>(max_vis) / static_cast<float>(total_items);
            const float thumb_h = std::max(18.0f, sb_h * ratio);
            const float denom = static_cast<float>(total_items - max_vis);
            const float frac = denom > 0.0f ? (static_cast<float>(win_start) / denom) : 0.0f;
            list.fill_rect(Rect{sb_x, sb_y + (sb_h - thumb_h) * frac, 4.0f, thumb_h}, accent, modal_t, "scrollbar");
            if (win_start > 0) {
                list.triangle(sb_x + 2.0f, sb_y - 6.0f, sb_x - 2.0f, sb_y - 1.0f, sb_x + 6.0f, sb_y - 1.0f, accent,
                              modal_t, "scrollbar");
            }
            if (win_end < total_items) {
                list.triangle(sb_x + 2.0f, sb_y + sb_h + 6.0f, sb_x - 2.0f, sb_y + sb_h + 1.0f, sb_x + 6.0f,
                              sb_y + sb_h + 1.0f, accent, modal_t, "scrollbar");
            }
        }

        list.line(qrect.x, footer_top_y, qrect.right(), footer_top_y, bw, ColorToken::BorderSubtle, modal_t,
                  "quick_menu");
        std::string ftr_text = qmenu.footer_hint;
        if (total_items > max_vis) {
            ftr_text = tr.format(str_id::kMenuScrollPrefix,
                                 {{"start", std::to_string(win_start + 1u)},
                                  {"end", std::to_string(win_end)},
                                  {"total", std::to_string(total_items)},
                                  {"hint", qmenu.footer_hint}});
        }
        draw_text_a11y(list, Rect{ix, footer_top_y + pad * 0.35f, iw, small_lh}, ftr_text, small_sz, false, true,
                          ColorToken::TextSecondary, modal_t, measurer, "quick_menu");
        list.pop_clip();
    }

    // 10. Centered reusable radial selection wheel (or legacy emote wheel).
    if (has_radial_wheel) {
        const RadialWheelOverlayState& rw = state.radial_wheel;
        const int n = static_cast<int>(rw.items.size());
        const ColorToken w_accent = rw.use_custom_accent ? accent_color_token(rw.accent) : accent;
        const float wcx = vw * 0.5f;
        const float wcy = vh * 0.5f - (rw.footer_hint.empty() ? 0.0f : (small_lh * 0.45f));
        const float footer_space = rw.footer_hint.empty() ? kEdgeMargin : (small_lh + pad * 0.9f + kEdgeMargin + gap);
        const float max_outer_r =
            std::max(28.0f, std::min(vw * 0.5f - kEdgeMargin - 8.0f, vh * 0.5f - footer_space - 8.0f));
        const float base_outer_r = std::clamp(std::min(vw, vh) * 0.28f, 48.0f, 224.0f);
        const float outer_r = std::min(base_outer_r, max_outer_r) * (0.94f + 0.06f * modal_t);
        const float inner_r = outer_r * 0.42f;
        const float mid_r = (outer_r + inner_r) * 0.5f;
        const float slice_rad = kTwoPi / static_cast<float>(n);

        if (rw.show_scrim) {
            list.fill_rect(Rect{0.0f, 0.0f, vw, vh}, ColorToken::SurfaceScrim, modal_t, "radial_wheel_scrim");
        }
        list.fill_circle(wcx, wcy, outer_r + 8.0f, 48, ColorToken::SurfacePanel, modal_t, "radial_wheel");
        list.outline_circle(wcx, wcy, outer_r + 8.0f, bw, 48, ColorToken::BorderDefault, modal_t, "radial_wheel");

        if (n > 1) {
            for (int i = 0; i < n; ++i) {
                const float div_ang = -kPi * 0.5f + (static_cast<float>(i) - 0.5f) * slice_rad;
                list.line(wcx + std::cos(div_ang) * inner_r, wcy + std::sin(div_ang) * inner_r,
                          wcx + std::cos(div_ang) * outer_r, wcy + std::sin(div_ang) * outer_r, 1.0f,
                          ColorToken::BorderSubtle, modal_t, "radial_wheel");
            }
        }

        const int sel_idx = (rw.selected_index >= 0 && rw.selected_index < n) ? rw.selected_index : -1;
        for (int i = 0; i < n; ++i) {
            const RadialWheelItem& item = rw.items[static_cast<std::size_t>(i)];
            const bool sel = (i == sel_idx);
            const float center_ang = -kPi * 0.5f + static_cast<float>(i) * slice_rad;
            const float a0 = center_ang - slice_rad * 0.485f;
            const float a1 = center_ang + slice_rad * 0.485f;
            if (sel) {
                const float r_out = outer_r + 3.0f;
                const int segs = std::max(4, std::min(12, 36 / n));
                const ColorToken rim_tok = item.disabled ? ColorToken::StatusNeutral : ColorToken::SelectionIndicator;
                for (int s = 0; s < segs; ++s) {
                    const float sa = a0 + (a1 - a0) * (static_cast<float>(s) / static_cast<float>(segs));
                    const float sb = a0 + (a1 - a0) * (static_cast<float>(s + 1) / static_cast<float>(segs));
                    list.triangle(wcx + std::cos(sa) * inner_r, wcy + std::sin(sa) * inner_r,
                                  wcx + std::cos(sa) * r_out, wcy + std::sin(sa) * r_out,
                                  wcx + std::cos(sb) * r_out, wcy + std::sin(sb) * r_out, ColorToken::SelectionFill,
                                  modal_t, "radial_slice");
                    list.triangle(wcx + std::cos(sa) * inner_r, wcy + std::sin(sa) * inner_r,
                                  wcx + std::cos(sb) * r_out, wcy + std::sin(sb) * r_out,
                                  wcx + std::cos(sb) * inner_r, wcy + std::sin(sb) * inner_r,
                                  ColorToken::SelectionFill, modal_t, "radial_slice");
                    list.line(wcx + std::cos(sa) * r_out, wcy + std::sin(sa) * r_out,
                              wcx + std::cos(sb) * r_out, wcy + std::sin(sb) * r_out, std::max(2.0f, bw * 1.5f),
                              rim_tok, modal_t, "radial_slice");
                }
            }
            if (item.equipped) {
                const float d_r = inner_r + std::min(10.0f, (outer_r - inner_r) * 0.22f);
                const float dx = wcx + std::cos(center_ang) * d_r;
                const float dy = wcy + std::sin(center_ang) * d_r;
                const float dm = std::clamp(outer_r * 0.032f, 3.0f, 6.0f);
                list.triangle(dx, dy - dm, dx + dm, dy, dx, dy + dm, w_accent, modal_t, "radial_slice");
                list.triangle(dx, dy - dm, dx, dy + dm, dx - dm, dy, w_accent, modal_t, "radial_slice");
            }
            const float lx = wcx + std::cos(center_ang) * mid_r;
            const float ly = wcy + std::sin(center_ang) * mid_r;
            std::string item_label = item.label;
            if (!item.shortcut.empty()) {
                item_label = "[" + item.shortcut + "] " + item_label;
            } else if (rw.show_slot_numbers && i < 9) {
                item_label = std::to_string(i + 1) + ". " + item_label;
            }
            std::string eff_badge = item.badge;
            if (item.disabled) {
                const std::string unavail = tr.get(str_id::kWheelStatusUnavailable);
                eff_badge = eff_badge.empty()
                                ? unavail
                                : tr.format(str_id::kStatusJoin, {{"left", eff_badge}, {"right", unavail}});
            }
            const float box_w = std::clamp(outer_r * 0.62f, 44.0f, 132.0f);
            const float lbl_y = eff_badge.empty() ? (ly - small_lh * 0.5f) : (ly - small_lh * 0.85f);
            const Rect lbox = clamp_rect(Rect{lx - box_w * 0.5f, lbl_y, box_w, small_lh}, vw, vh);
            const ColorToken lbl_tok = item.disabled ? ColorToken::TextDisabled
                                                     : (sel ? w_accent : ColorToken::TextPrimary);
            draw_text_a11y(list, lbox, item_label, small_sz, sel, true, lbl_tok, modal_t, measurer,
                              "radial_slice_label");
            if (!eff_badge.empty()) {
                const Rect bbox = clamp_rect(Rect{lx - box_w * 0.5f, lbox.bottom(), box_w, tiny_sz + 3.0f}, vw, vh);
                const ColorToken btok = item.disabled ? ColorToken::TextDisabled
                                                      : (item.tone == MenuRowTone::None
                                                             ? ColorToken::TextSecondary
                                                             : menu_row_tone_color_token(item.tone, false));
                draw_text_a11y(list, bbox, eff_badge, tiny_sz, true, true, btok, modal_t, measurer,
                                  "radial_slice_badge");
            }
        }

        // Center readout disk.
        list.fill_circle(wcx, wcy, inner_r, 32, ColorToken::SurfaceCard, modal_t, "radial_center");
        list.outline_circle(wcx, wcy, inner_r, bw, 32, ColorToken::BorderSubtle, modal_t, "radial_center");
        const float cw = std::max(24.0f, inner_r * 1.72f);
        const float cx0 = wcx - cw * 0.5f;
        const std::string c_title = apply_text_case(rw.title.empty() ? tr.get(str_id::kWheelTitleDefault) : rw.title, upper);
        std::string c_main = rw.center_subtitle.empty() ? tr.get(str_id::kWheelCenterCancel) : rw.center_subtitle;
        std::string c_detail;
        ColorToken c_main_tok = ColorToken::TextSecondary;
        if (sel_idx >= 0) {
            const RadialWheelItem& aim = rw.items[static_cast<std::size_t>(sel_idx)];
            c_main = aim.label;
            c_main_tok = aim.disabled ? ColorToken::TextDisabled : ColorToken::TextPrimary;
            if (aim.disabled) {
                c_detail = aim.disabled_reason.empty() ? tr.get(str_id::kWheelStatusUnavailable) : aim.disabled_reason;
            } else if (!aim.subtitle.empty()) {
                c_detail = aim.subtitle;
            } else if (aim.equipped) {
                c_detail = tr.get(str_id::kWheelStatusEquipped);
            }
        }
        const float total_ch = (tiny_sz + 2.0f) + small_lh + (c_detail.empty() ? 0.0f : (tiny_sz + 2.0f));
        float cy0 = wcy - total_ch * 0.5f;
        draw_text_a11y(list, clamp_rect(Rect{cx0, cy0, cw, tiny_sz + 2.0f}, vw, vh), c_title, tiny_sz, true, true,
                          w_accent, modal_t, measurer, "radial_center");
        cy0 += tiny_sz + 2.0f;
        draw_text_a11y(list, clamp_rect(Rect{cx0, cy0, cw, small_lh}, vw, vh), c_main, small_sz, true, true,
                          c_main_tok, modal_t, measurer, "radial_center");
        cy0 += small_lh;
        if (!c_detail.empty()) {
            draw_text_a11y(list, clamp_rect(Rect{cx0, cy0, cw, tiny_sz + 2.0f}, vw, vh), c_detail, tiny_sz, false,
                              true, ColorToken::TextSecondary, modal_t, measurer, "radial_center");
        }

        if (!rw.footer_hint.empty()) {
            const float fw_max = std::max(40.0f, vw - kEdgeMargin * 2.0f);
            const float fw = std::min(fw_max, text_width(eff_measurer, rw.footer_hint, small_sz, false) + pad * 2.0f);
            const float fh = small_lh + pad * 0.7f;
            const float fy = std::min(vh - fh - kEdgeMargin, wcy + outer_r + 8.0f + gap);
            const Rect frect = clamp_rect(Rect{(vw - fw) * 0.5f, fy, fw, fh}, vw, vh);
            list.fill_rect(frect, ColorToken::SurfaceCard, (opaque_surfaces ? 1.0f : 0.94f) * modal_t,
                           "radial_footer");
            list.outline_rect(frect, bw, ColorToken::BorderDefault, (opaque_surfaces ? 1.0f : 0.9f) * modal_t,
                              "radial_footer");
            draw_text_a11y(list, Rect{frect.x + pad, frect.y + pad * 0.35f, std::max(0.0f, frect.w - pad * 2.0f),
                                         small_lh},
                              rw.footer_hint, small_sz, false, true, ColorToken::TextSecondary, modal_t, measurer,
                              "radial_footer");
        }
    } else if (has_wheel) {
        const EmoteWheelOverlayState& ew = qmenu.emote_wheel;
        const int n = static_cast<int>(ew.labels.size());
        const float wcx = vw * 0.5f;
        const float wcy = vh * 0.5f;
        const float outer_r = std::clamp(std::min(vw, vh) * 0.24f, 110.0f, 200.0f) * (0.94f + 0.06f * modal_t);
        const float inner_r = outer_r * 0.40f;
        const float mid_r = (outer_r + inner_r) * 0.5f;
        const float slice_rad = kTwoPi / static_cast<float>(n);

        list.fill_rect(Rect{0.0f, 0.0f, vw, vh}, ColorToken::SurfaceScrim, modal_t, "emote_wheel");
        list.fill_circle(wcx, wcy, outer_r + 8.0f, 40, ColorToken::SurfacePanel, modal_t, "emote_wheel");
        list.outline_circle(wcx, wcy, outer_r + 8.0f, bw, 40, ColorToken::BorderDefault, modal_t, "emote_wheel");
        list.outline_circle(wcx, wcy, inner_r, bw, 32, ColorToken::BorderSubtle, modal_t, "emote_wheel");

        for (int i = 0; i < n; ++i) {
            const bool sel = i == ew.selected_index;
            const float center_ang = -kPi * 0.5f + static_cast<float>(i) * slice_rad;
            const float a0 = center_ang - slice_rad * 0.47f;
            const float a1 = center_ang + slice_rad * 0.47f;
            const float r_out = sel ? (outer_r + 3.0f) : outer_r;
            if (sel) {
                const int segs = 6;
                for (int s = 0; s < segs; ++s) {
                    const float sa = a0 + (a1 - a0) * (static_cast<float>(s) / static_cast<float>(segs));
                    const float sb = a0 + (a1 - a0) * (static_cast<float>(s + 1) / static_cast<float>(segs));
                    list.triangle(wcx + std::cos(sa) * inner_r, wcy + std::sin(sa) * inner_r,
                                  wcx + std::cos(sa) * r_out, wcy + std::sin(sa) * r_out,
                                  wcx + std::cos(sb) * r_out, wcy + std::sin(sb) * r_out, ColorToken::SelectionFill,
                                  modal_t, "emote_slice");
                    list.triangle(wcx + std::cos(sa) * inner_r, wcy + std::sin(sa) * inner_r,
                                  wcx + std::cos(sb) * r_out, wcy + std::sin(sb) * r_out,
                                  wcx + std::cos(sb) * inner_r, wcy + std::sin(sb) * inner_r,
                                  ColorToken::SelectionFill, modal_t, "emote_slice");
                }
            }
            const float lx = wcx + std::cos(center_ang) * mid_r;
            const float ly = wcy + std::sin(center_ang) * mid_r;
            const float box_w = std::min(110.0f, outer_r * 0.65f);
            const Rect lbox = clamp_rect(Rect{lx - box_w * 0.5f, ly - small_lh * 0.5f, box_w, small_lh}, vw, vh);
            draw_text_a11y(list, lbox, ew.labels[static_cast<std::size_t>(i)], small_sz, sel, true,
                              sel ? accent : ColorToken::TextPrimary, modal_t, measurer, "emote_label");
        }
        const Rect cbox = clamp_rect(Rect{wcx - inner_r + 8.0f, wcy - small_lh * 0.5f,
                                          std::max(20.0f, inner_r * 2.0f - 16.0f), small_lh},
                                     vw, vh);
        draw_text_a11y(list, cbox, ew.character_name, small_sz, true, true, ColorToken::TextPrimary, modal_t,
                          measurer, "emote_center");
    }

    // 11. Non-interactive Rules Pop-Up card (no scrim, hidden when any menu/chat/wheel or photo mode is active).
    if (has_rules_popup) {
        const RulesPopupOverlayState& popup = state.rules_popup;
        const std::string popup_title = apply_text_case(popup.title, upper);
        const bool has_sub = !popup.subtitle.empty();
        const bool has_ftr = !popup.footer_hint.empty();
        const float max_pw = std::max(0.0f, std::min(400.0f, vw - kEdgeMargin * 2.0f));
        const float min_pw = std::min(240.0f, max_pw);
        float wanted_pw = min_pw;
        if (!popup_title.empty()) {
            wanted_pw = std::max(wanted_pw, text_width(eff_measurer, popup_title, small_sz, true) + pad * 2.5f +
                                                theme.shape.accent_bar_width);
        }
        if (has_sub) {
            wanted_pw = std::max(wanted_pw, text_width(eff_measurer, popup.subtitle, tiny_sz) + pad * 2.5f);
        }
        if (has_ftr) {
            wanted_pw = std::max(wanted_pw, text_width(eff_measurer, popup.footer_hint, tiny_sz) + pad * 2.5f);
        }
        for (const MenuRow& row : popup.rows) {
            float rw = text_width(eff_measurer, row.label, small_sz) + pad * 2.5f + theme.shape.accent_bar_width;
            const std::string pill = format_row_pill(row);
            if (!pill.empty()) {
                rw += std::min(140.0f, text_width(eff_measurer, pill, tiny_sz, true) + bw * 2.0f + 12.0f) + 12.0f;
            }
            wanted_pw = std::max(wanted_pw, rw);
        }
        const float pw = std::clamp(wanted_pw, min_pw, max_pw);

        const float p_hdr_h = (popup_title.empty() ? 0.0f : small_lh) + (has_sub ? small_lh : 0.0f) + pad * 0.65f;
        const float p_ftr_h = has_ftr ? (small_lh + pad * 0.45f) : 0.0f;
        const float p_row_h = std::max(small_lh + 2.0f, tiny_sz + 8.0f);
        const float p_sec_h = small_lh;
        const float max_ph = std::max(0.0f, std::min(vh - kEdgeMargin * 2.0f,
                                                     (radar_drawn ? (ry0 - kEdgeMargin - gap) : (bl_clear_y - kEdgeMargin))));
        const float effective_max_ph = std::max(std::min(vh - kEdgeMargin * 2.0f, p_hdr_h + p_row_h + p_ftr_h + pad), max_ph);
        float p_body_h = 0.0f;
        std::size_t vis_rows = 0u;
        for (std::size_t i = 0u; i < popup.rows.size(); ++i) {
            const MenuRow& r = popup.rows[i];
            const bool new_grp = r.group.size() > 1u && (i == 0u || r.group != popup.rows[i - 1u].group);
            const float add_h = (new_grp ? p_sec_h : 0.0f) + p_row_h;
            if (vis_rows > 0u && p_hdr_h + p_body_h + add_h + p_ftr_h + pad * 0.9f > effective_max_ph) break;
            p_body_h += add_h;
            ++vis_rows;
        }
        const float ph = std::min(effective_max_ph, p_hdr_h + p_body_h + p_ftr_h + pad * 0.9f);

        float py = feed_y;
        const float max_bottom = radar_drawn ? (ry0 - gap) : (bl_clear_y - gap);
        if (py + ph > max_bottom) {
            py = std::max(kEdgeMargin, max_bottom - ph);
        }
        const float right_x = std::max(kEdgeMargin, vw - kEdgeMargin - pw);
        const float right_y = has_mode_card ? (card_bottom_edge + gap) : kEdgeMargin;
        const Rect candidates[] = {
            clamp_rect(Rect{kEdgeMargin, py, pw, ph}, vw, vh),
            clamp_rect(Rect{kEdgeMargin, std::max(kEdgeMargin, max_bottom - ph), pw, ph}, vw, vh),
            clamp_rect(Rect{kEdgeMargin, feed_y, pw, ph}, vw, vh),
            clamp_rect(Rect{right_x, right_y, pw, ph}, vw, vh),
            clamp_rect(Rect{right_x, std::max(kEdgeMargin, vh - kEdgeMargin - ph), pw, ph}, vw, vh),
        };
        Rect prect{};
        bool found_clear = false;
        for (const Rect& cand : candidates) {
            if (!state.safe_zones.overlaps_any(cand, vw, vh)) {
                prect = cand;
                found_clear = true;
                break;
            }
        }
        if (found_clear) {
            draw_framed_panel(list, prect, theme, accent, 1.0f, "rules_popup");
            list.push_clip(prect, "rules_popup");

            const float bar_w = theme.shape.accent_bar_width;
            if (p_hdr_h > 0.0f) {
                list.fill_rect(Rect{prect.x + bar_w, prect.y + bw, std::max(0.0f, prect.w - bar_w - bw), p_hdr_h},
                               ColorToken::SurfaceHeader, 1.0f, "rules_popup");
                list.line(prect.x, prect.y + p_hdr_h, prect.right(), prect.y + p_hdr_h, bw, ColorToken::BorderSubtle,
                          1.0f, "rules_popup");
            }
            const float pix = prect.x + pad * 0.75f + bar_w * 0.6f;
            const float piw = std::max(0.0f, prect.right() - pix - pad * 0.75f);
            float hy = prect.y + pad * 0.35f;
            if (!popup_title.empty()) {
                draw_text_a11y(list, Rect{pix, hy, piw, small_lh}, popup_title, small_sz, true, true, accent, 1.0f,
                                  measurer, "rules_popup");
                hy += small_lh;
            }
            if (has_sub) {
                draw_text_a11y(list, Rect{pix, hy, piw, small_lh}, popup.subtitle, tiny_sz, false, true,
                                  ColorToken::TextSecondary, 1.0f, measurer, "rules_popup");
            }

            const float ftr_y = prect.bottom() - p_ftr_h;
            float ry = prect.y + p_hdr_h + pad * 0.35f;
            for (std::size_t i = 0u; i < vis_rows; ++i) {
                const MenuRow& row = popup.rows[i];
                const bool new_grp = row.group.size() > 1u && (i == 0u || row.group != popup.rows[i - 1u].group);
                if (new_grp) {
                    if (ry + p_sec_h > ftr_y) break;
                    const std::string grp = apply_text_case(row.group, upper);
                    draw_text_a11y(list, Rect{pix, ry, piw, p_sec_h}, grp, tiny_sz, true, true, accent, 1.0f,
                                      measurer, "rules_popup");
                    ry += p_sec_h;
                }
                if (ry + p_row_h > ftr_y + 1.0f) break;
                float pill_reserve = 0.0f;
                const std::string pill_text = format_row_pill(row);
                if (!pill_text.empty()) {
                    const float pill_pad = bw + 4.0f;
                    const float raw_pill_w = text_width(eff_measurer, pill_text, tiny_sz, true) + pill_pad * 2.0f;
                    const float pill_w = std::min(raw_pill_w, std::max(36.0f, piw * 0.42f));
                    const float pill_h = std::min(p_row_h - 2.0f, tiny_sz + bw * 2.0f + 4.0f);
                    const float px_pill = pix + piw - pill_w;
                    if (px_pill > pix + 48.0f) {
                        const ColorToken ptok = row.disabled
                                                    ? ColorToken::TextDisabled
                                                    : menu_row_tone_color_token(row.tone, row.risky);
                        const Rect pill_rect{px_pill, ry + (p_row_h - pill_h) * 0.5f, pill_w, pill_h};
                        list.fill_rect(pill_rect, ColorToken::SurfaceInput, 1.0f, "rules_popup_row");
                        list.outline_rect(pill_rect, bw, ptok, 1.0f, "rules_popup_row");
                        draw_text_a11y(
                            list,
                            Rect{px_pill + pill_pad, pill_rect.y + (pill_h - tiny_sz * 0.875f) * 0.5f,
                                 std::max(0.0f, pill_w - pill_pad * 2.0f), small_lh},
                            pill_text, tiny_sz, true, true, ptok, 1.0f, measurer, "rules_popup_row");
                        pill_reserve = pill_w + 8.0f;
                    }
                }
                draw_text_a11y(list, Rect{pix, ry + 1.0f, std::max(0.0f, piw - pill_reserve), p_row_h}, row.label,
                                  small_sz, false, true, ColorToken::TextPrimary, 1.0f, measurer, "rules_popup_row");
                ry += p_row_h;
            }
            if (has_ftr) {
                list.line(prect.x, ftr_y, prect.right(), ftr_y, bw, ColorToken::BorderSubtle, 1.0f, "rules_popup");
                draw_text_a11y(list, Rect{pix, ftr_y + pad * 0.2f, piw, small_lh}, popup.footer_hint, tiny_sz, false,
                                  true, ColorToken::TextSecondary, 1.0f, measurer, "rules_popup");
            }
            list.pop_clip();
        }
    }

    // 12. Passive game-supplied custom HUD mini-cards (single-player or multiplayer, zero input capture).
    if (has_custom_panels && roster.empty() && !has_menu && !has_wheel && !has_radial_wheel) {
        float tl_y = feed_y;
        float tr_y = mode_card_drawn ? (mode_card_rect.bottom() + gap) : kEdgeMargin;
        float bl_y = radar_drawn ? std::min(bl_stack_y, ry0 - gap) : bl_stack_y;
        if (chat.open) bl_y = std::min(bl_y, chat_top - gap);
        float br_y = vh - kEdgeMargin;
        for (const SafeZone& z : state.safe_zones.zones) {
            if (z.kind == SafeZoneKind::BottomRightHud && z.h_frac > 0.0f) {
                br_y = std::min(br_y, z.y_frac * vh - gap);
            }
        }
        const float bar_w = theme.shape.accent_bar_width;
        std::vector<Rect> placed_custom_rects;
        placed_custom_rects.reserve(state.custom_panels.size());
        struct AnchorCandidate {
            CustomHudAnchor corner = CustomHudAnchor::TopLeft;
            Rect rect;
        };
        auto overlaps_placed_custom = [&](const Rect& r) noexcept {
            for (const Rect& pr : placed_custom_rects) {
                if (pr.x < r.right() && pr.right() > r.x && pr.y < r.bottom() && pr.bottom() > r.y) {
                    return true;
                }
            }
            return false;
        };
        for (const CustomHudPanel& cp : state.custom_panels) {
            if (!cp.visible || (panel.photo_mode && !cp.persist_in_photo_mode)) continue;
            const bool non_empty =
                !cp.title.empty() || !cp.subtitle.empty() || cp.progress_fraction >= 0.0f || !cp.rows.empty();
            if (!non_empty) continue;

            const std::string c_title = apply_text_case(cp.title, upper);
            const bool has_sub = !cp.subtitle.empty();
            const bool has_prog = cp.progress_fraction >= 0.0f;
            const float max_cw = std::max(0.0f, std::min(300.0f, vw - kEdgeMargin * 2.0f));
            const float min_cw = std::min(168.0f, max_cw);
            float wanted_cw = min_cw;
            if (!c_title.empty()) {
                wanted_cw = std::max(wanted_cw, text_width(eff_measurer, c_title, small_sz, true) + pad * 2.2f + bar_w);
            }
            if (has_sub) {
                wanted_cw = std::max(wanted_cw, text_width(eff_measurer, cp.subtitle, tiny_sz) + pad * 2.2f + bar_w);
            }
            if (has_prog && !cp.progress_label.empty()) {
                wanted_cw = std::max(wanted_cw, text_width(eff_measurer, cp.progress_label, tiny_sz, true) + pad * 2.4f + bar_w);
            }
            for (const MenuRow& row : cp.rows) {
                float rw = text_width(eff_measurer, row.label, small_sz) + pad * 2.2f + bar_w;
                const std::string pill = format_row_pill(row);
                if (!pill.empty()) {
                    rw += std::min(110.0f, text_width(eff_measurer, pill, tiny_sz, true) + bw * 2.0f + 10.0f) + 10.0f;
                }
                wanted_cw = std::max(wanted_cw, rw);
            }
            const float cw = std::clamp(wanted_cw, min_cw, max_cw);
            const float c_hdr_h = c_title.empty() ? 0.0f : (small_lh + pad * 0.5f);
            const float c_sub_h = has_sub ? (tiny_sz + 4.0f) : 0.0f;
            const float c_prog_h = has_prog ? (small_lh + 6.0f) : 0.0f;
            const float c_row_h = std::max(small_lh + 1.0f, tiny_sz + 6.0f);
            const std::size_t vis_crows = std::min<std::size_t>(cp.rows.size(), 8u);
            const float max_ch = std::max(0.0f, vh - kEdgeMargin * 2.0f);
            const float ch = std::min(max_ch, c_hdr_h + c_sub_h + c_prog_h +
                                                  static_cast<float>(vis_crows) * c_row_h + pad * 0.75f);

            const float left_x = kEdgeMargin;
            const float right_x = std::max(kEdgeMargin, vw - kEdgeMargin - cw);
            AnchorCandidate cands[4]{};
            if (cp.anchor == CustomHudAnchor::TopLeft) {
                cands[0] = {CustomHudAnchor::TopLeft, clamp_rect(Rect{left_x, tl_y, cw, ch}, vw, vh)};
                cands[1] = {CustomHudAnchor::TopRight, clamp_rect(Rect{right_x, tr_y, cw, ch}, vw, vh)};
                cands[2] = {CustomHudAnchor::BottomLeft,
                            clamp_rect(Rect{left_x, std::max(kEdgeMargin, bl_y - ch), cw, ch}, vw, vh)};
                cands[3] = {CustomHudAnchor::BottomRight,
                            clamp_rect(Rect{right_x, std::max(kEdgeMargin, br_y - ch), cw, ch}, vw, vh)};
            } else if (cp.anchor == CustomHudAnchor::TopRight) {
                cands[0] = {CustomHudAnchor::TopRight, clamp_rect(Rect{right_x, tr_y, cw, ch}, vw, vh)};
                cands[1] = {CustomHudAnchor::BottomRight,
                            clamp_rect(Rect{right_x, std::max(kEdgeMargin, br_y - ch), cw, ch}, vw, vh)};
                cands[2] = {CustomHudAnchor::TopLeft, clamp_rect(Rect{left_x, tl_y, cw, ch}, vw, vh)};
                cands[3] = {CustomHudAnchor::BottomLeft,
                            clamp_rect(Rect{left_x, std::max(kEdgeMargin, bl_y - ch), cw, ch}, vw, vh)};
            } else if (cp.anchor == CustomHudAnchor::BottomLeft) {
                cands[0] = {CustomHudAnchor::BottomLeft,
                            clamp_rect(Rect{left_x, std::max(kEdgeMargin, bl_y - ch), cw, ch}, vw, vh)};
                cands[1] = {CustomHudAnchor::TopLeft, clamp_rect(Rect{left_x, tl_y, cw, ch}, vw, vh)};
                cands[2] = {CustomHudAnchor::BottomRight,
                            clamp_rect(Rect{right_x, std::max(kEdgeMargin, br_y - ch), cw, ch}, vw, vh)};
                cands[3] = {CustomHudAnchor::TopRight, clamp_rect(Rect{right_x, tr_y, cw, ch}, vw, vh)};
            } else {
                cands[0] = {CustomHudAnchor::BottomRight,
                            clamp_rect(Rect{right_x, std::max(kEdgeMargin, br_y - ch), cw, ch}, vw, vh)};
                cands[1] = {CustomHudAnchor::TopRight, clamp_rect(Rect{right_x, tr_y, cw, ch}, vw, vh)};
                cands[2] = {CustomHudAnchor::BottomLeft,
                            clamp_rect(Rect{left_x, std::max(kEdgeMargin, bl_y - ch), cw, ch}, vw, vh)};
                cands[3] = {CustomHudAnchor::TopLeft, clamp_rect(Rect{left_x, tl_y, cw, ch}, vw, vh)};
            }

            Rect crect{};
            CustomHudAnchor placed_corner = cp.anchor;
            bool placed = false;
            for (const AnchorCandidate& cand : cands) {
                if (!state.safe_zones.overlaps_any(cand.rect, vw, vh) && !overlaps_placed_custom(cand.rect) &&
                    !overlaps_any_rect(cand.rect, hud_occupied)) {
                    crect = cand.rect;
                    placed_corner = cand.corner;
                    placed = true;
                    break;
                }
            }
            if (!placed) continue;

            if (placed_corner == CustomHudAnchor::TopLeft) {
                tl_y = std::max(tl_y, crect.bottom() + gap * 0.75f);
            } else if (placed_corner == CustomHudAnchor::TopRight) {
                tr_y = std::max(tr_y, crect.bottom() + gap * 0.75f);
            } else if (placed_corner == CustomHudAnchor::BottomLeft) {
                bl_y = std::min(bl_y, crect.y - gap * 0.75f);
            } else if (placed_corner == CustomHudAnchor::BottomRight) {
                br_y = std::min(br_y, crect.y - gap * 0.75f);
            }
            placed_custom_rects.push_back(crect);
            hud_occupied.push_back(crect);

            const ColorToken c_accent = accent_color_token(cp.accent);
            draw_framed_panel(list, crect, theme, c_accent, opaque_surfaces ? 1.0f : 0.96f, "custom_panel");
            list.push_clip(crect, "custom_panel");
            const float cix = crect.x + pad * 0.75f + bar_w * 0.6f;
            const float ciw = std::max(0.0f, crect.right() - cix - pad * 0.75f);
            float cy = crect.y;
            if (c_hdr_h > 0.0f) {
                list.fill_rect(Rect{crect.x + bar_w, crect.y + bw, std::max(0.0f, crect.w - bar_w - bw), c_hdr_h},
                               ColorToken::SurfaceHeader, opaque_surfaces ? 1.0f : 0.96f, "custom_panel");
                list.line(crect.x, crect.y + c_hdr_h, crect.right(), crect.y + c_hdr_h, bw, ColorToken::BorderSubtle,
                          1.0f, "custom_panel");
                draw_text_a11y(list, Rect{cix, crect.y + pad * 0.25f, ciw, small_lh}, c_title, small_sz, true, true,
                                  c_accent, 1.0f, measurer, "custom_panel");
                cy += c_hdr_h;
            }
            cy += pad * 0.35f;
            if (has_sub && cy + c_sub_h <= crect.bottom()) {
                draw_text_a11y(list, Rect{cix, cy, ciw, c_sub_h}, cp.subtitle, tiny_sz, false, true,
                                  ColorToken::TextSecondary, 1.0f, measurer, "custom_panel");
                cy += c_sub_h;
            }
            if (has_prog && cy + c_prog_h <= crect.bottom()) {
                const float bh = small_lh + 2.0f;
                const Rect track{cix, cy + 1.0f, ciw, bh};
                const float frac = std::clamp(cp.progress_fraction, 0.0f, 1.0f);
                list.fill_rect(track, ColorToken::SurfaceInput, 1.0f, "custom_panel");
                if (frac > 0.005f) {
                    list.fill_rect(Rect{track.x, track.y, track.w * frac, track.h}, c_accent, 0.85f, "custom_panel");
                }
                list.outline_rect(track, bw, ColorToken::BorderDefault, 1.0f, "custom_panel");
                if (!cp.progress_label.empty()) {
                    const float raw_lw = text_width(eff_measurer, cp.progress_label, tiny_sz, true);
                    const float lbl_w = std::min(std::max(0.0f, track.w - bw * 2.0f - 4.0f), raw_lw + 10.0f);
                    const float px = track.x + std::max(bw + 2.0f, (track.w - lbl_w) * 0.5f);
                    list.fill_rect(Rect{px, track.y + bw, lbl_w, std::max(0.0f, track.h - bw * 2.0f)},
                                   ColorToken::SurfaceCard, opaque_surfaces ? 1.0f : 0.92f, "custom_panel");
                    draw_text_a11y(list,
                                      Rect{px + 4.0f, track.y + (track.h - tiny_sz * 0.875f) * 0.5f,
                                           std::max(0.0f, lbl_w - 8.0f), small_lh},
                                      cp.progress_label, tiny_sz, true, true, ColorToken::TextPrimary, 1.0f, measurer,
                                      "custom_panel");
                }
                cy += c_prog_h;
            }
            for (std::size_t ri = 0u; ri < vis_crows; ++ri) {
                if (cy + c_row_h > crect.bottom() + 0.5f) break;
                const MenuRow& row = cp.rows[ri];
                float pill_reserve = 0.0f;
                const std::string pill_text = format_row_pill(row);
                if (!pill_text.empty()) {
                    const float pill_pad = bw + 4.0f;
                    const float raw_pw = text_width(eff_measurer, pill_text, tiny_sz, true) + pill_pad * 2.0f;
                    const float pill_w = std::min(raw_pw, std::max(32.0f, ciw * 0.55f));
                    const float pill_h = std::min(c_row_h - 2.0f, tiny_sz + bw * 2.0f + 3.0f);
                    const float px_pill = cix + ciw - pill_w;
                    if (px_pill > cix + 36.0f) {
                        const ColorToken ptok = row.disabled
                                                    ? ColorToken::TextDisabled
                                                    : menu_row_tone_color_token(row.tone, row.risky);
                        const Rect pill_rect{px_pill, cy + (c_row_h - pill_h) * 0.5f, pill_w, pill_h};
                        list.fill_rect(pill_rect, ColorToken::SurfaceInput, 1.0f, "custom_panel_row");
                        list.outline_rect(pill_rect, bw, ptok, 1.0f, "custom_panel_row");
                        draw_text_a11y(
                            list,
                            Rect{px_pill + pill_pad, pill_rect.y + (pill_h - tiny_sz * 0.875f) * 0.5f,
                                 std::max(0.0f, pill_w - pill_pad * 2.0f), small_lh},
                            pill_text, tiny_sz, true, true, ptok, 1.0f, measurer, "custom_panel_row");
                        pill_reserve = pill_w + 6.0f;
                    }
                }
                draw_text_a11y(list, Rect{cix, cy + 1.0f, std::max(0.0f, ciw - pill_reserve), c_row_h}, row.label,
                                  small_sz, false, true, ColorToken::TextPrimary, 1.0f, measurer, "custom_panel_row");
                cy += c_row_h;
            }
            list.pop_clip();
        }
    }

    // 13. Live theme settings preview panel (message, card, selected row, font sample, sliders, contrast, revert).
    if (has_theme_preview) {
        const ThemePreviewOverlayState& tp = state.theme_preview;
        const float max_right_w = qmenu_drawn ? (vw - kEdgeMargin - (qmenu_drawn_rect.right() + gap))
                                              : (vw - kEdgeMargin * 2.0f);
        float px = kEdgeMargin;
        float pw = std::min(460.0f, std::max(0.0f, vw - kEdgeMargin * 2.0f));
        if (qmenu_drawn && max_right_w >= 220.0f) {
            pw = std::min(460.0f, max_right_w);
            px = qmenu_drawn_rect.right() + gap;
        } else {
            px = std::max(kEdgeMargin, (vw - pw) * 0.5f);
        }

        const float bar_w = theme.shape.accent_bar_width;
        const float p_hdr_h = small_lh + pad * 0.7f;
        const float p_msg_h = tp.message_text.empty() ? 0.0f : (small_lh + pad * 0.6f + 6.0f);
        const float p_card_h =
            (tp.card_title.empty() && tp.card_body.empty()) ? 0.0f : (small_lh * 2.0f + pad * 1.1f + 12.0f);
        const float p_row_h = tp.selected_row_label.empty() ? 0.0f : (line_h + 6.0f);
        const float p_font_h = tp.font_sample.empty() ? 0.0f : (line_h + 6.0f);
        const float p_editor_h = tp.show_color_editor ? (small_lh + 4.0f * (small_lh + 5.0f) + 12.0f) : 0.0f;
        const float p_contrast_h = tp.contrast_summary.empty() ? 0.0f : (small_lh + pad * 0.6f + 4.0f);
        const float p_revert_h = tp.revert_banner.empty() ? 0.0f : (small_lh + pad * 0.7f + 4.0f);
        const float wanted_h =
            p_hdr_h + p_msg_h + p_card_h + p_row_h + p_font_h + p_editor_h + p_contrast_h + p_revert_h + pad * 1.6f;
        const float ph = std::min(std::max(0.0f, vh - kEdgeMargin * 2.0f), wanted_h);
        const float py = qmenu_drawn ? std::clamp(qmenu_drawn_rect.y, kEdgeMargin, std::max(kEdgeMargin, vh - kEdgeMargin - ph))
                                     : std::max(kEdgeMargin, (vh - ph) * 0.5f);

        const Rect prect = clamp_rect(Rect{px, py, pw, ph}, vw, vh);
        draw_framed_panel(list, prect, theme, ColorToken::AccentCyan, 1.0f, "theme_preview");
        list.push_clip(prect, "theme_preview");

        list.fill_rect(Rect{prect.x + bar_w, prect.y + bw, std::max(0.0f, prect.w - bar_w - bw), p_hdr_h},
                       ColorToken::SurfaceHeader, 1.0f, "theme_preview");
        list.line(prect.x, prect.y + p_hdr_h, prect.right(), prect.y + p_hdr_h, bw, ColorToken::BorderSubtle, 1.0f,
                  "theme_preview");
        const float ix = prect.x + pad + bar_w * 0.5f;
        const float iw = std::max(0.0f, prect.right() - ix - pad);
        draw_text_a11y(list, Rect{ix, prect.y + pad * 0.35f, iw, small_lh}, apply_text_case(tp.title, upper),
                          small_sz, true, true, ColorToken::AccentCyan, 1.0f, measurer, "theme_preview");

        float cy = prect.y + p_hdr_h + pad * 0.55f;

        if (!tp.message_text.empty() && cy + small_lh + pad * 0.5f <= prect.bottom()) {
            const float mh = small_lh + pad * 0.5f;
            const Rect mrect{ix, cy, iw, mh};
            const ColorToken mtok = message_color_token(tp.message_kind);
            list.fill_rect(mrect, ColorToken::SurfaceCard, 1.0f, "theme_preview");
            list.outline_rect(mrect, bw, ColorToken::BorderSubtle, 1.0f, "theme_preview");
            list.fill_rect(Rect{mrect.x, mrect.y, std::min(3.0f, mrect.w), mrect.h}, mtok, 1.0f, "theme_preview");
            draw_text_a11y(list,
                              Rect{mrect.x + pad * 0.7f + 3.0f, mrect.y + pad * 0.25f,
                                   std::max(0.0f, mrect.w - pad * 1.4f - 3.0f), small_lh},
                              tp.message_text, small_sz, false, true, mtok, 1.0f, measurer, "theme_preview");
            cy += mh + 6.0f;
        }

        if ((!tp.card_title.empty() || !tp.card_body.empty()) && cy + small_lh * 2.0f + pad * 0.7f <= prect.bottom()) {
            const float ch = small_lh * 2.0f + pad * 0.9f + 6.0f;
            const Rect crect{ix, cy, iw, ch};
            list.fill_rect(crect, ColorToken::SurfaceCard, 1.0f, "theme_preview");
            list.outline_rect(crect, bw, ColorToken::BorderDefault, 1.0f, "theme_preview");
            const float cix = crect.x + pad * 0.7f;
            const float ciw = std::max(0.0f, crect.w - pad * 1.4f);
            draw_text_a11y(list, Rect{cix, crect.y + pad * 0.35f, ciw, small_lh},
                              apply_text_case(tp.card_title, upper), small_sz, true, true, ColorToken::TextPrimary,
                              1.0f, measurer, "theme_preview");
            draw_text_a11y(list, Rect{cix, crect.y + pad * 0.35f + small_lh, ciw, small_lh}, tp.card_body,
                              tiny_sz, false, true, ColorToken::TextSecondary, 1.0f, measurer, "theme_preview");
            static constexpr ColorToken kSwatches[4] = {ColorToken::AccentLime, ColorToken::AccentRed,
                                                        ColorToken::AccentCyan, ColorToken::AccentGold};
            const float sw = std::min(36.0f, std::max(8.0f, (ciw - 12.0f) * 0.25f));
            for (int si = 0; si < 4; ++si) {
                list.fill_rect(Rect{cix + static_cast<float>(si) * (sw + 4.0f), crect.bottom() - 7.0f, sw, 4.0f},
                               kSwatches[si], 1.0f, "theme_preview");
            }
            cy += ch + 6.0f;
        }

        if (!tp.selected_row_label.empty() && cy + line_h <= prect.bottom()) {
            const Rect rrect{ix, cy, iw, line_h};
            list.fill_rect(rrect, ColorToken::SelectionFill, 1.0f, "theme_preview");
            list.outline_rect(rrect, bw, ColorToken::BorderFocus, 1.0f, "theme_preview");
            list.fill_rect(Rect{rrect.x, rrect.y, std::min(3.0f, rrect.w), rrect.h}, ColorToken::SelectionIndicator,
                           1.0f, "theme_preview");
            const float val_w = tp.selected_row_value.empty()
                                    ? 0.0f
                                    : std::min(iw * 0.4f, text_width(eff_measurer, tp.selected_row_value, tiny_sz, true) +
                                                              8.0f);
            draw_text_a11y(list,
                              Rect{rrect.x + 8.0f, rrect.y + 1.0f, std::max(0.0f, rrect.w - val_w - 14.0f), line_h},
                              tp.selected_row_label, small_sz, true, true, ColorToken::TextPrimary, 1.0f, measurer,
                              "theme_preview");
            if (val_w > 0.0f) {
                draw_text_a11y(list, Rect{rrect.right() - val_w - 4.0f, rrect.y + 2.0f, val_w, small_lh},
                                  tp.selected_row_value, tiny_sz, true, true, ColorToken::TextSecondary, 1.0f, measurer,
                                  "theme_preview");
            }
            cy += line_h + 6.0f;
        }

        if (!tp.font_sample.empty() && cy + line_h <= prect.bottom()) {
            draw_text_a11y(list, Rect{ix, cy, iw, line_h}, tp.font_sample, body_sz, false, true,
                              ColorToken::TextPrimary, 1.0f, measurer, "theme_preview");
            cy += line_h + 6.0f;
        }

        if (tp.show_color_editor && cy + small_lh <= prect.bottom()) {
            const float hex_w = std::min(iw * 0.45f, text_width(eff_measurer, tp.editing_hex, small_sz, true) + 6.0f);
            draw_text_a11y(list, Rect{ix, cy, std::max(0.0f, iw - hex_w - 6.0f), small_lh}, tp.editing_label,
                              small_sz, true, true, ColorToken::TextPrimary, 1.0f, measurer, "theme_preview");
            draw_text_a11y(list, Rect{ix + iw - hex_w, cy, hex_w, small_lh}, tp.editing_hex, small_sz, true, true,
                              ColorToken::AccentGold, 1.0f, measurer, "theme_preview");
            cy += small_lh + 4.0f;
            static constexpr const char* kChanLabels[4] = {"R", "G", "B", "A"};
            const int vals[4] = {tp.slider_r, tp.slider_g, tp.slider_b, tp.slider_a};
            for (int ci = 0; ci < 4; ++ci) {
                if (cy + small_lh > prect.bottom()) break;
                const bool active = (tp.active_slider == ci);
                draw_text_a11y(list, Rect{ix, cy, 14.0f, small_lh}, kChanLabels[ci], tiny_sz, active, true,
                                  active ? ColorToken::AccentCyan : ColorToken::TextSecondary, 1.0f, measurer,
                                  "theme_preview");
                const float val_box_w = 30.0f;
                const float track_x = ix + 16.0f;
                const float track_w = std::max(10.0f, iw - 16.0f - val_box_w - 6.0f);
                const Rect track{track_x, cy + 2.0f, track_w, std::max(6.0f, small_lh - 4.0f)};
                list.fill_rect(track, ColorToken::SurfaceInput, 1.0f, "theme_preview");
                const float frac = std::clamp(static_cast<float>(vals[ci]) / 255.0f, 0.0f, 1.0f);
                if (frac > 0.005f) {
                    list.fill_rect(Rect{track.x, track.y, track.w * frac, track.h},
                                   active ? ColorToken::SelectionIndicator : ColorToken::AccentCyan, 0.9f,
                                   "theme_preview");
                }
                list.outline_rect(track, bw, active ? ColorToken::BorderFocus : ColorToken::BorderDefault, 1.0f,
                                  "theme_preview");
                draw_text_a11y(list, Rect{track.right() + 6.0f, cy, val_box_w, small_lh}, std::to_string(vals[ci]),
                                  tiny_sz, active, true, ColorToken::TextPrimary, 1.0f, measurer, "theme_preview");
                cy += small_lh + 5.0f;
            }
            cy += 4.0f;
        }

        if (!tp.contrast_summary.empty() && cy + small_lh + pad * 0.4f <= prect.bottom()) {
            const float bh = small_lh + pad * 0.45f;
            const Rect brect{ix, cy, iw, bh};
            const ColorToken ctok = tp.contrast_warning ? ColorToken::StatusBad : ColorToken::StatusGood;
            list.fill_rect(brect, ColorToken::SurfaceCard, 1.0f, "theme_preview");
            list.outline_rect(brect, bw, ctok, 1.0f, "theme_preview");
            draw_text_a11y(list,
                              Rect{brect.x + pad * 0.5f, brect.y + pad * 0.2f,
                                   std::max(0.0f, brect.w - pad), small_lh},
                              tp.contrast_summary, tiny_sz, true, true, ctok, 1.0f, measurer, "theme_preview");
            cy += bh + 4.0f;
        }

        if (!tp.revert_banner.empty() && cy + small_lh + pad * 0.5f <= prect.bottom()) {
            const float rh = small_lh + pad * 0.55f;
            const Rect rrect{ix, cy, iw, rh};
            list.fill_rect(rrect, ColorToken::SurfaceCard, 1.0f, "theme_preview");
            list.fill_rect(Rect{rrect.x, rrect.y, std::min(3.5f, rrect.w), rrect.h}, ColorToken::StatusBad, 1.0f,
                           "theme_preview");
            list.outline_rect(rrect, bw, ColorToken::StatusBad, 1.0f, "theme_preview");
            draw_text_a11y(list,
                              Rect{rrect.x + pad * 0.6f + 3.0f, rrect.y + pad * 0.25f,
                                   std::max(0.0f, rrect.w - pad * 1.2f - 3.0f), small_lh},
                              tp.revert_banner, tiny_sz, true, true, ColorToken::StatusBad, 1.0f, measurer,
                              "theme_preview");
        }

        list.pop_clip();
    }

    return list;
}

} // namespace psynet_ui
