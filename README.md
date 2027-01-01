# psynet-ui

An in-game multiplayer overlay shared by PsyNet games on Windows, macOS and Linux.

> [!NOTE]
> `psynet-ui` is under active development. Today it includes the headless C++17 core (`psynet_ui::core`: `ui_scale`, structured `MessageKind`/`StatusState`/`MenuRow` types, data-driven `SafeZones`, game-agnostic `host_interface` with `OverlayHostBridge`, `manifest`/`hosting_options`/`session_files` JSON contracts, `input`/`hints`/`screen_keyboard`/`InputGate`, layered JSON theming with WCAG 2.1 contrast validation, bundled Liberation Mono font atlas and strict UTF-8 text via `stb_truetype`, token-based `DrawList`, deterministic layout engine and `TriangleRecorder`), the stable C99/MSVC-C ABI (`psynet_ui::c_static`, `psynet_ui::c_shared`) and header-only C++17 wrapper (`psynet_ui::c_cpp`), optional OS/platform helpers (`psynet_ui::clipboard`, `pad_platform_helpers.h`), unit and golden tests, and headless sample renders. Native OS graphics backends are planned next.

## What Is psynet-ui?

`psynet-ui` draws the multiplayer menus and HUD inside a game: joining and hosting, the quick menu, rules viewer, chat, messages and the radar. Each game uses the same headless layout and theme tokens, so the overlay looks consistent on every system and updates in one place.

It is being extracted from the overlay in [Brain Tumbler](https://github.com/coreydwillis/brain-tumbler) (MIT). The [DCotE Launcher](https://github.com/coreydwillis/DCotE-Launcher) is planned as the second game.

## Related Projects

- **[psynet-server](https://github.com/coreydwillis/psynet-server)** - Lists rooms and relays traffic between players.
- **[Psylaunch](https://github.com/coreydwillis/Psylaunch)** - The launcher framework. It runs before the game, shares the `hosting-options.json` contract, and `psynet-ui` runs inside the game.
- **Client split ([#9](https://github.com/coreydwillis/psynet-ui/issues/9)):** `psynet_ui::core` stays socket-free; an optional `psynet_directory` library ([#44](https://github.com/coreydwillis/psynet-ui/issues/44)) handles room listing, lookup, ping and menu presence; each game keeps joining, relay traffic, encryption, chat delivery, LAN discovery and game sync.

## Previews

These previews are generated directly from the headless `DrawList` through `TriangleRecorder` and `FontAtlas` using the bundled Liberation Mono 2.1.5 Regular and Bold fonts (SIL OFL 1.1), including UTF-8 player names (`Zoë`, `Jürgen`, `Łukasz`, `Дмитрий`). They will be joined by native OS backend captures once [#18](https://github.com/coreydwillis/psynet-ui/issues/18)-[#20](https://github.com/coreydwillis/psynet-ui/issues/20) land. All names shown are synthetic (*Skyline Sample*).

| Join Browser (Default Theme) | Quick Menu (Default Theme) |
| :---: | :---: |
| ![Join browser panel rendered in the default PsyNet theme with Online, LAN, Favorites and By Code tabs](docs/images/sample-join-default.png) | ![F2 tabbed quick menu with status pills and shortcuts rendered over HUD cards in the default theme](docs/images/sample-quick-menu-default.png) |

| HUD + Slash-Command Chat (Default Theme) | Quick Menu (Skyline Sample Game Theme) |
| :---: | :---: |
| ![In-game HUD showing FPS, status dot, multi-tone toasts, mode card, compass radar and slash-command chat console](docs/images/sample-hud-chat-default.png) | ![Same quick menu scene styled with the Skyline Sample indigo game theme override](docs/images/sample-quick-menu-skyline.png) |

| Quick Menu (High Contrast Preset) |
| :---: |
| ![Same quick menu scene rendered with the opaque high-contrast accessibility preset and yellow focus indicators](docs/images/sample-hud-high-contrast.png) |

## Themes

- Schema: [`schemas/theme.schema.json`](schemas/theme.schema.json)
- Default preset: [`themes/default.theme.json`](themes/default.theme.json)
- High-contrast preset: [`themes/high-contrast.theme.json`](themes/high-contrast.theme.json)
- Colorblind-safe preset: [`themes/colorblind-safe.theme.json`](themes/colorblind-safe.theme.json)
- Game theme override example: [`examples/themes/skyline-sample.theme.json`](examples/themes/skyline-sample.theme.json)
- Player override example: [`examples/themes/player-override.theme.json`](examples/themes/player-override.theme.json)

See [Theming](docs/theming.md) for the full token reference, override order (`default -> game -> player`) and contrast validation rules.

## Build and Verify

You need CMake 3.20 or later, Python 3, and a C++17 compiler.

```sh
python3 tools/check_repository.py
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPSYNET_UI_WERROR=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure --no-tests=error
python3 tools/generate_samples.py --binary build/psynet_ui_render_samples --check
```

For a 32-bit build, add one of these to the CMake configure command:

- **Windows:** `-A Win32`
- **Linux:** `-DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32`, with your distribution's 32-bit compiler packages installed

To build without embedding the bundled font (~628 KiB), pass `-DPSYNET_UI_BUNDLE_FONT=OFF`. See [Fonts and UTF-8 Text](docs/fonts.md).

## Roadmap

### Phase 1: Foundation

- [x] [#1](https://github.com/coreydwillis/psynet-ui/issues/1) Repository setup
- [x] [#2](https://github.com/coreydwillis/psynet-ui/issues/2) Headless core and draw list
- [x] [#3](https://github.com/coreydwillis/psynet-ui/issues/3) Host interface
- [x] [#4](https://github.com/coreydwillis/psynet-ui/issues/4) Overlay manifest and hosting options
- [x] [#5](https://github.com/coreydwillis/psynet-ui/issues/5) Theme files
- [x] [#6](https://github.com/coreydwillis/psynet-ui/issues/6) Fonts and UTF-8 text
- [x] [#7](https://github.com/coreydwillis/psynet-ui/issues/7) Input, hints and controller keyboard
- [x] [#8](https://github.com/coreydwillis/psynet-ui/issues/8) Message kinds
- [x] [#9](https://github.com/coreydwillis/psynet-ui/issues/9) PsyNet client ownership
- [x] [#10](https://github.com/coreydwillis/psynet-ui/issues/10) C ABI

### Phase 2: Panels and HUD

- [x] [#11](https://github.com/coreydwillis/psynet-ui/issues/11) Join, Host, Profile and Server panels
- [x] [#12](https://github.com/coreydwillis/psynet-ui/issues/12) Quick menu and rules
- [x] [#13](https://github.com/coreydwillis/psynet-ui/issues/13) Chat, commands and HUD
- [x] [#14](https://github.com/coreydwillis/psynet-ui/issues/14) Theme settings
- [x] [#15](https://github.com/coreydwillis/psynet-ui/issues/15) Untrusted text and passwords
- [x] [#16](https://github.com/coreydwillis/psynet-ui/issues/16) Translations
- [x] [#17](https://github.com/coreydwillis/psynet-ui/issues/17) Accessibility
- [x] [#39](https://github.com/coreydwillis/psynet-ui/issues/39) Single-player UI and radial selection wheel
- [x] [#44](https://github.com/coreydwillis/psynet-ui/issues/44) Optional `psynet_directory` library

### Phase 3: Backends and Parity

- [ ] [#18](https://github.com/coreydwillis/psynet-ui/issues/18) OpenGL 2.1
- [ ] [#19](https://github.com/coreydwillis/psynet-ui/issues/19) Direct3D 9
- [ ] [#20](https://github.com/coreydwillis/psynet-ui/issues/20) Metal and Vulkan
- [ ] [#21](https://github.com/coreydwillis/psynet-ui/issues/21) Parity gate
- [ ] [#22](https://github.com/coreydwillis/psynet-ui/issues/22) Frame time, memory and threads

### Phase 4: Showcase and Migrations

- [ ] [#23](https://github.com/coreydwillis/psynet-ui/issues/23) Showcase and sample images
- [ ] [#24](https://github.com/coreydwillis/psynet-ui/issues/24) Releases
- [ ] [#25](https://github.com/coreydwillis/psynet-ui/issues/25) Brain Tumbler
- [ ] [#26](https://github.com/coreydwillis/psynet-ui/issues/26) DCotE

## Related Articles

- [Accessibility](docs/accessibility.md)
- [Architecture](docs/architecture.md)
- [C ABI and C++17 Wrapper](docs/c-abi.md)
- [Chat, Slash Commands, and HUD](docs/chat-and-hud.md)
- [Fonts and UTF-8 Text](docs/fonts.md)
- [Input, Hints, and Controller Keyboard](docs/input.md)
- [Lobby, Host, Profile, and Character Panels](docs/lobby-panels.md)
- [Manifest and Session](docs/manifest-and-session.md)
- [Optional `psynet_directory` Library](docs/directory.md)
- [Quick Menu and Rules Viewer](docs/quick-menu-and-rules.md)
- [Untrusted Text, Secrets, and Privacy](docs/security-and-privacy.md)
- [Single-Player UI and Radial Selection Wheel](docs/single-player-and-wheel.md)
- [Theming](docs/theming.md)
- [Translations](docs/translations.md)
- [Security](SECURITY.md)
- [Third-Party Code](THIRD_PARTY.md)

## License

MIT. See [LICENSE](LICENSE).
