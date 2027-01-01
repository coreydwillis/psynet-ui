# Architecture

How `psynet-ui` is divided, what is built today, and how it fits with the other PsyNet projects.

## Layers

```text
Game                Modes, characters, network, game rules
  |  data in (OverlayHostSnapshot), actions out (OverlayAction)
Host interface      C++17 boundary (built: #3); C ABI wrapper (built: #10)
  |
Core                Panels, safe-zone layout, input, themes, draw list
  |  draw list (token-colored primitives and text runs)
Backend             OpenGL 2.1, Direct3D 9, Metal/Vulkan host, or TriangleRecorder
```

- **Game** - Owns the session, rules and permissions. It passes snapshots and `SafeZones` into the overlay and handles player actions. Hiding a host-only row is a convenience, never a security check.
- **Host interface** - C++17 boundary (`host_interface.h`, `host_interface.cpp`) separating game code from overlay layout and rendering ([#3](https://github.com/coreydwillis/psynet-ui/issues/3)), wrapped by the stable C ABI and header-only C++17 wrapper ([#10](https://github.com/coreydwillis/psynet-ui/issues/10)).
- **Core (`psynet_ui::core`)** - Converts `OverlayFrameState`, `Theme` and optional `TextMeasurer` into a deterministic `DrawList` of token-colored geometry, clip rects and fitted UTF-8 text runs ([#2](https://github.com/coreydwillis/psynet-ui/issues/2), [#5](https://github.com/coreydwillis/psynet-ui/issues/5), [#8](https://github.com/coreydwillis/psynet-ui/issues/8)).
- **Backend** - Draws the `DrawList` (or tessellated triangles from `TriangleRecorder`) and restores the game's graphics state. Backends hold no layout, color or font choices ([#18](https://github.com/coreydwillis/psynet-ui/issues/18), [#19](https://github.com/coreydwillis/psynet-ui/issues/19), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)).

## Rules

- The core includes no graphics, window or game headers. `tools/check_repository.py` checks `include/` and `src/core/` automatically.
- No hardcoded colors, font names or commercial game terms appear outside `src/core/theme_defaults.cpp` (and provenance/mapping docs).
- No code in `include/` or `src/core/` searches English text to choose message colors, status indicators, row tones, risky warnings, confirmation prompts or photo-mode alerts ([#8](https://github.com/coreydwillis/psynet-ui/issues/8)). `tools/check_repository.py` checks for common text-sniffing patterns.
- Every message kind and status state pairs color with a non-color marker (`[i]`, `[+]`, `[!]`, `[*]`, `[Chat]`, `[W]`, `[<>]`, `[Ev]`, and distinct status shapes).
- The game decides what is allowed. Slow or failed actions return `Pending`, `Failed` or `Denied` and never block a frame.
- Features owned by a single game (emotes, portals, radio, merits) stay as game rows or optional modules, never core host-interface types.
- The same state, theme and time inputs produce the same `DrawList` across Windows, macOS and Linux (32-bit and 64-bit).
- Text from other players is untrusted ([#15](https://github.com/coreydwillis/psynet-ui/issues/15)).
- User-facing core text lives in `strings/en.strings.json` (matching Psylaunch's `schemas/strings.schema.json`), not hardcoded in C++ ([#16](https://github.com/coreydwillis/psynet-ui/issues/16)).

## Targets and Core Modules

| Target / Module | What it provides | Status |
| :--- | :--- | :--- |
| `psynet_ui::core` (`version.h`, `ui_scale.h`) | Version constants and 1280x720 scaling (`50%` to `200%`, minimum `640x420` layout room) | Built today |
| `psynet_ui::core` (`mode_hud_types.h`, `hud_layout.h`) | Structured `MessageKind`, `StatusState`, `HudToast`, `MenuRow`, `MenuRowTone`, non-color tags, `Rect`, data-driven `SafeZones`, overlap helpers | Built today |
| `psynet_ui::core` (`strings.h`, `strings.cpp`, `strings/*.strings.json`) | Embedded English catalog, Psylaunch `strings.schema.json` loader, layered game overrides, named `{placeholders}`, plural rules, live locale switching, UTF-8 uppercasing, `psynet-server` error code mapping | Built today |
| `psynet_ui::core` (`host_interface.h`, `host_interface.cpp`) | `OverlayHostSnapshot`, `SessionSnapshot`, `CatalogSnapshot`, `HudSnapshot`, `MenuTab`, `OverlayAction`, `HostServices`, `InputCaptureRequest`, `IOverlayHost` and `OverlayHostBridge` | Built today |
| `psynet_ui::core` (`manifest.h`, `hosting_options.h`, `session_files.h`) | Overlay manifest validator, pinned Psylaunch `hosting-options.json` loader/filter, provisional `psynet-session.json` loader and atomic `psynet-status.json` writer | Built today |
| `psynet_ui::core` (`input.h`, `hints.h`, `pad_input.h`, `screen_keyboard.h`, `overlay_mouse.h`) | Action/text split, `InputBindings`, `InputProcessor`, `InputGate`, `{action}` hints, vector glyphs, multi-page controller keyboard and core input filters | Built today |
| Optional platform helpers (`pad_platform_helpers.h`) | XInput (Windows) and SDL 1.2 (Linux) controller filter helpers kept outside core API | Built today |
| `psynet_ui::core` (`theme.h`, `theme_defaults.cpp`, `theme.cpp`) | Layered JSON theme resolution, override serialization, WCAG 2.1 contrast validator, nearest-passing-color suggestion, font-free import/export | Built today |
| `psynet_ui::core` (`theme_settings.h`, `theme_settings.cpp`) | In-game theme settings controller, live `ThemePreviewOverlayState`, RGBA sliders, hex input, font picker, UI scale, accessibility tab, 15s revert, startup reset hold | Built today |
| `psynet_ui::core` (`accessibility.h`, `accessibility.cpp`) | Reduced-motion detection, Machado 2009 CVD simulator, OKLab distance, Rec. 709 grayscale luma, bounded plain-text `AccessibilityAnnouncer`, one-handed presets and dynamic help lines | Built today |
| `psynet_ui::core` (`draw_list.h`, `layout.h`, `triangle_recorder.h`) | Token-based `DrawList`, deterministic layout engine, canonical text formatter, clipped triangle tessellation | Built today |
| `psynet_ui::core` (`font.h`, `font.cpp`, `bundled_font_stub.cpp`) | Strict RFC 3629 UTF-8 helpers, bundled Liberation Mono 2.1.5 (SIL OFL 1.1) via `stb_truetype`, 1/64px-quantized metrics, 4-tier fallback, LRU atlas, `wrap_text_utf8()` | Built today |
| `psynet_ui::core` (`untrusted.h`, `untrusted.cpp`) | Untrusted text sanitizer, list/numeric caps, link origin guard, invite parser, `SecretTextField` wiping, privacy masking, bug-report redaction | Built today |
| `psynet_ui::core` (`quick_menu.h`, `rules_viewer.h`, `radial_wheel.h`) | Quick Menu (multiplayer and `QuickMenuOptions::single_player()`), Player List/Actions, Recent Messages view, hold-to-confirm option, 4-tab rules viewer and pop-up, reusable single-player/multiplayer radial selection wheel, passive `CustomHudPanel` corner mini-cards | Built today |
| `psynet_ui::core` (`chat_console.h`, `hud_controller.h`) | UTF-8 byte-bounded chat console, word filter, game-registered slash commands (`/help`, autocomplete, password masking), `HudVisibility` switches, compact/photo mode, burst-safe toast queue, recent messages history, and roster toggle | Built today |
| `psynet_ui::core` (`lobby_panels.h`, `host_profile_panels.h`) | Join browser (`Online`/`Local`/`Saved`), Join by Code, Room Details, Password Prompt, Server Picker, Host Quick/Advanced/Modes/Worlds/Rules/Save Slots, Profile, searchable dock-left Characters, and Discard Guard | Built today |
| `psynet_ui::clipboard` (`clipboard.h`, `src/clipboard/clipboard.cpp`) | Optional OS clipboard helper (Windows API, or system tools on Linux/macOS) | Built today |
| `psynet_ui_render_samples` (`tools/render_samples.cpp`) | Headless software preview renderer (`DrawList` -> `TriangleRecorder` -> PPM/PNG) | Built today |
| `psynet_ui::c_static`, `psynet_ui::c_shared`, `psynet_ui::c_cpp` (`c_api.h`, `c_api_cpp.h`) | Stable C99/MSVC-C ABI (static and shared with hidden non-API symbols) and header-only C++17 wrapper | Built today |
| Platform backends | OpenGL 2.1, Direct3D 9, Metal/Vulkan host bridge | Planned ([#18](https://github.com/coreydwillis/psynet-ui/issues/18), [#19](https://github.com/coreydwillis/psynet-ui/issues/19), [#20](https://github.com/coreydwillis/psynet-ui/issues/20)) |

## Host Interface Extraction Map

The tables below classify every `BrainMenu::Panel` value (20) and every `MenuActionId` value (100) from Brain Tumbler (`97527de`) into **Core panel / action**, **Game row**, or **Optional module**.

### `BrainMenu::Panel` Values (20)

| Brain Tumbler `Panel` | Classification | Mapping in `psynet-ui` |
| :--- | :--- | :--- |
| `None` | Core state | `OverlayPanelKind::None` (overlay closed) |
| `HostStart` | Core panel | Start/Host flow ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Stories` | Core panel | `OverlayPanelKind::SaveSlots` (`CatalogSnapshot::save_slots`) |
| `StoryCopies` | Core panel | `OverlayPanelKind::SaveSlots` secondary view/action |
| `HostMode` | Core panel | `OverlayPanelKind::Modes` in host flow ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Host` | Core panel | Advanced host configuration ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Modes` | Core panel | `OverlayPanelKind::Modes` (`CatalogSnapshot::modes`) |
| `Worlds` | Core panel | `OverlayPanelKind::Worlds` (`CatalogSnapshot::worlds`) |
| `Rules` | Core panel | `OverlayPanelKind::Rules` (`CatalogSnapshot::rules`, read-only for clients) |
| `JoinOnline` | Core panel | Online browser ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `JoinLocal` | Core panel | LAN browser ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Rooms` | Core panel | Saved/recent rooms ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Room` | Core panel | Room details, code, fingerprint and password prompt ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Typing` | Core panel | Text input / chat prompt with controller keyboard ([#7](https://github.com/coreydwillis/psynet-ui/issues/7)) |
| `Profile` | Core panel | Player profile and identity ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Characters` | Core panel | `OverlayPanelKind::Characters` (`CatalogSnapshot::characters`) |
| `Options` | Core panel | Overlay scale, theme and accessibility settings ([#14](https://github.com/coreydwillis/psynet-ui/issues/14), [#17](https://github.com/coreydwillis/psynet-ui/issues/17)) |
| `Servers` | Core panel | Directory and relay picker ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) |
| `Help` | Core panel | Help index / rules notice ([#12](https://github.com/coreydwillis/psynet-ui/issues/12)) |
| `HelpPage` | Core panel | Help detail notice ([#12](https://github.com/coreydwillis/psynet-ui/issues/12)) |

### `MenuActionId` Values (100)

| Brain Tumbler `MenuActionId` | Classification | Mapping in `psynet-ui` |
| :--- | :--- | :--- |
| `SwitchCharacter` | Core action | `OverlayActionKind::PickCharacter` |
| `BrowseCharacters` | Core panel | `OverlayPanelKind::Characters` |
| `OpenChat` | Core panel | `ChatOverlayState` (`OverlayActionKind::SendChat` / `RunSlashCommand`) |
| `ToggleRadar` | Core panel | Core HUD radar toggle |
| `ToggleCompactHud` | Core panel | Core HUD compact-mode toggle |
| `ShowLeaderboard` | Core panel | Roster / scoreboard view |
| `ShowProfile` | Core panel | Core profile panel |
| `ToggleProfile` | Core panel | Core profile card toggle |
| `ToggleReady` | Core action | `OverlayActionKind::ToggleReady` |
| `ShowInvite` | Core panel | Core invite panel |
| `ChooseMode` | Core panel | `OverlayPanelKind::Modes` |
| `CycleMode` | Core action | `OverlayActionKind::SelectMode` |
| `StartRound` | Core action | Host round control row (`host_only = true`) |
| `StopRound` | Core action | Host round control row (`host_only = true`) |
| `ToggleLobbyLock` | Core action | Host room lock toggle (`host_only = true`) |
| `LeaveMultiplayer` | Core action | `OverlayActionKind::LeaveSession` (`needs_confirm = true`) |
| `OpenInvites` | Core panel | Core invite menu |
| `CopyInvite` | Core action | `OverlayActionKind::CopyInvite` (`required_service = "clipboard"`) |
| `CopyCode` | Core action | `OverlayActionKind::CopyRoomCode` (`required_service = "clipboard"`) |
| `ToggleInvitePassword` | Core action | Host room password toggle (`host_only = true`) |
| `OpenHelp` | Core panel | Core help notice |
| `ReadRules` | Core panel | `OverlayPanelKind::Rules` (read-only for clients) |
| `ShowRules` | Core action | Host broadcast rules notice (`host_only = true`) |
| `ToggleRulesPopup` | Core action | Rules popup preference (`host_only = true`) |
| `QuickEmote` | Optional module | Emote wheel module (excluded from `HudSnapshot`) |
| `RadioNext` | Optional module | Radio module |
| `RadioStop` | Optional module | Radio module |
| `RadioAuto` | Optional module | Radio module |
| `RadioShuffle` | Optional module | Radio module |
| `RadioRepeat` | Optional module | Radio module |
| `RadioBrowse` | Optional module | Radio module |
| `RadioQueueNext` | Optional module | Radio module |
| `RadioQueueClear` | Optional module | Radio module |
| `ShowMerits` | Optional module | Merits module |
| `CycleMeritTitle` | Optional module | Merits module |
| `DropTownPortal` | Optional module | Portal / travel module |
| `DropCuPortal` | Optional module | Portal / travel module |
| `OpenWarpPortal` | Optional module | Portal / travel module |
| `CloseMyPortal` | Optional module | Portal / travel module |
| `EnterPortal` | Optional module | Portal / travel module |
| `ToggleHubPortal` | Optional module | Portal / travel module |
| `VisitCollectiveUnconscious` | Optional module | Travel / realm module |
| `InviteDiscord` | Optional module | External link row (`required_service = "open_link"`) |
| `DropTeamCheckpoint` | Game row | `MenuRow` -> `CustomGameAction` |
| `WarpToTeamCheckpoint` | Game row | `MenuRow` -> `CustomGameAction` |
| `ReturnToHub` | Game row | `MenuRow` -> `CustomGameAction` |
| `SaveCoopProgress` | Game row | `MenuRow` -> `CustomGameAction` / `SelectSaveSlot` |
| `KeepStory` | Game row | `MenuRow` -> `CustomGameAction` |
| `DropPing` | Game row | `MenuRow` -> `CustomGameAction` |
| `WarpToTeammate` | Game row | `MenuRow` -> `CustomGameAction` |
| `ToggleSpectate` | Game row | `MenuRow` -> `CustomGameAction` |
| `NextSpectateTarget` | Game row | `MenuRow` -> `CustomGameAction` |
| `TogglePhotoMode` | Game row | `MenuRow` -> `CustomGameAction` (`ModeHudPanel::photo_mode`) |
| `StartReadyCheck` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `VoteYes` | Game row | `MenuRow` -> `CustomGameAction` |
| `VoteNo` | Game row | `MenuRow` -> `CustomGameAction` |
| `AcceptDuel` | Game row | `MenuRow` -> `CustomGameAction` |
| `DeclineDuel` | Game row | `MenuRow` -> `CustomGameAction` |
| `Unstuck` | Game row | `MenuRow` -> `CustomGameAction` |
| `CycleMatchWins` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleAutoStart` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleRoundBreak` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ModeSetting` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`, `action_arg` = index) |
| `ShowLastRound` | Game row | `MenuRow` -> `CustomGameAction` |
| `RollRandomMode` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `TogglePartyPlaylist` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleChaosMutator` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `NextBossStage` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `SummonAll` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `ToggleCutscenes` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleFreeRoam` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleAllPowers` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleAllItems` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `TogglePlayerCollision` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleFriendlyFire` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`, `risky = true`) |
| `ToggleCoopRevive` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleReviveTime` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleHostMigration` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleSharedHealing` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleGravity` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CyclePlayerSpeed` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CyclePlayerScale` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleOneHitKo` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`, `risky = true`) |
| `ToggleEnemiesAttack` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleAttackPassiveAnimals` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `TogglePeacefulAggressiveAnimals` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleSharedOption` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`, `action_arg` = option id) |
| `StartCountdown` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `CycleDifficultyPreset` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleEnemyDamage` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleEnemyHealth` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleEnemySpeed` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `CycleHideTime` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ToggleCaughtSeekers` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `ResetScores` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`, `risky = true`, `needs_confirm = true`) |
| `PickChaos` | Game row | `MenuRow` -> `CustomGameAction` |
| `PickTeam` | Game row | `MenuRow` -> `CustomGameAction` |
| `ToggleChaosVote` | Game row | `MenuRow` -> `ChangeRule` (`host_only = true`) |
| `PlaylistShare` | Game row | `MenuRow` -> `CustomGameAction` (`host_only = true`) |
| `BossTimes` | Game row | `MenuRow` -> `CustomGameAction` |

## Worked Game Mappings

### Brain Tumbler F2 Tabs (7 tabs)

Each tab maps to a `MenuTab` in `OverlayHostSnapshot::tabs`, while shared lists populate `CatalogSnapshot`:

| Tab | Sections (`MenuRow::group`) | Example `MenuRow` flags and catalog links |
| :--- | :--- | :--- |
| `PLAY` | `WAITING FOR YOU`, `FRIENDS`, `GAME MODE`, `TOGETHER`, `GAME` | `ReadRules` opens `OverlayPanelKind::Rules`; `ChooseMode` opens `Modes`; `LeaveMultiplayer` sets `needs_confirm = true` |
| `INVITE` | `INVITE`, `ROOM` | `CopyInvite`/`CopyCode` set `required_service = "clipboard"`; `InviteDiscord` sets `required_service = "open_link"`, `hide_if_service_missing = true`; `ToggleLobbyLock` sets `host_only = true` |
| `CHARACTER` | `CHARACTER`, `MERITS` | `BrowseCharacters` opens `OverlayPanelKind::Characters`; merits rows remain game-owned optional module rows |
| `TRAVEL` | `GO TO`, `PORTALS`, `CHECKPOINT` | Portal and realm actions remain game rows or an optional travel module |
| `VIEW` | `SCORES`, `HUD` | `ToggleRadar`/`ToggleCompactHud` control HUD visibility; `ShowLeaderboard` displays `SessionSnapshot::players` |
| `MATCH` | `GAME MODE`, `THIS MODE`, `EVERYONE`, `IN THE PLAYLIST`, `RADIO` | `host_only = true` on the tab; `ResetScores` sets `risky = true`, `needs_confirm = true`; radio rows come from an optional module |
| `RULES` | `WORLD`, `PLAYERS`, `ENEMIES` | Populates `CatalogSnapshot::rules` (readable by clients, editable by host); `ToggleFriendlyFire` and `ToggleOneHitKo` set `risky = true` |

### DCotE Launcher `#117` (`mp_overlay.h`)

DCotE's clean-room structured overlay maps without changing a line of `psynet-ui` core:

| DCotE field (`mp_overlay.h`) | Mapping in `psynet-ui` |
| :--- | :--- |
| `hud[0..2]` (3 status/mode lines) | `HudSnapshot::status_text` and `ModeHudPanel::title` / `subtitle` / `role_banner` |
| `feed[i]` with `kind = 0` (info) | `HudToast{text, MessageKind::Info, ...}` (`[i]`) |
| `feed[i]` with `kind = 1` (join/leave) | `HudToast{text, MessageKind::JoinLeave, ...}` (`[<>]`) |
| `feed[i]` with `kind = 2` (item/event) | `HudToast{text, MessageKind::Event, ...}` (`[EV]`) |
| `feed[i]` with `kind = 3` (warning) | `HudToast{text, MessageKind::Alert, ...}` (`[!]`) |
| `roster[0..7]` (`slot`, `name`, `level`, `team`, `score`, `ping_ms`, `alive`) | `SessionSnapshot::players` (`PlayerEntry`) |
| Single-tab 8-action menu (`MpOverlayAction`) | One `MenuTab` (`"Quick Menu"`): `MP_OVL_ACT_TELEPORT`, `MP_OVL_ACT_LEAVE` (`needs_confirm = true`, replaces `leave_confirm`), and host-only rows (`host_only = true`) for `SAVE_COOP`, `DIFFICULTY`, `FRIENDLY_FIRE` (`risky = true`), `COOP_ENEMIES`, `START_ROUND`, `STOP_ROUND` |

## UI Scale and Safe Zones

Panels are laid out in a 1280x720 reference space and scaled to the real screen: 1.0x at 720p, 1.5x at 1080p, 2.0x at 1440p and 3.0x at 4K, multiplied by the player's UI Scale setting (`50%` to `200%`). At least 640x420 of layout room is always kept so every menu fits. See [`ui_scale.h`](../include/psynet_ui/ui_scale.h).

Games describe their own HUD elements through `SafeZones` (`BottomLeftHud`, `BottomRightHud`, `Custom` normalized `[0, 1]` rects). The layout engine automatically lifts the compass radar above bottom-left zones and open chat, hides the radar when a menu docks left or the mode card reaches it, and trims chat width and the hotkey strip to stay clear of bottom-right zones.

## The PsyNet Projects

| Project | Runs | Does |
| :--- | :--- | :--- |
| [psynet-server](https://github.com/coreydwillis/psynet-server) | On a server | Lists rooms and relays traffic |
| [Psylaunch](https://github.com/coreydwillis/Psylaunch) | Before the game | Installs, settings, hosting setups and starting the game |
| psynet-ui | Inside the game | Menus, chat and HUD |

Psylaunch and `psynet-ui` share `hosting-options.json` for modes, worlds and rules ([#4](https://github.com/coreydwillis/psynet-ui/issues/4)), `tests/fixtures/psynet_protocol.json` for directory packets and invites ([#9](https://github.com/coreydwillis/psynet-ui/issues/9)), and will align on `psynet-session.json`, `psynet-status.json` and shared theme tokens ([Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31)).

### PsyNet Client Split

Decided in [#9](https://github.com/coreydwillis/psynet-ui/issues/9):

| Part | Where |
| :--- | :--- |
| Panels that show rooms, pings and errors (zero sockets) | `psynet_ui::core` |
| Room list (`LIST3` + `LIST_CHALLENGE`), lookup (`LOOKUP3`), server ping (`PING`), and menu presence (`MENU` / `MENU_LEAVE`) | Optional `psynet_directory` library in `psynet-ui` (C++17 with a C ABI, tracked in [#44](https://github.com/coreydwillis/psynet-ui/issues/44)) |
| Joining, `PSYRELAY1` relay traffic, encryption, chat delivery, LAN discovery and game sync | Each game |

The Join panel ([#11](https://github.com/coreydwillis/psynet-ui/issues/11)) reads rooms strictly from `OverlayHostSnapshot`, populated by either `psynet_directory` or the game's own client (with local LAN rooms always supplied by the game).

## Performance Budgets, Memory Limits, and Thread Rules

Added in [#22](https://github.com/coreydwillis/psynet-ui/issues/22) and checked in CI by `tests/test_perf_and_budget.cpp`.

### Measured Baselines (Unchanged Frame, Linux x86_64 Release Build)

| Scenario | Measured CPU Time | Starting Budget |
| :--- | :--- | :--- |
| Idle (empty `DrawList`) | `0.06 us` | `< 100 us` (0.1 ms) |
| Normal HUD (4 cards) | `1.78 us` | `< 200 us` |
| Full panel (48 cards, 1280x720) | `17.57 us` | `< 500 us` (0.5 ms) |
| Full panel (48 cards, 3840x2160 4K) | `18.87 us` | `< 500 us` (0.5 ms) |

- An unchanged frame in `TriangleHandoff::build()` performs **0 heap allocations** (enforced by a scoped `operator new` counter when sanitizers are disabled).
- When `DrawList::commands` is empty, `Gl21Backend::render()` and `D3d9Backend::render()` return early without touching graphics state.

### Default Memory Limits

| Resource | Default Limit |
| :--- | :--- |
| `TriangleHandoffLimits::max_vertices` | `65,536` |
| `TriangleHandoffLimits::max_indices` | `196,608` |
| `TriangleHandoffLimits::max_commands` | `1,024` |
| `TriangleHandoffLimits::max_atlas_size` | `2,048 x 2,048` |
| `FontAtlasConfig` default atlas | `512 x 512` (bounded LRU eviction) |

### Thread Rules

- **Render thread only:** `Gl21Backend::render()`, `Gl21Backend::on_context_lost()`, `Gl21Backend::release_resources()`, `D3d9Backend::render()`, `D3d9Backend::on_device_lost()`, `D3d9Backend::on_device_reset()`, and `D3d9Backend::release_resources()`.
- **Any thread (via host synchronization):** preparing `OverlayHostSnapshot` data and calling `psynet_directory` request APIs (`request_list`, `request_lookup`, `request_ping`, `cancel_all`, `poll_results`).
- **Lock rules:** never hold a lock while doing network I/O, disk I/O, or calling back into the game (`IOverlayHost`). `psynet_directory` queues events on a separate mutex (`events_mu`) and performs all socket/DNS work outside locks.
- **Shutdown order:** call `release_resources()` while the graphics context/device is still valid, or `on_context_lost()` / `on_device_lost()` if the context/device is already gone. Shut down `DirectoryClient` before destroying the host window.

## Related Articles

- [Accessibility](accessibility.md)
- [C ABI and C++17 Wrapper](c-abi.md)
- [Fonts and UTF-8 Text](fonts.md)
- [Input, Hints, and Controller Keyboard](input.md)
- [Manifest and Session](manifest-and-session.md)
- [Untrusted Text, Secrets, and Privacy](security-and-privacy.md)
- [Theming](theming.md)
- [Project Guidance](../AGENTS.md)
- [Third-Party Code](../THIRD_PARTY.md)
