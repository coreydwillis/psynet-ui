# Theming

Every color, font preference, spacing value and animation duration in `psynet-ui` comes from one backend-agnostic theme token schema, so every OS backend draws the same look.

## Files and Schema

- Schema: [`schemas/theme.schema.json`](../schemas/theme.schema.json) (`schemaVersion: 1`, JSON Schema Draft 2020-12)
- Built-in default: [`themes/default.theme.json`](../themes/default.theme.json) (mirrored in `src/core/theme_defaults.cpp`)
- High-contrast preset: [`themes/high-contrast.theme.json`](../themes/high-contrast.theme.json)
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

- **`typography`**: `fonts` (1 to 8 fallback family names), `base_size` (10 to 28), `line_height` (1.1 to 2.2), `weight_regular` (100 to 900), `weight_bold` (100 to 900), `scale` (0.75 to 2.0), `uppercase_labels` (boolean, default `false`; applies UTF-8-aware uppercasing to titles, tabs, section headers, pills, and message tags so catalogs stay natural case)
- **`shape`**: `spacing` (2 to 24), `padding` (4 to 32), `corner_radius` (0 to 24), `border_width` (1 to 6), `accent_bar_width` (0 to 12)
- **`motion`**: `modal_enter_ms` (0 to 1000), `toast_enter_ms` (0 to 1000), `toast_exit_ms` (0 to 5000), `pulse_period_ms` (0 to 10000). Setting durations to `0` disables animations for reduced motion.

## Contrast Validation (WCAG 2.1)

Because overlay panels are translucent over arbitrary game frames, `validate_theme_contrast()` and `tools/check_repository.py` composite each foreground token over its surface token against **both** solid black (`#000000`) and solid white (`#FFFFFF`):

- Text, accent, status, message and `text.on_accent` pairs require at least **4.5:1**.
- `border.default`, `border.focus` and `selection.indicator` require at least **3.0:1**.

The shipped default theme fixes two regressions found in Brain Tumbler's original hard-coded overlays:

- Alert red message text improved from ~3.4:1 over white (`#FF6161` on translucent dark card) to **6.83:1** (`#FF8A8AFF`).
- Card border improved from ~2.1:1 against its card (`#364862`) to **4.61:1** (`#6F8EB8FF`).

All shipped themes (`default`, `high-contrast`) and the `skyline-sample` example pass contrast validation in both C++ tests (`test_theme`) and `tools/check_repository.py`.

## Shared Ownership and Next Steps

- Coordinating final token names and ownership with [Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31).
- Bundled SIL OFL font rendering (`Liberation Mono 2.1.5` via `stb_truetype`) and shared UTF-8 line breaking are documented in [Fonts and UTF-8 Text](fonts.md) ([#6](https://github.com/coreydwillis/psynet-ui/issues/6)).
- In-game theme settings UI with live contrast feedback and reset-to-game/default controls is tracked in [#14](https://github.com/coreydwillis/psynet-ui/issues/14).

## Related Articles

- [Architecture](architecture.md)
- [Fonts and UTF-8 Text](fonts.md)
