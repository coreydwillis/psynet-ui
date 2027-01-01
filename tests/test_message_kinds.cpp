#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"

#include <string>

using namespace psynet_ui;

namespace {

int count_role_kind(const DrawList& list, const char* role, DrawCommandKind kind) {
    int n = 0;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role == role && cmd.kind == kind) ++n;
    }
    return n;
}

const DrawCommand* find_text_containing(const DrawList& list, const char* role, const char* needle) {
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role == role && cmd.kind == DrawCommandKind::TextRun && cmd.text.find(needle) != std::string::npos) {
            return &cmd;
        }
    }
    return nullptr;
}

} // namespace

static void test_issue8_message_cases_and_default_info() {
    const Theme theme = default_theme();

    // Exact four examples from issue #8: English words inside player names or chat must never change kind/color.
    OverlayFrameState s;
    s.screen_w = 1280;
    s.screen_h = 720;
    s.toasts = {
        HudToast{"Edwin joined the game", MessageKind::JoinLeave, 1.0f, 10.0f, ""},
        HudToast{"hello", MessageKind::Chat, 1.0f, 10.0f, "Darwin"},
        HudToast{"I am shopping", MessageKind::Chat, 1.0f, 10.0f, "Sam"},
        HudToast{"Sam ist beigetreten", MessageKind::JoinLeave, 1.0f, 10.0f, ""},
    };
    const DrawList list = build_overlay_draw_list(s, theme);

    const DrawCommand* edwin = find_text_containing(list, "toast", "Edwin joined the game");
    CHECK(edwin != nullptr);
    if (edwin) {
        CHECK(edwin->text == "[<>] Edwin joined the game");
        CHECK(edwin->color.token == ColorToken::MessageInfo);
        CHECK(edwin->color.token != ColorToken::MessageCelebrate);
    }

    const DrawCommand* darwin = find_text_containing(list, "toast", "Darwin: hello");
    CHECK(darwin != nullptr);
    if (darwin) {
        CHECK(darwin->text == "[Chat] Darwin: hello");
        CHECK(darwin->color.token == ColorToken::TextPrimary);
        CHECK(darwin->color.token != ColorToken::MessageCelebrate);
    }

    const DrawCommand* sam_shop = find_text_containing(list, "toast", "Sam: I am shopping");
    CHECK(sam_shop != nullptr);
    if (sam_shop) {
        CHECK(sam_shop->text == "[Chat] Sam: I am shopping");
        CHECK(sam_shop->color.token == ColorToken::TextPrimary);
        CHECK(sam_shop->color.token != ColorToken::MessageInfo);
    }

    const DrawCommand* sam_de = find_text_containing(list, "toast", "Sam ist beigetreten");
    CHECK(sam_de != nullptr);
    if (sam_de) {
        CHECK(sam_de->text == "[<>] Sam ist beigetreten");
        CHECK(sam_de->color.token == ColorToken::MessageInfo);
    }

    // Default kind when game does not specify is Info.
    HudToast unspecified;
    unspecified.text = "WINNER! PING! CRITICAL!";
    CHECK(unspecified.kind == MessageKind::Info);
    CHECK(message_color_token(unspecified.kind) == ColorToken::MessageInfo);
    CHECK(format_hud_message(unspecified) == "[i] WINNER! PING! CRITICAL!");

    // DCotE 4-kind feed mapping: info, join/leave, item/event, warning.
    CHECK(message_color_token(MessageKind::Info) == ColorToken::MessageInfo);
    CHECK(message_color_token(MessageKind::JoinLeave) == ColorToken::MessageInfo);
    CHECK(message_color_token(MessageKind::Event) == ColorToken::MessageCelebrate);
    CHECK(message_color_token(MessageKind::Alert) == ColorToken::MessageAlert);
}

static void test_status_state_distinct_shapes() {
    const Theme theme = default_theme();

    auto render_state = [&](StatusState st) {
        OverlayFrameState s;
        s.status_line = "CONNECTING STANDBY OK"; // Words in text must not alter shape or color.
        s.status_state = st;
        return build_overlay_draw_list(s, theme);
    };

    const DrawList conn = render_state(StatusState::Connected);
    CHECK(count_role_kind(conn, "status", DrawCommandKind::FillCircle) == 2);
    CHECK(count_role_kind(conn, "status", DrawCommandKind::OutlineCircle) == 0);
    CHECK(count_role_kind(conn, "status", DrawCommandKind::Triangle) == 0);
    CHECK(find_text_containing(conn, "status", "CONNECTING")->color.token == ColorToken::StatusGood);

    const DrawList pending = render_state(StatusState::Connecting);
    CHECK(count_role_kind(pending, "status", DrawCommandKind::OutlineCircle) == 1);
    CHECK(count_role_kind(pending, "status", DrawCommandKind::FillCircle) == 1);
    CHECK(count_role_kind(pending, "status", DrawCommandKind::Triangle) == 0);
    CHECK(find_text_containing(pending, "status", "CONNECTING")->color.token == ColorToken::StatusWarning);

    const DrawList prob = render_state(StatusState::Problem);
    CHECK(count_role_kind(prob, "status", DrawCommandKind::Triangle) == 1);
    CHECK(count_role_kind(prob, "status", DrawCommandKind::FillCircle) == 0);
    CHECK(count_role_kind(prob, "status", DrawCommandKind::OutlineCircle) == 0);
    CHECK(find_text_containing(prob, "status", "CONNECTING")->color.token == ColorToken::StatusBad);

    const DrawList off = render_state(StatusState::Off);
    CHECK(count_role_kind(off, "status", DrawCommandKind::OutlineCircle) == 1);
    CHECK(count_role_kind(off, "status", DrawCommandKind::FillCircle) == 0);
    CHECK(count_role_kind(off, "status", DrawCommandKind::Triangle) == 0);
    CHECK(find_text_containing(off, "status", "CONNECTING")->color.token == ColorToken::StatusNeutral);
}

static void test_photo_mode_alert_flag_and_scoreboard_rank() {
    const Theme theme = default_theme();

    OverlayFrameState keep;
    keep.mode_panel.visible = true;
    keep.mode_panel.photo_mode = true;
    keep.mode_panel.center_alert = "BENUTZERDEFINIERTE NACHRICHT";
    keep.mode_panel.center_alert_persist_in_photo_mode = true;
    const DrawList keep_list = build_overlay_draw_list(keep, theme);
    CHECK(find_text_containing(keep_list, "alert_banner", "BENUTZERDEFINIERTE") != nullptr);

    OverlayFrameState drop;
    drop.mode_panel.visible = true;
    drop.mode_panel.photo_mode = true;
    drop.mode_panel.center_alert = "PRESS F2 TO EXIT";
    drop.mode_panel.center_alert_persist_in_photo_mode = false;
    const DrawList drop_list = build_overlay_draw_list(drop, theme);
    CHECK(find_text_containing(drop_list, "alert_banner", "PRESS F2") == nullptr);

    OverlayFrameState board;
    board.mode_panel.visible = true;
    board.mode_panel.title = "MATCH";
    board.mode_panel.local_rank_index = 2;
    board.mode_panel.scoreboard_lines = {"Erster - 90", "Zweiter - 70", "Du - 50", "Vierter - 20"};
    const DrawList board_list = build_overlay_draw_list(board, theme);
    CHECK(find_text_containing(board_list, "mode_card", "Erster")->color.token == ColorToken::AccentGold);
    CHECK(find_text_containing(board_list, "mode_card", "Zweiter")->color.token == ColorToken::TextSecondary);
    CHECK(find_text_containing(board_list, "mode_card", "Du")->color.token == ColorToken::AccentLime);
    CHECK(find_text_containing(board_list, "mode_card", "Vierter")->color.token == ColorToken::TextPrimary);
}

static void test_structured_rows_and_no_legacy_sniffing() {
    const Theme theme = default_theme();

    OverlayFrameState s;
    s.quick_menu.open = true;
    s.quick_menu.title = "MATCH";
    MenuRow risky_row;
    risky_row.id = "r1";
    risky_row.label = "Zufallstreffer";
    risky_row.value_text = "EIN";
    risky_row.tone = MenuRowTone::Positive;
    risky_row.risky = true;

    MenuRow confirm_row;
    confirm_row.id = "r2";
    confirm_row.label = "Sitzung verlassen";
    confirm_row.confirming = true;

    MenuRow disabled_row;
    disabled_row.id = "r3";
    disabled_row.label = "Clipboard Copy";
    disabled_row.value_text = "OFF";
    disabled_row.disabled = true;

    s.quick_menu.rows = {risky_row, confirm_row, disabled_row};
    s.quick_menu.selected_index = 1;
    const DrawList list = build_overlay_draw_list(s, theme);

    const DrawCommand* risky_pill = find_text_containing(list, "menu_pill", "[!] EIN");
    CHECK(risky_pill != nullptr);
    if (risky_pill) CHECK(risky_pill->color.token == ColorToken::StatusBad);

    const DrawCommand* conf_pill = find_text_containing(list, "menu_pill", "Confirm");
    CHECK(conf_pill != nullptr);
    if (conf_pill) CHECK(conf_pill->color.token == ColorToken::StatusBad);

    const DrawCommand* conf_text = find_text_containing(list, "menu_row", "Sitzung verlassen");
    CHECK(conf_text != nullptr);
    if (conf_text) CHECK(conf_text->color.token == ColorToken::StatusBad);

    const DrawCommand* dis_text = find_text_containing(list, "menu_row", "Clipboard Copy");
    CHECK(dis_text != nullptr);
    if (dis_text) CHECK(dis_text->color.token == ColorToken::TextDisabled);

    // Legacy items must NOT be sniffed for CONFIRM:, Friendly Fire, or : ON.
    OverlayFrameState legacy;
    legacy.quick_menu.open = true;
    legacy.quick_menu.title = "LEGACY";
    legacy.quick_menu.items = {"CONFIRM: Leave", "Friendly Fire: ON"};
    legacy.quick_menu.selected_index = 0;
    const DrawList leg_list = build_overlay_draw_list(legacy, theme);
    CHECK(find_text_containing(leg_list, "menu_pill", "ON") == nullptr);
    CHECK(find_text_containing(leg_list, "menu_pill", "Confirm") == nullptr);
    CHECK(find_text_containing(leg_list, "menu_row", "CONFIRM: Leave")->color.token == ColorToken::TextPrimary);
}

int main() {
    test_issue8_message_cases_and_default_info();
    test_status_state_distinct_shapes();
    test_photo_mode_alert_flag_and_scoreboard_rank();
    test_structured_rows_and_no_legacy_sniffing();
    return failures == 0 ? 0 : 1;
}
