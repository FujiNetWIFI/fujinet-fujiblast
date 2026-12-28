/*
 * gfx.c -- the Apple IIgs's screens (gfx.h) in Super Hi-Res: 320x200, 16
 * colours a line, each line's from one of 16 palettes. It follows the VGA
 * build's plan (src/msdos/vga/gfx.c): a cell 8x8 pixels, a tile 16x16, 40
 * columns of the Namco font (BIG text: 20, each letter twice as wide), and
 * the art is that build's, fitted (tools/drawart_shr.py says how the
 * colours are spent). The drawing is engine.s's.
 *
 * A new screen is drawn out of sight: gfx_begin only notes it, the first
 * thing drawn clears bank 1 in the backdrop of its set of palettes, and
 * gfx_show puts it out whole.
 */
#include <string.h>
#include "gfx.h"
#include "plat.h"
#include "proto.h"
#include "gfxcodes.h"
#include "gs.h"

#define FIRE_EVERY 6            /* jiffies a step of the fire's cycle */

static uint8_t row_kind[SCR_ROWS], row_pal[SCR_ROWS];
static uint8_t fresh;           /* bank 1 is still the last screen */
static uint8_t in_arena, is_on;
static uint8_t phase, fire_p, fire_t;
uint8_t stat_on[5];      /* a powerup's icon is there */
/* the text on the screen, a cell at a time (a BIG row's at its column): the
 * character and its style; 0xFF where art went over it */
uint8_t tch[SCR_ROWS * 40], tst[SCR_ROWS * 40];
static uint16_t row40[SCR_ROWS];
uint16_t renders;               /* (for tools/gsrig) */

/* a BIG row's text styles, colours 0-3, by palette */
static const uint8_t big_style[][4] = {
    { ST_GOLD, ST_SEAT + 2, ST_SEAT + 1, ST_SILVER },          /* MENU */
    { ST_GOLD, ST_SEAT + 2, ST_SEAT + 1, ST_SILVER },          /* GFX */
    { ST_SEAT, ST_SEAT + 1, ST_SEAT + 2, ST_SEAT + 3 },         /* HUD: the seats */
    { ST_SILVER, ST_SEAT + 2, ST_SEAT + 1, ST_GOLD },          /* ARENA */
    { ST_SEAT, ST_SEAT, ST_SEAT, ST_SEAT },                     /* SEAT0..3 */
    { ST_SEAT + 1, ST_SEAT + 1, ST_SEAT + 1, ST_SEAT + 1 },
    { ST_SEAT + 2, ST_SEAT + 2, ST_SEAT + 2, ST_SEAT + 2 },
    { ST_SEAT + 3, ST_SEAT + 3, ST_SEAT + 3, ST_SEAT + 3 },
    { ST_GOLD, ST_SEAT + 2, ST_SEAT + 1, ST_SILVER },          /* TITLE */
};

void gfx_init(void)
{
    uint8_t r;
    for (r = 0; r < SCR_ROWS; ++r)
        row40[r] = r * 40;
    gs_call(GS_INIT);
    gfx_begin();
}

void gfx_begin(void)
{
    gp_shows = 0;
    in_arena = 0;
    fresh = 1;
    gp_set = SET_MENU;
    spr_hide_all();
    memset(row_kind, ROW_TEXT, sizeof(row_kind));
    memset(row_pal, PAL_MENU, sizeof(row_pal));
}

/* The first thing drawn on a new screen: its backdrop. */
static void ready(void)
{
    if (!fresh)
        return;
    fresh = 0;
    memset(tch, ' ', sizeof(tch));
    memset(tst, ST_SILVER, sizeof(tst));
    gs_call(GS_BEGIN);
}

void gfx_row(uint8_t row, uint8_t kind, uint8_t pal)
{
    ready();
    if (row_kind[row] != kind)
        memset(tch + row40[row], 0xFF, 40);     /* (its cells are others now) */
    row_kind[row] = kind;
    row_pal[row] = pal;
}

void gfx_show(void)
{
    ready();
    gs_call(GS_SHOW);
    fire_t = (uint8_t)frame_count;
    if (!is_on) {
        is_on = 1;
        gs_on();
    }
}

static void fill(uint8_t x, uint8_t w, uint8_t y, uint8_t h)
{
    gp_x = x;
    gp_w = w;
    gp_y = y;
    gp_h = h;
    gs_call(GS_FILL);
}

void gfx_clear_row(uint8_t row)
{
    uint8_t *p, c, c0, w;
    ready();
    /* only the cells with something in them, from the first to the last */
    p = tch + row40[row];
    w = row_kind[row] == ROW_BIG ? 8 : 4;
    for (c0 = 0; c0 < 40 && p[c0] == ' '; ++c0)
        ;
    if (c0 == 40)
        return;
    for (c = 39; p[c] == ' '; --c)
        ;
    memset(p, ' ', 40);
    if (w == 8) {
        if (c > 19)
            c = 19;                     /* (0xFF over all forty) */
    }
    fill(c0 * w, (c - c0 + 1) * w, row * 8, 8);
}

/* ---- text ------------------------------------------------------------------- */

static uint8_t pc_row, pc_big, pc_w;
static uint8_t *pc_ch, *pc_st;

/* The row the characters after go on. */
static void text_row(uint8_t row)
{
    ready();
    pc_row = row;
    pc_big = row_kind[row] == ROW_BIG;
    pc_w = pc_big ? 8 : 4;
    pc_ch = tch + row40[row];
    pc_st = tst + row40[row];
}

static void put_char(uint8_t col, uint8_t ch, uint8_t style)
{
    if (ch >= 'a' && ch <= 'z')
        ch -= 32;
    if (ch < 32 || ch > 127)
        ch = 32;
    if (col >= (pc_big ? 20 : 40) || (pc_ch[col] == ch && (pc_st[col] == style || (ch == ' ' && style != ST_INV
                                                                                   && pc_st[col] != ST_INV))))
        return;                 /* (there already) */
    pc_ch[col] = ch;
    pc_st[col] = style;
    gp_x = col * pc_w;
    gp_y = pc_row * 8;
    gp_ch = ch;
    gp_style = style;
    gp_big = pc_big;
    gs_call(GS_CHAR);
}

void gfx_text(uint8_t row, uint8_t col, const char *s, uint8_t colour)
{
    uint8_t st;
    text_row(row);
    st = pc_big ? big_style[row_pal[row]][colour & 3] : colour ? ST_INV : ST_SILVER;
    while (*s)
        put_char(col++, *s++, st);
}

void gfx_big_line(uint8_t row, const char *s, const uint8_t *colour)
{
    uint8_t i;
    const uint8_t *st;
    text_row(row);
    st = big_style[row_pal[row]];
    for (i = 0; i < 20; ++i)
        put_char(i, s[i], st[colour[i]]);
}

void gfx_number(uint8_t row, uint8_t col, uint8_t n, uint8_t colour)
{
    char b[4], *p = b + 3;
    *p = 0;
    do {
        *--p = '0' + n % 10;
        n /= 10;
    } while (n);
    gfx_text(row, col, p, colour);
}

/* ---- pictures ------------------------------------------------------------- */

/* Art w bytes wide, h lines, at byte x, line y; the text cells under it
 * are gone. */
static void put(const uint8_t *art, uint8_t x, uint8_t w, uint8_t y, uint8_t h, uint8_t how)
{
    uint8_t r;
    ready();
    for (r = y >> 3; r < (uint8_t)(y + h) >> 3; ++r)
        memset(tch + row40[r] + (x >> 2), 0xFF, w >> 2);
    gp_src = (uint16_t)art;
    gp_x = x;
    gp_w = w;
    gp_y = y;
    gp_h = h;
    gs_call(how);
}

void gfx_logo(uint8_t row)
{
    uint8_t i;
    if (fresh)
        gp_set = SET_TITLE;             /* (the title's: it draws this first) */
    for (i = 0; i < 3; ++i)
        gfx_row(row + i, ROW_GFX, PAL_TITLE);
    put(shr_logo, (160 - LOGO_W / 2) / 2, LOGO_W / 2, row * 8, LOGO_H, GS_PUT);
}

void gfx_trophies(uint8_t row, uint8_t col, uint8_t n)
{
    gfx_row(row, ROW_GFX, PAL_GFX);
    gfx_row(row + 1, ROW_GFX, PAL_GFX);
    while (n-- && col < 39) {
        put(shr_trophy, col * 4, 8, row * 8, 16, GS_PUTKEY);
        col += 2;
    }
}

/* ---- the arena ------------------------------------------------------------ */

/* The HUD's bar and the side panels are the backdrop; the wall round the
 * floor, which play.c fills with tiles. */
void gfx_arena(void)
{
    uint8_t r, c;
    gp_set = SET_ARENA;
    fresh = 1;
    gfx_row(0, ROW_BIG, PAL_HUD);
    for (r = 1; r < SCR_ROWS; ++r)
        gfx_row(r, ROW_ARENA, PAL_ARENA);
    memset(tch, ' ', sizeof(tch));
    memset(stat_on, 0, sizeof(stat_on));
    for (c = 6; c < 34; ++c) {          /* (a cell of the wall is 8x8, its lines' colours by y & 15) */
        put(shr_wall + 32, c * 4, 4, 8, 8, GS_PUT);
        put(shr_wall, c * 4, 4, 192, 8, GS_PUT);
    }
    for (r = 16; r < 192; r += 16) {
        put(shr_wall, 6 * 4, 4, r, 16, GS_PUT);
        put(shr_wall, 33 * 4, 4, r, 16, GS_PUT);
    }
    in_arena = 1;
}

void gfx_tile(uint8_t c, uint8_t r, uint8_t tile)
{
    gp_x = c;
    gp_y = r;
    gp_ch = tile < N_TILES ? tile : T_FLOOR;
    gs_call(GS_TILE);
}

void gfx_bomb_at(uint8_t hx, uint8_t hy, uint8_t dud)
{
    gp_x = hx;
    gp_y = hy;
    gp_ch = dud != 0;
    gs_call(GS_BOMB);
}

/* Left panel: powerup i's icon at rows 3+4i, its count beside it. */
void gfx_stat(uint8_t i, uint8_t n)
{
    uint8_t row = 3 + i * 4;
    char b[4];
    if (i >= 3 && !n) {
        if (!stat_on[i])
            return;
        stat_on[i] = 0;
        fill(4, 8, row * 8, 16);
        return;
    }
    if (!stat_on[i]) {
        stat_on[i] = 1;
        put(shr_icons + i * 128, 4, 8, row * 8, 16, GS_PUT);
    }
    if (i < 3) {
        b[0] = 'X';
        b[1] = n >= 10 ? '0' + n / 10 : ' ';
        b[2] = '0' + n % 10;
        b[3] = 0;
        gfx_text(row + 1, 3, b, 0);
    }
}

/* Right panel: RND and the round. */
void gfx_round(uint8_t round)
{
    char b[3];
    gfx_text(3, 35, "RND", 0);
    b[0] = round >= 10 ? '0' + (round / 10) % 10 : ' ';
    b[1] = '0' + round % 10;
    b[2] = 0;
    gfx_text(4, 36, b, 0);
}

/* ---- sprites (engine.s draws them: render) ----------------------------------- */

void spr_at(uint8_t n, uint8_t x, uint8_t y, uint8_t frame, uint8_t seat, uint8_t big)
{
    gp_wx[n] = (uint16_t)x * 2;
    gp_wy[n] = y;
    gp_wfr[n] = frame;
    gp_wseat[n] = seat & 3;
    gp_wbig[n] = big && frame >= FR_WIN0 && frame <= FR_WIN1;
    gp_won[n] = x < 160;
}

void spr_hide(uint8_t n)
{
    gp_won[n] = 0;
}

void spr_hide_all(void)
{
    gp_won[0] = gp_won[1] = gp_won[2] = gp_won[3] = 0;
}

void spr_flush(void)
{
}

/* A frame's drawing (frame_wait, as a blank begins): the sprites, and in
 * the arena the fire's colours and the bombs' next frame. */
void gfx_render(void)
{
    uint8_t p;
    ++renders;
    if (!gp_shows)
        return;
    if (in_arena) {
        if ((uint8_t)((uint8_t)frame_count - fire_t) >= FIRE_EVERY) {
            fire_t = (uint8_t)frame_count;
            fire_p = (fire_p + 1) & 3;
            gp_ch = fire_p;
            gs_call(GS_FIRE);
        }
        p = (uint8_t)(frame_count >> 4) & 3;
        if (p != phase) {
            phase = p;
            gp_phase = p;
            gs_call(GS_ANIM);
        }
    }
    gs_call(GS_RENDER);
}
