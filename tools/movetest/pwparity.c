/*
 * pwparity.c -- play.c's walking of our own player (try_dirs, plat_steps
 * jiffies a pass) as the C does it and as the ZX Spectrum's asm does
 * (src/zxspectrum/walk.asm's plat_walk, PLAT_WALK_ASM): random arenas as
 * mvparity.c's, every stick (diagonals and opposites too), 1-8 jiffies a
 * pass; mv_x, mv_y, mv_dir, mv_acc, mv_bump and the result printed every
 * pass. The outputs must be the same.
 *
 *   cc -I src -I src/platform-specific -o build/pwparity tools/movetest/pwparity.c && build/pwparity > build/pw-c.txt
 *   the Z80's (z88dk's ticks):
 *     defoogi zcc +test -compiler=sdcc -SO3 -DPLAT_MV_ASM -DPLAT_WALK_ASM -Isrc -Isrc/platform-specific \
 *          -o build/pwparity_z80.bin tools/movetest/pwparity.c src/zxspectrum/walk.asm
 *     defoogi z88dk-ticks -counter 4000000000 build/pwparity_z80.bin > build/pw-z80.txt
 */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "input.h"

uint8_t st[STATE_SIZE];
uint16_t frame_count;
const uint8_t seat_off[SEATS] = { 0, PLAYER_SIZE, 2 * PLAYER_SIZE, 3 * PLAYER_SIZE };
const uint8_t seat_bit[SEATS] = { 1, 2, 4, 8 };
uint8_t inp_dir, plat_steps;
#include "move.c"

#ifdef PLAT_WALK_ASM
uint8_t plat_walk(uint8_t lv);
#else
/* play.c's try_dirs (not the Amiga's) and its loop */
static uint8_t try_dirs(uint8_t lv)
{
    uint8_t s = inp_dir, h = NONE, v = NONE, a, b, x, y, acc;
    if (s & IN_UP)
        v = DIR_UP;
    else if (s & IN_DOWN)
        v = DIR_DOWN;
    if (s & IN_LEFT)
        h = DIR_LEFT;
    else if (s & IN_RIGHT)
        h = DIR_RIGHT;
    if (h == NONE || v == NONE)
        return mv_step(h == NONE ? v : h, lv);
    a = (mv_dir == DIR_LEFT || mv_dir == DIR_RIGHT) ? v : h;
    b = a == v ? h : v;
    x = mv_x;
    y = mv_y;
    acc = mv_acc;
    if (mv_step(a, lv))
        return 1;
    mv_x = x;
    mv_y = y;
    mv_acc = acc;
    return mv_step(b, lv);
}

static uint8_t plat_walk(uint8_t lv)
{
    uint8_t t, moved = 0;
    for (t = 0; t < plat_steps; ++t)
        moved |= try_dirs(lv);
    return moved;
}
#endif

static uint16_t rnd = 17;
static uint8_t roll(uint8_t n)
{
    rnd = rnd * 25173u + 13849u;
    return (uint8_t)((rnd >> 8) % n);
}

static const uint8_t kinds[] = { T_FLOOR, T_FLOOR, T_FLOOR, T_FLOOR, T_BLOCK, T_BURN,
                                 T_BOMB, T_DUD, T_FLAME_C, T_FLAME_H, T_FLAME_V };

int main(void)
{
    uint16_t g;
    uint8_t j, r, c, t, lv, res, x, y;
    for (g = 0; g < 400; ++g) {
        memset(st + OFF_MAP, T_FLOOR, TILES);
        for (t = 0; t < TILES; ++t) {
            r = t / ARENA_W;
            c = t % ARENA_W;
            if ((r & 1) && (c & 1))
                MAPT(t) = T_PILLAR;
            else if (roll(3) == 0)
                MAPT(t) = kinds[roll(sizeof(kinds))];
        }
        pend_tile = roll(4) ? NONE : roll(TILES);
        x = roll(ARENA_W) * UNIT;
        y = roll(ARENA_H) * UNIT;
        if (roll(2))
            x += roll(UNIT);
        else
            y += roll(UNIT);
        mv_reset(x, y, roll(4));
        mv_acc = roll(16);
        lv = roll(6);
        inp_dir = roll(16);
        for (j = 0; j < 40; ++j) {
            if (roll(4) == 0)
                inp_dir = roll(16);     /* (any of the 16: diagonals, opposites, none) */
            plat_steps = 1 + roll(8);
            res = plat_walk(lv);
            printf("%u %u %u %u %u %u %u %u\n", g, j, mv_x, mv_y, mv_dir, mv_acc, mv_bump, res);
        }
    }
    return 0;
}
