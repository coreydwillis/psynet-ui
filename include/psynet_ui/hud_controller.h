#pragma once

// Headless HUD controller providing per-element visibility toggles, compact HUD,
// photo mode, game-menu hiding, burst-safe toast queue, roster toggle, and
// OverlayFrameState assembly for both multiplayer and single-player games.

#include "psynet_ui/accessibility.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/untrusted.h"

#include <cstddef>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace psynet_ui {

class ChatController;
class StringCatalog;

inline constexpr std::size_t kMaxRecentMessages = 64u;

struct RecentMessageEntry {
    HudToast toast;
    float created_sec = 0.0f;
};

struct HudVisibility {
    bool show_fps = true;
    bool show_status = true;
    bool show_toasts = true;
    bool show_roster = true;
    bool show_mode_card = true;
    bool show_center_alert = true;
    bool show_hotkeys = true;
    bool show_radar = true;
    bool show_crosshair = true;
    bool show_custom_panels = true;
    bool compact = false;
    bool photo_mode = false;

    static HudVisibility standard() noexcept { return HudVisibility{}; }

    static HudVisibility compact_preset() noexcept {
        HudVisibility v;
        v.compact = true;
        return v;
    }

    static HudVisibility photo_mode_preset() noexcept {
        HudVisibility v;
        v.photo_mode = true;
        return v;
    }
};

class HudController {
public:
    void set_strings(const StringCatalog* strings) noexcept { strings_ = strings; }
    const StringCatalog* strings() const noexcept { return strings_; }

    void set_announcer(AccessibilityAnnouncer* announcer) noexcept { announcer_ = announcer; }
    AccessibilityAnnouncer* announcer() const noexcept { return announcer_; }

    void set_message_duration_sec(float sec) noexcept;
    float message_duration_sec() const noexcept { return message_duration_sec_; }
    void clear_custom_message_duration() noexcept { custom_message_duration_ = false; }

    void set_visibility(const HudVisibility& visibility) noexcept { visibility_ = visibility; }
    const HudVisibility& visibility() const noexcept { return visibility_; }
    HudVisibility& mutable_visibility() noexcept { return visibility_; }

    void set_roster_open(bool open) noexcept { roster_open_ = open; }
    bool is_roster_open() const noexcept { return roster_open_; }

    // Handles Roster toggle and automatic close on focus loss or game menu open.
    void handle_input(const InputFrame& frame, bool suppress_toggle = false,
                      const InputBindings& bindings = InputBindings::default_bindings());

    void record_recent_message(const HudToast& toast, float time_sec);
    const std::deque<RecentMessageEntry>& recent_messages() const noexcept { return recent_messages_; }
    void clear_recent_messages() noexcept;

    QuickMenuOverlayState build_recent_messages_page(
        int selected_index = 0, const InputBindings& bindings = InputBindings::default_bindings(),
        InputDevice device = InputDevice::KeyboardMouse, GamepadStyle style = GamepadStyle::Xbox) const;

    void push_toast(const HudToast& toast, float time_sec);
    bool push_player_toast(const std::string& sender_id, const std::string& sender_name, const std::string& text,
                           MessageKind kind, float time_sec, const SessionSnapshot* session = nullptr,
                           const ChatController* chat = nullptr, float duration_sec = 10.0f);
    void prune_expired(float current_time_sec);
    void clear_toasts();
    std::size_t toast_count() const noexcept { return local_toasts_.size(); }

    OverlayFrameState build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                  int ui_scale_percent = 100, float time_sec = 0.0f, bool game_menu_open = false,
                                  const ChatController* chat = nullptr,
                                  const std::vector<CustomHudPanel>& custom_panels = {},
                                  const InputBindings& bindings = InputBindings::default_bindings()) const;

private:
    struct StoredToast {
        HudToast toast;
        float created_sec = 0.0f;
    };

    struct SeenChatToast {
        std::string key;
        float created_sec = 0.0f;
    };

    const StringCatalog& effective_strings() const;
    void record_recent_internal(const HudToast& toast, float time_sec) const;
    std::string build_status_line(const OverlayHostSnapshot& snapshot, const StringCatalog& tr) const;
    void build_roster_lines(const SessionSnapshot& session, const std::string& roster_title, const StringCatalog& tr,
                            const ChatController* chat, std::vector<std::string>& out_lines,
                            int& out_local_index) const;

    const StringCatalog* strings_ = nullptr;
    AccessibilityAnnouncer* announcer_ = nullptr;
    HudVisibility visibility_;
    bool custom_message_duration_ = false;
    float message_duration_sec_ = static_cast<float>(kDefaultMessageDurationSec);
    bool roster_open_ = false;
    bool prev_roster_held_ = false;
    std::deque<StoredToast> local_toasts_;
    mutable std::deque<RecentMessageEntry> recent_messages_;
    mutable std::map<std::string, int> last_snapshot_toast_counts_;
    mutable std::deque<SeenChatToast> seen_chat_toasts_;
};

} // namespace psynet_ui
