# Translations

How `psynet-ui` separates user-facing copy from core C++ code, reuses Psylaunch's string catalog schema, handles plurals and named placeholders, and validates translations in CI.

## File Format

Translation catalogs live under `strings/` and follow [`schemas/strings.schema.json`](../schemas/strings.schema.json), pinned verbatim from `coreydwillis/Psylaunch` at `v0.1.0` (commit `49f0c87`; see `schemas/psylaunch-pin.json` and `THIRD_PARTY.md`).

Each file has:

- `schemaVersion`: integer `1`.
- `locale`: BCP 47 tag matching `^[a-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$` (for example `en`, `de`, `de-AT`, `fr`, `qps-ploc`).
- `strings`: object mapping IDs (`^[a-z][a-z0-9_.]*$`) to either a non-empty string or an entry object `{ "text": "...", "keywords": [...], "comment": "..." }`.

Shipped catalogs:

- [`strings/en.strings.json`](../strings/en.strings.json) - built-in English source of truth, embedded into `psynet_ui::core` at build time by `tools/embed_strings.py`.
- [`strings/qps-ploc.strings.json`](../strings/qps-ploc.strings.json) - accented pseudolocale with ~35-50% expanded strings used by layout tests to catch clipping and overflow early.

## Writing and Capitalization Rules

- Keep strings in natural sentence or title case. Never bake ALL-CAPS shouting into `strings/en.strings.json` (short technical acronyms such as `FPS`, `LAN`, `HUD`, `IP`, `URL`, `UI`, and `ID` are allowed).
- Themes control uppercase styling with `typography.uppercase_labels` (boolean, default `false`). `apply_text_case()` performs UTF-8-aware uppercasing (including Latin-1, Latin Extended-A/B, Greek final sigma, and Cyrillic) before text measurement.
- Never build sentences from fragments and never inspect translated text to make logic decisions ([#8](https://github.com/coreydwillis/psynet-ui/issues/8)).
- Right-to-left (BiDi) layout is out of scope here; see [#6](https://github.com/coreydwillis/psynet-ui/issues/6) for text shaping notes.

## Named Placeholders and Plurals

- Templates use named `{placeholder}` tokens (for example `"{left} | {right}"` or `"{item}"`) so translators can reorder values freely.
- Substitution in `format_named_template()` is single-pass and non-recursive. Substituting a player name such as `"{other}"` will never re-expand another placeholder. Unmatched tokens such as `{pick}` and `{back}` in hint templates remain intact.
- Plural keys keep Psylaunch's schema unchanged by appending `.zero`, `.one`, `.few`, `.many`, or `.other` to a base ID (for example `roster.title.one` and `roster.title.other`).
- `StringCatalog::format_plural(base_id, count)` injects `{count}` automatically and picks the right category for `en`, `de`, `es`, `fr`, `pt`, `pl`, `ru`, `uk`, `sr`, `hr`, `bs`, `cs`, `sk`, `ja`, `zh`, `ko`, `vi`, `th`, and `id` (handling `0` and `INT64_MIN` safely).

## Loading, Overrides, and Live Switching

- By default, `StringCatalog` contains the embedded English catalog and defaults to `"en"`.
- `StringCatalog::with_system_locale()` detects the host locale from `LC_ALL`, `LC_MESSAGES`, `LANG`, or `std::locale("").name()`, normalized to BCP 47 (mapping `C`, `POSIX`, and invalid tags to `"en"`). On MSVC, environment variables are read via `_dupenv_s`.
- Games can load extra languages or override individual keys with `load_locale_json()`, `load_locale_file()`, or `set_string()`. Lookup walks the fallback chain from most specific to English (for example `de-AT -> de -> en`), preferring game overrides over built-in entries at each step.
- Calling `set_locale()` updates `OverlayHostBridge`, `build_overlay_draw_list()`, and `ScreenKeyboard` immediately without restarting the game.

## Server Error Codes

`server_error_string_id()` and `StringCatalog::server_error_text()` map `psynet-server` directory/relay codes (including raw `PSYRELAY1|CODE|...` lines) and client session errors to `server.error.*` IDs.

When `SessionSnapshot::failure_code` or `ActionStatus::error_code` is set, `OverlayHostBridge` displays the localized message for that code and ignores raw English `failure_reason` or `message` text. Unknown codes display `server.error.unknown` with a sanitized uppercase `[A-Z0-9_-]` code token (max 32 characters).

## CI Validation

`tools/check_strings.py` runs as part of `tools/check_repository.py` and in CI (including `python3 tools/check_strings.py --self-test`). It verifies:

1. Every `strings/*.strings.json` matches `schemas/strings.schema.json`.
2. `strings/en.strings.json` contains no ALL-CAPS shouting words outside the short acronym allowlist.
3. Bidirectional parity between `namespace str_id` constants in `include/psynet_ui/strings.h`, keys in `strings/en.strings.json`, and references in core headers/sources.
4. Matching key sets and `{placeholder}` sets across all `strings/*.strings.json` catalogs.
5. No hardcoded user-facing English string literals in core UI files (`src/core/layout.cpp`, `src/core/host_interface.cpp`, `src/core/screen_keyboard.cpp`, `include/psynet_ui/mode_hud_types.h`, and `include/psynet_ui/screen_keyboard.h`).

`tests/test_strings.cpp` also sweeps all core panels and modals with `strings/qps-ploc.strings.json` across `640x480` through `3840x2160`, UI scales `50%` to `200%`, both `TextMeasurer` defaults and `FontAtlas`, and both `uppercase_labels` values, checking that text stays inside its box/clip rect and truncated text ends with `"..."`.

## Related Articles

- [Architecture](architecture.md)
- [Fonts and UTF-8 Text](fonts.md)
- [Theming](theming.md)
- [Untrusted Text, Secrets, and Privacy](security-and-privacy.md)
