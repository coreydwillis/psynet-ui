// Copies and pastes with the real clipboard, and replaces what's on it. Only built with PSYNET_UI_TEST_SYSTEM_CLIPBOARD.
#include "check.h"

#include "psynet_ui/clipboard.h"

#include <string>

using namespace psynet_ui;

int main() {
    const std::string invite = "CAMP-482@psynet.example.com:4000#ABCDEFGHJKMNPQRS";
    CHECK(copy_to_clipboard(invite));
    CHECK(read_clipboard() == invite);

    // The longest text it reads is 512 characters. Anything longer isn't an invite.
    const std::string longest(512, 'a');
    CHECK(copy_to_clipboard(longest));
    CHECK(read_clipboard() == longest);
    CHECK(copy_to_clipboard(longest + "a"));
    CHECK(read_clipboard().empty());
    return failures == 0 ? 0 : 1;
}
