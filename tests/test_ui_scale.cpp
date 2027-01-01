#include "check.h"

#include "psynet_ui/ui_scale.h"

#include <cmath>

using namespace psynet_ui;

static bool approx(float a, float b) { return std::abs(a - b) < 0.001f; }

int main() {
    // The size follows the screen
    CHECK(approx(ui_scale_factor(1280, 720, 100), 1.0f));
    CHECK(approx(ui_scale_factor(1920, 1080, 100), 1.5f));
    CHECK(approx(ui_scale_factor(2560, 1440, 100), 2.0f));
    CHECK(approx(ui_scale_factor(3840, 2160, 100), 3.0f));
    CHECK(approx(ui_scale_factor(1024, 576, 100), 0.8f));
    CHECK(approx(ui_scale_factor(640, 480, 100), 0.75f));
    CHECK(approx(ui_scale_factor(1280, 800, 100), 800.0f / 720.0f)); // Steam Deck

    // The setting changes it
    CHECK(approx(ui_scale_factor(3840, 2160, 50), 1.5f));

    // A menu still fits at the largest setting, in a tall window and in a tiny one
    CHECK(approx(ui_scale_factor(1280, 720, 200), 720.0f / 420.0f));
    CHECK(approx(ui_scale_factor(1920, 1080, 200), 1080.0f / 420.0f));
    CHECK(approx(ui_scale_factor(1280, 1440, 100), 2.0f));
    CHECK(ui_scale_factor(320, 200, 100) <= 200.0f / 420.0f + 0.001f);
    const int screens[][2] = {{320, 200}, {640, 480}, {1280, 720}, {1280, 800}, {1280, 1440}, {1920, 1080}, {3440, 1440}, {3840, 2160}, {7680, 4320}};
    for (const auto& s : screens) {
        for (const int percent : kUiScaleChoices) {
            const float scale = ui_scale_factor(s[0], s[1], percent);
            CHECK(scale > 0.0f);
            CHECK(static_cast<float>(s[0]) / scale >= 640.0f - 0.1f);
            CHECK(static_cast<float>(s[1]) / scale >= 420.0f - 0.1f);
        }
    }

    // A value that isn't a choice, or a screen with no size, gives the normal size
    CHECK(valid_ui_scale(0) == 100 && valid_ui_scale(1000) == 100 && valid_ui_scale(-50) == 100 && valid_ui_scale(75) == 75);
    CHECK(approx(ui_scale_factor(1920, 1080, 37), 1.5f));
    CHECK(approx(ui_scale_factor(0, 0, 100), 1.0f));
    CHECK(approx(ui_scale_factor(-1, 720, 100), 1.0f));

    CHECK(ui_scale_text(100) == "100% (Auto)");
    CHECK(ui_scale_text(150) == "150%");
    CHECK(ui_scale_text(37) == "100% (Auto)");
    return failures == 0 ? 0 : 1;
}
