#pragma once

// The top left of the HUD: the frame rate, the session's status, and the messages below them.

#include "psynet_ui/draw_list.h"
#include "psynet_ui/text.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace psynet_ui {

enum class SessionState : std::uint8_t { Off, Connecting, Connected, Problem };

struct StatusLine {
    SessionState state = SessionState::Off;
    std::string text;   // nothing is shown without it
    int frame_rate = 0; // 0 hides it
};

// What a message means, which the game says. It's never guessed from the text.
enum class MessageKind : std::uint8_t {
    Info,      // also when the game doesn't say
    Success,   // joined, arrived, ready
    Alert,     // disconnected, kicked, eliminated
    Celebrate, // won, unlocked
    Whisper,   // private chat
};

struct Message {
    std::string text;
    MessageKind kind = MessageKind::Info;
    std::int64_t shown_ms = 0; // when it appeared, on the same clock as the layout's `now_ms`
    int duration_ms = 10000;
};

// The newest messages, up to six. Use it from one thread.
class MessageFeed {
public:
    static constexpr std::size_t kMost = 6;

    void push(Message message);
    // Forgets the ones whose time is over
    void expire(std::int64_t now_ms);
    // Newest first
    const std::deque<Message>& messages() const { return messages_; }

private:
    std::deque<Message> messages_;
};

// What the layout needs besides the data
struct StatusMessagesPlace {
    std::int64_t now_ms = 0;
    // Places to stay out of, in layout pixels: the game's own display, and panels already laid out
    std::vector<Rect> keep_clear;
    // Messages end above this. 0 is the usual place, which leaves room for the hotkeys at the bottom.
    float messages_bottom = 0.0f;
};

// Adds the status and messages to `list`. Returns the boxes it used, so that other panels can avoid them.
std::vector<Rect> layout_status_messages(DrawList& list, const Font& font, const StatusLine& status,
                                         const std::deque<Message>& messages, const StatusMessagesPlace& place);

} // namespace psynet_ui
