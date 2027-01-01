#include "psynet_ui/radial_wheel.h"

#include "psynet_ui/strings.h"
#include "psynet_ui/untrusted.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kMouseDeadZone = 18.0f;
constexpr float kMouseMaxReach = 60.0f;
constexpr float kHysteresisFactor = 0.58f;

std::size_t effective_wheel_count(const std::vector<RadialWheelItem>& items) noexcept {
    return std::min(items.size(), kMaxWheelItems);
}

int find_item_index_by_id(const std::vector<RadialWheelItem>& items, const std::string& id) {
    if (id.empty()) return -1;
    const std::size_t count = effective_wheel_count(items);
    for (std::size_t i = 0u; i < count; ++i) {
        if (items[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int find_equipped_index(const std::vector<RadialWheelItem>& items) {
    const std::size_t count = effective_wheel_count(items);
    for (std::size_t i = 0u; i < count; ++i) {
        if (items[i].equipped && !items[i].disabled) return static_cast<int>(i);
    }
    return -1;
}

PhysicalKey digit_key_for_index(std::size_t idx) noexcept {
    switch (idx) {
    case 0u: return PhysicalKey::Digit1;
    case 1u: return PhysicalKey::Digit2;
    case 2u: return PhysicalKey::Digit3;
    case 3u: return PhysicalKey::Digit4;
    case 4u: return PhysicalKey::Digit5;
    case 5u: return PhysicalKey::Digit6;
    case 6u: return PhysicalKey::Digit7;
    case 7u: return PhysicalKey::Digit8;
    case 8u: return PhysicalKey::Digit9;
    default: return PhysicalKey::None;
    }
}

bool rising_action(UiAction action, const InputBindings& bindings, const KeyStateSet& now_keys,
                   const KeyStateSet& prev_keys, std::uint32_t now_pad, std::uint32_t prev_pad,
                   const MouseInput& mouse) {
    MouseInput empty_mouse;
    const bool held_now = bindings.is_action_held(action, now_keys, now_pad, mouse, false);
    const bool held_prev = bindings.is_action_held(action, prev_keys, prev_pad, empty_mouse, false);
    return held_now && !held_prev;
}

} // namespace

const StringCatalog& RadialWheelController::effective_strings() const {
    return strings_ ? *strings_ : default_english_catalog();
}

void RadialWheelController::reset_pointer() noexcept {
    mouse_x_ = 0.0f;
    mouse_y_ = 0.0f;
}

void RadialWheelController::begin_close(bool start_guard) noexcept {
    open_ = false;
    reset_pointer();
    if (start_guard && config_.release_guard_sec > 0.0f) {
        release_guard_remaining_ = config_.release_guard_sec;
    }
}

void RadialWheelController::open(const std::vector<RadialWheelItem>& items) {
    if (effective_wheel_count(items) == 0u) {
        begin_close(false);
        selected_index_ = -1;
        selected_item_id_.clear();
        return;
    }
    open_ = true;
    reset_pointer();
    release_guard_remaining_ = 0.0f;
    if (config_.preselect_equipped) {
        const int eq = find_equipped_index(items);
        if (eq >= 0) {
            select_slot(eq, items);
            return;
        }
    }
    if (config_.allow_center_cancel) {
        selected_index_ = -1;
        selected_item_id_.clear();
    } else {
        select_slot(0, items);
    }
}

void RadialWheelController::close(bool cancelled) noexcept {
    (void)cancelled;
    begin_close(true);
}

void RadialWheelController::select_slot(int index, const std::vector<RadialWheelItem>& items) {
    if (index < 0 || index >= static_cast<int>(effective_wheel_count(items))) {
        selected_index_ = -1;
        selected_item_id_.clear();
        return;
    }
    selected_index_ = index;
    selected_item_id_ = items[static_cast<std::size_t>(index)].id;
}

void RadialWheelController::step_slot(int delta, const std::vector<RadialWheelItem>& items) {
    const std::size_t count = effective_wheel_count(items);
    if (count == 0u) {
        selected_index_ = -1;
        selected_item_id_.clear();
        return;
    }
    const int n = static_cast<int>(count);
    int next = 0;
    if (selected_index_ < 0 || selected_index_ >= n) {
        next = (delta >= 0) ? 0 : (n - 1);
    } else {
        next = (selected_index_ + delta) % n;
        if (next < 0) next += n;
    }
    select_slot(next, items);
}

void RadialWheelController::sync_items(const std::vector<RadialWheelItem>& items) {
    const std::size_t count = effective_wheel_count(items);
    if (count == 0u) {
        selected_index_ = -1;
        selected_item_id_.clear();
        if (open_) begin_close(false);
        return;
    }
    if (!selected_item_id_.empty()) {
        const int idx = find_item_index_by_id(items, selected_item_id_);
        if (idx >= 0) {
            selected_index_ = idx;
        } else {
            selected_index_ = -1;
            selected_item_id_.clear();
        }
    } else if (selected_index_ >= static_cast<int>(count)) {
        selected_index_ = -1;
    }
}

int RadialWheelController::slot_from_angle(float x, float y, int count, int current) const noexcept {
    if (count <= 0) return -1;
    const float slice = kTwoPi / static_cast<float>(count);
    float angle = std::atan2(x, -y); // 0 = 12 o'clock, clockwise
    if (angle < 0.0f) angle += kTwoPi;
    if (current >= 0 && current < count) {
        float off = std::fabs(angle - static_cast<float>(current) * slice);
        if (off > kTwoPi * 0.5f) off = kTwoPi - off;
        if (off < slice * kHysteresisFactor) return current;
    }
    return static_cast<int>(std::lround(angle / slice)) % count;
}

RadialWheelStepResult RadialWheelController::handle_input(const InputFrame& frame, bool trigger_held,
                                                          const std::vector<RadialWheelItem>& items,
                                                          const InputBindings& bindings) {
    RadialWheelStepResult res;
    const std::size_t count = effective_wheel_count(items);
    const int count_i = static_cast<int>(count);
    const float dt = (std::isfinite(frame.dt_sec) && frame.dt_sec > 0.0f) ? frame.dt_sec : 0.0f;
    device_tracker_.update(frame);

    const bool trigger_pressed = trigger_held && !prev_trigger_held_;
    const bool trigger_released = !trigger_held && prev_trigger_held_;
    if (!trigger_held) {
        ignore_trigger_until_release_ = false;
    }

    // Analog stick drives direct radial aiming below, so keep button edge tracking purely digital.
    const std::uint32_t combined_pad = frame.pad_buttons;
    const bool pick_held =
        frame.mouse.held || bindings.is_action_held(UiAction::Pick, frame.keys, combined_pad, frame.mouse, false) ||
        bindings.is_action_held(UiAction::Confirm, frame.keys, combined_pad, frame.mouse, false);

    auto finalize_commit = [&](int slot_idx) {
        const RadialWheelItem& item = items[static_cast<std::size_t>(slot_idx)];
        res.committed = true;
        res.committed_item_id = item.id;
        res.committed_action_id = item.action_id.empty() ? config_.action_id : item.action_id;
        res.committed_action_arg = item.action_arg;
        res.selected_index = slot_idx;
        res.selected_item_id = item.id;
        if (config_.close_on_pick || config_.trigger_mode == RadialWheelTriggerMode::HoldToSelect) {
            begin_close(true);
        }
    };

    if (!open_) {
        if (release_guard_remaining_ > 0.0f) {
            release_guard_remaining_ = std::max(0.0f, release_guard_remaining_ - dt);
            if (!pick_held && !trigger_held) {
                release_guard_remaining_ = 0.0f;
            }
        }
        if (trigger_pressed && !ignore_trigger_until_release_ && frame.focused && !frame.game_menu_open &&
            count > 0u) {
            open(items);
        }
        prev_trigger_held_ = trigger_held;
        prev_keys_ = frame.keys;
        prev_pad_ = combined_pad;
        res.open = open_;
        res.selected_index = selected_index_;
        res.selected_item_id = selected_item_id_;
        res.hide_input_from_game = open_ || (release_guard_remaining_ > 0.0f && (pick_held || trigger_held));
        return res;
    }

    sync_items(items);
    if (!open_) {
        res.cancelled = true;
        prev_trigger_held_ = trigger_held;
        prev_keys_ = frame.keys;
        prev_pad_ = combined_pad;
        return res;
    }

    // Focus loss or the game's own menu always cancels safely without committing.
    if (!frame.focused || frame.game_menu_open || frame.mouse.lost_focus) {
        if (trigger_held) ignore_trigger_until_release_ = true;
        begin_close(true);
        res.cancelled = true;
        prev_trigger_held_ = trigger_held;
        prev_keys_ = frame.keys;
        prev_pad_ = combined_pad;
        return res;
    }

    const bool back_pressed =
        frame.mouse.cancelled ||
        rising_action(UiAction::Back, bindings, frame.keys, prev_keys_, combined_pad, prev_pad_, frame.mouse);
    if (back_pressed) {
        if (trigger_held) ignore_trigger_until_release_ = true;
        begin_close(true);
        res.cancelled = true;
        prev_trigger_held_ = trigger_held;
        prev_keys_ = frame.keys;
        prev_pad_ = combined_pad;
        res.hide_input_from_game = true;
        return res;
    }

    // Direct number keys 1..9 select and immediately commit enabled items.
    const std::size_t digit_limit = std::min<std::size_t>(count, 9u);
    for (std::size_t di = 0u; di < digit_limit; ++di) {
        const PhysicalKey dk = digit_key_for_index(di);
        if (dk != PhysicalKey::None && frame.keys.down(dk) && !prev_keys_.down(dk)) {
            select_slot(static_cast<int>(di), items);
            if (items[di].disabled) {
                res.blocked_disabled = true;
                if (trigger_held && config_.trigger_mode == RadialWheelTriggerMode::HoldToSelect) {
                    res.open = true;
                    res.selected_index = selected_index_;
                    res.selected_item_id = selected_item_id_;
                    res.hide_input_from_game = true;
                    prev_trigger_held_ = trigger_held;
                    prev_keys_ = frame.keys;
                    prev_pad_ = combined_pad;
                    return res;
                }
            } else {
                if (trigger_held && config_.trigger_mode == RadialWheelTriggerMode::HoldToSelect) {
                    ignore_trigger_until_release_ = true;
                }
                finalize_commit(static_cast<int>(di));
                prev_trigger_held_ = trigger_held;
                prev_keys_ = frame.keys;
                prev_pad_ = combined_pad;
                res.open = open_;
                res.hide_input_from_game = true;
                return res;
            }
        }
    }

    // 1. Relative mouse aiming (slot 0 at 12 o'clock, clockwise).
    if (frame.mouse.dx != 0.0f || frame.mouse.dy != 0.0f) {
        mouse_x_ += frame.mouse.dx;
        mouse_y_ += frame.mouse.dy;
        float len = std::sqrt(mouse_x_ * mouse_x_ + mouse_y_ * mouse_y_);
        if (len > kMouseMaxReach) {
            mouse_x_ *= kMouseMaxReach / len;
            mouse_y_ *= kMouseMaxReach / len;
            len = kMouseMaxReach;
        }
        if (len >= kMouseDeadZone) {
            select_slot(slot_from_angle(mouse_x_, mouse_y_, count_i, selected_index_), items);
        }
    }

    // 2. Analog gamepad stick aiming (up is negative Y per pad_input.h).
    const float sx = static_cast<float>(frame.stick_lx);
    const float sy = static_cast<float>(frame.stick_ly);
    const float slen = std::sqrt(sx * sx + sy * sy);
    if (slen >= static_cast<float>(std::max(1, config_.stick_deadzone))) {
        select_slot(slot_from_angle(sx, sy, count_i, selected_index_), items);
    }

    // 3. Scroll wheel and digital directional stepping (analog stick aims directly above, never double-steps).
    if (frame.mouse.scroll > 0) {
        step_slot(1, items);
    } else if (frame.mouse.scroll < 0) {
        step_slot(-1, items);
    }
    const std::uint32_t digital_pad = frame.pad_buttons;
    const bool step_fwd =
        rising_action(UiAction::Right, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse) ||
        rising_action(UiAction::NextTab, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse) ||
        rising_action(UiAction::Down, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse);
    const bool step_back =
        rising_action(UiAction::Left, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse) ||
        rising_action(UiAction::PrevTab, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse) ||
        rising_action(UiAction::Up, bindings, frame.keys, prev_keys_, digital_pad, prev_pad_, frame.mouse);
    if (step_fwd) {
        step_slot(1, items);
    } else if (step_back) {
        step_slot(-1, items);
    }

    // 4. Commit or cancel according to trigger mode.
    const bool pick_pressed =
        frame.mouse.clicked ||
        rising_action(UiAction::Pick, bindings, frame.keys, prev_keys_, combined_pad, prev_pad_, frame.mouse) ||
        rising_action(UiAction::Confirm, bindings, frame.keys, prev_keys_, combined_pad, prev_pad_, frame.mouse);

    if (config_.trigger_mode == RadialWheelTriggerMode::HoldToSelect) {
        if (trigger_released) {
            if (selected_index_ >= 0 && selected_index_ < count_i) {
                if (items[static_cast<std::size_t>(selected_index_)].disabled) {
                    res.blocked_disabled = true;
                    res.cancelled = true;
                    begin_close(true);
                } else {
                    finalize_commit(selected_index_);
                }
            } else {
                res.cancelled = true;
                begin_close(true);
            }
        } else if (pick_pressed) {
            if (selected_index_ >= 0 && selected_index_ < count_i) {
                if (items[static_cast<std::size_t>(selected_index_)].disabled) {
                    res.blocked_disabled = true;
                } else {
                    if (trigger_held) ignore_trigger_until_release_ = true;
                    finalize_commit(selected_index_);
                }
            } else {
                if (trigger_held) ignore_trigger_until_release_ = true;
                res.cancelled = true;
                begin_close(true);
            }
        }
    } else {
        if (trigger_pressed) {
            begin_close(true);
            res.cancelled = true;
        } else if (pick_pressed) {
            if (selected_index_ >= 0 && selected_index_ < count_i) {
                if (items[static_cast<std::size_t>(selected_index_)].disabled) {
                    res.blocked_disabled = true;
                } else {
                    finalize_commit(selected_index_);
                }
            } else {
                begin_close(true);
                res.cancelled = true;
            }
        }
    }

    prev_trigger_held_ = trigger_held;
    prev_keys_ = frame.keys;
    prev_pad_ = combined_pad;
    res.open = open_;
    res.selected_index = selected_index_;
    res.selected_item_id = selected_item_id_;
    res.hide_input_from_game = true;
    return res;
}

RadialWheelStepResult RadialWheelController::handle_input(const InputFrame& frame, bool trigger_held,
                                                          const std::vector<RadialWheelItem>& items, IOverlayHost& host,
                                                          const InputBindings& bindings) {
    RadialWheelStepResult res = handle_input(frame, trigger_held, items, bindings);
    if (res.committed) {
        OverlayAction act;
        act.request_id = next_request_id_++;
        act.kind = OverlayActionKind::SelectWheelItem;
        act.action_id = res.committed_action_id;
        act.target_id = res.committed_item_id;
        act.arg = res.committed_action_arg;
        ActionStatus st = host.dispatch(act);
        if (st.request_id == 0u) st.request_id = act.request_id;
        if (st.action_id.empty()) st.action_id = act.action_id;
        res.dispatched_status = std::move(st);
    }
    return res;
}

RadialWheelOverlayState RadialWheelController::build_overlay_state(const std::vector<RadialWheelItem>& items,
                                                                   const InputBindings& bindings) const {
    RadialWheelOverlayState out;
    const std::size_t count = effective_wheel_count(items);
    if (!open_ || count == 0u) return out;
    const StringCatalog& tr = effective_strings();
    out.open = true;
    out.title = config_.title.empty() ? tr.get(str_id::kWheelTitleDefault) : config_.title;
    out.center_subtitle = tr.get(config_.allow_center_cancel ? str_id::kWheelCenterCancel
                                                             : str_id::kWheelCenterMoveToPick);
    out.show_scrim = config_.show_scrim;
    out.show_slot_numbers = config_.show_slot_numbers;
    out.use_custom_accent = config_.use_custom_accent;
    out.accent = config_.accent;
    out.items.assign(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(count));

    int sel = -1;
    if (!selected_item_id_.empty()) {
        sel = find_item_index_by_id(items, selected_item_id_);
    } else if (selected_index_ >= 0 && selected_index_ < static_cast<int>(count)) {
        sel = selected_index_;
    }
    out.selected_index = sel;

    if (sel >= 0 && items[static_cast<std::size_t>(sel)].disabled) {
        const std::string& reason = items[static_cast<std::size_t>(sel)].disabled_reason;
        const std::string msg = reason.empty() ? tr.get(str_id::kWheelStatusUnavailable) : reason;
        out.footer_hint = format_hint_template(tr.format(str_id::kWheelFooterDisabled, {{"reason", msg}}),
                                               device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
    } else {
        const char* footer_key = (config_.trigger_mode == RadialWheelTriggerMode::HoldToSelect)
                                     ? str_id::kWheelFooterHold
                                     : str_id::kWheelFooterToggle;
        out.footer_hint =
            format_hint_template(tr.get(footer_key), device_tracker_.device(), device_tracker_.gamepad_style(), bindings);
    }
    return out;
}

} // namespace psynet_ui
