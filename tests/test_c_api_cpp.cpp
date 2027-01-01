#include "psynet_ui/c_api_cpp.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

int g_failures = 0;

void fail_check(const char* expr, int line) {
    std::cerr << "FAIL test_c_api_cpp.cpp:" << line << ": " << expr << "\n";
    ++g_failures;
}

#define CHECK(expr) do { if (!(expr)) { fail_check(#expr, __LINE__); return; } } while (0)

void test_raii_move_and_render() {
    using namespace psynet_ui::c_api;

    std::size_t log_calls = 0u;
    std::size_t action_calls = 0u;

    CreateOptions opts;
    opts.min_log_level = PSYNET_UI_LOG_DEBUG;
    opts.log_fn = [&](uint32_t, std::string_view) { ++log_calls; };
    opts.action_fn = [&](const Action& act) {
        ++action_calls;
        ActionStatus st;
        st.request_id = act.request_id;
        st.state = PSYNET_UI_ACTION_STATE_SUCCEEDED;
        st.action_id = act.action_id;
        st.message = "Handled by C++ wrapper";
        return st;
    };

    Context first;
    CHECK(Context::create(opts, first) == PSYNET_UI_OK);
    CHECK(static_cast<bool>(first));

    // Move constructor and move assignment keep callback user_data valid.
    Context moved(std::move(first));
    CHECK(!static_cast<bool>(first));
    CHECK(static_cast<bool>(moved));

    Context active;
    active = std::move(moved);
    CHECK(!static_cast<bool>(moved));
    CHECK(static_cast<bool>(active));

    Session session;
    session.connection = PSYNET_UI_CONNECTION_CONNECTED;
    session.is_host = true;
    session.room_code = "CPP-9";
    session.max_players = 4;
    session.players.push_back(Player{"p1", "Alex", "Scout", "Harbor", 1, 50, 20, true, true, true, true});
    CHECK(active.set_session(session) == PSYNET_UI_OK);

    MenuTab tab;
    tab.id = "play";
    tab.label = "PLAY";
    MenuRow row;
    row.id = "ready";
    row.label = "Toggle Ready";
    row.action_id = "player.ready";
    tab.rows.push_back(row);
    CHECK(active.set_tabs({tab}) == PSYNET_UI_OK);

    CHECK(active.set_panel(PSYNET_UI_PANEL_QUICK_MENU) == PSYNET_UI_OK);
    CHECK(active.set_roster_open(true) == PSYNET_UI_OK);

    ActionStatus st;
    CHECK(active.activate_selected(st, PSYNET_UI_ACTION_TOGGLE_READY) == PSYNET_UI_OK);
    CHECK(action_calls == 1u);
    CHECK(st.state == PSYNET_UI_ACTION_STATE_SUCCEEDED);
    CHECK(st.message == "Handled by C++ wrapper");

    psynet_ui_draw_list_view view{};
    CHECK(active.build_frame(1280, 720, view, 100, 0.5f, 1.0f) == PSYNET_UI_OK);
    CHECK(view.command_count > 0u);
    CHECK(view.capture_keyboard == 1u);

    InputCapture cap;
    CHECK(active.input_capture(cap) == PSYNET_UI_OK);
    CHECK(cap.keyboard && cap.mouse);

    // Invalid theme JSON reports an error cleanly.
    CHECK(active.set_theme_json("{bad") == PSYNET_UI_ERR_THEME_PARSE);
    CHECK(!active.last_error().empty());

    active.reset();
    CHECK(!static_cast<bool>(active));
    CHECK(log_calls >= 2u);
}

void test_version_mismatch() {
    using namespace psynet_ui::c_api;
    Context ctx;
    CreateOptions opts;
    const uint32_t bad_ver = PSYNET_UI_C_ABI_MAKE_VERSION(9u, 0u, 0u);
    CHECK(Context::create(opts, ctx, bad_ver) == PSYNET_UI_ERR_VERSION_MISMATCH);
    CHECK(!static_cast<bool>(ctx));
}

} // namespace

int main() {
    test_raii_move_and_render();
    test_version_mismatch();
    if (g_failures != 0) {
        std::cerr << g_failures << " C++ wrapper check(s) failed\n";
        return 1;
    }
    std::cout << "All C++ wrapper tests passed\n";
    return 0;
}
