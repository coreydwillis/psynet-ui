# Chat, Slash Commands, and HUD

How `psynet-ui` manages in-game chat, game-registered slash commands, and HUD visibility, layout, and safety ([#13](https://github.com/coreydwillis/psynet-ui/issues/13)).

## Chat Console (`chat_console.h`)

`ChatController` runs entirely in the headless core and works with keyboard/mouse or gamepad (`ScreenKeyboard` fallback, or OS system keyboard notification when `system_keyboard_available` is true).

- **UTF-8 movable cursor:** `Left`/`Right` step by whole UTF-8 codepoints, `Home`/`End` jump to start/end, `Backspace` and `Delete` erase whole codepoints, and `ChatOverlayState::cursor_pos` maps cleanly into the masked display string during rendering.
- **Network-aligned byte limit:** Input length is bounded in UTF-8 bytes (`kDefaultChatMaxBytes = 96`, matching Brain Tumbler and DCotE) so accented and Cyrillic text can never silently overflow the wire limit or split a codepoint. The hint bar shows live `{used}/{max} B` usage and switches to a limit warning when characters or pasted text do not fit.
- **Sender attribution and anti-spoofing:** `push_player_message()` accepts only `MessageKind::Chat` or `MessageKind::Whisper` (anything else is forced to `MessageKind::Chat`), sanitizes the sender name, and fills in the localized default sender if blank so a player cannot disguise chat as a system notice.
- **Mute and word filter:** Messages from locally muted IDs or `SessionSnapshot::muted_player_ids` are dropped. `ChatWordFilter` supports `Off`, `Mask`, and `Block` modes with ASCII case-insensitive whole-word matching (adapted from `DCotE-Launcher/src/multiplayer/mp_chat_filter.h`), plus an optional game callback for custom rules.
- **Delivery and rate-limit feedback:** Local sliding-window rate limiting blocks spam before dispatch when configured. Synchronous or asynchronous `Failed`/`Denied` results in `OverlayHostSnapshot::action_updates` surface as localized `MessageKind::Alert` entries.
- **Burst safety:** Recent messages are held in a bounded ring buffer (`kMaxMessages = 100`). Toast rendering keeps the newest active messages visible and chat height is capped at 6 visible rows while scrolling to the newest lines.

## Slash Commands (`SlashCommandRegistry`)

- Games register commands with a name, optional aliases, help text, `host_only` flag, `secret_args` flag, and typed arguments (`Text`, `PlayerName`, `Choice`, `Password`).
- `/help` and `/help <command>` are built in and handled locally. All other commands belong to the game.
- Unknown commands show a local-only error containing only the command token (never its arguments) and are never sent as chat.
- `Tab` completes command names, `/help <command>`, player names from `SessionSnapshot::players`, and choice values. Autocomplete and ghost text are suppressed for secret commands and when the cursor is not at the end of the line.
- **Password secrecy:** Arguments for `/password`, `/pass`, and any registered command with `secret_args` or `SlashArgKind::Password` are masked in `ChatOverlayState::input_text`, omitted from history, suppressed from failure echo messages, wiped with `secure_wipe()` after submission/cancel/destruction, and never written to draw lists or logs.

## HUD Controller and Layout (`hud_controller.h`, `layout.cpp`)

`HudController` combines `OverlayHostSnapshot`, optional `ChatController`, and passive `CustomHudPanel` cards into an `OverlayFrameState`.

- **Per-element switches:** `HudVisibility` exposes toggles for FPS, status, toasts, roster, mode card, center alert, hotkeys, radar, crosshair, and custom panels, plus `compact_preset()` and `photo_mode_preset()`.
- **Game menu hiding:** When `OverlayFrameState::game_menu_open` is true, `build_overlay_draw_list()` returns an empty `DrawList` and `compute_input_capture()` returns all false.
- **Radar shapes and safe zones:** Every `RadarBlipKind` uses a distinct shape alongside color (diamond for `Ping`, triangle for `Seeker`, square for `Objective`, circle for `Teammate`). `layout.cpp` tracks occupied HUD rectangles, lifts the radar above the hotkey strip and chat box, shifts pills/toasts/mode cards/alerts around `SafeZones` and other HUD elements, avoids drawing over the roster scrim, and drops whole hotkey hints with `fit_hotkeys()`.
- **FPS > 999:** The FPS pill reserves width for at least three digits while displaying values up to `kMaxFps` (`9999`).
