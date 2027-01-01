#ifndef PSYNET_UI_C_API_H
#define PSYNET_UI_C_API_H

/*
 * Stable C ABI for psynet-ui.
 *
 * Compiles as strict C99, MSVC C, and C++17. Uses only fixed-width integers,
 * size_t, floats, and UTF-8 byte slices with explicit lengths. No bool, int,
 * long, compiler-dependent enums, or C++ types cross this boundary.
 *
 * ABI versioning:
 *   Major version stays at 0 until both initial game integrations have used it.
 *   Callers pass PSYNET_UI_C_ABI_VERSION to psynet_ui_create(). The library
 *   accepts callers with the same major version and minor version <= library
 *   minor version. Older headers with smaller struct_size values continue to
 *   work; omitted trailing fields receive defaults and output structs are never
 *   written past the caller's struct_size.
 *
 * Pointer ownership and lifetimes:
 *   - All input pointers and UTF-8 byte slices are borrowed only for the
 *     duration of the call. Input UTF-8 slices do not need a NUL terminator.
 *     The overlay copies every string and array it keeps.
 *   - Output string views (including psynet_ui_last_error(), draw command
 *     text/role slices, and psynet_ui_action_status strings) and the draw
 *     command array returned by psynet_ui_build_frame() are borrowed from the
 *     context and are guaranteed NUL-terminated at data[length]. They remain
 *     valid until the next mutating call on the same context, the next
 *     psynet_ui_build_frame() call on that context, or psynet_ui_destroy().
 *   - psynet_ui_result_string() returns a static string literal that lives
 *     for the lifetime of the library.
 *
 * Calling convention:
 *   Every exported function and every callback typedef uses PSYNET_UI_CALL
 *   (__cdecl on 32-bit and 64-bit Windows, empty elsewhere).
 *
 * Allocator and log callbacks:
 *   - alloc_fn and free_fn must either both be NULL (use default allocation)
 *     or both be non-NULL. When supplied, they allocate and free the opaque
 *     context itself and the C ABI frame command buffer and string arena.
 *     Internal C++ core containers still use standard allocation until the
 *     memory-budget milestone tracks every allocation.
 *   - log_fn receives UTF-8 messages (not guaranteed to end with a newline)
 *     whenever level >= min_log_level.
 *   - Callbacks run synchronously on the calling thread and must never throw
 *     or call back into the same context re-entrantly.
 *
 * Threading rules:
 *   - psynet_ui_abi_version() and psynet_ui_result_string() are stateless and
 *     safe to call from any thread at any time.
 *   - A single psynet_ui_context has no internal locking: calls on the same
 *     context must be externally synchronized (normally the render/UI thread).
 *   - There is no global mutable state, so separate contexts may be created,
 *     updated, rendered, and destroyed concurrently on different threads.
 *   - Action and host service callbacks are invoked synchronously on the
 *     thread calling into the context and must not block the render thread.
 */

#include <stddef.h>
#include <stdint.h>

#define PSYNET_UI_C_ABI_MAJOR 0u
#define PSYNET_UI_C_ABI_MINOR 1u
#define PSYNET_UI_C_ABI_PATCH 0u

#define PSYNET_UI_C_ABI_MAKE_VERSION(major, minor, patch) \
    ((((uint32_t)(major) & 0xFFu) << 16u) | \
     (((uint32_t)(minor) & 0xFFu) << 8u) | \
     ((uint32_t)(patch) & 0xFFu))

#define PSYNET_UI_C_ABI_VERSION \
    PSYNET_UI_C_ABI_MAKE_VERSION(PSYNET_UI_C_ABI_MAJOR, PSYNET_UI_C_ABI_MINOR, PSYNET_UI_C_ABI_PATCH)

#define PSYNET_UI_C_ABI_VERSION_MAJOR(v) (((uint32_t)(v) >> 16u) & 0xFFu)
#define PSYNET_UI_C_ABI_VERSION_MINOR(v) (((uint32_t)(v) >> 8u) & 0xFFu)
#define PSYNET_UI_C_ABI_VERSION_PATCH(v) ((uint32_t)(v) & 0xFFu)

#define PSYNET_UI_STRUCT_VERSION_1 1u

#if defined(_WIN32)
#define PSYNET_UI_CALL __cdecl
#else
#define PSYNET_UI_CALL
#endif

#if defined(PSYNET_UI_SHARED)
#if defined(_WIN32)
#if defined(PSYNET_UI_EXPORTS)
#define PSYNET_UI_API __declspec(dllexport)
#else
#define PSYNET_UI_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define PSYNET_UI_API __attribute__((visibility("default")))
#else
#define PSYNET_UI_API
#endif
#else
#define PSYNET_UI_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t psynet_ui_result;

/* Result codes. */
#define PSYNET_UI_OK 0u
#define PSYNET_UI_ERR_NULL_POINTER 1u
#define PSYNET_UI_ERR_INVALID_ARGUMENT 2u
#define PSYNET_UI_ERR_EMPTY_STRING 3u
#define PSYNET_UI_ERR_VERSION_MISMATCH 4u
#define PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH 5u
#define PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION 6u
#define PSYNET_UI_ERR_OUT_OF_MEMORY 7u
#define PSYNET_UI_ERR_THEME_PARSE 8u
#define PSYNET_UI_ERR_NO_HOST_CALLBACK 9u
#define PSYNET_UI_ERR_INTERNAL 10u

/* Log levels. */
#define PSYNET_UI_LOG_DEBUG 0u
#define PSYNET_UI_LOG_INFO 1u
#define PSYNET_UI_LOG_WARN 2u
#define PSYNET_UI_LOG_ERROR 3u

/* Connection states (matches psynet_ui::ConnectionState). */
#define PSYNET_UI_CONNECTION_DISCONNECTED 0u
#define PSYNET_UI_CONNECTION_CONNECTING 1u
#define PSYNET_UI_CONNECTION_CONNECTED 2u
#define PSYNET_UI_CONNECTION_FAILED 3u

/* Overlay panel kinds (matches psynet_ui::OverlayPanelKind). */
#define PSYNET_UI_PANEL_NONE 0u
#define PSYNET_UI_PANEL_QUICK_MENU 1u
#define PSYNET_UI_PANEL_MODES 2u
#define PSYNET_UI_PANEL_WORLDS 3u
#define PSYNET_UI_PANEL_CHARACTERS 4u
#define PSYNET_UI_PANEL_SAVE_SLOTS 5u
#define PSYNET_UI_PANEL_RULES 6u

/* Overlay action kinds (matches psynet_ui::OverlayActionKind). */
#define PSYNET_UI_ACTION_HOST_ROOM 0u
#define PSYNET_UI_ACTION_JOIN_ROOM 1u
#define PSYNET_UI_ACTION_JOIN_BY_CODE 2u
#define PSYNET_UI_ACTION_LEAVE_SESSION 3u
#define PSYNET_UI_ACTION_SELECT_MODE 4u
#define PSYNET_UI_ACTION_SELECT_WORLD 5u
#define PSYNET_UI_ACTION_PICK_CHARACTER 6u
#define PSYNET_UI_ACTION_SELECT_SAVE_SLOT 7u
#define PSYNET_UI_ACTION_CHANGE_RULE 8u
#define PSYNET_UI_ACTION_KICK_PLAYER 9u
#define PSYNET_UI_ACTION_BAN_PLAYER 10u
#define PSYNET_UI_ACTION_SEND_CHAT 11u
#define PSYNET_UI_ACTION_RUN_SLASH_COMMAND 12u
#define PSYNET_UI_ACTION_COPY_INVITE 13u
#define PSYNET_UI_ACTION_COPY_ROOM_CODE 14u
#define PSYNET_UI_ACTION_TOGGLE_READY 15u
#define PSYNET_UI_ACTION_CUSTOM_GAME_ACTION 16u

/* Action result states (matches psynet_ui::ActionResultState). */
#define PSYNET_UI_ACTION_STATE_IDLE 0u
#define PSYNET_UI_ACTION_STATE_PENDING 1u
#define PSYNET_UI_ACTION_STATE_SUCCEEDED 2u
#define PSYNET_UI_ACTION_STATE_FAILED 3u
#define PSYNET_UI_ACTION_STATE_DENIED 4u

/* Mode HUD accents (matches psynet_ui::ModeHudAccent). */
#define PSYNET_UI_ACCENT_LIME 0u
#define PSYNET_UI_ACCENT_RED 1u
#define PSYNET_UI_ACCENT_CYAN 2u
#define PSYNET_UI_ACCENT_GOLD 3u

/* Message kinds (matches psynet_ui::MessageKind). */
#define PSYNET_UI_MESSAGE_INFO 0u
#define PSYNET_UI_MESSAGE_SUCCESS 1u
#define PSYNET_UI_MESSAGE_ALERT 2u
#define PSYNET_UI_MESSAGE_CELEBRATE 3u
#define PSYNET_UI_MESSAGE_CHAT 4u
#define PSYNET_UI_MESSAGE_WHISPER 5u
#define PSYNET_UI_MESSAGE_JOIN_LEAVE 6u
#define PSYNET_UI_MESSAGE_EVENT 7u

/* Menu row tones (matches psynet_ui::MenuRowTone). */
#define PSYNET_UI_ROW_TONE_NONE 0u
#define PSYNET_UI_ROW_TONE_POSITIVE 1u
#define PSYNET_UI_ROW_TONE_NEGATIVE 2u
#define PSYNET_UI_ROW_TONE_ACTIVE 3u
#define PSYNET_UI_ROW_TONE_NEUTRAL 4u
#define PSYNET_UI_ROW_TONE_DANGER 5u

/* Radar blip kinds (matches psynet_ui::RadarBlipKind). */
#define PSYNET_UI_RADAR_BLIP_TEAMMATE 0u
#define PSYNET_UI_RADAR_BLIP_SEEKER 1u
#define PSYNET_UI_RADAR_BLIP_OBJECTIVE 2u
#define PSYNET_UI_RADAR_BLIP_PING 3u

/* Safe zone kinds (matches psynet_ui::SafeZoneKind). */
#define PSYNET_UI_SAFE_ZONE_BOTTOM_LEFT_HUD 0u
#define PSYNET_UI_SAFE_ZONE_BOTTOM_RIGHT_HUD 1u
#define PSYNET_UI_SAFE_ZONE_CUSTOM 2u

/* Draw command kinds (matches psynet_ui::DrawCommandKind). */
#define PSYNET_UI_DRAW_FILL_RECT 0u
#define PSYNET_UI_DRAW_OUTLINE_RECT 1u
#define PSYNET_UI_DRAW_FILL_CIRCLE 2u
#define PSYNET_UI_DRAW_OUTLINE_CIRCLE 3u
#define PSYNET_UI_DRAW_LINE 4u
#define PSYNET_UI_DRAW_TRIANGLE 5u
#define PSYNET_UI_DRAW_TEXT_RUN 6u
#define PSYNET_UI_DRAW_PUSH_CLIP 7u
#define PSYNET_UI_DRAW_POP_CLIP 8u

/* Color tokens (matches psynet_ui::ColorToken). */
#define PSYNET_UI_COLOR_SURFACE_PANEL 0u
#define PSYNET_UI_COLOR_SURFACE_CARD 1u
#define PSYNET_UI_COLOR_SURFACE_HEADER 2u
#define PSYNET_UI_COLOR_SURFACE_INPUT 3u
#define PSYNET_UI_COLOR_SURFACE_SCRIM 4u
#define PSYNET_UI_COLOR_SURFACE_ROW_ALT 5u
#define PSYNET_UI_COLOR_BORDER_DEFAULT 6u
#define PSYNET_UI_COLOR_BORDER_SUBTLE 7u
#define PSYNET_UI_COLOR_BORDER_FOCUS 8u
#define PSYNET_UI_COLOR_SELECTION_FILL 9u
#define PSYNET_UI_COLOR_SELECTION_INDICATOR 10u
#define PSYNET_UI_COLOR_TEXT_PRIMARY 11u
#define PSYNET_UI_COLOR_TEXT_SECONDARY 12u
#define PSYNET_UI_COLOR_TEXT_DISABLED 13u
#define PSYNET_UI_COLOR_TEXT_ON_ACCENT 14u
#define PSYNET_UI_COLOR_ACCENT_LIME 15u
#define PSYNET_UI_COLOR_ACCENT_RED 16u
#define PSYNET_UI_COLOR_ACCENT_CYAN 17u
#define PSYNET_UI_COLOR_ACCENT_GOLD 18u
#define PSYNET_UI_COLOR_ACCENT_HEADER_TINT 19u
#define PSYNET_UI_COLOR_STATUS_GOOD 20u
#define PSYNET_UI_COLOR_STATUS_WARNING 21u
#define PSYNET_UI_COLOR_STATUS_BAD 22u
#define PSYNET_UI_COLOR_STATUS_NEUTRAL 23u
#define PSYNET_UI_COLOR_MESSAGE_INFO 24u
#define PSYNET_UI_COLOR_MESSAGE_SUCCESS 25u
#define PSYNET_UI_COLOR_MESSAGE_ALERT 26u
#define PSYNET_UI_COLOR_MESSAGE_CELEBRATE 27u
#define PSYNET_UI_COLOR_MESSAGE_WHISPER 28u
#define PSYNET_UI_COLOR_TOKEN_COUNT 29u

/*
 * Fixed-layout UTF-8 slice value primitive.
 * This is the only public struct without struct_size/struct_version.
 * When length == 0, data may be NULL. When length > 0, data must be non-NULL.
 * Input slices do not require a trailing NUL byte. Output slices returned by
 * the library are always NUL-terminated at data[length].
 */
typedef struct psynet_ui_str_view {
    const char* data;
    size_t length;
} psynet_ui_str_view;

/* Opaque overlay context handle. */
typedef struct psynet_ui_context psynet_ui_context;

/* Forward declarations for callback signatures. */
struct psynet_ui_action;
struct psynet_ui_action_reply;

/* Memory allocator callbacks. Both must be provided together or both NULL. */
typedef void* (PSYNET_UI_CALL *psynet_ui_alloc_fn)(size_t size, void* user_data);
typedef void (PSYNET_UI_CALL *psynet_ui_free_fn)(void* ptr, void* user_data);

/* Log callback receiving UTF-8 text of length message_len. */
typedef void (PSYNET_UI_CALL *psynet_ui_log_fn)(
    uint32_t level,
    const char* message,
    size_t message_len,
    void* user_data);

/* Host action callback. Must not block; return PENDING for async operations. */
typedef void (PSYNET_UI_CALL *psynet_ui_action_fn)(
    const struct psynet_ui_action* action,
    struct psynet_ui_action_reply* out_reply,
    void* user_data);

/* Optional host service callbacks. Return 1 on success, 0 on failure. */
typedef uint8_t (PSYNET_UI_CALL *psynet_ui_copy_text_fn)(
    const char* text,
    size_t text_len,
    void* user_data);

typedef uint8_t (PSYNET_UI_CALL *psynet_ui_read_text_fn)(
    char* out_buf,
    size_t out_cap,
    size_t* out_len,
    void* user_data);

typedef uint8_t (PSYNET_UI_CALL *psynet_ui_load_setting_fn)(
    const char* key,
    size_t key_len,
    char* out_buf,
    size_t out_cap,
    size_t* out_len,
    void* user_data);

typedef uint8_t (PSYNET_UI_CALL *psynet_ui_save_setting_fn)(
    const char* key,
    size_t key_len,
    const char* value,
    size_t value_len,
    void* user_data);

typedef uint8_t (PSYNET_UI_CALL *psynet_ui_open_link_fn)(
    const char* url,
    size_t url_len,
    void* user_data);

/* Context creation options. */
typedef struct psynet_ui_create_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_alloc_fn alloc_fn;
    psynet_ui_free_fn free_fn;
    void* alloc_user_data;
    psynet_ui_log_fn log_fn;
    void* log_user_data;
    uint32_t min_log_level;
    uint32_t flags;
    psynet_ui_action_fn action_fn;
    void* action_user_data;
} psynet_ui_create_desc;

/* Optional host service callbacks passed to the overlay. */
typedef struct psynet_ui_services_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_copy_text_fn copy_text_fn;
    psynet_ui_read_text_fn read_text_fn;
    psynet_ui_load_setting_fn load_setting_fn;
    psynet_ui_save_setting_fn save_setting_fn;
    psynet_ui_open_link_fn open_link_fn;
    void* user_data;
} psynet_ui_services_desc;

typedef struct psynet_ui_player_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view name;
    psynet_ui_str_view role;
    psynet_ui_str_view location;
    int32_t team;
    int32_t score;
    int32_t ping_ms;
    uint8_t is_host;
    uint8_t is_local;
    uint8_t alive;
    uint8_t ready;
} psynet_ui_player_entry;

typedef struct psynet_ui_session_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    uint32_t connection;
    uint8_t is_host;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
    psynet_ui_str_view room_code;
    psynet_ui_str_view failure_reason;
    int32_t relay_ping_ms;
    int32_t max_players;
    const psynet_ui_player_entry* players;
    size_t player_count;
} psynet_ui_session_desc;

typedef struct psynet_ui_menu_row {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view label;
    psynet_ui_str_view description;
    psynet_ui_str_view value_text;
    psynet_ui_str_view group;
    psynet_ui_str_view shortcut;
    uint32_t tone;
    uint8_t host_only;
    uint8_t risky;
    uint8_t needs_confirm;
    uint8_t disabled;
    uint8_t hide_if_service_missing;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
    psynet_ui_str_view disabled_reason;
    psynet_ui_str_view action_id;
    psynet_ui_str_view action_arg;
    psynet_ui_str_view required_service;
} psynet_ui_menu_row;

typedef struct psynet_ui_menu_tab {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view label;
    uint8_t host_only;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
    const psynet_ui_menu_row* rows;
    size_t row_count;
} psynet_ui_menu_tab;

typedef struct psynet_ui_mode_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view name;
    psynet_ui_str_view description;
    int32_t min_players;
    int32_t max_players;
    uint32_t accent;
} psynet_ui_mode_entry;

typedef struct psynet_ui_world_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view name;
    psynet_ui_str_view group;
    uint8_t available;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
} psynet_ui_world_entry;

typedef struct psynet_ui_character_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view name;
    psynet_ui_str_view group;
    uint8_t active;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
} psynet_ui_character_entry;

typedef struct psynet_ui_save_slot_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view label;
    psynet_ui_str_view summary;
    uint8_t empty;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
} psynet_ui_save_slot_entry;

typedef struct psynet_ui_rule_entry {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view label;
    psynet_ui_str_view value_text;
    psynet_ui_str_view description;
    uint32_t tone;
    uint8_t host_only;
    uint8_t risky;
    uint8_t reserved0;
    uint8_t reserved1;
} psynet_ui_rule_entry;

typedef struct psynet_ui_catalog_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    const psynet_ui_mode_entry* modes;
    size_t mode_count;
    const psynet_ui_world_entry* worlds;
    size_t world_count;
    const psynet_ui_character_entry* characters;
    size_t character_count;
    const psynet_ui_save_slot_entry* save_slots;
    size_t save_slot_count;
    const psynet_ui_rule_entry* rules;
    size_t rule_count;
} psynet_ui_catalog_desc;

typedef struct psynet_ui_toast {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view text;
    uint32_t kind;
    float age_sec;
    float duration_sec;
    psynet_ui_str_view sender;
} psynet_ui_toast;

typedef struct psynet_ui_radar_blip {
    uint32_t struct_size;
    uint32_t struct_version;
    float rel_x;
    float rel_y;
    float dist_meters;
    uint32_t kind;
    uint8_t is_ping;
    uint8_t is_seeker;
    uint8_t is_player;
    uint8_t reserved0;
    psynet_ui_str_view label;
} psynet_ui_radar_blip;

typedef struct psynet_ui_safe_zone {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view name;
    uint32_t kind;
    float x_frac;
    float y_frac;
    float w_frac;
    float h_frac;
} psynet_ui_safe_zone;

typedef struct psynet_ui_mode_panel_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    uint8_t visible;
    uint8_t center_alert_persist_in_photo_mode;
    uint8_t show_radar;
    uint8_t photo_mode;
    uint32_t accent;
    psynet_ui_str_view title;
    psynet_ui_str_view subtitle;
    psynet_ui_str_view role_banner;
    psynet_ui_str_view center_alert;
    float progress_fraction;
    psynet_ui_str_view progress_label;
    int32_t local_rank_index;
    const psynet_ui_str_view* scoreboard_lines;
    size_t scoreboard_line_count;
    psynet_ui_str_view hotkey_strip;
    int32_t crosshair;
    float crosshair_fill;
    float radar_heading_x;
    float radar_heading_y;
    psynet_ui_str_view radar_footer;
    const psynet_ui_radar_blip* radar_blips;
    size_t radar_blip_count;
} psynet_ui_mode_panel_desc;

typedef struct psynet_ui_chat_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    uint8_t open;
    uint8_t mask_input;
    uint8_t is_command_mode;
    uint8_t reserved0;
    psynet_ui_str_view prompt_title;
    psynet_ui_str_view input_text;
    psynet_ui_str_view ghost_suffix;
    psynet_ui_str_view hint_line;
    const psynet_ui_str_view* autocomplete_matches;
    size_t autocomplete_match_count;
    int32_t autocomplete_index;
    const psynet_ui_str_view* recent_lines;
    size_t recent_line_count;
    const uint32_t* recent_kinds;
    size_t recent_kind_count;
    const psynet_ui_str_view* recent_senders;
    size_t recent_sender_count;
} psynet_ui_chat_desc;

typedef struct psynet_ui_hud_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    int32_t fps;
    psynet_ui_str_view status_text;
    psynet_ui_str_view roster_title;
    const psynet_ui_mode_panel_desc* mode_panel;
    const psynet_ui_toast* toasts;
    size_t toast_count;
    const psynet_ui_chat_desc* chat;
    const psynet_ui_safe_zone* safe_zones;
    size_t safe_zone_count;
} psynet_ui_hud_desc;

typedef struct psynet_ui_action {
    uint32_t struct_size;
    uint32_t struct_version;
    uint64_t request_id;
    uint32_t kind;
    psynet_ui_str_view action_id;
    psynet_ui_str_view arg;
    psynet_ui_str_view target_id;
    psynet_ui_str_view value;
    uint8_t confirmed;
    uint8_t reserved0;
    uint8_t reserved1;
    uint8_t reserved2;
} psynet_ui_action;

/*
 * Filled synchronously by psynet_ui_action_fn.
 * message_buf/message_cap are provided by the library; copy up to
 * message_cap bytes (without forcing a NUL terminator) and set message_len.
 */
typedef struct psynet_ui_action_reply {
    uint32_t struct_size;
    uint32_t struct_version;
    uint64_t request_id;
    uint32_t state;
    char* message_buf;
    size_t message_cap;
    size_t message_len;
} psynet_ui_action_reply;

typedef struct psynet_ui_action_status {
    uint32_t struct_size;
    uint32_t struct_version;
    uint64_t request_id;
    uint32_t state;
    psynet_ui_str_view action_id;
    psynet_ui_str_view message;
} psynet_ui_action_status;

typedef struct psynet_ui_frame_desc {
    uint32_t struct_size;
    uint32_t struct_version;
    int32_t screen_w;
    int32_t screen_h;
    int32_t ui_scale_percent;
    float time_sec;
    float modal_open_sec;
} psynet_ui_frame_desc;

typedef struct psynet_ui_input_capture {
    uint32_t struct_size;
    uint32_t struct_version;
    uint8_t keyboard;
    uint8_t mouse;
    uint8_t controller;
    uint8_t text_input;
} psynet_ui_input_capture;

/* Resolved draw command ready for a backend renderer. */
typedef struct psynet_ui_draw_cmd {
    uint32_t struct_size;
    uint32_t struct_version;
    uint32_t kind;
    uint32_t color_token;
    uint8_t color_r;
    uint8_t color_g;
    uint8_t color_b;
    uint8_t color_a;
    float rect_x;
    float rect_y;
    float rect_w;
    float rect_h;
    float x0;
    float y0;
    float x1;
    float y1;
    float x2;
    float y2;
    float radius;
    float thickness;
    int32_t segments;
    float font_size;
    uint8_t bold;
    uint8_t shadow;
    uint8_t reserved0;
    uint8_t reserved1;
    psynet_ui_str_view text;
    psynet_ui_str_view role;
} psynet_ui_draw_cmd;

/*
 * Borrowed draw list populated by psynet_ui_build_frame().
 * Walk commands using command_stride bytes per element for forward ABI safety.
 */
typedef struct psynet_ui_draw_list_view {
    uint32_t struct_size;
    uint32_t struct_version;
    const psynet_ui_draw_cmd* commands;
    size_t command_count;
    size_t command_stride;
    int32_t screen_w;
    int32_t screen_h;
    float ui_scale;
    float layout_w;
    float layout_h;
    uint8_t capture_keyboard;
    uint8_t capture_mouse;
    uint8_t capture_controller;
    uint8_t capture_text_input;
} psynet_ui_draw_list_view;

/* Stateless queries (thread-safe). */
PSYNET_UI_API uint32_t PSYNET_UI_CALL psynet_ui_abi_version(void);
PSYNET_UI_API const char* PSYNET_UI_CALL psynet_ui_result_string(psynet_ui_result code);

/* Lifecycle. */
PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_create(
    uint32_t header_abi_version,
    const psynet_ui_create_desc* desc,
    psynet_ui_context** out_ctx);

PSYNET_UI_API void PSYNET_UI_CALL psynet_ui_destroy(psynet_ui_context* ctx);

/* Returns the last error text for ctx (borrowed, NUL-terminated). */
PSYNET_UI_API const char* PSYNET_UI_CALL psynet_ui_last_error(
    const psynet_ui_context* ctx,
    size_t* out_length);

/* Theme configuration (default -> game_json -> player_json). */
PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_theme_json(
    psynet_ui_context* ctx,
    const char* game_json,
    size_t game_json_len,
    const char* player_json,
    size_t player_json_len);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_reset_theme(psynet_ui_context* ctx);

/* Host snapshot setters. All supplied data is copied into ctx. */
PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_services(
    psynet_ui_context* ctx,
    const psynet_ui_services_desc* services);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_session(
    psynet_ui_context* ctx,
    const psynet_ui_session_desc* session);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_tabs(
    psynet_ui_context* ctx,
    const psynet_ui_menu_tab* tabs,
    size_t tab_count);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_catalog(
    psynet_ui_context* ctx,
    const psynet_ui_catalog_desc* catalog);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_hud(
    psynet_ui_context* ctx,
    const psynet_ui_hud_desc* hud);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_push_action_updates(
    psynet_ui_context* ctx,
    const psynet_ui_action_status* updates,
    size_t update_count);

/* Navigation and actions. */
PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_panel(
    psynet_ui_context* ctx,
    uint32_t panel_kind);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_panel(
    const psynet_ui_context* ctx,
    uint32_t* out_panel_kind);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_roster_open(
    psynet_ui_context* ctx,
    uint8_t open);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_select_tab(
    psynet_ui_context* ctx,
    int32_t tab_index);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_move_selection(
    psynet_ui_context* ctx,
    int32_t delta);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_activate_selected(
    psynet_ui_context* ctx,
    uint32_t action_kind,
    const char* target_id,
    size_t target_id_len,
    const char* value,
    size_t value_len,
    psynet_ui_action_status* out_status);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_dispatch_action(
    psynet_ui_context* ctx,
    const psynet_ui_action* action,
    psynet_ui_action_status* out_status);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_latest_status(
    const psynet_ui_context* ctx,
    psynet_ui_action_status* out_status);

/* Rendering and input capture. */
PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_build_frame(
    psynet_ui_context* ctx,
    const psynet_ui_frame_desc* frame_desc,
    psynet_ui_draw_list_view* out_draw_list);

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_input_capture(
    const psynet_ui_context* ctx,
    psynet_ui_input_capture* out_capture);

#ifdef __cplusplus
}
#endif

#endif /* PSYNET_UI_C_API_H */
