#include "psynet_ui/font.h"

namespace psynet_ui {

bool has_bundled_font() noexcept { return false; }

FontBytes bundled_font_regular() noexcept { return FontBytes{}; }

FontBytes bundled_font_bold() noexcept { return FontBytes{}; }

const char* bundled_font_name() noexcept { return ""; }

} // namespace psynet_ui
