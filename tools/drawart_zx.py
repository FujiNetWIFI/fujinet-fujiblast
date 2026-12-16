#!/usr/bin/env python3
"""drawart_zx.py -- FujiBlast's art for the ZX Spectrum on the NIRVANA+ engine:
256x192, an attribute (ink, paper, one BRIGHT for both) for every 8x2 block in
rows 1-23, every 8x8 cell in row 0 (the HUD). Written out as gfx/zx/*.png
(tools/mkgfx_zx.py converts it).

The designs are drawart_cga.py's (original art), recoloured per tile and then
squeezed to the Spectrum's rule: an 8x2 block keeps the pair of colours (both
bright or both not; black is either) that changes the fewest pixels, the rest
turning into the nearer of the two.

The bombers are the engine's sprites: a sprite's block takes its own
attribute, so its paper is the floor's and its ink is one colour, the seat's
or black: each 8x2 block of a frame says which (the commoner), and pixels of
the other become ink, except the eyes, which are holes in the visor. The
visor is redrawn two lines tall, on a band of its own.

    python3 tools/drawart_zx.py                # rewrites gfx/zx/*.png
    python3 tools/drawart_zx.py --preview D    # also mock screens into D
"""
import os
import sys
from collections import Counter

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drawart_cga as C  # noqa: E402
from artlayout import TILES, SPRITES  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

# The Spectrum's colours as MAME shows them: 0-7 plain, 8-15 bright (8 is black).
RGB = [(0, 0, 0), (0, 0, 0xBF), (0xBF, 0, 0), (0xBF, 0, 0xBF), (0, 0xBF, 0), (0, 0xBF, 0xBF),
       (0xBF, 0xBF, 0), (0xBF, 0xBF, 0xBF),
       (0, 0, 0), (0, 0, 0xFF), (0xFF, 0, 0), (0xFF, 0, 0xFF), (0, 0xFF, 0), (0, 0xFF, 0xFF),
       (0xFF, 0xFF, 0), (0xFF, 0xFF, 0xFF)]
(BLACK, BLUE, RED, MAGENTA, GREEN, CYAN, YELLOW, WHITE) = range(8)
BRIGHT = 8
FLOOR = GREEN
# The seats: white, red, cyan, yellow, plain like the floor (a sprite's ink
# and paper share BRIGHT).
SEAT_COL = [WHITE, RED, CYAN, YELLOW]


def bright(c):
    return None if c in (0, 8) else c >= 8


def dist(a, b):
    return sum((x - y) ** 2 for x, y in zip(RGB[a], RGB[b]))


def pair_ok(a, b):
    ba, bb = bright(a), bright(b)
    return ba is None or bb is None or ba == bb


stats = Counter()


def squeeze(rows, what, lines=2):
    """rows: lists of colour indices; every aligned 8 x lines block -> at most
    2 colours that one attribute can show."""
    for y0 in range(0, len(rows), lines):
        for x0 in range(0, len(rows[0]), 8):
            cells = [(y, x) for y in range(y0, min(y0 + lines, len(rows)))
                     for x in range(x0, min(x0 + 8, len(rows[0])))]
            cnt = Counter(rows[y][x] for y, x in cells)
            cols = list(cnt)
            if len(cols) == 1 or (len(cols) == 2 and pair_ok(*cols)):
                continue
            best = None
            for a in range(16):
                for b in range(a, 16):
                    if not pair_ok(a, b):
                        continue
                    cost = sum(n * min(dist(c, a), dist(c, b)) for c, n in cnt.items())
                    # prefer keeping colours that are there
                    cost += 1 if a not in cnt else 0
                    cost += 1 if b not in cnt else 0
                    if best is None or cost < best[0]:
                        best = (cost, a, b)
            _, a, b = best
            for y, x in cells:
                c = rows[y][x]
                n = a if dist(c, a) <= dist(c, b) else b
                if n != c:
                    rows[y][x] = n
                    stats[what] += 1
    return rows


def paint(rows, m):
    return [[m[p] for p in r] for r in rows]


# ---- tiles -----------------------------------------------------------------

# powerups: a blue panel, the icon in its accent (unlit: plain, lit: bright)
ICON_ACCENT = {"fire": YELLOW, "bombup": CYAN, "speed": WHITE, "kick": GREEN, "glove": MAGENTA}

TROPHY = [
    "................",
    "..wwwwwwwwwwww..",
    "wwwwwwwwwwwwwwww",
    "w..wwwwwwwwww..w",
    "w..wwwwwwwwww..w",
    ".w.wwwwwwwwww.w.",
    "..wwwwwwwwwwww..",
    "....wwwwwwww....",
    "......wwcc......",
    "......wwcc......",
    "......wwcc......",
    ".....wwwccc.....",
    "....rrrrrrrr....",
    "....wwwwwwww....",
    "....rrrrrrrr....",
    "................",
]


# The flames, drawn for 8x2 blocks (each block one or two of black, red,
# yellow, white: all bright, black either): a horizontal piece is layered in
# 2-line bands (red, yellow, a white core, yellow, red), a vertical one in
# 4-pixel columns (red, yellow, yellow, red); where fire meets the floor the
# floor is black (the floor's green is plain, the fire bright). Frame 1
# flickers: the bands and columns shift.
FK, FR, FY, FW = BLACK, RED + BRIGHT, YELLOW + BRIGHT, WHITE + BRIGHT


def flame_zx(kind, f):
    rows = [[FLOOR] * 16 for _ in range(16)]
    hband = [None, FR, FY, FW, FW, FY, FR, None] if f == 0 else [None, FR, FW, FW, FY, FY, FR, None]
    vcol = [FR, FY, FY, FR] if f == 0 else [FR, FW, FW, FR]

    def hpiece(x0, x1, starts=None):
        for b in range(8):
            for y in (b * 2, b * 2 + 1):
                for x in range(x0, x1):
                    c = hband[b]
                    if c is None:       # the floor's bands
                        continue
                    if starts and starts(b, x):
                        rows[y][x] = FK
                    else:
                        rows[y][x] = c

    def vpiece(y0, y1, width=None):
        for y in range(y0, y1):
            for x in range(16):
                w = width(y) if width else 8
                if abs(x - 7.5) > w:
                    rows[y][x] = FK if w < 8 else rows[y][x]
                else:
                    rows[y][x] = vcol[x // 4]
    if kind == "H":
        hpiece(0, 16)
    elif kind in "LR":
        # tapered to the tip: outer bands start further in
        tip = {1: 6, 2: 3, 3: 1, 4: 1, 5: 3, 6: 6}

        def starts(b, x):
            d = x if kind == "L" else 15 - x
            return d < tip.get(b, 0)
        hpiece(0, 16, starts)
    elif kind == "V":
        vpiece(0, 16)
    elif kind in "UD":
        def width(y):
            d = y if kind == "U" else 15 - y
            return {0: 2, 1: 2, 2: 6, 3: 6}.get(d, 8)
        vpiece(0, 16, width)
        for y in range(16):
            d = y if kind == "U" else 15 - y
            if d < 2:           # the tip: yellow in black
                for x in range(16):
                    rows[y][x] = FY if 6 <= x <= 9 else FK
            elif d < 4:         # then red in black
                for x in range(16):
                    rows[y][x] = FR if 2 <= x <= 13 else FK
    elif kind == "C":
        # the burst: the vertical layering top and bottom, a white-hot core
        vpiece(0, 16)
        for y in range(2, 14):
            for x in range(16):
                rows[y][x] = FW if 4 <= x <= 11 and (2 < y < 13 or f) else FY
    return rows


def tile_sheet():
    src = C.tile_frames()
    src["trophy"] = [TROPHY]
    out = {}
    plain = {
        "floor": {".": FLOOR},
        # stone: light top, grey (plain white) body, black shade, on the floor
        "pillar": {".": FLOOR, "w": WHITE + BRIGHT, "c": WHITE, "r": WHITE},
        # bricks: red, yellow tops, black joints
        "block": {".": BLACK, "w": YELLOW, "r": RED, "c": RED},
        "bomb": {".": FLOOR, "w": WHITE, "c": BLACK, "r": RED},
        "dud": {".": FLOOR, "w": WHITE, "c": BLUE, "r": RED},
        # (on the menus' bright blue: all bright)
        "trophy": {".": BLUE + BRIGHT, "w": YELLOW + BRIGHT, "c": YELLOW + BRIGHT, "r": RED + BRIGHT},
    }
    # the flames, bright: yellow core, red edge, on the floor
    for k in "CHVLRUD":
        plain["flame" + k] = {".": FLOOR, "w": YELLOW + BRIGHT, "r": RED + BRIGHT, "c": RED + BRIGHT}

    def burn(f):
        rows = [list(r) for r in C.bricks("r", "w")]
        rows = [[{"w": YELLOW + BRIGHT, "r": RED + BRIGHT, ".": BLACK}[p] for p in r] for r in rows]
        for tx, h in zip(([3, 8, 12] if f == 0 else [1, 6, 10, 14]), ([5, 6, 4] if f == 0 else [4, 6, 5, 4])):
            for y in range(h):
                for x in range(max(0, tx - 1), min(16, tx + 2)):
                    if abs(x - tx) <= (1 if y > 1 else 0) or y >= 2:
                        rows[y][x] = YELLOW + BRIGHT if y >= h - 3 and abs(x - tx) == 0 else RED + BRIGHT
        return rows
    for name, frames in src.items():
        if name.startswith("flame"):
            out[name] = [squeeze(flame_zx(name[5], f), "tile " + name) for f in range(len(frames))]
        elif name == "burn":
            out[name] = [squeeze(burn(0), "tile burn"), squeeze(burn(1), "tile burn")]
        elif name in ICON_ACCENT:
            a = ICON_ACCENT[name]
            # frame 0 unlit, frame 1 lit (bright)
            out[name] = [squeeze(paint(frames[0], {".": BLUE, "w": a, "c": a, "r": BLUE}), "tile " + name),
                         squeeze(paint(frames[1], {".": BLUE + BRIGHT, "w": a + BRIGHT, "c": a + BRIGHT,
                                                    "r": BLUE + BRIGHT}), "tile " + name)]
        else:
            out[name] = [squeeze(paint(f, plain[name]), "tile " + name) for f in frames]
    return out


# the wall: stone with black mortar (an 8x8 cell, 8x2 attributes); the
# panels' cell black
WALL_ROWS = ["wwwwwwwk", "gggggggk", "gggggggk", "kkkkkkkk",
             "wwwkwwww", "gggkgggg", "gggkgggg", "kkkkkkkk"]
WALL_M = {"w": WHITE + BRIGHT, "g": WHITE + BRIGHT, "k": BLACK}
CELLS = [squeeze(paint(WALL_ROWS, {"w": WHITE, "g": WHITE, "k": BLACK}), "wall"), [[BLACK] * 8 for _ in range(8)]]


# ---- logo: white top, red body, blue shadow, on black ----------------------

def logo_rows():
    rows = C.logo()
    m = {".": BLACK, "w": WHITE + BRIGHT, "r": RED + BRIGHT, "c": BLUE + BRIGHT}
    return squeeze(paint(rows, m), "logo")


# ---- sprites ---------------------------------------------------------------

# The visor two lines tall (rows 4-5), on a band of its own.
HEAD = [
    ".....######.....",
    "...##########...",
    "..############..",
    ".##############.",
    ".#vveevvvveevv#.",
    ".#vveevvvveevv#.",
    ".##############.",
    ".##############.",
    "..############..",
]
SIDE = [
    ".....######.....",
    "...##########...",
    "..############..",
    ".##############.",
    ".#######vvvveev.",
    ".#######vvvveev.",
    ".##############.",
    "..############..",
    "...##########...",
]


def sprite_frames():
    fr = C.sprite_frames()
    for k in "012":
        fr["down" + k] = HEAD + fr["down" + k][9:]
        fr["right" + k] = SIDE + fr["right" + k][9:]
        fr["left" + k] = C.mirror(fr["right" + k])
    fr["die0"] = fr["up0"]
    fr["die1"] = fr["left0"]
    return fr


def zx_sprite(frame, seat):
    """A frame (CGA roles) for a seat: (rows of colour or None, the ink of each
    8x2 block). Eyes are holes; trim, visor and body take the block's ink."""
    seat_c = SEAT_COL[seat]
    rows = [[None] * 16 for _ in range(16)]
    inks = {}
    for y0 in range(0, 16, 2):
        for x0 in (0, 8):
            n_seat = n_black = 0
            for y in (y0, y0 + 1):
                for x in range(x0, x0 + 8):
                    p = frame[y][x]
                    if p == "#":
                        n_seat += 1
                    elif p in "vt":
                        n_black += 1
            ink = BLACK if n_black > n_seat else seat_c
            inks[(y0 // 2, x0 // 8)] = ink
            for y in (y0, y0 + 1):
                for x in range(x0, x0 + 8):
                    if frame[y][x] in "#vt":
                        rows[y][x] = ink
    return rows, inks


# ---- writing ---------------------------------------------------------------

def put(img, x0, y0, rows):
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c is not None:
                img.putpixel((x0 + x, y0 + y), RGB[c])


def write_sheet(out):
    os.makedirs(out, exist_ok=True)
    tiles = tile_sheet()
    img = Image.new("RGB", (4 * 16, len(TILES) * 16), RGB[FLOOR])
    for i, name in enumerate(TILES):
        for f, rows in enumerate(tiles[name]):
            put(img, f * 16, i * 16, rows)
    img.save(os.path.join(out, "tiles.png"))
    img = Image.new("RGB", (16, 8), RGB[BLACK])
    for i, cell in enumerate(CELLS):
        put(img, i * 8, 0, cell)
    img.save(os.path.join(out, "cells.png"))
    rows = logo_rows()
    img = Image.new("RGB", (len(rows[0]), 24), RGB[BLACK])
    put(img, 0, 0, rows)
    img.save(os.path.join(out, "logo.png"))
    # the sprites keep the CGA sheet's roles (# body, t trim, v visor, e eyes)
    frames = sprite_frames()
    img = Image.new("RGBA", (len(SPRITES) * 16, 16), C.ROLE_RGBA["."])
    for i, name in enumerate(SPRITES):
        C.check(name, frames[name])
        C.put(img, i * 16, 0, frames[name], lambda p: C.ROLE_RGBA[p] if p != "." else None)
    img.save(os.path.join(out, "sprites.png"))


# ---- previews: mock screens, 256x192 in a border -----------------------------

class Screen:
    def __init__(self, bg):
        self.px = [[bg] * 256 for _ in range(192)]
        self.bg = bg

    def plot(self, x, y, c):
        if 0 <= x < 256 and 0 <= y < 192 and c is not None:
            self.px[y][x] = c

    def rows(self, x0, y0, rows):
        for y, r in enumerate(rows):
            for x, c in enumerate(r):
                self.plot(x0 + x, y0 + y, c)

    def text(self, col, row, s, fg, bg=None):
        font = C.namco()
        for i, ch in enumerate(s):
            g = C.glyph(font, ch)
            for y in range(8):
                for x in range(8):
                    if g[y][x] == "#":
                        self.plot((col + i) * 8 + x, row * 8 + y, fg)
                    elif bg is not None:
                        self.plot((col + i) * 8 + x, row * 8 + y, bg)

    def gradient_text(self, col, row, s, inks, bg):
        """Text on a multicolour row: each 2-line band its own ink."""
        font = C.namco()
        for i, ch in enumerate(s):
            g = C.glyph(font, ch)
            for y in range(8):
                for x in range(8):
                    self.plot((col + i) * 8 + x, row * 8 + y, inks[y // 2] if g[y][x] == "#" else bg)

    def sprite(self, x0, y0, frame, seat, big=False, paper=FLOOR):
        """A sprite: its 8x2 blocks (snapped to the engine's columns and even
        lines) take the floor's paper (the screen's, off the arena); then its
        pixels in their inks."""
        rows, _ = zx_sprite(frame, seat)
        if big:
            rows = [[p for p in r for _ in (0, 1)] for r in rows for _ in (0, 1)]
        h, w = len(rows), len(rows[0])
        y0 &= ~1
        c0, c1 = x0 // 8, (x0 + w - 1) // 8
        for y in range(y0, y0 + h):
            for c in range(c0, c1 + 1):
                # the box: the floor's paper wherever the sprite has no pixel
                for x in range(c * 8, c * 8 + 8):
                    if 0 <= y < 192 and 0 <= x < 256 and not (x0 <= x < x0 + w and rows[y - y0][x - x0] is not None):
                        self.px[y][x] = paper
        for y, r in enumerate(rows):
            for x, p in enumerate(r):
                self.plot(x0 + x, y0 + y, p)

    def save(self, path, scale=3, border=BLACK):
        bw = 24
        img = Image.new("RGB", ((256 + bw * 2) * scale, (192 + bw * 2) * scale), RGB[border])
        px = img.load()
        for y in range(192):
            for x in range(256):
                c = RGB[self.px[y][x]]
                for dy in range(scale):
                    for dx in range(scale):
                        px[(x + bw) * scale + dx, (y + bw) * scale + dy] = c
        img.save(path)


def mock_arena():
    import random
    s = Screen(FLOOR)
    tiles = tile_sheet()
    frames = sprite_frames()
    for y in range(0, 8):                       # HUD row
        for x in range(256):
            s.plot(x, y, BLACK)
    for (name, seat, wins), col in zip((("ANN", 0, "1"), ("BOB", 1, "0"), ("CAT", 2, "2"), ("DAN", 3, "1")),
                                       (2, 8, 18, 24)):
        s.text(col, 0, name, SEAT_COL[seat] + BRIGHT)
        s.text(col + 4, 0, wins, WHITE + BRIGHT)
    s.text(13, 0, "2:41", WHITE + BRIGHT)
    for r in range(1, 24):                      # panel and walls
        for c in range(32):
            wall = c in (4, 31) or r == 23
            if wall and c >= 4:
                s.rows(c * 8, r * 8, CELLS[0])
            elif c < 4:
                s.rows(c * 8, r * 8, CELLS[1])
    rnd = random.Random(7)
    grid = [["floor"] * 13 for _ in range(11)]
    for r in range(11):
        for c in range(13):
            if r % 2 and c % 2:
                grid[r][c] = "pillar"
            elif rnd.random() < 0.5 and not (r < 2 and c < 2) and not (r > 8 and c > 10):
                grid[r][c] = "block"
    for (c, r) in [(0, 0), (1, 0), (0, 1), (12, 10), (11, 10), (12, 9), (12, 0), (0, 10), (6, 8), (5, 8), (7, 8)]:
        grid[r][c] = "floor"
    grid[4][6] = "flameC"
    for c in (4, 5, 7, 8):
        grid[4][c] = "flameH"
    grid[4][3], grid[4][9] = "flameL", "flameR"
    grid[2][6], grid[6][6] = "flameU", "flameD"
    grid[3][6] = grid[5][6] = "flameV"
    grid[4][2] = "burn"
    grid[8][2], grid[8][4] = "bomb", "dud"
    for i, p in enumerate(("fire", "bombup", "speed", "kick", "glove")):
        grid[0][4 + i] = p
    grid[10][6] = "bomb"
    for r in range(11):
        for c in range(13):
            name = grid[r][c]
            fr = tiles[name][(c % 2) if len(tiles[name]) > 1 and name not in ("bomb", "dud") else 0]
            if name == "bomb" and c == 6:
                fr = tiles[name][2]
            s.rows(40 + c * 16, 8 + r * 16, fr)
    for i, name in enumerate(("fire", "bombup", "speed", "kick", "glove")):
        s.rows(0, (3 + i * 4) * 8, tiles[name][1])
        if i < 3:
            s.text(2, 4 + i * 4, ["3", "2", "1"][i].rjust(2), WHITE + BRIGHT, BLACK)
    s.text(0, 21, "RND", WHITE + BRIGHT, BLACK)
    s.text(2, 22, "3", CYAN + BRIGHT, BLACK)
    for seat, (name, px, py) in enumerate([("down0", 40, 8), ("right1", 40 + 11 * 16 + 6, 8 + 10 * 16),
                                           ("left2", 40 + 6 * 16 + 10, 8 + 6 * 16), ("up1", 40 + 12 * 16, 8 + 3 * 16 + 4)]):
        s.sprite(px, py, frames[name], seat)
    return s


GRAD = {
    "title": [WHITE + BRIGHT, YELLOW + BRIGHT, YELLOW, RED],
    "white": [WHITE + BRIGHT, WHITE + BRIGHT, WHITE, WHITE],
    "cyan": [CYAN + BRIGHT, CYAN + BRIGHT, CYAN, CYAN],
}


def mock_title():
    s = Screen(BLUE)
    for y in range(24, 48):
        for x in range(256):
            s.plot(x, y, BLACK)
    lg = logo_rows()
    s.rows(20, 24, lg)
    s.gradient_text(10, 8, "FOR FUJINET", GRAD["white"], BLUE)
    frames = sprite_frames()
    for y in range(96, 112):                    # the bombers parade on the floor
        for x in range(256):
            s.plot(x, y, FLOOR)
    for seat in range(4):
        s.sprite(24 + seat * 56, 96, frames[["right0", "right1", "right0", "right2"][seat]], seat)
    s.gradient_text(11, 16, "PRESS FIRE", GRAD["title"], BLUE)
    s.gradient_text(4, 19, "BOMBS AND BLASTS FOR 2-4", GRAD["cyan"], BLUE)
    s.gradient_text(10, 21, "BREAK: CONFIG", [MAGENTA + BRIGHT] * 4, BLUE)
    s.gradient_text(7, 23, "POWERED BY NIRVANA+", [WHITE] * 4, BLUE)
    return s


def mock_wait():
    s = Screen(BLUE)
    frames = sprite_frames()
    s.gradient_text(10, 1, "ROOM BLAST1", GRAD["title"], BLUE)
    names = ["ANN", "BOB", "CAT", None]
    for seat in range(4):
        r = 4 + seat * 3
        if names[seat]:
            s.text(6, r, names[seat], SEAT_COL[seat] + BRIGHT)
            if seat == 0:
                s.text(14, r, "HOST", SEAT_COL[seat] + BRIGHT)
            s.sprite(24, r * 8 - 4, frames["down0"], seat, paper=BLUE)
        else:
            s.text(6, r, "--------", WHITE)
    s.gradient_text(9, 17, "ROUNDS: 5", GRAD["white"], BLUE)
    s.gradient_text(9, 18, "(LEFT/RIGHT)", GRAD["cyan"], BLUE)
    s.text(6, 21, "PRESS FIRE TO START", RED, WHITE)
    s.gradient_text(5, 23, "BREAK: LEAVE  M: SOUND", GRAD["white"], BLUE)
    return s


def mock_results():
    s = Screen(BLUE)
    frames = sprite_frames()
    tiles = tile_sheet()
    s.gradient_text(11, 0, "ANN WINS!", [WHITE + BRIGHT] * 4, BLUE)
    wins = [3, 1, 2, 0]
    for k, (name, seat) in enumerate((("ANN", 0), ("BOB", 1), ("CAT", 2), ("DAN", 3))):
        r = 3 + k * 4
        s.text(6, r, name, SEAT_COL[seat] + BRIGHT)
        s.text(11, r, str(wins[k]), SEAT_COL[seat] + BRIGHT)
        for t in range(wins[k]):
            s.rows(56 + t * 16, (r + 1) * 8, tiles["trophy"][0])
        s.sprite(24, r * 8 - 4, frames["down0"], seat, paper=BLUE)
    s.sprite(200, 80, frames["win0"], 0, big=True, paper=BLUE)
    s.gradient_text(5, 23, "BACK TO THE ROOM IN 9", GRAD["white"], BLUE)
    return s


def mock_sheet():
    s = Screen(FLOOR)
    frames = sprite_frames()
    for seat in range(4):
        for i, name in enumerate(SPRITES[:14]):
            s.sprite(2 + i * 18, 4 + seat * 20, frames[name], seat)
    for i, name in enumerate(SPRITES[14:]):
        s.sprite(2 + i * 18, 84, frames[name], 1)
    tiles = tile_sheet()
    x, y = 2, 106
    for name in TILES:
        for f in tiles[name]:
            if x + 16 > 254:
                x, y = 2, y + 18
            s.rows(x, y, f)
            x += 17
    return s


def main():
    write_sheet(os.path.join(ROOT, "gfx", "zx"))
    print("wrote gfx/zx/tiles.png cells.png logo.png sprites.png")
    print("squeezed pixels:", dict(stats))
    if len(sys.argv) > 2 and sys.argv[1] == "--preview":
        d = sys.argv[2]
        os.makedirs(d, exist_ok=True)
        for n, f in (("arena", mock_arena), ("title", mock_title), ("wait", mock_wait),
                     ("results", mock_results), ("sheet", mock_sheet)):
            f().save(os.path.join(d, n + ".png"))
        print("previews in", d)


if __name__ == "__main__":
    main()
