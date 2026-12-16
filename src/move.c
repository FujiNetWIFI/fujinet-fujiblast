/*
 * move.c -- the player's own walking, exactly as the server's
 * internal/game/move.go (Walker): the server checks it, the bots walk
 * with it.
 *
 * The player is a tile-sized box at mv_x, mv_y (16 units a tile); one of
 * the two is always on a lane (a multiple of 16). Pushing into a cross
 * lane from up to LANE units off it slides onto it. A bomb stops you,
 * even one you are part way into; one under your centre you may walk
 * off.
 *
 * The other players are walked on here too, between the states that say
 * where they are (ex_news, ex_at).
 */
#include <string.h>
#include "game.h"
#include "plat.h"

#ifndef EX_JIFFIES
#define EX_JIFFIES 30           /* jiffies another player is walked on with no
                                 * news of it, at most */
#endif

uint8_t mv_x, mv_y, mv_dir, mv_acc, mv_bump = NONE, pend_tile = NONE;

void mv_reset(uint8_t x, uint8_t y, uint8_t dir)
{
    mv_x = x;
    mv_y = y;
    mv_dir = dir;
    mv_acc = 0;
}

uint8_t centre_tile(uint8_t x, uint8_t y)
{
    uint8_t c = (uint8_t)(x + UNIT / 2) >> 4, r = (uint8_t)(y + UNIT / 2) >> 4;
    if (c >= ARENA_W)
        c = ARENA_W - 1;
    if (r >= ARENA_H)
        r = ARENA_H - 1;
    return r * ARENA_W + c;
}

/* c, r may be -1: as unsigned it is out of the arena too */
static uint8_t walkable(uint8_t c, uint8_t r)
{
    uint8_t t;
    if (c >= ARENA_W || r >= ARENA_H)
        return 0;
    t = r * ARENA_W + c;
    if (t == pend_tile)
        return 0;
    switch (MAPT(t)) {
    case T_PILLAR:
    case T_BLOCK:
    case T_BURN:
    case T_BOMB:
    case T_DUD:
        return 0;
    }
    return 1;
}

#ifndef PLAT_MV_ASM                     /* (in asm: src/zxspectrum/walk.asm, which
                                         * tools/movetest/mvparity.c checks) */
static void bumped(uint8_t c, uint8_t r)
{
    uint8_t t;
    if (c >= ARENA_W || r >= ARENA_H)
        return;
    t = r * ARENA_W + c;
    if (MAPT(t) == T_BOMB || MAPT(t) == T_DUD)
        mv_bump = t;
}

static uint8_t unit_step(uint8_t d)
{
    uint8_t c, r, off;
    if (d == DIR_LEFT || d == DIR_RIGHT) {
        uint8_t dx = d == DIR_RIGHT ? 1 : 0xFF;
        off = mv_y & 15;
        /* the column ahead of our leading edge (from a lane, the next) */
        c = (uint8_t)(mv_x + (dx == 1 ? UNIT : 0xFF)) >> 4;
        r = mv_y >> 4;
        if (off) {
            if (off <= LANE && walkable(c, r)) {
                --mv_y;
                return 1;
            }
            if (off >= UNIT - LANE && walkable(c, r + 1)) {
                ++mv_y;
                return 1;
            }
            return 0;
        }
        /* the tile ahead: from its edge, or part way into it unless it is
         * under our centre (a bomb that came while we stood on it) */
        off = mv_x & 15;
        if (!off || !((off ^ dx) & 8)) {
            if (!walkable(c, r)) {
                bumped(c, r);
                return 0;
            }
        }
        mv_x += dx;
        return 1;
    } else {
        uint8_t dy = d == DIR_DOWN ? 1 : 0xFF;
        off = mv_x & 15;
        c = mv_x >> 4;
        r = (uint8_t)(mv_y + (dy == 1 ? UNIT : 0xFF)) >> 4;
        if (off) {
            if (off <= LANE && walkable(c, r)) {
                --mv_x;
                return 1;
            }
            if (off >= UNIT - LANE && walkable(c + 1, r)) {
                ++mv_x;
                return 1;
            }
            return 0;
        }
        off = mv_y & 15;
        if (!off || !((off ^ dy) & 8)) {
            if (!walkable(c, r)) {
                bumped(c, r);
                return 0;
            }
        }
        mv_y += dy;
        return 1;
    }
}

/* One jiffy toward d (NONE: still) at speed level lv: 1 if it moved. */
uint8_t mv_step(uint8_t d, uint8_t lv)
{
    uint8_t n, moved = 0;
    mv_bump = NONE;
    if (d == NONE) {
        mv_acc = 0;
        return 0;
    }
    mv_dir = d;
    mv_acc += SPEED_BASE + lv * SPEED_STEP;
    n = mv_acc >> 4;
    mv_acc &= 15;
    for (; n; --n) {
        if (!unit_step(d)) {
            mv_acc = 0;
            break;
        }
        moved = 1;
    }
    return moved;
}
#endif

/* (in asm: src/mos6502/exwalk.s, src/tms9918/exwalk.asm, src/coco/exwalk.asm) */
#ifndef PLAT_EX_ASM
/* Another player, walked on between states: play.c draws it heading for
 * ex_tx, ex_ty (ex_at). News (a state that moves it, turns it or stops it)
 * puts it where the server says; if it was going the same way the news
 * before (walking a path, not a bot's dither), it walks on from there along
 * its lane at its speed, to the next tile's edge and across that tile if it
 * is open, for EX_JIFFIES at most. Cheap: the news is looked at only when a state comes, and the
 * room ahead worked out then; drawing it is a few sums. (The C serves the
 * PC, the Amiga, the SMS and the H89; the 6502, Adam and MSX, and CoCo
 * builds have it in asm, which tools/movetest/exparity.c checks.) */
uint8_t ex_tx, ex_ty;
static uint8_t ex_room[SEATS], ex_j[SEATS], seen_x[SEATS], seen_y[SEATS], seen_d[SEATS];
static uint8_t es, eo, ea, eb, ec, ed;

void ex_reset(void)
{
    memset(seen_d, NONE, sizeof(seen_d));   /* (no P_DIR is NONE: news) */
}

/* 1 + the units ea, eb may walk on the way ec goes: to the next tile's edge,
 * and if that tile is open, across it; 0 off its lane. */
static uint8_t ex_room_of(void)
{
    uint8_t k = ec & 3, a = k & 1 ? ea : eb, o = k & 1 ? eb : ea;
    if (o & 15)
        return 0;
    if (k == DIR_RIGHT || k == DIR_DOWN) {
        ed = (UNIT - (a & 15)) & 15;
        a = ((uint8_t)(a + ed) >> 4) + 1;
    } else {
        ed = a & 15;
        a = ((uint8_t)(a - ed) >> 4) - 1;
    }
    o >>= 4;
    ++ed;
    if (k & 1 ? walkable(a, o) : walkable(o, a))
        ed += UNIT;
    return ed;
}

void ex_news(void)
{
    for (es = 0; es < SEATS; ++es) {
        eo = OFF_PLAYERS + seat_off[es];
        ea = st[eo];                    /* P_X, P_Y, P_DIR */
        ++eo;
        eb = st[eo];
        ++eo;
        ec = st[eo];
        if (ea == seen_x[es] && eb == seen_y[es] && ec == seen_d[es])
            continue;
        ed = 0;                         /* on only on a path: the way it went last news */
        if (ec == seen_d[es] && (ec & P_DIR_MOVING))
            ed = ex_room_of();
        ex_room[es] = ed;
        ed = (uint8_t)frame_count;
        ex_j[es] = ed;
        seen_x[es] = ea;
        seen_y[es] = eb;
        seen_d[es] = ec;
    }
}

void ex_at(uint8_t s) EX_FASTCALL
{
    es = s;
    eo = OFF_PLAYERS + seat_off[s];
    ex_tx = st[eo];                     /* P_X, P_Y, P_DIR */
    ++eo;
    ex_ty = st[eo];
    ec = ex_room[es];
    if (!ec)
        return;
    ++eo;
    ea = st[eo];
    ed = (uint8_t)frame_count;
    ed -= ex_j[es];                     /* jiffies since its news */
    if (ed > EX_JIFFIES)
        ed = EX_JIFFIES;
    eo += P_SPEED - P_DIR;              /* units: (SPEED_BASE + lv * SPEED_STEP) / 16 a jiffy */
    eb = st[eo];
    if (eb & 4)
        ed += ed;
    else {
        eo = ed;
        if (eb & 2)
            ed += eo >> 1;
        if (eb & 1)
            ed += eo >> 2;
    }
    if (ed >= ec)
        ed = ec - 1;
    ea &= 3;
    if (ea == DIR_RIGHT)
        ex_tx += ed;
    else if (ea == DIR_LEFT)
        ex_tx -= ed;
    else if (ea == DIR_DOWN)
        ex_ty += ed;
    else
        ex_ty -= ed;
}
#endif
