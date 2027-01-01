#include "psynet_ui/c_api.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

static void fail_check(const char* expr, int line) {
    fprintf(stderr, "FAIL test_c_api.c:%d: %s\n", line, expr);
    g_failures += 1;
}

#define CHECK(expr) do { if (!(expr)) { fail_check(#expr, __LINE__); return; } } while (0)
#define CHECK_KEEP(expr) do { if (!(expr)) { fail_check(#expr, __LINE__); } } while (0)

static psynet_ui_str_view sv(const char* s) {
    psynet_ui_str_view view;
    view.data = s;
    view.length = (s != NULL) ? strlen(s) : 0u;
    return view;
}

typedef struct test_alloc_state {
    size_t alloc_count;
    size_t free_count;
    size_t live_allocs;
} test_alloc_state;

static void* PSYNET_UI_CALL test_alloc(size_t size, void* user_data) {
    test_alloc_state* st = (test_alloc_state*)user_data;
    void* ptr = malloc(size == 0u ? 1u : size);
    if (ptr != NULL && st != NULL) {
        st->alloc_count += 1u;
        st->live_allocs += 1u;
    }
    return ptr;
}

static void PSYNET_UI_CALL test_free(void* ptr, void* user_data) {
    test_alloc_state* st = (test_alloc_state*)user_data;
    if (ptr != NULL) {
        if (st != NULL) {
            st->free_count += 1u;
            if (st->live_allocs > 0u) {
                st->live_allocs -= 1u;
            }
        }
        free(ptr);
    }
}

typedef struct test_log_state {
    size_t count;
    uint32_t last_level;
    char last_msg[256];
    size_t last_len;
} test_log_state;

static void PSYNET_UI_CALL test_log(uint32_t level, const char* msg, size_t msg_len, void* user_data) {
    test_log_state* st = (test_log_state*)user_data;
    size_t n;
    if (st == NULL) return;
    st->count += 1u;
    st->last_level = level;
    n = msg_len;
    if (n > sizeof(st->last_msg) - 1u) {
        n = sizeof(st->last_msg) - 1u;
    }
    if (msg != NULL && n > 0u) {
        memcpy(st->last_msg, msg, n);
    }
    st->last_msg[n] = '\0';
    st->last_len = n;
}

typedef struct test_action_state {
    size_t call_count;
    uint64_t last_request_id;
    uint32_t last_kind;
    uint8_t last_confirmed;
    char last_action_id[128];
    char last_target_id[128];
    uint32_t reply_state;
    const char* reply_text;
} test_action_state;

static void copy_slice(char* dst, size_t cap, psynet_ui_str_view src) {
    size_t n = src.length;
    if (cap == 0u) return;
    if (n > cap - 1u) n = cap - 1u;
    if (src.data != NULL && n > 0u) {
        memcpy(dst, src.data, n);
    }
    dst[n] = '\0';
}

static void PSYNET_UI_CALL test_action_cb(
    const psynet_ui_action* action,
    psynet_ui_action_reply* out_reply,
    void* user_data) {
    test_action_state* st = (test_action_state*)user_data;
    size_t n;
    if (st == NULL || action == NULL || out_reply == NULL) return;
    st->call_count += 1u;
    st->last_request_id = action->request_id;
    st->last_kind = action->kind;
    st->last_confirmed = action->confirmed;
    copy_slice(st->last_action_id, sizeof(st->last_action_id), action->action_id);
    copy_slice(st->last_target_id, sizeof(st->last_target_id), action->target_id);
    out_reply->request_id = action->request_id;
    out_reply->state = st->reply_state;
    if (st->reply_text != NULL && out_reply->message_buf != NULL && out_reply->message_cap > 0u) {
        n = strlen(st->reply_text);
        if (n > out_reply->message_cap) n = out_reply->message_cap;
        memcpy(out_reply->message_buf, st->reply_text, n);
        out_reply->message_len = n;
    }
}

static uint8_t PSYNET_UI_CALL test_copy_text(const char* text, size_t text_len, void* user_data) {
    size_t* count = (size_t*)user_data;
    (void)text;
    (void)text_len;
    if (count != NULL) *count += 1u;
    return 1u;
}

static const psynet_ui_draw_cmd* cmd_at(const psynet_ui_draw_list_view* view, size_t index) {
    const unsigned char* base = (const unsigned char*)view->commands;
    return (const psynet_ui_draw_cmd*)(base + (index * view->command_stride));
}

static void init_sample_data(
    psynet_ui_context* ctx,
    uint8_t is_host) {
    psynet_ui_player_entry players[2];
    psynet_ui_session_desc session;
    psynet_ui_menu_row rows[3];
    psynet_ui_menu_tab tab;
    psynet_ui_mode_entry mode;
    psynet_ui_world_entry world;
    psynet_ui_character_entry ch;
    psynet_ui_save_slot_entry slot;
    psynet_ui_rule_entry rule;
    psynet_ui_catalog_desc catalog;
    psynet_ui_toast toast;
    psynet_ui_radar_blip blip;
    psynet_ui_safe_zone zone;
    psynet_ui_mode_panel_desc mp;
    psynet_ui_str_view score_line;
    psynet_ui_str_view chat_line;
    uint32_t chat_kind;
    psynet_ui_str_view chat_sender;
    psynet_ui_chat_desc chat;
    psynet_ui_hud_desc hud;

    memset(players, 0, sizeof(players));
    players[0].struct_size = (uint32_t)sizeof(players[0]);
    players[0].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    players[0].id = sv("p1");
    players[0].name = sv("Alex");
    players[0].role = sv("Scout");
    players[0].location = sv("Harbor");
    players[0].team = 1;
    players[0].score = 120;
    players[0].ping_ms = 24;
    players[0].is_host = 1u;
    players[0].is_local = 1u;
    players[0].alive = 1u;
    players[0].ready = 1u;

    players[1].struct_size = (uint32_t)sizeof(players[1]);
    players[1].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    players[1].id = sv("p2");
    players[1].name = sv("Sam");
    players[1].role = sv("Runner");
    players[1].location = sv("Tower");
    players[1].team = 1;
    players[1].score = 90;
    players[1].ping_ms = 42;
    players[1].alive = 1u;

    memset(&session, 0, sizeof(session));
    session.struct_size = (uint32_t)sizeof(session);
    session.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    session.connection = PSYNET_UI_CONNECTION_CONNECTED;
    session.is_host = is_host;
    session.room_code = sv("SKY-42");
    session.relay_ping_ms = 28;
    session.max_players = 4;
    session.players = players;
    session.player_count = 2u;
    CHECK(psynet_ui_set_session(ctx, &session) == PSYNET_UI_OK);

    memset(rows, 0, sizeof(rows));
    rows[0].struct_size = (uint32_t)sizeof(rows[0]);
    rows[0].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    rows[0].id = sv("copy_code");
    rows[0].label = sv("Copy Room Code");
    rows[0].action_id = sv("room.copy_code");
    rows[0].required_service = sv("clipboard");

    rows[1].struct_size = (uint32_t)sizeof(rows[1]);
    rows[1].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    rows[1].id = sv("leave");
    rows[1].label = sv("Leave Room");
    rows[1].tone = PSYNET_UI_ROW_TONE_DANGER;
    rows[1].needs_confirm = 1u;
    rows[1].action_id = sv("session.leave");

    rows[2].struct_size = (uint32_t)sizeof(rows[2]);
    rows[2].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    rows[2].id = sv("host_only_row");
    rows[2].label = sv("Start Match");
    rows[2].host_only = 1u;
    rows[2].action_id = sv("match.start");

    memset(&tab, 0, sizeof(tab));
    tab.struct_size = (uint32_t)sizeof(tab);
    tab.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    tab.id = sv("play");
    tab.label = sv("PLAY");
    tab.rows = rows;
    tab.row_count = 3u;
    CHECK(psynet_ui_set_tabs(ctx, &tab, 1u) == PSYNET_UI_OK);

    memset(&mode, 0, sizeof(mode));
    mode.struct_size = (uint32_t)sizeof(mode);
    mode.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    mode.id = sv("coop");
    mode.name = sv("Co-op");
    mode.description = sv("Work together");
    mode.min_players = 1;
    mode.max_players = 4;
    mode.accent = PSYNET_UI_ACCENT_LIME;

    memset(&world, 0, sizeof(world));
    world.struct_size = (uint32_t)sizeof(world);
    world.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    world.id = sv("harbor");
    world.name = sv("Harbor District");
    world.group = sv("Act 1");
    world.available = 1u;

    memset(&ch, 0, sizeof(ch));
    ch.struct_size = (uint32_t)sizeof(ch);
    ch.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    ch.id = sv("scout");
    ch.name = sv("Scout");
    ch.group = sv("Core");
    ch.active = 1u;

    memset(&slot, 0, sizeof(slot));
    slot.struct_size = (uint32_t)sizeof(slot);
    slot.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    slot.id = sv("slot1");
    slot.label = sv("Slot 1");
    slot.summary = sv("Harbor Checkpoint");

    memset(&rule, 0, sizeof(rule));
    rule.struct_size = (uint32_t)sizeof(rule);
    rule.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    rule.id = sv("ff");
    rule.label = sv("Friendly Fire");
    rule.value_text = sv("OFF");
    rule.description = sv("Disable team damage");
    rule.tone = PSYNET_UI_ROW_TONE_NEUTRAL;
    rule.host_only = 1u;
    rule.risky = 1u;

    memset(&catalog, 0, sizeof(catalog));
    catalog.struct_size = (uint32_t)sizeof(catalog);
    catalog.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    catalog.modes = &mode;
    catalog.mode_count = 1u;
    catalog.worlds = &world;
    catalog.world_count = 1u;
    catalog.characters = &ch;
    catalog.character_count = 1u;
    catalog.save_slots = &slot;
    catalog.save_slot_count = 1u;
    catalog.rules = &rule;
    catalog.rule_count = 1u;
    CHECK(psynet_ui_set_catalog(ctx, &catalog) == PSYNET_UI_OK);

    memset(&toast, 0, sizeof(toast));
    toast.struct_size = (uint32_t)sizeof(toast);
    toast.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    toast.text = sv("Connected to lobby");
    toast.kind = PSYNET_UI_MESSAGE_SUCCESS;
    toast.age_sec = 0.5f;
    toast.duration_sec = 8.0f;

    memset(&blip, 0, sizeof(blip));
    blip.struct_size = (uint32_t)sizeof(blip);
    blip.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    blip.rel_x = 0.3f;
    blip.rel_y = 0.4f;
    blip.dist_meters = 18.0f;
    blip.kind = PSYNET_UI_RADAR_BLIP_TEAMMATE;
    blip.is_player = 1u;
    blip.label = sv("Sam");

    score_line = sv("1. Alex 120");
    memset(&mp, 0, sizeof(mp));
    mp.struct_size = (uint32_t)sizeof(mp);
    mp.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    mp.visible = 1u;
    mp.show_radar = 1u;
    mp.accent = PSYNET_UI_ACCENT_CYAN;
    mp.title = sv("Skyline Run");
    mp.subtitle = sv("Round 1");
    mp.progress_fraction = 0.5f;
    mp.progress_label = sv("50%");
    mp.local_rank_index = 0;
    mp.scoreboard_lines = &score_line;
    mp.scoreboard_line_count = 1u;
    mp.hotkey_strip = sv("[F2] Menu  [T] Chat");
    mp.radar_heading_y = 1.0f;
    mp.radar_blips = &blip;
    mp.radar_blip_count = 1u;

    chat_line = sv("Hello team");
    chat_kind = PSYNET_UI_MESSAGE_CHAT;
    chat_sender = sv("Sam");
    memset(&chat, 0, sizeof(chat));
    chat.struct_size = (uint32_t)sizeof(chat);
    chat.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    chat.open = 1u;
    chat.prompt_title = sv("CHAT");
    chat.input_text = sv("/help");
    chat.is_command_mode = 1u;
    chat.recent_lines = &chat_line;
    chat.recent_line_count = 1u;
    chat.recent_kinds = &chat_kind;
    chat.recent_kind_count = 1u;
    chat.recent_senders = &chat_sender;
    chat.recent_sender_count = 1u;

    memset(&zone, 0, sizeof(zone));
    zone.struct_size = (uint32_t)sizeof(zone);
    zone.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    zone.name = sv("bottom_left");
    zone.kind = PSYNET_UI_SAFE_ZONE_BOTTOM_LEFT_HUD;
    zone.x_frac = 0.0f;
    zone.y_frac = 0.75f;
    zone.w_frac = 0.4f;
    zone.h_frac = 0.25f;

    memset(&hud, 0, sizeof(hud));
    hud.struct_size = (uint32_t)sizeof(hud);
    hud.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    hud.fps = 60;
    hud.roster_title = sv("SQUAD");
    hud.mode_panel = &mp;
    hud.toasts = &toast;
    hud.toast_count = 1u;
    hud.chat = &chat;
    hud.safe_zones = &zone;
    hud.safe_zone_count = 1u;
    CHECK(psynet_ui_set_hud(ctx, &hud) == PSYNET_UI_OK);
}

static void test_struct_layout_invariants(void) {
#if defined(PSYNET_UI_TEST_EXPECT_BITS)
    CHECK(sizeof(void*) * 8u == (size_t)PSYNET_UI_TEST_EXPECT_BITS);
#else
    CHECK(sizeof(void*) == 4u || sizeof(void*) == 8u);
#endif
    CHECK(offsetof(psynet_ui_create_desc, struct_size) == 0u);
    CHECK(offsetof(psynet_ui_create_desc, struct_version) == 4u);
    CHECK(offsetof(psynet_ui_frame_desc, struct_size) == 0u);
    CHECK(offsetof(psynet_ui_frame_desc, struct_version) == 4u);
    CHECK(offsetof(psynet_ui_draw_list_view, struct_size) == 0u);
    CHECK(offsetof(psynet_ui_draw_list_view, struct_version) == 4u);
    CHECK(offsetof(psynet_ui_draw_cmd, struct_size) == 0u);
    CHECK(offsetof(psynet_ui_draw_cmd, struct_version) == 4u);
    CHECK(psynet_ui_abi_version() == PSYNET_UI_C_ABI_VERSION);
    CHECK(PSYNET_UI_C_ABI_MAJOR == 0u);
    CHECK(psynet_ui_result_string(PSYNET_UI_OK) != NULL);
    CHECK(strlen(psynet_ui_result_string(PSYNET_UI_ERR_VERSION_MISMATCH)) > 0u);
}

static void test_all_panels_callbacks_and_alloc(void) {
    test_alloc_state alloc_st;
    test_log_state log_st;
    test_action_state act_st;
    psynet_ui_create_desc desc;
    psynet_ui_context* ctx = NULL;
    psynet_ui_services_desc svc;
    size_t copy_calls = 0u;
    psynet_ui_frame_desc fd;
    psynet_ui_draw_list_view view;
    psynet_ui_input_capture cap;
    psynet_ui_action_status st;
    psynet_ui_action_status update;
    uint32_t panels[7];
    uint32_t out_panel = 99u;
    size_t i;
    size_t j;

    memset(&alloc_st, 0, sizeof(alloc_st));
    memset(&log_st, 0, sizeof(log_st));
    memset(&act_st, 0, sizeof(act_st));
    act_st.reply_state = PSYNET_UI_ACTION_STATE_PENDING;
    act_st.reply_text = "Working";

    memset(&desc, 0, sizeof(desc));
    desc.struct_size = (uint32_t)sizeof(desc);
    desc.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    desc.alloc_fn = test_alloc;
    desc.free_fn = test_free;
    desc.alloc_user_data = &alloc_st;
    desc.log_fn = test_log;
    desc.log_user_data = &log_st;
    desc.min_log_level = PSYNET_UI_LOG_DEBUG;
    desc.action_fn = test_action_cb;
    desc.action_user_data = &act_st;

    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, &desc, &ctx) == PSYNET_UI_OK);
    CHECK(ctx != NULL);
    CHECK(alloc_st.alloc_count > 0u);
    CHECK(log_st.count > 0u);

    init_sample_data(ctx, 1u);
    CHECK(psynet_ui_set_roster_open(ctx, 1u) == PSYNET_UI_OK);

    /* Without clipboard service, row 0 ("copy_code") should be denied. */
    CHECK(psynet_ui_set_panel(ctx, PSYNET_UI_PANEL_QUICK_MENU) == PSYNET_UI_OK);
    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_activate_selected(ctx, PSYNET_UI_ACTION_COPY_ROOM_CODE, NULL, 0u, NULL, 0u, &st) == PSYNET_UI_OK);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_DENIED);

    /* Register services and verify row 0 becomes available. */
    memset(&svc, 0, sizeof(svc));
    svc.struct_size = (uint32_t)sizeof(svc);
    svc.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    svc.copy_text_fn = test_copy_text;
    svc.user_data = &copy_calls;
    CHECK(psynet_ui_set_services(ctx, &svc) == PSYNET_UI_OK);

    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_activate_selected(ctx, PSYNET_UI_ACTION_COPY_ROOM_CODE, NULL, 0u, NULL, 0u, &st) == PSYNET_UI_OK);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_PENDING);
    CHECK(act_st.call_count == 1u);
    CHECK(strcmp(act_st.last_action_id, "room.copy_code") == 0);
    CHECK(st.message.data != NULL && st.message.data[st.message.length] == '\0');
    CHECK(strcmp(st.message.data, "Working") == 0);

    /* Push async completion update. */
    memset(&update, 0, sizeof(update));
    update.struct_size = (uint32_t)sizeof(update);
    update.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    update.request_id = act_st.last_request_id;
    update.state = PSYNET_UI_ACTION_STATE_SUCCEEDED;
    update.action_id = sv("room.copy_code");
    update.message = sv("Copied");
    CHECK(psynet_ui_push_action_updates(ctx, &update, 1u) == PSYNET_UI_OK);

    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_get_latest_status(ctx, &st) == PSYNET_UI_OK);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_SUCCEEDED);
    CHECK(st.message.length == 6u);

    /* Two-step confirm on row 1 ("leave"). */
    CHECK(psynet_ui_move_selection(ctx, 1) == PSYNET_UI_OK);
    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_activate_selected(ctx, PSYNET_UI_ACTION_LEAVE_SESSION, NULL, 0u, NULL, 0u, &st) == PSYNET_UI_OK);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_IDLE);
    CHECK(act_st.call_count == 1u);

    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_activate_selected(ctx, PSYNET_UI_ACTION_LEAVE_SESSION, NULL, 0u, NULL, 0u, &st) == PSYNET_UI_OK);
    CHECK(act_st.call_count == 2u);
    CHECK(act_st.last_confirmed == 1u);

    panels[0] = PSYNET_UI_PANEL_NONE;
    panels[1] = PSYNET_UI_PANEL_QUICK_MENU;
    panels[2] = PSYNET_UI_PANEL_MODES;
    panels[3] = PSYNET_UI_PANEL_WORLDS;
    panels[4] = PSYNET_UI_PANEL_CHARACTERS;
    panels[5] = PSYNET_UI_PANEL_SAVE_SLOTS;
    panels[6] = PSYNET_UI_PANEL_RULES;

    memset(&fd, 0, sizeof(fd));
    fd.struct_size = (uint32_t)sizeof(fd);
    fd.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    fd.screen_w = 1280;
    fd.screen_h = 720;
    fd.ui_scale_percent = 100;
    fd.time_sec = 1.5f;
    fd.modal_open_sec = 1.0f;

    for (i = 0u; i < 7u; ++i) {
        CHECK(psynet_ui_set_panel(ctx, panels[i]) == PSYNET_UI_OK);
        CHECK(psynet_ui_get_panel(ctx, &out_panel) == PSYNET_UI_OK);
        CHECK(out_panel == panels[i]);
        memset(&view, 0, sizeof(view));
        view.struct_size = (uint32_t)sizeof(view);
        view.struct_version = PSYNET_UI_STRUCT_VERSION_1;
        CHECK(psynet_ui_build_frame(ctx, &fd, &view) == PSYNET_UI_OK);
        CHECK(view.command_count > 0u);
        CHECK(view.command_stride >= sizeof(psynet_ui_draw_cmd));
        CHECK(view.commands != NULL);
        CHECK(view.capture_text_input == 1u);
        for (j = 0u; j < view.command_count; ++j) {
            const psynet_ui_draw_cmd* c = cmd_at(&view, j);
            CHECK(c->color_token < PSYNET_UI_COLOR_TOKEN_COUNT);
            CHECK(c->text.data != NULL && c->text.data[c->text.length] == '\0');
            CHECK(c->role.data != NULL && c->role.data[c->role.length] == '\0');
        }
    }

    /* Check input capture getter. */
    memset(&cap, 0, sizeof(cap));
    cap.struct_size = (uint32_t)sizeof(cap);
    cap.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_get_input_capture(ctx, &cap) == PSYNET_UI_OK);
    CHECK(cap.keyboard == 1u && cap.mouse == 1u && cap.text_input == 1u);

    /* Non-host rules panel remains readable while edits are denied. */
    init_sample_data(ctx, 0u);
    CHECK(psynet_ui_set_panel(ctx, PSYNET_UI_PANEL_RULES) == PSYNET_UI_OK);
    memset(&st, 0, sizeof(st));
    st.struct_size = (uint32_t)sizeof(st);
    st.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_activate_selected(ctx, PSYNET_UI_ACTION_CHANGE_RULE, NULL, 0u, NULL, 0u, &st) == PSYNET_UI_OK);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_DENIED);

    psynet_ui_destroy(ctx);
    CHECK(alloc_st.live_allocs == 0u);
    CHECK(alloc_st.alloc_count == alloc_st.free_count);
}

static void test_two_independent_contexts(void) {
    psynet_ui_context* a = NULL;
    psynet_ui_context* b = NULL;
    uint32_t panel_a = 99u;
    uint32_t panel_b = 99u;
    const char* theme_json = "{\"schemaVersion\":1,\"name\":\"Alt\"}";
    psynet_ui_frame_desc fd;
    psynet_ui_draw_list_view view_a;
    psynet_ui_draw_list_view view_b;

    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, NULL, &a) == PSYNET_UI_OK);
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, NULL, &b) == PSYNET_UI_OK);
    CHECK(a != b);

    init_sample_data(a, 1u);
    init_sample_data(b, 0u);
    CHECK(psynet_ui_set_theme_json(a, theme_json, strlen(theme_json), NULL, 0u) == PSYNET_UI_OK);
    CHECK(psynet_ui_set_panel(a, PSYNET_UI_PANEL_MODES) == PSYNET_UI_OK);
    CHECK(psynet_ui_set_panel(b, PSYNET_UI_PANEL_RULES) == PSYNET_UI_OK);
    CHECK(psynet_ui_get_panel(a, &panel_a) == PSYNET_UI_OK);
    CHECK(psynet_ui_get_panel(b, &panel_b) == PSYNET_UI_OK);
    CHECK(panel_a == PSYNET_UI_PANEL_MODES);
    CHECK(panel_b == PSYNET_UI_PANEL_RULES);

    memset(&fd, 0, sizeof(fd));
    fd.struct_size = (uint32_t)sizeof(fd);
    fd.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    fd.screen_w = 1280;
    fd.screen_h = 720;
    fd.ui_scale_percent = 100;

    memset(&view_a, 0, sizeof(view_a));
    view_a.struct_size = (uint32_t)sizeof(view_a);
    view_a.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    memset(&view_b, 0, sizeof(view_b));
    view_b.struct_size = (uint32_t)sizeof(view_b);
    view_b.struct_version = PSYNET_UI_STRUCT_VERSION_1;

    CHECK(psynet_ui_build_frame(a, &fd, &view_a) == PSYNET_UI_OK);
    CHECK(psynet_ui_build_frame(b, &fd, &view_b) == PSYNET_UI_OK);
    CHECK(view_a.command_count > 0u && view_b.command_count > 0u);
    CHECK(psynet_ui_reset_theme(a) == PSYNET_UI_OK);

    psynet_ui_destroy(a);
    psynet_ui_destroy(b);
}

typedef struct old_create_desc_v0 {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_alloc_fn alloc_fn;
    psynet_ui_free_fn free_fn;
    void* alloc_user_data;
} old_create_desc_v0;

typedef struct old_frame_desc_v0 {
    uint32_t struct_size;
    uint32_t struct_version;
    int32_t screen_w;
    int32_t screen_h;
} old_frame_desc_v0;

typedef struct old_draw_list_view_v0 {
    uint32_t struct_size;
    uint32_t struct_version;
    const psynet_ui_draw_cmd* commands;
    size_t command_count;
} old_draw_list_view_v0;

typedef struct old_draw_list_guarded {
    old_draw_list_view_v0 view;
    uint32_t canary;
} old_draw_list_guarded;

typedef struct old_player_entry_v0 {
    uint32_t struct_size;
    uint32_t struct_version;
    psynet_ui_str_view id;
    psynet_ui_str_view name;
} old_player_entry_v0;

static void test_older_header_compatibility(void) {
    old_create_desc_v0 old_cfg;
    old_frame_desc_v0 old_fd;
    old_draw_list_guarded guarded;
    old_player_entry_v0 old_players[2];
    psynet_ui_session_desc session;
    psynet_ui_context* ctx = NULL;
    const uint32_t older_abi = PSYNET_UI_C_ABI_MAKE_VERSION(0u, 0u, 1u);

    memset(&old_cfg, 0, sizeof(old_cfg));
    old_cfg.struct_size = (uint32_t)sizeof(old_cfg);
    old_cfg.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_create(older_abi, (const psynet_ui_create_desc*)&old_cfg, &ctx) == PSYNET_UI_OK);
    CHECK(ctx != NULL);

    memset(old_players, 0, sizeof(old_players));
    old_players[0].struct_size = (uint32_t)sizeof(old_players[0]);
    old_players[0].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    old_players[0].id = sv("old1");
    old_players[0].name = sv("Legacy One");
    old_players[1].struct_size = (uint32_t)sizeof(old_players[1]);
    old_players[1].struct_version = PSYNET_UI_STRUCT_VERSION_1;
    old_players[1].id = sv("old2");
    old_players[1].name = sv("Legacy Two");

    memset(&session, 0, sizeof(session));
    session.struct_size = (uint32_t)sizeof(session);
    session.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    session.connection = PSYNET_UI_CONNECTION_CONNECTED;
    session.players = (const psynet_ui_player_entry*)old_players;
    session.player_count = 2u;
    CHECK(psynet_ui_set_session(ctx, &session) == PSYNET_UI_OK);
    CHECK(psynet_ui_set_roster_open(ctx, 1u) == PSYNET_UI_OK);

    memset(&old_fd, 0, sizeof(old_fd));
    old_fd.struct_size = (uint32_t)sizeof(old_fd);
    old_fd.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    old_fd.screen_w = 1280;
    old_fd.screen_h = 720;

    memset(&guarded, 0, sizeof(guarded));
    guarded.view.struct_size = (uint32_t)sizeof(guarded.view);
    guarded.view.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    guarded.canary = 0xDEADBEEFu;

    CHECK(psynet_ui_build_frame(
              ctx,
              (const psynet_ui_frame_desc*)&old_fd,
              (psynet_ui_draw_list_view*)&guarded.view) == PSYNET_UI_OK);
    CHECK(guarded.canary == 0xDEADBEEFu);
    CHECK(guarded.view.command_count > 0u);
    CHECK(guarded.view.commands != NULL);

    psynet_ui_destroy(ctx);
}

static void test_error_cases(void) {
    psynet_ui_context* ctx = NULL;
    psynet_ui_create_desc bad_cfg;
    psynet_ui_frame_desc fd;
    psynet_ui_draw_list_view view;
    psynet_ui_action act;
    size_t err_len = 0u;
    const char* err_text = NULL;
    const char* bad_json = "{not json";

    /* Null out pointer and bad ABI versions. */
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, NULL, NULL) == PSYNET_UI_ERR_NULL_POINTER);
    CHECK(psynet_ui_create(0u, NULL, &ctx) == PSYNET_UI_ERR_VERSION_MISMATCH);
    CHECK(ctx == NULL);
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_MAKE_VERSION(1u, 0u, 0u), NULL, &ctx) == PSYNET_UI_ERR_VERSION_MISMATCH);
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_MAKE_VERSION(0u, 2u, 0u), NULL, &ctx) == PSYNET_UI_ERR_VERSION_MISMATCH);

    /* Mismatched alloc/free callbacks. */
    memset(&bad_cfg, 0, sizeof(bad_cfg));
    bad_cfg.struct_size = (uint32_t)sizeof(bad_cfg);
    bad_cfg.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    bad_cfg.alloc_fn = test_alloc;
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, &bad_cfg, &ctx) == PSYNET_UI_ERR_INVALID_ARGUMENT);

    /* Bad struct_size and struct_version. */
    bad_cfg.alloc_fn = NULL;
    bad_cfg.struct_size = 4u;
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, &bad_cfg, &ctx) == PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH);
    bad_cfg.struct_size = (uint32_t)sizeof(bad_cfg) + 16u;
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, &bad_cfg, &ctx) == PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH);
    bad_cfg.struct_size = (uint32_t)sizeof(bad_cfg);
    bad_cfg.struct_version = 99u;
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, &bad_cfg, &ctx) == PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION);

    /* Null handle calls. */
    CHECK(psynet_ui_set_panel(NULL, PSYNET_UI_PANEL_NONE) == PSYNET_UI_ERR_NULL_POINTER);
    CHECK(psynet_ui_reset_theme(NULL) == PSYNET_UI_ERR_NULL_POINTER);
    psynet_ui_destroy(NULL);

    /* Valid context error checks. */
    CHECK(psynet_ui_create(PSYNET_UI_C_ABI_VERSION, NULL, &ctx) == PSYNET_UI_OK);
    CHECK(psynet_ui_set_theme_json(ctx, NULL, 0u, NULL, 0u) == PSYNET_UI_ERR_EMPTY_STRING);
    CHECK(psynet_ui_set_theme_json(ctx, NULL, 12u, NULL, 0u) == PSYNET_UI_ERR_NULL_POINTER);
    CHECK(psynet_ui_set_theme_json(ctx, bad_json, strlen(bad_json), NULL, 0u) == PSYNET_UI_ERR_THEME_PARSE);
    err_text = psynet_ui_last_error(ctx, &err_len);
    CHECK(err_text != NULL && err_len > 0u);

    CHECK(psynet_ui_set_panel(ctx, 99u) == PSYNET_UI_ERR_INVALID_ARGUMENT);
    CHECK(psynet_ui_get_panel(ctx, NULL) == PSYNET_UI_ERR_NULL_POINTER);

    memset(&fd, 0, sizeof(fd));
    fd.struct_size = (uint32_t)sizeof(fd);
    fd.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    fd.screen_w = 0;
    fd.screen_h = 720;
    memset(&view, 0, sizeof(view));
    view.struct_size = (uint32_t)sizeof(view);
    view.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    CHECK(psynet_ui_build_frame(ctx, &fd, &view) == PSYNET_UI_ERR_INVALID_ARGUMENT);
    fd.screen_w = 1280;
    CHECK(psynet_ui_build_frame(ctx, &fd, NULL) == PSYNET_UI_ERR_NULL_POINTER);

    memset(&act, 0, sizeof(act));
    act.struct_size = (uint32_t)sizeof(act);
    act.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    act.kind = PSYNET_UI_ACTION_CUSTOM_GAME_ACTION;
    act.action_id = sv("ping");
    CHECK(psynet_ui_dispatch_action(ctx, &act, NULL) == PSYNET_UI_ERR_NO_HOST_CALLBACK);

    psynet_ui_destroy(ctx);
}

int main(void) {
    test_struct_layout_invariants();
    test_all_panels_callbacks_and_alloc();
    test_two_independent_contexts();
    test_older_header_compatibility();
    test_error_cases();
    if (g_failures != 0) {
        fprintf(stderr, "%d C ABI check(s) failed\n", g_failures);
        return 1;
    }
    printf("All C ABI tests passed\n");
    return 0;
}
