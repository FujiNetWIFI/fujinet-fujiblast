#!/usr/bin/env python3
"""mkgfx_pmd85.py -- the art -> the Tesla PMD 85's data (mono).

    python3 tools/mkgfx_pmd85.py OUTDIR            # writes OUTDIR/gfxdata.c, gfxcodes.h
    python3 tools/mkgfx_pmd85.py OUTDIR --preview DIR   # and PNGs of how it looks (needs Pillow)

The PMD 85's screen is 288x256 dots, 48 bytes a line: a byte is six dots,
bit 0 the leftmost, and bits 6-7 its attribute (on a mono monitor 00 full,
01 half bright, 10 blinking). The Atari's cell (4 colour clocks) is a byte
here, so the Atari's art is widened by half: two of its pixels make three
dots (the middle one whichever of the two matters more), and a tile is 2
bytes by 16 lines. The colours become dots: the floor is dark, light and
yellow are lit, and the rest are dithered (per tile: TILE_DOTS). A few
tiles are drawn by hand instead (HAND_TILES: the trophy).

  tile_gfx    tile frames, 16 lines of 2 bytes
  tile_anim   per tile, the frame for each of the 4 animation phases
  cell_gfx    the arena's wall and the side panel's: 8 lines of a byte
  logo_rows   the logo's different lines, 27 bytes each; logo_line, which
              of them each of its 24 lines is
  spr_gfx     the bombers (gfx/pmd85/sprites.png: 12x16 cells in
              artlayout's SPRITES order, drawn from gfx/sprites.png's 8x16
              with the middle two columns doubled, the visor dark with eyes
              in it; edited by hand), a frame 16 lines of d0, d1, the lit dots (gfxa.asm XORs them on:
              the visor is dark because the floor is), each 6 dots v stored
              as its place in a page of video RAM's hidden columns,
              (v >> 4) * 64 + 48 + (v & 15): gfxa.asm shifts them to the dot
              they start on by tables kept there
Identical tile frames are stored once.
  font_gfx    text: 64 glyphs (ASCII 32-95), 8 lines of 6 dots
              (gfx/pmd85/font.txt, the Fuji Battleship PMD 85 port's)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlayout import ROLE_RGB, TILES, SPRITES  # noqa: E402
from png import Image  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


# Dot patterns, by the dot's place on the screen (x, y): a tile is a whole
# number of bytes (an even number of dots) wide, so they line up anywhere.
def lit(x, y):
    return 1


def dark(x, y):
    return 0


def half(x, y):             # a checkerboard
    return (x + y) & 1


def quarter(x, y):          # one dot in four
    return (x & 1) == 0 and (y & 1) == 0


# role -> dots; per tile, the roles that differ
ROLE_DOTS = {".": dark, "w": lit, "y": lit, "o": half, "k": dark}
FLAME = {"y": half}
POWERUP = {"k": quarter, "o": half}
TILE_DOTS = {
    "bomb": {"k": half},
    "burn": {"y": half},
    "flameC": FLAME, "flameH": FLAME, "flameV": FLAME,
    "flameL": FLAME, "flameR": FLAME, "flameU": FLAME, "flameD": FLAME,
    "fire": POWERUP, "bombup": POWERUP, "speed": POWERUP, "kick": POWERUP, "glove": POWERUP,
    "trophy": {"k": half},
}
POWERUPS = ("fire", "bombup", "speed", "kick", "glove")
# tiles drawn for the PMD 85 by hand (12x16 dots, # lit), not from tiles.png
HAND_TILES = {
    "trophy": (                 # a cup a dot apart from the next, packed;
        "............",         #  2 lines over it, 1 under (the stand at
        "............",         #  even lines: a ColorACE pair of its own)
        ".#########..",
        "#.#######.#.",
        "#.#######.#.",
        "#.#######.#.",
        ".#########..",
        "..#######...",
        "...#####....",
        "....###.....",
        "....###.....",
        "...#####....",
        "..#######...",
        "..#######...",
        "..#######...",
        "............",
    ),
}
# of two Atari pixels, the one the middle dot takes (the higher)
ROLE_PRIO = {".": 0, "k": 1, "o": 2, "y": 3, "w": 4}



def role_of(p):
    return min(ROLE_RGB.items(), key=lambda kv: sum((a - b) ** 2 for a, b in zip(kv[1], p[:3])))[0]


def widen(row, prio):
    """Two pixels -> three dots: the first, the one that matters more, the second."""
    out = []
    for i in range(0, len(row), 2):
        a, b = row[i], row[i + 1]
        out += [a, max(a, b, key=lambda r: prio[r]), b]
    return out


def pack(dots):
    """Dots (a multiple of 6) -> bytes, the leftmost in bit 0."""
    out = []
    for i in range(0, len(dots), 6):
        out.append(sum(1 << k for k, d in enumerate(dots[i:i + 6]) if d))
    return out


def tiles():
    img = Image(os.path.join(ROOT, "gfx", "tiles.png"))
    frames, anim = [], []
    for i, name in enumerate(TILES):
        if name in HAND_TILES:
            data = []
            for row in HAND_TILES[name]:
                data += pack([c == "#" for c in row])
            if data not in frames:
                frames.append(data)
            anim.append([frames.index(data)] * 4)
            continue
        dmap = dict(ROLE_DOTS)
        dmap.update(TILE_DOTS.get(name, {}))
        mine = []
        for f in range(4):
            roles = [[role_of(img.getpixel((f * 8 + x, i * 16 + y))) for x in range(8)] for y in range(16)]
            if f and all(r == "." for row in roles for r in row):
                break               # an empty column: no more frames
            data = []
            for y, row in enumerate(roles):
                w = widen(row, ROLE_PRIO)
                data += pack([dmap[r](x, y) for x, r in enumerate(w)])
            if data in frames:
                mine.append(frames.index(data))
            else:
                mine.append(len(frames))
                frames.append(data)
        n = len(mine)
        if n == 1:
            order = [0, 0, 0, 0]
        elif n == 2:
            order = [0, 0, 1, 1] if name in POWERUPS else [0, 1, 0, 1]
        elif n == 4:
            order = [0, 1, 2, 3]
        else:
            raise ValueError(f"{name}: {n} frames")
        anim.append([mine[k] for k in order])
    return frames, anim


def cells():
    """The wall and the panel: the Atari's 4x8 cells, light on dark."""
    img = Image(os.path.join(ROOT, "gfx", "glyphs.png"))
    out = []
    for i in range(2):
        rows = []
        for y in range(8):
            w = widen([role_of(img.getpixel((i * 4 + x, y))) for x in range(4)], ROLE_PRIO)
            rows += pack([1 if r == "w" else half(x, y) if r != "." and i == 0 else 0
                          for x, r in enumerate(w)])
        out.append(rows)
    return out


def logo():
    img = Image(os.path.join(ROOT, "gfx", "logo.png"))
    assert (img.width, img.height) == (108, 24), (img.width, img.height)
    dmap = {".": dark, "w": lit, "y": lit, "o": lit, "k": half}
    out = []
    for y in range(24):
        w = widen([role_of(img.getpixel((x, y))) for x in range(108)], ROLE_PRIO)
        out.append(pack([dmap[r](x, y) for x, r in enumerate(w)]))
    rows = []
    for r in out:
        if r not in rows:
            rows.append(r)
    return rows, [rows.index(r) for r in out]


def sprites():
    """gfx/pmd85/sprites.png: 12x16 cells, an opaque pixel a lit dot."""
    img = Image(os.path.join(ROOT, "gfx", "pmd85", "sprites.png"))
    out = []
    for i in range(len(SPRITES)):
        data = []
        for y in range(16):
            d = pack([img.getpixel((i * 12 + x, y))[3] >= 128 for x in range(12)])
            data += [hidden_place(v) for v in d]
        out.append(data)
    return out


def hidden_place(v):
    """6 dots v -> its place in a page of hidden columns (gfxa.asm)."""
    return (v & 0x30) << 2 | 0x30 | (v & 15)


def unplace(e):
    return (e >> 2) & 0x30 | (e & 15)


def font():
    """gfx/pmd85/font.txt: '@ hh name' then 8 lines of 6 ('#' lit)."""
    glyphs, code, rows = {}, None, []
    for line in open(os.path.join(ROOT, "gfx", "pmd85", "font.txt")):
        line = line.rstrip("\n")
        if line.startswith("@"):
            code, rows = int(line.split()[1], 16), []
        elif code is not None and line and line[0] in ".#":
            rows.append(sum(1 << k for k, c in enumerate(line[:6]) if c == "#"))
            if len(rows) == 8:
                glyphs[code] = rows
                code = None
    return [glyphs.get(c, [0] * 8) for c in range(32, 96)]


def carray(name, rows):
    out = [f"const uint8_t {name} = {{"]
    for r in rows:
        out.append("    { " + ", ".join(f"0x{b:02X}" for b in r) + " },")
    out.append("};")
    return "\n".join(out)


# ---- the preview: a mono monitor -------------------------------------------
def preview(out, frames, anim, cell, lg, spr, fnt):
    from PIL import Image as PI
    os.makedirs(out, exist_ok=True)
    S = 3
    ON, OFF = (230, 255, 230), (0, 0, 0)

    def put(im, x, y, on):
        for dx in range(S):
            for dy in range(S):
                im.putpixel((x * S + dx, y * S + dy), ON if on else OFF)

    def blit(im, x0, y0, data, w):
        for y in range(len(data) // w):
            for b in range(w):
                v = data[y * w + b]
                for k in range(6):
                    put(im, x0 + b * 6 + k, y0 + y, v >> k & 1)

    # a mock arena: the wall, a row of each tile, bombers of each seat
    W, H = 240, 200
    im = PI.new("RGB", (W * S, H * S), OFF)
    for x in range(40):
        blit(im, x * 6, 192, cell[0], 1)
    for i, f in enumerate(frames):
        blit(im, (i % 18) * 13, (i // 18) * 17, f, 2)
    for i in range(len(SPRITES)):
        x0, y0 = (i % 18) * 13, 60 + (i // 18) * 18
        for y in range(16):
            d = [unplace(e) for e in spr[i][y * 2:y * 2 + 2]]
            for b in range(2):
                for k in range(6):
                    if d[b] >> k & 1:
                        put(im, x0 + b * 6 + k, y0 + y, 1)
    rows, idx = lg
    for y in range(24):
        blit(im, 0, 100 + y, rows[idx[y]], 27)
    for i, g in enumerate(fnt):
        blit(im, (i % 40) * 6, 130 + (i // 40) * 9, g, 1)
    im.save(os.path.join(out, "sheet.png"))


def main():
    args = sys.argv[1:]
    prev = None
    if "--preview" in args:
        k = args.index("--preview")
        prev = args[k + 1]
        del args[k:k + 2]
    out = args[0] if args else os.path.join(ROOT, "gen", "pmd85")
    os.makedirs(out, exist_ok=True)
    frames, anim = tiles()
    cell = cells()
    lg = logo()
    spr = sprites()
    fnt = font()

    h = ["/* GENERATED by tools/mkgfx_pmd85.py: do not edit. */",
         "#ifndef GFXCODES_H", "#define GFXCODES_H", "#include <stdint.h>", ""]
    for i, name in enumerate(SPRITES):
        h.append(f"#define FR_{name.upper():8s} {i}")
    h += ["",
          f"#define N_SPR_FRAMES {len(SPRITES)}",
          f"#define N_TFRAMES    {len(frames)}",
          f"#define T_TROPHY     {TILES.index('trophy')}",
          f"#define N_TGFX       {len(TILES)}",
          "#define CELL_WALL    0",
          "#define CELL_PANEL   1",
          "#define LOGO_BYTES   27",
          "#define LOGO_LINES   24",
          "",
          "extern const uint8_t tile_gfx[N_TFRAMES][32];",
          "extern const uint8_t tile_anim[N_TGFX][4];",
          "extern const uint8_t cell_gfx[2][8];",
          f"#define LOGO_ROWS    {len(lg[0])}",
          "extern const uint8_t logo_rows[LOGO_ROWS][LOGO_BYTES];",
          "extern const uint8_t logo_line[LOGO_LINES];",
          "extern const uint8_t spr_gfx[N_SPR_FRAMES][32];",
          "extern const uint8_t font_gfx[64][8];",
          "", "#endif", ""]
    open(os.path.join(out, "gfxcodes.h"), "w").write("\n".join(h))

    c = ["/* GENERATED by tools/mkgfx_pmd85.py from gfx/*.png and gfx/pmd85/font.txt: do not edit. */",
         "#include <stdint.h>", '#include "gfxcodes.h"', "",
         carray("tile_gfx[N_TFRAMES][32]", frames), "",
         carray("tile_anim[N_TGFX][4]", anim), "",
         carray("cell_gfx[2][8]", cell), "",
         carray("logo_rows[LOGO_ROWS][LOGO_BYTES]", lg[0]), "",
         "const uint8_t logo_line[LOGO_LINES] = { " + ", ".join(map(str, lg[1])) + " };", "",
         carray("spr_gfx[N_SPR_FRAMES][32]", spr), "",
         carray("font_gfx[64][8]", fnt), ""]
    open(os.path.join(out, "gfxdata.c"), "w").write("\n".join(c))
    size = len(frames) * 32 + len(anim) * 4 + 16 + len(lg[0]) * 27 + 24 + len(spr) * 32 + 64 * 8
    print(f"{out}: {len(frames)} tile frames, {len(SPRITES)} sprite frames, {size} bytes")
    if prev:
        preview(prev, frames, anim, cell, lg, spr, fnt)


if __name__ == "__main__":
    main()
