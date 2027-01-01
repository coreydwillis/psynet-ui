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
    Whisper = 4,
};

struct HudToast {
    std::string text;
    MessageKind kind = MessageKind::Info;
    float age_sec = 0.0f;
    float duration_sec = 10.0f;
};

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
    std::string prompt_title;
    std::string input_text;
    std::string ghost_suffix;
    std::string hint_line;
    std::vector<std::string> autocomplete_matches;
    int autocomplete_index = -1;
    std::vector<std::string> recent_lines;
    std::vector<MessageKind> recent_kinds;

    bool operator==(const ChatOverlayState& o) const {
        return open == o.open && mask_input == o.mask_input && prompt_title == o.prompt_title &&
               input_text == o.input_text && ghost_suffix == o.ghost_suffix && hint_line == o.hint_line &&
               autocomplete_matches == o.autocomplete_matches && autocomplete_index == o.autocomplete_index &&
               recent_lines == o.recent_lines && recent_kinds == o.recent_kinds;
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

// A menu row split into its label text and a state pill drawn at the right.
// "Friendly Fire: ON" becomes "Friendly Fire" with an ON pill so the state is not written twice.
struct QuickMenuRow {
    enum class Tone { None, On, OnRisky, Off, Ready, Locked, Active };
    std::string text;
    std::string tag;
    Tone tone = Tone::None;
};

inline QuickMenuRow quick_menu_row(const std::string& label) {
    struct Mark {
        const char* text;
        const char* tag;
        QuickMenuRow::Tone tone;
    };
    static constexpr Mark kMarks[] = {
        {": LOCKED", "LOCKED", QuickMenuRow::Tone::Locked},
        {": READY", "READY", QuickMenuRow::Tone::Ready},
        {"(ACTIVE)", "ACTIVE", QuickMenuRow::Tone::Active},
        {": ON", "ON", QuickMenuRow::Tone::On},
        {"Free-Roam ON", "ON", QuickMenuRow::Tone::On},
        {": OFF", "OFF", QuickMenuRow::Tone::Off},
    };
    QuickMenuRow row;
    row.text = label;
    for (const Mark& m : kMarks) {
        std::size_t at = label.find(m.text);
        if (at == std::string::npos) continue;
        const std::string mark = m.text;
        const std::string rest = label.substr(at + mark.size());
        if (!rest.empty() && rest[0] >= 'A' && rest[0] <= 'Z') continue; // ": ONLINE" is not ON
        row.tag = m.tag;
        row.tone = m.tone;
        const bool risky = label.find("Friendly Fire") != std::string::npos ||
                           label.find("One-Hit KO") != std::string::npos;
        if (risky && row.tone == QuickMenuRow::Tone::On) row.tone = QuickMenuRow::Tone::OnRisky;
        // Strip the state only when it stands alone at the end or before a parenthetical note
        if (mark[0] == 'F') at += 9; // Keep "Free-Roam"
        if (rest.empty() || rest.rfind(" (", 0) == 0) {
            row.text = label.substr(0, at);
            while (!row.text.empty() && row.text.back() == ' ') row.text.pop_back();
            row.text += rest;
        }
        break;
    }
    return row;
}

// A badge that only says ON or OFF is drawn as the same pill a label's own state gets.
inline bool is_state_badge(const std::string& badge) { return badge == "ON" || badge == "OFF"; }

struct QuickMenuOverlayState {
    bool open = false;
    std::string title;
    std::string subtitle;
    std::string footer_hint;
    int selected_index = 0;
    bool show_row_numbers = true;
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
    EmoteWheelOverlayState emote_wheel;

    int section_titles() const {
        int n = 0;
        for (std::size_t i = 0; i < section_breaks.size() && i < items.size(); ++i) {
            if (section_breaks[i].size() > 1) ++n;
        }
        return n;
    }

    int section_gaps() const {
        int n = 0;
        for (std::size_t i = 1; i < section_breaks.size() && i < items.size(); ++i) {
            if (!section_breaks[i].empty()) ++n;
        }
        return n;
    }

    // In a notice, continued lines start with two spaces.
    int notice_gaps() const {
        int n = 0;
        for (std::size_t i = 1; notice && i < items.size(); ++i) {
            if (items[i].rfind("  ", 0) != 0) ++n;
        }
        return n;
    }

    bool operator==(const QuickMenuOverlayState& o) const {
        return open == o.open && title == o.title && subtitle == o.subtitle && footer_hint == o.footer_hint &&
               selected_index == o.selected_index && show_row_numbers == o.show_row_numbers && items == o.items &&
               shortcuts == o.shortcuts && section_breaks == o.section_breaks && dock_left == o.dock_left &&
               notice == o.notice && tabs == o.tabs && tab_index == o.tab_index && steady == o.steady &&
               emote_wheel == o.emote_wheel;
    }
    bool operator!=(const QuickMenuOverlayState& o) const { return !(*this == o); }
};

} // namespace psynet_ui
