#!/usr/bin/env python3
"""Verifies that the built psynet-ui shared library exports only psynet_ui_* symbols."""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "include" / "psynet_ui" / "c_api.h"
API_FUNC_RE = re.compile(r"\bPSYNET_UI_API\b[^;]*\bPSYNET_UI_CALL\s+(psynet_ui_[a-z0-9_]+)\s*\(")
ELF_RUNTIME_SYMBOLS = {"_init", "_fini", "__bss_start", "_edata", "_end", "__gmon_start__"}


def expected_symbols():
    text = HEADER.read_text(encoding="utf-8")
    found = set(API_FUNC_RE.findall(text))
    if not found:
        raise RuntimeError(f"No PSYNET_UI_API symbols found in {HEADER}")
    return found


def exported_symbols(lib_path):
    if sys.platform == "darwin":
        cmd = ["nm", "-gU", str(lib_path)]
    else:
        cmd = ["nm", "-D", "--defined-only", str(lib_path)]
    proc = subprocess.run(cmd, capture_output=True, text=True, check=True)
    symbols = set()
    for line in proc.stdout.splitlines():
        parts = line.split()
        if len(parts) < 3:
            continue
        sym_type = parts[1]
        sym_name = parts[2]
        if sym_type in ("T", "D", "B", "R", "S", "W", "V", "i", "u"):
            # Strip macOS leading underscore prefix for comparison.
            if sys.platform == "darwin" and sym_name.startswith("_"):
                sym_name = sym_name[1:]
            # Strip ELF symbol version suffix if present.
            if "@@" in sym_name:
                sym_name = sym_name.split("@@", 1)[0]
            symbols.add(sym_name)
    return symbols


def main():
    if len(sys.argv) != 2:
        print("Usage: python3 tools/check_shared_exports.py <path-to-shared-lib>")
        return 2
    lib_path = Path(sys.argv[1])
    if not lib_path.is_file():
        print(f"Shared library not found: {lib_path}")
        return 1
    expected = expected_symbols()
    actual = exported_symbols(lib_path)

    problems = 0
    missing = sorted(expected - actual)
    for sym in missing:
        print(f"Missing exported symbol: {sym}")
        problems += 1

    unexpected = sorted(sym for sym in actual if not sym.startswith("psynet_ui_") and sym not in ELF_RUNTIME_SYMBOLS)
    for sym in unexpected:
        print(f"Unexpected exported non-API symbol: {sym}")
        problems += 1

    if problems:
        return 1
    print(f"Verified {len(expected)} exported psynet_ui_* symbols in {lib_path.name} (0 unexpected)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
