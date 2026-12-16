#!/usr/bin/env python3
"""mkgfx_zx.py OUTDIR -- gfx/zx/*.png (tools/drawart_zx.py) as the ZX
Spectrum's data (src/zxspectrum/gfx.c):

  gfxcodes.h   the frames' names (FR_*), as every platform's
  gfxdata.h    the layout below
  gfxdata.c    resident:
    zx_tiles      NIRVANA+ tiles, 48 bytes each: 16 lines of 2 bytes, then the
                  first column's eight 8x2 attributes, then the second's. The
                  arena's tile frames, then room for the sprites' narrow
                  images (TS_SLOT0, two for each of 6) and the big
                  bomber's four (TS_BIG0):
                  one table, as the engine reads it (_NIRVANAP_TILE_IMAGES)
    tile_bt       a tile kind's tile for each of the 4 animation phases
    tile_anim_attr  1 for a kind whose phases differ in their attributes only
    cell_wall, cell_panel   8 bitmap bytes, 4 attributes
    font_gfx      the Namco font, ASCII 32-127
  gfxlogo.c    FAR page B (gfx_logo maps it): the logo, 3 rows
               of LOGO_W cells, each 8 bitmap bytes and 4 attributes
  gfxshift.c   FAR page C (data only; sprite.asm and gfx.c's big bomber map it):
    spr_bits      a sprite frame's 16x16 bitmap, 2 bytes a line
    spr_inks      its 8x2 blocks' inks: bit b of byte c is block (band b,
                  column c): 1 the seat's colour, 0 black
    spr_shifted   every frame shifted right 2, 4 and 6 pixels into 24 (wide),
                  3 bytes a line, and its blocks' inks, a byte a column (bit
                  b: band b the seat's colour)

The PNGs are in the Spectrum's colours (drawart_zx.RGB); a tile's 8x2 block
holds at most two colours of one brightness (drawart_zx's squeeze): ink is
the lit pixels' colour, paper the other (the commoner, when a block is one
colour), as the engine's attribute byte: ink + 8 paper + 64 BRIGHT.
"""
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import drawart_zx as Z  # noqa: E402
from artlayout import TILES, SPRITES  # noqa: E402

ROOT = os.path.join(HERE, "..")
GFX = os.path.join(ROOT, "gfx", "zx")
RGB2C = {rgb: i for i, rgb in enumerate(Z.RGB) if i != 8}
SLOTS, BIG = 12, 4


def colour_rows(img, x0, y0, w, h):
    return [[RGB2C[img.getpixel((x0 + x, y0 + y))[:3]] for x in range(w)] for y in range(h)]


def norm(c):
    return 0 if c == 8 else c


def encode_block(rows, x0, y0, lines=2):
    """bitmap bytes (one a line) and the attribute of the 8 x lines block: the
    commoner colour is the paper, the other the ink (lit)"""
    cols = [norm(rows[y][x]) for y in range(y0, y0 + lines) for x in range(x0, x0 + 8)]
    cs = sorted(set(cols), key=lambda c: (-cols.count(c), c))
    assert len(cs) <= 2, (x0, y0, cs)
    bright = any(c >= 8 for c in cs)
    assert not (bright and any(0 < c < 8 for c in cs)), (x0, y0, cs)
    paper = cs[0]
    ink = cs[1] if len(cs) > 1 else paper
    bits = []
    for y in range(y0, y0 + lines):
        b = 0
        for x in range(x0, x0 + 8):
            b = b << 1 | (norm(rows[y][x]) == ink and ink != paper)
        bits.append(b)
    return bits, (ink & 7) | (paper & 7) << 3 | (64 if bright else 0)


def btile(rows):
    """16x16 colour rows -> the engine's 48 bytes"""
    bm = [0] * 32
    at = [0] * 16
    for band in range(8):
        for c in range(2):
            bits, a = encode_block(rows, c * 8, band * 2)
            bm[band * 4 + c] = bits[0]
            bm[band * 4 + 2 + c] = bits[1]
            at[c * 8 + band] = a
    return bm + at


def cell(rows, lines):
    """an 8x8 cell: 8 bitmap bytes, 4 attributes (8x2 blocks; or one for 8x8)"""
    bm, at = [], []
    for band in range(8 // lines):
        bits, a = encode_block(rows, 0, band * lines, lines)
        bm += bits
        at.append(a)
    return bm, at


def c_bytes(name, data, per=16, kind="const uint8_t"):
    out = ["%s %s[%d] = {" % (kind, name, len(data))]
    for i in range(0, len(data), per):
        out.append("    " + ", ".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")
    return out


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    # ---- tiles: every distinct frame once; 4 phases a kind
    img = Image.open(os.path.join(GFX, "tiles.png")).convert("RGB")
    frames, index, tile_bt = [], {}, []
    for i, name in enumerate(TILES):
        mine = []
        for f in range(4):
            rows = colour_rows(img, f * 16, i * 16, 16, 16)
            blank = all(img.getpixel((f * 16 + x, i * 16 + y)) == Z.RGB[Z.FLOOR] for y in range(16) for x in range(16))
            if f and blank and name != "floor":
                break                   # fewer frames: they repeat
            data = tuple(btile(rows))
            if data not in index:
                index[data] = len(frames)
                frames.append(data)
            mine.append(index[data])
        tile_bt.append([mine[ph % len(mine)] for ph in range(4)])
    n_art = len(frames)
    # ---- the wall and the panel cells (the wall's on multicolour rows and on row 23)
    img = Image.open(os.path.join(GFX, "cells.png")).convert("RGB")
    wall, wall_at = cell(colour_rows(img, 0, 0, 8, 8), 2)
    wall8, wall8_at = cell(colour_rows(img, 0, 0, 8, 8), 8)
    panel, panel_at = cell(colour_rows(img, 8, 0, 8, 8), 2)
    # ---- sprites: bits and inks from the CGA roles (drawart_zx.zx_sprite's rule)
    fr = Z.sprite_frames()
    bits, inks = [], []
    for name in SPRITES:
        rows, ink_of = Z.zx_sprite(fr[name], 0)
        for y in range(16):
            for c in range(2):
                b = 0
                for x in range(8):
                    b = b << 1 | (rows[y][c * 8 + x] is not None)
                bits.append(b)
        for c in range(2):
            m = 0
            for band in range(8):
                if ink_of[(band, c)] != Z.BLACK:
                    m |= 1 << band
            inks.append(m)
    # ---- every frame shifted 2, 4, 6 into 24 pixels: bits and the blocks' inks
    shifted = []
    for name in SPRITES:
        rows, _ = Z.zx_sprite(fr[name], 0)
        seat_c = Z.SEAT_COL[0]
        for sh in (2, 4, 6):
            wide = [[None] * sh + r + [None] * (8 - sh) for r in rows]
            data = []
            for y in range(16):
                for c in range(3):
                    b = 0
                    for x in range(8):
                        b = b << 1 | (wide[y][c * 8 + x] is not None)
                    data.append(b)
            for c in range(3):
                m = 0
                for band in range(8):
                    ps = [wide[y][x] for y in (band * 2, band * 2 + 1) for x in range(c * 8, c * 8 + 8)
                          if wide[y][x] is not None]
                    if ps and ps.count(seat_c) >= ps.count(Z.BLACK):
                        m |= 1 << band
                data.append(m)
            shifted.append(data)
    # ---- the font
    font = open(os.path.join(ROOT, "gfx", "namco.bin"), "rb").read()
    assert len(font) == 768
    # ---- the logo: 3 rows of cells, 8x2 attributes
    img = Image.open(os.path.join(GFX, "logo.png")).convert("RGB")
    lw = img.size[0] // 8
    logo = []
    for r in range(3):
        for c in range(lw):
            bm, at = cell(colour_rows(img, c * 8, r * 8, 8, 8), 2)
            logo += bm + at

    h = ["/* GENERATED by tools/mkgfx_zx.py from gfx/zx/*.png: do not edit. */",
         "#ifndef GFXDATA_H", "#define GFXDATA_H", "#include <stdint.h>", "",
         "#define N_TILEART   %d       /* the arena's tile frames */" % n_art,
         "#define TS_SLOT0    %d       /* the sprites' narrow images */" % n_art,
         "#define TS_BIG0     %d       /* the big bomber's four */" % (n_art + SLOTS),
         "#define ZX_NTILES   %d" % (n_art + SLOTS + BIG),
         "#define N_TILEKINDS %d" % len(TILES),
         "#define T_TROPHY    %d" % TILES.index("trophy"),
         "#define N_FRAMES    %d" % len(SPRITES),
         "#define LOGO_W      %d" % lw, "",
         "extern uint8_t zx_tiles[ZX_NTILES * 48];",
         "extern const uint8_t tile_bt[N_TILEKINDS][4];",
         "extern const uint8_t cell_wall[12], cell_wall8[9], cell_panel[12];",
         "extern const uint8_t tile_anim_attr[N_TILEKINDS];  /* 1: its phases differ in their attributes only */",
         "extern const uint8_t spr_bits[N_FRAMES][32];       /* FAR page C */",
         "extern const uint8_t spr_inks[N_FRAMES][2];        /* FAR page C */",
         "extern const uint8_t font_gfx[768];",
         "extern const uint8_t logo_cells[3][LOGO_W][12];     /* FAR page B */",
         "extern const uint8_t spr_shifted[N_FRAMES * 3][51];  /* FAR page C: 48 bits, 3 inks */",
         "", "#endif"]
    open(os.path.join(out, "gfxdata.h"), "w").write("\n".join(h) + "\n")
    codes = ["/* GENERATED by tools/mkgfx_zx.py: do not edit. */", "#ifndef GFXCODES_H", "#define GFXCODES_H", ""]
    codes += ["#define FR_%s %d" % (n.upper(), i) for i, n in enumerate(SPRITES)]
    codes += ["", "#endif"]
    open(os.path.join(out, "gfxcodes.h"), "w").write("\n".join(codes) + "\n")
    c = ["/* GENERATED by tools/mkgfx_zx.py from gfx/zx/*.png: do not edit. */", "#include \"gfxdata.h\"", ""]
    allt = [b for f in frames for b in f] + [0] * ((SLOTS + BIG) * 48)
    c += c_bytes("zx_tiles", allt, kind="uint8_t")
    c += ["const uint8_t tile_bt[N_TILEKINDS][4] = {"]
    c += ["    { %s },    /* %s */" % (", ".join(map(str, t)), n) for t, n in zip(tile_bt, TILES)]
    c += ["};"]
    # (a kind that animates with the same bitmap in every phase: the frame
    # interrupt redraws only its attributes, dq.asm)
    attr_only = [int(len(set(t)) > 1 and len(set(bytes(frames[f][:32]) for f in t)) == 1) for t in tile_bt]
    c += c_bytes("tile_anim_attr", attr_only)
    c += c_bytes("cell_wall", wall + wall_at)
    c += c_bytes("cell_wall8", wall8 + wall8_at)
    c += c_bytes("cell_panel", panel + panel_at)
    c += c_bytes("font_gfx", list(font))
    open(os.path.join(out, "gfxdata.c"), "w").write("\n".join(c) + "\n")
    lg = ["/* GENERATED by tools/mkgfx_zx.py: the logo, in FAR page B (--constseg FARB). */",
          "#include \"gfxdata.h\"", ""]
    lg += ["const uint8_t logo_cells[3][LOGO_W][12] = {"]
    for r in range(3):
        lg.append("  {")
        for col in range(lw):
            k = (r * lw + col) * 12
            lg.append("    { %s }," % ", ".join(map(str, logo[k:k + 12])))
        lg.append("  },")
    lg += ["};"]
    open(os.path.join(out, "gfxlogo.c"), "w").write("\n".join(lg) + "\n")
    sh = ["/* GENERATED by tools/mkgfx_zx.py: the sprite frames, and shifted, in FAR page C (--constseg FARC). */",
          "#include \"gfxdata.h\"", ""]
    sh += ["const uint8_t spr_bits[N_FRAMES][32] = {"]
    sh += ["    { %s },    /* %s */" % (", ".join(map(str, bits[i * 32:i * 32 + 32])), SPRITES[i])
           for i in range(len(SPRITES))]
    sh += ["};", "const uint8_t spr_inks[N_FRAMES][2] = {"]
    sh += ["    { %d, %d }," % (inks[i * 2], inks[i * 2 + 1]) for i in range(len(SPRITES))]
    sh += ["};", "const uint8_t spr_shifted[N_FRAMES * 3][51] = {"]
    for i, d in enumerate(shifted):
        sh.append("    { %s },    /* %s >> %d */" % (", ".join(map(str, d)), SPRITES[i // 3], (i % 3 + 1) * 2))
    sh += ["};"]
    open(os.path.join(out, "gfxshift.c"), "w").write("\n".join(sh) + "\n")
    print("mkgfx_zx.py: %d tile frames (+%d slots), %d sprite frames, logo %d cells wide"
          % (n_art, SLOTS + BIG, len(SPRITES), lw))


if __name__ == "__main__":
    main()
