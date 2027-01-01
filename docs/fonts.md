# Fonts and UTF-8 Text

`psynet-ui` renders text from one bundled SIL Open Font License font using `stb_truetype` so glyphs, widths, and line breaks match on Windows, macOS, and Linux (32-bit and 64-bit).

## Bundled Font and Coverage

- **Font:** Liberation Mono 2.1.5 (Regular and Bold), licensed under SIL OFL 1.1 (`third_party/fonts/OFL-Liberation.txt`).
- **Source files:** `third_party/fonts/LiberationMono-Regular.ttf` (319,624 bytes) and `third_party/fonts/LiberationMono-Bold.ttf` (308,068 bytes).
- **Rasterizer:** `third_party/stb/stb_truetype.h` (pinned from `nothings/stb` commit `9f755b604db3492df2cbeb39bf84b81e3e3932e3`).

Coverage verified from the TTF `cmap` tables (2,371 codepoints in both Regular and Bold):

| Unicode block | Covered | Total |
| :--- | :---: | :---: |
| Basic Latin (`U+0020..U+007E`) | 95 | 95 |
| Latin-1 Supplement (`U+00A0..U+00FF`) | 96 | 96 |
| Latin Extended-A (`U+0100..U+017F`) | 128 | 128 |
| Latin Extended-B (`U+0180..U+024F`) | 207 | 208 |
| Greek and Coptic (`U+0370..U+03FF`) | 127 | 144 |
| Cyrillic (`U+0400..U+04FF`) | 256 | 256 |
| General Punctuation (`U+2000..U+206F`) | 47 | 112 |
| Currency Symbols (`U+20A0..U+20CF`) | 23 | 48 |
| Arrows (`U+2190..U+21FF`) | 8 | 112 |

Names such as `Zoë`, `Jürgen`, `Łukasz`, `Дмитрий`, and Greek letters render directly from the bundled font with distinct lowercase, uppercase, Regular, and Bold glyphs.

## Version 1 Script Scope

- **Bundled:** Latin (English, German, French, Polish, and related European scripts), Greek, and Cyrillic.
- **System fallback:** Chinese, Japanese, and Korean when a trusted system font is registered and present via `FontAtlas::register_default_system_font_dirs()` and `register_system_cjk_fallbacks()`.
- **Deferred:** Right-to-left (Arabic/Hebrew) bidirectional layout and complex shaping.

## Fallback Order

`FontAtlas` resolves every codepoint in order:

1. `ThemeFont`: Fonts registered by the game matching `ThemeTypography::fonts`.
2. `BundledFont`: Embedded Liberation Mono Regular and Bold (when built with `PSYNET_UI_BUNDLE_FONT=ON`).
3. `SystemFallback`: Fonts explicitly registered from trusted system font directories.
4. `MissingBox`: Procedural 1px hollow box for missing valid glyphs, and a distinct crossed box for `U+FFFD` replacement characters (invalid UTF-8 bytes).

## Cross-OS Metrics, Line Breaking, and Atlas Eviction

- Metrics (`advance_px`, `baseline_px`, `line_height_px`, kerning) are scaled in `int64_t` 1/64th-pixel units from integer font tables and divided by `64.0f` (exact in IEEE-754 binary floating point). The same text produces identical widths and line breaks across MSVC x86, MSVC x64, Linux 32-bit, Linux 64-bit, and macOS Apple Silicon.
- `wrap_text_utf8()` is shared by the core and backends: it normalizes `CRLF`/`CR` to `LF`, replaces invalid UTF-8 with `U+FFFD`, wraps on whitespace between words when possible, and splits overly long words cleanly on whole UTF-8 codepoint boundaries (advancing by at least one codepoint per line).
- `FontAtlas` packs alpha bitmaps at the real pixel size into a fixed-size shelf-packed texture buffer (default `512x512`, clamped to `[128, 2048]`). When the atlas fills up, it evicts the oldest half of cached entries by LRU tick, repacks surviving hot glyphs, and increments `atlas_generation()` and `eviction_count()`.

## Strict UTF-8 Handling

[`include/psynet_ui/font.h`](../include/psynet_ui/font.h) provides RFC 3629 strict UTF-8 helpers (`decode_utf8_next`, `encode_utf8`, `sanitize_utf8`, `decode_utf8_codepoints`, `utf8_prev_boundary`, `utf8_next_boundary`, `utf8_pop_codepoint`, `utf8_truncate_codepoints`). Overlong encodings, UTF-16 surrogates (`U+D800..U+DFFF`), values above `U+10FFFF`, stray continuation bytes, and truncated sequences advance by 1 byte and emit `U+FFFD`. `src/core/layout.cpp` delegates its `utf8_next()` helper to `decode_utf8_next()`.

## Font Trust Policy

`stb_truetype` explicitly warns against running it on untrusted font files. `FontAtlas` enforces:

- `FontSource::Untrusted` is always rejected in both `add_font_memory()` and `add_font_file()`.
- Never load font data from a network server, room metadata, or another player.
- `add_font_file()` rejects URL schemes (`http:`, `https:`, `ftp:`, `file:`), UNC/network paths (`\\`, `//`), parent traversal (`..`), and paths outside explicitly registered trusted directories (`add_trusted_game_dir()` for `GameAsset`, `add_trusted_system_dir()` for `SystemFont`).
- All inputs check maximum byte size, TrueType/OpenType/TTC magic headers, and `stbtt_InitFont()`.

## Building Without the Bundled Font

For games that want a smaller download (saving ~628 KiB of TTF data) and supply their own font or trusted system fonts:

```sh
cmake -S . -B build -DPSYNET_UI_BUNDLE_FONT=OFF
```

That compiles `src/core/bundled_font_stub.cpp`, where `has_bundled_font()` returns `false`. Games can still load fonts from trusted game or system directories via `FontAtlas::add_font_file()` or `add_font_memory()`.

## Related Articles

- [Architecture](architecture.md)
- [Theming](theming.md)
- [Third-Party Code](../THIRD_PARTY.md)
