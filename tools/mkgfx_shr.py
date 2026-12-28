#!/usr/bin/env python3
"""mkgfx_shr.py -- the Apple IIgs's art (gfx/shr, tools/drawart_shr.py's)
as src/apple2gs wants it (no Pillow: defoogi has none).

    python3 tools/mkgfx_shr.py OUTDIR     # OUTDIR/shr1.s, shr0.s, gfxcodes.h

shr1.s goes in bank 1 beside the screen: the bombers, in codes (0 clear) at
an even pixel and at an odd one, a seat's table from two codes to two
colours and to the pixels kept. shr0.s stays in bank 0: the font, the tiles,
the logo, the palettes. A byte is two pixels, the left one high.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlayout import TILES, SPRITES  # noqa: E402
from png import Image  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "gfx", "shr")
CLEAR = 16
LOGO_ROW = 3                    # (the title's: its lines' backdrop is in the art)


def load(name):
    return Image(os.path.join(SRC, name)).idx


def block(img, left, top, wide, high):
    return [img[row][left:left + wide] for row in range(top, top + high)]


def pack(rows, clear=15):
    """two pixels a byte; what is clear is `clear`"""
    out = []
    for row in rows:
        vals = [clear if val == CLEAR else val for val in row]
        out += [vals[col] << 4 | vals[col + 1] for col in range(0, len(vals), 2)]
    return out


def palettes():
    """palettes.txt's sections by name, numbers in a list"""
    out, cur = {}, None
    for line in open(os.path.join(SRC, "palettes.txt")):
        if line.startswith("#"):
            continue
        if line.startswith(" "):
            cur += [int(word, 16) for word in line.split()]
        elif line.strip():
            cur = out[line.strip()] = []
    return out


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    one, two = [], []           # shr1.s, shr0.s

    def data(dest, label, vals, word=False):
        if label:
            dest.append(label + ":")
        for idx in range(0, len(vals), 16):
            dest.append("        %s   %s" % (".word" if word else ".byte",
                                             ", ".join(("$%04X" if word else "$%02X") % val for val in vals[idx:idx + 16])))

    # ---- the bombers: what the four seats show at a pixel is its code
    sheet, large = load("sprites.png"), load("bigwin.png")
    count = len(SPRITES)
    small = [[block(sheet, num * 16, seat * 16, 16, 16) for num in range(count)] for seat in range(4)]
    cheer = [[block(large, num * 32, seat * 32, 32, 32) for num in range(2)] for seat in range(4)]
    codes = {(CLEAR,) * 4: 0}

    def coded(pics):
        rows = []
        for lines in zip(*pics):
            row = []
            for four in zip(*lines):
                if (CLEAR in four) != (four == (CLEAR,) * 4):
                    raise SystemExit("mkgfx_shr: the seats' shapes differ")
                row.append(codes.setdefault(four, len(codes)))
            rows.append(row)
        return rows
    frames = [coded([small[seat][num] for seat in range(4)]) for num in range(count)]
    bigs = [coded([cheer[seat][num] for seat in range(4)]) for num in range(2)]
    if len(codes) > 16:
        raise SystemExit("mkgfx_shr: %d codes a bomber, 16 at most" % len(codes))
    colours = [[0] * 4] + [list(four) for four in list(codes)[1:]]
    colours += [[0] * 4] * (16 - len(colours))
    data(one, "shr_sprites", [val for rows in frames for val in pack(rows)])
    data(one, "shr_sprites_odd", [val for rows in frames for val in pack([[0] + row + [0] for row in rows])])
    data(one, "shr_big", [val for rows in bigs for val in pack(rows)])
    if len([val for rows in frames for val in pack(rows)]) + 0 != count * 128:
        raise SystemExit("mkgfx_shr: a bomber isn't 16x16")
    tables = ['        .segment "B1DATA"']
    data(tables, "shr_colours", [colours[pair >> 4][seat] << 4 | colours[pair & 15][seat]
                                 for seat in range(4) for pair in range(256)])
    data(tables, "shr_masks", [(0 if pair >> 4 else 0xF0) | (0 if pair & 15 else 0x0F)
                               for seat in range(4) for pair in range(256)])
    data(two, "shr_font", list(open(os.path.join(ROOT, "gfx", "namco.bin"), "rb").read()))

    # ---- the tiles: each picture once
    pics, names = {}, []

    def picture(vals):
        key = tuple(vals)
        if key not in pics:
            pics[key] = "pic_%d" % len(pics)
        return pics[key]
    sheet = load("tiles.png")
    for num, name in enumerate(TILES):
        mine = [block(sheet, col * 16, num * 16, 16, 16) for col in range(4)]
        mine = [rows for rows in mine if any(val != CLEAR for row in rows for val in row)]
        if name == "trophy":
            trophy = pack(mine[0])
            continue
        # (a flame's two are one and the same but for the fire's colours,
        # which the palette moves; a powerup shows lit; bombs and duds move)
        order = {1: (0, 0, 0, 0), 2: (1, 1, 1, 1), 4: (0, 1, 2, 3)}[len(mine)]
        if name.startswith("flame") or name == "burn":
            order = (0, 0, 0, 0)
        names.append([picture(pack(mine[idx])) for idx in order])
    sheet = load("tiles8.png")
    lower = []
    for kind in range(2):
        mine = [pack(block(sheet, col * 16, kind * 16, 16, 16)) for col in range(4)]
        lower.append([picture(vals) for vals in mine])
    two.append("shr_tilep:")
    two += ["        .addr   " + ", ".join(each) for each in names]
    two.append("shr_tile8p:")
    two += ["        .addr   " + ", ".join(each) for each in lower]
    for vals, label in pics.items():
        data(two, label, list(vals))
    data(two, "_shr_trophy", trophy)
    icons = load("icons8.png")
    num_icons = len(icons[0]) // 16
    pal = palettes()
    back = pal["bg arena"]
    for idx in range(num_icons):        # (what is clear in one shows the panel)
        rows = block(icons, idx * 16, 0, 16, 16)
        rows = [[(back[24 + 0 + line] >> (0 if col & 1 else 4) & 15) if val == CLEAR else val
                 for col, val in enumerate(row)] for line, row in enumerate(rows)]
        data(two, "_shr_icons" if idx == 0 else None, pack(rows))
    data(two, "_shr_wall", pack(block(load("cells.png"), 0, 0, 8, 16)))
    logo = load("logo.png")
    back = pal["bg title"]
    rows = [[(back[LOGO_ROW * 8 + line] >> (0 if col & 1 else 4) & 15) if val == CLEAR else val
             for col, val in enumerate(row)] for line, row in enumerate(logo)]
    data(two, "_shr_logo", pack(rows))

    # ---- the palettes: the arena's, the title's, the menus'
    data(two, "shr_pals", pal["pal arena"] + pal["pal title"] + pal["pal menu"], word=True)
    data(two, "shr_lines", [line & 15 for line in range(200)] + pal["lines title"] + pal["lines menu"])
    data(two, "shr_backs", pal["bg arena"] + pal["bg title"] + pal["bg menu"])
    data(two, "shr_fire", pal["fire"])
    data(two, "shr_styles", [val * 0x1111 for idx in range(7) for val in pal["style %d" % idx]], word=True)
    data(two, "shr_inv", [val * 0x101 for val in pal["inv"]], word=True)

    head = "; GENERATED by tools/mkgfx_shr.py from gfx/shr: do not edit.\n"
    with open(os.path.join(out, "shr1.s"), "w") as dest:
        dest.write(head + "        .export shr_sprites, shr_sprites_odd, shr_big, shr_colours, shr_masks\n"
                   '        .segment "B1MEN"\n' + "\n".join(one + tables) + "\n")
    with open(os.path.join(out, "shr0.s"), "w") as dest:
        dest.write(head + "        .export shr_tilep, shr_tile8p, shr_pals, shr_lines, shr_backs, shr_fire, shr_styles, shr_inv, shr_font\n"
                   "        .export _shr_logo, _shr_trophy, _shr_icons, _shr_wall\n"
                   '        .segment "B0ART"\n' + "\n".join(two) + "\n")
    with open(os.path.join(out, "gfxcodes.h"), "w") as dest:
        dest.write("/* GENERATED by tools/mkgfx_shr.py: do not edit. */\n#ifndef GFXCODES_H\n#define GFXCODES_H\n"
                   "#include <stdint.h>\n")
        for num, name in enumerate(SPRITES):
            dest.write("#define FR_%-8s %d\n" % (name.upper(), num))
        dest.write("#define N_FRAMES %d\n#define N_TILES %d\n#define LOGO_W %d\n#define LOGO_H %d\n" % (
            count, len(names), len(logo[0]), len(logo)))
        dest.write("enum { ST_SILVER, ST_GOLD, ST_SEAT, ST_INV = 6 };    /* the text's styles */\n"
                   "extern const uint8_t shr_logo[], shr_trophy[], shr_icons[], shr_wall[];\n#endif\n")
    print("%s: %d codes a bomber, %d tile pictures" % (out, len(codes), len(pics)))


if __name__ == "__main__":
    main()
