#!/usr/bin/env python3
"""Encodes headless sample renders from psynet_ui_render_samples into deterministic PNG files in docs/images/.

Usage:
  python3 tools/generate_samples.py --binary build/psynet_ui_render_samples
  python3 tools/generate_samples.py --binary build/psynet_ui_render_samples --check
"""

import argparse
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "docs" / "images"
SAMPLES = [
    "sample-join-default",
    "sample-quick-menu-default",
    "sample-hud-chat-default",
    "sample-quick-menu-skyline",
    "sample-hud-high-contrast",
]


def read_ppm(path: Path):
    data = path.read_bytes()
    if not data.startswith(b"P6"):
        raise ValueError(f"{path}: expected binary P6 PPM")
    pos = 2
    tokens = []
    while len(tokens) < 3:
        while pos < len(data) and data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            while pos < len(data) and data[pos:pos + 1] != b"\n":
                pos += 1
            continue
        start = pos
        while pos < len(data) and not data[pos:pos + 1].isspace():
            pos += 1
        tokens.append(int(data[start:pos].decode("ascii")))
    pos += 1  # single whitespace byte before raw RGB
    width, height, maxval = tokens
    if maxval != 255:
        raise ValueError(f"{path}: unsupported maxval {maxval}")
    raw = data[pos:]
    expected = width * height * 3
    if len(raw) != expected:
        raise ValueError(f"{path}: expected {expected} RGB bytes, got {len(raw)}")
    return width, height, raw


def png_chunk(chunk_type: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + chunk_type + payload + struct.pack(">I", crc)


def encode_png(width: int, height: int, rgb: bytes) -> bytes:
    stride = width * 3
    rows = bytearray()
    for y in range(height):
        rows.append(0)  # filter type 0 (None)
        rows.extend(rgb[y * stride:(y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(rows), level=9)
    return b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", idat) + png_chunk(b"IEND", b"")


def decode_png_rgb(path: Path):
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: invalid PNG header")
    pos = 8
    width = height = 0
    idat = bytearray()
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, comp, filt, inter = struct.unpack(">IIBBBBB", payload)
            if (bit_depth, color_type, comp, filt, inter) != (8, 2, 0, 0, 0):
                raise ValueError(f"{path}: unsupported PNG format")
        elif ctype == b"IDAT":
            idat.extend(payload)
        elif ctype == b"IEND":
            break
    raw = zlib.decompress(bytes(idat))
    stride = width * 3
    rgb = bytearray()
    for y in range(height):
        start = y * (stride + 1)
        if raw[start] != 0:
            raise ValueError(f"{path}: unsupported PNG scanline filter {raw[start]}")
        rgb.extend(raw[start + 1:start + 1 + stride])
    return width, height, bytes(rgb)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True, help="Path to psynet_ui_render_samples executable")
    parser.add_argument("--check", action="store_true", help="Verify docs/images/ matches freshly rendered output")
    args = parser.parse_args()

    binary = Path(args.binary).resolve()
    if not binary.is_file():
        print(f"Missing renderer binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([str(binary), str(ROOT), tmp], check=True)
        if not args.check:
            OUT_DIR.mkdir(parents=True, exist_ok=True)
        stale = 0
        for name in SAMPLES:
            w, h, rgb = read_ppm(Path(tmp) / f"{name}.ppm")
            out_path = OUT_DIR / f"{name}.png"
            if args.check:
                if not out_path.is_file():
                    print(f"MISSING: {out_path}")
                    stale += 1
                    continue
                ew, eh, ergb = decode_png_rgb(out_path)
                if (w, h, rgb) != (ew, eh, ergb):
                    print(f"STALE: {out_path} differs from fresh render")
                    stale += 1
            else:
                out_path.write_bytes(encode_png(w, h, rgb))
                print(f"wrote {out_path.relative_to(ROOT)} ({out_path.stat().st_size} bytes)")
        if args.check:
            if stale:
                print(f"{stale} sample image(s) out of date", file=sys.stderr)
                return 1
            print(f"All {len(SAMPLES)} sample images are up to date")
    return 0


if __name__ == "__main__":
    sys.exit(main())
