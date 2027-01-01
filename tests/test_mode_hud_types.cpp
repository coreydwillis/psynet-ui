#include "check.h"

#include "psynet_ui/mode_hud_types.h"

#include <string>

using namespace psynet_ui;

// The state goes in the pill, so the row's own text doesn't repeat it
static void test_menu_rows() {
    const auto row = [](const char* label) {
        const QuickMenuRow r = quick_menu_row(label);
        return r.text + "|" + r.tag;
    };
    CHECK(row("Psychic Compass Radar: ON") == "Psychic Compass Radar|ON");
    CHECK(row("Player Collision: OFF (Pass-Through)") == "Player Collision (Pass-Through)|OFF");
    CHECK(row("Lili Zanotto  (ACTIVE)") == "Lili Zanotto|ACTIVE");
    CHECK(row("Co-op Areas: Free-Roam ON (Restore Gates)") == "Co-op Areas: Free-Roam (Restore Gates)|ON");
    CHECK(row("Play: ONLINE") == "Play: ONLINE|");
    CHECK(row("Server Gravity: 100%") == "Server Gravity: 100%|");
    CHECK(quick_menu_row("Friendly Fire (PvP): ON").tone == QuickMenuRow::Tone::OnRisky);
}

static void test_row_groups() {
    QuickMenuOverlayState menu;
    menu.items = {"One", "Two", "Three", "Four"};
    menu.section_breaks = {"FIRST", "", "-", "LAST", "MORE THAN THE ROWS"};
    CHECK(menu.section_titles() == 2); // a dash is only a line
    CHECK(menu.section_gaps() == 2);   // the first row has nothing above it
    CHECK(menu.notice_gaps() == 0);    // only in a notice
    menu.notice = true;
    menu.items = {"A sentence that", "  goes on", "Another"};
    CHECK(menu.notice_gaps() == 1);
    CHECK(is_state_badge("ON") && is_state_badge("OFF") && !is_state_badge("F3"));
}

int main() {
    test_menu_rows();
    test_row_groups();
    return failures == 0 ? 0 : 1;
}
