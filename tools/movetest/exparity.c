/*
 * exparity.c -- the other players walked on (ex_news, ex_at) as the C does
 * it and as an asm port does: random arenas, seats, speeds and news, each
 * seat's ex_tx, ex_ty printed every jiffy. The outputs must be the same.
 *
 *   cc -I src -I src/platform-specific -o build/exparity tools/movetest/exparity.c && build/exparity > build/ex-c.txt
 *   the 6502's (src/mos6502/exwalk.s, sim65):
 *     cl65 -t sim6502 -O -DPLAT_EX_ASM -I src -I src/platform-specific -o build/exparity.sim \
 *          tools/movetest/exparity.c src/mos6502/exwalk.s && sim65 build/exparity.sim > build/ex-6502.txt
 *   the Z80's (src/tms9918/exwalk.asm, z88dk's ticks):
 *     defoogi zcc +test -compiler=sdcc -SO3 -DPLAT_EX_ASM -Isrc -Isrc/platform-specific -o build/exparity_z80.bin \
 *          tools/movetest/exparity.c src/tms9918/exwalk.asm
 *     defoogi z88dk-ticks -counter 4000000000 build/exparity_z80.bin > build/ex-z80.txt   (a "Ticks:" line at the end)
 *   the 6809's (src/coco/exwalk.asm): -DEX_SUM_ONLY keeps only the sum, in
 *   par_sum (par_done A5h when it's there), for a MAME rig to read
 */
#ifndef EX_SUM_ONLY
#include <stdio.h>
#endif
#include <string.h>
#include "game.h"

uint8_t st[STATE_SIZE];
uint16_t frame_count;
const uint8_t seat_off[SEATS] = { 0, PLAYER_SIZE, 2 * PLAYER_SIZE, 3 * PLAYER_SIZE };
const uint8_t seat_bit[SEATS] = { 1, 2, 4, 8 };
#include "move.c"

#ifdef EX_SUM_ONLY
unsigned long par_sum;
uint8_t par_done;
#define OUT(g, j, s, x, y)
#else
#define OUT(g, j, s, x, y) printf("%u %u %u %u %u\n", g, j, s, x, y)
#endif

static uint16_t rnd = 7;
static uint8_t roll(uint8_t n)
{
    rnd = rnd * 25173u + 13849u;
    return (uint8_t)((rnd >> 8) % n);
}

static const uint8_t tiles[8] = { T_FLOOR, T_FLOOR, T_FLOOR, T_BLOCK, T_BOMB, T_DUD, T_FIRE, T_FLAME_C };

int main(void)
{
    uint8_t game, j, s, t, c, r, *pl;
    unsigned long sum = 0;
    for (game = 0; game < 40; ++game) {
        memset(st, 0, sizeof(st));
        for (r = 0; r < ARENA_H; ++r)
            for (c = 0; c < ARENA_W; ++c) {
                t = r * ARENA_W + c;
                MAPT(t) = (c & 1) && (r & 1) ? T_PILLAR : tiles[roll(8)];
            }
        pend_tile = roll(4) ? NONE : roll(TILES);
        ex_reset();
        for (j = 0; j < 200; ++j) {
            ++frame_count;
            if (!roll(4)) {             /* news: seats moved on their lanes, or turned or stopped */
                for (s = 0; s < SEATS; ++s) {
                    pl = &PL(s, 0);
                    if (roll(3)) {
                        c = roll(4);
                        pl[P_DIR] = (roll(5) ? c : pl[P_DIR] & 3) | (roll(4) ? P_DIR_MOVING : 0);
                        if (roll(2)) {
                            pl[P_X] = roll(13) * UNIT + (roll(3) ? 0 : roll(UNIT));
                            pl[P_Y] = roll(11) * UNIT;
                        } else {
                            pl[P_X] = roll(13) * UNIT;
                            pl[P_Y] = roll(11) * UNIT + (roll(3) ? 0 : roll(UNIT));
                        }
                        pl[P_SPEED] = roll(MAX_SPEED + 1);
                    } else if (pl[P_DIR] & P_DIR_MOVING) {   /* on the way it was going */
                        c = 1 + roll(6);
                        switch (pl[P_DIR] & 3) {
                        case DIR_RIGHT: pl[P_X] += c; break;
                        case DIR_LEFT: pl[P_X] -= c; break;
                        case DIR_DOWN: pl[P_Y] += c; break;
                        default: pl[P_Y] -= c;
                        }
                    }
                }
                ex_news();
            }
            for (s = 0; s < SEATS; ++s) {
                ex_at(s);
                OUT(game, j, s, ex_tx, ex_ty);
                sum += ex_tx * 3u + ex_ty;
            }
        }
    }
#ifdef EX_SUM_ONLY
    par_sum = sum;
    par_done = 0xA5;
    for (;;)
        ;
#else
    printf("sum %lu\n", sum);
    return 0;
#endif
}
