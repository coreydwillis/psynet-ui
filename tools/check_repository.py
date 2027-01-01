#!/usr/bin/env python3
"""Checks the repository's own rules. Lists every problem and exits with 1 if there are any.

- No em or en dashes.
- No paths from someone's computer.
- No graphics or window headers in the core.
- Links between files in Markdown lead somewhere.
"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINARY = {".png", ".ttf", ".otf", ".ico"}
CORE = ("include/", "src/core/")

DASH = re.compile("[\u2013\u2014]")
LOCAL_PATH = re.compile(r"[A-Za-z]:[\\/]+Users[\\/]+\w|/(?:home|Users)/\w")
GRAPHICS = re.compile(r'^\s*#\s*(?:include|import)\s*[<"]((?:windows|windowsx|d3d\w*|dxgi\w*|gdi\w*|vulkan|metal|cocoa|appkit|opengl|gl|sdl\d*|x11)(?:[./][^>"]*)?)[>"]', re.IGNORECASE)
LINK = re.compile(r"\]\(([^)\s]+)\)")


def files():
    out = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                         cwd=ROOT, capture_output=True, check=True).stdout.decode("utf-8")
    return sorted(name for name in out.split("\0") if name and (ROOT / name).is_file())


def check(name, text):
    """Yields (line number, problem)."""
    in_core = name.startswith(CORE)
    for number, line in enumerate(text.splitlines(), 1):
        if DASH.search(line):
            yield number, "has an em or en dash"
        if LOCAL_PATH.search(line):
            yield number, "has a path from someone's computer"
        header = GRAPHICS.match(line) if in_core else None
        if header:
            yield number, f"the core can't include {header.group(1)}"
        if name.endswith(".md"):
            for target in LINK.findall(line):
                path = target.split("#")[0]
                if path and not re.match(r"[a-z]+:", path) and not (ROOT / name).parent.joinpath(path).exists():
                    yield number, f"links to {target}, which doesn't exist"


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
    print(f"Checked {len(names)} files, {problems} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
