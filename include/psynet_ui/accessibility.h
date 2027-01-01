#pragma once

// Core accessibility utilities: settings, system reduced-motion detection,
// colorblindness simulation (Machado 2009) and OKLab perceptual distance,
// Rec. 709 grayscale luminance, plain-text screen-reader announcer queue,
// and one-handed keyboard presets with dynamic help lines.

#include "psynet_ui/hints.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

class StringCatalog;

enum class ReducedMotionChoice : std::uint8_t {
    System = 0,
    Off = 1,
    On = 2,
};

enum class ConfirmMode : std::uint8_t {
    PressTwice = 0,
    Hold = 1,
};

enum class OneHandedPreset : std::uint8_t {
    Standard = 0,
    LeftHandKeyboard = 1,
    RightHandKeyboard = 2,
};

inline constexpr int kMessageDurationChoices[] = {5, 10, 15, 20, 30, 60};
inline constexpr std::size_t kMessageDurationChoiceCount =
    sizeof(kMessageDurationChoices) / sizeof(kMessageDurationChoices[0]);
inline constexpr int kDefaultMessageDurationSec = 10;
inline constexpr float kDefaultConfirmHoldSec = 0.75f;
inline constexpr float kMinColorBlindnessDeltaE = 0.095f;
inline constexpr std::size_t kMaxAnnouncements = 64u;

inline constexpr const char* kSettingA11yReducedMotion = "psynet.ui.a11y.reduced_motion";
inline constexpr const char* kSettingA11yBoldText = "psynet.ui.a11y.bold_text";
inline constexpr const char* kSettingA11yMessageDuration = "psynet.ui.a11y.message_duration";
inline constexpr const char* kSettingA11yConfirmMode = "psynet.ui.a11y.confirm_mode";
inline constexpr const char* kSettingA11yOneHanded = "psynet.ui.a11y.one_handed";

struct AccessibilitySettings {
    ReducedMotionChoice reduced_motion = ReducedMotionChoice::System;
    bool system_reduced_motion = false;
    bool bold_text = false;
    float text_scale = 1.0f;
    int message_duration_sec = kDefaultMessageDurationSec;
    ConfirmMode confirm_mode = ConfirmMode::PressTwice;
    float confirm_hold_sec = kDefaultConfirmHoldSec;
    OneHandedPreset one_handed = OneHandedPreset::Standard;

    bool effective_reduced_motion() const noexcept {
        if (reduced_motion == ReducedMotionChoice::On) return true;
        if (reduced_motion == ReducedMotionChoice::Off) return false;
        return system_reduced_motion;
    }

    bool operator==(const AccessibilitySettings& o) const {
        return reduced_motion == o.reduced_motion && system_reduced_motion == o.system_reduced_motion &&
               bold_text == o.bold_text && text_scale == o.text_scale &&
               message_duration_sec == o.message_duration_sec && confirm_mode == o.confirm_mode &&
               confirm_hold_sec == o.confirm_hold_sec && one_handed == o.one_handed;
    }
    bool operator!=(const AccessibilitySettings& o) const { return !(*this == o); }
};

int valid_message_duration_sec(int seconds) noexcept;

// Reads env_override (when non-empty), PSYNET_UI_REDUCED_MOTION (truthy = reduced),
// or GTK_ENABLE_ANIMATIONS (falsy = reduced) to seed AccessibilitySettings::system_reduced_motion.
bool detect_system_reduced_motion_env(std::string_view env_override = {});

// Applies bold text and reduced-motion choices from AccessibilitySettings onto a Theme copy.
Theme apply_accessibility_to_theme(const Theme& base, const AccessibilitySettings& settings);

enum class ColorBlindnessKind : std::uint8_t {
    Protanopia = 0,
    Deuteranopia = 1,
    Tritanopia = 2,
};

Color simulate_color_blindness(Color color, ColorBlindnessKind kind) noexcept;
float color_perceptual_distance(Color a, Color b) noexcept;
std::uint8_t color_to_grayscale_luma(Color color) noexcept;

struct ColorBlindnessIssue {
    ColorBlindnessKind kind = ColorBlindnessKind::Protanopia;
    ColorToken first = ColorToken::AccentLime;
    ColorToken second = ColorToken::AccentRed;
    float delta_e = 0.0f;
    float minimum_required = kMinColorBlindnessDeltaE;
};

// Checks all 6 pairs among AccentLime, AccentRed, AccentCyan, and AccentGold under
// Protanopia, Deuteranopia, and Tritanopia using Machado 2009 + OKLab Euclidean distance.
std::vector<ColorBlindnessIssue> check_accent_color_blindness(const Theme& theme,
                                                              float min_delta_e = kMinColorBlindnessDeltaE);

enum class AnnouncementPriority : std::uint8_t {
    Polite = 0,
    Assertive = 1,
};

enum class AnnouncementKind : std::uint8_t {
    FocusChanged = 0,
    Message = 1,
    ConfirmPrompt = 2,
    StatusChanged = 3,
    Notice = 4,
};

struct AccessibilityAnnouncement {
    std::uint64_t sequence = 0u;
    AnnouncementKind kind = AnnouncementKind::Notice;
    AnnouncementPriority priority = AnnouncementPriority::Polite;
    std::string text;
};

// Bounded plain-text queue for games to forward overlay state to a screen reader or TTS engine.
class AccessibilityAnnouncer {
public:
    void push(AnnouncementKind kind, AnnouncementPriority priority, const std::string& text);
    std::vector<AccessibilityAnnouncement> drain();
    const std::deque<AccessibilityAnnouncement>& peek() const noexcept { return queue_; }
    std::size_t pending_count() const noexcept { return queue_.size(); }
    void clear() noexcept { queue_.clear(); }

private:
    std::deque<AccessibilityAnnouncement> queue_;
    std::uint64_t next_seq_ = 1u;
};

std::string describe_menu_row_plain_text(const MenuRow& row, int index, int total,
                                         const StringCatalog* strings = nullptr);
std::string describe_toast_plain_text(const HudToast& toast, const StringCatalog* strings = nullptr);
std::string describe_radial_item_plain_text(const RadialWheelItem& item, int index, int total,
                                            const StringCatalog* strings = nullptr);
std::string describe_frame_focus_plain_text(const OverlayFrameState& frame,
                                            const StringCatalog* strings = nullptr);

// Builds keyboard bindings for standard, left-hand-only, or right-hand-only play while
// keeping default gamepad and mouse bindings intact.
InputBindings make_one_handed_bindings(OneHandedPreset preset);

// Builds 4 localized help lines reflecting the actual keys currently bound in bindings.
std::vector<std::string> build_one_handed_help_lines(const InputBindings& bindings, InputDevice device,
                                                     GamepadStyle style,
                                                     const StringCatalog* strings = nullptr);

} // namespace psynet_ui
