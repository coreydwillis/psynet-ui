#pragma once

#include <string>

namespace psynet_ui {

// Optional callbacks supplied by the host game or platform backend.
struct ClipboardCallbacks {
    bool (*copy)(const std::string& text, void* user_data) = nullptr;
    std::string (*read)(void* user_data) = nullptr;
    void* user_data = nullptr;
};

// Registers or clears the active clipboard callbacks used by copy_to_clipboard and read_clipboard.
void set_clipboard_callbacks(ClipboardCallbacks callbacks);

// Returns the currently registered clipboard callbacks.
ClipboardCallbacks clipboard_callbacks();

// Copies text via the registered callback. Returns false when no copy callback is registered.
bool copy_to_clipboard(const std::string& text);

// Reads text via the registered callback, or returns empty when no read callback is registered.
std::string read_clipboard();

} // namespace psynet_ui
