# Optional `psynet_directory` Library

`psynet_directory` is an optional C++17 library (with a C99/MSVC-C ABI) that implements the client side of the PsyNet UDP directory protocol (`PSYRELAY1`). It lives strictly outside `psynet_ui::core` so the overlay core stays free of sockets and OS networking headers.

What stays in each game: joining, `PSYRELAY1`/`PSY2` relay traffic, encryption, chat delivery, LAN discovery, and game sync.

## Targets

Built when `-DPSYNET_UI_BUILD_DIRECTORY=ON` (default `ON`):

- `psynet_ui::directory_static` (`libpsynet_directory_static.a` / `.lib`)
- `psynet_ui::directory_shared` (`libpsynet_directory.so` / `.dylib` / `.dll`, exporting only `psynet_dir_*`)
- `psynet_directory_probe` (when `PSYNET_UI_BUILD_TOOLS=ON`)

## Headers

- [`include/psynet_directory/protocol.h`](../include/psynet_directory/protocol.h) - Pure C++17 parser, validators, request builders, and `psynet_ui::RoomEntry` converters. Zero socket or OS headers.
- [`include/psynet_directory/directory.h`](../include/psynet_directory/directory.h) - `DirectoryClient` running all network I/O on a background thread with non-blocking `poll_results()`, timeouts, cancellation, IPv4/IPv6 support, and `apply_directory_event()`.
- [`include/psynet_directory/directory_c_api.h`](../include/psynet_directory/directory_c_api.h) - Stable C99/MSVC-C ABI (`psynet_dir_*`).

## Supported Protocol Operations

- `LIST3` with `LIST_CHALLENGE` answered from the same UDP socket within 4 seconds, deduplication, and `LIST_END` count tracking (retries once by default if incomplete or timed out).
- `LOOKUP3` with `LIST_CHALLENGE` on the same UDP socket, returning `ROOM` or `NOTFOUND`.
- `PING` returning `PONG` (public/total room counts, server label, MOTD, and measured RTT).
- `MENU` / `MENU_LEAVE` presence with initial `LIST_CHALLENGE` on the same UDP socket.
- Error replies: `UNSUPPORTED_GAME`, `UPDATE_REQUIRED`, `RATE_LIMIT`, `NOTFOUND`, `ROOM_CLOSED`, `TAKEN`, `FULL`, `ROOM_BUSY`, `INVALID_NAME`, `INVALID_ROOM`, and `BLOCKED_NAME`.

## Zero-Traffic Rule

While the Join panel is closed (`set_join_panel_open(false)`, the default):

- Non-forced `request_list()` returns `0` and sends zero packets.
- Periodic background polling is off unless the player enables `set_background_polling_enabled(true, server)`.
- Menu presence is off unless the player enables `set_menu_presence_enabled(true, config)`.

Explicit `request_lookup()` and `request_ping()` calls still run off the caller's thread when triggered by the user.

## Testing

- Unit and fixture tests (`tests/test_directory_protocol.cpp`): verifies every entry in `tests/fixtures/psynet_protocol.json` (shared with Psylaunch's Python, Swift, and C# clients), extra reply types, IPv4/IPv6 endpoint parsing, request builders, and zero-traffic suppression.
- Pure C99 ABI test (`tests/test_directory_c_api.c`).
- Live contract tests (`tests/test_directory_contract.py` + `.github/workflows/directory-contract.yml`): runs `psynet_directory_probe` against the pinned `coreydwillis/psynet-server` release (`v2.9.0`, commit `8290993fd9cb4edf44579180c448ea7eaa2b852a`).
