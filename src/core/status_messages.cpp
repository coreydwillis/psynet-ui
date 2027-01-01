#include "psynet_ui/status_messages.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace psynet_ui {

namespace {

constexpr float kMargin = 14.0f;     // from the edge of the screen
constexpr float kGap = 6.0f;         // between boxes
constexpr float kClearGap = 8.0f;    // from a place to stay out of
constexpr float kTextSize = 16.0f;
constexpr float kLineHeight = 20.0f;
constexpr float kPad = 8.0f;
constexpr float kBar = 3.5f;         // the colored bar at the left of a box
constexpr float kStatusHeight = 32.0f;
constexpr float kMessageHeight = 26.0f;
constexpr float kMessageGap = 3.0f;
constexpr float kDotRadius = 3.0f;
constexpr float kDotRoom = 13.0f;    // the dot and the space after it
constexpr float kLeastWidth = 120.0f; // anything narrower isn't worth reading
constexpr float kHotkeyRoom = 54.0f;

std::uint8_t opacity(float value) { return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f)); }

// How much room a box of height `h` has to the right of `x`
float room(const DrawList& list, const std::vector<Rect>& keep_clear, float x, float y, float h) {
    float right = list.width() - kMargin;
    for (const Rect& r : keep_clear) {
        if (!(r.w > 0.0f) || !(r.h > 0.0f) || r.right() <= x) continue;
        if (r.y - kClearGap < y + h && r.bottom() + kClearGap > y) right = std::min(right, r.x - kClearGap);
    }
    return right - x;
}

// The first place at `y` or below where a box of height `h` has enough room. None when it would pass `bottom`.
std::optional<float> find_row(const DrawList& list, const std::vector<Rect>& keep_clear, float y, float h, float bottom) {
    while (y + h <= bottom) {
        if (room(list, keep_clear, kMargin, y, h) >= kLeastWidth) return y;
        // Below the nearest place in the way, which always moves it down
        float next = bottom;
        for (const Rect& r : keep_clear) {
            const float below = r.bottom() + kClearGap;
            if (below > y) next = std::min(next, below);
        }
        y = next;
    }
    return std::nullopt;
}

void text_with_shadow(DrawList& list, const Rect& rect, const std::string& text, Color color, std::uint8_t alpha) {
    list.text({rect.x + 1.0f, rect.y + 1.0f, rect.w, rect.h}, text, kTextSize, true, Color::TextShadow, alpha);
    list.text(rect, text, kTextSize, true, color, alpha);
}

void box(DrawList& list, const Rect& rect, Color accent) {
    list.fill(rect, Color::Panel);
    list.outline(rect, 1.0f, accent, opacity(0.39f));
    list.fill({rect.x, rect.y, kBar, rect.h}, accent);
}

Color status_color(SessionState state) {
    switch (state) {
    case SessionState::Off: return Color::StatusOff;
    case SessionState::Connecting: return Color::StatusConnecting;
    case SessionState::Connected: return Color::StatusConnected;
    case SessionState::Problem: return Color::StatusProblem;
    }
    return Color::StatusOff;
}

Color message_color(MessageKind kind) {
    switch (kind) {
    case MessageKind::Info: return Color::MessageInfo;
    case MessageKind::Success: return Color::MessageSuccess;
    case MessageKind::Alert: return Color::MessageAlert;
    case MessageKind::Celebrate: return Color::MessageCelebrate;
    case MessageKind::Whisper: return Color::MessageWhisper;
    }
    return Color::MessageInfo;
}

// Slides in from the left and fades out
struct Motion {
    float alpha = 0.0f;
    float slide = 0.0f;
    float left = 0.0f; // how much of its time is left, 1 to 0
};

std::optional<Motion> motion_of(const Message& message, std::int64_t now_ms) {
    const std::int64_t age = std::max<std::int64_t>(0, now_ms - message.shown_ms);
    if (age >= message.duration_ms) return std::nullopt;
    const float remaining = static_cast<float>(message.duration_ms - age) / 1000.0f;
    const float start = 1.0f - std::min(1.0f, static_cast<float>(age) / 200.0f);
    const float in = 1.0f - start * start * start;
    const float out = std::min(1.0f, remaining / 1.25f);
    return Motion{std::min(in, out), (1.0f - in) * -14.0f + (1.0f - out) * -8.0f, remaining * 1000.0f / static_cast<float>(message.duration_ms)};
}

} // namespace

void MessageFeed::push(Message message) {
    messages_.push_front(std::move(message));
    while (messages_.size() > kMost) messages_.pop_back();
}

void MessageFeed::expire(std::int64_t now_ms) {
    messages_.erase(std::remove_if(messages_.begin(), messages_.end(), [&](const Message& m) { return !motion_of(m, now_ms); }), messages_.end());
}

std::vector<Rect> layout_status_messages(DrawList& list, const Font& font, const StatusLine& status,
                                         const std::deque<Message>& messages, const StatusMessagesPlace& place) {
    std::vector<Rect> boxes;
    const float screen_bottom = list.height() - kMargin;
    float y = kMargin;

    // The frame rate and the status share a row
    const bool has_status = !status.text.empty();
    if (status.frame_rate > 0 || has_status) {
        if (const auto row = find_row(list, place.keep_clear, y, kStatusHeight, screen_bottom)) {
            const float right = kMargin + room(list, place.keep_clear, kMargin, *row, kStatusHeight);
            const float text_y = *row + (kStatusHeight - kLineHeight) * 0.5f;
            float x = kMargin;
            if (status.frame_rate > 0) {
                const std::string text = std::to_string(std::min(status.frame_rate, 9999)) + " FPS";
                // Room for three digits, so the status beside it doesn't move
                const float text_w = std::max(font.width(text, kTextSize, true), font.width("000 FPS", kTextSize, true));
                const Rect rect{x, *row, kBar + text_w + kPad * 2.0f, kStatusHeight};
                box(list, rect, Color::FrameRate);
                text_with_shadow(list, {x + kBar + kPad, text_y, text_w, kLineHeight}, text, Color::Text, 255);
                boxes.push_back(rect);
                x = rect.right() + kGap;
            }
            const float around = kBar + kPad + kDotRoom + kPad;
            const std::string text = has_status ? fit_text(status.text, right - x - around, font, kTextSize, true) : std::string();
            if (!text.empty()) {
                const Color color = status_color(status.state);
                const float text_w = font.width(text, kTextSize, true);
                const Rect rect{x, *row, around + text_w, kStatusHeight};
                box(list, rect, color);
                // The ring around the dot gets brighter and darker, once every 1.25 seconds
                const float turn = static_cast<float>(((place.now_ms % 1250) + 1250) % 1250) / 1250.0f;
                const float pulse = 0.6f + 0.4f * std::sin(turn * 6.2831853f);
                const float dot_x = x + kBar + kPad + kDotRadius, dot_y = *row + kStatusHeight * 0.5f;
                list.circle(dot_x, dot_y, kDotRadius * 1.5f, color, opacity(0.25f * pulse));
                list.circle(dot_x, dot_y, kDotRadius, color);
                text_with_shadow(list, {x + kBar + kPad + kDotRoom, text_y, text_w, kLineHeight}, text, color, 255);
                boxes.push_back(rect);
            }
            if (!boxes.empty()) y = *row + kStatusHeight + kGap;
        }
    }

    const float bottom = std::min(screen_bottom, place.messages_bottom > 0.0f ? place.messages_bottom : list.height() - kHotkeyRoom);
    for (const Message& message : messages) {
        const auto motion = motion_of(message, place.now_ms);
        if (!motion || message.text.empty()) continue;
        const auto row = find_row(list, place.keep_clear, y, kMessageHeight, bottom);
        if (!row) break;
        const float around = kBar + kPad * 2.0f;
        const std::string text = fit_text(message.text, room(list, place.keep_clear, kMargin, *row, kMessageHeight) - around, font, kTextSize, true);
        if (text.empty()) continue;
        const Color color = message_color(message.kind);
        const std::uint8_t alpha = opacity(motion->alpha);
        const float text_w = font.width(text, kTextSize, true);
        const Rect rest{kMargin, *row, around + text_w, kMessageHeight};
        const Rect rect{rest.x + motion->slide, rest.y, rest.w, rest.h};
        list.fill(rect, Color::Panel, alpha);
        list.fill({rect.x, rect.y, kBar, rect.h}, color, alpha);
        list.fill({rect.x, rect.bottom() - 1.5f, rect.w * motion->left, 1.5f}, color, opacity(motion->alpha * 0.58f));
        text_with_shadow(list, {rect.x + kBar + kPad, rect.y + (kMessageHeight - kLineHeight) * 0.5f, text_w, kLineHeight}, text, color, alpha);
        boxes.push_back(rest);
        y = rest.bottom() + kMessageGap;
    }
    return boxes;
}

} // namespace psynet_ui
