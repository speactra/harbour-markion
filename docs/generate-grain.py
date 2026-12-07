#!/usr/bin/env python3
# Generates qml/components/grain.png: a fine, irregular matte grain tile.
# Generated from a seeded PRNG, so the output is reproducible; no third-party image is used.
# Usage: python3 -I docs/generate-grain.py qml/components/grain.png
import random, struct, sys, zlib

W = H = 256
rnd = random.Random(20261204)
# White noise, then a light horizontal 3-tap blend so grains read as faint brushed streaks
# rather than pixel static. Torus-wrapped so the 256 px tile edge carries no seam.
raw = [[rnd.random() for _ in range(W)] for _ in range(H)]
rows = []
for y in range(H):
    row = bytearray([0])  # PNG filter type 0
    for x in range(W):
        v = 0.5 * raw[y][x] + 0.25 * raw[y][(x - 1) % W] + 0.25 * raw[y][(x + 1) % W]
        v = (v - 0.5) * 2.4 + 0.5          # restore contrast lost by blending
        g = max(0, min(255, int(v * 255)))
        row += bytes((g, g, g, 255))
    rows.append(bytes(row))

def chunk(tag, data):
    c = struct.pack(">I", len(data)) + tag + data
    return c + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)

png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) \
    + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
with open(sys.argv[1], "wb") as f:
    f.write(png)
