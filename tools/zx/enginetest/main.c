/*
 * main.c -- M0's engine test for the ZX Spectrum: NIRVANA+ (gen/zxspectrum/
 * nirvana.asm) through src/zxspectrum's isr.asm and zxboot.asm, on the
 * FujiNet card. Row 0 plain text (the model, the frames counted, the free
 * T-states), rows 1-18 test tiles (every 2-line band its own ink), rows 19-20
 * plain floor tiles, row 22 printC with four attributes a cell, six wide sprites bouncing (pre-shifted
 * by their x, as the bombers will be), and a call into a FAR page of card RAM.
 *
 * The rig reads et_* (the map's addresses) with zxtext.lua's peek.
 */
#include <stdint.h>
#include <string.h>
#include "zx.h"
#include "fujinet-zxspectrum.h"
#include <arch/z80.h>

uint8_t far_magic(void);                /* fartest.c, through its stub */
uint16_t et_count(void);                /* count.asm: passes of 35 T until the next frame */

uint8_t et_model, et_far, et_frames0;
uint16_t et_free, et_free_min = 0xFFFF;
uint16_t et_loops;                      /* frames the main loop saw */
uint16_t et_hist[50];                   /* each quiet frame's passes */

static uint8_t font[768];               /* the ROM's, copied before the window covers it */
static uint8_t tiles[9 * NV_TILE];
static uint8_t wides[NV_SPRITES * NV_WIDE];
static uint8_t ball[32];                /* 16x16 */
static uint8_t sx[NV_SPRITES], sy[NV_SPRITES];
static int8_t dx[NV_SPRITES], dy[NV_SPRITES];

void zx_frame_hook(void)
{
}

/* row 0: plain characters, ink white on blue */
static void text0(uint8_t col, const char *s)
{
    uint8_t *p, i;
    for (; *s && col < 32; ++s, ++col) {
        p = (uint8_t *)0x4000 + col;
        for (i = 0; i < 8; ++i, p += 256)
            *p = font[((uint8_t)*s - 32) * 8 + i];
        *(uint8_t *)(0x5800 + col) = 0x0F;
    }
}

static void hex0(uint8_t col, uint16_t v)
{
    char b[5];
    uint8_t i, d;
    for (i = 0; i < 4; ++i) {
        d = (v >> (12 - i * 4)) & 15;
        b[i] = d < 10 ? '0' + d : 'A' + d - 10;
    }
    b[4] = 0;
    text0(col, b);
}

static void make_tiles(void)
{
    uint8_t t, l, *p;
    for (t = 0; t < 8; ++t) {
        p = tiles + t * NV_TILE;
        for (l = 0; l < 16; ++l) {
            p[l * 2] = (l & 1) ? 0xF0 : 0xFF;
            p[l * 2 + 1] = (l & 2) ? 0x0F : 0x3C;
        }
        for (l = 0; l < 8; ++l) {
            p[32 + l] = 0x40 | ((t + l) & 7) | ((l & 1) << 3);       /* ink cycles, paper black/blue */
            p[40 + l] = 0x40 | ((t + l + 4) & 7) | (0 << 3);
        }
    }
    p = tiles + 8 * NV_TILE;                    /* the floor: plain */
    memset(p, 0, 32);
    memset(p + 32, 0x20, 16);                   /* green paper */
    for (l = 0; l < 16; ++l) {
        int16_t yy = (int16_t)l * 2 - 15, xx;
        uint16_t m = 0;
        uint8_t x;
        for (x = 0; x < 16; ++x) {
            xx = (int16_t)x * 2 - 15;
            if (xx * xx + yy * yy < 225)
                m |= 0x8000 >> x;
        }
        ball[l * 2] = (uint8_t)(m >> 8);
        ball[l * 2 + 1] = (uint8_t)m;
    }
}

/* sprite n's wide image: the ball shifted right by sh (0-7), ink by band */
static void shift_into(uint8_t n, uint8_t sh)
{
    uint8_t *w = wides + n * NV_WIDE, l, a, b;
    for (l = 0; l < 16; ++l) {
        a = ball[l * 2];
        b = ball[l * 2 + 1];
        w[l * 3] = a >> sh;
        w[l * 3 + 1] = (uint8_t)(a << (8 - sh)) | (b >> sh);
        w[l * 3 + 2] = sh ? (uint8_t)(b << (8 - sh)) : 0;
        if (sh == 0)
            w[l * 3 + 1] = b;
    }
    for (l = 0; l < 24; ++l)
        w[48 + l] = 0x20 | ((n + 1) & 7) | 0x40;  /* on the green floor */
}

void main(void)
{
    uint8_t n, r, c;
    static const char nv[] = "POWERED BY NIRVANA+ ";
    static uint8_t grad[4] = { 0x47, 0x46, 0x42, 0x41 };

    memcpy(font, (const void *)0x3D00, sizeof(font));
    /* the FAR page: the tape's next block, through the screen, into card RAM */
    memset((void *)0x5800, 0, 768);
    if (zx_load_block((void *)0x4000, 4096))
        zx_card_put(ZX_FAR_PAGE0, (void *)0x4000);
    memset((void *)0x4000, 0, 6144);

    et_model = fuji_zx_model();
    make_tiles();
    nv_tiles(tiles);
    nv_wides(wides);
    nv_chars(font);
#ifdef ET_P3
    nv_start(et_model == FUJI_ZX_MODEL_48K ? NV_T48 : et_model == FUJI_ZX_MODEL_PLUS3 ? 2 + ET_P3 : NV_T128);
#else
    nv_start(et_model == FUJI_ZX_MODEL_48K ? NV_T48 : et_model == FUJI_ZX_MODEL_PLUS3 ? NV_TP3 : NV_T128);
#endif

    text0(0, "M0 MODEL ");
    hex0(9, et_model);
    for (r = 1; r < 21; r += 2)
        for (c = 0; c < 32; c += 2)
            nv_tile(r > 18 ? 8 : (uint8_t)((r + c) & 7), r, c);
    for (c = 0; c < 20; ++c)
        nv_print(nv[c], grad, NV_LIN(22), (uint8_t)(c + 6));

    et_far = far_magic();
    text0(12, et_far == 0xA5 ? "FAR OK" : "FAR ??");

    for (n = 0; n < NV_SPRITES; ++n) {
        sx[n] = 8 + n * 36;
        sy[n] = 40 + n * 20;
        dx[n] = (n & 1) ? 1 : -1;
        dy[n] = (n & 2) ? 2 : -2;
    }
    /* the free time: 50 frames with nothing else to do (from a frame's start) */
    zx_tick = 0;
    while (!zx_tick)
        ;
    for (n = 0; n < 50; ++n) {
        zx_tick = 0;
        et_free = et_count();
        et_hist[n] = et_free;
        if (et_free < et_free_min)
            et_free_min = et_free;
    }
    /* still for 6 s (sprites hidden): tools/zx/enginetest/check.py's pictures */
    text0(19, "STILL");
    z80_outp(0xFE, 2);                  /* a red border: check.py's pictures */
    for (n = 0; n < 150; ++n) {
        zx_tick = 0;
        while (!zx_tick)
            ;
        zx_tick = 0;
        while (!zx_tick)
            ;
    }
    z80_outp(0xFE, 0);
    text0(19, "T    ");
    hex0(20, et_free_min);
    et_frames0 = zx_frames;
    for (;;) {
        while (!zx_tick)
            ;
        zx_tick = 0;
        for (n = 0; n < NV_SPRITES; ++n) {
            sx[n] += dx[n];
            sy[n] += dy[n];
            if (sx[n] < 4 || sx[n] > 228)
                dx[n] = -dx[n];
            if (sy[n] < 24 || sy[n] > 168)
                dy[n] = -dy[n];
            shift_into(n, sx[n] & 7);
            nv_sprite(n, n, (uint8_t)(sy[n] & 0xFE), sx[n] >> 3, 1);
        }
        ++et_loops;
        if ((et_loops & 15) == 0)
            hex0(28, (uint16_t)(uint8_t)(zx_frames - et_frames0));
    }
}
