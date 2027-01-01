# Third-Party Code

Code and files in this repository that come from other projects.

| Files | Source | License |
| :--- | :--- | :--- |
| `include/psynet_ui/`: `clipboard.h`, `hud_layout.h`, `mode_hud_types.h`, `overlay_mouse.h`, `pad_input.h`, `screen_keyboard.h`, `triangle_recorder.h` and `ui_scale.h` | [Brain Tumbler](https://github.com/coreydwillis/brain-tumbler) at [`97527de`](https://github.com/coreydwillis/brain-tumbler/tree/97527de), `src/ui/` | MIT |
| `src/core/triangle_recorder.cpp` | Adapted from the same, `src/ui/triangle_recorder.h` | MIT |
| `src/core/rules_viewer.cpp`, `src/core/quick_menu.cpp` | Behavior adapted from the same, `src/ui/game_rules.h` and `src/ui/menu_rules.h` (reimplemented without game config or assets) | MIT |
| `src/core/chat_console.cpp` (`sanitize_chat_line`, word filter helpers) | Behavior adapted from [DCotE-Launcher](https://github.com/coreydwillis/DCotE-Launcher) at [`994373b`](https://github.com/coreydwillis/DCotE-Launcher/tree/994373b), `src/multiplayer/mp_chat_filter.h` | MIT |
| `src/clipboard/clipboard.cpp` | The same, `src/ui/clipboard.cpp` | MIT |
| Their tests in `tests/` | The same, from `test_overlay_mouse.cpp`, `test_brain_menu.cpp`, `test_multiplayer_switch.cpp` and `test_triangle_recorder.cpp` | MIT |
| `schemas/hosting-options.schema.json`, `schemas/strings.schema.json`, `examples/hosting/demo-game.hosting-options.json`, `examples/hosting/stress-strings.hosting-options.json` | [Psylaunch](https://github.com/coreydwillis/Psylaunch) at [`fcc7f62`](https://github.com/coreydwillis/Psylaunch/tree/fcc7f6297029c64b2329a9a5dbf95b3efa62df67) | MIT |
| `tests/fixtures/psynet_protocol.json` | [Psylaunch](https://github.com/coreydwillis/Psylaunch) at [`951c461`](https://github.com/coreydwillis/Psylaunch/blob/951c461bf25f576f5d6a892ae25ee70efa3417fc/tests/golden/psynet_protocol.json), `tests/golden/psynet_protocol.json` | MIT |
| `third_party/fonts/LiberationMono-Regular.ttf`, `third_party/fonts/LiberationMono-Bold.ttf`, `third_party/fonts/OFL-Liberation.txt` | [liberation-fonts](https://github.com/liberationfonts/liberation-fonts) tag `2.1.5` (from `fonts-liberation` `1:2.1.5-3`) | SIL OFL 1.1 |
| `third_party/stb/stb_truetype.h` | [nothings/stb](https://github.com/nothings/stb) at [`9f755b6`](https://github.com/nothings/stb/blob/9f755b604db3492df2cbeb39bf84b81e3e3932e3/stb_truetype.h) (single comment em dash on line 1903 replaced with `-` for `tools/check_repository.py`, and `(size_t)` casts before multiplication on lines 3857, 3940, 4099, and 4735 for CodeQL) | MIT / Public Domain |

Liberation Mono covers Basic Latin, Latin-1 Supplement, Latin Extended-A/B (207/208), Greek and Coptic (127/144), and Cyrillic (256/256). See [Fonts and UTF-8 Text](docs/fonts.md) for full details.
