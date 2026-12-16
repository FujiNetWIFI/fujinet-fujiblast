/*
 * gfx.c -- the ZX Spectrum's screens (gfx.h), on the NIRVANA+ engine (zx.h):
 * 256 x 192, an attribute (ink, paper, one BRIGHT for both) for each 8x2
 * block of rows 1-22, for each 8x8 cell of rows 0 and 23. The art:
 * tools/drawart_zx.py, converted by tools/mkgfx_zx.py (gen/zxspectrum).
 *
 * The game's 40-column, 25-row screens are mapped on as on the Adam (the
 * screen is the same 32 x 24): row r is row r-1, a text column c is c-2, a
 * BIG row (20 big characters on the Atari) is 20 cells from column 6, a
 * sprite's x is x * 3/2 and its y 8 less.
 *
 * The arena: row 0 the HUD, rows 1-22 the arena (13 x 11 tiles of 2 x 2
 * cells from column 5), row 23 and columns 4 and 31 its wall, columns 0-3
 * the stats and the round. A tile is the engine's (16x16, its attributes
 * by 8x2 block), drawn by nv_tile.
 *
 * The bombers are the engine's sprites 0-3, drawn by its interrupt in the
 * top border every frame: each from a slot image of its own (narrow, 16x16,
 * when its x is a character's; else wide, 24x16, the frame shifted in), made
 * here when the frame, the shift, the seat or what lies under it changes:
 * the frame's pixels in their inks (the seat's colour or black) on what is
 * under the box (bare floor, or the tiles, merged). A sprite covers its box
 * whole, so the blocks it leaves are put back from the screen's own content
 * (the arena's map), in the same blank: the game runs only in the bottom
 * border, and the next frame's sprites are drawn before the screen is.
 */
#ifdef __SPECTRUM__

#include <string.h>
#include "gfx.h"
#include "plat.h"
#include "proto.h"
#include "gfxdata.h"
#include "zx.h"

#define TEXT_SHIFT 2
#define BIG_COL    6
#define AX         5            /* the arena's first cell column and row */
#define AY         1
#define NONE       0xFF

/* the Spectrum's colours, and an attribute */
enum { K, B, R, M, G, C, Y, W };
#define BR         0x40
#define PAPER(c)   ((c) << 3)

extern uint8_t race_raster[];   /* (nirvana.asm: a 2-line band's attributes) */
extern const uint8_t deltas[];

/* ---- palettes: a paper, and the 4 colours text asks for (an ink for each
 * of a cell's 2-line bands); row 0 and row 23 take the first band's ---- */
typedef struct {
    uint8_t paper;              /* paper and BRIGHT */
    uint8_t ink[4][4];
} Pal;

#define MENU_PAPER (PAPER(B) | BR)
#define BLACK_PAPER (PAPER(K) | BR)
static const Pal pal[] = {
    { MENU_PAPER, { { W, W, W, W }, { W, Y, Y, R }, { C, C, C, C }, { M, M, M, M } } },  /* MENU */
    { MENU_PAPER, { { W, W, W, W }, { W, Y, Y, R }, { C, C, C, C }, { M, M, M, M } } },  /* GFX */
    { BLACK_PAPER, { { W, W, W, W }, { R, R, R, R }, { C, C, C, C }, { Y, Y, Y, Y } } }, /* HUD */
    { BLACK_PAPER, { { W, W, W, W }, { R, R, R, R }, { C, C, C, C }, { Y, Y, Y, Y } } }, /* ARENA */
    { MENU_PAPER, { { W, W, W, W }, { W, W, W, W }, { W, W, W, W }, { W, W, W, W } } },  /* SEAT0 */
    { MENU_PAPER, { { R, R, R, R }, { R, R, R, R }, { R, R, R, R }, { W, W, W, W } } },  /* SEAT1 */
    { MENU_PAPER, { { C, C, C, C }, { C, C, C, C }, { C, C, C, C }, { W, W, W, W } } },  /* SEAT2 */
    { MENU_PAPER, { { Y, Y, Y, Y }, { Y, Y, Y, Y }, { Y, Y, Y, Y }, { W, W, W, W } } },  /* SEAT3 */
    { MENU_PAPER, { { W, W, W, W }, { W, Y, Y, R }, { C, C, C, C }, { M, M, M, M } } },  /* TITLE */
};
const uint8_t zx_seat_ink[SEATS] = { W, R, C, Y };     /* (sprite.asm too) */
#define seat_ink zx_seat_ink
#define INVERSE_A  (R | PAPER(W) | BR)  /* a highlight: red on white */

static uint8_t row_kind[SCR_ROWS], row_pal[SCR_ROWS];
static char hud_s[20];                  /* the HUD as drawn (only what changes is drawn again) */
static uint8_t hud_c[20], hud_ok;
uint8_t zx_arena_on;                    /* (sprite.asm reads these) */
uint8_t zx_scr_paper = MENU_PAPER;      /* a blank block's (no art): the screen's */
#define arena_on  zx_arena_on
#define scr_paper zx_scr_paper

/* (sprite.asm's copy of the slots' place) */
typedef char ts_slot0_is_38[TS_SLOT0 == 38 ? 1 : -1];

/* ---- the screen ------------------------------------------------------------- */

/* the bitmap byte of line y (0-191), column c */
static uint8_t *scr_at(uint8_t y, uint8_t c)
{
    return (uint8_t *)(0x4000u | (uint16_t)(y & 0xC0) << 5 | (uint16_t)(y & 7) << 8 | (y & 0x38) << 2 | c);
}

/* the attribute of the block at line y, column c: the engine's for rows 1-22,
 * the attribute file's for rows 0 and 23 */
static uint8_t *attr_at(uint8_t y, uint8_t c)
{
    if (y >= 8 && y < 184)
        return race_raster + (uint16_t)((y - 8) >> 1) * 82 + deltas[c];
    return (uint8_t *)0x5800 + (uint16_t)(y >> 3) * 32 + c;
}

/* a cell: 8 bitmap bytes, 4 attributes (one for rows 0 and 23) */
static void put_cell(uint8_t row, uint8_t col, const uint8_t *bits, const uint8_t *a4)
{
    uint8_t *p = scr_at(row * 8, col), i;
    for (i = 0; i < 8; ++i, p += 256)
        *p = bits[i];
    if (row && row < 23)
        nv_paint(a4, NV_LIN(row), col);
    else
        *attr_at(row * 8, col) = a4[0];
}

/* every attribute of rows r0-r1 (and the bitmap of those rows) to a: blank */
static void fill_rows(uint8_t r0, uint8_t r1, uint8_t a)
{
    uint8_t r, b, c, *p;
    zx_dq_wait();                       /* (nothing queued drawn over it after) */
    for (r = r0; r <= r1; ++r) {
        for (b = 0; b < 8; ++b)
            memset(scr_at(r * 8 + b, 0), 0, 32);
        if (r && r < 23) {
            for (b = 0; b < 4; ++b) {
                p = race_raster + (uint16_t)((r - 1) * 4 + b) * 82;
                for (c = 0; c < 32; ++c)
                    p[deltas[c]] = a;
            }
        } else {
            memset((uint8_t *)0x5800 + r * 32, a, 32);
        }
    }
}

static uint8_t glyph_of(char ch)
{
    uint8_t a = (uint8_t)ch;
    if (a >= 'a' && a <= 'z')
        a -= 32;
    return a >= 32 && a < 128 ? a - 32 : 0;
}

/* a character at (row, col) in the 4 attributes a4 */
static void put_char(uint8_t row, uint8_t col, char ch, const uint8_t *a4)
{
    uint8_t g = glyph_of(ch);
    if (row && row < 23)
        nv_print(g + 32, a4, NV_LIN(row), col);
    else
        put_cell(row, col, font_gfx + g * 8, a4);
}

static void attrs4(uint8_t *a4, const Pal *p, uint8_t colour)
{
    uint8_t k;
    for (k = 0; k < 4; ++k)
        a4[k] = p->ink[colour & 3][k] | p->paper;
}

static uint8_t zx_row(uint8_t row)
{
    return row ? row - 1 : 0;
}

/* ---- screens ------------------------------------------------------------------ */

/* the sprites' wants (gfx.h's spr_arena sets them itself) */
uint8_t zx_son[NV_SPRITES], zx_sbig[NV_SPRITES], zx_sfr[NV_SPRITES], zx_sseat[NV_SPRITES];
uint8_t zx_sx[NV_SPRITES], zx_sy[NV_SPRITES];
#define son   zx_son
#define sbig  zx_sbig
#define sfr   zx_sfr
#define sseat zx_sseat
#define sx    zx_sx
#define sy    zx_sy
uint8_t spr_wide[2 * NV_SPRITES * NV_WIDE];     /* the wide sprites' slot images (two each) */

void gfx_init(void)
{
    nv_tiles(zx_tiles);
    nv_wides(spr_wide);
    nv_chars(font_gfx);
    memset(row_kind, ROW_TEXT, sizeof(row_kind));
}

static void spr_forget(void);

void gfx_begin(void)
{
    uint8_t r;
    frame_wait();
    spr_hide_all();
    spr_forget();
    hud_ok = 0;
    arena_on = 0;
    scr_paper = MENU_PAPER;
    fill_rows(0, 23, MENU_PAPER | B);
    for (r = 0; r < SCR_ROWS; ++r) {
        row_kind[r] = ROW_TEXT;
        row_pal[r] = PAL_MENU;
    }
}

void gfx_row(uint8_t row, uint8_t kind, uint8_t p)
{
    row_kind[row] = kind;
    row_pal[row] = p;
}

void gfx_show(void)
{
    frame_wait();
}

void gfx_clear_row(uint8_t row)
{
    uint8_t p = pal[row_pal[row]].paper;
    fill_rows(zx_row(row), zx_row(row), p | (p >> 3 & 7));
}

/* The HUD's 20 characters are 5 groups of 4 (a seat's name and wins, the
 * timer): each group a cell apart from the next, across the screen. */
void gfx_big_line(uint8_t row, const char *s, const uint8_t *colour)
{
    uint8_t i, a4[4], col = 4, made = 0xFF, ok = row ? 0 : hud_ok, r = zx_row(row), *hc = hud_c;
    char *hs = hud_s;
    const Pal *p = &pal[row_pal[row]];
    for (i = 0; i < 20; ++i, ++col, ++s, ++colour, ++hs, ++hc) {
        if (i && !(i & 3))
            ++col;                      /* (a cell between the groups) */
        if (ok && *hs == *s && *hc == *colour)
            continue;
        if (*colour != made)
            attrs4(a4, p, made = *colour);
        put_char(r, col, *s, a4);
        *hs = *s;
        *hc = *colour;
    }
    hud_ok = !row;
}

void gfx_text(uint8_t row, uint8_t col, const char *s, uint8_t colour)
{
    uint8_t big = row_kind[row] == ROW_BIG, a4[4], r = zx_row(row);
    int16_t pos = big ? BIG_COL + col : (int16_t)col - TEXT_SHIFT;
    const Pal *p = &pal[row_pal[row]];
    if (big)
        attrs4(a4, p, colour);
    else if (colour)
        a4[0] = a4[1] = a4[2] = a4[3] = INVERSE_A;
    else
        attrs4(a4, p, 0);
    for (; *s; ++s, ++pos) {
        if (pos < 0)
            continue;
        if (pos > 31)
            break;
        put_char(r, (uint8_t)pos, *s, a4);
    }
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

/* (the logo is FAR page B's: mapped while it's drawn) */
void gfx_logo(uint8_t row)
{
    uint8_t r, i;
    uint16_t was = zx_map1(0x100 | ZX_PAGE_B);
    for (r = 0; r < 3; ++r) {
        gfx_row(row + r, ROW_GFX, PAL_TITLE);
        for (i = 0; i < LOGO_W; ++i)
            put_cell(zx_row(row + r), (32 - LOGO_W) / 2 + i, logo_cells[r][i], logo_cells[r][i] + 8);
    }
    zx_map1(was);
}

void gfx_trophies(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t i, c = BIG_COL + col / 2;
    gfx_row(row, ROW_GFX, PAL_GFX);
    gfx_row(row + 1, ROW_GFX, PAL_GFX);
    if (n > (32 - c) / 2)
        n = (32 - c) / 2;
    for (i = 0; i < n; ++i)
        nv_tile(tile_bt[T_TROPHY][0], zx_row(row), c + i * 2);
}

/* ---- the arena ----------------------------------------------------------------- */

uint8_t zx_drawn[ARENA_W * ARENA_H], zx_dph[ARENA_W * ARENA_H];  /* (sprite.asm reads them) */
uint8_t zx_floor_attr;                  /* the bare floor's attribute (sprite.asm) */
#define drawn zx_drawn
#define dph   zx_dph
uint8_t zx_anim_flag[N_TILEKINDS];
#define ANIM_MAX 48                     /* (sprite.asm's too) */
uint8_t zx_anim_k[ANIM_MAX], zx_anim_n, zx_anim_i;  /* the tiles that animate (some may not, now) */
uint8_t zx_anim_in[ARENA_W * ARENA_H];  /* 1: on that list (sprite.asm's anim_step takes it off) */
#define anim_flag zx_anim_flag
#define anim_k    zx_anim_k
#define anim_n    zx_anim_n
#define anim_i    zx_anim_i

#define FRAMES()   (*(volatile uint16_t *)&frame_count)

void gfx_arena(void)
{
    uint8_t i, r;
    hud_ok = 0;
    fill_rows(0, 23, BLACK_PAPER);
    for (i = 0; i < N_TILEKINDS; ++i)
        anim_flag[i] = tile_bt[i][0] != tile_bt[i][1] || tile_bt[i][0] != tile_bt[i][2]
                       || tile_bt[i][0] != tile_bt[i][3];
    memset(drawn, NONE, sizeof(drawn));
    memset(dph, 0, sizeof(dph));
    memset(zx_anim_in, 0, sizeof(zx_anim_in));
    anim_n = anim_i = 0;
    arena_on = 1;
    zx_floor_attr = zx_tiles[(uint16_t)tile_bt[T_FLOOR][0] * 48 + 32];
    scr_paper = PAPER(G);
    for (r = 1; r < 23; ++r) {
        put_cell(r, 4, cell_wall, cell_wall + 8);
        put_cell(r, 31, cell_wall, cell_wall + 8);
    }
    for (i = 4; i < 32; ++i)
        put_cell(23, i, cell_wall8, cell_wall8 + 8);
    for (r = 0; r < SCR_ROWS; ++r)
        gfx_row(r, r ? ROW_ARENA : ROW_BIG, r ? PAL_ARENA : PAL_HUD);
}

#define sprites_over(col, row) zx_sprites_over(col, row)

/* the arena's tiles are drawn in the frame interrupt (dq.asm) */
static void put_tile(uint8_t c, uint8_t r, uint8_t tile, uint8_t ph)
{
    zx_dq_tile(tile_bt[tile][ph], NV_LIN(r), c);
}

/* gfx_tile: sprite.asm's (the tile queued, the bombers over it told, on the
 * animation list if it animates: anim_k, zx_anim_in, ANIM_MAX there too) */

void gfx_bomb_at(uint8_t hx, uint8_t hy, uint8_t dud)
{
    put_tile(AX + hx, AY + hy, dud ? T_DUD : T_BOMB, (FRAMES() >> 3) & 3);
    sprites_over(AX + hx, AY + hy);
}

/* Left panel: powerup i's icon at rows 3+4i, its count beside it. */
void gfx_stat(uint8_t i, uint8_t n)
{
    uint8_t row = 3 + i * 4, a4[4];
    char d[3];
    static const uint8_t blank[8] = { 0 }, black4[4] = { BLACK_PAPER, BLACK_PAPER, BLACK_PAPER, BLACK_PAPER };
    if (i >= 3 && !n) {
        put_cell(row, 0, blank, black4);
        put_cell(row, 1, blank, black4);
        put_cell(row + 1, 0, blank, black4);
        put_cell(row + 1, 1, blank, black4);
        return;
    }
    nv_tile(tile_bt[T_FIRE + i][1], row, 0);
    if (i < 3) {
        attrs4(a4, &pal[PAL_ARENA], 0);
        d[0] = n >= 10 ? '0' + n / 10 : ' ';
        d[1] = '0' + n % 10;
        put_char(row + 1, 2, d[0], a4);
        put_char(row + 1, 3, d[1], a4);
    }
}

/* Under the stats: RND and the round. */
void gfx_round(uint8_t round)
{
    uint8_t a4[4];
    attrs4(a4, &pal[PAL_ARENA], 0);
    put_char(21, 0, 'R', a4);
    put_char(21, 1, 'N', a4);
    put_char(21, 2, 'D', a4);
    attrs4(a4, &pal[PAL_ARENA], 2);
    put_char(22, 0, round >= 10 ? '0' + (round / 10) % 10 : ' ', a4);
    put_char(22, 1, '0' + round % 10, a4);
}

#define anim_step() zx_anim_step()

/* ---- what lies under a sprite's box -------------------------------------------- */

/* The block at line y (even), column c as the screen has it without sprites:
 * its two bitmap bytes in b[0], b[1], its attribute returned (sprite.asm). */
#define under(y, c, b) zx_under(y, c, b)

/* Every tile a box (16 lines from line y, w columns from column c) covers
 * is bare floor: its slot image needs nothing of what's under it. */

/* ---- sprites -------------------------------------------------------------------- */

static uint8_t big_on, big_fr, big_c, big_y, big_seat;

void spr_at(uint8_t n, uint8_t x, uint8_t y, uint8_t frame, uint8_t seat, uint8_t big)
{
    uint16_t px = (uint16_t)x * 3 >> 1;
    son[n] = px < 256;
    sx[n] = (uint8_t)px;
    sy[n] = y < 8 ? 0 : y - 8;
    sfr[n] = frame;
    sseat[n] = seat & 3;
    sbig[n] = big;
}

void spr_hide(uint8_t n)
{
    son[n] = 0;
}

void spr_hide_all(void)
{
    son[0] = son[1] = son[2] = son[3] = 0;
}

/* a new screen: the boxes are gone with what was under them */
static void spr_forget(void)
{
    uint8_t n;
    zx_dq_wait();
    zx_spr_forget();
    for (n = 0; n < NV_SPRITES; ++n)
        nv_sprite(n, 0, NV_HIDDEN, 0, 0);
    big_on = 0;
}

/* a tile drawn at (col, row) (character units, 2x2): the sprites over it
 * take what's under them again */


/* make sprite n's slot image: frame f of seat s, shifted sh, at (y, c), on
 * bare floor (or the screen's paper), then merged with what lies under its
 * box when that isn't bare (sprite.asm) */
static void make(uint8_t n, uint8_t f, uint8_t sh, uint8_t s, uint8_t y, uint8_t c, uint8_t bare)
{
    zx_make_bare(n, f, sh, seat_ink[s], arena_on ? PAPER(G) : scr_paper);
    if (!bare)
        zx_merge(n, y, c, sh ? 3 : 2);
}

/* The big bomber (the round's winner): 4 tiles of the frame doubled, at a
 * character's place. (The frames are FAR page C's: mapped while it's made.) */
static void big_draw(uint8_t f, uint8_t s, uint8_t y, uint8_t c)
{
    uint8_t q, l, x, *t, bit, band, inkb;
    const uint8_t *src = spr_bits[f];
    uint16_t v, d, was;
    zx_dq_wait();                       /* (no paper queued over it) */
    was = zx_map1(0x100 | ZX_PAGE_C);
    for (q = 0; q < 4; ++q) {
        t = zx_tiles + (uint16_t)(TS_BIG0 + q) * 48;
        for (l = 0; l < 16; ++l) {
            v = (uint16_t)src[((q >> 1) * 8 + (l >> 1)) * 2] << 8 | src[((q >> 1) * 8 + (l >> 1)) * 2 + 1];
            v = (q & 1) ? v << 8 : v;           /* the half: 8 source pixels */
            d = 0;
            for (x = 0; x < 8; ++x) {
                bit = (v >> (15 - x)) & 1;
                d = d << 2 | (bit ? 3 : 0);
            }
            t[l * 2] = (uint8_t)(d >> 8);
            t[l * 2 + 1] = (uint8_t)d;
        }
        for (band = 0; band < 8; ++band) {
            inkb = spr_inks[f][q & 1] >> ((q >> 1) * 4 + (band >> 1)) & 1;
            t[32 + band] = t[40 + band] = (inkb ? seat_ink[s] : K) | scr_paper;
        }
        nv_tile(TS_BIG0 + q, (y >> 3) + (q >> 1) * 2, c + (q & 1) * 2);
    }
    zx_map1(was);
}

static void big_clear(uint8_t y, uint8_t c)
{
    uint8_t r, k, b[2], a, *p, l;
    for (r = 0; r < 32; r += 2)
        for (k = 0; k < 4; ++k) {
            a = under(y + r, c + k, b);
            p = scr_at(y + r, c + k);
            for (l = 0; l < 2; ++l)
                p[l * 256] = b[l];
            *attr_at(y + r, c + k) = a;
        }
}

/* Draw the sprites as set (frame_wait does, at the blank's start), and the
 * animation. */
void spr_flush(void)
{
    uint8_t n, y, c;
    for (n = 0; n < SEATS; ++n) {
        if (sbig[n] && son[n]) {
            y = sy[n] & ~7;
            c = sx[n] >> 3;
            if (!big_on || big_fr != sfr[n] || big_c != c || big_y != y || big_seat != sseat[n]) {
                if (big_on && (big_c != c || big_y != y))
                    big_clear(big_y, big_c);
                big_draw(sfr[n], sseat[n], y, c);
                big_on = 1;
                big_fr = sfr[n];
                big_c = c;
                big_y = y;
                big_seat = sseat[n];
            }
        }
        zx_bomber(n);                   /* (hidden when big) */
    }
    if (big_on) {
        for (n = 0; n < SEATS && !(sbig[n] && son[n]); ++n)
            ;
        if (n == SEATS) {
            big_clear(big_y, big_c);
            big_on = 0;
        }
    }
    if (arena_on)
        anim_step();
}

#endif
