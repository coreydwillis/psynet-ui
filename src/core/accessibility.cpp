#include "psynet_ui/accessibility.h"

#include "psynet_ui/strings.h"
#include "psynet_ui/untrusted.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace psynet_ui {

namespace {

bool ascii_ieq(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0u; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

bool is_truthy_env(std::string_view raw) {
    return raw == "1" || ascii_ieq(raw, "true") || ascii_ieq(raw, "yes") || ascii_ieq(raw, "on");
}

bool is_falsy_env(std::string_view raw) {
    return raw == "0" || ascii_ieq(raw, "false") || ascii_ieq(raw, "no") || ascii_ieq(raw, "off");
}

double srgb_to_linear(std::uint8_t byte) noexcept {
    const double c = static_cast<double>(byte) / 255.0;
    return (c <= 0.04045) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

std::uint8_t linear_to_srgb(double v) noexcept {
    const double clamped = std::clamp(v, 0.0, 1.0);
    const double s =
        (clamped <= 0.0031308) ? (12.92 * clamped) : (1.055 * std::pow(clamped, 1.0 / 2.4) - 0.055);
    return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(s * 255.0)), 0, 255));
}

struct Oklab {
    double L = 0.0;
    double a = 0.0;
    double b = 0.0;
};

Oklab color_to_oklab(Color c) noexcept {
    const double r = srgb_to_linear(c.r);
    const double g = srgb_to_linear(c.g);
    const double b = srgb_to_linear(c.b);
    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
    const double l_ = std::copysign(std::pow(std::abs(l), 1.0 / 3.0), l);
    const double m_ = std::copysign(std::pow(std::abs(m), 1.0 / 3.0), m);
    const double s_ = std::copysign(std::pow(std::abs(s), 1.0 / 3.0), s);
    return Oklab{
        0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_,
        1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_,
        0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_,
    };
}

const StringCatalog& resolve_strings(const StringCatalog* strings) {
    return strings != nullptr ? *strings : default_english_catalog();
}

void append_part(std::string& dst, const std::string& part, const std::string& sep) {
    if (part.empty()) return;
    if (!dst.empty()) dst += sep;
    dst += part;
}

const char* message_kind_word_id(MessageKind kind) noexcept {
    switch (kind) {
    case MessageKind::Info: return str_id::kA11yKindInfo;
    case MessageKind::Success: return str_id::kA11yKindSuccess;
    case MessageKind::Alert: return str_id::kA11yKindAlert;
    case MessageKind::Celebrate: return str_id::kA11yKindCelebrate;
    case MessageKind::Chat: return str_id::kA11yKindChat;
    case MessageKind::Whisper: return str_id::kA11yKindWhisper;
    case MessageKind::JoinLeave: return str_id::kA11yKindJoinLeave;
    case MessageKind::Event: return str_id::kA11yKindEvent;
    default: return str_id::kA11yKindInfo;
    }
}

void replace_keyboard_bindings(InputBindings& bindings, UiAction action,
                               std::initializer_list<PhysicalKey> new_keys) {
    const std::size_t idx = static_cast<std::size_t>(action);
    if (idx >= kUiActionCount) return;
    std::vector<PhysicalKey> kept;
    for (PhysicalKey k : bindings.keys[idx]) {
        if (!is_keyboard_key(k)) kept.push_back(k);
    }
    for (PhysicalKey k : new_keys) {
        kept.push_back(k);
    }
    bindings.keys[idx] = std::move(kept);
}

std::string read_env_var(const char* name) {
#if defined(_MSC_VER)
    char* raw = nullptr;
    std::size_t len = 0u;
    if (_dupenv_s(&raw, &len, name) != 0 || raw == nullptr) {
        return {};
    }
    std::string out(raw);
    std::free(raw);
    return out;
#else
    if (const char* v = std::getenv(name)) {
        return std::string(v);
    }
    return {};
#endif
}

} // namespace

int valid_message_duration_sec(int seconds) noexcept {
    for (int c : kMessageDurationChoices) {
        if (c == seconds) return seconds;
    }
    return kDefaultMessageDurationSec;
}

bool detect_system_reduced_motion_env(std::string_view env_override) {
    if (!env_override.empty()) {
        return is_truthy_env(env_override);
    }
    const std::string v = read_env_var("PSYNET_UI_REDUCED_MOTION");
    if (!v.empty()) return is_truthy_env(v);
    const std::string gtk = read_env_var("GTK_ENABLE_ANIMATIONS");
    if (!gtk.empty()) return is_falsy_env(gtk);
    return false;
}

Theme apply_accessibility_to_theme(const Theme& base, const AccessibilitySettings& settings) {
    Theme out = base;
    if (settings.bold_text) {
        out.typography.bold_text = true;
    }
    if (settings.effective_reduced_motion()) {
        out.motion.modal_enter_ms = 0.0f;
        out.motion.toast_enter_ms = 0.0f;
        out.motion.toast_exit_ms = 0.0f;
        out.motion.pulse_period_ms = 0.0f;
    }
    return out;
}

Color simulate_color_blindness(Color color, ColorBlindnessKind kind) noexcept {
    // Machado, Oliveira, and Fernandes (2009) severity 1.0 linear-RGB matrices.
    static constexpr double kProtan[3][3] = {
        {0.152286, 1.052583, -0.204868},
        {0.114503, 0.786281, 0.099216},
        {-0.003882, -0.048116, 1.051998},
    };
    static constexpr double kDeutan[3][3] = {
        {0.367322, 0.860646, -0.227968},
        {0.280085, 0.672501, 0.047413},
        {-0.011820, 0.042940, 0.968881},
    };
    static constexpr double kTritan[3][3] = {
        {1.255528, -0.076749, -0.178779},
        {-0.078411, 0.930809, 0.147602},
        {0.004733, 0.691367, 0.303900},
    };

    const double (*m)[3] = kProtan;
    if (kind == ColorBlindnessKind::Deuteranopia) m = kDeutan;
    else if (kind == ColorBlindnessKind::Tritanopia) m = kTritan;

    const double r = srgb_to_linear(color.r);
    const double g = srgb_to_linear(color.g);
    const double b = srgb_to_linear(color.b);
    return Color{
        linear_to_srgb(m[0][0] * r + m[0][1] * g + m[0][2] * b),
        linear_to_srgb(m[1][0] * r + m[1][1] * g + m[1][2] * b),
        linear_to_srgb(m[2][0] * r + m[2][1] * g + m[2][2] * b),
        color.a,
    };
}

float color_perceptual_distance(Color a, Color b) noexcept {
    const Oklab oa = color_to_oklab(a);
    const Oklab ob = color_to_oklab(b);
    const double dl = oa.L - ob.L;
    const double da = oa.a - ob.a;
    const double db = oa.b - ob.b;
    return static_cast<float>(std::sqrt(dl * dl + da * da + db * db));
}

std::uint8_t color_to_grayscale_luma(Color color) noexcept {
    const double y = 0.2126 * srgb_to_linear(color.r) + 0.7152 * srgb_to_linear(color.g) +
                     0.0722 * srgb_to_linear(color.b);
    return linear_to_srgb(y);
}

std::vector<ColorBlindnessIssue> check_accent_color_blindness(const Theme& theme, float min_delta_e) {
    static constexpr ColorToken kAccents[4] = {
        ColorToken::AccentLime,
        ColorToken::AccentRed,
        ColorToken::AccentCyan,
        ColorToken::AccentGold,
    };
    static constexpr ColorBlindnessKind kKinds[3] = {
        ColorBlindnessKind::Protanopia,
        ColorBlindnessKind::Deuteranopia,
        ColorBlindnessKind::Tritanopia,
    };
    std::vector<ColorBlindnessIssue> issues;
    for (ColorBlindnessKind kind : kKinds) {
        for (std::size_t i = 0u; i < 4u; ++i) {
            for (std::size_t j = i + 1u; j < 4u; ++j) {
                const Color c1 = simulate_color_blindness(theme.color(kAccents[i]), kind);
                const Color c2 = simulate_color_blindness(theme.color(kAccents[j]), kind);
                const float de = color_perceptual_distance(c1, c2);
                if (de < min_delta_e) {
                    issues.push_back(ColorBlindnessIssue{kind, kAccents[i], kAccents[j], de, min_delta_e});
                }
            }
        }
    }
    return issues;
}

void AccessibilityAnnouncer::push(AnnouncementKind kind, AnnouncementPriority priority, const std::string& text) {
    const std::string clean = sanitize_untrusted_message(text);
    if (clean.empty()) return;
    queue_.push_back(AccessibilityAnnouncement{next_seq_++, kind, priority, clean});
    while (queue_.size() > kMaxAnnouncements) {
        queue_.pop_front();
    }
}

std::vector<AccessibilityAnnouncement> AccessibilityAnnouncer::drain() {
    std::vector<AccessibilityAnnouncement> out(queue_.begin(), queue_.end());
    queue_.clear();
    return out;
}

std::string describe_menu_row_plain_text(const MenuRow& row, int index, int total, const StringCatalog* strings) {
    const StringCatalog& tr = resolve_strings(strings);
    const std::string sep = tr.get(str_id::kA11ySep);
    std::string out;
    append_part(out, row.label, sep);
    append_part(out, row.value_text, sep);
    if (row.confirming) append_part(out, tr.get(str_id::kA11yStateConfirming), sep);
    if (row.risky || row.tone == MenuRowTone::Danger) append_part(out, tr.get(str_id::kA11yStateRisky), sep);
    if (row.disabled) append_part(out, tr.get(str_id::kA11yStateUnavailable), sep);
    if (total > 0 && index >= 0 && index < total) {
        append_part(out,
                    tr.format(str_id::kA11yPosition,
                              {{"index", std::to_string(index + 1)}, {"total", std::to_string(total)}}),
                    sep);
    }
    if (row.disabled && !row.disabled_reason.empty()) {
        append_part(out, row.disabled_reason, sep);
    } else if (!row.description.empty()) {
        append_part(out, row.description, sep);
    }
    return sanitize_untrusted_message(out);
}

std::string describe_toast_plain_text(const HudToast& toast, const StringCatalog* strings) {
    const StringCatalog& tr = resolve_strings(strings);
    const std::string kind_word = tr.get(message_kind_word_id(toast.kind));
    const std::string clean_text = sanitize_untrusted_message(toast.text);
    if (!toast.sender.empty()) {
        return sanitize_untrusted_message(tr.format(str_id::kA11yToastSender,
                                                    {{"kind", kind_word}, {"sender", toast.sender}, {"text", clean_text}}));
    }
    return sanitize_untrusted_message(tr.format(str_id::kA11yToastPlain,
                                                {{"kind", kind_word}, {"text", clean_text}}));
}

std::string describe_radial_item_plain_text(const RadialWheelItem& item, int index, int total,
                                            const StringCatalog* strings) {
    const StringCatalog& tr = resolve_strings(strings);
    const std::string sep = tr.get(str_id::kA11ySep);
    std::string out;
    append_part(out, item.label, sep);
    append_part(out, item.badge, sep);
    if (item.equipped) append_part(out, tr.get(str_id::kWheelStatusEquipped), sep);
    if (item.disabled) append_part(out, tr.get(str_id::kWheelStatusUnavailable), sep);
    if (total > 0 && index >= 0 && index < total) {
        append_part(out,
                    tr.format(str_id::kA11yPosition,
                              {{"index", std::to_string(index + 1)}, {"total", std::to_string(total)}}),
                    sep);
    }
    if (item.disabled && !item.disabled_reason.empty()) {
        append_part(out, item.disabled_reason, sep);
    } else if (!item.subtitle.empty()) {
        append_part(out, item.subtitle, sep);
    }
    return sanitize_untrusted_message(out);
}

std::string describe_frame_focus_plain_text(const OverlayFrameState& frame, const StringCatalog* strings) {
    if (frame.quick_menu.open) {
        if (!frame.quick_menu.rows.empty()) {
            const int total = static_cast<int>(frame.quick_menu.rows.size());
            const int idx = frame.quick_menu.selected_index;
            if (idx < 0 || idx >= total) return {};
            return describe_menu_row_plain_text(frame.quick_menu.rows[static_cast<std::size_t>(idx)], idx, total,
                                                strings);
        }
        if (!frame.quick_menu.items.empty()) {
            const int total = static_cast<int>(frame.quick_menu.items.size());
            const int idx = frame.quick_menu.selected_index;
            if (idx < 0 || idx >= total) return {};
            MenuRow row;
            row.label = frame.quick_menu.items[static_cast<std::size_t>(idx)];
            return describe_menu_row_plain_text(row, idx, total, strings);
        }
    }
    if (frame.radial_wheel.open && !frame.radial_wheel.items.empty()) {
        const int total = static_cast<int>(frame.radial_wheel.items.size());
        if (frame.radial_wheel.selected_index >= 0 && frame.radial_wheel.selected_index < total) {
            return describe_radial_item_plain_text(
                frame.radial_wheel.items[static_cast<std::size_t>(frame.radial_wheel.selected_index)],
                frame.radial_wheel.selected_index, total, strings);
        }
    }
    return {};
}

InputBindings make_one_handed_bindings(OneHandedPreset preset) {
    InputBindings b = InputBindings::default_bindings();
    if (preset == OneHandedPreset::LeftHandKeyboard) {
        replace_keyboard_bindings(b, UiAction::Up, {PhysicalKey::KeyW});
        replace_keyboard_bindings(b, UiAction::Down, {PhysicalKey::KeyS});
        replace_keyboard_bindings(b, UiAction::Left, {PhysicalKey::KeyA});
        replace_keyboard_bindings(b, UiAction::Right, {PhysicalKey::KeyD});
        replace_keyboard_bindings(b, UiAction::Pick, {PhysicalKey::KeyE, PhysicalKey::Space});
        replace_keyboard_bindings(b, UiAction::Confirm, {PhysicalKey::KeyE});
        replace_keyboard_bindings(b, UiAction::Back, {PhysicalKey::KeyQ, PhysicalKey::Escape});
        replace_keyboard_bindings(b, UiAction::Extra, {PhysicalKey::KeyR});
        replace_keyboard_bindings(b, UiAction::Secondary, {PhysicalKey::KeyF});
        replace_keyboard_bindings(b, UiAction::PrevTab, {PhysicalKey::KeyZ});
        replace_keyboard_bindings(b, UiAction::NextTab, {PhysicalKey::KeyC});
        replace_keyboard_bindings(b, UiAction::ToggleQuickMenu, {PhysicalKey::F2, PhysicalKey::Backquote});
        replace_keyboard_bindings(b, UiAction::ToggleChat, {PhysicalKey::KeyT});
        replace_keyboard_bindings(b, UiAction::ToggleRoster, {PhysicalKey::Tab});
        replace_keyboard_bindings(b, UiAction::OpenInvite, {PhysicalKey::KeyG});
    } else if (preset == OneHandedPreset::RightHandKeyboard) {
        replace_keyboard_bindings(b, UiAction::Up, {PhysicalKey::ArrowUp});
        replace_keyboard_bindings(b, UiAction::Down, {PhysicalKey::ArrowDown});
        replace_keyboard_bindings(b, UiAction::Left, {PhysicalKey::ArrowLeft});
        replace_keyboard_bindings(b, UiAction::Right, {PhysicalKey::ArrowRight});
        replace_keyboard_bindings(b, UiAction::Pick, {PhysicalKey::Enter, PhysicalKey::Slash});
        replace_keyboard_bindings(b, UiAction::Confirm, {PhysicalKey::Enter});
        replace_keyboard_bindings(b, UiAction::Back, {PhysicalKey::Backspace, PhysicalKey::Escape});
        replace_keyboard_bindings(b, UiAction::Extra, {PhysicalKey::Period});
        replace_keyboard_bindings(b, UiAction::Secondary, {PhysicalKey::Comma});
        replace_keyboard_bindings(b, UiAction::PrevTab, {PhysicalKey::BracketLeft});
        replace_keyboard_bindings(b, UiAction::NextTab, {PhysicalKey::BracketRight});
        replace_keyboard_bindings(b, UiAction::ToggleQuickMenu, {PhysicalKey::Backslash, PhysicalKey::F2});
        replace_keyboard_bindings(b, UiAction::ToggleChat, {PhysicalKey::Semicolon});
        replace_keyboard_bindings(b, UiAction::ToggleRoster, {PhysicalKey::Quote});
        replace_keyboard_bindings(b, UiAction::OpenInvite, {PhysicalKey::Equal});
    }
    return b;
}

std::vector<std::string> build_one_handed_help_lines(const InputBindings& bindings, InputDevice device,
                                                     GamepadStyle style, const StringCatalog* strings) {
    const StringCatalog& tr = resolve_strings(strings);
    return {
        format_hint_template(tr.get(str_id::kA11yHelpMove), device, style, bindings),
        format_hint_template(tr.get(str_id::kA11yHelpPickBack), device, style, bindings),
        format_hint_template(tr.get(str_id::kA11yHelpTabsReset), device, style, bindings),
        format_hint_template(tr.get(str_id::kA11yHelpPanels), device, style, bindings),
    };
}

} // namespace psynet_ui
