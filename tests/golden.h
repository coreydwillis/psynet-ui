#pragma once

#include "check.h"

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

// Compares `got` with a file in tests/golden. With --update, writes the file instead, so the change shows
// in the pull request.
inline void check_golden(const std::string& name, const std::string& got, bool update) {
    const std::string path = std::string(PSYNET_UI_GOLDEN_DIR) + "/" + name + ".txt";
    if (update) {
        std::ofstream(path, std::ios::binary) << got;
        return;
    }
    std::stringstream file;
    file << std::ifstream(path, std::ios::binary).rdbuf();
    if (file.str() == got) return;
    ++failures;
    std::istringstream want_lines(file.str()), got_lines(got);
    std::string want_line, got_line, section;
    for (int number = 1;; ++number) {
        const bool more_want = static_cast<bool>(std::getline(want_lines, want_line));
        const bool more_got = static_cast<bool>(std::getline(got_lines, got_line));
        if (!more_want) want_line = "(nothing)";
        if (!more_got) got_line = "(nothing)";
        if (want_line != got_line || more_want != more_got) {
            std::printf("%s:%d differs, in %s\n  expected: %s\n  got:      %s\n", path.c_str(), number, section.c_str(), want_line.c_str(), got_line.c_str());
            return;
        }
        if (!more_want) return;
        if (want_line.rfind("== ", 0) == 0) section = want_line.substr(3);
    }
}
