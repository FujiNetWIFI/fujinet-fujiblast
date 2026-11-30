#!/usr/bin/env python3
"""mkcolart.py GFXDATA.C OUT.INC -- the PMD 85 asm client's colour-mode art.

From the mono art (gen/pmd85/gfxdata.c, tools/mkgfx_pmd85.py's), the tiles as
the asm client draws them in every mode (src/pmd85: TILEART, 32 bytes a
frame, only those drawn and each once; TANIM, tile_anim's layout, a tile's
frame by phase; WALLC the border's 8 lines). The modes colour them (colour.inc
TCOL: mono half bright or full, ColorACE, RGBM):

  bricks      solid: a top face line, then the mono block's three
              4-line courses and joints
  burning     the bricks cracked and chipped (one frame)
  bomb        a round body under the mono frame's fuse (lines 0-3), big or
              small as the mono frame's (the tick)
  dud         the bomb's big body under the mono frame's smoke; mono's
              (T_MDUD, after the tiles in TANIM) outlined, its shine lit
  blast       one block of noise for every part (ONE_BLAST; BLAST the
              shaped ones)
  powers      an 8x8 icon (ICONS; bomb up 8x10); the first frame bare, the second in a
              12x14 box: the arena blinks the box (arena.inc TSRC, ANIM),
              the panel shows it boxed
  border      6-dot bricks in 4-line courses

The rest (floor, pillar, trophy) as in mono.

SPREXT is each bomber frame's first and last lit dot (0-11), so a colour mode
colours only the byte columns a frame reaches at its shift.
"""
import math, random, re, sys

src, out = sys.argv[1], sys.argv[2]
s = open(src).read()


def arr(name):
    m = re.search(name + r'\[[^\]]*\](?:\[\d+\])?\s*=\s*\{(.*?)\};', s, re.S)
    return [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\b\d+\b', m.group(1))]


tiles = arr('tile_gfx')
anim = arr('tile_anim')
nframes = len(tiles) // 32
T_BLOCK, T_BURN, T_BOMB, T_DUD, T_FLAME_C, T_FLAME_D, T_FIRE, T_GLOVE = 2, 3, 4, 5, 6, 12, 13, 17


def frames(t):
    """the frames tile t uses, in order, each once"""
    seen = []
    for f in anim[t * 4:t * 4 + 4]:
        if f not in seen:
            seen.append(f)
    return seen


def art(fn):
    return [[sum(1 << k for k in range(6) if fn(j * 6 + k, y)) for j in range(2)] for y in range(16)]


def dots(f):
    return {(j * 6 + k, y) for y in range(16) for j in range(2) for k in range(6)
            if tiles[f * 32 + y * 2 + j] >> k & 1}


# the block: a top face (line 0, its joint a dot left of the course's below,
# as if it turned onto the top), then three courses of 4 lines, each with
# its joint (mono's), a gap line under each
FACE = 4
COURSES = ((1, 5), (6, 2), (11, 8))


def course(y):
    """the course line y is in, or None (a gap)"""
    for top, joint in COURSES:
        if top <= y < top + 4:
            return joint
    return None


def brick(x, y):
    j = FACE if y == 0 else course(y)
    return j is not None and x != j


# burning: the bricks cracked (a long crack down the block, short ones
# around it) and chipped (CHIPS: what widens them). One frame: arena.inc draws
# a burning block's first only.
CRACKS = {(3, 0), (4, 1), (4, 2), (3, 3), (4, 5), (5, 6), (6, 7), (6, 8),
          (7, 10), (6, 11), (7, 12), (8, 13), (10, 6), (9, 7), (10, 8),
          (1, 11), (2, 12),
          (9, 0), (8, 1), (9, 2), (1, 1), (0, 2), (8, 5), (1, 6), (0, 7),
          (4, 10), (3, 11), (10, 11), (11, 12), (10, 13)}
CHIPS = {(2, 0), (5, 1), (3, 2), (5, 6), (7, 7), (7, 8), (8, 12), (9, 13),
         (11, 5), (10, 7), (1, 12), (0, 11), (11, 0), (0, 3)}


def cracked():
    gone = {(x, y + 1) for (x, y) in CRACKS | CHIPS}   # (under the face)
    return art(lambda x, y: brick(x, y) and (x, y) not in gone)


rnd = random.Random(1983)


def noise(inside, dens):
    return art(lambda x, y: inside(x, y) and rnd.random() < dens)


def bomb(f, big=None, outline=False):
    """the fuse (a dud's smoke) as the mono frame's lines 0-3; the body big or
    small as the frame's (a bomb ticks), or as big says; outline: only the
    body's edge and its shine lit (mono's dud)"""
    d = dots(f)
    fuse = {(x, y) for (x, y) in d if y < 4}
    if big is None:
        big = any(y == 4 for (x, y) in d)
    if big:
        cy, rx, ry, shine = 10, 5.6, 6.0, {(3, 6), (2, 7), (2, 8)}
    else:
        cy, rx, ry, shine = 9.5, 4.7, 4.6, {(3, 7), (2, 8)}

    def body(x, y):
        if y < 4 or not 0 <= x < 12 or y > 15:
            return False
        dy = (y + 0.5 - cy) / ry
        return abs(dy) < 1 and abs(x + 0.5 - 5.5) <= rx * math.sqrt(1 - dy * dy)

    def lit(x, y):
        if y < 4:
            return (x, y) in fuse
        if outline:
            return (x, y) in shine or body(x, y) and not all(body(x + dx, y + dy) for dx, dy in
                                          ((1, 0), (-1, 0), (0, 1), (0, -1)))
        return body(x, y) and (x, y) not in shine
    return art(lit)


# the powers' icons, 8x8, in order fire, bomb up, speed, kick, glove
ICONS = [
    ("...#....",
     "..##....",
     "..###.#.",
     ".####.##",
     ".#######",
     "##.##.##",
     "##....##",
     ".##..##."),
    ("......#.",                         # (10 lines: round, as the dots
     ".....#.#",                         #  are wider than the lines)
     "....#...",
     "..####..",
     ".######.",
     ".######.",
     ".######.",
     ".######.",
     ".######.",
     "..####.."),
    ("#...#...",
     "##..##..",
     ".##..##.",
     "..##..##",
     "..##..##",
     ".##..##.",
     "##..##..",
     "#...#..."),
    (".###....",
     ".###....",
     ".###....",
     ".###....",
     ".####...",
     ".#######",
     ".#######",
     ".######."),
    ("..#.#.#.",
     ".##.#.#.",
     ".##.#.#.",
     ".######.",
     ".#######",
     ".######.",
     "..####..",
     "..####.."),
]


def power(i, framed):
    """icon i at dots 2-9, centred on lines 4-11 (8 lines; up to 10: 3-12);
    framed: in a 12x14 box (lines 1-14), its corners rounded (the corner
    dots off)"""
    ic = ICONS[i]
    top = 8 - len(ic) // 2
    def lit(x, y):
        if framed and 1 <= y <= 14 and (y in (1, 14)) != (x in (0, 11)):
            return True
        return top <= y < top + len(ic) and 2 <= x < 10 and ic[y - top][x - 2] == '#'
    return art(lit)


ONE_BLAST = True                        # the blast one block of noise; False: BLAST's shapes
BLAST = {
    6: lambda x, y: True,
    7: lambda x, y: 1 <= y <= 14,
    8: lambda x, y: 1 <= x <= 10,
    9: lambda x, y: 1 <= y <= 14 and x >= (1 if 3 <= y <= 12 else 3),
    10: lambda x, y: 1 <= y <= 14 and x <= (10 if 3 <= y <= 12 else 8),
    11: lambda x, y: 1 <= x <= 10 and y >= (1 if 3 <= x <= 8 else 3),
    12: lambda x, y: 1 <= x <= 10 and y <= (14 if 3 <= x <= 8 else 12),
}

col = [[[tiles[f * 32 + y * 2 + j] for j in range(2)] for y in range(16)] for f in range(nframes)]
for f in frames(T_BLOCK):
    col[f] = art(brick)
for f in frames(T_BURN):
    col[f] = cracked()
for f in frames(T_BOMB):
    col[f] = bomb(f)
for f in frames(T_DUD):
    col[f] = bomb(f, big=True)
blast = noise(lambda x, y: True, 0.5)
for t in range(T_FLAME_C, T_FLAME_D + 1):
    for f in frames(t):
        col[f] = blast if ONE_BLAST else noise(BLAST[t], 0.55 if t == T_FLAME_C else 0.5)
for t in range(T_FIRE, T_GLOVE + 1):
    bare, boxed = frames(t)             # phases 0-1, 2-3 (the panel's: 2)
    col[bare] = power(t - T_FIRE, False)
    col[boxed] = power(t - T_FIRE, True)
mdud = {f: bomb(f, big=True, outline=True) for f in frames(T_DUD)}

# TANIM: tile_anim's, a tile's frame by phase, and mono's dud (T_MDUD) after
# the tiles; only the frames drawn (a burning block and the blast: their
# first), each once (the same art: one frame)
drawn = []                              # (the frames' art, in order)


def frame(a):
    if a not in drawn:
        drawn.append(a)
    return drawn.index(a)


def key(a):
    return tuple(b for row in a for b in row)


tanim = []
for t in range(len(anim) // 4):
    fs = anim[t * 4:t * 4 + 4]
    if t == T_BURN or T_FLAME_C <= t <= T_FLAME_D:
        fs = [fs[0]] * 4
    tanim += [frame(key(col[f])) for f in fs]
tanim += [frame(key(mdud[f])) for f in anim[T_DUD * 4:T_DUD * 4 + 4]]

# the logo: FUJIBLAST in 3x5 letters of 6x6 blocks, a block apart (menu.inc
# LOGO: LOGOM, a column's rows as bits, bit 0 the top, a 0 each side; LOGOW
# the bytes drawn, the shadow's column too)
LOGOFONT = {
    'F': ("###", "#..", "##.", "#..", "#.."),
    'U': ("#.#", "#.#", "#.#", "#.#", "###"),
    'J': ("..#", "..#", "..#", "#.#", "###"),
    'I': ("###", ".#.", ".#.", ".#.", "###"),
    'B': ("##.", "#.#", "##.", "#.#", "##."),
    'L': ("#..", "#..", "#..", "#..", "###"),
    'A': ("###", "#.#", "###", "#.#", "#.#"),
    'S': ("###", "#..", "###", "..#", "###"),
    'T': ("###", ".#.", ".#.", ".#.", ".#."),
}
logom = []
for i, ch in enumerate("FUJIBLAST"):
    if i:
        logom.append(0)
    g = LOGOFONT[ch]
    logom += [sum(1 << r for r in range(5) if g[r][c] == '#') for c in range(len(g[0]))]

wall = [sum(1 << k for k in range(6) if y % 4 != 3 and (k + 3 * ((y // 4) % 2)) % 6 != 4)
        for y in range(8)]

spr = arr('spr_gfx')
pv = lambda p: ((p >> 2) & 0x30) | (p & 15)       # a place in the shift tables: its value
ext = []
for f in range(len(spr) // 32):
    xs = set()
    for y in range(16):
        w = pv(spr[f * 32 + y * 2]) | pv(spr[f * 32 + y * 2 + 1]) << 6
        xs |= {k for k in range(12) if w >> k & 1}
    ext += [min(xs), max(xs)]

with open(out, 'w') as o:
    o.write('; GENERATED by tools/pmd85/mkcolart.py from gfxdata.c -- do not edit.\n')
    o.write('; TILEART: the tiles\' frames (32 bytes); TANIM: a tile\'s by phase (T_MDUD:\n')
    o.write('; mono\'s dud); WALLC: the border.\n')
    o.write('T_MDUD  EQU     %d\n' % (len(anim) // 4))
    o.write('TANIM:  DB      ' + ','.join('%d' % f for f in tanim) + '\n')
    o.write('TILEART:\n')
    for a in drawn:
        o.write('        DB      ' + ','.join('%03XH' % b for b in a) + '\n')
    o.write('WALLC:  DB      ' + ','.join('%03XH' % b for b in wall) + '\n')
    o.write('LOGOW   EQU     %d\n' % (len(logom) + 1))
    o.write('LOGOM:  DB      0,' + ','.join('%d' % b for b in logom) + ',0\n')
    o.write('SPREXT: DB      ' + ','.join('%d' % b for b in ext) + '\n')
