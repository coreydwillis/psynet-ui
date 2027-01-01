#pragma once

// Header-only C++17 wrapper over psynet_ui/c_api.h.
// Depends solely on the C ABI header and the C++17 standard library so C++ games
// can link against psynet_ui::c_shared or psynet_ui::c_static across compiler
// and standard library boundaries.

#include "psynet_ui/c_api.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui::c_api {

template <typename T>
inline T init_struct() noexcept {
    T value{};
    value.struct_size = static_cast<uint32_t>(sizeof(T));
    value.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    return value;
}

inline psynet_ui_str_view to_str_view(std::string_view text) noexcept {
    psynet_ui_str_view view{};
    view.data = text.empty() ? nullptr : text.data();
    view.length = text.size();
    return view;
}

inline std::string_view from_str_view(psynet_ui_str_view view) noexcept {
    if (view.data == nullptr || view.length == 0u) return {};
    return std::string_view(view.data, view.length);
}

struct Player {
    std::string id;
    std::string name;
    std::string role;
    std::string location;
    int32_t team = 0;
    int32_t score = 0;
    int32_t ping_ms = -1;
    bool is_host = false;
    bool is_local = false;
    bool alive = true;
    bool ready = false;
};

struct Session {
    uint32_t connection = PSYNET_UI_CONNECTION_DISCONNECTED;
    bool is_host = false;
    std::string room_code;
    std::string failure_reason;
    int32_t relay_ping_ms = -1;
    int32_t max_players = 0;
    std::vector<Player> players;
};

struct MenuRow {
    std::string id;
    std::string label;
    std::string description;
    std::string value_text;
    std::string group;
    std::string shortcut;
    uint32_t tone = PSYNET_UI_ROW_TONE_NONE;
    bool host_only = false;
    bool risky = false;
    bool needs_confirm = false;
    bool disabled = false;
    bool hide_if_service_missing = false;
    std::string disabled_reason;
    std::string action_id;
    std::string action_arg;
    std::string required_service;
};

struct MenuTab {
    std::string id;
    std::string label;
    bool host_only = false;
    std::vector<MenuRow> rows;
};

struct Mode {
    std::string id;
    std::string name;
    std::string description;
    int32_t min_players = 1;
    int32_t max_players = 8;
    uint32_t accent = PSYNET_UI_ACCENT_LIME;
};

struct World {
    std::string id;
    std::string name;
    std::string group;
    bool available = true;
};

struct Character {
    std::string id;
    std::string name;
    std::string group;
    bool active = false;
};

struct SaveSlot {
    std::string id;
    std::string label;
    std::string summary;
    bool empty = false;
};

struct Rule {
    std::string id;
    std::string label;
    std::string value_text;
    std::string description;
    uint32_t tone = PSYNET_UI_ROW_TONE_NONE;
    bool host_only = true;
    bool risky = false;
};

struct Catalog {
    std::vector<Mode> modes;
    std::vector<World> worlds;
    std::vector<Character> characters;
    std::vector<SaveSlot> save_slots;
    std::vector<Rule> rules;
};

struct Toast {
    std::string text;
    uint32_t kind = PSYNET_UI_MESSAGE_INFO;
    float age_sec = 0.0f;
    float duration_sec = 10.0f;
    std::string sender;
};

struct RadarBlip {
    float rel_x = 0.0f;
    float rel_y = 0.0f;
    float dist_meters = 0.0f;
    uint32_t kind = PSYNET_UI_RADAR_BLIP_TEAMMATE;
    bool is_ping = false;
    bool is_seeker = false;
    bool is_player = false;
    std::string label;
};

struct SafeZone {
    std::string name;
    uint32_t kind = PSYNET_UI_SAFE_ZONE_CUSTOM;
    float x_frac = 0.0f;
    float y_frac = 0.0f;
    float w_frac = 0.0f;
    float h_frac = 0.0f;
};

struct ModePanel {
    bool visible = false;
    bool center_alert_persist_in_photo_mode = false;
    bool show_radar = false;
    bool photo_mode = false;
    uint32_t accent = PSYNET_UI_ACCENT_LIME;
    std::string title;
    std::string subtitle;
    std::string role_banner;
    std::string center_alert;
    float progress_fraction = -1.0f;
    std::string progress_label;
    int32_t local_rank_index = -1;
    std::vector<std::string> scoreboard_lines;
    std::string hotkey_strip;
    int32_t crosshair = 0;
    float crosshair_fill = 0.0f;
    float radar_heading_x = 0.0f;
    float radar_heading_y = 1.0f;
    std::string radar_footer;
    std::vector<RadarBlip> radar_blips;
};

struct Chat {
    bool open = false;
    bool mask_input = false;
    bool is_command_mode = false;
    std::string prompt_title;
    std::string input_text;
    std::string ghost_suffix;
    std::string hint_line;
    std::vector<std::string> autocomplete_matches;
    int32_t autocomplete_index = -1;
    std::vector<std::string> recent_lines;
    std::vector<uint32_t> recent_kinds;
    std::vector<std::string> recent_senders;
};

struct Hud {
    int32_t fps = 0;
    std::string status_text;
    std::string roster_title;
    bool has_mode_panel = false;
    ModePanel mode_panel;
    std::vector<Toast> toasts;
    bool has_chat = false;
    Chat chat;
    std::vector<SafeZone> safe_zones;
};

struct Action {
    uint64_t request_id = 0u;
    uint32_t kind = PSYNET_UI_ACTION_CUSTOM_GAME_ACTION;
    std::string action_id;
    std::string arg;
    std::string target_id;
    std::string value;
    bool confirmed = false;
};

struct ActionStatus {
    uint64_t request_id = 0u;
    uint32_t state = PSYNET_UI_ACTION_STATE_IDLE;
    std::string action_id;
    std::string message;
};

struct InputCapture {
    bool keyboard = false;
    bool mouse = false;
    bool controller = false;
    bool text_input = false;
};

struct CreateOptions {
    psynet_ui_alloc_fn alloc_fn = nullptr;
    psynet_ui_free_fn free_fn = nullptr;
    void* alloc_user_data = nullptr;
    uint32_t min_log_level = PSYNET_UI_LOG_INFO;
    uint32_t flags = 0u;
    std::function<void(uint32_t level, std::string_view message)> log_fn;
    std::function<ActionStatus(const Action& action)> action_fn;
};

// Move-only RAII owner for psynet_ui_context*.
// CallbackState is heap-allocated so moving Context never invalidates user_data.
class Context {
public:
    Context() noexcept = default;

    ~Context() noexcept { reset(); }

    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    Context(Context&& other) noexcept
        : ctx_(other.ctx_), callbacks_(std::move(other.callbacks_)) {
        other.ctx_ = nullptr;
    }

    Context& operator=(Context&& other) noexcept {
        if (this != &other) {
            reset();
            ctx_ = other.ctx_;
            callbacks_ = std::move(other.callbacks_);
            other.ctx_ = nullptr;
        }
        return *this;
    }

    void reset() noexcept {
        // Destroy context before callbacks so destroy-time logs remain valid.
        if (ctx_ != nullptr) {
            psynet_ui_destroy(ctx_);
            ctx_ = nullptr;
        }
        callbacks_.reset();
    }

    explicit operator bool() const noexcept { return ctx_ != nullptr; }
    psynet_ui_context* raw() const noexcept { return ctx_; }

    static psynet_ui_result create(const CreateOptions& options, Context& out_context,
                                   uint32_t header_abi_version = PSYNET_UI_C_ABI_VERSION) noexcept {
        out_context.reset();
        std::unique_ptr<CallbackState> state;
        try {
            state = std::make_unique<CallbackState>();
            state->log_fn = options.log_fn;
            state->action_fn = options.action_fn;
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }

        psynet_ui_create_desc desc = init_struct<psynet_ui_create_desc>();
        desc.alloc_fn = options.alloc_fn;
        desc.free_fn = options.free_fn;
        desc.alloc_user_data = options.alloc_user_data;
        desc.min_log_level = options.min_log_level;
        desc.flags = options.flags;
        if (state->log_fn) {
            desc.log_fn = &Context::log_trampoline;
            desc.log_user_data = state.get();
        }
        if (state->action_fn) {
            desc.action_fn = &Context::action_trampoline;
            desc.action_user_data = state.get();
        }

        psynet_ui_context* raw_ctx = nullptr;
        const psynet_ui_result r = psynet_ui_create(header_abi_version, &desc, &raw_ctx);
        if (r != PSYNET_UI_OK) {
            return r;
        }
        out_context.ctx_ = raw_ctx;
        out_context.callbacks_ = std::move(state);
        return PSYNET_UI_OK;
    }

    std::string_view last_error() const noexcept {
        size_t len = 0u;
        const char* msg = psynet_ui_last_error(ctx_, &len);
        return (msg == nullptr || len == 0u) ? std::string_view{} : std::string_view(msg, len);
    }

    psynet_ui_result set_theme_json(std::string_view game_json, std::string_view player_json = {}) noexcept {
        return psynet_ui_set_theme_json(
            ctx_,
            game_json.empty() ? nullptr : game_json.data(),
            game_json.size(),
            player_json.empty() ? nullptr : player_json.data(),
            player_json.size());
    }

    psynet_ui_result reset_theme() noexcept { return psynet_ui_reset_theme(ctx_); }

    psynet_ui_result set_services(const psynet_ui_services_desc& services) noexcept {
        return psynet_ui_set_services(ctx_, &services);
    }

    psynet_ui_result set_session(const Session& session) noexcept {
        try {
            std::vector<psynet_ui_player_entry> players;
            players.reserve(session.players.size());
            for (const Player& p : session.players) {
                psynet_ui_player_entry cp = init_struct<psynet_ui_player_entry>();
                cp.id = to_str_view(p.id);
                cp.name = to_str_view(p.name);
                cp.role = to_str_view(p.role);
                cp.location = to_str_view(p.location);
                cp.team = p.team;
                cp.score = p.score;
                cp.ping_ms = p.ping_ms;
                cp.is_host = p.is_host ? 1u : 0u;
                cp.is_local = p.is_local ? 1u : 0u;
                cp.alive = p.alive ? 1u : 0u;
                cp.ready = p.ready ? 1u : 0u;
                players.push_back(cp);
            }
            psynet_ui_session_desc desc = init_struct<psynet_ui_session_desc>();
            desc.connection = session.connection;
            desc.is_host = session.is_host ? 1u : 0u;
            desc.room_code = to_str_view(session.room_code);
            desc.failure_reason = to_str_view(session.failure_reason);
            desc.relay_ping_ms = session.relay_ping_ms;
            desc.max_players = session.max_players;
            desc.players = players.empty() ? nullptr : players.data();
            desc.player_count = players.size();
            return psynet_ui_set_session(ctx_, &desc);
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    psynet_ui_result set_tabs(const std::vector<MenuTab>& tabs) noexcept {
        try {
            std::vector<std::vector<psynet_ui_menu_row>> row_storage(tabs.size());
            std::vector<psynet_ui_menu_tab> c_tabs;
            c_tabs.reserve(tabs.size());
            for (std::size_t i = 0u; i < tabs.size(); ++i) {
                const MenuTab& t = tabs[i];
                std::vector<psynet_ui_menu_row>& c_rows = row_storage[i];
                c_rows.reserve(t.rows.size());
                for (const MenuRow& r : t.rows) {
                    psynet_ui_menu_row cr = init_struct<psynet_ui_menu_row>();
                    cr.id = to_str_view(r.id);
                    cr.label = to_str_view(r.label);
                    cr.description = to_str_view(r.description);
                    cr.value_text = to_str_view(r.value_text);
                    cr.group = to_str_view(r.group);
                    cr.shortcut = to_str_view(r.shortcut);
                    cr.tone = r.tone;
                    cr.host_only = r.host_only ? 1u : 0u;
                    cr.risky = r.risky ? 1u : 0u;
                    cr.needs_confirm = r.needs_confirm ? 1u : 0u;
                    cr.disabled = r.disabled ? 1u : 0u;
                    cr.hide_if_service_missing = r.hide_if_service_missing ? 1u : 0u;
                    cr.disabled_reason = to_str_view(r.disabled_reason);
                    cr.action_id = to_str_view(r.action_id);
                    cr.action_arg = to_str_view(r.action_arg);
                    cr.required_service = to_str_view(r.required_service);
                    c_rows.push_back(cr);
                }
                psynet_ui_menu_tab ct = init_struct<psynet_ui_menu_tab>();
                ct.id = to_str_view(t.id);
                ct.label = to_str_view(t.label);
                ct.host_only = t.host_only ? 1u : 0u;
                ct.rows = c_rows.empty() ? nullptr : c_rows.data();
                ct.row_count = c_rows.size();
                c_tabs.push_back(ct);
            }
            return psynet_ui_set_tabs(ctx_, c_tabs.empty() ? nullptr : c_tabs.data(), c_tabs.size());
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    psynet_ui_result set_catalog(const Catalog& catalog) noexcept {
        try {
            std::vector<psynet_ui_mode_entry> modes;
            modes.reserve(catalog.modes.size());
            for (const Mode& m : catalog.modes) {
                psynet_ui_mode_entry cm = init_struct<psynet_ui_mode_entry>();
                cm.id = to_str_view(m.id);
                cm.name = to_str_view(m.name);
                cm.description = to_str_view(m.description);
                cm.min_players = m.min_players;
                cm.max_players = m.max_players;
                cm.accent = m.accent;
                modes.push_back(cm);
            }

            std::vector<psynet_ui_world_entry> worlds;
            worlds.reserve(catalog.worlds.size());
            for (const World& w : catalog.worlds) {
                psynet_ui_world_entry cw = init_struct<psynet_ui_world_entry>();
                cw.id = to_str_view(w.id);
                cw.name = to_str_view(w.name);
                cw.group = to_str_view(w.group);
                cw.available = w.available ? 1u : 0u;
                worlds.push_back(cw);
            }

            std::vector<psynet_ui_character_entry> chars;
            chars.reserve(catalog.characters.size());
            for (const Character& c : catalog.characters) {
                psynet_ui_character_entry cc = init_struct<psynet_ui_character_entry>();
                cc.id = to_str_view(c.id);
                cc.name = to_str_view(c.name);
                cc.group = to_str_view(c.group);
                cc.active = c.active ? 1u : 0u;
                chars.push_back(cc);
            }

            std::vector<psynet_ui_save_slot_entry> slots;
            slots.reserve(catalog.save_slots.size());
            for (const SaveSlot& s : catalog.save_slots) {
                psynet_ui_save_slot_entry cs = init_struct<psynet_ui_save_slot_entry>();
                cs.id = to_str_view(s.id);
                cs.label = to_str_view(s.label);
                cs.summary = to_str_view(s.summary);
                cs.empty = s.empty ? 1u : 0u;
                slots.push_back(cs);
            }

            std::vector<psynet_ui_rule_entry> rules;
            rules.reserve(catalog.rules.size());
            for (const Rule& r : catalog.rules) {
                psynet_ui_rule_entry cr = init_struct<psynet_ui_rule_entry>();
                cr.id = to_str_view(r.id);
                cr.label = to_str_view(r.label);
                cr.value_text = to_str_view(r.value_text);
                cr.description = to_str_view(r.description);
                cr.tone = r.tone;
                cr.host_only = r.host_only ? 1u : 0u;
                cr.risky = r.risky ? 1u : 0u;
                rules.push_back(cr);
            }

            psynet_ui_catalog_desc desc = init_struct<psynet_ui_catalog_desc>();
            desc.modes = modes.empty() ? nullptr : modes.data();
            desc.mode_count = modes.size();
            desc.worlds = worlds.empty() ? nullptr : worlds.data();
            desc.world_count = worlds.size();
            desc.characters = chars.empty() ? nullptr : chars.data();
            desc.character_count = chars.size();
            desc.save_slots = slots.empty() ? nullptr : slots.data();
            desc.save_slot_count = slots.size();
            desc.rules = rules.empty() ? nullptr : rules.data();
            desc.rule_count = rules.size();
            return psynet_ui_set_catalog(ctx_, &desc);
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    psynet_ui_result set_hud(const Hud& hud) noexcept {
        try {
            std::vector<psynet_ui_toast> toasts;
            toasts.reserve(hud.toasts.size());
            for (const Toast& t : hud.toasts) {
                psynet_ui_toast ct = init_struct<psynet_ui_toast>();
                ct.text = to_str_view(t.text);
                ct.kind = t.kind;
                ct.age_sec = t.age_sec;
                ct.duration_sec = t.duration_sec;
                ct.sender = to_str_view(t.sender);
                toasts.push_back(ct);
            }

            std::vector<psynet_ui_safe_zone> zones;
            zones.reserve(hud.safe_zones.size());
            for (const SafeZone& z : hud.safe_zones) {
                psynet_ui_safe_zone cz = init_struct<psynet_ui_safe_zone>();
                cz.name = to_str_view(z.name);
                cz.kind = z.kind;
                cz.x_frac = z.x_frac;
                cz.y_frac = z.y_frac;
                cz.w_frac = z.w_frac;
                cz.h_frac = z.h_frac;
                zones.push_back(cz);
            }

            std::vector<psynet_ui_str_view> scoreboard;
            std::vector<psynet_ui_radar_blip> blips;
            psynet_ui_mode_panel_desc mp = init_struct<psynet_ui_mode_panel_desc>();
            if (hud.has_mode_panel) {
                const ModePanel& src = hud.mode_panel;
                scoreboard.reserve(src.scoreboard_lines.size());
                for (const std::string& s : src.scoreboard_lines) scoreboard.push_back(to_str_view(s));
                blips.reserve(src.radar_blips.size());
                for (const RadarBlip& b : src.radar_blips) {
                    psynet_ui_radar_blip cb = init_struct<psynet_ui_radar_blip>();
                    cb.rel_x = b.rel_x;
                    cb.rel_y = b.rel_y;
                    cb.dist_meters = b.dist_meters;
                    cb.kind = b.kind;
                    cb.is_ping = b.is_ping ? 1u : 0u;
                    cb.is_seeker = b.is_seeker ? 1u : 0u;
                    cb.is_player = b.is_player ? 1u : 0u;
                    cb.label = to_str_view(b.label);
                    blips.push_back(cb);
                }
                mp.visible = src.visible ? 1u : 0u;
                mp.center_alert_persist_in_photo_mode = src.center_alert_persist_in_photo_mode ? 1u : 0u;
                mp.show_radar = src.show_radar ? 1u : 0u;
                mp.photo_mode = src.photo_mode ? 1u : 0u;
                mp.accent = src.accent;
                mp.title = to_str_view(src.title);
                mp.subtitle = to_str_view(src.subtitle);
                mp.role_banner = to_str_view(src.role_banner);
                mp.center_alert = to_str_view(src.center_alert);
                mp.progress_fraction = src.progress_fraction;
                mp.progress_label = to_str_view(src.progress_label);
                mp.local_rank_index = src.local_rank_index;
                mp.scoreboard_lines = scoreboard.empty() ? nullptr : scoreboard.data();
                mp.scoreboard_line_count = scoreboard.size();
                mp.hotkey_strip = to_str_view(src.hotkey_strip);
                mp.crosshair = src.crosshair;
                mp.crosshair_fill = src.crosshair_fill;
                mp.radar_heading_x = src.radar_heading_x;
                mp.radar_heading_y = src.radar_heading_y;
                mp.radar_footer = to_str_view(src.radar_footer);
                mp.radar_blips = blips.empty() ? nullptr : blips.data();
                mp.radar_blip_count = blips.size();
            }

            std::vector<psynet_ui_str_view> matches;
            std::vector<psynet_ui_str_view> lines;
            std::vector<psynet_ui_str_view> senders;
            psynet_ui_chat_desc ch = init_struct<psynet_ui_chat_desc>();
            if (hud.has_chat) {
                const Chat& src = hud.chat;
                matches.reserve(src.autocomplete_matches.size());
                for (const std::string& s : src.autocomplete_matches) matches.push_back(to_str_view(s));
                lines.reserve(src.recent_lines.size());
                for (const std::string& s : src.recent_lines) lines.push_back(to_str_view(s));
                senders.reserve(src.recent_senders.size());
                for (const std::string& s : src.recent_senders) senders.push_back(to_str_view(s));
                ch.open = src.open ? 1u : 0u;
                ch.mask_input = src.mask_input ? 1u : 0u;
                ch.is_command_mode = src.is_command_mode ? 1u : 0u;
                ch.prompt_title = to_str_view(src.prompt_title);
                ch.input_text = to_str_view(src.input_text);
                ch.ghost_suffix = to_str_view(src.ghost_suffix);
                ch.hint_line = to_str_view(src.hint_line);
                ch.autocomplete_matches = matches.empty() ? nullptr : matches.data();
                ch.autocomplete_match_count = matches.size();
                ch.autocomplete_index = src.autocomplete_index;
                ch.recent_lines = lines.empty() ? nullptr : lines.data();
                ch.recent_line_count = lines.size();
                ch.recent_kinds = src.recent_kinds.empty() ? nullptr : src.recent_kinds.data();
                ch.recent_kind_count = src.recent_kinds.size();
                ch.recent_senders = senders.empty() ? nullptr : senders.data();
                ch.recent_sender_count = senders.size();
            }

            psynet_ui_hud_desc desc = init_struct<psynet_ui_hud_desc>();
            desc.fps = hud.fps;
            desc.status_text = to_str_view(hud.status_text);
            desc.roster_title = to_str_view(hud.roster_title);
            desc.mode_panel = hud.has_mode_panel ? &mp : nullptr;
            desc.toasts = toasts.empty() ? nullptr : toasts.data();
            desc.toast_count = toasts.size();
            desc.chat = hud.has_chat ? &ch : nullptr;
            desc.safe_zones = zones.empty() ? nullptr : zones.data();
            desc.safe_zone_count = zones.size();
            return psynet_ui_set_hud(ctx_, &desc);
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    psynet_ui_result push_action_updates(const std::vector<ActionStatus>& updates) noexcept {
        try {
            std::vector<psynet_ui_action_status> c_updates;
            c_updates.reserve(updates.size());
            for (const ActionStatus& st : updates) {
                psynet_ui_action_status cs = init_struct<psynet_ui_action_status>();
                cs.request_id = st.request_id;
                cs.state = st.state;
                cs.action_id = to_str_view(st.action_id);
                cs.message = to_str_view(st.message);
                c_updates.push_back(cs);
            }
            return psynet_ui_push_action_updates(ctx_, c_updates.empty() ? nullptr : c_updates.data(),
                                                 c_updates.size());
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    psynet_ui_result set_panel(uint32_t panel_kind) noexcept { return psynet_ui_set_panel(ctx_, panel_kind); }

    psynet_ui_result panel(uint32_t& out_panel_kind) const noexcept {
        return psynet_ui_get_panel(ctx_, &out_panel_kind);
    }

    psynet_ui_result set_roster_open(bool open) noexcept { return psynet_ui_set_roster_open(ctx_, open ? 1u : 0u); }
    psynet_ui_result select_tab(int32_t tab_index) noexcept { return psynet_ui_select_tab(ctx_, tab_index); }
    psynet_ui_result move_selection(int32_t delta) noexcept { return psynet_ui_move_selection(ctx_, delta); }

    psynet_ui_result activate_selected(ActionStatus& out_status,
                                       uint32_t action_kind = PSYNET_UI_ACTION_CUSTOM_GAME_ACTION,
                                       std::string_view target_id = {},
                                       std::string_view value = {}) noexcept {
        psynet_ui_action_status c_st = init_struct<psynet_ui_action_status>();
        const psynet_ui_result r = psynet_ui_activate_selected(
            ctx_,
            action_kind,
            target_id.empty() ? nullptr : target_id.data(),
            target_id.size(),
            value.empty() ? nullptr : value.data(),
            value.size(),
            &c_st);
        if (r != PSYNET_UI_OK) return r;
        return copy_status(c_st, out_status);
    }

    psynet_ui_result dispatch_action(const Action& action, ActionStatus& out_status) noexcept {
        psynet_ui_action c_act = init_struct<psynet_ui_action>();
        c_act.request_id = action.request_id;
        c_act.kind = action.kind;
        c_act.action_id = to_str_view(action.action_id);
        c_act.arg = to_str_view(action.arg);
        c_act.target_id = to_str_view(action.target_id);
        c_act.value = to_str_view(action.value);
        c_act.confirmed = action.confirmed ? 1u : 0u;
        psynet_ui_action_status c_st = init_struct<psynet_ui_action_status>();
        const psynet_ui_result r = psynet_ui_dispatch_action(ctx_, &c_act, &c_st);
        if (r != PSYNET_UI_OK) return r;
        return copy_status(c_st, out_status);
    }

    psynet_ui_result latest_status(ActionStatus& out_status) const noexcept {
        psynet_ui_action_status c_st = init_struct<psynet_ui_action_status>();
        const psynet_ui_result r = psynet_ui_get_latest_status(ctx_, &c_st);
        if (r != PSYNET_UI_OK) return r;
        return copy_status(c_st, out_status);
    }

    psynet_ui_result build_frame(int32_t screen_w, int32_t screen_h, psynet_ui_draw_list_view& out_view,
                                 int32_t ui_scale_percent = 100, float time_sec = 0.0f,
                                 float modal_open_sec = 1.0f) noexcept {
        psynet_ui_frame_desc desc = init_struct<psynet_ui_frame_desc>();
        desc.screen_w = screen_w;
        desc.screen_h = screen_h;
        desc.ui_scale_percent = ui_scale_percent;
        desc.time_sec = time_sec;
        desc.modal_open_sec = modal_open_sec;
        out_view = init_struct<psynet_ui_draw_list_view>();
        return psynet_ui_build_frame(ctx_, &desc, &out_view);
    }

    psynet_ui_result input_capture(InputCapture& out_capture) const noexcept {
        psynet_ui_input_capture cap = init_struct<psynet_ui_input_capture>();
        const psynet_ui_result r = psynet_ui_get_input_capture(ctx_, &cap);
        if (r != PSYNET_UI_OK) return r;
        out_capture.keyboard = (cap.keyboard != 0u);
        out_capture.mouse = (cap.mouse != 0u);
        out_capture.controller = (cap.controller != 0u);
        out_capture.text_input = (cap.text_input != 0u);
        return PSYNET_UI_OK;
    }

private:
    struct CallbackState {
        std::function<void(uint32_t level, std::string_view message)> log_fn;
        std::function<ActionStatus(const Action& action)> action_fn;
    };

    static psynet_ui_result copy_status(const psynet_ui_action_status& src, ActionStatus& dst) noexcept {
        try {
            dst.request_id = src.request_id;
            dst.state = src.state;
            dst.action_id.assign(from_str_view(src.action_id));
            dst.message.assign(from_str_view(src.message));
            return PSYNET_UI_OK;
        } catch (...) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }
    }

    static void PSYNET_UI_CALL log_trampoline(uint32_t level, const char* message, size_t message_len,
                                              void* user_data) noexcept {
        CallbackState* state = static_cast<CallbackState*>(user_data);
        if (state == nullptr || !state->log_fn) return;
        try {
            state->log_fn(level, (message == nullptr || message_len == 0u)
                                     ? std::string_view{}
                                     : std::string_view(message, message_len));
        } catch (...) {
            // Never propagate exceptions back into the C ABI.
        }
    }

    static void PSYNET_UI_CALL action_trampoline(const psynet_ui_action* action, psynet_ui_action_reply* out_reply,
                                                 void* user_data) noexcept {
        CallbackState* state = static_cast<CallbackState*>(user_data);
        if (state == nullptr || !state->action_fn || action == nullptr || out_reply == nullptr) return;
        try {
            Action req;
            req.request_id = action->request_id;
            req.kind = action->kind;
            req.action_id.assign(from_str_view(action->action_id));
            req.arg.assign(from_str_view(action->arg));
            req.target_id.assign(from_str_view(action->target_id));
            req.value.assign(from_str_view(action->value));
            req.confirmed = (action->confirmed != 0u);

            const ActionStatus reply = state->action_fn(req);
            out_reply->request_id = (reply.request_id != 0u) ? reply.request_id : action->request_id;
            out_reply->state = reply.state;
            if (out_reply->message_buf != nullptr && out_reply->message_cap > 0u) {
                const std::size_t n = std::min(reply.message.size(), out_reply->message_cap);
                if (n > 0u) {
                    std::memcpy(out_reply->message_buf, reply.message.data(), n);
                }
                out_reply->message_len = n;
            }
        } catch (...) {
            out_reply->state = PSYNET_UI_ACTION_STATE_FAILED;
            out_reply->message_len = 0u;
        }
    }

    psynet_ui_context* ctx_ = nullptr;
    std::unique_ptr<CallbackState> callbacks_;
};

} // namespace psynet_ui::c_api
