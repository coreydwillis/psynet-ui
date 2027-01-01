#include "check.h"
#include "golden.h"

#include "psynet_ui/status_messages.h"

#include <cstring>
#include <deque>
#include <string>
#include <vector>

using namespace psynet_ui;

static const StandInFont font;
static bool update = false;

struct Screen {
    int w, h, percent;
};

struct Scene {
    StatusLine status;
    std::deque<Message> messages;
    StatusMessagesPlace place;
};

static bool inside(const Rect& a, const Rect& b) {
    constexpr float kClose = 0.01f;
    return a.x >= b.x - kClose && a.y >= b.y - kClose && a.right() <= b.right() + kClose && a.bottom() <= b.bottom() + kClose;
}

static bool overlap(const Rect& a, const Rect& b) { return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom(); }

// What has to be true of every list, whatever is in it
static std::vector<Rect> checked_layout(DrawList& list, const Scene& scene) {
    const std::vector<Rect> boxes = layout_status_messages(list, font, scene.status, scene.messages, scene.place);
    Rect panel;
    for (const DrawCommand& c : list.commands()) {
        CHECK(inside(c.rect, list.screen()));
        if (c.kind == DrawCommand::Kind::Fill && c.color == Color::Panel) panel = c.rect;
        if (c.kind == DrawCommand::Kind::Text) {
            CHECK(inside(c.rect, panel));
            CHECK(font.width(c.text, c.size, c.bold) <= c.rect.w + 0.01f);
        }
        for (const Rect& keep : scene.place.keep_clear) CHECK(!overlap(c.rect, keep));
    }
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) CHECK(!overlap(boxes[i], boxes[j]));
    }
    return boxes;
}

static void golden(const std::string& name, const std::vector<Screen>& screens, Scene (*scene)(const DrawList&)) {
    std::string out;
    for (const Screen& s : screens) {
        DrawList list(s.w, s.h, s.percent);
        checked_layout(list, scene(list));
        out += "== " + std::to_string(s.w) + "x" + std::to_string(s.h) + " at " + std::to_string(s.percent) + "%\n" + to_text(list) + "\n";
    }
    check_golden("status_messages_" + name, out, update);
}

static std::vector<Screen> every_screen() {
    std::vector<Screen> out;
    const int sizes[][2] = {{1280, 720}, {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}, {400, 300}};
    for (const auto& s : sizes) {
        for (const int percent : {50, 100, 200}) out.push_back({s[0], s[1], percent});
    }
    return out;
}

static const std::vector<Screen> kFewScreens = {{1280, 720, 100}, {1280, 800, 200}, {400, 300, 100}};

// Every kind of message, the newest one still sliding in and the oldest fading out
static Scene busy(const DrawList&) {
    Scene s;
    s.status = {SessionState::Connected, "ONLINE  CAMP-482  3/8", 60};
    s.place.now_ms = 20000;
    s.messages = {{"Edwin joined the game", MessageKind::Success, 19900, 10000},
                  {"Sam: I am shopping", MessageKind::Info, 18000, 10000},
                  {"[from Zo\xC3\xAB] meet me at the lake", MessageKind::Whisper, 17000, 10000},
                  {"Darwin won the round", MessageKind::Celebrate, 15000, 10000},
                  {"Lost the connection to Mia", MessageKind::Alert, 12500, 10000},
                  {"Mia joined the game", MessageKind::Success, 10500, 10000}};
    return s;
}

static Scene states(const DrawList& list) {
    static int at = 0;
    Scene s;
    const StatusLine lines[] = {{SessionState::Connecting, "CONNECTING...", 0}, {SessionState::Problem, "NO ANSWER FROM THE HOST", 0}, {SessionState::Off, "NOT CONNECTED", 144}};
    (void)list;
    s.status = lines[at++ % 3];
    s.place.now_ms = 312; // the dot at its brightest
    return s;
}

static Scene long_text(const DrawList&) {
    Scene s;
    std::string name;
    for (int i = 0; i < 60; ++i) name += "\xC3\x89t\xC3\xA9 ";
    s.status = {SessionState::Connected, name, 1000};
    s.place.now_ms = 5000;
    s.messages = {{name + "joined the game", MessageKind::Success, 1000, 10000}, {"\xFF\xFE not text \xC3", MessageKind::Info, 1000, 10000}};
    return s;
}

// A mode card at the right, a radar at the left below, and something of the game's in the corner
static Scene crowded(const DrawList& list) {
    Scene s = busy(list);
    const float w = list.width(), h = list.height();
    s.place.keep_clear = {{0.0f, 0.0f, 150.0f, 40.0f}, {w - 274.0f, 14.0f, 260.0f, 110.0f}};
    s.place.messages_bottom = h * 2.0f / 3.0f - 160.0f;
    return s;
}

static void test_feed() {
    MessageFeed feed;
    for (int i = 0; i < 100; ++i) feed.push({std::to_string(i), MessageKind::Info, i, 1000});
    CHECK(feed.messages().size() == MessageFeed::kMost && feed.messages().front().text == "99" && feed.messages().back().text == "94");
    feed.expire(1096);
    CHECK(feed.messages().size() == 3 && feed.messages().back().text == "97");
    // A short one in front of a longer one
    feed.push({"short", MessageKind::Info, 1096, 10});
    feed.expire(1106);
    CHECK(feed.messages().empty());
    feed.push({"no time", MessageKind::Info, 0, 0});
    feed.expire(0);
    CHECK(feed.messages().empty());
}

static void test_nothing_to_show() {
    DrawList list(1280, 720, 100);
    CHECK(checked_layout(list, {}).empty() && list.commands().empty());
    Scene over;
    over.place.now_ms = 10000;
    over.messages = {{"over", MessageKind::Info, 0, 10000}, {"", MessageKind::Info, 9000, 10000}};
    CHECK(checked_layout(list, over).empty() && list.commands().empty());
    DrawList none(0, 0, 100);
    CHECK(checked_layout(none, busy(none)).empty() && none.commands().empty());
}

// The text never decides the color
static void test_kinds() {
    for (const char* text : {"Edwin joined the game", "Darwin: hello", "Sam: I am shopping", "Sam ist beigetreten"}) {
        DrawList list(1280, 720, 100);
        Scene s;
        s.place.now_ms = 1000;
        s.messages = {{text, MessageKind::Success, 0, 10000}};
        checked_layout(list, s);
        CHECK(!list.commands().empty() && list.commands().back().color == Color::MessageSuccess);
    }
}

static void test_room() {
    // The whole left side is taken, so there's nowhere to go
    DrawList list(1280, 720, 100);
    Scene s = busy(list);
    s.place.keep_clear = {{0.0f, 0.0f, 400.0f, 720.0f}};
    CHECK(checked_layout(list, s).empty() && list.commands().empty());

    // It moves below what's in the corner, and a place with no size or a broken one changes nothing
    DrawList below(1280, 720, 100), plain(1280, 720, 100), odd(1280, 720, 100);
    s.place.keep_clear = {{0.0f, 0.0f, 300.0f, 100.0f}};
    const auto moved = checked_layout(below, s);
    CHECK(!moved.empty() && moved[0].y == 108.0f);
    checked_layout(plain, busy(plain));
    s.place.keep_clear = {{20.0f, 20.0f, 0.0f, 50.0f}};
    layout_status_messages(odd, font, s.status, s.messages, s.place);
    CHECK(to_text(odd) == to_text(plain));

    // At every moment of a message's life
    for (std::int64_t now = -500; now <= 11000; now += 50) {
        DrawList moment(640, 480, 200);
        Scene at = crowded(moment);
        at.messages = {{"Mia joined the game", MessageKind::Success, 0, 10000}};
        at.place.now_ms = now;
        checked_layout(moment, at);
    }
}

int main(int argc, char** argv) {
    update = argc > 1 && std::strcmp(argv[1], "--update") == 0;
    golden("busy", every_screen(), busy);
    golden("states", {{1280, 720, 100}, {1280, 720, 100}, {1280, 720, 100}}, states);
    golden("long_text", kFewScreens, long_text);
    golden("crowded", kFewScreens, crowded);
    test_feed();
    test_nothing_to_show();
    test_kinds();
    test_room();
    return failures == 0 ? 0 : 1;
}
