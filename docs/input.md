# Input, Hints, and Controller Keyboard

How `psynet-ui` separates navigation actions from typed text, prevents stuck keys in the game, renders device-matched hints, and supports typing with a controller.

## Input Actions and Text

- [`include/psynet_ui/input.h`](../include/psynet_ui/input.h) splits input into semantic `UiAction` values (`Up`, `Down`, `Left`, `Right`, `Pick`, `Back`, `Extra`, `Secondary`, `PrevTab`, `NextTab`, `ToggleQuickMenu`, `ToggleChat`, `ToggleRoster`, `OpenInvite`, `Paste`, `Backspace`, `Delete`, `Confirm`) and OS-translated UTF-8 text (`InputFrame::utf8_text`, `text_from_os = true`).
- Lists react to `UiAction` values (arrows, WASD, D-pad, left stick, mouse click/wheel). Text fields accept UTF-8 text directly and ignore typing keys (`W`, `A`, `S`, `D`, `Space`, `F`, `/`) as navigation actions so German, French, and other layouts type the right characters.
- `us_layout_fallback_text()` is kept only as an explicit opt-in fallback (`allow_us_fallback = true`) when OS text events are unavailable.
- Canonical physical key names (`"F2"`, `"KeyE"`, `"ArrowUp"`, `"Enter"`, `"Escape"`, `"Tab"`, `"PadSouth"`, etc.) match the direction shared with [Psylaunch#28](https://github.com/coreydwillis/Psylaunch/issues/28). Games and players can rebind any action, including `F2` (`ToggleQuickMenu`), via `InputBindings::bind()` or `InputBindings::apply_manifest_keys()`.
- `InputProcessor` applies one shared repeat policy (`0.35s` initial delay, `0.09s` repeat interval) and ignores any action that was already held when a panel opened until it is released.
- `erase_last_utf8_codepoint()`, `sanitize_paste_text()`, and `append_utf8_bounded()` keep edits on whole UTF-8 codepoint boundaries and handle `Ctrl+V` or host-requested paste safely.

## Keeping Input from the Game

- `InputGate::filter_for_game()` hides only new presses made while capturing. Keys held before the panel opened continue through, and releases always reach the game so closing a panel never leaves a key stuck.
- A key pressed while capturing stays hidden until it is released, even after the panel closes.
- Hiding stops immediately if the window loses focus (`focused == false`), the game's own menu opens (`game_menu_open == true`), or frames stall (`dt_sec < 0` or `dt_sec >= 0.5s`).
- Platform-specific XInput and SDL 1.2 filters live outside the core headers in [`include/psynet_ui/pad_platform_helpers.h`](../include/psynet_ui/pad_platform_helpers.h).

## Device Hints and Button Shapes

- [`include/psynet_ui/hints.h`](../include/psynet_ui/hints.h) replaces string word swaps with `{action}` templates such as `{pick} Join  {back} Close`, which stay valid across translations.
- `HintDeviceTracker` switches between `KeyboardMouse` and `Gamepad` within one frame of real input and ignores stick drift below `kPadStickPush` (`18000`) and tiny mouse jitter.
- Supports Xbox, PlayStation, Nintendo, and Steam Deck button labels using `psynet-ui`'s own simple theme-colored vector shapes (`KeyCap`, `Circle`, `Pill`, `DPad`, `Diamond`) via `draw_button_glyph()`.

## Controller On-Screen Keyboard

- [`include/psynet_ui/screen_keyboard.h`](../include/psynet_ui/screen_keyboard.h) shows only while `InputDevice::Gamepad` is active, and a real keyboard keeps working at the same time.
- Pages: `Lower`, `Upper`, `Symbols`, and `Accents` (UTF-8 German, French, Spanish, and Polish letters), cycled via `LB`/`RB` or `PAGE`.
- Field layouts: `Text`, `RoomCode` (uppercase and digits, no space), `Address` (host/port/path characters), and `Password` (masked via `format_field_display()` with a `SHOW`/`HIDE` toggle).
- When `system_keyboard_available` is `true` (such as on Steam Deck), `should_show_on_screen()` returns `false` and `should_request_system_keyboard()` signals the game to open the platform keyboard instead.

## Related Articles

- [Architecture](architecture.md)
- [Manifest and Session](manifest-and-session.md)
- [Theming](theming.md)
