# Draws 13조's sketch of floor 7 (Docs/기획/확정_정리.md, 13조의 지도) into Tools/art/photos13/T_EV7_Map13.png.
# The floor's alleys from the real plan, in pencil on paper. The shortcut is not on it, being on nobody's map, and the
# elevator's car is not (it stopped running before 13조 came). A hand in the corner for "왼" (keep the left hand on the
# wall). The yard is drawn as the open ground it is, not as a grid of strokes (it read as a knot of narrow alleys), and
# the plan is drawn as the floor is seen from above: the plan's rows run south, but the building's Y runs north, so row 0
# is at the bottom. The words, 중앙 계단, are written in with the game's own typeface (Content/Unchanged/Fonts) when
# Pillow is there.
#   python -I Tools/map/make_13jo_map.py
import io
import os
import random
import re
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAZE = os.path.join(ROOT, "Source", "ProjectUnchanged", "Unchanged", "UnchangedMaze.cpp")
OUT_DIR = os.path.join(ROOT, "Tools", "art", "photos13")
OUT = os.path.join(OUT_DIR, "T_EV7_Map13.png")

with io.open(MAZE, encoding="utf-8") as f:
    src = f.read()
b = src.index("Floor7[UnchangedMaze::Size]")
s = src.index("{", b)
e = src.index("};", s)
G = re.findall(r'TEXT\("([^"]+)"\)', src[s:e])


def walkable(x, r):
    # the plan as generated: the shortcut (opened in UnchangedMaze::At) is not in it
    if not (0 <= x < 32 and 0 <= r < 32):
        return False
    if 15 <= x <= 16 and 17 <= r <= 18:
        return True
    return G[r][x] in ".o"


# the part the central stair door opens on
start = (17, 12)
part = {start}
todo = [start]
while todo:
    x, r = todo.pop()
    for dx, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        n = (x + dx, r + dr)
        if walkable(*n) and n not in part:
            part.add(n)
            todo.append(n)

C = 24          # pixels a cell
M = 48          # margin
W = H = 32 * C + 2 * M
PAPER = (226, 218, 196)
PENCIL = (70, 66, 60)
img = [[list(PAPER) for _ in range(W)] for _ in range(H)]
rnd = random.Random(13)

# paper grain
for y in range(H):
    for x in range(W):
        g = rnd.randint(-6, 6)
        img[y][x] = [max(0, min(255, c + g)) for c in img[y][x]]


def dot(x, y, shade=1.0, w=1):
    for oy in range(-w, w + 1):
        for ox in range(-w, w + 1):
            px, py = int(x) + ox, int(y) + oy
            if 0 <= px < W and 0 <= py < H:
                img[py][px] = [int(p * (1 - 0.8 * shade) + q * 0.8 * shade) for p, q in zip(img[py][px], PENCIL)]


def line(x0, y0, x1, y1, w=1):
    n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
    jx, jy = rnd.uniform(-1.2, 1.2), rnd.uniform(-1.2, 1.2)
    for i in range(n):
        t = i / max(1, n - 1)
        dot(x0 + (x1 - x0) * t + jx * (1 - abs(2 * t - 1)), y0 + (y1 - y0) * t + jy * (1 - abs(2 * t - 1)), 0.9, w)


def cx(x):
    return M + x * C + C // 2


def cy(r):
    return M + (31 - r) * C + C // 2


def is_yard(x, r):
    return (15 <= x <= 16 and 17 <= r <= 18) or (0 <= x < 32 and 0 <= r < 32 and G[r][x] == "o")


# the alleys as pencil strokes from cell to cell; within the yard, no strokes
for (x, r) in part:
    for dx, dr in ((1, 0), (0, 1)):
        n = (x + dx, r + dr)
        if n in part and not (is_yard(x, r) and is_yard(*n)):
            line(cx(x), cy(r), cx(n[0]), cy(n[1]), 1)

# the yard: its outline, along the cell edges where yard meets wall
H2 = C // 2
for (x, r) in part:
    if not is_yard(x, r):
        continue
    for dx, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        n = (x + dx, r + dr)
        if is_yard(*n) or n in part:
            continue
        mx, my = cx(x) + dx * H2, cy(r) - dr * H2
        if dx:
            line(mx, my - H2, mx, my + H2, 1)
        else:
            line(mx - H2, my, mx + H2, my, 1)

# the stair door: a short bar across the way out, on the stairwell's side (row 11, drawn below row 12)
line(cx(17) - 9, cy(12) + 12, cx(17) + 9, cy(12) + 12, 2)


# a hand, palm out, inside the south-west block, clear of the alleys
hx, hy = 230, 650
for i in range(40):
    import math
    a = math.pi * 2 * i / 40
    dot(hx + 16 * math.cos(a), hy + 18 * math.sin(a), 0.9, 1)
for k, (fx, length) in enumerate(((-12, 22), (-4, 30), (4, 32), (12, 26))):
    line(hx + fx, hy - 14, hx + fx, hy - 14 - length, 1)
line(hx - 15, hy, hx - 30, hy - 14, 1)   # the thumb, on the left: the left hand

os.makedirs(OUT_DIR, exist_ok=True)
raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in img)


def chunk(tag, data):
    c = struct.pack(">I", len(data)) + tag + data
    return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
with open(OUT, "wb") as f:
    f.write(png)

try:
    from PIL import Image, ImageDraw, ImageFont
    FONT = os.path.join(ROOT, "Content", "Unchanged", "Fonts", "GmarketSansTTFMedium.ttf")
    pic = Image.open(OUT).convert("RGB")
    pen = ImageDraw.Draw(pic)
    font = ImageFont.truetype(FONT, 20)
    pen.text((cx(17) + 16, cy(12) + 4), "중앙 계단", fill=PENCIL, font=font)
    pic.save(OUT)
except ImportError:
    pass
print("wrote", OUT, W, H, "cells", len(part))
