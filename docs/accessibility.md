# Accessibility

`psynet-ui` builds readability, colorblind safety, motion reduction, confirmation pacing, screen-reader text output, and one-handed keyboard controls directly into the headless core (`include/psynet_ui/accessibility.h`, `src/core/accessibility.cpp`). Games and backends inherit these behaviors automatically without per-OS special cases.

## High-Contrast AAA Preset

The built-in `high_contrast_theme()` and [`themes/high-contrast.theme.json`](../themes/high-contrast.theme.json) satisfy `validate_high_contrast_theme()` in both C++ tests and `tools/check_repository.py`:

- Solid opaque surfaces (`alpha == 255`) on `surface.panel`, `surface.card`, `surface.header`, and `surface.input` so busy game scenes cannot bleed behind text.
- **7.0:1+ AAA contrast** across all text, accent, status, and message pairs (`text.primary`/`surface.panel` = **21.00:1**, `text.secondary`/`surface.card` = **17.84:1**, `accent.lime` = **17.50:1**, `accent.cyan` = **15.60:1**, `accent.gold` = **16.50:1**, `accent.red` = **9.92:1**).
- **4.5:1+ contrast** on borders and focus indicators (`border.focus`/`surface.panel` = **16.57:1**), with `border_width >= 2.0` and an extra `BorderFocus` outline ring drawn around the active tab and selected row when `FrameAccessibilityOptions::high_visibility_focus` is enabled.
- All motion durations set to `0` ms.

## Non-Color Cues and Grayscale Check

Color is never the sole indicator of state:

- Message kinds pair color with text tags (`[i]`, `[+]`, `[!]`, `[*]`, `[Chat]`, `[W]`, `[<>]`, `[Ev]`).
- Connection states (`Connected`, `Connecting`, `Problem`, `Off`) draw distinct marker shapes on the status line.
- Radar blips distinguish teammates, seekers, objectives, and pings by shape as well as color.
- Menu rows render status pills for active values (`On` / `Off`), confirmations, risky actions (`[!]` for `row.risky` or `MenuRowTone::Danger`), and disabled rows (`Unavailable`).
- `color_to_grayscale_luma()` computes Rec. 709 luminance to check contrast in grayscale.

## Colorblindness Audit and Preset

`simulate_color_blindness()` applies Machado, Oliveira, and Fernandes (2009) severity 1.0 linear-RGB matrices for protanopia, deuteranopia, and tritanopia. `check_accent_color_blindness()` checks all 6 pairs among `accent.lime`, `accent.red`, `accent.cyan`, and `accent.gold` using OKLab Euclidean distance (`kMinColorBlindnessDeltaE = 0.095`).

| Theme | Normal min dE | Protanopia min dE | Deuteranopia min dE | Tritanopia min dE |
| :--- | :---: | :---: | :---: | :---: |
| `default.theme.json` | 0.147 (`lime`/`gold`) | 0.075 (`lime`/`gold`) | 0.026 (`lime`/`gold`) | 0.087 (`lime`/`cyan`) |
| `colorblind-safe.theme.json` | **0.198** (`lime`/`gold`) | **0.103** (`lime`/`gold`) | **0.108** (`lime`/`red`) | **0.146** (`lime`/`cyan`) |

The shipped [`themes/colorblind-safe.theme.json`](../themes/colorblind-safe.theme.json) preset (`colorblind_safe_theme()`) passes both WCAG 2.1 contrast validation and the `>= 0.095` OKLab separation gate across all three simulated color-vision deficiencies. `tools/check_repository.py` enforces this in CI.

## Reduced Motion and 3 Hz Flash Cap

`AccessibilitySettings::reduced_motion` supports `System`, `Off`, and `On`:

- When set to `On` (or `System` with `system_reduced_motion = true`), `apply_accessibility_to_theme()` zeroes all motion durations, and `layout.cpp` disables toast fade/slide, radar pulsing, status pulsing, and chat caret blinking so frames rendered at different timestamps produce identical draw lists.
- `detect_system_reduced_motion_env()` reads `PSYNET_UI_REDUCED_MOTION` (truthy) or `GTK_ENABLE_ANIMATIONS` (falsy) as a headless default. Games can pass OS queries directly via `ThemeSettingsController::set_system_reduced_motion()`:
  - **Windows:** `SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, ...)` or `UISettings.AnimationsEnabled`.
  - **macOS:** `NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion`.
  - **Linux:** desktop portal `org.freedesktop.appearance` / `enable-animations` or `GTK_ENABLE_ANIMATIONS`.
- Flashing is capped at or below **3 Hz** everywhere: `kMinSafePulsePeriodMs = 334.0f` (`1000 / 334 = 2.994 Hz`). Theme JSON loading rejects `motion.pulse_period_ms` values in `(0, 334)` with a `ThemeIssue`, and `layout.cpp` clamps any direct runtime value below `334.0f` (other than `0`).

## Message Duration and Recent Messages

- Players can choose `5`, `10` (default), `15`, `20`, `30`, or `60` seconds in the **Accessibility** tab (`psynet.ui.a11y.message_duration`).
- `HudController::set_message_duration_sec()` applies that duration uniformly to snapshot toasts, local toasts, and player messages.
- `HudController` keeps up to `kMaxRecentMessages` (`64`) recent messages even after they expire from the screen. Games can expose `HudController::build_recent_messages_page()` or enable `QuickMenuOptions::include_recent_messages_row` to let players review them newest-first in `QuickMenuView::RecentMessages`.

## Bold and Large Text

- `typography.bold_text` (boolean, default `false`) and `FrameAccessibilityOptions::bold_text` request bold text runs across the overlay without modifying catalogs.
- `FrameAccessibilityOptions::text_scale` is clamped to `[0.75, 2.0]` (replacing non-finite values with `1.0`) by `sanitize_overlay_frame()`. It scales text sizes inside fixed panel widths (`mode_card`, `radar`, `chat`, and `quick_menu`) so larger text stays legible without shifting HUD layout bounds.

## Confirmation Modes

Destructive and risky actions support two confirmation styles via `QuickMenuOptions::confirm_mode`:

- **`ConfirmMode::PressTwice` (default):** First press arms the row; the button must be released for at least one frame before a second press confirms and dispatches.
- **`ConfirmMode::Hold`:** Holding `Pick`/`Confirm` for `confirm_hold_sec` (default `0.75s`) fills the confirmation prompt and dispatches with `confirmed = true`. Releasing early or moving focus cancels without dispatching.

Both modes work identically in shared tabs and in `PlayerActions`.

## Screen-Reader Announcer

`AccessibilityAnnouncer` is a bounded (`kMaxAnnouncements = 64`) plain-text queue sanitized with `sanitize_untrusted_message()`. Games drain it each frame (`announcer.drain()`) and forward entries to platform TTS or screen-reader APIs (for example UI Automation, VoiceOver, or Speech Dispatcher):

- `AnnouncementPriority::Assertive` is used for `MessageKind::Alert` messages and confirmation prompts.
- `AnnouncementPriority::Polite` is used for focus changes, status updates, notices, and regular messages.
- Helpers: `describe_menu_row_plain_text()`, `describe_toast_plain_text()`, `describe_radial_item_plain_text()`, and `describe_frame_focus_plain_text()` all localize through `StringCatalog`.

## One-Handed Keyboard Presets

`make_one_handed_bindings()` remaps keyboard navigation and panel actions while preserving default gamepad and mouse bindings:

- **`Standard`:** Default dual-hand keyboard layout.
- **`LeftHandKeyboard`:** `WASD` movement, `E`/`Space` pick/confirm, `Q`/`Esc` back, `R` extra, `F` secondary, `Z`/`C` tabs, `Tab` roster, `T` chat, `G` invite, `` ` ``/`F2` quick menu.
- **`RightHandKeyboard`:** Arrow movement, `Enter`/`/` pick/confirm, `Backspace`/`Esc` back, `.` extra, `,` secondary, `[`/`]` tabs, `'` roster, `;` chat, `=` invite, `\`/`F2` quick menu.

`build_one_handed_help_lines()` generates four localized hint lines straight from the active `InputBindings` so help text always matches the player's actual keys.

## Related Articles

- [Theming](theming.md)
- [Input, Hints, and Controller Keyboard](input.md)
- [Quick Menu and Rules Viewer](quick-menu-and-rules.md)
- [Architecture](architecture.md)
