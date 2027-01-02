# Notes for Agents

What agents have learned while working on psynet-ui, so the next one doesn't have to find it again. Last updated on 2027-01-01.

Issues and pull requests have the current state. Where this page disagrees with them, they're right.

## Before You Start

1. Read [Project Guidance](../AGENTS.md) and [Architecture](architecture.md).
2. Read the issue's labels and comments, and the open pull requests, right before you begin. The draw list was built twice because this was checked too early.
3. If someone else has the work, test their version and comment on it. Don't open a second pull request.

## Where the Work Is

| Work | Where | State on 2026-12-31 |
| :--- | :--- | :--- |
| Build, docs and CI | [#27](https://github.com/coreydwillis/psynet-ui/pull/27) | Merged |
| Headers moved from Brain Tumbler | [#28](https://github.com/coreydwillis/psynet-ui/pull/28) | Merged |
| Draw list, themes, panels and sample pictures | [#29](https://github.com/coreydwillis/psynet-ui/pull/29), by Antigravity | Merged (`33af30a`) |
| Structured message/status/row kinds and host interface (`#3`, `#8`) | [#31](https://github.com/coreydwillis/psynet-ui/pull/31), by Antigravity | Merged (`9445f0e`) |
| Overlay manifest, pinned `hosting-options.json`, provisional session/status files (`#4`) | [#32](https://github.com/coreydwillis/psynet-ui/pull/32), by Antigravity | Merged (`1104401`) |
| Input actions, `InputGate`, device hints, and multi-page controller keyboard (`#7`) | [#33](https://github.com/coreydwillis/psynet-ui/pull/33), by Antigravity | Merged (`1f00564`) |
| Stable C ABI (`c_api.h`) and header-only C++17 wrapper (`c_api_cpp.h`) (`#10`) | [#34](https://github.com/coreydwillis/psynet-ui/pull/34), by Antigravity | Merged (`3878c6c`) |
| Bundled Liberation Mono font (`stb_truetype`), strict UTF-8, LRU atlas (`#6`) | [#35](https://github.com/coreydwillis/psynet-ui/pull/35), by Antigravity | Merged (`652f7cb`) |
| Untrusted text sanitizer, invite parser, secrets, privacy, and fuzzing (`#15`) | [#36](https://github.com/coreydwillis/psynet-ui/pull/36), by Antigravity | Merged (`23cdb2b`) |
| Translated string catalog, Psylaunch `strings.schema.json`, `qps-ploc`, and CI string guard (`#16`) | [#37](https://github.com/coreydwillis/psynet-ui/pull/37), by Antigravity | Merged (`b602896`) |
| Quick menu, player list/actions, 4-tab rules viewer, and non-interactive rules pop-up (`#12`) | [#38](https://github.com/coreydwillis/psynet-ui/pull/38), by Antigravity | Merged (`dc6bf8f`) |
| Single-player overlay preset, `CustomHudPanel`, and reusable `RadialWheelController` (`#39`) | [#40](https://github.com/coreydwillis/psynet-ui/pull/40), by Antigravity | Merged (`be79706`) |
| Chat console, slash command registry, `HudController`, safe-zone/overlap fixes, and 50%/200% goldens (`#13`) | [#41](https://github.com/coreydwillis/psynet-ui/pull/41), by Antigravity | Merged (`92325ef`) |
| Theme settings controller, live preview, contrast suggestions, 15s revert, startup reset, and font-free import/export (`#14`) | [#42](https://github.com/coreydwillis/psynet-ui/pull/42), by Antigravity | Merged (`4d879f7`) |
| Accessibility presets, CVD simulation, reduced motion, 3 Hz flash cap, message duration, hold-to-confirm, announcer, and one-handed presets (`#17`) | [#43](https://github.com/coreydwillis/psynet-ui/pull/43), by Antigravity | Merged (`e428444`) |
| PsyNet client split, `#44` directory issue, shared `psynet_protocol.json` fixture, and `parse_invite` scheme allowlist (`#9`) | [#45](https://github.com/coreydwillis/psynet-ui/pull/45), [Psylaunch#59](https://github.com/coreydwillis/Psylaunch/pull/59), [psynet-server#66](https://github.com/coreydwillis/psynet-server/pull/66), by Antigravity | Merged (`9bb1ed1`, `fec96d4`, `890de7c`) |
| Join browser, Join by Code, Room Details, Password Prompt, Server Picker, and Discard Guard (`#11` part 1) | [#46](https://github.com/coreydwillis/psynet-ui/pull/46), by Antigravity | Merged (`fe5ce20`) |
| Host Quick/Advanced/Modes/Worlds/Rules/Save Slots, Profile, and searchable dock-left Characters (`#11` part 2) | [#47](https://github.com/coreydwillis/psynet-ui/pull/47), by Antigravity | Merged (`2d22793`) |
| Optional `psynet_directory` library (`LIST3`, `LOOKUP3`, `PING`, `MENU`, C ABI, v2.9.0 contract tests) (`#44`) | [#48](https://github.com/coreydwillis/psynet-ui/pull/48), by Antigravity | Merged (`64ac95e`) |
| OpenGL 2.1 batched DrawList backend (`#18`) | [#49](https://github.com/coreydwillis/psynet-ui/pull/49), by Antigravity | Merged (`ac3e961`); open for `#25` in-game check |
| Textured triangle handoff for Metal/Vulkan (`#20`) | [#50](https://github.com/coreydwillis/psynet-ui/pull/50), by Antigravity | Merged (`2b14719`); open for `#23` showcase |
| Direct3D 9 backend, parity CI gate, and perf/memory/thread rules (`#19`, `#21`, `#22`) | [#51](https://github.com/coreydwillis/psynet-ui/pull/51), by Antigravity | Merged (`b190ad9`); `#22` closed |
| Release workflow, compatibility docs, and headless showcase (`#23`, `#24`) | Branch `feat/phase4-releases-showcase`, by Antigravity | In progress |
| A smaller draw list, for the status line and messages | Branch [`core/draw-list`](https://github.com/coreydwillis/psynet-ui/tree/core/draw-list) | No pull request. Its tests pass in CI on Windows, Linux and macOS. For reuse only, don't merge it |

## Findings Carried Forward from #29

Tested at `d13f526`. The details are in [this comment](https://github.com/coreydwillis/psynet-ui/pull/29#issuecomment-8270670403).

| Problem | What `core/draw-list` has for it |
| :--- | :--- |
| The status line and messages ignore safe zones at the top left | Resolved in `#13` via `shift_below_obstacles()` in `src/core/layout.cpp` |
| There are 3 golden draw lists, and [#2](https://github.com/coreydwillis/psynet-ui/issues/2) asks for 18 for each panel | 4 new 50%/200% HUD+chat goldens added in `#13`; full 18-per-panel matrix remains open |
| Invalid UTF-8 goes into the readable text unchanged | `quoted()` in `src/core/draw_list.cpp`, and `next_character()` in `src/core/text.cpp` |
| A frame rate above 999 shows as 999 | Resolved in `#13`: `layout.cpp` reserves 3-digit width and prints up to `kMaxFps` (`9999`) |

Both versions add `draw_list.h` and `draw_list.cpp` with different types, so copy the ideas and tests, not the files.

To change the golden files on that branch, run `test_status_messages --update` and check the difference.

## Decisions

- **Messages have a kind that the game sets.** Never guess it from the text. "Sam: I am shopping" isn't someone joining, and names and translations break any guess ([#8](https://github.com/coreydwillis/psynet-ui/issues/8)).
- **Time is an input.** Layout and session validation never read a clock, so the same input gives the same output.
- **Layout only asks a font for widths.** The font and colors on `core/draw-list` are stand-ins for [#6](https://github.com/coreydwillis/psynet-ui/issues/6) and [#5](https://github.com/coreydwillis/psynet-ui/issues/5).
- **`RadarBlip` leaves `dist_meters` out of its comparison on purpose.** In Brain Tumbler nothing draws it. It only builds the radar's text, which is compared.
- **Hosting options reuse Psylaunch's schema verbatim.** All 5 pinned files (`schemas/hosting-options.schema.json`, two example fixtures, `schemas/strings.schema.json`, and `tests/fixtures/psynet_protocol.json`) are pinned from `coreydwillis/Psylaunch` at `v0.1.0` (`49f0c87`) in `schemas/psylaunch-pin.json`. `tools/check_psylaunch_schema.py` verifies SHA-256 checksums offline and checks upstream drift in CI.
- **PsyNet client ownership is split three ways ([#9](https://github.com/coreydwillis/psynet-ui/issues/9)).** `psynet_ui::core` keeps zero sockets; an optional `psynet_directory` library ([#44](https://github.com/coreydwillis/psynet-ui/issues/44)) handles `LIST3`/`LIST_CHALLENGE`, `LOOKUP3`, `PING`, and `MENU`; each game owns joining, `PSYRELAY1` relay traffic, encryption, chat delivery, LAN discovery, and game sync.
- **Passwords never appear in `psynet-session.json` or `psynet-status.json`.** Parsers reject forbidden secret keys at top level and inside `rules`.
- **The C ABI stays at major version 0 until both Brain Tumbler and DCotE use it.** `tools/check_c_abi.py` hashes normalized declarations from `include/psynet_ui/c_api.h` against `schemas/c-abi-lock.json` and PR CI requires a version bump when declarations change.
- **Text metrics use `int64_t` 1/64th-pixel units.** `FontAtlas` embeds Liberation Mono 2.1.5 Regular/Bold (SIL OFL 1.1) via `tools/embed_fonts.py` unless built with `-DPSYNET_UI_BUNDLE_FONT=OFF`.
- **Translations reuse Psylaunch's `schemas/strings.schema.json` verbatim.** `strings/en.strings.json` is embedded at build time by `tools/embed_strings.py` in natural case; themes opt into uppercase labels with `typography.uppercase_labels`. Plurals use suffix keys (`.zero`, `.one`, `.few`, `.many`, `.other`) so the schema stays identical. `tools/check_strings.py` enforces schema, casing, placeholder, `str_id` parity, and zero hardcoded UI copy in core files.
- **Quick Menu selection tracks stable string IDs, and confirmations cannot be held through.** `QuickMenuController` keeps host rows separated from shared tabs, hides empty tabs, ignores `ActionStatus::message` on invite-copy actions so passwords never appear, and requires releasing `Pick`/`Confirm` for at least one frame after arming before a second press can dispatch (or holding for `confirm_hold_sec` in `ConfirmMode::Hold`). `RulesPopupController` never captures input and hides immediately when any menu opens.
- **Core UI elements work for single-player as well as multiplayer.** `RadialWheelController` works standalone (no `IOverlayHost`) or with `SelectWheelItem` dispatch; `QuickMenuOptions::single_player()` hides multiplayer rows and the offline status pill; `CustomHudPanel` lets games draw passive corner mini-cards with safe-zone avoidance.
- **Chat enforces byte limits, anti-spoofing, and password secrecy in core.** `ChatController` counts UTF-8 bytes (`96` by default), forces player messages to `Chat`/`Whisper`, drops muted players and filtered lines, keeps `/help` built in while unknown commands stay local without echoing args, and masks/wipes `/password`, `/pass`, and registered secret command arguments so they never reach history, draw lists, or failure messages.
- **High-contrast themes are opaque AAA and pulse animations cap at 3 Hz.** `validate_high_contrast_theme()` enforces `alpha == 255` on surfaces, 7:1 text/accent and 4.5:1 border/focus contrast, `border_width >= 2.0`, and zero motion. Both JSON loading and `layout.cpp` enforce `pulse_period_ms == 0 || >= 334.0f` (`kMinSafePulsePeriodMs`).

## Things to Know

- `main` needs a pull request, and every review comment must be resolved before it can merge. Copilot reviews each push, and can add comments after the other checks pass.
- `tests/golden` is compared byte for byte. `.gitattributes` keeps its line endings the same on Windows.
- Don't use `printf` for numbers in text that's compared. It writes a comma in some languages once a game has set its locale.
- `write_session_status_file()` writes atomically using a unique same-directory `.tmp.<seq>` file, owner-only permissions where supported by the OS, and `std::filesystem::rename`.
- `PSYNET_UI_TEST_SYSTEM_CLIPBOARD` replaces what's on your clipboard. It's off unless you turn it on, and CI uses it on Windows and macOS.
- Linux 32-bit CI passes both `-DCMAKE_C_FLAGS=-m32` and `-DCMAKE_CXX_FLAGS=-m32` so pure C tests compile 32-bit too.
- Brain Tumbler still uses its own copies of the moved headers. Players see no change until [#25](https://github.com/coreydwillis/psynet-ui/issues/25).
- Brain Tumbler has two overlay layouts, one for Windows and one for OpenGL, and they differ. #2 lists how.

## Not Tried

- The macOS clipboard tool's one-second limit has no test, because the tool paths are fixed in the code.
- Nothing here has been drawn in a game.
- `psynet-session.json` and `psynet-status.json` schemas are provisional until `Psylaunch#31` and `Psylaunch#24` agree on the final contract.
- Custom C ABI allocators currently cover the opaque context and C ABI frame buffers only; internal `psynet_ui::core` containers still use default C++ allocation until [#22](https://github.com/coreydwillis/psynet-ui/issues/22).

## Related Articles

- [Project Guidance](../AGENTS.md)
- [Accessibility](accessibility.md)
- [Architecture](architecture.md)
- [C ABI and C++17 Wrapper](c-abi.md)
- [Chat, Slash Commands, and HUD](chat-and-hud.md)
- [Direct3D 9 Backend](d3d9-backend.md)
- [Fonts and UTF-8 Text](fonts.md)
- [Manifest and Session](manifest-and-session.md)
- [Brain Tumbler Migration Map](migration-brain-tumbler.md)
- [DCotE Migration Map](migration-dcote.md)
- [Quick Menu and Rules Viewer](quick-menu-and-rules.md)
- [Versioned Releases and Pinning](releases.md)
- [Single-Player UI and Radial Selection Wheel](single-player-and-wheel.md)
- [Textured Triangle Handoff](triangle-handoff.md)
- [Theming](theming.md)
