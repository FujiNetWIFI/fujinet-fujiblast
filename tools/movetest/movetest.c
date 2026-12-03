/*
 * movetest.c -- src/move.c on the host: the bomb rule (the same cases as
 * server/internal/game TestWalker), and another player drawn under
 * latency, walked on between states (ex_news, ex_at; play.c's toward() snapping
 * past two tiles) against the old way (drawn walking toward where the last
 * state said, snapping past one), on a route and on a bot's dither.
 *
 *   cc -I src -o build/movetest tools/movetest/movetest.c && build/movetest
 *
 * Exit 1 if a bomb case fails, or if the walked-on player jumps (more
 * than TOWARD_STEP units in a jiffy) anywhere on a straight run.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

uint8_t st[STATE_SIZE];
uint16_t frame_count;
const uint8_t seat_off[SEATS] = { 0, PLAYER_SIZE, 2 * PLAYER_SIZE, 3 * PLAYER_SIZE };
const uint8_t seat_bit[SEATS] = { 1, 2, 4, 8 };
#include "move.c"

#define TL(c, r) ((r) * ARENA_W + (c))

static int fails;

static void arena(void)
{
    uint8_t r, c;
    memset(st + OFF_MAP, T_FLOOR, TILES);
    for (r = 1; r < ARENA_H; r += 2)
        for (c = 1; c < ARENA_W; c += 2)
            MAPT(TL(c, r)) = T_PILLAR;
    pend_tile = NONE;
}

/* ---- the bomb rule ---- */

static void bomb_case(const char *name, uint8_t x, uint8_t y, uint8_t d, int n,
                      uint8_t bomb, uint8_t pend, int wx, int wy, int wbump)
{
    int i, bump = NONE;
    arena();
    if (bomb != NONE)
        MAPT(bomb) = T_BOMB;
    pend_tile = pend;
    mv_reset(x, y, d);
    for (i = 0; i < n; ++i) {
        mv_step(d, 0);
        if (mv_bump != NONE)
            bump = mv_bump;
    }
    if (mv_x != wx || mv_y != wy || bump != wbump) {
        printf("FAIL %s: at %d,%d bump %d, want %d,%d bump %d\n", name, mv_x, mv_y,
               bump == NONE ? -1 : bump, wx, wy, wbump == NONE ? -1 : wbump);
        ++fails;
    }
}

static void bombs(void)
{
    bomb_case("edge right", 17, 0, DIR_RIGHT, 8, TL(2, 0), NONE, 17, 0, TL(2, 0));
    bomb_case("edge left", 30, 0, DIR_LEFT, 8, TL(1, 0), NONE, 30, 0, TL(1, 0));
    bomb_case("edge down", 0, 17, DIR_DOWN, 8, TL(0, 2), NONE, 0, 17, TL(0, 2));
    bomb_case("edge up", 0, 30, DIR_UP, 8, TL(0, 1), NONE, 0, 30, TL(0, 1));
    bomb_case("centre on, right", 24, 0, DIR_RIGHT, 24, TL(2, 0), NONE, 48, 0, NONE);
    bomb_case("centre on, left", 24, 0, DIR_LEFT, 8, TL(2, 0), NONE, 16, 0, NONE);
    bomb_case("centre on, down", 0, 24, DIR_DOWN, 24, TL(0, 2), NONE, 0, 48, NONE);
    bomb_case("centre on, up", 0, 24, DIR_UP, 8, TL(0, 2), NONE, 0, 16, NONE);
    /* our own on its way (pend_tile): off it, then back into it */
    bomb_case("pending, back in", 20, 0, DIR_RIGHT, 8, NONE, TL(2, 0), 20, 0, NONE);
    bomb_case("lane bomb", 32, 0, DIR_RIGHT, 8, TL(3, 0), NONE, 32, 0, TL(3, 0));
    bomb_case("open lane", 0, 0, DIR_RIGHT, 40, NONE, NONE, 40, 0, NONE);
}

/* ---- another player under latency ---- */

#define TOWARD_STEP 3
#define TOWARD_SNAP (3 * UNIT)
/* play.c's: further off than snap, put there (it was a tile; it is three) */
static uint8_t toward(uint8_t at, uint8_t to, uint8_t snap)
{
    uint8_t d = at > to ? at - to : to - at;
    if (d > snap)
        return to;
    if (d > TOWARD_STEP)
        d = TOWARD_STEP;
    return at > to ? at - d : at + d;
}

#define JMAX 2000
#define MOVE_EVERY 3
static uint8_t tx[JMAX], ty[JMAX], td[JMAX];    /* the truth, each jiffy */
static int jn;

/* the remote walks one of these (its own client, on the same map): a
 * route, and a bot's dither (back and forth on the spot, as blastbot does
 * when it waits out a bomb) */
struct leg { uint8_t d; int n; };
static const struct leg route[] = {
    { DIR_RIGHT, 64 }, { DIR_DOWN, 32 }, { DIR_RIGHT, 64 }, { NONE, 30 },
    { DIR_LEFT, 32 }, { DIR_DOWN, 32 }, { DIR_RIGHT, 96 }, { DIR_UP, 96 },
    { NONE, 30 }, { DIR_LEFT, 128 }, { NONE, 40 }, { 0, 0 }
};
static const struct leg dither[] = {
    { DIR_RIGHT, 32 }, { DIR_LEFT, 6 }, { DIR_RIGHT, 6 }, { DIR_LEFT, 6 }, { DIR_RIGHT, 6 },
    { DIR_LEFT, 6 }, { DIR_RIGHT, 6 }, { NONE, 4 }, { DIR_LEFT, 3 }, { DIR_RIGHT, 3 },
    { NONE, 4 }, { DIR_LEFT, 9 }, { DIR_RIGHT, 9 }, { DIR_LEFT, 9 }, { NONE, 10 },
    { DIR_RIGHT, 2 }, { DIR_LEFT, 2 }, { DIR_RIGHT, 2 }, { DIR_LEFT, 2 }, { NONE, 20 },
    { DIR_RIGHT, 12 }, { DIR_LEFT, 12 }, { DIR_RIGHT, 12 }, { DIR_LEFT, 12 }, { NONE, 20 },
    { 0, 0 }
};
static const struct leg *path;

static void truth(uint8_t lv)
{
    unsigned i;
    int k;
    uint8_t moved;
    arena();
    mv_reset(0, 0, DIR_DOWN);
    jn = 0;
    for (i = 0; path[i].n; ++i)
        for (k = 0; k < path[i].n * 16 / (SPEED_BASE + lv * SPEED_STEP); ++k) {
            moved = mv_step(path[i].d, lv);
            tx[jn] = mv_x;
            ty[jn] = mv_y;
            td[jn] = mv_dir | (moved ? P_DIR_MOVING : 0);
            ++jn;
        }
}

static unsigned rnd = 1;
static int roll(int n)
{
    rnd = rnd * 1103515245u + 12345u;
    return n ? (int)((rnd >> 16) % (unsigned)n) : 0;
}

/* one run: states every `every` jiffies +- jitter, `delay` jiffies late */
static void run(uint8_t lv, int every, int jitter, int delay)
{
    static int sent_at[JMAX];           /* jiffy the server has truth j's move */
    int j, sj = -1000, last = -1, next = 0, srv = -1, w;
    int anyj[2] = { 0, 0 }, far[2] = { 0, 0 }, snaps[2] = { 0, 0 }, stalls[2] = { 0, 0 }, backs[2] = { 0, 0 }, lag[2] = { 0, 0 };
    uint8_t dx[2], dy[2], px[2], py[2], sx = 0xFF, sy = 0xFF, sd = 0xFF, m, ok;

    truth(lv);
    /* the remote's uploads: play.c's rule, then 2 jiffies to the server */
    for (j = 0; j < jn; ++j) {
        if (((tx[j] != sx || ty[j] != sy || td[j] != sd) && j - sj >= MOVE_EVERY) || j - sj >= 60) {
            sx = tx[j];
            sy = ty[j];
            sd = td[j];
            sj = j;
            last = j;
        }
        sent_at[j] = last;              /* the last move sent by jiffy j */
    }
    memset(st, 0, sizeof st);
    arena();
    st[OFF_ALIVE] = 2;
    PL(1, P_SPEED) = lv;
    PL(1, P_DIR) = DIR_DOWN;
    ex_reset();
    dx[0] = dx[1] = dy[0] = dy[1] = 0;
    mv_reset(0, 0, DIR_DOWN);           /* (our own walker: ex_seat must leave it be) */
    for (j = 0; j < jn; ++j) {
        if (j >= next) {
            /* a state: the server's view `delay` jiffies ago, the move
             * that had reached it 2 jiffies before that */
            w = j - delay - 2;
            if (w >= 0 && sent_at[w] >= 0)
                srv = sent_at[w];
            if (srv >= 0) {
                PL(1, P_X) = tx[srv];
                PL(1, P_Y) = ty[srv];
                PL(1, P_DIR) = td[srv];
            }
            ex_news();                  /* (play_state) */
            next = j + every + (jitter ? roll(2 * jitter + 1) - jitter : 0);
            if (next <= j)
                next = j + 1;
        }
        ++frame_count;                  /* (a jiffy: play_frame) */
        ex_at(1);
        px[0] = dx[0];
        py[0] = dy[0];
        px[1] = dx[1];
        py[1] = dy[1];
        dx[0] = toward(dx[0], PL(1, P_X), UNIT);      /* old */
        dy[0] = toward(dy[0], PL(1, P_Y), UNIT);
        dx[1] = toward(dx[1], ex_tx, TOWARD_SNAP);         /* new */
        dy[1] = toward(dy[1], ex_ty, TOWARD_SNAP);
        if (mv_x || mv_y || mv_acc) {
            printf("FAIL ex_seat moved our own walker\n");
            ++fails;
            mv_reset(0, 0, DIR_DOWN);
        }
        for (m = 0; m < 2; ++m)
            if (abs(dx[m] - px[m]) > TOWARD_STEP || abs(dy[m] - py[m]) > TOWARD_STEP)
                ++anyj[m];
        for (m = 0; m < 2; ++m)         /* off from the truth by more than a half tile */
            if (abs(dx[m] - tx[j]) + abs(dy[m] - ty[j]) > UNIT / 2)
                ++far[m];
        /* judged on straight runs: the truth moving one way for the last 48
         * jiffies (more than any lag here) */
        ok = j >= 48;
        for (w = j - 48; ok && w <= j; ++w)
            if (!(td[w] & P_DIR_MOVING) || (td[w] & 3) != (td[j] & 3))
                ok = 0;
        if (!ok)
            continue;
        for (m = 0; m < 2; ++m) {
            int ax = abs(dx[m] - px[m]), ay = abs(dy[m] - py[m]), fwd;
            int lg = abs(dx[m] - tx[j]) + abs(dy[m] - ty[j]);
            if (ax > TOWARD_STEP || ay > TOWARD_STEP)
                ++snaps[m];
            if (!ax && !ay)
                ++stalls[m];
            switch (td[j] & 3) {
            case DIR_RIGHT: fwd = dx[m] - px[m]; break;
            case DIR_LEFT: fwd = px[m] - dx[m]; break;
            case DIR_DOWN: fwd = dy[m] - py[m]; break;
            default: fwd = py[m] - dy[m]; break;
            }
            if (fwd < 0)
                ++backs[m];
            if (lg > lag[m])
                lag[m] = lg;
        }
    }
    printf("%s speed %u, every %2d+-%2d, %d late: old %2d jumps %3d stills %d backs lag %2d (%2d jumps, %3d far in all) | "
           "new %2d jumps %3d stills %d backs lag %2d (%2d, %3d)\n", path == route ? "route " : "dither", lv, every, jitter, delay,
           snaps[0], stalls[0], backs[0], lag[0], anyj[0], far[0], snaps[1], stalls[1], backs[1], lag[1], anyj[1], far[1]);
    if (snaps[1]) {
        printf("FAIL the walked-on player jumped on a straight run\n");
        ++fails;
    }
}

int main(void)
{
    static const int every[] = { 3, 6, 12, 20 };
    unsigned i;
    uint8_t lv;
    bombs();
    for (path = route; path; path = path == route ? dither : NULL)
        for (lv = 0; lv <= MAX_SPEED; lv += MAX_SPEED)
            for (i = 0; i < sizeof every / sizeof every[0]; ++i) {
                run(lv, every[i], 0, 3);
                run(lv, every[i], every[i] / 2, 3);
            }
    printf(fails ? "%d FAILED\n" : "ok\n", fails);
    return fails != 0;
}
