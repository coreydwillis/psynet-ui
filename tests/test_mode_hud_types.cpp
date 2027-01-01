#include "check.h"

#include "psynet_ui/mode_hud_types.h"

#include <string>

using namespace psynet_ui;

static void test_message_tags_and_status_labels() {
    CHECK(std::string(message_kind_tag(MessageKind::Info)) == "[i]");
    CHECK(std::string(message_kind_tag(MessageKind::Success)) == "[+]");
    CHECK(std::string(message_kind_tag(MessageKind::Alert)) == "[!]");
    CHECK(std::string(message_kind_tag(MessageKind::Celebrate)) == "[*]");
    CHECK(std::string(message_kind_tag(MessageKind::Chat)) == "[CHAT]");
    CHECK(std::string(message_kind_tag(MessageKind::Whisper)) == "[W]");
    CHECK(std::string(message_kind_tag(MessageKind::JoinLeave)) == "[<>]");
    CHECK(std::string(message_kind_tag(MessageKind::Event)) == "[EV]");

    HudToast plain{"Connected", MessageKind::Info, 0.0f, 10.0f, ""};
    CHECK(format_hud_message(plain) == "[i] Connected");

    HudToast chat{"hello", MessageKind::Chat, 0.0f, 10.0f, "Darwin"};
    CHECK(format_hud_message(chat) == "[CHAT] Darwin: hello");

    HudToast whisper{"Meet at gate", MessageKind::Whisper, 0.0f, 10.0f, "Sam"};
    CHECK(format_hud_message(whisper) == "[W] Sam: Meet at gate");

    CHECK(std::string(status_state_label(StatusState::Off)) == "OFF");
    CHECK(std::string(status_state_label(StatusState::Connecting)) == "CONNECTING");
    CHECK(std::string(status_state_label(StatusState::Connected)) == "ONLINE");
    CHECK(std::string(status_state_label(StatusState::Problem)) == "ISSUE");
}

static void test_structured_menu_rows_and_groups() {
    MenuRow r1;
    r1.id = "rules";
    r1.label = "Read the Rules";
    r1.group = "SESSION";
    MenuRow r2;
    r2.id = "invite";
    r2.label = "Invite Friends";
    r2.group = "SESSION";
    MenuRow r3;
    r3.id = "div";
    r3.label = "Middle";
    r3.group = "-";
    MenuRow r4;
    r4.id = "ff";
    r4.label = "Friendly Fire";
    r4.group = "OPTIONS";
    r4.value_text = "ON";
    r4.tone = MenuRowTone::Positive;
    r4.risky = true;

    CHECK(r4 == r4);
    CHECK(r4 != r1);

    QuickMenuOverlayState menu;
    menu.rows = {r1, r2, r3, r4};
    CHECK(menu.section_titles() == 2); // SESSION and OPTIONS ("-" is only a divider line)
    CHECK(menu.section_gaps() == 2);   // divider before r3 and OPTIONS before r4
    CHECK(menu.notice_gaps() == 0);
}

static void test_legacy_row_groups() {
    QuickMenuOverlayState menu;
    menu.items = {"One", "Two", "Three", "Four"};
    menu.section_breaks = {"FIRST", "", "-", "LAST", "MORE THAN THE ROWS"};
    CHECK(menu.section_titles() == 2); // a dash is only a line
    CHECK(menu.section_gaps() == 2);   // the first row has nothing above it
    CHECK(menu.notice_gaps() == 0);    // only in a notice
    menu.notice = true;
    menu.items = {"A sentence that", "  goes on", "Another"};
    CHECK(menu.notice_gaps() == 1);
}

static void test_radar_blip_kind() {
    RadarBlip b;
    CHECK(b.effective_kind() == RadarBlipKind::Teammate);
    b.kind = RadarBlipKind::Objective;
    CHECK(b.effective_kind() == RadarBlipKind::Objective);
    b.is_seeker = true;
    CHECK(b.effective_kind() == RadarBlipKind::Seeker);
    b.is_ping = true;
    CHECK(b.effective_kind() == RadarBlipKind::Ping);
}

int main() {
    test_message_tags_and_status_labels();
    test_structured_menu_rows_and_groups();
    test_legacy_row_groups();
    test_radar_blip_kind();
    return failures == 0 ? 0 : 1;
}
