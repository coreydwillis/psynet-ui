#include "check.h"

#include "psynet_ui/draw_list.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <string>

using namespace psynet_ui;

static void test_text_form() {
    DrawList list(1280, 720, 100);
    list.fill({1.0f, 2.5f, 30.0f, 4.126f}, Color::Panel);
    list.outline({-1.5f, 0.0f, 10.0f, 10.0f}, 1.0f, Color::StatusConnected, 99);
    list.circle(10.0f, 10.0f, 3.0f, Color::Text);
    list.circle_line(10.0f, 10.0f, 3.0f, 2.0f, Color::Text);
    list.line(5.0f, 5.0f, 1.0f, 9.0f, 1.0f, Color::Text);
    list.text({0.0f, 0.0f, 90.0f, 20.0f}, "say \"hi\" \\ Zo\xC3\xAB\n\xFF", 16.0f, true, Color::MessageAlert, 128);
    CHECK(to_text(list) ==
          "screen 1280 720 scale 1\n"
          "fill 1 2.5 30 4.13 panel\n"
          "outline -1.5 0 10 10 size 1 status_connected alpha 99\n"
          "circle 7 7 6 6 text\n"
          "circle_line 7 7 6 6 size 2 text\n"
          "line 5 5 -4 4 size 1 text\n"
          "text 0 0 90 20 size 16 message_alert alpha 128 bold \"say \\\"hi\\\" \\\\ Zo\xC3\xAB\\x0A\\xFF\"\n");
}

static void test_left_out() {
    DrawList list(1280, 720, 100);
    const float bad = std::numeric_limits<float>::quiet_NaN();
    list.fill({0.0f, 0.0f, 0.0f, 5.0f}, Color::Panel);
    list.fill({0.0f, 0.0f, bad, 5.0f}, Color::Panel);
    list.fill({0.0f, 0.0f, 5.0f, 5.0f}, Color::Panel, 0);
    list.outline({0.0f, 0.0f, 5.0f, 5.0f}, 0.0f, Color::Panel);
    list.circle(0.0f, 0.0f, 0.0f, Color::Panel);
    list.circle_line(0.0f, 0.0f, 5.0f, 0.0f, Color::Panel);
    list.line(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, Color::Panel);
    list.text({0.0f, 0.0f, 5.0f, 5.0f}, "", 16.0f, false, Color::Text);
    CHECK(list.commands().empty());
    CHECK(DrawList(0, 720, 100).width() == 0.0f && DrawList(1280, -1, 100).height() == 0.0f);
}

static void test_clips() {
    DrawList list(1280, 720, 100);
    list.push_clip({100.0f, 100.0f, 200.0f, 200.0f});
    list.push_clip({50.0f, 250.0f, 100.0f, 500.0f}); // only the part inside the one around it
    list.push_clip({900.0f, 0.0f, 10.0f, 10.0f});    // none of it is
    list.pop_clip();
    list.pop_clip();
    list.pop_clip();
    list.pop_clip(); // one too many
    CHECK(to_text(list) ==
          "screen 1280 720 scale 1\n"
          "clip 100 100 200 200\n"
          "clip 100 250 50 50\n"
          "clip 900 250 0 0\n"
          "clip 100 250 50 50\n"
          "clip 100 100 200 200\n"
          "clip 0 0 1280 720\n");
}

static double light(double r, double g, double b) {
    const auto part = [](double v) {
        v /= 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(r) + 0.7152 * part(g) + 0.0722 * part(b);
}

// All text has a contrast of at least 4.5 to 1 on its panel, whether the game behind is white or black
static void test_colors() {
    const Palette& palette = stand_in_palette();
    const Rgba panel = palette.get(Color::Panel);
    std::set<std::string> names;
    for (std::size_t i = 0; i < kColorCount; ++i) {
        const auto color = static_cast<Color>(i);
        names.insert(color_name(color));
        if (color == Color::Panel || color == Color::TextShadow) continue;
        const Rgba c = palette.get(color);
        CHECK(c.a == 255);
        for (const double behind : {0.0, 255.0}) {
            const double a = panel.a / 255.0;
            const double back = light(panel.r * a + behind * (1 - a), panel.g * a + behind * (1 - a), panel.b * a + behind * (1 - a));
            const double front = light(c.r, c.g, c.b);
            CHECK((std::max(front, back) + 0.05) / (std::min(front, back) + 0.05) >= 4.5);
        }
    }
    CHECK(names.size() == kColorCount);
    CHECK(palette.get(Color::Text, 128).a == 128 && palette.get(Color::Panel, 0).a == 0);
    CHECK(std::string(color_name(static_cast<Color>(200))) == "unknown");
}

int main() {
    test_text_form();
    test_left_out();
    test_clips();
    test_colors();
    return failures == 0 ? 0 : 1;
}
