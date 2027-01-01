#include "psynet_ui/clipboard.h"

#include <mutex>

namespace psynet_ui {

namespace {

std::mutex& clipboard_mutex() {
    static std::mutex mutex;
    return mutex;
}

ClipboardCallbacks& clipboard_state() {
    static ClipboardCallbacks callbacks;
    return callbacks;
}

} // namespace

void set_clipboard_callbacks(ClipboardCallbacks callbacks) {
    std::lock_guard<std::mutex> lock(clipboard_mutex());
    clipboard_state() = callbacks;
}

ClipboardCallbacks clipboard_callbacks() {
    std::lock_guard<std::mutex> lock(clipboard_mutex());
    return clipboard_state();
}

bool copy_to_clipboard(const std::string& text) {
    const ClipboardCallbacks cb = clipboard_callbacks();
    if (!cb.copy) return false;
    return cb.copy(text, cb.user_data);
}

std::string read_clipboard() {
    const ClipboardCallbacks cb = clipboard_callbacks();
    if (!cb.read) return {};
    return cb.read(cb.user_data);
}

} // namespace psynet_ui
