#!/usr/bin/env python3
"""Guards include/psynet_ui/c_api.h against unversioned ABI changes.

Usage:
  python3 tools/check_c_abi.py                  # Verify against schemas/c-abi-lock.json
  python3 tools/check_c_abi.py --update         # Regenerate schemas/c-abi-lock.json
  python3 tools/check_c_abi.py --base-ref REF   # Also verify version bumped if header changed vs REF
  python3 tools/check_c_abi.py --self-test      # Run internal self-tests
"""

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER_REL = "include/psynet_ui/c_api.h"
LOCK_REL = "schemas/c-abi-lock.json"

VERSION_RE = {
    "major": re.compile(r"^\s*#define\s+PSYNET_UI_C_ABI_MAJOR\s+(\d+)u?\s*$", re.MULTILINE),
    "minor": re.compile(r"^\s*#define\s+PSYNET_UI_C_ABI_MINOR\s+(\d+)u?\s*$", re.MULTILINE),
    "patch": re.compile(r"^\s*#define\s+PSYNET_UI_C_ABI_PATCH\s+(\d+)u?\s*$", re.MULTILINE),
}
VERSION_LINE_RE = re.compile(r"^\s*#define\s+PSYNET_UI_C_ABI_(?:MAJOR|MINOR|PATCH)\s+\d+u?\s*$")
TOKEN_COMMENT_RE = re.compile(r'("(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*)', re.DOTALL)


def extract_version(source):
    parts = {}
    for key, pattern in VERSION_RE.items():
        match = pattern.search(source)
        if not match:
            raise ValueError(f"Missing PSYNET_UI_C_ABI_{key.upper()} macro")
        parts[key] = int(match.group(1))
    return (parts["major"], parts["minor"], parts["patch"])


def strip_comments(source):
    def repl(match):
        token = match.group(0)
        if token.startswith("/*") or token.startswith("//"):
            return " "
        return token

    return TOKEN_COMMENT_RE.sub(repl, source)


def canonical_surface(source):
    no_comments = strip_comments(source)
    lines = []
    for raw_line in no_comments.splitlines():
        if VERSION_LINE_RE.match(raw_line):
            continue
        collapsed = re.sub(r"\s+", " ", raw_line).strip()
        if collapsed:
            lines.append(collapsed)
    return "\n".join(lines) + "\n"


def surface_sha256(source):
    return hashlib.sha256(canonical_surface(source).encode("utf-8")).hexdigest()


def version_str(ver):
    return f"{ver[0]}.{ver[1]}.{ver[2]}"


def check_pair(old_source, new_source, old_label, new_label):
    old_ver = extract_version(old_source)
    new_ver = extract_version(new_source)
    old_hash = surface_sha256(old_source)
    new_hash = surface_sha256(new_source)
    if new_hash != old_hash and new_ver <= old_ver:
        return (
            f"C ABI declarations changed from {old_label} to {new_label} "
            f"without bumping PSYNET_UI_C_ABI version ({version_str(old_ver)} -> {version_str(new_ver)})"
        )
    return None


def verify_lock(header_path, lock_path):
    if not header_path.is_file():
        return [f"{HEADER_REL}: missing header"]
    if not lock_path.is_file():
        return [f"{LOCK_REL}: missing lock file (run python3 tools/check_c_abi.py --update)"]
    source = header_path.read_text(encoding="utf-8")
    actual_ver = extract_version(source)
    actual_hash = surface_sha256(source)
    try:
        lock = json.loads(lock_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        return [f"{LOCK_REL}: invalid JSON: {exc}"]
    problems = []
    expected_ver = (lock.get("major"), lock.get("minor"), lock.get("patch"))
    if actual_ver != expected_ver:
        problems.append(
            f"{LOCK_REL}: version mismatch (header {version_str(actual_ver)}, lock {expected_ver}); "
            "run python3 tools/check_c_abi.py --update"
        )
    expected_hash = lock.get("sha256")
    if actual_hash != expected_hash:
        problems.append(
            f"{LOCK_REL}: C ABI declaration hash mismatch (header {actual_hash}, lock {expected_hash}); "
            "bump PSYNET_UI_C_ABI_MINOR/PATCH/MAJOR if declarations changed, then run "
            "python3 tools/check_c_abi.py --update"
        )
    return problems


def verify_against_base_ref(base_ref, source):
    proc = subprocess.run(
        ["git", "show", f"{base_ref}:{HEADER_REL}"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        # Header did not exist on the base branch yet.
        return []
    err = check_pair(proc.stdout, source, base_ref, "working tree")
    return [err] if err else []


def update_lock(header_path, lock_path):
    source = header_path.read_text(encoding="utf-8")
    ver = extract_version(source)
    digest = surface_sha256(source)
    payload = {
        "header": HEADER_REL,
        "major": ver[0],
        "minor": ver[1],
        "patch": ver[2],
        "version": version_str(ver),
        "sha256": digest,
    }
    lock_path.parent.mkdir(parents=True, exist_ok=True)
    lock_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"Updated {LOCK_REL} to {version_str(ver)} ({digest[:12]}...)")
    return 0


def run_self_test():
    base = (
        "/* initial comment */\n"
        "#define PSYNET_UI_C_ABI_MAJOR 0u\n"
        "#define PSYNET_UI_C_ABI_MINOR 1u\n"
        "#define PSYNET_UI_C_ABI_PATCH 0u\n"
        "typedef struct foo { uint32_t struct_size; uint32_t struct_version; } foo;\n"
        "int32_t psynet_ui_ping(void);\n"
    )
    comment_only = base.replace("initial comment", "updated comment // details") + "// trailing note\n"
    if surface_sha256(base) != surface_sha256(comment_only):
        print("SELF-TEST FAIL: comment-only change altered hash")
        return 1
    if check_pair(base, comment_only, "base", "comment_only") is not None:
        print("SELF-TEST FAIL: comment-only change should pass")
        return 1

    changed_unbumped = base.replace("psynet_ui_ping(void);", "psynet_ui_ping(uint32_t x);")
    if check_pair(base, changed_unbumped, "base", "changed_unbumped") is None:
        print("SELF-TEST FAIL: unbumped declaration change should fail")
        return 1

    changed_bumped = changed_unbumped.replace("MINOR 1u", "MINOR 2u")
    if check_pair(base, changed_bumped, "base", "changed_bumped") is not None:
        print("SELF-TEST FAIL: bumped declaration change should pass")
        return 1

    print("check_c_abi self-test passed")
    return 0


def main():
    parser = argparse.ArgumentParser(description="Check psynet-ui C ABI header hash and versioning.")
    parser.add_argument("--update", action="store_true", help="Write schemas/c-abi-lock.json from the current header")
    parser.add_argument("--base-ref", default="", help="Git ref to compare for required version bumps")
    parser.add_argument("--self-test", action="store_true", help="Run internal self-tests")
    args = parser.parse_args()

    if args.self_test:
        return run_self_test()

    header_path = ROOT / HEADER_REL
    lock_path = ROOT / LOCK_REL
    if args.update:
        return update_lock(header_path, lock_path)

    problems = verify_lock(header_path, lock_path)
    if args.base_ref and header_path.is_file():
        source = header_path.read_text(encoding="utf-8")
        problems.extend(verify_against_base_ref(args.base_ref, source))
    for problem in problems:
        print(problem)
    if problems:
        return 1
    print("C ABI lock check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
