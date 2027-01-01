#include "check.h"

#include "psynet_ui/version.h"

#include <string>

int main() {
    const std::string header = std::to_string(PSYNET_UI_VERSION_MAJOR) + "." + std::to_string(PSYNET_UI_VERSION_MINOR) + "." +
                               std::to_string(PSYNET_UI_VERSION_PATCH);
    CHECK(header == psynet_ui::version());
    CHECK(header == PSYNET_UI_CMAKE_VERSION);
    return failures == 0 ? 0 : 1;
}
