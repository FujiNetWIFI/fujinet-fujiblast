#!/usr/bin/env python3
"""drawart_shr.py -- FujiBlast's art for the Apple IIgs (Super Hi-Res:
320x200, 16 colours a line out of 4096, 16 palettes, each line picks one),
fitted from the VGA build's (tools/drawart_vga.py, tools/vgapal.py) and
written out as gfx/shr/*.png and gfx/shr/palettes.txt (tools/mkgfx_shr.py
converts them for src/apple2gs).

How the 16 palettes are spent:
  the arena     line y has palette y & 15, so each of a tile's 16 lines has
                colours of its own (the HUD, the wall and the panels too)
  the title,    bands down the screen, narrow where the sky changes fast;
  the menus     the title's logo has three of them to itself
In every palette entries 0-9 are the same: the bombers walk over all of it.
10 and 11 are the fire's in the arena (they cycle) and gold in the menus.
12-15 are fitted: a tile line's to what the tiles have on that line, a
band's to its backdrop.

A tile that is drawn half a tile down (a sliding bomb) or a cell that is
not on a tile's line (the side panels' icons) is fitted at its own lines:
the "8" sheets.

    python3 tools/drawart_shr.py              # rewrites gfx/shr
    python3 tools/drawart_shr.py --preview D  # also mock screens into D
"""
import os
import random
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drawart_cga as C  # noqa: E402
import drawart_vga as G  # noqa: E402
import vgapal as V  # noqa: E402
from artlayout import TILES, SPRITES  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PAL = V.palette()

# entries 0-9, everywhere
FIXED = [0x112, 0xFFF, 0xBCD, 0x679, 0x811, 0xD43, 0x15B, 0x7BF, 0xB50, 0xFB3]
INK, WHITE, SILVER, STEEL, RED0, RED1, BLUE0, BLUE1, ORNG0, ORNG1 = range(10)
E_FIRE = 10                     # two, in the arena
E_FREE = 12                     # four
GOLDS = [0xFE9, 0xD81]          # 10 and 11 in the menus
# the fire's two, by phase (they breathe against each other)
FIRE_CYC = [(0xFE6, 0xF91), (0xFD4, 0xFA2), (0xFC3, 0xFB3), (0xFD4, 0xFA2)]

# a seat's codes (vgapal C_*) -> entries: clear, outline, 7 of body, visor x3,
# eye, boots x2, buckle
_TAIL = [INK, BLUE0, BLUE1, WHITE, INK, STEEL, ORNG1]
SEAT_CODE = [
    [0, INK, STEEL, STEEL, STEEL, SILVER, SILVER, SILVER, WHITE] + _TAIL,
    [0, INK, RED0, RED0, RED0, RED1, RED1, RED1, WHITE] + _TAIL,
    [0, INK, BLUE0, BLUE0, BLUE0, BLUE0, BLUE1, BLUE1, WHITE] + _TAIL,
    [0, INK, ORNG0, ORNG0, ORNG0, ORNG1, ORNG1, ORNG1, WHITE] + _TAIL,
]
# the powerups' panels (four tones each, dark to light) and what is on them,
# in entries every line has: their own colours, whatever else is there
_PWR = ([RED0, RED0, RED0, RED1], [INK, STEEL, STEEL, SILVER], [BLUE0, BLUE0, BLUE0, BLUE1],
        [RED0, ORNG0, ORNG0, ORNG1], [INK, BLUE1, BLUE1, WHITE],
        [BLUE1, WHITE, WHITE], [STEEL, SILVER, WHITE], [RED0, RED1, ORNG1], [ORNG0, ORNG1, WHITE])
BY_HAND = {V.PWR + i: e for i, e in enumerate(e for p in _PWR for e in p)}
# the side panels: ink, a blue seam (a colour of their own would cost the grass one)
BY_HAND.update({V.PANEL: INK, V.PANEL + 1: INK, V.PANEL + 2: INK, V.PANEL + 3: BLUE0})
# text, a colour a glyph line: silver, gold, the seats, dark on a bright bar
STYLES = [
    [WHITE, WHITE, WHITE, SILVER, SILVER, SILVER, STEEL, STEEL],
    [10, 10, ORNG1, ORNG1, ORNG1, 11, 11, 11],
    [WHITE, WHITE, WHITE, SILVER, SILVER, SILVER, STEEL, STEEL],
    [RED1, RED1, RED1, RED1, RED1, RED1, RED0, RED0],
    [BLUE1, BLUE1, BLUE1, BLUE1, BLUE1, BLUE0, BLUE0, BLUE0],
    [ORNG1, ORNG1, ORNG1, ORNG1, ORNG1, ORNG0, ORNG0, ORNG0],
    [RED0] * 8,
]
INV_BAR = [10, 10, 10, ORNG1, ORNG1, ORNG1, ORNG1, 11]


# ---- colour -----------------------------------------------------------------

def rgb12(c):
    return ((c >> 8) * 17, (c >> 4 & 15) * 17, (c & 15) * 17)


def lab(rgb):
    """OKLab, where a distance is about how different two colours look."""
    c = np.asarray(rgb, float) / 255
    c = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    m = c @ np.array([[0.4122214708, 0.2119034982, 0.0883024619],
                      [0.5363325363, 0.6806995451, 0.2817188376],
                      [0.0514459929, 0.1073969566, 0.6299787005]])
    m = np.cbrt(m)
    return m @ np.array([[0.2104542553, 1.9779984951, 0.0259040371],
                         [0.7936177850, -2.4285922050, 0.7827717662],
                         [-0.0040720468, 0.4505937099, -0.8086757660]])


ALL = np.array([lab(rgb12(c)) for c in range(4096)])


def nearest(target, entries):
    """target: labs (n, 3); entries: 12-bit colours -> index, squared distance"""
    d = ((target[:, None, :] - ALL[np.array(entries)][None, :, :]) ** 2).sum(2)
    k = d.argmin(1)
    return k, d[np.arange(len(k)), k]


def fit(hist, have, n):
    """n more 12-bit colours beside `have` for {rgb: weight}: k-means from
    greedy starts, `have` standing still."""
    cols = list(hist)
    t = lab(np.array(cols))
    w = np.array([hist[c] for c in cols], float)
    cand = sorted({int(((ALL - x) ** 2).sum(1).argmin()) for x in t})
    best = None
    rnd = random.Random(1)
    for go in range(12):
        ent = list(have)
        for _ in range(n):
            _, d0 = nearest(t, ent) if ent else (None, np.full(len(t), 9.0))
            dc = ((t[:, None, :] - ALL[np.array(cand)][None, :, :]) ** 2).sum(2)
            err = (np.minimum(dc, d0[:, None]) * w[:, None]).sum(0)
            order = err.argsort()
            ent.append(cand[order[0 if go == 0 else min(len(order) - 1, int(rnd.random() * 5))]])
        for _ in range(20):
            k, _ = nearest(t, ent)
            new = list(ent)
            for i in range(len(have), len(ent)):
                m = k == i
                if m.any():
                    c = (t[m] * w[m, None]).sum(0) / w[m].sum()
                    new[i] = int(((ALL - c) ** 2).sum(1).argmin())
            if new == ent:
                break
            ent = new
        e = (nearest(t, ent)[1] * w).sum()
        if best is None or e < best[0] - 1e-9:
            best = (e, ent[len(have):])
    return best[1]


# ---- the arena -----------------------------------------------------------------

def fire_entry(v):
    """A VGA fire entry -> one of ours (level 0 the core .. 3 the rim)."""
    lv, g = (v - V.FIRE) >> 2, (v - V.FIRE) & 3
    return [[WHITE] * 4, [10, 10, 10, 11], [11, 11, 11, 10], [RED1, RED1, RED1, ORNG0]][lv][g]


def is_fire(v):
    return V.FIRE <= v < V.FIRE + 16


WEIGHT = {"floor": 60, "pillar": 30, "block": 60, "burn": 3, "bomb": 3, "dud": 1}


class Arena:
    def __init__(self):
        self.tiles = G.tile_frames()
        self.wall, self.cell = G.wall(), G.panel_cell()
        self.icons = [G.panel(n, True) for n in G.PANELS]
        self.pals = []
        for y in range(16):
            h = {}

            def add(row, w):
                for v in row:
                    if v and not is_fire(v) and v not in BY_HAND:
                        h[PAL[v]] = h.get(PAL[v], 0) + w
            for name, frames in self.tiles.items():
                if name != "trophy":
                    for f in frames:
                        add(f[y], WEIGHT.get(name, 2.5) / len(frames))
            for f in self.tiles["bomb"] + self.tiles["dud"]:
                add(f[(y + 8) & 15], 0.2)
            for f in self.icons:
                add(f[(y + 8) & 15], 2)
            add(self.wall[y & 7], 12)
            add(self.cell[y & 7], 12)
            if y < 8:
                add([V.HUDBAR + V.HUD_LINES[y]] * 16, 10)
            have = FIXED + list(FIRE_CYC[1])
            # (the fire's two move: nothing else may lean on them)
            self.pals.append(have + self.fit_still(h, have))

    @staticmethod
    def fit_still(h, have):
        return fit(h, have[:8], 4)       # (orange is no brick's)

    def line(self, row, y):
        """A row of VGA entries at a screen line of palette y -> ours."""
        ents = [i for i in range(16) if i not in (ORNG0, ORNG1, 10, 11)]
        p = [self.pals[y & 15][i] for i in ents]
        k, _ = nearest(lab(np.array([PAL[v] for v in row])), p)
        return [fire_entry(v) if is_fire(v) else BY_HAND[v] if v in BY_HAND else ents[k[x]] for x, v in enumerate(row)]

    def art(self, rows, y0):
        return [self.line(r, y0 + y) for y, r in enumerate(rows)]


def shifted(frame):
    """A bomb's or a dud's tile for half a tile down: what isn't grass on
    the grass as it lies there."""
    g = G.GRASS
    return [[g[(y + 8) & 15][x] if frame[y][x] == g[y][x] else frame[y][x] for x in range(16)] for y in range(16)]


# ---- the menus -------------------------------------------------------------------

LOGO_Y = 24


def logo_rgb():
    """The logo in true colour: the VGA one's shapes, the gradient a step a
    line. None where the sky shows."""
    ramp = [PAL[V.LOGO + i] for i in range(7)]
    grad = [0, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 6]
    out = []
    for y, row in enumerate(G.logo()):
        r = min(max(y - 1, 0), 20)
        at = 6 * r / 20
        o = []
        for v in row:
            if not v:
                o.append(None)
            elif v - V.LOGO > 6:
                o.append(PAL[v])
            else:
                f = min(6, max(0, at + (v - V.LOGO) - grad[r]))
                i = min(5, int(f))
                o.append(V.lerp(ramp[i], ramp[i + 1], f - i))
        out.append(o)
    return out


class Menu:
    """Bands of lines, 16 at most, a palette each; each line's backdrop is a
    byte: two of its band's entries, side by side. A band ends when its next
    line would want a fifth colour."""

    def __init__(self, at, breaks=(), logo=None):
        for loose in (0.02, 0.05, 0.1, 0.2, 0.4, 0.8):  # (how much two unlike neighbours cost)
            pair = [self.pair(at(y), loose) for y in range(200)]
            bands = self.split(pair, breaks, logo)
            if len(bands) <= 16:
                break
        else:
            raise ValueError("no fit in 16 palettes")
        self.scb, self.bg, self.pals, self.logo = [0] * 200, [0] * 200, [], [None] * 24 if logo else None
        for p, (y0, y1) in enumerate(bands):
            cols = sorted({c for y in range(y0, y1) for c in pair[y]})
            on_logo = logo and LOGO_Y <= y0 < LOGO_Y + 24
            if on_logo:
                h = {}
                for y in range(y0, y1):
                    for c in logo[y - LOGO_Y]:
                        if c:
                            h[c] = h.get(c, 0) + 1
                pal = cols + fit(h, cols, 16 - len(cols))
            else:
                pal = FIXED + GOLDS + cols + [0] * (4 - len(cols))
            for y in range(y0, y1):
                self.scb[y] = p
                a, b = (pal.index(c, 0 if on_logo else 12) for c in pair[y])
                self.bg[y] = a * 16 + b if y & 1 else b * 16 + a
                if on_logo:
                    row = logo[y - LOGO_Y]
                    k, _ = nearest(lab(np.array([c or (0, 0, 0) for c in row])), pal)
                    self.logo[y - LOGO_Y] = [int(k[x]) if c else None for x, c in enumerate(row)]
            self.pals.append(pal)
        self.pals += [FIXED + GOLDS + [0] * 4] * (16 - len(self.pals))

    @staticmethod
    def pair(rgb, loose):
        """The two 12-bit colours whose average is nearest rgb."""
        want = lab(np.array(rgb))
        lo = [min(15, int(v // 17)) for v in rgb]
        near = [r << 8 | g << 4 | b for r in {lo[0], min(15, lo[0] + 1)} for g in {lo[1], min(15, lo[1] + 1)}
                for b in {lo[2], min(15, lo[2] + 1)}]
        best = min(((((ALL[a] + ALL[b]) / 2 - want) ** 2).sum() + loose * ((ALL[a] - ALL[b]) ** 2).sum(), a, b)
                   for a in near for b in near if a <= b)
        return best[1:]

    @staticmethod
    def split(pair, breaks, logo):
        bands, y0, have = [], 0, set()
        stops = set(breaks) | ({LOGO_Y, LOGO_Y + 8, LOGO_Y + 16, LOGO_Y + 24} if logo else set())
        for y in range(200):
            if y and (y in stops or len(have | set(pair[y])) > 4):
                bands.append((y0, y))
                y0, have = y, set()
            have |= set(pair[y])
        return bands + [(y0, 200)]


# deep blue, lightest a little above the middle (lighter than the VGA's: 16
# levels of blue make a few steps of its)
MENU_PATH = V._path([(0, (6, 6, 44)), (92, (34, 62, 150)), (150, (18, 26, 92)), (199, (4, 4, 34))])


def menus():
    return Menu(V._TITLE, (112,), logo_rgb()), Menu(MENU_PATH)


# ---- writing ----------------------------------------------------------------------

def sheet(path, tiles, w, h, cols, pal, clear=None):
    """Tiles (lists of rows of entries, None clear) side by side; the
    colours shown are one palette's (the lines' own are in palettes.txt)."""
    n = (len(tiles) + cols - 1) // cols
    img = Image.new("P", (w * cols, h * n), 0)
    flat = [v for c in pal for v in rgb12(c)] + [255, 0, 255]
    img.putpalette(flat + [0] * (768 - len(flat)))
    for i, t in enumerate(tiles):
        for y, r in enumerate(t):
            for x, v in enumerate(r):
                img.putpixel((i % cols * w + x, i // cols * h + y), 16 if v is None else v)
    if clear is not None:
        img.info["transparency"] = 16
    img.save(path)


def seat_art(codes, seat):
    """A frame in its seat's entries. The lightest is white only inside its
    patch, so a red bomber's head is red with a glint."""
    n, top = len(codes), V.C_BODY + 6

    def lit(x, y):
        return all(0 <= x + a < n and 0 <= y + b < n and codes[y + b][x + a] >= top - (n > 16)
                   for a, b in ((0, 0), (-1, 0), (1, 0), (0, -1), (0, 1)))
    return [[None if not c else SEAT_CODE[seat][top - 1] if c == top and not lit(x, y) else SEAT_CODE[seat][c]
             for x, c in enumerate(r)] for y, r in enumerate(codes)]


def write(out, ar, title, menu):
    os.makedirs(out, exist_ok=True)
    p8 = ar.pals[4]
    blank = [[None] * 16 for _ in range(16)]
    tiles = []
    for name in TILES:
        fr = [trophy()] if name == "trophy" else [ar.art(f, 0) for f in ar.tiles[name]]
        tiles += fr + [blank] * (4 - len(fr))
    sheet(f"{out}/tiles.png", tiles, 16, 16, 4, p8, 1)
    sheet(f"{out}/tiles8.png", [ar.art(shifted(f), 8) for f in ar.tiles["bomb"] + ar.tiles["dud"]], 16, 16, 4, p8)
    sheet(f"{out}/cells.png", [ar.art([r * 1 for r in ar.wall] * 2, 0), ar.art(ar.cell * 2, 0)], 8, 16, 2, p8)
    sheet(f"{out}/icons8.png", icons8(ar), 16, 16, 5, p8, 1)
    sheet(f"{out}/logo.png", [title.logo], G.LOGO_W, 24, 1, title.pals[title.scb[LOGO_Y + 8]], 1)
    codes, big = G.sprite_codes(), G.big_codes()
    sheet(f"{out}/sprites.png", [seat_art(codes[n], s) for s in range(4) for n in SPRITES], 16, 16, len(SPRITES), p8, 1)
    sheet(f"{out}/bigwin.png", [seat_art(b, s) for s in range(4) for b in big], 32, 32, 2, p8, 1)
    with open(f"{out}/palettes.txt", "w") as f:
        f.write("# palettes.txt -- written by tools/drawart_shr.py; do not edit.\n"
                "# NAME then 16 palettes of 16 colours (0RGB); lines: 200 palette numbers; bg: 200 backdrop bytes\n")

        def pals(name, ps):
            f.write(f"pal {name}\n" + "".join("  " + " ".join(f"{c:03X}" for c in p) + "\n" for p in ps))

        def nums(name, v):
            f.write(f"{name}\n" + "".join("  " + " ".join(f"{b:02X}" for b in v[i:i + 20]) + "\n"
                                          for i in range(0, len(v), 20)))
        pals("arena", ar.pals)
        pals("title", title.pals)
        pals("menu", menu.pals)
        nums("lines title", title.scb)
        nums("lines menu", menu.scb)
        nums("bg title", title.bg)
        nums("bg menu", menu.bg)
        nums("bg arena", arena_bg(ar))
        nums("fire", [b for a in FIRE_CYC for c in a for b in (c & 255, c >> 8)])
        nums("inv", [v * 17 for v in INV_BAR])
        for i, s in enumerate(STYLES):
            nums(f"style {i}", s)


def icons8(ar):
    out = []
    for ic in ar.icons:
        a = ar.art([[v or V.PANEL for v in r] for r in ic], 8)
        out.append([[None if not ic[y][x] else a[y][x] for x in range(16)] for y in range(16)])
    return out


def arena_bg(ar):
    out = []
    for y in range(200):
        v = V.ARENA_LINE[y]
        out.append(ar.line([v], y)[0] * 17)
    return out


def trophy():
    """In entries every palette has, by hand: gold from orange and white."""
    m = {0: ORNG0, 1: ORNG0, 2: ORNG0, 3: ORNG1, 4: ORNG1, 5: ORNG1, 6: WHITE, 7: RED0}
    return [[m[v - V.TROPHY] if v else None for v in r] for r in G.trophy()]


# ---- previews: the screen as the IIgs shows it --------------------------------------

class Screen:
    def __init__(self, pals, scb, bg):
        self.pals, self.scb, self.bg = pals, scb, bg
        self.px = [[bg[y] >> 4 if x % 2 == 0 else bg[y] & 15 for x in range(320)] for y in range(200)]

    def put(self, x0, y0, rows):
        for y, r in enumerate(rows):
            for x, v in enumerate(r):
                if v is not None and 0 <= x0 + x < 320 and 0 <= y0 + y < 200:
                    self.px[y0 + y][x0 + x] = v

    def text(self, col, row, s, style, big=False):
        font = C.namco()
        w = 16 if big else 8
        for i, ch in enumerate(s):
            g = C.glyph(font, ch)
            for y in range(8):
                for x in range(w):
                    if g[y][x // 2 if big else x] == "#":
                        self.px[row * 8 + y][(col + i) * w + x] = STYLES[style][y]
                    elif style == 6:
                        self.px[row * 8 + y][(col + i) * w + x] = INV_BAR[y]

    def centre(self, row, s, style, big=False):
        self.text(((20 if big else 40) - len(s)) // 2, row, s, style, big)

    def save(self, path):
        img = Image.new("RGB", (320, 200))
        img.putdata([rgb12(self.pals[self.scb[y]][v]) for y, r in enumerate(self.px) for v in r])
        n = len(set(img.getcolors(4096)))
        img.resize((960, 600), Image.NEAREST).resize((960, 720), Image.NEAREST).save(path)
        print(f"{path}: {n} colours")


def previews(d, ar, title, menu):
    os.makedirs(d, exist_ok=True)
    codes, big = G.sprite_codes(), G.big_codes()
    # the VGA mock's arena, fitted: its map comes with it
    vga = G.mock_arena
    s = Screen(ar.pals, [y & 15 for y in range(200)], arena_bg(ar))
    keep = (G.Screen.sprite, G.Screen.text)
    G.Screen.sprite = G.Screen.text = lambda *a, **k: None
    m = vga()
    G.Screen.sprite, G.Screen.text = keep
    for y in range(8, 200):
        s.px[y] = ar.line(m.px[y], y)
    s.put(56 + 88, 16 + 128, ar.art(ar.tiles["bomb"][1], 0))
    s.put(56 + 32 * 3, 16 + 8 + 16 * 5, ar.art(shifted(ar.tiles["bomb"][0]), 8))
    for i, ic in enumerate(icons8(ar)):
        s.put(8, 24 + 32 * i, ic)
        if i < 3:
            s.text(3, 4 + i * 4, "X" + str([3, 2, 1][i]), 0)
    s.text(35, 3, "RND", 0)
    s.text(37, 4, "3", 0)
    for (name, seat, wins), col in zip(G.HUD, (0, 4, 12, 16)):
        s.text(col, 0, name + wins, 2 + seat, big=True)
    s.text(8, 0, "2:41", 2, big=True)
    for seat, (name, px, py) in enumerate([("down0", 56, 16), ("right1", 238, 176), ("left2", 161, 112), ("up1", 248, 68)]):
        s.put(px, py, seat_art(codes[name], seat))
    s.save(f"{d}/arena.png")

    s = Screen(title.pals, title.scb, title.bg)
    s.put((320 - G.LOGO_W) // 2, LOGO_Y, title.logo)
    s.centre(8, "FOR FUJINET", 1, big=True)
    for seat in range(4):
        s.put(40 + seat * 80, 96, seat_art(codes[["right0", "right1", "right0", "right2"][seat]], seat))
    s.centre(18, "PRESS FIRE", 0)
    s.centre(21, "BOMBS, BLOCKS AND BLASTS FOR 2-4", 0)
    s.centre(23, "ESC: LOBBY", 0)
    s.save(f"{d}/title.png")

    s = Screen(menu.pals, menu.scb, menu.bg)
    s.centre(1, "ROOM BLAST1", 1, big=True)
    for seat, n in enumerate(["ANN", "BOB", "CAT", "--------"]):
        s.text(4, 4 + seat * 4, n, 2 + seat, big=True)
        if seat < 3:
            s.put(16, 32 + seat * 32, seat_art(codes["down0"], seat))
    s.text(14, 4, "HOST", 2, big=True)
    s.text(12, 20, "ROUNDS: 5  (LEFT/RIGHT)", 0)
    s.centre(22, "PRESS FIRE TO START", 6)
    s.centre(24, "ESC: LEAVE    M: SOUND", 0)
    s.save(f"{d}/wait.png")

    s = Screen(menu.pals, menu.scb, menu.bg)
    s.centre(1, "ANN WINS!", 2, big=True)
    for k, (n, w) in enumerate((("ANN", 3), ("BOB", 1), ("CAT", 2), ("DAN", 0))):
        r = 4 + k * 5
        s.text(4, r, n, 2 + k, big=True)
        s.text(13, r, str(w), 2 + k, big=True)
        for t in range(w):
            s.put((8 + t * 2) * 8, (r + 1) * 8, trophy())
        s.put(16, r * 8, seat_art(codes["down0"], k))
    s.put(272, 96, seat_art(big[0], 0))
    s.text(8, 24, "BACK TO THE ROOM IN 9", 0)
    s.save(f"{d}/trophies.png")


def main():
    ar = Arena()
    title, menu = menus()
    write(os.path.join(ROOT, "gfx", "shr"), ar, title, menu)
    if len(sys.argv) > 2 and sys.argv[1] == "--preview":
        previews(sys.argv[2], ar, title, menu)


if __name__ == "__main__":
    main()
