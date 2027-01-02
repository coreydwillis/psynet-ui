# DCotE Migration Map (#26)

Integration plan for adopting `psynet-ui` across Windows (`CoCHD.asi`) and `DCotE-Recomp` (Linux and macOS).

## Integration Strategy

| Component | Target | Notes |
| :--- | :--- | :--- |
| Overlay data (`mp_overlay.h`) | `OverlayHostSnapshot` + `HudController` | Maps `hud[0..2]`, structured `feed[i]` (`kind = 0..3`), `roster[0..7]`, and 8-action single-tab menu (see [architecture.md](architecture.md)) |
| Slash commands (`mp_commands.h`) | `ChatController` command registry | Game registers handlers; core enforces byte limits, secret masking, and anti-spoofing |
| Windows rendering (`CoCHD.asi`) | `psynet_ui::d3d9` via prebuilt `psynet-ui-vX.Y.Z-windows-x86.zip` | PowerShell `cl.exe` build links prebuilt libs and `include/psynet_ui/c_api.h` ([releases.md](releases.md)) |
| Linux rendering (`DCotE-Recomp`) | `psynet_ui::d3d9` or `TriangleHandoff` | Replaces DejaVu Sans Bold single-line draw |
| macOS rendering (`DCotE-Recomp`) | `TriangleHandoff` (Metal example) | Replaces system text label overlay |
| Modes and rules | `hosting-options.json` | Shared verbatim with Psylaunch |
| Session/status files | `psynet-session.json` / `psynet-status.json` | Keep `multiplayer-session.txt` and `multiplayer-status.txt` until launcher migrates |
| Safe zones | `SafeZones` | Reserve inventory and subtitle regions |
| Theme | Compact game theme JSON | Minimal on-screen footprint fitting the game |

## Phased Rollout

1. HUD: status, structured feed messages, and player roster (replaces single-line notice).
2. Chat and slash commands.
3. Quick menu and rules viewer.
4. Optional in-game Join/Host panels (launcher can retain them).

## Remaining Pre-Merge Checks

- Agree on the `mp_overlay.h` / `mp_commands.h` mapping with `DCotE-Launcher#117` before adding more UI code there.
- Confirm single-player draws nothing and opens no panel or connection.
- Measure added binary size in `CoCHD.asi` and `DCotE-Recomp`.
- Add/confirm a top-level license file in `DCotE-Recomp`.
