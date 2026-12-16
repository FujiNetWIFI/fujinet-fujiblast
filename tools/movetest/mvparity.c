/*
 * mvparity.c -- the player's own walking (mv_step) as the C does it and as an
 * asm port does: random arenas (pillars, blocks, burning, bombs, duds,
 * flames, pickups), a bomb on its way (pend_tile), starts on and off the
 * lanes, speed levels and directions (and NONE), mv_x, mv_y, mv_dir, mv_acc,
 * mv_bump and the result printed every jiffy. The outputs must be the same.
 *
 *   cc -I src -I src/platform-specific -o build/mvparity tools/movetest/mvparity.c && build/mvparity > build/mv-c.txt
 *   the Z80's (src/zxspectrum/walk.asm, z88dk's ticks):
 *     defoogi zcc +test -compiler=sdcc -SO3 -DPLAT_MV_ASM -Isrc -Isrc/platform-specific -o build/mvparity_z80.bin \
 *          tools/movetest/mvparity.c src/zxspectrum/walk.asm
 *     defoogi z88dk-ticks -counter 4000000000 build/mvparity_z80.bin > build/mv-z80.txt   (a "Ticks:" line at the end)
 */
#include <stdio.h>
#include <string.h>
#include "game.h"

uint8_t st[STATE_SIZE];
uint16_t frame_count;
const uint8_t seat_off[SEATS] = { 0, PLAYER_SIZE, 2 * PLAYER_SIZE, 3 * PLAYER_SIZE };
const uint8_t seat_bit[SEATS] = { 1, 2, 4, 8 };
#include "move.c"

static uint16_t rnd = 11;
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
    uint8_t j, r, c, t, d, lv, res, x, y;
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
            x += roll(UNIT);            /* (off a lane along one axis) */
        else
            y += roll(UNIT);
        if (roll(8) == 0)
            x = roll(255), y = roll(255);   /* (anywhere: the two must still agree) */
        mv_reset(x, y, roll(4));
        mv_acc = roll(16);
        lv = roll(6);
        d = roll(4);
        for (j = 0; j < 60; ++j) {
            if (roll(6) == 0)
                d = roll(5) == 4 ? NONE : roll(4);
            if (roll(30) == 0)
                lv = roll(8);
            res = mv_step(d, lv);
            printf("%u %u %u %u %u %u %u %u\n", g, j, mv_x, mv_y, mv_dir, mv_acc, mv_bump, res);
        }
    }
    return 0;
}
