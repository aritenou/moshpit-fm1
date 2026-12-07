#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Moshpit CI: print PPM screens as base64 PNGs between markers, so a screen can be read back from a job's log.
    python3 tools/ci/ppm_to_b64png.py FILE.ppm...      (no third-party modules)"""
import base64, struct, sys, zlib, os


def ppm(path):
    data = open(path, "rb").read()
    parts, i = [], 0
    while len(parts) < 4:                       # P6 w h max, comments skipped
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b"#":
            i = data.index(b"\n", i) + 1
            continue
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        parts.append(data[i:j])
        i = j
    w, h = int(parts[1]), int(parts[2])
    return w, h, data[i + 1:i + 1 + w * h * 3]


def png(w, h, rgb):
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


for f in sys.argv[1:]:
    w, h, rgb = ppm(f)
    b = base64.b64encode(png(w, h, rgb)).decode()
    print(f"=== PNG {os.path.basename(f)} {w}x{h} ===")
    for k in range(0, len(b), 4000):
        print(b[k:k + 4000])
    print(f"=== END {os.path.basename(f)} ===")
