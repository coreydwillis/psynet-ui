#!/usr/bin/env python3
"""Checks the repository's own rules. Lists every problem and exits with 1 if there are any.

- No em or en dashes.
- No paths from someone's computer.
- No graphics or window headers in the core.
- No hardcoded colors, font names, or commercial game terms in include/ or src/
  (defaults live solely in src/core/theme_defaults.cpp).
- All shipped theme JSON files pass schema key/type checks and WCAG 2.1 contrast over black and white.
- Links between files in Markdown lead somewhere.
"""

import json
import math
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINARY = {".png", ".ttf", ".otf", ".ico"}
CORE = ("include/", "src/core/")
THEME_DEFAULTS = "src/core/theme_defaults.cpp"

DASH = re.compile("[\u2013\u2014]")
LOCAL_PATH = re.compile(r"[A-Za-z]:[\\/]+Users[\\/]+\w|/(?:home|Users)/\w")
GRAPHICS = re.compile(
    r'^\s*#\s*(?:include|import)\s*[<"]((?:windows|windowsx|d3d\w*|dxgi\w*|gdi\w*|vulkan|metal|cocoa|appkit|opengl|gl|sdl\d*|x11)(?:[./][^>"]*)?)[>"]',
    re.IGNORECASE,
)
LINK = re.compile(r"\]\(([^)\s]+)\)")
HEX_COLOR = re.compile(r"#(?:[0-9A-Fa-f]{6}|[0-9A-Fa-f]{8})\b")
HARDCODED_DRAW = re.compile(r"\b(?:RGB|glColor4f|CreateFont[AW]?)\s*\(")
HARDCODED_FONT = re.compile(r"\b(?:Consolas|Segoe UI|DejaVu Sans Mono|Menlo|Helvetica|Arial|Courier New)\b")
TEXT_SNIFFING = re.compile(
    r'rfind\s*\(\s*"(?:CONFIRM:|PRESS |1\. |2\. |3\. )"\s*,\s*0\s*\)|'
    r'find\s*\(\s*"(?:Friendly Fire|One-Hit KO|CONNECTING|STANDBY|: ON|: OFF|: LOCKED|: READY)"\s*\)'
)
GAME_TERMS = re.compile(
    r"\b(?:psychonauts|braintumbler|brain_tumbler|dcote|campgrounds|meat circus|razputin|figment)\b",
    re.IGNORECASE,
)

CONTRAST_PAIRS = [
    ("text.primary", "surface.panel", 4.5),
    ("text.primary", "surface.card", 4.5),
    ("text.primary", "surface.header", 4.5),
    ("text.primary", "surface.input", 4.5),
    ("text.primary", "selection.fill", 4.5),
    ("text.secondary", "surface.panel", 4.5),
    ("text.secondary", "surface.card", 4.5),
    ("accent.lime", "surface.card", 4.5),
    ("accent.red", "surface.card", 4.5),
    ("accent.cyan", "surface.card", 4.5),
    ("accent.gold", "surface.card", 4.5),
    ("status.good", "surface.card", 4.5),
    ("status.warning", "surface.card", 4.5),
    ("status.bad", "surface.card", 4.5),
    ("status.neutral", "surface.card", 4.5),
    ("message.info", "surface.card", 4.5),
    ("message.success", "surface.card", 4.5),
    ("message.alert", "surface.card", 4.5),
    ("message.celebrate", "surface.card", 4.5),
    ("message.whisper", "surface.card", 4.5),
    ("text.on_accent", "accent.lime", 4.5),
    ("text.on_accent", "accent.red", 4.5),
    ("text.on_accent", "accent.cyan", 4.5),
    ("text.on_accent", "accent.gold", 4.5),
    ("border.default", "surface.card", 3.0),
    ("border.default", "surface.panel", 3.0),
    ("border.focus", "surface.panel", 3.0),
    ("selection.indicator", "surface.panel", 3.0),
]


def files():
    out = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=ROOT,
        capture_output=True,
        check=True,
    ).stdout.decode("utf-8")
    return sorted(name for name in out.split("\0") if name and (ROOT / name).is_file())


def check(name, text):
    """Yields (line number, problem)."""
    in_core = name.startswith(CORE)
    in_src = name.startswith(("include/", "src/"))
    is_theme_defaults = name == THEME_DEFAULTS
    for number, line in enumerate(text.splitlines(), 1):
        if DASH.search(line):
            yield number, "has an em or en dash"
        if LOCAL_PATH.search(line):
            yield number, "has a path from someone's computer"
        header = GRAPHICS.match(line) if in_core else None
        if header:
            yield number, f"the core can't include {header.group(1)}"
        if in_core and TEXT_SNIFFING.search(line):
            yield number, "sniffs English text to pick UI state; use structured fields instead"
        if in_src and not is_theme_defaults:
            if HEX_COLOR.search(line):
                yield number, "hardcoded hex color outside src/core/theme_defaults.cpp"
            if HARDCODED_DRAW.search(line):
                yield number, "hardcoded color/font API call outside src/core/theme_defaults.cpp"
            if HARDCODED_FONT.search(line):
                yield number, "hardcoded font name outside src/core/theme_defaults.cpp"
        if in_src and GAME_TERMS.search(line):
            yield number, "contains a commercial game name"
        if name.endswith(".md"):
            for target in LINK.findall(line):
                path = target.split("#")[0]
                if path and not re.match(r"[a-z]+:", path) and not (ROOT / name).parent.joinpath(path).exists():
                    yield number, f"links to {target}, which doesn't exist"


def parse_hex(value):
    if not isinstance(value, str) or not re.fullmatch(r"#([0-9A-Fa-f]{6}|[0-9A-Fa-f]{8})", value):
        return None
    h = value[1:]
    r = int(h[0:2], 16)
    g = int(h[2:4], 16)
    b = int(h[4:6], 16)
    a = int(h[6:8], 16) if len(h) == 8 else 255
    return (r, g, b, a)


def srgb_to_linear(channel):
    c = channel / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def rel_lum(rgb):
    return 0.2126 * srgb_to_linear(rgb[0]) + 0.7152 * srgb_to_linear(rgb[1]) + 0.0722 * srgb_to_linear(rgb[2])


def composite(fg, bg_rgb):
    a = fg[3] / 255.0
    return tuple(round(fg[i] * a + bg_rgb[i] * (1.0 - a)) for i in range(3))


def contrast(fg, bg):
    l1 = rel_lum(fg)
    l2 = rel_lum(bg)
    return (max(l1, l2) + 0.05) / (min(l1, l2) + 0.05)


def validate_schema_scalar(rel, key, value, spec):
    stype = spec.get("type")
    if stype == "string":
        if not isinstance(value, str):
            print(f"{rel}: '{key}' must be a string")
            return 1
        min_len = spec.get("minLength", 0)
        max_len = spec.get("maxLength")
        if len(value) < min_len:
            print(f"{rel}: '{key}' length {len(value)} below minLength {min_len}")
            return 1
        if max_len is not None and len(value) > max_len:
            print(f"{rel}: '{key}' length {len(value)} above maxLength {max_len}")
            return 1
        return 0
    if stype == "integer":
        if isinstance(value, bool) or not isinstance(value, int):
            print(f"{rel}: '{key}' must be an integer")
            return 1
    elif stype == "number":
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
            print(f"{rel}: '{key}' must be a finite number")
            return 1
    elif stype == "boolean":
        if not isinstance(value, bool):
            print(f"{rel}: '{key}' must be a boolean")
            return 1
        return 0
    elif stype == "array":
        if not isinstance(value, list):
            print(f"{rel}: '{key}' must be an array")
            return 1
        min_items = spec.get("minItems", 0)
        max_items = spec.get("maxItems")
        if len(value) < min_items or (max_items is not None and len(value) > max_items):
            print(f"{rel}: '{key}' array length {len(value)} outside [{min_items}, {max_items}]")
            return 1
        item_spec = spec.get("items", {})
        return sum(validate_schema_scalar(rel, f"{key}[{i}]", item, item_spec) for i, item in enumerate(value))
    else:
        return 0

    minimum = spec.get("minimum")
    maximum = spec.get("maximum")
    if minimum is not None and value < minimum:
        print(f"{rel}: '{key}' value {value} below minimum {minimum}")
        return 1
    if maximum is not None and value > maximum:
        print(f"{rel}: '{key}' value {value} above maximum {maximum}")
        return 1
    return 0


def validate_schema_object(rel, section_name, section_data, section_spec):
    if not isinstance(section_data, dict):
        print(f"{rel}: '{section_name}' must be an object")
        return 1
    problems = 0
    props = section_spec.get("properties", {})
    for key, val in section_data.items():
        if key not in props:
            print(f"{rel}: unknown key '{section_name}.{key}'")
            problems += 1
            continue
        problems += validate_schema_scalar(rel, f"{section_name}.{key}", val, props[key])
    return problems


def check_themes():
    problems = 0
    schema_path = ROOT / "schemas" / "theme.schema.json"
    default_path = ROOT / "themes" / "default.theme.json"
    if not schema_path.is_file() or not default_path.is_file():
        return 0
    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    top_props = schema["properties"]
    allowed_top = set(top_props.keys())
    allowed_colors = set(top_props["colors"]["properties"].keys())
    default_data = json.loads(default_path.read_text(encoding="utf-8"))
    base_colors = dict(default_data.get("colors", {}))

    theme_paths = sorted(ROOT.glob("themes/*.theme.json")) + sorted(ROOT.glob("examples/themes/*.theme.json"))
    for path in theme_paths:
        rel = path.relative_to(ROOT).as_posix()
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            print(f"{rel}: invalid JSON: {exc}")
            problems += 1
            continue
        ver = data.get("schemaVersion") if isinstance(data, dict) else None
        if not isinstance(data, dict) or isinstance(ver, bool) or ver != 1:
            print(f"{rel}: expected object with integer schemaVersion 1")
            problems += 1
            continue
        for key in data:
            if key not in allowed_top:
                print(f"{rel}: unknown top-level key '{key}'")
                problems += 1
        for meta_key in ("name", "description"):
            if meta_key in data:
                problems += validate_schema_scalar(rel, meta_key, data[meta_key], top_props[meta_key])
        for section in ("typography", "shape", "motion"):
            if section in data:
                problems += validate_schema_object(rel, section, data[section], top_props[section])
        colors = data.get("colors", {})
        if not isinstance(colors, dict):
            print(f"{rel}: colors must be an object")
            problems += 1
            continue
        for tok, val in colors.items():
            if tok not in allowed_colors:
                print(f"{rel}: unknown color token '{tok}'")
                problems += 1
            elif parse_hex(val) is None:
                print(f"{rel}: invalid hex color '{val}' for '{tok}'")
                problems += 1
        merged = dict(base_colors)
        merged.update(colors)
        for fg_tok, bg_tok, req in CONTRAST_PAIRS:
            fg = parse_hex(merged.get(fg_tok))
            bg = parse_hex(merged.get(bg_tok))
            if fg is None or bg is None:
                continue
            r_blk = contrast(composite(fg, composite(bg, (0, 0, 0))), composite(bg, (0, 0, 0)))
            r_wht = contrast(composite(fg, composite(bg, (255, 255, 255))), composite(bg, (255, 255, 255)))
            worst = min(r_blk, r_wht)
            if worst + 0.001 < req:
                print(f"{rel}: contrast fail {fg_tok} on {bg_tok} = {worst:.2f} (min {req:.1f})")
                problems += 1
    return problems


def check_json_and_pins():
    import hashlib

    problems = 0
    secret_needles = ("password", "passwd", "secret", "token", "passphrase", "auth_key", "api_key")
    json_paths = sorted(ROOT.glob("schemas/*.json")) + sorted(ROOT.glob("examples/**/*.json"))
    for path in json_paths:
        rel = path.relative_to(ROOT).as_posix()
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            print(f"{rel}: invalid JSON: {exc}")
            problems += 1
            continue
        if rel.startswith("examples/session/") and isinstance(data, dict):
            for key in data:
                low = key.lower()
                if any(needle in low for needle in secret_needles):
                    print(f"{rel}: forbidden secret key '{key}'")
                    problems += 1
            rules = data.get("rules")
            if isinstance(rules, dict):
                for key in rules:
                    low = key.lower()
                    if any(needle in low for needle in secret_needles):
                        print(f"{rel}: forbidden secret key 'rules.{key}'")
                        problems += 1

    pin_path = ROOT / "schemas" / "psylaunch-pin.json"
    if pin_path.is_file():
        pin = json.loads(pin_path.read_text(encoding="utf-8"))
        for entry in pin.get("files", []):
            local_rel = entry.get("local", "")
            expected = entry.get("sha256", "")
            local_file = ROOT / local_rel
            if not local_file.is_file():
                print(f"{local_rel}: missing pinned Psylaunch file")
                problems += 1
                continue
            actual = hashlib.sha256(local_file.read_bytes()).hexdigest()
            if actual != expected:
                print(f"{local_rel}: SHA-256 mismatch against schemas/psylaunch-pin.json")
                problems += 1
    return problems


def check_c_abi_lock():
    import check_c_abi

    issues = check_c_abi.verify_lock(ROOT / check_c_abi.HEADER_REL, ROOT / check_c_abi.LOCK_REL)
    for issue in issues:
        print(issue)
    return len(issues)


def check_string_catalogs():
    import check_strings

    issues = check_strings.verify_all(ROOT)
    for issue in issues:
        print(issue)
    return len(issues)


def main():
    problems = 0
    names = files()
    for name in names:
        if Path(name).suffix.lower() in BINARY:
            continue
        try:
            text = (ROOT / name).read_text(encoding="utf-8")
        except UnicodeDecodeError:
            print(f"{name}: isn't UTF-8")
            problems += 1
            continue
        for number, problem in check(name, text):
            print(f"{name}:{number}: {problem}")
            problems += 1
    problems += check_themes()
    problems += check_json_and_pins()
    problems += check_c_abi_lock()
    problems += check_string_catalogs()
    print(f"Checked {len(names)} files, {problems} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
