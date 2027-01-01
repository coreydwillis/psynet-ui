# psynet-ui

An in-game multiplayer overlay shared by PsyNet games on Windows, macOS and Linux.

> [!NOTE]
> psynet-ui is at an early stage and can't be used in a game yet. Today it has the build, the tests, and the parts of Brain Tumbler's overlay that don't depend on that game: panel data, layout positions, UI scale, mouse and controller input, the controller keyboard and the clipboard. Nothing draws yet.

## What Is psynet-ui?

psynet-ui will draw the multiplayer menus and HUD inside a game: joining and hosting, the quick menu, chat, messages and the radar. Each game uses the same code, so the overlay looks the same on every system and updates in one place.

It's being extracted from the overlay in [Brain Tumbler](https://github.com/coreydwillis/brain-tumbler), a multiplayer mod for *Psychonauts*. The [DCotE Launcher](https://github.com/coreydwillis/DCotE-Launcher) is planned as the second game.

## Related Projects

- **[psynet-server](https://github.com/coreydwillis/psynet-server)** - Lists rooms and relays traffic between players.
- **[Psylaunch](https://github.com/coreydwillis/Psylaunch)** - The launcher framework. It runs before the game, and psynet-ui runs inside it.

## Build

You need CMake 3.20 or later and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For a 32-bit build, add one of these to the first command:

- **Windows:** `-A Win32`
- **Linux:** `-DCMAKE_CXX_FLAGS=-m32`, with your distribution's 32-bit compiler packages installed

## Roadmap

### Phase 1: Foundation

- [x] [#1](https://github.com/coreydwillis/psynet-ui/issues/1) Repository setup
- [ ] [#2](https://github.com/coreydwillis/psynet-ui/issues/2) Headless core and draw list
- [ ] [#3](https://github.com/coreydwillis/psynet-ui/issues/3) Host interface
- [ ] [#4](https://github.com/coreydwillis/psynet-ui/issues/4) Overlay manifest and hosting options
- [ ] [#5](https://github.com/coreydwillis/psynet-ui/issues/5) Theme files
- [ ] [#6](https://github.com/coreydwillis/psynet-ui/issues/6) Fonts and UTF-8 text
- [ ] [#7](https://github.com/coreydwillis/psynet-ui/issues/7) Input, hints and controller keyboard
- [ ] [#8](https://github.com/coreydwillis/psynet-ui/issues/8) Message kinds
- [ ] [#9](https://github.com/coreydwillis/psynet-ui/issues/9) PsyNet client ownership
- [ ] [#10](https://github.com/coreydwillis/psynet-ui/issues/10) C ABI

### Phase 2: Panels and HUD

- [ ] [#11](https://github.com/coreydwillis/psynet-ui/issues/11) Join, Host, Profile and Server panels
- [ ] [#12](https://github.com/coreydwillis/psynet-ui/issues/12) Quick menu and rules
- [ ] [#13](https://github.com/coreydwillis/psynet-ui/issues/13) Chat, commands and HUD
- [ ] [#14](https://github.com/coreydwillis/psynet-ui/issues/14) Theme settings
- [ ] [#15](https://github.com/coreydwillis/psynet-ui/issues/15) Untrusted text and passwords
- [ ] [#16](https://github.com/coreydwillis/psynet-ui/issues/16) Translations
- [ ] [#17](https://github.com/coreydwillis/psynet-ui/issues/17) Accessibility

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

- [Architecture](docs/architecture.md)
- [Theming](docs/theming.md)
- [Security](SECURITY.md)
- [Third-Party Code](THIRD_PARTY.md)

## License

MIT. See [LICENSE](LICENSE).
