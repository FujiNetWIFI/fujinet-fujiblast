#!/usr/bin/env python3
"""check.py -- the arena on the screen against the art: what a script's
`dump`s hold (NAME.e1, bank $E1's $2000-$9FFF, what shows; NAME.b1, bank 1's
$2000-$BFFF; NAME.b0, bank 0) put beside the picture rebuilt from gfx/shr
and gfx/namco.bin, the tiles, sprites and text the game says are there.

    tools/gsrig/check.py DIR NAME...

Any pixel that differs is a fault, in what shows or in bank 1's copy (but a
bomb on its way, which the game draws between tiles).
"""
import os
import re
import sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, ".."))
from artlayout import TILES, SPRITES  # noqa: E402
from mkgfx_shr import block, load, palettes, CLEAR  # noqa: E402

ROOT = os.path.join(here, "..", "..")
labels = {}
for row in open(os.path.join(ROOT, "build", "apple2gs", "link.lbl")):
    words = row.split()
    labels.setdefault(words[2][1:], int(words[1], 16))
pal = palettes()
tiles = load("tiles.png")
font = open(os.path.join(ROOT, "gfx", "namco.bin"), "rb").read()
sheet, large = load("sprites.png"), load("bigwin.png")
cells, icons = load("cells.png"), load("icons8.png")


def pixels(data):
    return [[val for byte in data[row * 160:row * 160 + 160] for val in (byte >> 4, byte & 15)] for row in range(200)]


def check(where, name):
    shown = open("%s/%s.e1" % (where, name), "rb").read()
    one = open("%s/%s.b1" % (where, name), "rb").read()
    low = open("%s/%s.b0" % (where, name), "rb").read()

    def words(label, count=4):
        at = labels[label] - 0x2000
        return [one[at + num * 2] | one[at + num * 2 + 1] << 8 for num in range(count)]
    if low[0x0360] or low[0x0362] or low[0x0376] != 8:     # (LIFTED, NDIRTY, NN: gs.inc)
        print("%s: in the middle of a redraw" % name)
        return 0
    phase = low[0x0324]
    back = pal["bg arena"]
    pic = [[back[row] >> 4, back[row] & 15] * 160 for row in range(200)]

    def put(left, top, rows):
        for down, row in enumerate(rows):
            for across, val in enumerate(row):
                if val != CLEAR and 0 <= left + across < 320 and top + down < 200:
                    pic[top + down][left + across] = val
    for col in range(6, 34):
        put(col * 8, 8, block(cells, 0, 8, 8, 8))
        put(col * 8, 192, block(cells, 0, 0, 8, 8))
    for row in range(16, 192, 16):
        put(48, row, block(cells, 0, 0, 8, 16))
        put(264, row, block(cells, 0, 0, 8, 16))
    at = labels["tile_at"] - 0x2000
    for num, tile in enumerate(one[at:at + 143]):
        kind = TILES[tile]
        frame = phase if kind in ("bomb", "dud") else 1 if tile >= 13 else 0
        put(56 + num % 13 * 16, 16 + num // 13 * 16, block(tiles, frame * 16, tile * 16, 16, 16))
    chars, styles = labels["_tch"], labels["_tst"]    # (the text; 0xFF: art)
    for num in range(1000):
        row, col = divmod(num, 40)
        char, style = low[chars + num], low[styles + num]
        if char in (32, 0xFF) or (row == 0 and col >= 20):
            continue
        wide = 2 if row == 0 else 1
        for down in range(8):
            bits = font[(char - 32) * 8 + down]
            for across in range(8 * wide):
                if bits >> (7 - across // wide) & 1:
                    pic[row * 8 + down][col * 8 * wide + across] = pal["style %d" % style][down]
    for num in range(5):
        if low[labels["_stat_on"] + num]:
            put(8, 24 + num * 32, block(icons, num * 16, 0, 16, 16))
    on, left, top = words("S_ON"), words("S_X"), words("S_Y")
    frame, seat = words("S_FR"), words("S_SE")
    for num in range(4):
        if on[num]:
            put(left[num], top[num], block(sheet, frame[num] * 16, seat[num] * 16, 16, 16))
    bad = 0
    for kind, data, want in (("shown", shown, pic), ("bank 1", one[:32000], pic)):
        got = pixels(data)
        diff = [(row, col) for row in range(200) for col in range(320) if got[row][col] != want[row][col]]
        bad += len(diff)
        if diff and os.environ.get("SHOW"):         # (three across: what is there, the art, where)
            from PIL import Image
            img = Image.new("RGB", (960, 200))
            tone = [tuple(17 * (val >> cut & 15) for cut in (8, 4, 0)) for val in pal["pal arena"]]
            for row in range(200):
                for col in range(320):
                    base = (row & 15) * 16
                    img.putpixel((col, row), tone[base + got[row][col]])
                    img.putpixel((320 + col, row), tone[base + want[row][col]])
                    img.putpixel((640 + col, row), (255, 0, 0) if got[row][col] != want[row][col] else (0, 0, 0))
            img.resize((1920, 400), 0).save("%s/%s-%s.png" % (where, name, kind.replace(" ", "")))
        print("%s %s: %d pixels differ%s" % (name, kind, len(diff), ", the first at line %d, %d" % diff[0] if diff else ""))
    if list(shown[0x7D00:0x7DC8]) != [row & 15 for row in range(200)]:
        print("%s: the lines' palettes are not the arena's" % name)
        bad += 1
    return bad


sys.exit(1 if sum(check(sys.argv[1], name) for name in sys.argv[2:]) else 0)
