#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace psynet_ui {

enum class ModeHudAccent : std::uint8_t {
    Lime = 0, // Co-op / default accent
    Red = 1,  // Danger / hunter / urgent alert
    Cyan = 2, // Survivor / info / objective
    Gold = 3, // Score / round over / winner
};

enum class MessageKind : std::uint8_t {
    Info = 0,
    Success = 1,
    Alert = 2,
    Celebrate = 3,
    Chat = 4,
    Whisper = 5,
    JoinLeave = 6,
    Event = 7,
};

enum class StatusState : std::uint8_t {
    Off = 0,
    Connecting = 1,
    Connected = 2,
    Problem = 3,
};

struct HudToast {
    std::string text;
    MessageKind kind = MessageKind::Info;
    float age_sec = 0.0f;
    float duration_sec = 10.0f;
    std::string sender;
};

// Short non-color marker drawn beside every message so meaning never depends on color alone.
// Backed by the embedded English StringCatalog in src/core/strings.cpp.
const char* message_kind_tag(MessageKind kind);
std::string format_hud_message(const HudToast& toast);
const char* status_state_label(StatusState state);

enum class RadarBlipKind : std::uint8_t {
    Teammate = 0,
    Seeker = 1,
    Objective = 2,
    Ping = 3,
};

struct RadarBlip {
    float rel_x = 0.0f; // Normalized [-1, 1] right of local facing
    float rel_y = 0.0f; // Normalized [-1, 1] ahead of local facing (positive = forward)
    float dist_meters = 0.0f;
    RadarBlipKind kind = RadarBlipKind::Teammate;
    bool is_ping = false;   // Waypoint beacon
    bool is_seeker = false; // Pulsing warning marker
    bool is_player = false; // Another player, shown by its icon alone
    std::string label;

    RadarBlipKind effective_kind() const {
        if (is_ping) return RadarBlipKind::Ping;
        if (is_seeker) return RadarBlipKind::Seeker;
        return kind;
    }

    bool operator==(const RadarBlip& o) const {
        return label == o.label && kind == o.kind && is_player == o.is_player && is_ping == o.is_ping &&
               is_seeker == o.is_seeker &&
               static_cast<int>(rel_x * 20.0f) == static_cast<int>(o.rel_x * 20.0f) &&
               static_cast<int>(rel_y * 20.0f) == static_cast<int>(o.rel_y * 20.0f);
    }
};

struct ModeHudPanel {
    bool visible = false;
    ModeHudAccent accent = ModeHudAccent::Lime;
    std::string title;
    std::string subtitle;
    std::string role_banner;
    std::string center_alert;
    bool center_alert_persist_in_photo_mode = false;
    float progress_fraction = -1.0f; // [0, 1] when active; < 0 hides progress bar
    std::string progress_label;
    int local_rank_index = -1; // Index into scoreboard_lines for local player highlight
    std::vector<std::string> scoreboard_lines;
    std::string hotkey_strip;
    bool show_radar = false;
    bool photo_mode = false;
    int crosshair = 0;           // First person: 1 is idle, 2 is over an interactable
    float crosshair_fill = 0.0f; // Interaction progress, 0 to 1
    float radar_heading_x = 0.0f;
    float radar_heading_y = 1.0f; // Body direction in radar space
    std::string radar_footer;
    std::vector<RadarBlip> radar_blips;

    bool operator==(const ModeHudPanel& o) const {
        return visible == o.visible && accent == o.accent && title == o.title && subtitle == o.subtitle &&
               role_banner == o.role_banner && center_alert == o.center_alert &&
               center_alert_persist_in_photo_mode == o.center_alert_persist_in_photo_mode &&
               static_cast<int>(progress_fraction * 100.0f) == static_cast<int>(o.progress_fraction * 100.0f) &&
               progress_label == o.progress_label && local_rank_index == o.local_rank_index &&
               scoreboard_lines == o.scoreboard_lines && hotkey_strip == o.hotkey_strip &&
               show_radar == o.show_radar && photo_mode == o.photo_mode &&
               static_cast<int>(radar_heading_x * 20.0f) == static_cast<int>(o.radar_heading_x * 20.0f) &&
               static_cast<int>(radar_heading_y * 20.0f) == static_cast<int>(o.radar_heading_y * 20.0f) &&
               radar_footer == o.radar_footer && crosshair == o.crosshair &&
               static_cast<int>(crosshair_fill * 20.0f) == static_cast<int>(o.crosshair_fill * 20.0f) &&
               radar_blips == o.radar_blips;
    }
    bool operator!=(const ModeHudPanel& o) const { return !(*this == o); }
};

struct ChatOverlayState {
    bool open = false;
    bool mask_input = false;
    bool is_command_mode = false;
    std::string prompt_title;
    std::string input_text;
    int cursor_pos = -1; // Byte offset into input_text; < 0 means end of input_text
    std::string ghost_suffix;
    std::string hint_line;
    std::vector<std::string> autocomplete_matches;
    int autocomplete_index = -1;
    std::vector<std::string> recent_lines;
    std::vector<MessageKind> recent_kinds;
    std::vector<std::string> recent_senders;

    bool operator==(const ChatOverlayState& o) const {
        return open == o.open && mask_input == o.mask_input && is_command_mode == o.is_command_mode &&
               prompt_title == o.prompt_title && input_text == o.input_text && cursor_pos == o.cursor_pos &&
               ghost_suffix == o.ghost_suffix && hint_line == o.hint_line &&
               autocomplete_matches == o.autocomplete_matches && autocomplete_index == o.autocomplete_index &&
               recent_lines == o.recent_lines && recent_kinds == o.recent_kinds &&
               recent_senders == o.recent_senders;
    }
    bool operator!=(const ChatOverlayState& o) const { return !(*this == o); }
};

struct EmoteWheelOverlayState {
    bool open = false;
    int selected_index = 0;
    std::string character_name;
    std::string footer_hint;
    std::vector<std::string> labels;
    std::vector<std::string> subtitles;

    bool operator==(const EmoteWheelOverlayState& o) const {
        return open == o.open && selected_index == o.selected_index && character_name == o.character_name &&
               footer_hint == o.footer_hint && labels == o.labels && subtitles == o.subtitles;
    }
    bool operator!=(const EmoteWheelOverlayState& o) const { return !(*this == o); }
};

enum class MenuRowTone : std::uint8_t {
    None = 0,
    Positive,
    Negative,
    Active,
    Neutral,
    Danger,
};

struct MenuRow {
    std::string id;
    std::string label;
    std::string description;
    std::string value_text;
    std::string group;
    std::string shortcut;
    MenuRowTone tone = MenuRowTone::None;
    bool host_only = false;
    bool risky = false;
    bool needs_confirm = false;
    bool confirming = false;
    bool disabled = false;
    std::string disabled_reason;
    std::string action_id;
    std::string action_arg;
    std::string required_service;
    bool hide_if_service_missing = false;

    bool operator==(const MenuRow& o) const {
        return id == o.id && label == o.label && description == o.description && value_text == o.value_text &&
               group == o.group && shortcut == o.shortcut && tone == o.tone && host_only == o.host_only &&
               risky == o.risky && needs_confirm == o.needs_confirm && confirming == o.confirming &&
               disabled == o.disabled && disabled_reason == o.disabled_reason && action_id == o.action_id &&
               action_arg == o.action_arg && required_service == o.required_service &&
               hide_if_service_missing == o.hide_if_service_missing;
    }
    bool operator!=(const MenuRow& o) const { return !(*this == o); }
};

struct QuickMenuOverlayState {
    bool open = false;
    std::string title;
    std::string subtitle;
    std::string footer_hint;
    int selected_index = 0;
    bool show_row_numbers = true;
    // Structured rows take precedence over legacy items/shortcuts/section_breaks when non-empty.
    std::vector<MenuRow> rows;
    std::vector<std::string> items;
    std::vector<std::string> shortcuts;
    // Title drawn above a row that starts a new group, or "-" for just a divider line.
    std::vector<std::string> section_breaks;
    // Draws the menu at the left edge without darkening the screen so the middle stays visible.
    bool dock_left = false;
    // Read-only card such as a rules pop-up, sized to fit its text.
    bool notice = false;
    // Tabs drawn under the title; Left and Right switch between them.
    std::vector<std::string> tabs;
    int tab_index = 0;
    // Keeps the panel width and top edge steady across pages and rows.
    bool steady = false;
    // Optional fixed sizing hints computed across all visible tabs when steady is true.
    float steady_width = 0.0f;
    int steady_rows = 0;
    int steady_section_titles = 0;
    int steady_section_gaps = 0;
    bool steady_reserve_subtitle = false;
    EmoteWheelOverlayState emote_wheel;

    int section_titles() const {
        int n = 0;
        if (!rows.empty()) {
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const std::string& g = rows[i].group;
                if (g.size() > 1u && (i == 0u || g != rows[i - 1u].group)) ++n;
            }
            return n;
        }
        for (std::size_t i = 0; i < section_breaks.size() && i < items.size(); ++i) {
            if (section_breaks[i].size() > 1u) ++n;
        }
        return n;
    }

    int section_gaps() const {
        int n = 0;
        if (!rows.empty()) {
            for (std::size_t i = 1; i < rows.size(); ++i) {
                const std::string& g = rows[i].group;
                if (!g.empty() && g != rows[i - 1u].group) ++n;
            }
            return n;
        }
        for (std::size_t i = 1; i < section_breaks.size() && i < items.size(); ++i) {
            if (!section_breaks[i].empty()) ++n;
        }
        return n;
    }

    // In a notice, continued lines start with two spaces.
    int notice_gaps() const {
        if (!rows.empty()) return 0;
        int n = 0;
        for (std::size_t i = 1; notice && i < items.size(); ++i) {
            if (items[i].rfind("  ", 0) != 0) ++n;
        }
        return n;
    }

    bool operator==(const QuickMenuOverlayState& o) const {
        return open == o.open && title == o.title && subtitle == o.subtitle && footer_hint == o.footer_hint &&
               selected_index == o.selected_index && show_row_numbers == o.show_row_numbers && rows == o.rows &&
               items == o.items && shortcuts == o.shortcuts && section_breaks == o.section_breaks &&
               dock_left == o.dock_left && notice == o.notice && tabs == o.tabs && tab_index == o.tab_index &&
               steady == o.steady && steady_width == o.steady_width && steady_rows == o.steady_rows &&
               steady_section_titles == o.steady_section_titles && steady_section_gaps == o.steady_section_gaps &&
               steady_reserve_subtitle == o.steady_reserve_subtitle && emote_wheel == o.emote_wheel;
    }
    bool operator!=(const QuickMenuOverlayState& o) const { return !(*this == o); }
};

struct RulesPopupOverlayState {
    bool visible = false;
    std::string title;
    std::string subtitle;
    std::vector<MenuRow> rows;
    std::string footer_hint;

    bool operator==(const RulesPopupOverlayState& o) const {
        return visible == o.visible && title == o.title && subtitle == o.subtitle && rows == o.rows &&
               footer_hint == o.footer_hint;
    }
    bool operator!=(const RulesPopupOverlayState& o) const { return !(*this == o); }
};

struct RadialWheelItem {
    std::string id;
    std::string label;
    std::string subtitle;
    std::string badge;
    std::string shortcut;
    MenuRowTone tone = MenuRowTone::None;
    bool equipped = false;
    bool disabled = false;
    std::string disabled_reason;
    std::string action_id;
    std::string action_arg;

    bool operator==(const RadialWheelItem& o) const {
        return id == o.id && label == o.label && subtitle == o.subtitle && badge == o.badge && shortcut == o.shortcut &&
               tone == o.tone && equipped == o.equipped && disabled == o.disabled &&
               disabled_reason == o.disabled_reason && action_id == o.action_id && action_arg == o.action_arg;
    }
    bool operator!=(const RadialWheelItem& o) const { return !(*this == o); }
};

struct RadialWheelOverlayState {
    bool open = false;
    std::string title;
    std::string center_subtitle;
    std::string footer_hint;
    int selected_index = -1;
    bool show_scrim = true;
    bool show_slot_numbers = false;
    ModeHudAccent accent = ModeHudAccent::Cyan;
    bool use_custom_accent = false;
    std::vector<RadialWheelItem> items;

    bool operator==(const RadialWheelOverlayState& o) const {
        return open == o.open && title == o.title && center_subtitle == o.center_subtitle &&
               footer_hint == o.footer_hint && selected_index == o.selected_index && show_scrim == o.show_scrim &&
               show_slot_numbers == o.show_slot_numbers && accent == o.accent &&
               use_custom_accent == o.use_custom_accent && items == o.items;
    }
    bool operator!=(const RadialWheelOverlayState& o) const { return !(*this == o); }
};

enum class CustomHudAnchor : std::uint8_t {
    TopLeft = 0,
    TopRight = 1,
    BottomLeft = 2,
    BottomRight = 3,
};

struct CustomHudPanel {
    std::string id;
    bool visible = false;
    CustomHudAnchor anchor = CustomHudAnchor::BottomRight;
    ModeHudAccent accent = ModeHudAccent::Cyan;
    std::string title;
    std::string subtitle;
    float progress_fraction = -1.0f; // [0, 1] when active; < 0 hides bar
    std::string progress_label;
    std::vector<MenuRow> rows;
    bool persist_in_photo_mode = false;

    bool operator==(const CustomHudPanel& o) const {
        return id == o.id && visible == o.visible && anchor == o.anchor && accent == o.accent && title == o.title &&
               subtitle == o.subtitle &&
               static_cast<int>(progress_fraction * 100.0f) == static_cast<int>(o.progress_fraction * 100.0f) &&
               progress_label == o.progress_label && rows == o.rows &&
               persist_in_photo_mode == o.persist_in_photo_mode;
    }
    bool operator!=(const CustomHudPanel& o) const { return !(*this == o); }
};

struct ThemePreviewOverlayState {
    bool visible = false;
    bool text_input_active = false;
    std::string title;
    std::string message_text;
    MessageKind message_kind = MessageKind::Success;
    std::string card_title;
    std::string card_body;
    std::string selected_row_label;
    std::string selected_row_value;
    std::string font_sample;
    std::string contrast_summary;
    bool contrast_warning = false;
    std::string revert_banner;
    bool show_color_editor = false;
    std::string editing_label;
    std::string editing_hex;
    int slider_r = 0;
    int slider_g = 0;
    int slider_b = 0;
    int slider_a = 255;
    int active_slider = -1;

    bool operator==(const ThemePreviewOverlayState& o) const {
        return visible == o.visible && text_input_active == o.text_input_active && title == o.title &&
               message_text == o.message_text && message_kind == o.message_kind && card_title == o.card_title &&
               card_body == o.card_body && selected_row_label == o.selected_row_label &&
               selected_row_value == o.selected_row_value && font_sample == o.font_sample &&
               contrast_summary == o.contrast_summary && contrast_warning == o.contrast_warning &&
               revert_banner == o.revert_banner && show_color_editor == o.show_color_editor &&
               editing_label == o.editing_label && editing_hex == o.editing_hex && slider_r == o.slider_r &&
               slider_g == o.slider_g && slider_b == o.slider_b && slider_a == o.slider_a &&
               active_slider == o.active_slider;
    }
    bool operator!=(const ThemePreviewOverlayState& o) const { return !(*this == o); }
};

struct FrameAccessibilityOptions {
    bool reduced_motion = false;
    bool bold_text = false;
    float text_scale = 1.0f;
    bool high_visibility_focus = false;

    bool operator==(const FrameAccessibilityOptions& o) const {
        return reduced_motion == o.reduced_motion && bold_text == o.bold_text && text_scale == o.text_scale &&
               high_visibility_focus == o.high_visibility_focus;
    }
    bool operator!=(const FrameAccessibilityOptions& o) const { return !(*this == o); }
};

} // namespace psynet_ui
