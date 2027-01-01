# Architecture

How psynet-ui is divided, and how it fits with the other PsyNet projects.

This page describes the plan. The targets below exist today. The rest doesn't yet. Each part links to the issue that builds it.

## Layers

```text
Game                Modes, characters, network, game rules
  |  data in, actions out
Host interface      C ABI, with a C++ wrapper
  |
Core                Panels, layout, input, text, themes
  |  draw list
Backend             OpenGL, Direct3D 9, or the game's own renderer
```

- **Game** - Owns the session and decides what's allowed. It tells the overlay what to show, and carries out what the player picks.
- **Host interface** - The only way in and out ([#3](https://github.com/coreydwillis/psynet-ui/issues/3), [#10](https://github.com/coreydwillis/psynet-ui/issues/10)).
- **Core** - Turns data and input into a draw list: rectangles, lines, circles and text with positions and colors ([#2](https://github.com/coreydwillis/psynet-ui/issues/2)).
- **Backend** - Draws the list, and puts the game's graphics state back. It makes no layout, color or font choices ([#18](https://github.com/coreydwillis/psynet-ui/issues/18), [#19](https://github.com/coreydwillis/psynet-ui/issues/19), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)).

## Rules

- The core includes no graphics, window or game headers. `tools/check_repository.py` checks for the graphics and window ones.
- The same input gives the same draw list on every system.
- Anything that only one game has belongs to that game.
- Text from other players is untrusted ([#15](https://github.com/coreydwillis/psynet-ui/issues/15)).

## Targets

| Target | What's in it | Status |
| :--- | :--- | :--- |
| `psynet_ui::core` | The headers below | Builds today |
| `psynet_ui::clipboard` | Copy and paste. Optional, for games without their own clipboard code | Builds today |
| Backends | One target for each | Planned. Each is added with its code |

## What's in the Core Today

These came from Brain Tumbler without behavior changes, so some still have its rules in them.

| Header | What it has | Still to change |
| :--- | :--- | :--- |
| `hud_layout.h` | Where the radar goes, what it keeps clear of, and which key hints fit | Its safe zones are Psychonauts' ([#2](https://github.com/coreydwillis/psynet-ui/issues/2)) |
| `mode_hud_types.h` | Data for the mode card, radar, chat and quick menu | It reads a row's state from its English text ([#8](https://github.com/coreydwillis/psynet-ui/issues/8)) |
| `overlay_mouse.h` | Mouse input, the wheel, and keeping input from the game | Parts are for Psychonauts' input on each system ([#7](https://github.com/coreydwillis/psynet-ui/issues/7)) |
| `pad_input.h` | Controller buttons and sticks, and keeping them from the game | The same |
| `screen_keyboard.h` | The keyboard for typing with a controller | US letters only ([#7](https://github.com/coreydwillis/psynet-ui/issues/7)) |
| `triangle_recorder.h` | Turns OpenGL calls into triangles | The draw list replaces it ([#2](https://github.com/coreydwillis/psynet-ui/issues/2), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)) |
| `ui_scale.h` | The size for a screen and setting | |

## UI Scale

Panels are laid out for a 1280x720 screen and drawn larger or smaller to match the real one: 1.5 times at 1080p, 2 times at 1440p and 3 times at 4K. The player's UI Scale setting, from 50% to 200%, changes that size. At least 640x420 of layout room is always kept, so a menu still fits. See [`ui_scale.h`](../include/psynet_ui/ui_scale.h).

## The PsyNet Projects

| Project | Runs | Does |
| :--- | :--- | :--- |
| [psynet-server](https://github.com/coreydwillis/psynet-server) | On a server | Lists rooms and relays traffic |
| [Psylaunch](https://github.com/coreydwillis/Psylaunch) | Before the game | Installs, settings, hosting setups and starting the game |
| psynet-ui | Inside the game | Menus, chat and HUD |

Psylaunch and psynet-ui will share `hosting-options.json` for modes, worlds and rules ([#4](https://github.com/coreydwillis/psynet-ui/issues/4)), and session files for starting a game ([Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31)).

**Not decided yet:** whether psynet-ui also includes code that talks to the server, such as the room list. See [#9](https://github.com/coreydwillis/psynet-ui/issues/9).

## Related Articles

- [Theming](theming.md)
- [Project Guidance](../AGENTS.md)
