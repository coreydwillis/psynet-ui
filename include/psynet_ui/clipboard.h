#pragma once

#include <string>

namespace psynet_ui {

// Optional callbacks supplied by the host game or platform backend.
struct ClipboardCallbacks {
    bool (*copy)(const std::string& text, void* user_data) = nullptr;
    std::string (*read)(void* user_data) = nullptr;
    void* user_data = nullptr;
};

// Copies text to the system clipboard. Returns false when unavailable.
bool copy_to_clipboard(const std::string& text);

// Reads text from the system clipboard, or returns empty if unavailable or oversized.
std::string read_clipboard();

} // namespace psynet_ui
