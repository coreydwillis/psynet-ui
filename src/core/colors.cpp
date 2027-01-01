#include "psynet_ui/colors.h"

namespace psynet_ui {

namespace {
struct Entry {
    Color color;
    const char* name;
    Rgba value;
};
constexpr Entry kEntries[] = {
    // 92%, so text stays readable over a white picture
    {Color::Panel, "panel", {11, 14, 26, 235}},
    {Color::Text, "text", {242, 247, 255, 255}},
    {Color::TextShadow, "text_shadow", {0, 0, 0, 184}},
    {Color::FrameRate, "frame_rate", {184, 204, 230, 255}},
    {Color::StatusOff, "status_off", {164, 180, 204, 255}},
    {Color::StatusConnecting, "status_connecting", {255, 200, 56, 255}},
    {Color::StatusConnected, "status_connected", {166, 255, 77, 255}},
    {Color::StatusProblem, "status_problem", {255, 96, 96, 255}},
    {Color::MessageInfo, "message_info", {242, 247, 255, 255}},
    {Color::MessageSuccess, "message_success", {98, 240, 255, 255}},
    {Color::MessageAlert, "message_alert", {255, 96, 96, 255}},
    {Color::MessageCelebrate, "message_celebrate", {255, 220, 72, 255}},
    {Color::MessageWhisper, "message_whisper", {224, 144, 255, 255}},
};
static_assert(sizeof(kEntries) / sizeof(kEntries[0]) == kColorCount, "Every color needs an entry");

constexpr bool in_order() {
    for (std::size_t i = 0; i < kColorCount; ++i) {
        if (static_cast<std::size_t>(kEntries[i].color) != i) return false;
    }
    return true;
}
static_assert(in_order(), "The entries follow the order of Color");
} // namespace

const char* color_name(Color color) {
    const auto i = static_cast<std::size_t>(color);
    return i < kColorCount ? kEntries[i].name : "unknown";
}

Rgba Palette::get(Color color, std::uint8_t alpha) const {
    const auto i = static_cast<std::size_t>(color);
    if (i >= kColorCount) return {};
    Rgba out = colors[i];
    out.a = static_cast<std::uint8_t>((out.a * alpha + 127) / 255);
    return out;
}

const Palette& stand_in_palette() {
    static const Palette palette = [] {
        Palette p;
        for (std::size_t i = 0; i < kColorCount; ++i) p.colors[i] = kEntries[i].value;
        return p;
    }();
    return palette;
}

} // namespace psynet_ui
