# Overlay Manifest, Hosting Options, and Session Files

How games describe their overlay, share hosting rules with [Psylaunch](https://github.com/coreydwillis/Psylaunch), and exchange session handoff files without coupling `psynet-ui` to any launcher.

## Overlay Manifest (`overlay-manifest.schema.json`)

Schema: [`schemas/overlay-manifest.schema.json`](../schemas/overlay-manifest.schema.json)
Sample: [`examples/manifests/skyline-sample.manifest.json`](../examples/manifests/skyline-sample.manifest.json)
API: [`include/psynet_ui/manifest.h`](../include/psynet_ui/manifest.h)

Each game ships a small JSON file describing:

- `schemaVersion`: integer `1`. Missing, non-integer, or newer major versions are refused with an explicit error message.
- `game_id`: lowercase identifier (`^[a-z0-9][a-z0-9_-]{1,31}$`).
- `display_name`: readable name (1 to 80 bytes).
- `protocol_version`: positive integer used to check compatibility with rooms and session requests.
- `max_players`: integer in `[1, 64]`.
- `invite_format` (optional): `scheme`, `style` (`uri_with_fingerprint`, `code_at_server`, or `code_only`), and `supports_fingerprint`.
- `default_theme` and `hosting_options` (optional): relative paths to the game's theme JSON and shared `hosting-options.json`.
- `safe_zones` (optional): up to 16 normalized `[0, 1]` rectangles (`bottom_left_hud`, `bottom_right_hud`, or `custom`).
- `default_keys` (optional): up to 32 action-to-key bindings (such as `quick_menu: "F2"`).
- `features` (optional): booleans toggling `lobby_browser`, `host_panel`, `quick_menu`, `rules_viewer`, `chat`, `slash_commands`, `radar`, `roster`, `controller_keyboard`, and `theme_settings`.

Validation rules:

- File size is capped at 256 KB and JSON nesting depth at 16.
- Wrong types return an error diagnostic naming the exact key (for example `max_players`, `safe_zones[0].x`, or `default_keys.quick_menu`).
- Unknown keys emit a warning diagnostic and are ignored so newer additive fields keep loading.
- Games can run `psynet-ui` standalone with zero launcher present.

## Shared Hosting Options (`hosting-options.schema.json`)

Schema: [`schemas/hosting-options.schema.json`](../schemas/hosting-options.schema.json) (pinned verbatim from `coreydwillis/Psylaunch` at `v0.1.0`, commit `49f0c87`)
Pin record: [`schemas/psylaunch-pin.json`](../schemas/psylaunch-pin.json)
Pinned examples: [`demo-game.hosting-options.json`](../examples/hosting/demo-game.hosting-options.json), [`stress-strings.hosting-options.json`](../examples/hosting/stress-strings.hosting-options.json)
API: [`include/psynet_ui/hosting_options.h`](../include/psynet_ui/hosting_options.h)

`psynet-ui` reads Psylaunch's `hosting-options.json` directly instead of inventing a second format:

- `rules_for_mode()` shows only the rules that apply to the selected mode (and optional platform/environment filter).
- `default_rule_values()` and `validate_rule_value()` enforce the same defaults, `min`/`max`, `whole`, `step`, and `choices` rules as Psylaunch.
- `platforms` restrictions with 1 or 2 OSes require a non-empty `platformReason`, matching Psylaunch's Gate 1 linter.
- `to_catalog_snapshot()` converts modes, worlds, and mode-filtered rules into a `CatalogSnapshot` ready for `OverlayHostBridge`.
- `tools/check_psylaunch_schema.py` checks local SHA-256 digests offline (also run by `tools/check_repository.py`), and `.github/workflows/psylaunch-schema-drift.yml` reports upstream drift against `coreydwillis/Psylaunch` `main`.

### Host Panel Fields Not Yet in `hosting-options.schema.json`

To coordinate with [Psylaunch#13](https://github.com/coreydwillis/Psylaunch/issues/13), the in-game Host panel needs six session-level fields that `hosting-options.schema.json` does not describe yet:

1. **Room name** (display title shown in the room browser)
2. **Who can join** (visibility: anyone, friends, or local network)
3. **Room code** (short join code, auto-generated or custom)
4. **Password** (never stored in plain-text hosting rules, `psynet-session.json`, or `psynet-status.json`)
5. **Port** (listen/relay port override)
6. **Save slot** (optional co-op save slot picked when hosting)

## Provisional Session Files (`psynet-session.json` and `psynet-status.json`)

Schemas: [`schemas/psynet-session.schema.json`](../schemas/psynet-session.schema.json), [`schemas/psynet-status.schema.json`](../schemas/psynet-status.schema.json)
Examples: [`psynet-session.example.json`](../examples/session/psynet-session.example.json), [`psynet-status.example.json`](../examples/session/psynet-status.example.json)
API: [`include/psynet_ui/session_files.h`](../include/psynet_ui/session_files.h)

These v1 schemas are **provisional** until finalized in [Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31) and [Psylaunch#24](https://github.com/coreydwillis/Psylaunch/issues/24):

- **`psynet-session.json` (launcher to game):** carries `schemaVersion`, `game_id`, `protocol_version`, `action` (`host`, `join`, or `menu`), `created_at_unix`, optional `ttl_seconds` (default 300), `server`, `room_code`, `room_name`, `mode_id`, `world_id`, and `rules`.
  - If the file is missing, `load_session_request_file()` opens the normal menu silently so games work without Psylaunch.
  - If the file is stale, oversized (> 64 KB), half-written/malformed, uses an unknown/newer `schemaVersion`, or contains any forbidden secret field (`password`, `passwd`, `secret`, `token`, `passphrase`, `auth_key`, `api_key`) at top level or inside `rules`, it is rejected and the overlay opens the normal menu with a user-facing message.
- **`psynet-status.json` (game to launcher):** carries `schemaVersion`, `game_id`, `state` (`disconnected`, `connecting`, `connected`, or `failed`), optional `room_code`, `players`, `max_players`, optional `error_code`, and `updated_at_unix`.
  - `write_session_status_file()` writes to a unique temp file in the same directory, flushes and closes it, applies owner-only (`0600`) permissions where supported by the OS, and atomically replaces the target with `std::filesystem::rename`.
  - Neither file ever reads or writes passwords or tokens.

## Related Articles

- [Architecture](architecture.md)
- [Theming](theming.md)
- [Third-Party Code](../THIRD_PARTY.md)
