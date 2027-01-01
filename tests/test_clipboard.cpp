#include "check.h"

#include "psynet_ui/clipboard.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace psynet_ui;

// Copying runs on the game's thread, so a clipboard tool that hangs must not stop the game
static void test_copy_time_limit() {
    const auto dir = std::filesystem::temp_directory_path() / "psynet-ui-clipboard-test";
    std::filesystem::create_directories(dir);
    const auto tool = dir / "wl-copy";
    const auto write_tool = [&](const std::string& body) {
        std::ofstream(tool) << "#!/bin/sh\n" << body << "\n";
        std::filesystem::permissions(tool, std::filesystem::perms::owner_all);
    };
    const std::string old_path = std::getenv("PATH") ? std::getenv("PATH") : "";
    const char* wayland = std::getenv("WAYLAND_DISPLAY");
    const std::string old_wayland = wayland ? wayland : "";
    setenv("PATH", (dir.string() + ":" + old_path).c_str(), 1);
    setenv("WAYLAND_DISPLAY", "psynet-ui-test", 1);
    const auto seconds = [](bool expect) {
        const auto start = std::chrono::steady_clock::now();
        CHECK(copy_to_clipboard("CAMP-482@psynet.example.com:4000") == expect);
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };

    // Keeps a copy of itself running to own the clipboard, as the real one does
    write_tool("cat > '" + (dir / "got").string() + "'; (sleep 5) & exit 0");
    CHECK(seconds(true) < 3.0);
    std::string got;
    std::ifstream in(dir / "got");
    std::getline(in, got);
    CHECK(got == "CAMP-482@psynet.example.com:4000");
    write_tool("cat > /dev/null; exec sleep 20");
    CHECK(seconds(false) < 8.0);

    setenv("PATH", old_path.c_str(), 1);
    if (wayland) setenv("WAYLAND_DISPLAY", old_wayland.c_str(), 1);
    else unsetenv("WAYLAND_DISPLAY");
}

int main() {
    test_copy_time_limit();
    return failures == 0 ? 0 : 1;
}
