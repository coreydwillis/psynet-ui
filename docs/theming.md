# Theming

Every color, font preference, spacing value and animation duration in `psynet-ui` comes from one backend-agnostic theme token schema, so every OS backend draws the same look.

## Files and Schema

- Schema: [`schemas/theme.schema.json`](../schemas/theme.schema.json) (`schemaVersion: 1`, JSON Schema Draft 2020-12)
- Built-in default: [`themes/default.theme.json`](../themes/default.theme.json) (mirrored in `src/core/theme_defaults.cpp`)
- High-contrast preset: [`themes/high-contrast.theme.json`](../themes/high-contrast.theme.json) (solid opaque surfaces, 7:1+ text/accent AAA contrast, thicker borders, and reduced motion)
- Colorblind-safe preset: [`themes/colorblind-safe.theme.json`](../themes/colorblind-safe.theme.json) (accents verified with Machado 2009 simulation and OKLab distance)
- Game theme example: [`examples/themes/skyline-sample.theme.json`](../examples/themes/skyline-sample.theme.json)
- Player override example: [`examples/themes/player-override.theme.json`](../examples/themes/player-override.theme.json)

`src/core/theme_defaults.cpp` is the only file in `include/` or `src/` allowed to contain raw color literals or fallback font family names. `tools/check_repository.py` enforces this in CI.

## Layered Override Order

Layers are merged in order, and later layers override only the keys they include:

1. **Built-in default** (`default_theme()` / `themes/default.theme.json`)
2. **Game theme file** shipped with the game so it matches its own palette
3. **Player override file** saved separately in user settings so game updates keep arriving

Use `resolve_theme(game_json, player_json)` or `resolve_theme_files(game_path, player_path)` to resolve all three layers. Use `serialize_player_overrides(base, player)` to save only the tokens a player changed.

Invalid files, unsupported `schemaVersion` values, files over 256 KiB, nesting deeper than 16 levels, wrong types, malformed hex strings or out-of-range numbers never crash or hide the overlay. Each bad value falls back to the layer below and records a `ThemeIssue` naming the layer and key.

## Token Reference

Colors use `#RRGGBB` or `#RRGGBBAA` uppercase or lowercase hex strings.

| Group | Tokens |
| :--- | :--- |
| Surfaces | `surface.panel`, `surface.card`, `surface.header`, `surface.input`, `surface.scrim`, `surface.row_alt` |
| Borders and selection | `border.default`, `border.subtle`, `border.focus`, `selection.fill`, `selection.indicator` |
| Text | `text.primary`, `text.secondary`, `text.disabled`, `text.on_accent` |
| Accents (`ModeHudAccent`) | `accent.lime`, `accent.red`, `accent.cyan`, `accent.gold`, `accent.header_tint` |
| Status | `status.good`, `status.warning`, `status.bad`, `status.neutral` |
| Messages (`MessageKind`) | `message.info`, `message.success`, `message.alert`, `message.celebrate`, `message.whisper` |

Non-color sections:

- **`typography`**: `fonts` (1 to 8 fallback family names), `base_size` (10 to 28), `line_height` (1.1 to 2.2), `weight_regular` (100 to 900), `weight_bold` (100 to 900), `scale` (0.75 to 2.0), `uppercase_labels` (boolean, default `false`; applies UTF-8-aware uppercasing to titles, tabs, section headers, pills, and message tags so catalogs stay natural case), `bold_text` (boolean, default `false`; requests bold rendering across overlay text runs)
- **`shape`**: `spacing` (2 to 24), `padding` (4 to 32), `corner_radius` (0 to 24), `border_width` (1 to 6), `accent_bar_width` (0 to 12)
- **`motion`**: `modal_enter_ms` (0 to 1000), `toast_enter_ms` (0 to 1000), `toast_exit_ms` (0 to 5000), `pulse_period_ms` (`0`, or `334` to `10000`; values in `(0, 334)` are rejected to keep flashing at or below 3 Hz). Setting durations to `0` disables animations for reduced motion.

## Contrast Validation (WCAG 2.1)

Because overlay panels are translucent over arbitrary game frames, `validate_theme_contrast()` and `tools/check_repository.py` composite each foreground token over its surface token against **both** solid black (`#000000`) and solid white (`#FFFFFF`):

- Text, accent, status, message and `text.on_accent` pairs require at least **4.5:1**.
- `border.default`, `border.focus` and `selection.indicator` require at least **3.0:1**.

The high-contrast preset is additionally validated by `validate_high_contrast_theme()` for opaque surfaces (`alpha == 255`), **7.0:1** AAA text/accent contrast, **4.5:1** border/focus contrast, `border_width >= 2.0`, and zero-duration motion.

The shipped default theme fixes two regressions found in Brain Tumbler's original hard-coded overlays:

- Alert red message text improved from ~3.4:1 over white (`#FF6161` on translucent dark card) to **6.83:1** (`#FF8A8AFF`).
- Card border improved from ~2.1:1 against its card (`#364862`) to **4.61:1** (`#6F8EB8FF`).

All shipped themes (`default`, `high-contrast`, `colorblind-safe`) and the `skyline-sample` example pass contrast validation in both C++ tests (`test_theme`) and `tools/check_repository.py`.

## In-Game Theme Settings

`ThemeSettingsController` (`include/psynet_ui/theme_settings.h`, `src/core/theme_settings.cpp`) provides the headless settings page and live side-by-side preview (`ThemePreviewOverlayState`) for players on keyboard, mouse, or controller:

- **Presets (`Theme` tab):** Game theme (`"game"`), Built-in default (`"default"`), High contrast (`"high_contrast"`), Colorblind safe (`"colorblind_safe"`), and any `extra_presets` shipped by the game.
- **Colors (`Colors` tab):** Panel background, panel opacity (`0%` to `100%`), card background, primary and secondary text, all four accents (`accent.lime`, `accent.red`, `accent.cyan`, `accent.gold`), and focus border. Each color row opens the color editor with Red/Green/Blue (and Alpha for surfaces) sliders, a hex entry field (`ScreenKeyboard` on controller, keyboard typing and paste on desktop), live WCAG 2.1 contrast ratio, and a one-click **Use nearest passing color** action (`find_nearest_passing_color()`).
- **Font and size (`Font and size` tab):** Picks from the bundled font, game-shipped fonts, and installed fonts (showing a live sample), UI scale (`50%` to `200%`), independent text size (`10` to `28`), text scale (`0.75` to `2.00`), uppercase label toggling, and bold text toggling.
- **Accessibility (`Accessibility` tab):** Configures reduced motion (`System` / `Off` / `On`), bold text, message duration (`5` to `60` seconds), confirmation mode (`Press twice` / `Hold`), and one-handed keyboard presets with live key help lines.
- **Manage (`Manage` tab):** Exports/imports theme JSON without `typography.fonts` (`export_theme_json()`, `import_theme_json()`, `export_theme_file()`, `import_theme_file()`), resets all settings to the game theme, or resets to the built-in default. Pressing `Extra` (`F` / controller north button) resets a single focused row.
- **Sparse persistence:** `save_to_host()` stores only the active preset (`psynet.ui.theme.preset`), sparse overrides (`psynet.ui.theme.overrides`, empty when matching the preset), non-default UI scale (`psynet.ui.scale`, empty at `100%`), and non-default accessibility keys (`psynet.ui.a11y.*`). When a game updates its shipped theme, `update_game_theme()` reapplies the player's sparse diff so updated tokens still arrive.
- **Safe recovery:** Any applied color or imported theme that makes `is_theme_unreadable()` true arms a 15-second revert countdown (`ConfirmRevert`) that requires releasing the confirm button before accepting. Players can also recover without seeing the menu by holding `Shift+F2` (or `LB+RB+L3+R3` / `LB+RB+Back` on controller) for 2 seconds at startup (`StartupThemeResetTracker`), or by deleting `psynet-theme-override.json`.

## Shared Ownership and Next Steps

- Coordinating final token names and ownership with [Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31).
- Bundled SIL OFL font rendering (`Liberation Mono 2.1.5` via `stb_truetype`) and shared UTF-8 line breaking are documented in [Fonts and UTF-8 Text](fonts.md) ([#6](https://github.com/coreydwillis/psynet-ui/issues/6)).
- In-game theme settings UI, live contrast feedback, 15-second unreadable-theme revert, and recovery controls landed in [#14](https://github.com/coreydwillis/psynet-ui/issues/14).
- Accessibility presets, reduced motion, 3 Hz flash cap, message duration, hold-to-confirm, screen-reader announcements, and one-handed presets landed in [#17](https://github.com/coreydwillis/psynet-ui/issues/17).

## Related Articles

- [Accessibility](accessibility.md)
- [Architecture](architecture.md)
- [Fonts and UTF-8 Text](fonts.md)
