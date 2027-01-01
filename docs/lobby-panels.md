# Lobby, Host, Profile, and Character Panels

`psynet_ui::core` implements the pre-game overlay panels in two headless, socket-free controllers:

- `LobbyPanelsController` ([`lobby_panels.h`](../include/psynet_ui/lobby_panels.h), [`lobby_panels.cpp`](../src/core/lobby_panels.cpp)) - Join browser, Join by Code, Room Details, Password Prompt, Server Picker, and Discard Guard.
- `HostProfilePanelsController` ([`host_profile_panels.h`](../include/psynet_ui/host_profile_panels.h), [`host_profile_panels.cpp`](../src/core/host_profile_panels.cpp)) - Host Quick, Host Advanced, Modes, Worlds, Rules, Save Slots, Room Name, Room Code, Host Password, Profile, searchable dock-left Characters, and Discard Guard.

All network I/O stays outside `psynet_ui::core` (see [Architecture](architecture.md)): room data flows in through `OverlayHostSnapshot::lobby` and `OverlayHostSnapshot::catalog`, and user intent leaves via `OverlayAction` and `HostServices`.

## Join, Code, Details, Password, and Server Picker (`LobbyPanelsController`)

- **Join Browser (`Online`, `Local`, `Saved`):** Search, filter (`all`, `hide_full`, `open_no_pw`), sort (`players`, `ping`), favorites, and directory states (`Loading`, `Ready`, `Empty`, `Offline`, `Slow`).
  - `sanitize_lobby_snapshot()` enforces caps (`64` rooms per list, `kMaxServers = 32`), drops malformed endpoint addresses via `is_valid_endpoint_addr()`, and forces `is_local = false` on `online_rooms` and `true` on `local_rooms`.
  - Local room `stable_key()` includes the room code so distinct LAN rooms stay unambiguous.
- **Join by Code & Invite Links:** Parses `RoomCode`, `CodeAtHost`, `DirectAddress`, and scheme-allowlisted invite links (with optional `#FINGERPRINT` on `CodeAtHost` and `DirectAddress`; fragments rejected on plain `RoomCode`). Offers clipboard invite paste via `HostServices::read_text` when available.
- **Room Details:** Shows room metadata, host ping, version mismatch (`local_protocol_version` check repeated at dispatch), server mismatch (`other_server` compared against queried and active server), and fingerprint mismatch (absent fingerprint treated as mismatch when invite is pinned).
- **Password Prompt:** Uses `SecretTextField` with a 128-byte UTF-8 cap (`append_password_bounded()`). Cleared and kept open on immediate `WRONG_PASSWORD`. Temporary secret buffers are wiped with `secure_wipe()`.
- **Server Picker:** Lists configured and recent servers, supports adding custom addresses, pinging, and switching active server.

## Host, Profile, and Characters (`HostProfilePanelsController`)

- **Quick & Advanced Host:** Quick Host exposes Mode, World (when `mode.picks_world` is true), Save Slot, Visibility, Password, Start Room, and All Settings. Advanced Host adds Rules, Room Name, and Room Code (hidden when visibility is `LocalNetwork`).
- **Hosting Options Integration:** Modes, worlds, and rules load from `HostingOptions` (`schemas/hosting-options.schema.json`). Rules filter by active mode, platform, and environment. Supports `Toggle`, `Choice`, `Number`, and `Text` rules with `Extra` (`R` / `Y`) reset-to-default.
- **Save Slots:** Shows slot summaries and empty state. Clearing a non-empty slot uses a two-step release-gated confirmation on `Extra` or `Secondary` (must release after arming before a second press dispatches `ClearSaveSlot` with `confirmed = true`). Empty slots ignore clear requests.
- **Room Code & Random Generation:**
  - `validate_host_room_code()` allows empty input (auto-generated each launch) or 4-32 `[A-Za-z0-9_-]` characters, rejecting leading dashes, all digits, `LOCALHOST`, and game-supplied blocked words.
  - `generate_random_room_code()` draws from game-supplied alpha words (2-12 chars) with neutral fallbacks (`SKY`, `STAR`, `WAVE`, `SPARK`, `ECHO`, `PULSE`, `NODE`, `PORT`). Public rooms use `WORD-NNN`; unlisted rooms use `WORD-XXXXXXXX` from an unambiguous alphabet containing at least one digit.
  - Handles immediate and async `TAKEN` / `ROOM_CODE_TAKEN` failures.
- **Host Password:** Uses `SecretTextField`, enforces the 128-byte UTF-8 limit across typing, paste, and controller keyboard input, masks display text, never saves to `HostServices`, never exposes raw text to `DrawList` or `AccessibilityAnnouncer`, and calls `secure_wipe()` on dispatched action values after `host.dispatch()`.
- **Profile:** Edits player name with `validate_player_name()` (1-32 UTF-8 bytes, rejects `|`, control chars, and blocked names; surfaces `BLOCKED_NAME` and `INVALID_NAME` errors), opens Characters, and links to Server Picker (`lobby.open_servers`).
- **Dock-Left Characters:** Sets `QuickMenuOverlayState::dock_left = config.dock_characters_left` (zero scrim, left-anchored, width <= 44% of screen) so the game can show a live 3D character preview on the right.
  - Supports live type-to-filter search, first-`Esc` clear vs second-`Esc` back, controller `X` toggling `ScreenKeyboard`, `Left`/`Right` group jump, `Extra` random pick, and a `0.25s` preview dwell settle (`preview_ready()`).
  - Persists up to `kMaxRecentCharacters` (`6`) recent picks.
- **Discard Guard:** Leaving any dirty text/password input view opens `ConfirmDiscard` (`Keep Editing` vs `Discard`).

## Persisted Setting Keys (Non-Secret Only)

| Controller | Keys |
| :--- | :--- |
| `LobbyPanelsController` | `psynet.lobby.favorites`, `psynet.lobby.recent_rooms`, `psynet.lobby.join_filter`, `psynet.lobby.join_sort`, `psynet.lobby.active_server`, `psynet.lobby.recent_servers` |
| `HostProfilePanelsController` | `psynet.host.mode`, `psynet.host.world`, `psynet.host.visibility`, `psynet.host.room_name`, `psynet.host.room_code`, `psynet.host.save_slot`, `psynet.host.rules`, `psynet.profile.name`, `psynet.profile.character`, `psynet.profile.recent_chars` |

Rule keys containing `password`, `secret`, or `token` (case-insensitive) are filtered out of serialization, deserialization, counts, and rendered rows.

## Security and Privacy Rules

- Never persist room passwords or secret rule values through `HostServices`.
- Never include raw passwords in `DrawList`, `HostRoomRequest`, notices, or `AccessibilityAnnouncer` events.
- Wipe temporary secret buffers and closed `SecretTextField` storage with `secure_wipe()`.
- Validate all untrusted strings and endpoint addresses before display or dispatch.

## Tests and Golden DrawLists

- `tests/test_lobby_panels.cpp` (14 golden files: `tests/golden/lobby_join_*.txt`, `lobby_room_details_*.txt`, `lobby_password_prompt.txt`, `lobby_servers.txt`, `lobby_confirm_discard.txt`).
- `tests/test_host_profile_panels.cpp` (10 golden files: `tests/golden/lobby_host_*.txt`, `lobby_profile*.txt`, `lobby_characters_dock_left.txt`).
