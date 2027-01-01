# Architecture

How `psynet-ui` is divided, what is built today, and how it fits with the other PsyNet projects.

## Layers

```text
Game                Modes, characters, network, game rules
  |  data in, actions out
Host interface      C ABI, with a C++ wrapper (planned: #3, #10)
  |
Core                Panels, safe-zone layout, input, themes, draw list
  |  draw list (token-colored primitives and text runs)
Backend             OpenGL 2.1, Direct3D 9, Metal/Vulkan host, or TriangleRecorder
```

- **Game** - Owns the session and decides what is allowed. It passes data and `SafeZones` into the overlay and handles player actions.
- **Host interface** - Planned boundary for all game-to-overlay calls ([#3](https://github.com/coreydwillis/psynet-ui/issues/3), [#10](https://github.com/coreydwillis/psynet-ui/issues/10)).
- **Core (`psynet_ui::core`)** - Converts `OverlayFrameState`, `Theme` and optional `TextMeasurer` into a deterministic `DrawList` of token-colored geometry, clip rects and fitted UTF-8 text runs ([#2](https://github.com/coreydwillis/psynet-ui/issues/2), [#5](https://github.com/coreydwillis/psynet-ui/issues/5)).
- **Backend** - Draws the `DrawList` (or tessellated triangles from `TriangleRecorder`) and restores the game's graphics state. Backends hold no layout, color or font choices ([#18](https://github.com/coreydwillis/psynet-ui/issues/18), [#19](https://github.com/coreydwillis/psynet-ui/issues/19), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)).

## Rules

- The core includes no graphics, window or game headers. `tools/check_repository.py` checks `include/` and `src/core/` automatically.
- No hardcoded colors, font names or commercial game terms appear outside `src/core/theme_defaults.cpp`.
- The same state, theme and time inputs produce the same `DrawList` across Windows, macOS and Linux (32-bit and 64-bit).
- Text from other players is untrusted ([#15](https://github.com/coreydwillis/psynet-ui/issues/15)).

## Targets and Core Modules

| Target / Module | What it provides | Status |
| :--- | :--- | :--- |
| `psynet_ui::core` (`version.h`, `ui_scale.h`) | Version constants and 1280x720 scaling (`50%` to `200%`, minimum `640x420` layout room) | Built today |
| `psynet_ui::core` (`mode_hud_types.h`, `hud_layout.h`) | Token-free HUD/menu/radar/chat data structures, `Rect`, data-driven `SafeZones`, overlap helpers | Built today |
| `psynet_ui::core` (`pad_input.h`, `screen_keyboard.h`, `overlay_mouse.h`) | Input capture/filter primitives and controller on-screen keyboard | Built today |
| `psynet_ui::core` (`theme.h`, `theme_defaults.cpp`, `theme.cpp`) | Layered JSON theme resolution, override serialization, WCAG 2.1 contrast validator | Built today |
| `psynet_ui::core` (`draw_list.h`, `layout.h`, `triangle_recorder.h`) | Token-based `DrawList`, deterministic layout engine, canonical text formatter, clipped triangle tessellation | Built today |
| `psynet_ui::clipboard` (`clipboard.h`, `src/clipboard/clipboard.cpp`) | Optional OS clipboard helper (Windows API, or system tools on Linux/macOS) | Built today |
| `psynet_ui_render_samples` (`tools/render_samples.cpp`) | Headless software preview renderer (`DrawList` -> `TriangleRecorder` -> PPM/PNG) | Built today |
| Platform backends | OpenGL 2.1, Direct3D 9, Metal/Vulkan host bridge | Planned ([#18](https://github.com/coreydwillis/psynet-ui/issues/18), [#19](https://github.com/coreydwillis/psynet-ui/issues/19), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)) |

## UI Scale and Safe Zones

Panels are laid out in a 1280x720 reference space and scaled to the real screen: 1.0x at 720p, 1.5x at 1080p, 2.0x at 1440p and 3.0x at 4K, multiplied by the player's UI Scale setting (`50%` to `200%`). At least 640x420 of layout room is always kept so every menu fits. See [`ui_scale.h`](../include/psynet_ui/ui_scale.h).

Games describe their own HUD elements through `SafeZones` (`BottomLeftHud`, `BottomRightHud`, `Custom` normalized `[0, 1]` rects). The layout engine automatically lifts the compass radar above bottom-left zones and open chat, hides the radar when a menu docks left or the mode card reaches it, and trims chat width and the hotkey strip to stay clear of bottom-right zones.

## The PsyNet Projects

| Project | Runs | Does |
| :--- | :--- | :--- |
| [psynet-server](https://github.com/coreydwillis/psynet-server) | On a server | Lists rooms and relays traffic |
| [Psylaunch](https://github.com/coreydwillis/Psylaunch) | Before the game | Installs, settings, hosting setups and starting the game |
| psynet-ui | Inside the game | Menus, chat and HUD |

Psylaunch and `psynet-ui` share `hosting-options.json` for modes, worlds and rules ([#4](https://github.com/coreydwillis/psynet-ui/issues/4)), and will align on `psynet-session.json`, `psynet-status.json` and shared theme tokens ([Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31)).

**Not decided yet:** whether `psynet-ui` also includes code that talks directly to the PsyNet server (such as room listing). See [#9](https://github.com/coreydwillis/psynet-ui/issues/9).

## Related Articles

- [Theming](theming.md)
- [Project Guidance](../AGENTS.md)
- [Third-Party Code](../THIRD_PARTY.md)
