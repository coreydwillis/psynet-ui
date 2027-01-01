# Quick Menu and Rules Viewer

`QuickMenuController` ([`quick_menu.h`](../include/psynet_ui/quick_menu.h)) and `RulesPopupController` ([`rules_viewer.h`](../include/psynet_ui/rules_viewer.h)) provide the in-game overlay menu (F2, or both controller sticks pressed in) and the player-facing rules viewer without any game-specific logic in `psynet_ui::core`.

## Quick Menu

The game passes its own tabs and rows inside `OverlayHostSnapshot::tabs`. Optional features such as emotes, portals, and radio stay in game-supplied rows instead of core menu types.

### Ready-Made Core Rows

By default (`QuickMenuOptions`), `QuickMenuController::resolve_tabs()` merges shared core rows into matching tab IDs (or adds localized tabs when absent):

- **Room** (`room`): `Players`, `Read the rules` (when a `RulesSnapshot` is provided), `Open chat` (showing the active keyboard shortcut from `InputBindings`), and `Leave session` (when connected, separated under a `Session` group and marked risky with confirmation).
- **Invite** (`invite`): `Copy invite` (or `Copy invite (without password)` when `session.has_password` is true) and, only when a password is set, `Copy invite (with password)`. Both require the `clipboard` host service.
- **Settings** (`settings`): `Theme settings`, `UI settings`, and `Rules pop-up` (`On`/`Off` toggle wired directly to `RulesPopupController::set_enabled()`).
- **Host** (`host`, `host_only`): `Show rules to everyone` (when `rules` is supplied and the local player is host), plus any `host_only` rows separated out from non-host tabs when `separate_host_rows` is true.

Empty tabs are always hidden after host filtering and `HostServices` checks.

### Password-Safe Invite Copying

`psynet-ui` never receives or renders the room password during invite copying:

- Selecting `Copy invite` dispatches `OverlayActionKind::CopyInvite`.
- Selecting `Copy invite (with password)` dispatches `OverlayActionKind::CopyInviteWithPassword`.
- The game constructs the clipboard text and calls its clipboard service.
- On success, `QuickMenuController` always shows localized feedback stating which variant was copied (`Invite copied (without password).` or `Invite copied (with password).`), ignoring arbitrary `ActionStatus::message` text on invite actions so a buggy host cannot echo a password into the overlay.

### Steady Panel Size Across Tabs

When building frames for `Tabs` and `RulesViewer`, `QuickMenuController` sets `QuickMenuOverlayState::steady = true` and populates:

- `steady_width` (defaults to `660.0f`, widened only when the tab bar itself is wider)
- `steady_rows`, `steady_section_titles`, and `steady_section_gaps` measured across all visible tabs of the current view
- `steady_reserve_subtitle = true` so empty subtitles never collapse the header height

`build_overlay_draw_list()` keeps the `quick_menu` panel rectangle identical across every tab in the view, clipping/truncating individual long labels cleanly with `fit_text_utf8()`.

### Stable Selection Under Live Changes

Selection is tracked by string IDs (`selected_tab_id`, `selected_row_id`, `selected_player_id`, `active_player_id`, `selected_action_id`, `rules_tab_id`, `rules_row_id`) rather than integer indexes.

When the host changes, a player leaves, or a round ends while the menu is open:

- If the selected row still exists at a new index, selection stays locked to that exact row ID.
- If the selected row or tab disappears, selection clears (`selected_index = -1`), any armed confirmation is disarmed, and a localized notice explains why (`Host changed. Pick an option.`, `That option is no longer available.`, or `That player left the room.`). Pressing Pick does nothing until the player moves to a valid row.
- If the player targeted in `PlayerActions` leaves, the view returns cleanly to `Players` with confirmation disarmed.

### Non-Holdable Consequence Confirmations

Leaving, kicking, banning, and any row with `risky` or `needs_confirm` require a two-step confirmation:

- First press arms the confirmation and shows a localized consequence message:
  - Host leaving without `host_migration_enabled`: warns that leaving as host may end the game for everyone.
  - Host leaving with `host_migration_enabled`: states that another player will become host.
  - Guest leaving: states that others keep playing.
  - Kick or Ban: names the target player and states whether they can rejoin.
  - Risky custom rows: show the row's warning description and prompt to press `{pick}` again.
- Confirmations cannot be bypassed by holding a button. After arming, `QuickMenuController` requires seeing at least one frame where neither `Pick` nor `Confirm` is held before accepting a fresh press. `InputProcessor` also enforces rising-edge triggering and ignores buttons already held when the menu opens.
- Moving selection, switching tabs, pressing Back, host changes, row disappearance, or the target player leaving immediately disarm any pending confirmation.

## Player List and Player Actions

Opening `Players` lists each player with name, `[Host]`, `[You]`, and `[Muted]` marks, ping (or `No ping` when unknown), and readiness/down/role status.

- Selecting yourself shows `You cannot target yourself.` instead of opening destructive controls.
- Selecting another player opens `PlayerActions`:
  - **Everyone:** `Mute player` / `Unmute player` (`OverlayActionKind::MutePlayer` / `UnmutePlayer`).
  - **Host only (`Host controls` section):** `Kick player` and `Ban player` (`OverlayActionKind::KickPlayer` / `BanPlayer`), both requiring confirmation.

Mute state reads from `SessionSnapshot::muted_player_ids` and updates locally on successful `MutePlayer`/`UnmutePlayer` responses until the snapshot reflects the change.

## Read the Rules and Rules Pop-Up

### Four-Tab Rules Viewer

`build_rules_tabs()` produces four read-only tabs using names and choice labels from `hosting-options.json` resolved through `StringCatalog`:

1. **How to play** (`how_to_play`): game-supplied sentences (or the active mode's `helpKey`) plus `extra_match_rules`.
2. **Changed** (`changed`): only rules whose live value differs from the normal/default value, explaining `Normally {normal}.` (and help text when present). When nothing differs, it displays `Nothing. These are the normal rules.`
3. **This mode** (`this_mode`): active rules restricted to specific `modes`, grouped by `HostingGroup::titleKey`.
4. **Everyone** (`everyone`): shared rules with empty `modes`, grouped by `HostingGroup::titleKey`.

Rules listed in `RulesSnapshot::host_only_rule_keys` are omitted from player-facing tabs. Values update live while the viewer is open, while keeping the selected rule ID pinned when it remains visible.

### Non-Interactive Rules Pop-Up

`RulesPopupController` drives a compact card (`OverlayFrameState::rules_popup`) rendered without a screen scrim:

- Does **not** capture keyboard, mouse, controller, or text input (`compute_input_capture()` stays all `false`).
- Closes immediately whenever the Quick Menu or another menu opens.
- Waits `1.5s` (`kSettleSec`) after mode switches, auto-hides after `15.0s` (`kShowSec`), stays quiet in relaxed modes when no rules are changed, re-shows at round start only when the changed-rule signature changes, and supports host-triggered force display via `host_show_counter`.
- Can be turned off locally with `RulesPopupController::set_enabled(false)` (exposed in the Settings tab as `Rules pop-up`), preventing even host force-shows from appearing.
- Positioned below the status pill and toasts while avoiding `SafeZones` and hiding during photo mode, chat, quick menu, and emote wheel.
- All text fields pass through `sanitize_overlay_frame()` before drawing.

## Related Docs

- [Architecture](architecture.md)
- [Input, Hints, and Controller Keyboard](input.md)
- [Manifest and Session](manifest-and-session.md)
- [Translations](translations.md)
