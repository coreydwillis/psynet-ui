#include "psynet_ui/theme.h"

// Single source of truth for built-in default colors and fallback font names inside psynet_ui::core.
// Mirrors themes/default.theme.json and themes/high-contrast.theme.json (verified by test_theme).

namespace psynet_ui {

Theme default_theme() {
    Theme t;
    t.schema_version = kThemeSchemaVersion;
    t.name = "PsyNet Default";
    t.description = "Default cross-platform overlay palette with WCAG AA contrast verified over black and white frames.";

    t.set_color(ColorToken::SurfacePanel, Color{0x0B, 0x0E, 0x1A, 0xE8});
    t.set_color(ColorToken::SurfaceCard, Color{0x0B, 0x0E, 0x1A, 0xE8});
    t.set_color(ColorToken::SurfaceHeader, Color{0x14, 0x1D, 0x30, 0xF0});
    t.set_color(ColorToken::SurfaceInput, Color{0x12, 0x1A, 0x2E, 0xF2});
    t.set_color(ColorToken::SurfaceScrim, Color{0x05, 0x08, 0x0F, 0x61});
    t.set_color(ColorToken::SurfaceRowAlt, Color{0xFF, 0xFF, 0xFF, 0x0A});

    t.set_color(ColorToken::BorderDefault, Color{0x6F, 0x8E, 0xB8, 0xFF});
    t.set_color(ColorToken::BorderSubtle, Color{0x49, 0x61, 0x80, 0x80});
    t.set_color(ColorToken::BorderFocus, Color{0x78, 0xE8, 0xFF, 0xFF});
    t.set_color(ColorToken::SelectionFill, Color{0x1E, 0x31, 0x4A, 0xF2});
    t.set_color(ColorToken::SelectionIndicator, Color{0xA6, 0xFF, 0x4D, 0xFF});

    t.set_color(ColorToken::TextPrimary, Color{0xF2, 0xF7, 0xFF, 0xFF});
    t.set_color(ColorToken::TextSecondary, Color{0xB4, 0xCC, 0xE4, 0xFF});
    t.set_color(ColorToken::TextDisabled, Color{0x8C, 0xA4, 0xBD, 0xFF});
    t.set_color(ColorToken::TextOnAccent, Color{0x0B, 0x0E, 0x1A, 0xFF});

    t.set_color(ColorToken::AccentLime, Color{0xA6, 0xFF, 0x4D, 0xFF});
    t.set_color(ColorToken::AccentRed, Color{0xFF, 0x88, 0x88, 0xFF});
    t.set_color(ColorToken::AccentCyan, Color{0x4C, 0xE8, 0xFF, 0xFF});
    t.set_color(ColorToken::AccentGold, Color{0xFF, 0xD4, 0x3E, 0xFF});
    t.set_color(ColorToken::AccentHeaderTint, Color{0xA6, 0xFF, 0x4D, 0x2E});

    t.set_color(ColorToken::StatusGood, Color{0x8C, 0xFF, 0x70, 0xFF});
    t.set_color(ColorToken::StatusWarning, Color{0xFF, 0xD4, 0x4C, 0xFF});
    t.set_color(ColorToken::StatusBad, Color{0xFF, 0x88, 0x88, 0xFF});
    t.set_color(ColorToken::StatusNeutral, Color{0xB4, 0xCC, 0xE4, 0xFF});

    t.set_color(ColorToken::MessageInfo, Color{0x6A, 0xEB, 0xFF, 0xFF});
    t.set_color(ColorToken::MessageSuccess, Color{0x96, 0xFF, 0x78, 0xFF});
    t.set_color(ColorToken::MessageAlert, Color{0xFF, 0x8A, 0x8A, 0xFF});
    t.set_color(ColorToken::MessageCelebrate, Color{0xFF, 0xDC, 0x52, 0xFF});
    t.set_color(ColorToken::MessageWhisper, Color{0xDF, 0xA6, 0xFF, 0xFF});

    t.typography.fonts = {"psynet-bundled", "DejaVu Sans Mono", "Consolas", "Menlo", "monospace"};
    t.typography.base_size = 14.0f;
    t.typography.line_height = 1.4f;
    t.typography.weight_regular = 400;
    t.typography.weight_bold = 700;
    t.typography.scale = 1.0f;

    t.shape.spacing = 8.0f;
    t.shape.padding = 10.0f;
    t.shape.corner_radius = 4.0f;
    t.shape.border_width = 1.0f;
    t.shape.accent_bar_width = 3.5f;

    t.motion.modal_enter_ms = 120.0f;
    t.motion.toast_enter_ms = 200.0f;
    t.motion.toast_exit_ms = 1250.0f;
    t.motion.pulse_period_ms = 1256.0f;
    return t;
}

Theme high_contrast_theme() {
    Theme t;
    t.schema_version = kThemeSchemaVersion;
    t.name = "High Contrast";
    t.description = "High-contrast theme preset with solid opaque panels, 7:1 text contrast, crisp borders, yellow focus indicators and reduced motion.";

    t.set_color(ColorToken::SurfacePanel, Color{0x00, 0x00, 0x00, 0xFF});
    t.set_color(ColorToken::SurfaceCard, Color{0x00, 0x00, 0x00, 0xFF});
    t.set_color(ColorToken::SurfaceHeader, Color{0x0D, 0x11, 0x17, 0xFF});
    t.set_color(ColorToken::SurfaceInput, Color{0x00, 0x00, 0x00, 0xFF});
    t.set_color(ColorToken::SurfaceScrim, Color{0x00, 0x00, 0x00, 0xA8});
    t.set_color(ColorToken::SurfaceRowAlt, Color{0xFF, 0xFF, 0xFF, 0x14});

    t.set_color(ColorToken::BorderDefault, Color{0xD6, 0xE4, 0xFF, 0xFF});
    t.set_color(ColorToken::BorderSubtle, Color{0xA3, 0xB8, 0xD8, 0xB3});
    t.set_color(ColorToken::BorderFocus, Color{0xFF, 0xE6, 0x00, 0xFF});
    t.set_color(ColorToken::SelectionFill, Color{0x19, 0x33, 0x5C, 0xFF});
    t.set_color(ColorToken::SelectionIndicator, Color{0xFF, 0xE6, 0x00, 0xFF});

    t.set_color(ColorToken::TextPrimary, Color{0xFF, 0xFF, 0xFF, 0xFF});
    t.set_color(ColorToken::TextSecondary, Color{0xE0, 0xEE, 0xFF, 0xFF});
    t.set_color(ColorToken::TextDisabled, Color{0xC0, 0xD0, 0xE4, 0xFF});
    t.set_color(ColorToken::TextOnAccent, Color{0x00, 0x00, 0x00, 0xFF});

    t.set_color(ColorToken::AccentLime, Color{0xB8, 0xFF, 0x5C, 0xFF});
    t.set_color(ColorToken::AccentRed, Color{0xFF, 0x94, 0x94, 0xFF});
    t.set_color(ColorToken::AccentCyan, Color{0x70, 0xF0, 0xFF, 0xFF});
    t.set_color(ColorToken::AccentGold, Color{0xFF, 0xE4, 0x5C, 0xFF});
    t.set_color(ColorToken::AccentHeaderTint, Color{0xFF, 0xE6, 0x00, 0x2E});

    t.set_color(ColorToken::StatusGood, Color{0xA6, 0xFF, 0x6E, 0xFF});
    t.set_color(ColorToken::StatusWarning, Color{0xFF, 0xE4, 0x5C, 0xFF});
    t.set_color(ColorToken::StatusBad, Color{0xFF, 0x94, 0x94, 0xFF});
    t.set_color(ColorToken::StatusNeutral, Color{0xE0, 0xEE, 0xFF, 0xFF});

    t.set_color(ColorToken::MessageInfo, Color{0x7C, 0xF2, 0xFF, 0xFF});
    t.set_color(ColorToken::MessageSuccess, Color{0xA6, 0xFF, 0x6E, 0xFF});
    t.set_color(ColorToken::MessageAlert, Color{0xFF, 0x94, 0x94, 0xFF});
    t.set_color(ColorToken::MessageCelebrate, Color{0xFF, 0xE4, 0x5C, 0xFF});
    t.set_color(ColorToken::MessageWhisper, Color{0xEA, 0xB8, 0xFF, 0xFF});

    t.typography.fonts = {"psynet-bundled", "DejaVu Sans Mono", "Consolas", "Menlo", "monospace"};
    t.typography.base_size = 14.0f;
    t.typography.line_height = 1.45f;
    t.typography.weight_regular = 400;
    t.typography.weight_bold = 700;
    t.typography.scale = 1.0f;

    t.shape.spacing = 8.0f;
    t.shape.padding = 10.0f;
    t.shape.corner_radius = 2.0f;
    t.shape.border_width = 2.0f;
    t.shape.accent_bar_width = 4.0f;

    t.motion.modal_enter_ms = 0.0f;
    t.motion.toast_enter_ms = 0.0f;
    t.motion.toast_exit_ms = 0.0f;
    t.motion.pulse_period_ms = 0.0f;
    return t;
}

Theme colorblind_safe_theme() {
    Theme t = default_theme();
    t.name = "Colorblind Safe";
    t.description = "Colorblind-safe theme preset with accents verified for protanopia, deuteranopia and tritanopia.";

    t.set_color(ColorToken::SurfacePanel, Color{0x0B, 0x0E, 0x1A, 0xF2});
    t.set_color(ColorToken::SurfaceCard, Color{0x0B, 0x0E, 0x1A, 0xF2});
    t.set_color(ColorToken::SurfaceHeader, Color{0x14, 0x1D, 0x30, 0xF5});
    t.set_color(ColorToken::SurfaceInput, Color{0x12, 0x1A, 0x2E, 0xF5});
    t.set_color(ColorToken::BorderFocus, Color{0x52, 0x9A, 0xFF, 0xFF});
    t.set_color(ColorToken::SelectionIndicator, Color{0xFF, 0xEA, 0x4D, 0xFF});

    t.set_color(ColorToken::AccentLime, Color{0x33, 0xE6, 0x99, 0xFF});
    t.set_color(ColorToken::AccentRed, Color{0xFF, 0x5E, 0x8E, 0xFF});
    t.set_color(ColorToken::AccentCyan, Color{0x52, 0x9A, 0xFF, 0xFF});
    t.set_color(ColorToken::AccentGold, Color{0xFF, 0xEA, 0x4D, 0xFF});
    t.set_color(ColorToken::AccentHeaderTint, Color{0x52, 0x9A, 0xFF, 0x2E});

    t.set_color(ColorToken::StatusGood, Color{0x33, 0xE6, 0x99, 0xFF});
    t.set_color(ColorToken::StatusWarning, Color{0xFF, 0xEA, 0x4D, 0xFF});
    t.set_color(ColorToken::StatusBad, Color{0xFF, 0x5E, 0x8E, 0xFF});

    t.set_color(ColorToken::MessageInfo, Color{0x52, 0x9A, 0xFF, 0xFF});
    t.set_color(ColorToken::MessageSuccess, Color{0x33, 0xE6, 0x99, 0xFF});
    t.set_color(ColorToken::MessageAlert, Color{0xFF, 0x5E, 0x8E, 0xFF});
    t.set_color(ColorToken::MessageCelebrate, Color{0xFF, 0xEA, 0x4D, 0xFF});
    return t;
}

} // namespace psynet_ui
