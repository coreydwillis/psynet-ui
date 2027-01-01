# Single-Player UI and Radial Selection Wheel

`psynet-ui` supports single-player and offline UI elements in addition to multiplayer overlays, so a game can reuse the same theming, font atlas, input handling, controller hints, and draw list for local improvements such as weapon, item, or power wheels and compact HUD cards.

## Reusable Radial Selection Wheel

`RadialWheelController` ([`radial_wheel.h`](../include/psynet_ui/radial_wheel.h)) drives `RadialWheelOverlayState` and works in two modes:

- **Standalone (single-player / offline):** call `handle_input(frame, trigger_held, items, bindings)` with no multiplayer session or `IOverlayHost`. When an enabled slot is chosen, `RadialWheelStepResult::committed` is `true` and `committed_item_id`, `committed_action_id`, and `committed_action_arg` tell the game what to equip or trigger.
- **Host-integrated (multiplayer or unified dispatch):** call the `IOverlayHost&` overload. On commit, the controller dispatches `OverlayActionKind::SelectWheelItem` with `target_id`, `action_id`, and `arg`.

### Trigger Modes

- **`HoldToSelect`:** holding the trigger opens the wheel (optionally preselecting the currently equipped item). Releasing commits the aimed enabled item or cancels cleanly if centered or aimed at a disabled slot.
- **`Toggle`:** pressing the trigger toggles the wheel open or closed. Pressing `Pick` / left-click / `Enter` / South button commits; `Back` / right-click / `Esc` / East button cancels.

### Aiming and Safety Guarantees

- **Relative mouse:** accumulates `(dx, dy)` with deadzone and slice hysteresis (slot 0 at 12 o'clock, running clockwise).
- **Analog gamepad stick:** reads `(stick_lx, stick_ly)` with up as negative Y (matching `pad_input.h`), ignoring drift inside `stick_deadzone` and applying hysteresis on the active slot.
- **Keyboard, D-pad, scroll, and number keys:** `Left`/`Right`/`Up`/`Down`/`PrevTab`/`NextTab` and mouse wheel wrap across slots. Pressing `1` through `9` directly picks that slot if enabled, or highlights it with its `disabled_reason` if locked.
- **Equipped and disabled states:** equipped slices draw a geometric diamond marker (never color alone), and disabled slices display their `disabled_reason` in the center readout and footer without committing.
- **Safe cancellation:** `Esc`, right-click, focus loss (`focused == false` or `mouse.lost_focus`), or `game_menu_open` always cancels without committing and latches the trigger until released.
- **Stable selection under live edits:** tracks the aimed slot by item ID so adding or removing items while open never silently shifts selection to another slot.
- **Post-close release guard:** keeps `hide_input_from_game` active briefly (`release_guard_sec`, defaulting to `0.15s`) while trigger/pick/mouse buttons are still held after closing.

### Rendering and Input Capture

- Assign `frame.radial_wheel = wheel.build_overlay_state(items, bindings)`. When open, `compute_input_capture(frame)` requests keyboard, mouse, and controller capture (never `text_input`).
- The layout engine hides the crosshair, hotkey strip, and rules pop-up while the radial wheel is open, and renders the wheel centered with optional scrim, divider spokes, selected wedge + accent rim, equipped marker, per-slice labels/badges, center readout, and clamped footer hint pill.
- `sanitize_overlay_frame()` caps items to `kMaxWheelItems` (`16`), strips control characters, and redacts room codes when `hide_room_codes` is enabled.
- Legacy `EmoteWheelOverlayState` remains supported when `radial_wheel` is closed.

## Single-Player Quick Menu Preset

`QuickMenuOptions::single_player()` configures `QuickMenuController` for offline/single-player menus:

- Hides multiplayer-only rows and tabs (`Players`, `Read the rules`, `Invite`, `Chat`, `Leave`, `Rules pop-up` toggle, and `Show rules to everyone`).
- Keeps `Theme settings` and `UI settings` available under `Settings`, alongside any game-supplied tabs such as `Loadout` or `Gameplay`.
- Suppresses the default offline `"Off"` status pill when `ConnectionState::Disconnected` and no custom `HudSnapshot::status_text` is set.
- Supports `QuickMenuOptions::title_override` for custom menu titles (for example, `"Pause menu"`).

## Game-Supplied Custom HUD Mini-Cards

`OverlayFrameState::custom_panels` accepts up to `kMaxCustomHudPanels` (`4`) passive `CustomHudPanel` cards:

- Anchored to `TopLeft`, `TopRight`, `BottomLeft`, or `BottomRight` and stacked cleanly per corner.
- Supports an accent bar, title, subtitle, optional progress bar with label pill, and up to 8 visible `MenuRow` entries with right-aligned tone pills.
- Never captures input (`compute_input_capture()` ignores `custom_panels`).
- Checks `SafeZones::overlaps_any()` across fallback corner positions and hides the card if no clear slot exists.
- Hidden during `photo_mode` unless `persist_in_photo_mode` is `true`, and sanitized/redacted by `sanitize_overlay_frame()`.

## Related Docs

- [Architecture](architecture.md)
- [Input, Hints, and Controller Keyboard](input.md)
- [Quick Menu and Rules Viewer](quick-menu-and-rules.md)
- [Translations](translations.md)
