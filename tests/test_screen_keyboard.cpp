#include "check.h"

#include "psynet_ui/screen_keyboard.h"

#include <cstdint>
#include <string>

using namespace psynet_ui;

// A controller types with the keyboard on screen. A real keyboard still works beside it.
static void test_screen_keyboard() {
    ScreenKeyboard k;
    CHECK(k.lines().size() == 6 && k.lines()[1].rfind("[q]", 0) == 0);
    std::string typed;
    const auto push = [&](std::uint32_t button) {
        const auto out = k.tick(button, 0, 0.05f);
        k.tick(0, button, 0.05f);
        if (out.typed) typed.push_back(out.typed);
        return out;
    };
    push(kPadA);
    push(kPadRight);
    push(kPadA);
    push(kPadY);
    CHECK(typed == "qw " && push(kPadX).erase);
    push(kPadUp);
    push(kPadUp); // wraps to the bottom, on Shift
    CHECK(k.lines()[5].rfind("[SHIFT]", 0) == 0);
    push(kPadA);
    push(kPadLeft);
    CHECK(k.lines()[5].find("[DONE]") != std::string::npos && push(kPadA).done);
    push(kPadUp);
    CHECK(k.lines()[4].find('[') != std::string::npos && k.lines()[1].find('Q') != std::string::npos);
    k.reset();
    // Held, a direction repeats after a moment
    k.tick(kPadRight, 0, 0.05f);
    for (int i = 0; i < 12; ++i) k.tick(kPadRight, kPadRight, 0.05f);
    CHECK(k.lines()[1].find("[r]") == std::string::npos && k.lines()[1].find("[w]") == std::string::npos);
}

int main() {
    test_screen_keyboard();
    return failures == 0 ? 0 : 1;
}
