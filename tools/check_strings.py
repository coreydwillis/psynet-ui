#!/usr/bin/env python3
"""Validates translated string catalogs and guards core UI files against hardcoded copy.

Checks:
1. Every strings/*.strings.json conforms to schemas/strings.schema.json.
2. strings/en.strings.json avoids ALL-CAPS shouting words (outside short acronyms).
3. Bidirectional parity between namespace str_id constants in include/psynet_ui/strings.h,
   strings/en.strings.json keys, and actual references in core code.
4. Key parity and exact {placeholder} set parity across all translation catalogs.
5. No hardcoded user-facing English string literals in core UI implementation files.
"""

import argparse
import json
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

LOCALE_PATTERN = re.compile(r"^[a-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$")
KEY_PATTERN = re.compile(r"^[a-z][a-z0-9_.]*$")
PLACEHOLDER_PATTERN = re.compile(r"\{([a-zA-Z0-9_]+)\}")
ALL_CAPS_WORD = re.compile(r"\b[A-Z]{2,}\b")
ALLOWED_ACRONYMS = {"FPS", "LAN", "HUD", "IP", "URL", "UI", "ID"}
PLURAL_SUFFIXES = (".zero", ".one", ".few", ".many", ".other")

STR_ID_DECL = re.compile(r'inline\s+constexpr\s+const\s+char\*\s+(k[A-Za-z0-9_]+)\s*=\s*"([^"]+)"\s*;')
STR_ID_REF = re.compile(r"str_id::(k[A-Za-z0-9_]+)\b")
WORD_LETTERS = re.compile(r"[A-Za-z]{2,}")
HEX_ESCAPE = re.compile(r"\\x[0-9A-Fa-f]{2}")

UI_SOURCE_FILES = (
    "src/core/accessibility.cpp",
    "src/core/chat_console.cpp",
    "src/core/hud_controller.cpp",
    "src/core/layout.cpp",
    "src/core/lobby_panels.cpp",
    "src/core/host_interface.cpp",
    "src/core/host_profile_panels.cpp",
    "src/core/quick_menu.cpp",
    "src/core/radial_wheel.cpp",
    "src/core/rules_viewer.cpp",
    "src/core/screen_keyboard.cpp",
    "src/core/theme_settings.cpp",
    "include/psynet_ui/accessibility.h",
    "include/psynet_ui/chat_console.h",
    "include/psynet_ui/host_profile_panels.h",
    "include/psynet_ui/hud_controller.h",
    "include/psynet_ui/lobby_panels.h",
    "include/psynet_ui/mode_hud_types.h",
    "include/psynet_ui/quick_menu.h",
    "include/psynet_ui/radial_wheel.h",
    "include/psynet_ui/rules_viewer.h",
    "include/psynet_ui/screen_keyboard.h",
    "include/psynet_ui/theme_settings.h",
)

ALLOWED_LITERALS = {
    # DrawList role identifiers
    "fps", "status", "toast", "mode_card", "radar", "crosshair", "alert_banner",
    "hotkey_strip", "roster", "chat", "chat_input", "chat_caret", "chat_chip",
    "quick_menu", "quick_menu_scrim", "menu_tab", "menu_section", "menu_row",
    "menu_badge", "menu_pill", "notice_bullet", "scrollbar", "emote_wheel",
    "emote_slice", "emote_label", "emote_center", "rules_popup", "rules_popup_row",
    "radial_wheel", "radial_wheel_scrim", "radial_slice", "radial_slice_label",
    "radial_slice_badge", "radial_center", "radial_footer", "custom_panel", "custom_panel_row",
    "theme_preview",
    # Host service and catalog/action/tab identifiers
    "clipboard", "clipboard_read", "settings", "open_link", "log",
    "modes", "worlds", "characters", "save_slots", "rules",
    "mode.select", "world.select", "character.pick", "save.select", "rule.change",
    "selection_wheel", "wheel.select", "chat.send", "chat.command",
    "room", "invite", "host", "how_to_play", "changed", "this_mode", "everyone",
    "mute", "unmute", "kick", "ban", "pick", "true", "false", "tab:", "player:",
    "yes", "on", "no", "off", "hold", "accessibility", "colorblind_safe",
    "bold_text", "recent_empty", "recent_", "PSYNET_UI_REDUCED_MOTION", "GTK_ENABLE_ANIMATIONS",
    "a11y.reduced_motion", "a11y.bold_text", "a11y.message_duration", "a11y.confirm_mode", "a11y.one_handed",
    "psynet.ui.a11y.reduced_motion", "psynet.ui.a11y.bold_text", "psynet.ui.a11y.message_duration",
    "psynet.ui.a11y.confirm_mode", "psynet.ui.a11y.one_handed",
    "psynet.open_recent_messages", "psynet.room.recent_messages",
    "psynet.lobby.favorites", "psynet.lobby.recent_rooms", "psynet.lobby.join_filter",
    "psynet.lobby.join_sort", "psynet.lobby.active_server", "psynet.lobby.recent_servers",
    "room:", "saved:", "srv:", "rsrv:", "kb:", "state", "local", "local:", "online:",
    "opt:code", "opt:search", "opt:filter", "opt:sort", "opt:refresh", "opt:server",
    "det:check", "det:name", "det:host", "det:mode", "det:world", "det:players", "det:ping",
    "det:ver", "det:srv", "det:pw", "det:fp", "det:join", "det:fav", "det:back",
    "srv:custom", "srv:ping", "code:field", "code:clip", "code:submit", "search:field",
    "pw:field", "pw:submit", "srvin:field", "srvin:submit", "discard:keep", "discard:confirm",
    "lobby.join_room", "lobby.join_direct", "lobby.refresh", "lobby.lookup",
    "lobby.select_server", "lobby.ping_server", "all", "hide_full", "open_no_pw",
    "players", "ping", "direct", "FINGERPRINT_MISMATCH", "WRONG_PASSWORD",
    "game", "default", "high_contrast", "preset:", "theme", "colors", "font_size", "manage",
    "color.surface_panel", "color.surface_card", "color.text_primary", "color.text_secondary",
    "color.accent_lime", "color.accent_red", "color.accent_cyan", "color.accent_gold", "color.border_focus",
    "panel_opacity", "font_family", "ui_scale", "text_size", "text_scale", "uppercase_labels",
    "export_theme", "import_theme", "reset_all_game", "reset_all_default",
    "slider_r", "slider_g", "slider_b", "slider_a", "type_hex", "contrast", "use_nearest",
    "reset_color", "apply_color", "keep", "revert", "kb", "typography.fonts",
    "psynet-theme-override.json", "psynet.ui.theme.preset", "psynet.ui.theme.overrides", "psynet.ui.scale",
    "psynet.open_players", "psynet.open_rules", "psynet.open_chat", "psynet.leave",
    "psynet.copy_invite", "psynet.copy_invite_with_password", "psynet.theme_settings",
    "psynet.ui_settings", "psynet.toggle_rules_popup", "psynet.show_rules_all",
    "psynet.player.mute", "psynet.player.unmute", "psynet.player.kick", "psynet.player.ban",
    "psynet.room.players", "psynet.room.rules", "psynet.room.chat", "psynet.room.leave",
    "psynet.invite.copy", "psynet.invite.copy_with_password",
    "psynet.settings.theme", "psynet.settings.ui", "psynet.settings.rules_popup",
    "psynet.host.show_rules", "psynet.players.empty",
    "psynet.rules.how.", "psynet.rules.how.none", "psynet.rules.extra", "psynet.rules.extra.",
    "psynet.rules.item", "psynet.rules.changed", "psynet.rules.changed.extra",
    "psynet.rules.changed.extra.", "psynet.rules.changed.none",
    "psynet.rules.this_mode.none", "psynet.rules.everyone.none", "psynet.rules.popup.more",
    # Command prefixes and names parsed in chat and layout
    "/password ", "/pass ", "/help", ", /", "password", "pass", "arg",
    # Template parameter names used with StringCatalog::format
    "left", "right", "code", "players", "max", "ms", "reason", "detail",
    "service", "item", "min", "value", "start", "end", "total", "hint", "meters",
    "mode", "normal", "help", "count", "player", "name", "tag",
    "used", "match", "more", "index", "cmd", "usage", "commands",
    "font", "ratio", "seconds", "kind", "sender", "text", "percent",
    "query", "filter", "sort", "world", "target", "fp", "server", "active",
    "room_ver", "local_ver", "port", "slot", "rule",
    # Host, profile, and character picker internal IDs
    "psynet.host.mode", "psynet.host.world", "psynet.host.visibility",
    "psynet.host.room_name", "psynet.host.room_code", "psynet.host.save_slot",
    "psynet.host.rules", "psynet.profile.name", "psynet.profile.character",
    "psynet.profile.recent_chars",
    "mode:", "world:", "rule:", "slot:", "char:",
    "host:mode", "host:world", "host:rules", "host:slot", "host:name",
    "host:vis", "host:code", "host:pw", "host:start", "host:adv",
    "rules:empty", "slots:empty", "chars:empty",
    "prof:name", "prof:char", "prof:server",
    "in:field", "in:random", "in:submit",
    "host.start_room", "host.clear_slot", "profile.save_name",
    "profile.pick_character", "lobby.open_servers",
    "public", "unlisted", "b:1", "b:0", "n:", "s:",
    "secret", "token",
    "SKY", "STAR", "WAVE", "SPARK", "ECHO", "PULSE", "NODE", "PORT",
    "ABCDEFGHJKLMNPQRSTUVWXYZ23456789", "LOCALHOST",
    "TAKEN", "ROOM_CODE_TAKEN", "BLOCKED_NAME", "INVALID_NAME",
}


def strip_cpp_comments(source: str) -> str:
    out = []
    i = 0
    n = len(source)
    in_str = False
    while i < n:
        ch = source[i]
        nxt = source[i + 1] if i + 1 < n else ""
        if in_str:
            out.append(ch)
            if ch == "\\" and i + 1 < n:
                out.append(nxt)
                i += 2
                continue
            if ch == '"':
                in_str = False
            i += 1
            continue
        if ch == '"':
            in_str = True
            out.append(ch)
            i += 1
            continue
        if ch == "/" and nxt == "/":
            while i < n and source[i] != "\n":
                i += 1
            continue
        if ch == "/" and nxt == "*":
            i += 2
            while i + 1 < n and not (source[i] == "*" and source[i + 1] == "/"):
                if source[i] == "\n":
                    out.append("\n")
                i += 1
            i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def extract_string_literals(source: str) -> list[tuple[int, str]]:
    cleaned = strip_cpp_comments(source)
    literals: list[tuple[int, str]] = []
    line = 1
    i = 0
    n = len(cleaned)
    at_line_start = True
    while i < n:
        ch = cleaned[i]
        if ch == "\n":
            line += 1
            at_line_start = True
            i += 1
            continue
        if at_line_start and ch in (" ", "\t"):
            i += 1
            continue
        if at_line_start and ch == "#":
            while i < n and cleaned[i] != "\n":
                i += 1
            continue
        at_line_start = False
        if ch == '"':
            start_line = line
            i += 1
            buf = []
            while i < n and cleaned[i] != '"':
                if cleaned[i] == "\\" and i + 1 < n:
                    buf.append(cleaned[i])
                    buf.append(cleaned[i + 1])
                    if cleaned[i + 1] == "\n":
                        line += 1
                    i += 2
                    continue
                if cleaned[i] == "\n":
                    line += 1
                buf.append(cleaned[i])
                i += 1
            i += 1
            literals.append((start_line, "".join(buf)))
            continue
        i += 1
    return literals


def validate_catalog_data(rel: str, data) -> tuple[dict[str, str], list[str]]:
    issues: list[str] = []
    extracted: dict[str, str] = {}
    if not isinstance(data, dict):
        return extracted, [f"{rel}: expected top-level JSON object"]
    for key in data:
        if key not in ("schemaVersion", "locale", "strings"):
            issues.append(f"{rel}: unknown top-level key '{key}'")
    ver = data.get("schemaVersion")
    if isinstance(ver, bool) or ver != 1:
        issues.append(f"{rel}: expected integer schemaVersion 1")
    locale = data.get("locale")
    if not isinstance(locale, str) or not LOCALE_PATTERN.match(locale):
        issues.append(f"{rel}: invalid BCP 47 locale '{locale}'")
    strings = data.get("strings")
    if not isinstance(strings, dict):
        issues.append(f"{rel}: expected 'strings' object")
        return extracted, issues
    for key, val in strings.items():
        if not KEY_PATTERN.match(key):
            issues.append(f"{rel}: invalid string ID '{key}'")
            continue
        if isinstance(val, str):
            if not val:
                issues.append(f"{rel}: empty string for '{key}'")
                continue
            extracted[key] = val
        elif isinstance(val, dict):
            for prop in val:
                if prop not in ("text", "keywords", "comment"):
                    issues.append(f"{rel}: unknown property '{key}.{prop}'")
            text = val.get("text")
            if not isinstance(text, str) or not text:
                issues.append(f"{rel}: '{key}.text' must be a non-empty string")
                continue
            if "keywords" in val:
                kws = val["keywords"]
                if not isinstance(kws, list) or len(set(str(k) for k in kws)) != len(kws):
                    issues.append(f"{rel}: '{key}.keywords' must be a list of unique non-empty strings")
                elif any(not isinstance(k, str) or not k for k in kws):
                    issues.append(f"{rel}: '{key}.keywords' entries must be non-empty strings")
            if "comment" in val and not isinstance(val["comment"], str):
                issues.append(f"{rel}: '{key}.comment' must be a string")
            extracted[key] = text
        else:
            issues.append(f"{rel}: '{key}' must be string or entry object")
    return extracted, issues


def check_english_casing(rel: str, strings: dict[str, str]) -> list[str]:
    issues: list[str] = []
    for key, text in sorted(strings.items()):
        without_placeholders = PLACEHOLDER_PATTERN.sub(" ", text)
        for word in ALL_CAPS_WORD.findall(without_placeholders):
            if word not in ALLOWED_ACRONYMS:
                issues.append(f"{rel}: '{key}' contains all-caps word '{word}'; keep capitals in the theme")
    return issues


def check_placeholder_parity(base_strings: dict[str, str], rel: str, strings: dict[str, str]) -> list[str]:
    issues: list[str] = []
    base_keys = set(base_strings.keys())
    loc_keys = set(strings.keys())
    for extra in sorted(loc_keys - base_keys):
        issues.append(f"{rel}: unknown key '{extra}' not in strings/en.strings.json")
    for missing in sorted(base_keys - loc_keys):
        issues.append(f"{rel}: missing key '{missing}' from strings/en.strings.json")
    for key in sorted(base_keys & loc_keys):
        bp = set(PLACEHOLDER_PATTERN.findall(base_strings[key]))
        lp = set(PLACEHOLDER_PATTERN.findall(strings[key]))
        if bp != lp:
            issues.append(f"{rel}: placeholder mismatch for '{key}' (expected {sorted(bp)}, got {sorted(lp)})")
    return issues


def strip_plural_suffix(key: str) -> str:
    for suffix in PLURAL_SUFFIXES:
        if key.endswith(suffix):
            return key[: -len(suffix)]
    return key


def check_str_id_parity(root: Path, en_strings: dict[str, str]) -> list[str]:
    issues: list[str] = []
    header_path = root / "include" / "psynet_ui" / "strings.h"
    if not header_path.is_file():
        return ["include/psynet_ui/strings.h: missing header"]
    header_text = header_path.read_text(encoding="utf-8")
    decls = STR_ID_DECL.findall(header_text)
    if not decls:
        return ["include/psynet_ui/strings.h: no str_id constants found"]

    const_to_id = {name: sid for name, sid in decls}
    id_set = set(const_to_id.values())
    en_keys = set(en_strings.keys())

    # Every str_id constant must exist in en.strings.json (directly or via plural .other).
    for name, sid in sorted(const_to_id.items()):
        if sid not in id_set:
            continue
        if sid not in en_keys and f"{sid}.other" not in en_keys:
            issues.append(f"include/psynet_ui/strings.h: str_id::{name} ('{sid}') missing from strings/en.strings.json")

    # Every key in en.strings.json must map to a str_id constant (directly or via plural base).
    for key in sorted(en_keys):
        if key not in id_set and strip_plural_suffix(key) not in id_set:
            issues.append(f"strings/en.strings.json: unused key '{key}' has no str_id constant")

    # Every str_id::k* constant must be referenced somewhere in include/psynet_ui/ or src/core/.
    referenced: set[str] = set()
    scan_paths = sorted((root / "include" / "psynet_ui").glob("*.h")) + sorted((root / "src" / "core").glob("*.cpp"))
    for path in scan_paths:
        if path.name == "strings.h":
            continue
        text = strip_cpp_comments(path.read_text(encoding="utf-8"))
        for match in STR_ID_REF.findall(text):
            referenced.add(match)
    for name in sorted(const_to_id.keys()):
        if name not in referenced:
            issues.append(f"include/psynet_ui/strings.h: unused constant str_id::{name} ('{const_to_id[name]}')")
    return issues


def check_no_hardcoded_ui_strings(root: Path) -> list[str]:
    issues: list[str] = []
    for rel in UI_SOURCE_FILES:
        path = root / rel
        if not path.is_file():
            continue
        source = path.read_text(encoding="utf-8")
        for line_no, raw in extract_string_literals(source):
            if raw in ALLOWED_LITERALS:
                continue
            no_hex = HEX_ESCAPE.sub("", raw)
            if WORD_LETTERS.search(no_hex):
                issues.append(f"{rel}:{line_no}: hardcoded string literal \"{raw}\"; move to strings/en.strings.json")
    return issues


def verify_all(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    strings_dir = root / "strings"
    catalog_paths = sorted(strings_dir.glob("*.strings.json")) if strings_dir.is_dir() else []
    if not catalog_paths:
        return ["strings/: no *.strings.json catalogs found"]

    en_path = strings_dir / "en.strings.json"
    if not en_path.is_file():
        return ["strings/en.strings.json: missing base English catalog"]

    parsed_catalogs: dict[str, dict[str, str]] = {}
    for path in catalog_paths:
        rel = path.relative_to(root).as_posix()
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            issues.append(f"{rel}: invalid JSON: {exc}")
            continue
        strings, cat_issues = validate_catalog_data(rel, data)
        issues.extend(cat_issues)
        parsed_catalogs[rel] = strings

    en_strings = parsed_catalogs.get("strings/en.strings.json", {})
    if en_strings:
        issues.extend(check_english_casing("strings/en.strings.json", en_strings))
        for rel, strings in sorted(parsed_catalogs.items()):
            if rel != "strings/en.strings.json":
                issues.extend(check_placeholder_parity(en_strings, rel, strings))
        issues.extend(check_str_id_parity(root, en_strings))

    issues.extend(check_no_hardcoded_ui_strings(root))
    return issues


def run_self_test() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        r = Path(tmp)
        (r / "strings").mkdir()
        (r / "include" / "psynet_ui").mkdir(parents=True)
        (r / "src" / "core").mkdir(parents=True)

        # 1. Invalid schema (bad locale + bad key)
        _, bad_schema = validate_catalog_data(
            "bad.strings.json", {"schemaVersion": 1, "locale": "BAD", "strings": {"BadKey": "Hi"}}
        )
        assert len(bad_schema) >= 2, f"Expected schema errors, got {bad_schema}"

        # 2. All-caps shouting word
        caps = check_english_casing("en.strings.json", {"a.b": "QUICK MENU {fps} FPS"})
        assert any("QUICK" in c for c in caps) and not any("FPS" in c for c in caps), f"Unexpected caps: {caps}"

        # 3. Placeholder mismatch + unknown key
        pm = check_placeholder_parity({"a.b": "Hi {name}"}, "de.strings.json", {"a.b": "Hallo", "x.y": "Extra"})
        assert any("mismatch" in p for p in pm) and any("unknown" in p for p in pm), f"Unexpected parity: {pm}"

        # 4. Missing and unused str_id
        (r / "include" / "psynet_ui" / "strings.h").write_text(
            'namespace str_id {\n'
            'inline constexpr const char* kUsed = "a.used";\n'
            'inline constexpr const char* kMissing = "a.missing";\n'
            'inline constexpr const char* kUnusedRef = "a.unused_ref";\n'
            '}\n',
            encoding="utf-8",
        )
        (r / "src" / "core" / "layout.cpp").write_text(
            'const char* s = str_id::kUsed;\nconst char* bad = "Click here";\n',
            encoding="utf-8",
        )
        parity = check_str_id_parity(r, {"a.used": "Ok", "a.unused_ref": "Ok", "a.orphan": "Ok"})
        assert any("a.missing" in p for p in parity), f"Expected missing id error: {parity}"
        assert any("a.orphan" in p for p in parity), f"Expected orphan key error: {parity}"
        assert any("kUnusedRef" in p for p in parity), f"Expected unused ref error: {parity}"

        # 5. Hardcoded English literal in layout.cpp
        hc = check_no_hardcoded_ui_strings(r)
        assert any("Click here" in h for h in hc), f"Expected hardcoded string catch: {hc}"

    print("check_strings.py self-test passed")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true", help="Run built-in negative self-tests")
    args = parser.parse_args()

    if args.self_test:
        return run_self_test()

    issues = verify_all(ROOT)
    for issue in issues:
        print(issue)
    if issues:
        print(f"Found {len(issues)} string problem(s)")
        return 1
    print("String catalogs and core UI string checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
