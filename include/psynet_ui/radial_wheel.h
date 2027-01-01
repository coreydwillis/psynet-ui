#pragma once

// Reusable radial selection wheel controller for both single-player menus
// (weapons, items, powers) and multiplayer wheels (emotes, quick pings).
// Works standalone with zero multiplayer session or IOverlayHost, and also
// offers an IOverlayHost overload that dispatches OverlayActionKind::SelectWheelItem.

#include "psynet_ui/hints.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/mode_hud_types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

class StringCatalog;

enum class RadialWheelTriggerMode : std::uint8_t {
    Toggle = 0,
    HoldToSelect = 1,
};

struct RadialWheelConfig {
    std::string wheel_id = "selection_wheel";
    std::string title;
    std::string action_id = "wheel.select";
    RadialWheelTriggerMode trigger_mode = RadialWheelTriggerMode::HoldToSelect;
    bool allow_center_cancel = true;
    bool preselect_equipped = true;
    bool show_scrim = true;
    bool show_slot_numbers = false;
    bool use_custom_accent = false;
    ModeHudAccent accent = ModeHudAccent::Cyan;
    bool close_on_pick = true;
    int stick_deadzone = 10000;
    float release_guard_sec = 0.15f;
};

struct RadialWheelStepResult {
    bool open = false;
    bool committed = false;
    bool cancelled = false;
    bool blocked_disabled = false;
    int selected_index = -1;
    std::string selected_item_id;
    std::string committed_item_id;
    std::string committed_action_id;
    std::string committed_action_arg;
    bool hide_input_from_game = false;
    ActionStatus dispatched_status;
};

class RadialWheelController {
public:
    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_config(const RadialWheelConfig& config) { config_ = config; }
    const RadialWheelConfig& config() const noexcept { return config_; }

    void set_gamepad_style(GamepadStyle style) { device_tracker_.set_gamepad_style(style); }
    GamepadStyle gamepad_style() const { return device_tracker_.gamepad_style(); }
    InputDevice device() const { return device_tracker_.device(); }

    void open(const std::vector<RadialWheelItem>& items);
    void close(bool cancelled = true) noexcept;

    bool is_open() const noexcept { return open_; }
    int selected_index() const noexcept { return selected_index_; }
    const std::string& selected_item_id() const noexcept { return selected_item_id_; }

    // Standalone input step (suitable for single-player games with no IOverlayHost).
    RadialWheelStepResult handle_input(const InputFrame& frame, bool trigger_held,
                                       const std::vector<RadialWheelItem>& items,
                                       const InputBindings& bindings = InputBindings::default_bindings());

    // Host-integrated input step that dispatches SelectWheelItem on commit.
    RadialWheelStepResult handle_input(const InputFrame& frame, bool trigger_held,
                                       const std::vector<RadialWheelItem>& items, IOverlayHost& host,
                                       const InputBindings& bindings = InputBindings::default_bindings());

    // Produces the layout-ready wheel overlay state for OverlayFrameState::radial_wheel.
    RadialWheelOverlayState build_overlay_state(
        const std::vector<RadialWheelItem>& items,
        const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    const StringCatalog& effective_strings() const;
    void reset_pointer() noexcept;
    void sync_items(const std::vector<RadialWheelItem>& items);
    void select_slot(int index, const std::vector<RadialWheelItem>& items);
    void step_slot(int delta, const std::vector<RadialWheelItem>& items);
    int slot_from_angle(float x, float y, int count, int current) const noexcept;
    void begin_close(bool start_guard) noexcept;

    const StringCatalog* strings_ = nullptr;
    RadialWheelConfig config_;
    HintDeviceTracker device_tracker_;

    bool open_ = false;
    bool prev_trigger_held_ = false;
    bool ignore_trigger_until_release_ = false;
    float release_guard_remaining_ = 0.0f;

    int selected_index_ = -1;
    std::string selected_item_id_;

    float mouse_x_ = 0.0f;
    float mouse_y_ = 0.0f;
    KeyStateSet prev_keys_;
    std::uint32_t prev_pad_ = 0u;
    std::uint64_t next_request_id_ = 1u;
};

} // namespace psynet_ui
