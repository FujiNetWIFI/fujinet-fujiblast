#!/usr/bin/env python3
"""mkarena.py -- the Atari 2600 client's generated arena includes.

    mkarena.py OUTDIR

OUTDIR/rows.inc    the unrolled kernel pairs (kernel_asm below)
OUTDIR/art.inc     the compose bank's tables: ART, KCLASS, CBTAB, the per-
                   register tile lists and their contribution tables
OUTDIR/canned.inc  the canned map (143 bytes, row major) for the test boot

A tile is 6 entries (2 lines each) under a 3-line seam that is always there,
so the rows never move when player 1's jobs change. Two bands (the user,
2026-12-02: "walls always dashed", then "bricks with the flames"):
  the FIXED band, entries 1/3/5, C_STATIC (stone): columns, bombs, duds and
      the power-up capsules;
  the ROW band, entries 0/2/4, the row's colour (CB): bricks (red), and the
      flames and burning bricks, which make the whole row flame yellow.
No row ever changes look, so a changed tile changes only its own bits.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkspike as sp  # noqa: E402

LOOK = 3                       # picked 2026-11-15 (gfx/a26/preview/look3-*.png)
NK = 19                        # the server's 18, and PEND
PEND = 18                      # my bomb, drawn at the press (fbdefs.inc T_PEND)
ENT = 6                        # a tile's entries
VENT = 7                       # ...and its virtual entries: the seam under it too
WALLP = (1, 3, 5)              # the fixed band (stone)
DYNP = (0, 2, 4)               # the row band
C_STONE, C_BRICK, C_FLAME = 0x08, 0x44, 0x1E
B = lambda *v: list(v)
ART6 = {                       # kernel entries 0-5, 3 bits each (bit 2 = left)
    sp.PILLAR: B(0, 0b111, 0, 0b101, 0, 0b111),
    sp.BOMB:   B(0, 0b010, 0, 0b111, 0, 0b010),
    sp.DUD:    B(0, 0b010, 0, 0b101, 0, 0b010),
    sp.FIRE:   B(0, 0b111, 0, 0b010, 0, 0b111),   # capsules: bars and a mark
    sp.BUP:    B(0, 0b111, 0, 0b101, 0, 0b111),
    sp.SPD:    B(0, 0b111, 0, 0b110, 0, 0b111),
    sp.KICK:   B(0, 0b111, 0, 0b011, 0, 0b111),
    sp.GLOVE:  B(0, 0b111, 0, 0b100, 0, 0b111),
    sp.BLOCK:  B(0b110, 0, 0b011, 0, 0b110, 0),   # staggered masonry
    sp.FC:     B(0b111, 0, 0b111, 0, 0b111, 0),
    sp.FH:     B(0, 0, 0b111, 0, 0, 0),
    sp.FV:     B(0b010, 0, 0b010, 0, 0b010, 0),
    sp.FL:     B(0, 0, 0b011, 0, 0, 0),
    sp.FR:     B(0, 0, 0b110, 0, 0, 0),
    sp.FU:     B(0b010, 0, 0b010, 0, 0, 0),
    sp.FD:     B(0, 0, 0b010, 0, 0b010, 0),
    sp.BURN:   B(0b101, 0, 0b010, 0, 0b101, 0),
}
ART6[PEND] = ART6[sp.BOMB]


def kclass(k):
    """0 floor, 1 the fixed band, 2 a brick, 3 a flame (the row goes yellow).
    The compose bank: >= 2 is the row band; the row's colour is CBTAB[max]."""
    if k in sp.FLAMES:
        return 3
    if k == sp.BLOCK:
        return 2
    if k in ART6:
        return 1
    return 0


def art_table():
    """ART[kind*6 + p] -> 3 bits."""
    t = bytearray(NK * ENT)
    for k in range(NK):
        for p in range(ENT):
            v = ART6.get(k, [0] * ENT)[p]
            assert not v or p in (WALLP if kclass(k) == 1 else DYNP), (k, p)
            t[k * ENT + p] = v
    return t


def reg_lists():
    """For each register 0-5: the tiles it overlaps and, per tile, the 8
    contribution bytes (indexed by the tile's 3 art bits)."""
    heads, counts, cols, ct = [], [], [], bytearray()
    for r in range(6):
        half, kind = divmod(r, 3)
        base = 20 * half + (0, 4, 12)[kind]
        ln = (4, 8, 8)[kind]
        c0, c1 = base // 3, (base + ln - 1) // 3
        heads.append(len(cols))
        counts.append(min(c1, sp.W - 1) - c0 + 1)
        for c in range(c0, min(c1, sp.W - 1) + 1):
            cols.append(c)
            for v in range(8):
                m = 0
                for k in range(3):
                    px = 3 * c + k
                    if base <= px < base + ln and v & (4 >> k):
                        i = px - base
                        m |= (1 << (4 + i)) if kind == 0 else ((1 << (7 - i)) if kind == 1 else (1 << i))
                ct.append(m)
    return heads, counts, cols, ct


# ------------------------------------------------------------------ kernel
# An ENTRY is two lines. Line A: GRP1 (player 1, from X), the row colour, the
# six PF stores, then player 0's NEXT entry into GRP0 -- VDELP0 holds it until
# the next line A's GRP1 store, so both players change at a line start. Line
# B: the six PF stores and player 1's next entry into X (LAX). Every store's
# completion cycle is checked against its window on both branch paths.
PFWIN = {"PF0L": (0, 22), "PF1L": (0, 28), "PF2L": (0, 38),
         "PF0R": (28, 49), "PF1R": (39, 54), "PF2R": (50, 65),
         "GRP1": (0, 22), "COLUPF": (0, 22)}
WSYNC_LAST = 73            # the last cycle a `sta WSYNC` may start on


def _line(ins):
    """ins: (asm, cycles, bytes, check) or ("BRANCH", ...) blocks. Returns
    (asm lines, end cycle, byte offsets of each branch's (next, target))."""
    out, cyc, off, br = [], 0, 0, []
    for it in ins:
        if it[0] == "BRANCH":
            _, op, lbl, skip, fetch = it            # skip: 2-cycle load of 0; fetch: 5-cycle load
            out.append("        %-24s; %d" % ("%s %s" % (op, lbl), cyc))
            off += 2
            nxt = off
            out.append("        %-24s; %d" % (skip, cyc + 2))
            out.append("        db      $2C             ; bit abs: skips the fetch")
            off += 3
            out.append("%s:" % lbl)
            out.append("        %-24s; %d" % (fetch, cyc + 3))
            br.append((nxt, off))
            off += 2
            nt, t = 2 + 2 + 4, 3 + 5                   # never a page crossing (checked)
            assert nt == t
            cyc += nt
            continue
        asm, c, b, chk = it
        out.append("        %-24s; %d" % (asm, cyc))
        cyc += c
        off += b
        if chk:
            lo, hi = PFWIN[chk]
            assert lo <= cyc <= hi, (asm, chk, cyc)
    return out, cyc, off, br


def _pf(tab, reg, check):
    return [("lda     MT%d,y" % tab, 4, 3, None), ("sta     %s" % reg, 3, 2, check)]


def line_a(p):
    ins = [("stx     GRP1", 3, 2, "GRP1"),
           ("lda     #C_STATIC" if p in WALLP else "lda     CB", 2 if p in WALLP else 3, 2, None),
           ("sta     COLUPF", 3, 2, "COLUPF")]
    ins += _pf(0, "PF0", "PF0L") + _pf(1, "PF1", "PF1L") + _pf(2, "PF2", "PF2L")
    ins += _pf(3, "PF0", "PF0R") + _pf(4, "PF1", "PF1R")
    ins += [("ldx     MT5,y", 4, 3, None), ("lda     #P0H-1", 2, 2, None),
            ("dcp     P0CNT", 5, 2, None), ("stx     PF2", 3, 2, "PF2R"),
            ("BRANCH", "bcs    ", "P%dA1" % p, "lda     #0", "lda     (P0PTR),y"),
            ("sta     GRP0", 3, 2, None)]
    return ins


def line_b(p):
    # player 1 has no counter: its padded shapes read zero outside the bomber,
    # and its block never crosses a page (fbdefs.inc), so the LAX is 5 cycles
    ins = _pf(0, "PF0", "PF0L") + _pf(1, "PF1", "PF1L") + _pf(2, "PF2", "PF2L")
    ins += [("lax     (P1PTR),y", 5, 2, None)]
    ins += _pf(3, "PF0", "PF0R") + _pf(4, "PF1", "PF1R")
    ins += [("lda     MT5,y", 4, 3, None), ("iny", 2, 1, None), ("nop", 2, 1, None),
            ("sta     PF2", 3, 2, "PF2R"), ("jmp     X", 3, 3, None)]
    return ins


def kernel_asm():
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit.",
         "; In: Y = entry, X = player 1's graphics for this entry, GRP0 (VDELP0)",
         "; = player 0's. Comments: the cycle each instruction starts on; the",
         "; generator checked every PF and GRP store against its window."]
    for p in range(ENT):
        a, ca, oa, bra = _line([("sta     WSYNC", 0, 2, None)] + line_a(p))
        b, cb, ob, brb = _line([("sta     WSYNC", 0, 2, None)] + line_b(p))
        assert ca <= WSYNC_LAST, ("line A too long", p, ca)
        assert cb - 3 <= WSYNC_LAST, ("line B too long", p, cb)
        nxt = "P%dA" % (p + 1) if p < ENT - 1 else "SEAM0"
        b[-1] = b[-1].replace("jmp     X", "jmp     %s" % nxt)
        # both lines' branches in one page: pad before line A (reached by a jmp)
        conds = ["(((*+%d)>>8) <> ((*+%d)>>8))" % (n, t) for n, t in bra]
        conds += ["(((*+%d)>>8) <> ((*+%d)>>8))" % (oa + n, oa + t) for n, t in brb]
        L += ["        IF      " + " || ".join(conds), "        ALIGN   256,$EA", "        ENDIF",
              "P%dA:" % p] + a + ["P%dB:" % p] + b
        for lbl in ("P%dA1" % p,):
            L += ["        IF      ((%s-3)>>8) <> (%s>>8)" % (lbl, lbl),
                  "        ERROR   \"%s: the branch crosses a page\"" % lbl, "        ENDIF"]
    return "\n".join(L) + "\n"


def db(name, data, width=16):
    out = ["%s:" % name]
    for i in range(0, len(data), width):
        out.append("        db      " + ",".join("$%02X" % v for v in data[i:i + width]))
    return out


def main():
    out = sys.argv[1]
    sp.palette(LOOK)
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "rows.inc"), "w").write(kernel_asm())

    heads, counts, cols, ct = reg_lists()
    assert len(cols) <= 31
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit.",
         "NLIST   EQU     %d" % len(cols)]
    L += db("KCLASS", bytes(kclass(k) for k in range(NK)) + bytes(14))
    L += db("CBTAB", bytes([C_BRICK, C_BRICK, C_BRICK, C_FLAME]))
    L += db("K6", bytes(k * ENT for k in range(NK)))
    L += db("MROWL", bytes((0x1800 + (r >> 1) * 128 + 83 + 13 * (r & 1)) & 255 for r in range(11)))
    L += db("MROWH", bytes((0x1800 + (r >> 1) * 128 + 83 + 13 * (r & 1)) >> 8 for r in range(11)))
    L += db("RHEAD", bytes(heads))
    L += db("RCOUNT", bytes(counts))
    L += db("LCOL", bytes(cols))
    L.append("        ALIGN   256")
    L += db("ART", art_table())
    L.append("        ALIGN   256")
    L += db("CTAB", ct)
    open(os.path.join(out, "art.inc"), "w").write("\n".join(L) + "\n")

    # arena bank tables: world y -> entry, entry -> row / offset
    # world y -> the bomber's top in virtual entries (fbdefs.inc); -> its row
    yent = bytes((y >> 4) * VENT + (((y & 15) * VENT) >> 4) for y in range(161))
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit."]
    L += db("YENT", yent)
    L += db("E2ROW", bytes(min(e // VENT, 11) for e in range(VENT * 12)))
    open(os.path.join(out, "ptab.inc"), "w").write("\n".join(L) + "\n")

    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit."]
    L += db("MROWL", bytes((0x1800 + (r >> 1) * 128 + 83 + 13 * (r & 1)) & 255 for r in range(11)))
    L += db("MROWH", bytes((0x1800 + (r >> 1) * 128 + 83 + 13 * (r & 1)) >> 8 for r in range(11)))
    open(os.path.join(out, "maprows.inc"), "w").write("\n".join(L) + "\n")

    # a wall draws on entries 2/4/6 only, everything else on 1/3/5 (entry 0
    # is the gap under the seam): a tile's three entries, unrolled per parity
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit.",
         "; one tile's three entries into the register's accumulators, unrolled:",
         "; JLE a wall's %s, JLO the others' %s" % (WALLP, DYNP)]
    for lbl, ents in (("JLE", WALLP), ("JLO", DYNP)):
        L.append("%s:" % lbl)
        for e in ents:
            L += ["        ldy     #%d" % e, "        lda     (CARTP),y", "        tay",
                  "        lda     (CTP),y", "        ora     RACC+%d" % e, "        sta     RACC+%d" % e]
        L.append("        jmp     JNEXT")
    open(os.path.join(out, "jloop.inc"), "w").write("\n".join(L) + "\n")

    # column -> the playfield registers its three bits land in (bit r)
    colregs = bytearray(sp.W)
    for r in range(6):
        for c in cols[heads[r]:heads[r] + counts[r]]:
            colregs[c] |= 1 << r
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit."]
    L += db("COLREGS", colregs)
    open(os.path.join(out, "colregs.inc"), "w").write("\n".join(L) + "\n")

    m = sp.canned()
    flat = bytes(v for row in m for v in row)
    L = ["; GENERATED by tools/a26/mkarena.py -- do not edit."]
    offs = [(r >> 1) * 128 + 83 + 13 * (r & 1) for r in range(11)]
    L += db("MROFFL", bytes(o & 255 for o in offs))
    L += db("MROFFH", bytes(o >> 8 for o in offs))
    L += db("CANMAP", flat, 13)
    open(os.path.join(out, "canned.inc"), "w").write("\n".join(L) + "\n")


if __name__ == "__main__":
    main()
