# Untrusted Text, Secrets, and Privacy

All text coming from servers, room listings, other players, and external invite links is treated as untrusted by [`include/psynet_ui/untrusted.h`](../include/psynet_ui/untrusted.h) and [`src/core/untrusted.cpp`](../src/core/untrusted.cpp).

## Text Sanitization

`sanitize_untrusted_text()` cleans strings before layout:

- Validates UTF-8 strictly via `decode_utf8_next()` (invalid bytes become visible `U+FFFD`).
- Strips C0 and C1 control characters (`U+0000..U+001F`, `U+007F..U+009F`) and normalizes tabs to spaces.
- Strips line breaks unless explicitly enabled.
- Strips bidirectional override and isolate controls (`U+061C`, `U+200E..U+200F`, `U+202A..U+202E`, `U+2066..U+2069`).
- Strips zero-width and invisible spoofing characters (`U+00AD`, `U+034F`, `U+180E`, `U+200B..U+200D`, `U+2060..U+2064`, `U+FEFF`) in names, room names, and rule text.
- Drops orphan leading combining marks and caps stacked combining marks to 2 per base character.
- Caps lengths on whole UTF-8 codepoint boundaries (`32` for player names, `64` for room names, `128` for rule text, `256` for messages).
- Never interprets markup, `{action}` hint tokens, or theme tokens from untrusted text. A player named `{pick}` renders literally as `{pick}`.

`build_overlay_draw_list()` runs `sanitize_overlay_frame()` before laying out any panel or HUD element.

## List Caps and Numeric Validation

| Category | Limit / Rule |
| :--- | :--- |
| Rooms / modes / worlds / characters / save slots | `64` (`kMaxRooms`) |
| Players | `64` (`kMaxPlayers`); negative counts become `0`, and `players` never exceeds `max_players` when set |
| Rules / commands | `128` (`kMaxRules`, `kMaxCommands`) |
| Messages / toasts / chat history | `100` (`kMaxMessages`), keeping the newest entries |
| Radar blips | `64` (`kMaxRadarBlips`); blips with `NaN`/`Inf` positions are dropped, others clamped to `[-1, 1]` |
| Scoreboard lines / menu rows per tab | `64` (`kMaxScoreboardLines`, `kMaxMenuRowsPerTab`) |
| Menu tabs / safe zones | `16` (`kMaxMenuTabs`) / `32` (`kMaxSafeZones`) |
| Ping | `< 0` becomes `-1` (unknown); capped at `9999` ms (`kMaxPingMs`) |
| FPS | Clamped to `[0, 9999]` (`kMaxFps`) |

## Link Opening and Invite Parsing

- `try_open_trusted_link()` refuses every origin except `LinkOrigin::TrustedGameAction`, and requires a clean `https://` URL (no controls or whitespace, length at most `1024`). Links from chat, room names, player names, rules, or invites are never opened.
- `parse_invite()` handles plain room codes (`SKY-482`), `CODE@host[:port]`, `<scheme>://host[:port]/CODE[#FINGERPRINT]`, and direct addresses (`host:port` or `[ipv6]:port`). It enforces `kMaxInviteBytes` (`512`), rejects control characters, whitespace, leading flag prefixes (`-`), query strings (`?`), bad ports, and unsafe schemes (`javascript:`, `file:`, `data:`).

## Secrets and Streamer Privacy

- `SecretTextField` is move-only, masks its `display_for_draw_list()` output to `'*'` per UTF-8 codepoint, refuses clipboard copy unless `explicit_user_action` is `true`, and overwrites its storage with `secure_wipe()` (via `volatile unsigned char*`) on `clear()`, `close()`, and destruction.
- In `src/core/layout.cpp`, `ChatOverlayState::mask_input` masks by UTF-8 codepoint count, and commands starting with `/pass ` or `/password ` mask the argument and hide ghost autocomplete text so passwords never appear in the draw list.
- `PrivacyOptions` (`hide_room_codes`, `hide_direct_addresses`) and `OverlayFrameState::hide_room_codes` replace room codes (`ROOM: ****`) and direct addresses (`[hidden address]`) for streamers.
- `redact_for_bug_report()` uses deterministic linear scanners (no backtracking regexes) to scrub explicit passwords, room codes, invites, `/pass`/`/password` arguments, key/value secrets (`password=`, `secret=`, `token=`, `room_code=`), invite URIs, `CODE@host:port`, `ROOM: <code>`, IPv4 addresses, and IPv6 addresses.

## Sanitizers and Continuous Fuzzing

- Enable AddressSanitizer and UndefinedBehaviorSanitizer with `-DPSYNET_UI_SANITIZERS=ON` (GCC/Clang).
- `tests/fuzz_parsers.cpp` (`psynet_ui_fuzz_parsers`) fuzzes the text sanitizer, bug-report redactor, invite parser, theme JSON loader, overlay manifest parser, and session/status file parsers.
- `ctest` runs a fast 2,000-iteration smoke pass (`test_fuzz_parsers`), PR CI runs a 15-second ASan + UBSan fuzz campaign (`Linux ASan + UBSan` in `.github/workflows/test.yml`), and `.github/workflows/fuzz-weekly.yml` runs a 180-second weekly campaign.

## Related Articles

- [Security Policy](../SECURITY.md)
- [Architecture](architecture.md)
- [Fonts and UTF-8 Text](fonts.md)
- [Manifest and Session](manifest-and-session.md)
