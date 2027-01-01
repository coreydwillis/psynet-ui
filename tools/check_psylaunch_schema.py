#!/usr/bin/env python3
"""Verifies pinned Psylaunch hosting-options schema and example files.

Default (offline): checks local SHA-256 digests against schemas/psylaunch-pin.json.
With --check-upstream: fetches raw files from coreydwillis/Psylaunch main and reports drift.
"""

import argparse
import hashlib
import json
import sys
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PIN_PATH = ROOT / "schemas" / "psylaunch-pin.json"


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_local_pins() -> tuple[int, dict]:
    if not PIN_PATH.is_file():
        print("schemas/psylaunch-pin.json: missing pin file")
        return 1, {}
    pin = json.loads(PIN_PATH.read_text(encoding="utf-8"))
    problems = 0
    counts_by_commit: dict[str, int] = {}
    default_commit = pin.get("commit", "")
    for entry in pin.get("files", []):
        local_rel = entry["local"]
        expected = entry["sha256"]
        entry_commit = entry.get("commit", default_commit)[:7]
        local_path = ROOT / local_rel
        if not local_path.is_file():
            print(f"{local_rel}: missing pinned file")
            problems += 1
            continue
        actual = sha256_hex(local_path.read_bytes())
        if actual != expected:
            print(f"{local_rel}: SHA-256 mismatch (expected {expected}, got {actual})")
            problems += 1
        else:
            counts_by_commit[entry_commit] = counts_by_commit.get(entry_commit, 0) + 1
    if problems == 0:
        parts = [f"{count} at {commit}" for commit, count in counts_by_commit.items()]
        print(f"Verified {len(pin.get('files', []))} pinned Psylaunch file(s) ({', '.join(parts)})")
    return problems, pin


def check_upstream(pin: dict, warn_only: bool) -> int:
    source = pin.get("source", "coreydwillis/Psylaunch")
    drift = 0
    for entry in pin.get("files", []):
        upstream_rel = entry["upstream"]
        expected = entry["sha256"]
        url = f"https://raw.githubusercontent.com/{source}/main/{upstream_rel}"
        req = urllib.request.Request(url, headers={"User-Agent": "psynet-ui-schema-drift-check"})
        try:
            with urllib.request.urlopen(req, timeout=15) as resp:
                data = resp.read()
        except urllib.error.URLError as exc:
            msg = f"Could not fetch {url}: {exc}"
            print(f"::warning::{msg}")
            drift += 1
            continue
        actual = sha256_hex(data)
        if actual != expected:
            msg = (
                f"Psylaunch drift detected for {upstream_rel} "
                f"(pinned {expected[:12]}, upstream main {actual[:12]})"
            )
            print(f"::warning::{msg}")
            drift += 1
        else:
            print(f"Up to date with {source}/main: {upstream_rel}")
    if drift and warn_only:
        return 0
    return 1 if drift else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-upstream", action="store_true", help="Compare pinned digests with Psylaunch main")
    parser.add_argument("--warn-only", action="store_true", help="Emit warnings without failing on upstream drift")
    args = parser.parse_args()

    problems, pin = check_local_pins()
    if problems:
        return 1
    if args.check_upstream:
        return check_upstream(pin, args.warn_only)
    return 0


if __name__ == "__main__":
    sys.exit(main())
