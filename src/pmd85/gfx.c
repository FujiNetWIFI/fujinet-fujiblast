/*
 * gfx.c -- the PMD 85's screens (gfx.h), mono, after the CoCo 1/2's
 * (src/coco2/gfx.c).
 *
 * The game's screen is a window of 40 bytes by 200 lines in the middle of
 * the PMD 85's 48 by 256 (pmd85.h): the Atari's 40 columns a byte each, its
 * 25 rows of 8 lines. A tile is 2 bytes (12 dots) by 16 lines, the
 * Atari's widened by half (tools/mkgfx_pmd85.py); a bomber 12 dots by 16
 * lines, drawn on any dot (gfxa.asm shifts it).
 *
 *   rows     row r is lines 8r to 8r + 7
 *   arena    the HUD on row 0, a 4-line wall, 13x11 tiles (bytes 9-34,
 *            lines 12-187), a wall; the powerups' counts on the left
 *
 * Text rows use the 6x8 font, a byte a character; BIG rows the same font
 * with each dot doubled (2 bytes a character). Colour is mono: each style
 * is an attribute (full or half bright) and whether it is inverse; the
 * four seats are full, half, inverse and half inverse in text, and in the
 * bombers full, half, then full with a half-bright shirt (lines 8-11) and
 * half with a full one.
 *
 * The screen is drawn on as it shows (there is no second page): a tile is
 * blitted; a bomber is XORed on, and the bytes it XORed are kept (in video
 * RAM's hidden columns: pmd85.h) to XOR it off again. So a bomber on the
 * dark floor is itself, and over something lit shows through it inverted;
 * each one comes off and goes on by itself, in any order. A tile or text
 * under one first lifts them all off (spr_flush puts them back). The
 * winner's bomber on the results screen is drawn at the usual size.
 */
#include <string.h>
#include "gfx.h"
#include "gfxcodes.h"
#include "plat.h"
#include "proto.h"
#include "pmd85.h"

#define AR_BYTE 9               /* the arena: its first byte, */
#define AR_LINE 12              /* its first line */

/* styles: attribute | 1 for inverse */
#define ST_FULL  PMD_FULL
#define ST_HALF  PMD_HALF
#define ST_INV   (PMD_FULL | 1)
#define ST_HINV  (PMD_HALF | 1)
static const uint8_t seat_style[SEATS] = { ST_FULL, ST_HALF, ST_INV, ST_HINV };

static uint8_t row_kind[SCR_ROWS], row_pal[SCR_ROWS];

static void style(uint8_t s)
{
    g_attr = s & 0xC0;
    g_inv = s & 1 ? 0x3F : 0;
}

/* a BIG row's colour (0-3) as a style */
static uint8_t pal_style(uint8_t pal, uint8_t c)
{
    if (pal >= PAL_SEAT0 && pal <= PAL_SEAT3)
        return seat_style[pal - PAL_SEAT0];
    return seat_style[c & 3];
}

/* ---- sprites (declared early: the screens lift them) ----
 * What the game wants (w_st, set by gfx.h's spr_arena and by spr_at) and
 * what is on the screen (s_st), each 5 fields of 4: on, x (a dot of the
 * window), y (a line), frame, seat. */
uint8_t w_st[20];
static uint8_t s_st[20], s_bx[4];
static uint8_t *s_dst[4];               /* where each is on the screen */
#define ON(a, n)   a[n]
#define X(a, n)    a[4 + (n)]
#define Y(a, n)    a[8 + (n)]
#define FR(a, n)   a[12 + (n)]
#define SEAT(a, n) a[16 + (n)]
static uint8_t in_arena, phase;
static uint8_t tile_at[TILES];
static const uint8_t *tcur[N_TILES];    /* a tile's frame now */

static void lift(uint8_t n);

/* the bombers on the screen over bytes bx..bx+w-1, lines y..y+h-1 taken
 * off (before something is drawn there); the others stay, as each one's
 * XOR comes off by itself */
static void lift_if(uint8_t bx, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t j;
    for (j = 0; j < 4; ++j)
        if (ON(s_st, j) && s_bx[j] < bx + w && bx < s_bx[j] + 3 && Y(s_st, j) < y + h && y < Y(s_st, j) + 16)
            lift(j);
}

static void set_phase(uint8_t p)
{
    uint8_t t;
    phase = p;
    for (t = 0; t < N_TILES; ++t)
        tcur[t] = tile_gfx[tile_anim[t][t >= T_FIRE && t <= T_GLOVE ? 2 : (t == T_BOMB || t == T_DUD ? p : 0)]];
}

static void fill(uint8_t *at, uint8_t w, uint8_t h, uint8_t v)
{
    g_dst = at;
    g_w = w;
    g_h = h;
    g_val = v;
    g_fill();
}

static void blit(const uint8_t *src, uint8_t *at, uint8_t w, uint8_t h)
{
    g_src = src;
    g_dst = at;
    g_w = w;
    g_h = h;
    g_blit();
}

void gfx_init(void)
{
    uint8_t s, v;
    uint16_t w;
    uint8_t *t;
    fill(PMD_VRAM, 48, 0, 0);           /* (0: 256 lines) all of it */
    /* g_sdraw's tables: for shift s, v's place in pages PMD_TBL_PAGE + 2s
     * (the low 6 bits of v << s) and the next (the rest) */
    for (s = 0; s < 6; ++s)
        for (v = 0; v < 64; ++v) {
            w = (uint16_t)v << s;
            t = (uint8_t *)(((uint16_t)(PMD_TBL_PAGE + 2 * s) << 8) | ((v & 0x30) << 2) | 0x30 | (v & 15));
            t[0] = w & 63;
            t[256] = w >> 6;
        }
    set_phase(0);
}

void gfx_begin(void)
{
    uint8_t r;
    fill(PMD_LINE(0), 40, 200, 0);
    for (r = 0; r < SCR_ROWS; ++r) {
        row_kind[r] = ROW_TEXT;
        row_pal[r] = PAL_MENU;
    }
    in_arena = 0;
    spr_hide_all();
    ON(s_st, 0) = ON(s_st, 1) = ON(s_st, 2) = ON(s_st, 3) = 0;
}

void gfx_show(void)
{
}

void gfx_row(uint8_t row, uint8_t kind, uint8_t pal)
{
    row_kind[row] = kind;
    row_pal[row] = pal;
}

void gfx_clear_row(uint8_t row)
{
    uint8_t y = row << 3;
    lift_if(0, y, 40, 8);
    fill(PMD_LINE(y), 40, 8, 0);
}

/* ---- text ---------------------------------------------------------------- */

static const uint8_t *glyph(char ch)
{
    if (ch >= 96)
        ch -= 32;
    if (ch < 32)
        ch = 32;
    return font_gfx[ch - 32];
}

/* a BIG character (2 bytes) at byte x, line y */
static void big_char(uint8_t x, uint8_t y, char ch, uint8_t st)
{
    style(st);
    g_src = glyph(ch);
    g_dst = PMD_LINE(y) + x;
    g_glyph2();
}

/* a text character at byte x, line y */
static void text_char(uint8_t x, uint8_t y, char ch, uint8_t st)
{
    style(st);
    g_src = glyph(ch);
    g_dst = PMD_LINE(y) + x;
    g_glyph();
}

/* the HUD's characters on the screen, so only those that change are drawn */
static char hud_ch[20];
static uint8_t hud_st[20];

void gfx_big_line(uint8_t row, const char *s, const uint8_t *colour)
{
    uint8_t i, y = row << 3, st;
    lift_if(0, y, 40, 8);
    for (i = 0; i < 20; ++i) {
        pmd_tick();             /* (a slow line: the clock kept up, timer.asm) */
        st = pal_style(row_pal[row], colour[i]);
        if (row == 0 && in_arena) {
            if (hud_ch[i] == s[i] && hud_st[i] == st)
                continue;
            hud_ch[i] = s[i];
            hud_st[i] = st;
        }
        big_char(2 * i, y, s[i], st);
    }
}

void gfx_text(uint8_t row, uint8_t col, const char *s, uint8_t colour)
{
    uint8_t y = row << 3, st;
    lift_if(0, y, 40, 8);
    if (row_kind[row] == ROW_BIG) {
        st = pal_style(row_pal[row], colour);
        for (; *s && col < 20; ++col, ++s)
            big_char(2 * col, y, *s, st);
        return;
    }
    st = colour ? ST_HALF : ST_FULL;
    for (; *s && col < 40; ++col, ++s)
        text_char(col, y, *s, st);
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

/* ---- art ------------------------------------------------------------------ */

void gfx_logo(uint8_t row)
{
    uint8_t l, y = row << 3;
    for (l = 0; l < LOGO_LINES; ++l)
        blit(logo_rows[logo_line[l]], PMD_LINE(y + l) + (40 - LOGO_BYTES) / 2, LOGO_BYTES, 1);
}

void gfx_trophies(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t y = row << 3;
    for (; n && col < 39; --n, col += 2)
        blit(tile_gfx[tile_anim[T_TROPHY][0]], PMD_LINE(y) + col, 2, 16);
}

/* ---- the arena --------------------------------------------------------------- */

static void wall(uint8_t x, uint8_t y0, uint8_t w, uint8_t lines)
{
    uint8_t l, i, v;
    uint8_t *p;
    for (l = 0; l < lines; ++l) {
        v = cell_gfx[CELL_WALL][(y0 + l) & 7];
        p = PMD_LINE(y0 + l) + x;
        for (i = 0; i < w; ++i)
            *p++ = v;
    }
}

void gfx_arena(void)
{
    gfx_row(0, ROW_BIG, PAL_HUD);
    memset(hud_ch, 0, sizeof(hud_ch));
    memset(hud_st, 0xFF, sizeof(hud_st));
    wall(AR_BYTE - 1, 8, 28, 4);
    wall(AR_BYTE - 1, 188, 28, 4);
    wall(AR_BYTE - 1, AR_LINE, 1, 176);
    wall(AR_BYTE + 26, AR_LINE, 1, 176);
    memset(tile_at, T_FLOOR, sizeof(tile_at));
    spr_hide_all();
    ON(s_st, 0) = ON(s_st, 1) = ON(s_st, 2) = ON(s_st, 3) = 0;
    in_arena = 1;
}

static void draw_tile(uint8_t c, uint8_t r, uint8_t tile)
{
    blit(tcur[tile], PMD_LINE(AR_LINE + (r << 4)) + AR_BYTE + (c << 1), 2, 16);
}

void gfx_tile(uint8_t c, uint8_t r, uint8_t tile)
{
    if (tile >= N_TILES)
        tile = T_FLOOR;
    tile_at[r * ARENA_W + c] = tile;
    lift_if(AR_BYTE + (c << 1), AR_LINE + (r << 4), 2, 16);
    draw_tile(c, r, tile);
    pmd_tick();                 /* (a blast redraws many: the clock kept up, timer.asm) */
}

/* a bomb flying, at half a tile's steps: 6 dots, a byte; 8 lines */
void gfx_bomb_at(uint8_t hx, uint8_t hy, uint8_t dud)
{
    uint8_t y = AR_LINE + (hy << 3);
    lift_if(AR_BYTE + hx, y, 2, 16);
    blit(tcur[dud ? T_DUD : T_BOMB], PMD_LINE(y) + AR_BYTE + hx, 2, 16);
}

/* The left panel: powerup i's icon, its count beside it. */
void gfx_stat(uint8_t i, uint8_t n)
{
    uint8_t y = 14 + i * 24;
    if (i >= 3 && !n) {
        fill(PMD_LINE(y) + 2, 2, 16, 0);
        return;
    }
    blit(tile_gfx[tile_anim[T_FIRE + i][2]], PMD_LINE(y) + 2, 2, 16);
    if (i < 3) {
        text_char(5, y + 4, n >= 10 ? '0' + n / 10 : ' ', ST_FULL);
        text_char(6, y + 4, '0' + n % 10, ST_FULL);
    }
}

void gfx_round(uint8_t round)
{
    text_char(2, 140, 'R', ST_FULL);
    text_char(3, 140, 'N', ST_FULL);
    text_char(4, 140, 'D', ST_FULL);
    text_char(3, 150, round >= 10 ? '0' + (round / 10) % 10 : ' ', ST_HALF);
    text_char(4, 150, '0' + round % 10, ST_HALF);
}

/* ---- sprites -------------------------------------------------------------------- */

/* the Atari's screen (x 0-159 colour clocks, y 0-199) -> ours: x half again.
 * (big: the winner, at the usual size here) */
void spr_at(uint8_t n, uint8_t x, uint8_t y, uint8_t frame, uint8_t seat, uint8_t big)
{
    (void)big;
    if (x > 152 || y > 184) {
        ON(w_st, n) = 0;
        return;
    }
    ON(w_st, n) = 1;
    X(w_st, n) = x + (x >> 1);
    Y(w_st, n) = y;
    FR(w_st, n) = frame;
    SEAT(w_st, n) = seat;
}

void spr_hide(uint8_t n)
{
    ON(w_st, n) = 0;
}

void spr_hide_all(void)
{
    ON(w_st, 0) = ON(w_st, 1) = ON(w_st, 2) = ON(w_st, 3) = 0;
}

static void lift(uint8_t n)
{
    if (ON(s_st, n)) {
        g_dst = s_dst[n];
        g_buf = PMD_SV(n);
        g_sxor();
        ON(s_st, n) = 0;
    }
}

/* a new animation phase (every 16 jiffies): the bombs and duds again */
static void animate(void)
{
    uint8_t p = (uint8_t)(frame_count >> 4) & 3, c = 0, r = 0, t, i;
    if (p == phase)
        return;
    set_phase(p);
    /* (map_bomb: the scan in asm; the row and column kept up as it goes) */
    for (i = 0; (t = map_bomb(tile_at, i)) < TILES; i = t + 1) {
        c += t - i;
        while (c >= ARENA_W) {
            c -= ARENA_W;
            ++r;
        }
        lift_if(AR_BYTE + (c << 1), AR_LINE + (r << 4), 2, 16);
        draw_tile(c, r, tile_at[t]);
        ++c;
        if (c == ARENA_W) {
            c = 0;
            ++r;
        }
    }
}

/* the bombers that changed, off and on again */
void spr_flush(void)
{
    uint8_t n, seat;
    if (in_arena)
        animate();
    for (n = 0; n < 4; ++n) {
        pmd_tick();
        if (ON(s_st, n) == ON(w_st, n) && X(s_st, n) == X(w_st, n) && Y(s_st, n) == Y(w_st, n) &&
            FR(s_st, n) == FR(w_st, n) && SEAT(s_st, n) == SEAT(w_st, n))
            continue;
        lift(n);
        ON(s_st, n) = ON(w_st, n);
        X(s_st, n) = g_x = X(w_st, n);
        Y(s_st, n) = g_y = Y(w_st, n);
        FR(s_st, n) = FR(w_st, n);
        SEAT(s_st, n) = seat = SEAT(w_st, n);
        if (!ON(s_st, n))
            continue;
        g_at();
        s_dst[n] = g_dst;
        s_bx[n] = ((uint8_t)(uint16_t)g_dst & 63) - PMD_XB;
        g_buf = PMD_SV(n);
        g_src = spr_gfx[FR(s_st, n)];
        g_attr = seat & 1 ? PMD_HALF : PMD_FULL;
        g_two = seat >= 2;
        g_sdraw();
    }
}
