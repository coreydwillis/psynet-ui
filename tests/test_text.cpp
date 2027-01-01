#include "check.h"

#include "psynet_ui/text.h"

#include <string>
#include <string_view>
#include <utility>

using namespace psynet_ui;
using namespace std::string_literals;

static const StandInFont font;

// How many characters, and how many of them are valid
static std::pair<int, int> count(std::string_view text) {
    int all = 0, valid = 0;
    while (!text.empty()) {
        const TextStep step = next_character(text);
        if (step.bytes == 0 || step.bytes > text.size()) return {-1, -1};
        text.remove_prefix(step.bytes);
        ++all;
        valid += step.valid ? 1 : 0;
    }
    return {all, valid};
}

static void test_characters() {
    CHECK(next_character("").bytes == 0);
    CHECK((count("Zoe") == std::pair{3, 3}));
    CHECK((count("Zo\xC3\xAB") == std::pair{3, 3}));                 // Zoë
    CHECK((count("\xE6\x97\xA5\xF0\x9F\x8E\xAE") == std::pair{2, 2})); // three and four bytes
    CHECK((count("a\xFF"s "b") == std::pair{3, 2}));
    CHECK((count("\xC3") == std::pair{1, 0}));                       // cut off
    CHECK((count("\xE6\x97") == std::pair{2, 0}));
    CHECK((count("\xC0\xAF") == std::pair{2, 0}));                   // a slash written too long
    CHECK((count("\xED\xA0\x80") == std::pair{3, 0}));               // half of a UTF-16 pair
    CHECK((count("\xF4\x90\x80\x80") == std::pair{4, 0}));           // past the last character
    // Any bytes at all
    for (int a = 0; a < 256; ++a) {
        for (int b = 0; b < 256; b += 3) {
            const char bytes[] = {static_cast<char>(a), static_cast<char>(b), '\x80', 'x'};
            CHECK(count(std::string_view(bytes, sizeof(bytes))).first > 0);
        }
    }
}

static void test_fit() {
    const auto fit = [](std::string_view text, int characters) {
        return fit_text(text, static_cast<float>(characters) * 9.0f, font, 16.0f, false);
    };
    CHECK(font.width("Zo\xC3\xAB", 16.0f, false) == 27.0f);
    CHECK(fit("Hangout", 7) == "Hangout");
    CHECK(fit("Hangout", 6) == "Han...");
    CHECK(fit("Hangout", 3) == "...");
    CHECK(fit("Hangout", 2).empty());
    CHECK(fit("", 0).empty());
    CHECK(fit("\xC3\x89\xC3\x89\xC3\x89\xC3\x89\xC3\x89", 4) == "\xC3\x89..."); // never half a letter
}

int main() {
    test_characters();
    test_fit();
    return failures == 0 ? 0 : 1;
}
