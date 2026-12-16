/*
 * test.c -- offline test scenes, for the emulator rigs (tools/atarisim):
 * the screens on canned states, no network. At start-up we mark
 * test_hook[1] $C3 and wait a third of a second for a rig to poke $5A into
 * test_hook[0], the scene into [2] and its argument into [3]:
 *   1  the arena, seat 0 walking (the stick through inp_hook), [3] its powers
 *   2  the waiting room       3  a round's end       4  the game's end
 *   5  four walking, for timing (tools/a2rig/bench4.txt)
 * An explosion goes off in the arena every 4 seconds (5: two rows, every second).
 */
#if defined(PLAT_NO_TEST) && !defined(TEST_SCENE)
/* a build that takes no scenes (the 7800's bank 0 is small) */
#include "game.h"
uint8_t test_hook[4];
void test_check(void)
{
}
#else
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#ifndef TEST_ARG
#define TEST_ARG 0
#endif

uint8_t test_hook[4];

static void canned(void)
{
    static const char names[SEATS][NAME_LEN] = { "ANN", "BOB", "CAT", "DOT" };
    static const uint8_t corner[SEATS][2] = { { 0, 0 }, { MAX_X, MAX_Y }, { MAX_X, 0 }, { 0, MAX_Y } };
    uint8_t s, c, r, t;
    memset(st, 0, sizeof(st));
    st[OFF_PHASE] = PH_PLAY;
    st[OFF_ROUND] = 2;
    st[OFF_ROUNDS] = 5;
    st[OFF_TIMER] = 154;
    st[OFF_SEATED] = 0x0F;
    st[OFF_INPLAY] = 0x0F;
    st[OFF_ALIVE] = 0x07;
    st[OFF_CONN] = 0x0F;
    st[OFF_HOST] = 0;
    st[OFF_RESULT] = 2;
    st[OFF_SEQ] = 1;
    for (s = 0; s < SEATS; ++s) {
        memcpy((char *)st + OFF_NAMES + s * NAME_LEN, names[s], NAME_LEN);
        PL(s, P_X) = corner[s][0];
        PL(s, P_Y) = corner[s][1];
        PL(s, P_DIR) = DIR_DOWN;
        PL(s, P_RANGE) = 2;
        PL(s, P_BOMBS) = 1;
        PL(s, P_WINS) = s;
    }
    t = 0;
    for (r = 0; r < ARENA_H; ++r)
        for (c = 0; c < ARENA_W; ++c, ++t) {
            if ((c & 1) && (r & 1))
                MAPT(t) = T_PILLAR;
            else if (c > 2 && c < 10 && (r == 0 || r == 10 || c == 4 || c == 8))
                MAPT(t) = T_BLOCK;
        }
    /* one of everything, in the open middle */
    MAPT(2 * ARENA_W + 0) = T_BOMB;
    MAPT(4 * ARENA_W + 0) = T_DUD;
    MAPT(2 * ARENA_W + 12) = T_FIRE;
    MAPT(4 * ARENA_W + 12) = T_BOMBUP;
    MAPT(6 * ARENA_W + 12) = T_SPEED;
    MAPT(8 * ARENA_W + 12) = T_KICK;
    MAPT(6 * ARENA_W + 0) = T_GLOVE;
    MAPT(8 * ARENA_W + 0) = T_BURN;
    MAPT(5 * ARENA_W + 6) = T_FLAME_C;
    MAPT(5 * ARENA_W + 5) = T_FLAME_H;
    MAPT(5 * ARENA_W + 4) = T_BLOCK;
    MAPT(5 * ARENA_W + 7) = T_FLAME_H;
    MAPT(5 * ARENA_W + 8) = T_FLAME_R;
    MAPT(4 * ARENA_W + 6) = T_FLAME_V;
    MAPT(3 * ARENA_W + 6) = T_FLAME_U;
    MAPT(6 * ARENA_W + 6) = T_FLAME_D;
    st[OFF_MOVERS] = M_SLIDE;
    st[OFF_MOVERS + 1] = 2 * UNIT + 8;
    st[OFF_MOVERS + 2] = 2 * UNIT;
}

static void arena(uint8_t powers)
{
    uint16_t t = 0;
    uint8_t i;
    my_seat = 0;
    PL(0, P_FLAGS) = powers & (PF_KICK | PF_GLOVE);
    PL(0, P_SPEED) = powers >> 4;
    play_enter();
    for (;;) {
        frame_wait();
        input_poll();
        input_take();
        if (++t % 240 == 0) {          /* a blast in the top lane, and back */
            for (i = 2; i < 11; ++i)
                MAPT(i) = (t / 240) & 1 ? T_FLAME_H : (i == 2 || i == 10 ? T_FLOOR : T_BLOCK);
            st[OFF_TIMER]--;
            play_state();
        }
        play_frame();
    }
}

/* Scene 5: seat 0 walks the left lane by the stick, seats 1-3 go back and
 * forth on theirs (the bottom row, the right lane, row 2), and two rows
 * blow up and clear every second: a busy four-player round, the same each
 * time. */
#ifdef PLAT_MAP_SPAN
extern uint8_t net_mlo, net_mhi;
#endif
static const uint8_t wk_x[3] = { MAX_X, MAX_X, 0 }, wk_y[3] = { MAX_Y, 0, 2 * UNIT };
static const uint8_t wk_d[3] = { DIR_LEFT, DIR_DOWN, DIR_RIGHT };
static const uint8_t wk_row[2] = { 0, 8 * ARENA_W };

#ifdef __SPECTRUM__
#include "zxspectrum/zx.h"
#include "gfxdata.h"
#include "gfxcodes.h"
#include <intrinsic.h>
/* The trail check (scene 5 with TEST_ARG bit 1, ZX Spectrum): with the draw
 * queue empty, every block of the arena outside the engine's sprites as the
 * map has it (zx_under), its bitmap and its attribute. Blocks that differ
 * count in zx_trail_bad; zx_trail_runs the checks made. */
uint16_t zx_trail_bad, zx_trail_runs;
uint8_t zx_trail_log[64], zx_trail_spr[18];
extern uint8_t nv_spr0[], nv_drawW[];
extern uint8_t race_raster[];
extern const uint8_t deltas[];
static void trail_check(void)
{
    uint8_t y, c, n, b[2], a, ly[NV_SPRITES + MOVERS], lc[NV_SPRITES + MOVERS], lw[NV_SPRITES + MOVERS], *w, *ap;
    const uint8_t *r, *q;
    uint16_t call;
    zx_dq_wait();
    r = st + OFF_MOVERS;                /* the bombs on the move: drawn as tiles, not in the map */
    for (n = NV_SPRITES; n < NV_SPRITES + MOVERS; ++n, r += MOVER_SIZE) {
        ly[n] = 0;
        if (!(r[0] & 3))
            continue;
        y = ((uint8_t)(r[1] + 4) >> 3) % (ARENA_W * 2);
        c = ((uint8_t)(r[2] + 4) >> 3) % (ARENA_H * 2);
        lc[n] = 5 + (y == ARENA_W * 2 - 1 ? y - 1 : y);
        ly[n] = 16 + (c == ARENA_H * 2 - 1 ? c - 1 : c) * 8;
        lw[n] = 2;
    }
    w = zx_trail_spr;
    for (n = 0; n < NV_SPRITES; ++n) {
        r = nv_spr0 + 8 * n;            /* ld de,(col, line); ld a,tile; call draw */
        ly[n] = r[2];
        lc[n] = r[1];
        call = r[6] | (uint16_t)r[7] << 8;
        lw[n] = call == (uint16_t)nv_drawW || call == (uint16_t)nv_drawW + 4 ? 3 : 2;
        if (!zx_trail_bad) {            /* (the sprites when the first bad check began) */
            *w++ = ly[n];
            *w++ = lc[n];
            *w++ = lw[n];
        }
    }
    for (y = 8; y < 184; y += 2)
        for (c = 4; c < 32; ++c) {
            for (n = 0; n < NV_SPRITES + MOVERS; ++n)
                if (ly[n] && (uint8_t)(y + 8 - ly[n]) < 16 && (uint8_t)(c - lc[n]) < lw[n])
                    break;
            if (n < NV_SPRITES + MOVERS)
                continue;
            a = zx_under(y, c, b);
            q = (const uint8_t *)(0x4000u | (uint16_t)(y & 0xC0) << 5 | (uint16_t)(y & 7) << 8 | (y & 0x38) << 2 | c);
            ap = race_raster + (uint16_t)((y - 8) >> 1) * 82 + deltas[c];
            if (q[0] != b[0] || q[256] != b[1] || *ap != a) {
                if (zx_trail_bad < 8) {         /* the first 8: line, column, map's, screen's */
                    w = zx_trail_log + zx_trail_bad * 8;
                    *w++ = y; *w++ = c; *w++ = b[0]; *w++ = b[1]; *w++ = a; *w++ = q[0]; *w++ = q[256]; *w = *ap;
                }
                ++zx_trail_bad;
            }
        }
    ++zx_trail_runs;
}

/* The merge check (scene 5 with TEST_ARG bit 2, ZX Spectrum): the arena's
 * map filled with every kind and phase, then at boxes all over it a slot
 * image made bare and merged (sprite.asm's zx_merge), against the same done
 * block by block from zx_under (the merge as it was). zx_merge_bad counts
 * the merges that differ, zx_merge_runs the merges. */
uint16_t zx_merge_bad, zx_merge_runs;
uint8_t zx_merge_log[36];
extern uint8_t zx_drawn[], zx_dph[], spr_wide[], zx_floor_attr;
static uint8_t mc_img[NV_WIDE];
static void merge_check(void)
{
    uint8_t y, c, w, sh, k, band, b[2], a, off, has, *img, line;
    gfx_arena();
    intrinsic_di();                     /* (all the time to it: no frames, no sound, no link yet) */
    for (k = 0; k < TILES; ++k) {
        zx_drawn[k] = k % 23 < N_TILEKINDS ? k % 23 : k & 1 ? NONE : T_FLOOR;
        zx_dph[k] = (k >> 2) & 3;
    }
    for (sh = 0; sh < 8; sh += 2) {
        w = sh ? 3 : 2;
        img = sh ? spr_wide : zx_tiles + TS_SLOT0 * 48;
        line = w;
        for (y = 8; y <= 168; y += y < 24 || y >= 152 ? 2 : 32)
            for (c = 4; c + w <= 32; ++c) {
                zx_make_bare(0, FR_DOWN1, sh, 2, 0x20);   /* red on green */
                memcpy(mc_img, img, NV_WIDE);
                for (band = 0; band < 8; ++band)
                    for (k = 0; k < w; ++k) {
                        a = zx_under(y + band * 2, c + k, b);
                        if (!b[0] && !b[1] && a == zx_floor_attr)
                            continue;
                        off = band * 2 * w + k;
                        has = mc_img[off] | mc_img[off + line];
                        mc_img[off] |= b[0];
                        mc_img[off + line] |= b[1];
                        off = sh ? 48 + band * 3 + k : 32 + k * 8 + band;
                        mc_img[off] = has ? (a & 0x78) | (mc_img[off] & 7) : a;
                    }
                zx_merge(0, y, c, w);
                /* as seen: the pixels the same, the attribute too (only its
                 * paper and BRIGHT where a block has no pixels: no ink shows) */
                has = 0;
                for (band = 0; band < 8 && !has; ++band)
                    for (k = 0; k < w && !has; ++k) {
                        off = band * 2 * w + k;
                        if (mc_img[off] != img[off] || mc_img[off + line] != img[off + line])
                            has = 1;
                        b[0] = mc_img[off] | mc_img[off + line] ? 0xFF : 0x78;
                        off = sh ? 48 + band * 3 + k : 32 + k * 8 + band;
                        if ((mc_img[off] ^ img[off]) & b[0])
                            has = 1;
                    }
                if (has) {
                    if (zx_merge_bad < 6) {     /* line, column, shift, the block: its attribute ours, the old */
                        k = zx_merge_bad * 6;
                        zx_merge_log[k] = y; zx_merge_log[k + 1] = c; zx_merge_log[k + 2] = sh;
                        zx_merge_log[k + 3] = off; zx_merge_log[k + 4] = img[off]; zx_merge_log[k + 5] = mc_img[off];
                    }
                    ++zx_merge_bad;
                }
                ++zx_merge_runs;
            }
    }
    intrinsic_ei();
}
#endif

static void walkers(uint8_t snd)
{
    uint8_t t = 0, i, k, p = 0, back = 0, on = 0, *pl, sn = 0;
    for (i = 0; i < ARENA_H; ++i) {
        pl = st + OFF_MAP + i * ARENA_W;
        pl[0] = pl[ARENA_W - 1] = T_FLOOR;
    }
    memset(st + OFF_MAP + 10 * ARENA_W, T_FLOOR, ARENA_W);
    memset(st + OFF_MAP + 2 * ARENA_W, T_FLOOR, ARENA_W);
    st[OFF_ALIVE] = 0x0F;
#ifdef __SPECTRUM__
    if (test_hook[3] & 4)
        merge_check();
#endif
#ifdef __AMIGA__
    /* Exercise distinct bot suffixes and a full-width name in the narrow HUD. */
    memcpy(st + OFF_NAMES, "BOT1\0\0\0\0BOT2\0\0\0\0BOT3\0\0\0\0PLAYER\0\0", SEATS * NAME_LEN);
#endif
    my_seat = 0;
    play_enter();
    for (;;) {
        frame_wait();
        if (!mv_y)
            inp_hook_dir = IN_DOWN;
        else if (mv_y >= MAX_Y)
            inp_hook_dir = IN_UP;
        input_poll();
        input_take();
        p += back ? -1 : 1;
        if (p == 160 || !p)
            back ^= 1;
        if (snd && !(t % 20))           /* sound always playing: boom, drop, kick */
            snd_play(sn == 0 ? SND_BOOM : sn == 1 ? SND_DROP : SND_KICK), sn = sn == 2 ? 0 : sn + 1;
        for (k = 0; k < 3; ++k) {       /* x falls, y rises, x rises */
            pl = &PL(k + 1, 0);
            pl[P_X] = wk_x[k] + (k == 0 ? -p : k == 2 ? p : 0);
            pl[P_Y] = wk_y[k] + (k == 1 ? p : 0);
            pl[P_DIR] = (wk_d[k] ^ (back << 1)) | P_DIR_MOVING;
        }
        if (!(t % 3))
            ex_news();                  /* as if a state came: the server's fastest */
        if (++t == 60) {
            t = 0;
            on ^= 1;
            for (k = 0; k < 2; ++k)
                for (i = 1; i < ARENA_W - 1; ++i)
                    MAPT(wk_row[k] + i) = on ? T_FLAME_H :
                        (k ? i == 4 || i == 8 : i > 2 && i < 10) ? T_BLOCK : T_FLOOR;
            net_map = 1;
#ifdef PLAT_MAP_SPAN
            net_mlo = 0;                /* (not a commit: all of it) */
            net_mhi = TILES;
#endif
            play_state();
        }
        play_frame();
#ifdef __SPECTRUM__
        if ((test_hook[3] & 2) && t == 30)
            trail_check();              /* (half a second after the rows change) */
#endif
    }
}

void test_check(void)
{
    uint8_t n;
    test_hook[1] = 0xC3;
#ifdef TEST_SCENE                        /* a rig that can't poke memory: built in */
    test_hook[0] = 0x5A;
    test_hook[2] = TEST_SCENE;
    test_hook[3] = TEST_ARG;
#endif
    for (n = 0; n < 20 && test_hook[0] != 0x5A; ++n)
        frame_wait();
    if (test_hook[0] != 0x5A)
        return;
    test_hook[0] = 0xA5;
    canned();
    strcpy(my_name, "ANN");
    strcpy(srv_table, "blast1");
    inp_hook = 1;
    switch (test_hook[2]) {
    case 5:
        walkers(test_hook[3] & 1);
    case 1:
        arena(test_hook[3]);
    case 2:
        st[OFF_PHASE] = PH_WAIT;
        my_seat = 0;
        wait_enter();
        break;
    case 3:
    case 4:
        st[OFF_PHASE] = test_hook[2] == 3 ? PH_ROUNDEND : PH_GAMEOVER;
        st[OFF_TIMER] = 5;
        results_enter(test_hook[2] == 4);
        break;
    }
    for (;;) {
        frame_wait();
        input_poll();
        input_take();
        if (test_hook[2] == 2)
            wait_frame();
        else
            results_frame();
    }
}
#endif
