# Brain Tumbler Migration Map (#25)

Inventory of every file in `brain-tumbler/src/ui/` and where it moves during the migration to `psynet-ui`.

## File Mapping

| Brain Tumbler File (`src/ui/`) | `psynet-ui` Target | Notes |
| :--- | :--- | :--- |
| `ui_scale.h` | `include/psynet_ui/ui_scale.h` | Moved; keep `ui_scale` setting in `in-game-menu.ini` |
| `hud_layout.h` | `include/psynet_ui/hud_layout.h` | Moved |
| `mode_hud_types.h` | `include/psynet_ui/mode_hud_types.h` | Moved |
| `pad_input.h` | `include/psynet_ui/pad_input.h` | Moved |
| `overlay_mouse.h` | `include/psynet_ui/overlay_mouse.h` | Moved |
| `screen_keyboard.h` | `include/psynet_ui/screen_keyboard.h` | Moved |
| `clipboard.h` / `clipboard.cpp` | `include/psynet_ui/clipboard.h` | Optional `psynet_ui::clipboard` library |
| `triangle_recorder.h` | `include/psynet_ui/triangle_recorder.h` + `triangle_handoff.h` | Prefer `TriangleHandoff` for textured Metal/Vulkan output |
| `gl_hud_overlay.h` | `include/psynet_ui/gl21_backend.h` (`psynet_ui::gl21`) | Batched triangles + glyph atlas + full state save/restore |
| `win32_hud_overlay.h` / `win32_frame_blit.h` | `include/psynet_ui/d3d9_backend.h` (`psynet_ui::d3d9`) | Replaces GDI text with D3D9 textured triangles |
| `ingame_overlay_controller.h` | `hud_controller.h`, `quick_menu.h`, `chat_console.h`, `rules_viewer.h` | Game supplies structured `MessageKind` and `OverlayHostSnapshot` |
| `brain_menu.h` | `lobby_panels.h`, `host_profile_panels.h` | Doors, Lua calls, character mesh, portals, merits, radio, and save slots stay in Brain Tumbler |
| `hosting_file.h` | `hosting_options.h`, `session_files.h` | Shares Psylaunch `hosting-options.json` schema |
| `game_rules.h` / `menu_rules.h` | `rules_viewer.h` + `CatalogSnapshot::rules` | Rules data stays game-defined via `hosting-options.json` |
| `help_pages.h`, `menu_crowd.h`, `first_person_view.h`, `radar_projection.h`, `framerate.h` | Stay in Brain Tumbler | Game-specific behavior |

## Migration Steps

1. Pin a `psynet-ui` release tag and SHA-256 hash using CMake `FetchContent` ([docs/releases.md](releases.md)).
2. Populate structured `MessageKind` values instead of formatting strings for sniffing.
3. Implement `IOverlayHost` and `OverlayHostSnapshot` for the 7 F2 tabs (`PLAY`, `INVITE`, `CHARACTER`, `TRAVEL`, `VIEW`, `MATCH`, `RULES`).
4. Switch HUD, chat, quick menu, and brain menu behind a one-release rollback switch.
5. Switch backends: recompiled builds (`TriangleHandoff`), Linux/macOS (`psynet_ui::gl21`), Windows (`psynet_ui::d3d9`).
6. Keep `in-game-menu.ini`, `ui_scale`, favorites, recent rooms/servers, hosting setups, `braintumbler://` invites, and Discord joins unchanged.
7. Remove old `src/ui/` copies once all platforms are verified in-game.
