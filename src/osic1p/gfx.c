/*
 * gfx.c -- FujiBlast's screen on the Challenger 1P (src/platform-specific/
 * gfx.h): the character ROM's glyphs, and the 630 board's colours when
 * there is one (gfx/osi/art.txt, tools/mkgfx_osi.py).
 *
 * Every cell is written straight to the screen (and its colour to the 630's
 * memory) and kept in a shadow, which is what is under a bomber: a bomber is
 * one cell over the others, put back from the shadow when it moves on.
 *
 * The arena, OSI_LAYOUT 48 (48 x 12, cells three times as tall as wide): a
 * tile is 3 x 1 cells, the 13 x 11 tiles at columns 1-39 of rows 0-10
 * between two walls; a bomber's column a third of a tile, its row a tile.
 * The stats in columns 41-47, the names, wins and clock on row 11.
 * OSI_LAYOUT 24 (24 x 24): a tile is 1 x 2 cells, the arena at columns 1-13
 * of rows 1-22 in a frame; a bomber's column a tile, its row half a tile
 * (standing, the tile's lower cell). The rest in columns 16-23.
 *
 * The other screens are the shared 40 x 25 (a BIG row: 20) laid onto the
 * C1P's: on 48 x 12, the 40 columns from 4 and the 25 rows onto 12 (rowmap;
 * no screen uses two rows that land on one), a BIG row's characters every
 * other column; on 24 x 24, the middle 24 of the 40 columns (what's centred
 * stays centred) and a BIG row's 20 from column 2. Screen sprites at x/4
 * (x/8 on 24 x 24), y/8 through rowmap.
 */
#include <string.h>
#include "gfx.h"
#include "gfxcodes.h"
#include "game.h"
#include "osi.h"

#if OSI_LAYOUT == 48
#define AX0    1                /* the arena's first column and row */
#define AY0    0
#define PANEL  41               /* the stats' column */
#define TXT0   4                /* a text row's column 0 */
#define BIGCOL(cpos) (TXT0 + 2 * (cpos))
#define SPRCOL(xpos) (TXT0 + ((xpos) >> 2))
static const uint8_t rowmap[SCR_ROWS] = {
    0, 0, 1, 1, 2, 3, 3, 3, 4, 4, 5, 5, 6, 6, 6, 7, 8, 8, 8, 8, 9, 10, 10, 11, 11
};
#define ROWMAP(line) rowmap[line]
/* the room list's 8 rows (menus.c ROOM_ROW): rows 1-8 through rowmap */
const uint8_t osi_room_row[8] = { 2, 4, 5, 8, 10, 12, 15, 16 };
#else
#define AX0    1
#define AY0    1
#define PANEL  16
#define TXT0   (-8)
#define BIGCOL(cpos) (2 + (cpos))
#define SPRCOL(xpos) (2 + ((xpos) >> 3))
#define ROWMAP(line) ((line) < SCR_H ? (line) : SCR_H - 1)
#endif

#pragma bss-name (push, "LOWBSS")
static uint8_t sh_g[SCR_CELLS], sh_c[SCR_CELLS];   /* what's under the bombers */
#pragma bss-name (pop)

uint8_t gfx_in_arena;
static uint8_t kind[SCR_ROWS], pal[SCR_ROWS];
static uint8_t *vrow[SCR_H];            /* a row's first cell on the screen */
static uint16_t srow[SCR_H];            /* and in the shadow */

/* the cell being written: on the screen (its colour 1K on), in the shadow */
static uint8_t *vcell;
static uint16_t scell;
static uint8_t o_c;                     /* the colour out() writes */
static uint8_t at_row;
/* Text goes to the shadow only, its rows out to the screen at the next
 * frame (gfx_sync): the shared screens clear a row and write it again every
 * pass, which straight to the screen would flicker. The arena's tiles,
 * stats and HUD go straight out. */
static uint8_t dirty[SCR_H];

static void at(uint8_t col, uint8_t row)
{
    vcell = vrow[row] + col;
    scell = srow[row] + col;
    at_row = row;
}

/* a glyph at the cell, in o_c, and on to the next */
static void __fastcall__ out(uint8_t glyph)
{
    *vcell = glyph;
    vcell[0x400] = o_c;
    sh_g[scell] = glyph;
    sh_c[scell] = o_c;
    ++vcell;
    ++scell;
}

/* the same into the shadow only, the row to go out */
static void __fastcall__ sout(uint8_t glyph)
{
    sh_g[scell] = glyph;
    sh_c[scell] = o_c;
    ++scell;
    dirty[at_row] = 1;
}

static void fill(uint8_t col, uint8_t row, uint8_t count, uint8_t glyph)
{
    at(col, row);
    while (count--)
        out(glyph);
}

/* The text's rows out (the bombers are drawn over them after). */
static void flush_text(void)
{
    static uint8_t line;
    for (line = 0; line < SCR_H; ++line)
        if (dirty[line]) {
            dirty[line] = 0;
            memcpy(vrow[line], sh_g + srow[line], SCR_W);
            memcpy(vrow[line] + 0x400, sh_c + srow[line], SCR_W);
        }
}

void gfx_init(void)
{
    uint8_t line;
    for (line = 0; line < SCR_H; ++line) {
        vrow[line] = OSI_VRAM + VFIRST + line * VSTRIDE;
        srow[line] = line * SCR_W;
    }
    memset(OSI_VRAM, ' ', 0x400);
    memset(OSI_CRAM, C_PLAIN, 0x400);
    memset(sh_g, ' ', sizeof(sh_g));
    memset(sh_c, C_PLAIN, sizeof(sh_c));
}

/* ---- sprites (declared first: a new screen hides them) ---------------- */
/* spr_arena is gfx.h's macro: it sets the wants (w_on 1, arena units);
 * spr_at sets them too (w_on 2, the screen's units); gfx_sync puts them on
 * the screen, so the logic's passes that don't draw cost nothing here. */
uint8_t w_on[SEATS], w_x[SEATS], w_y[SEATS], w_fr[SEATS], w_seat[SEATS];
static uint8_t *s_vp[SEATS];            /* where each is shown (0: not) */
static uint16_t s_si[SEATS];

void spr_at(uint8_t slot, uint8_t xpos, uint8_t ypos, uint8_t frame, uint8_t seat, uint8_t big)
{
    (void)big;
    w_on[slot] = 2;
    w_x[slot] = xpos;
    w_y[slot] = ypos;
    w_fr[slot] = frame;
    w_seat[slot] = seat;
}

void spr_hide(uint8_t slot)
{
    w_on[slot] = 0;
}

void spr_hide_all(void)
{
    memset(w_on, 0, sizeof(w_on));
}

void spr_flush(void)
{
}

/* The bombers out to the screen: each moved one's old cell put back from
 * the shadow first, then all drawn (one may stand where another was). */
void gfx_sync(void)
{
    static uint8_t slot, on, xpos, col, row, seat, glyph;
    static uint8_t *nvp[SEATS];
    static uint16_t nsi[SEATS];
    flush_text();
    for (slot = 0; slot < SEATS; ++slot) {
        nvp[slot] = 0;
        if (!(on = w_on[slot]))
            continue;
        xpos = w_x[slot];
        if (on == 1) {
#if OSI_LAYOUT == 48
            col = AX0 + (uint8_t)(((uint16_t)xpos + xpos + xpos + 24) >> 4);
            row = AY0 + ((uint8_t)(w_y[slot] + 8) >> 4);
#else
            col = AX0 + ((uint8_t)(xpos + 8) >> 4);
            row = AY0 + 1 + ((uint8_t)(w_y[slot] + 4) >> 3);
#endif
        } else {
            col = SPRCOL(xpos);
            row = ROWMAP(w_y[slot] >> 3);
            if (col >= SCR_W)
                continue;
        }
        nvp[slot] = vrow[row] + col;
        nsi[slot] = srow[row] + col;
    }
    for (slot = 0; slot < SEATS; ++slot)
        if (s_vp[slot] && s_vp[slot] != nvp[slot]) {
            *s_vp[slot] = sh_g[s_si[slot]];
            s_vp[slot][0x400] = sh_c[s_si[slot]];
        }
    for (slot = 0; slot < SEATS; ++slot) {
        if (!(s_vp[slot] = nvp[slot]))
            continue;
        s_si[slot] = nsi[slot];
        seat = w_seat[slot] & 3;
        glyph = frame_g[w_fr[slot]];
        if (!osi_color && w_on[slot] == 1 && seat != my_seat && w_fr[slot] < FR_DIE0)
            glyph = seat_mono[seat];        /* (in the arena, with no colour) */
        *nvp[slot] = glyph;
        nvp[slot][0x400] = seat_c[seat];
    }
}

/* ---- the screens ----------------------------------------------------- */

void gfx_begin(void)
{
    uint8_t line;
    spr_hide_all();
    memset(s_vp, 0, sizeof(s_vp));      /* (all cleared below) */
    o_c = C_PLAIN;
    for (line = 0; line < SCR_H; ++line) {
        memset(vrow[line], ' ', SCR_W);
        memset(vrow[line] + 0x400, C_PLAIN, SCR_W);
    }
    memset(sh_g, ' ', sizeof(sh_g));
    memset(sh_c, C_PLAIN, sizeof(sh_c));
    memset(kind, ROW_TEXT, sizeof(kind));
    memset(pal, PAL_MENU, sizeof(pal));
    memset(dirty, 0, sizeof(dirty));
    gfx_in_arena = 0;
}

void gfx_row(uint8_t row, uint8_t row_kind, uint8_t row_pal)
{
    if (row < SCR_ROWS) {
        kind[row] = row_kind;
        pal[row] = row_pal;
    }
}

void gfx_show(void)
{
    flush_text();
}

void gfx_clear_row(uint8_t row)
{
    uint8_t left = SCR_W;
    o_c = C_PLAIN;
    at(0, ROWMAP(row));
    while (left--)
        sout(' ');
}

/* A character as the ROM shows it (upper case, digits, punctuation are
 * themselves; it has lower case too, unused). */
#define GLYPH(chr) ((uint8_t)(chr))

/* Text at a column of the screen, clipped to it; a BIG row's characters
 * every other column on 48 x 12 (step 2), the gaps between them in their
 * colour too (a seat's name is one band). */
static void put_text(int16_t col, uint8_t row, const char *text, uint8_t step)
{
    for (; *text; ++text, col += step) {
        if (col < 0)
            continue;
        if (col >= SCR_W)
            break;
        at((uint8_t)col, row);
        sout(GLYPH(*text));
        if (step == 2 && text[1] && col + 1 < SCR_W)
            sout(' ');
    }
}

/* A row's colour: a seat's row in the seat's, else plain (highlighted:
 * inverted). */
static uint8_t text_colour(uint8_t row, uint8_t colour)
{
    uint8_t row_pal = pal[row];
    if (row_pal >= PAL_SEAT0 && row_pal <= PAL_SEAT3)
        return seat_c[row_pal - PAL_SEAT0];
    return colour ? C_INVERT : C_PLAIN;
}

void gfx_text(uint8_t row, uint8_t col, const char *text, uint8_t colour)
{
    if (row >= SCR_ROWS)
        return;
    o_c = text_colour(row, colour);
    if (kind[row] == ROW_BIG)
#if OSI_LAYOUT == 48
        put_text(BIGCOL(col), ROWMAP(row), text, 2);
#else
        put_text(BIGCOL(col), ROWMAP(row), text, 1);
#endif
    else
        put_text((int16_t)col + TXT0, ROWMAP(row), text, 1);
}

void gfx_number(uint8_t row, uint8_t col, uint8_t num, uint8_t colour)
{
    char buf[4], *pos = buf + 3;
    *pos = 0;
    do {
        *--pos = '0' + num % 10;
        num /= 10;
    } while (num);
    gfx_text(row, col, pos, colour);
}

/* ---- the arena's HUD ------------------------------------------------- */
/* The neutral line has a seat's four characters (three of its name, its
 * wins) at 0, 4, 12 and 16, the clock at 8-11. */
#if OSI_LAYOUT == 48
static const uint8_t hud_col[SEATS] = { 0, 10, 29, 39 };
#define HUD_ROW(seat) 11
#define CLOCK_COL  22
#define CLOCK_ROW  11
#else
static const uint8_t hud_row[SEATS] = { 4, 6, 8, 10 };
#define HUD_ROW(seat) hud_row[seat]
#define CLOCK_COL  18
#define CLOCK_ROW  2
#endif

static void hud_line(const char *line)
{
    static const uint8_t from[SEATS] = { 0, 4, 12, 16 };
    uint8_t seat, idx, col;
    const char *part;
    for (seat = 0; seat < SEATS; ++seat) {
        part = line + from[seat];
#if OSI_LAYOUT == 48
        col = hud_col[seat];
#else
        col = PANEL;
#endif
        o_c = C_PLAIN;
        if (part[0] == ' ' && part[1] == ' ' && part[2] == ' ' && part[3] == ' ') {
            fill(col, HUD_ROW(seat), 8, ' ');   /* (not playing) */
            continue;
        }
        at(col, HUD_ROW(seat));
        o_c = seat_c[seat];             /* the seat's man (its digit, no colour) */
        out(osi_color || seat == my_seat ? frame_g[FR_DOWN0] : seat_mono[seat]);
        o_c = C_PLAIN;
        out(' ');
        for (idx = 0; idx < 3; ++idx)
            out(GLYPH(part[idx]));
        out(' ');
        out(' ');
        out(GLYPH(part[3]));
    }
    o_c = C_PLAIN;
    at(CLOCK_COL, CLOCK_ROW);
    for (idx = 8; idx < 12; ++idx)
        out(GLYPH(line[idx]));
}

void gfx_big_line(uint8_t row, const char *text, const uint8_t *colour)
{
    uint8_t idx;
    if (gfx_in_arena && row == 0) {
        hud_line(text);
        return;
    }
    for (idx = 0; idx < 20 && text[idx]; ++idx) {
        o_c = colour[idx] ? C_INVERT : C_PLAIN;
        at(BIGCOL(idx), ROWMAP(row));
        sout(GLYPH(text[idx]));
    }
}

void gfx_logo(uint8_t row)
{
    uint8_t line, cell;
    const uint8_t *src = logo_g;
    for (line = 0; line < LOGO_H; ++line) {
        at((SCR_W - LOGO_W) / 2, ROWMAP(row) + line);
        for (cell = 0; cell < LOGO_W; ++cell, ++src) {
            o_c = *src == ' ' ? C_PLAIN : logo_c;   /* (a blank untinted) */
            sout(*src);
        }
    }
}

void gfx_trophies(uint8_t row, uint8_t col, uint8_t count)
{
    uint8_t cpos = BIGCOL(col >> 1);
    o_c = TROPHY_C;
    at(cpos, ROWMAP(row));
    for (; count && cpos < SCR_W; --count, ++cpos)
        sout(TROPHY_G);
}

/* ---- the arena ------------------------------------------------------- */

static void panel(uint8_t row, const char *text)
{
    o_c = C_PLAIN;
    at(PANEL, row);
    while (*text)
        out(GLYPH(*text++));
}

void gfx_arena(void)
{
    uint8_t line;
#if OSI_LAYOUT == 48
    for (line = 0; line < 11; ++line) {
        o_c = WALL_L_C;
        at(0, line);
        out(WALL_L_G);
        o_c = WALL_R_C;
        at(AX0 + 39, line);
        out(WALL_R_G);
    }
    panel(9, "ESC OUT");
    panel(10, "M SOUND");
#else
    o_c = WALL_T_C;
    fill(AX0, 0, 13, WALL_T_G);
    o_c = WALL_B_C;
    fill(AX0, 23, 13, WALL_B_G);
    for (line = AY0; line < AY0 + 22; ++line) {
        o_c = WALL_L_C;
        at(0, line);
        out(WALL_L_G);
        o_c = WALL_R_C;
        at(AX0 + 13, line);
        out(WALL_R_G);
    }
    panel(0, "FUJIBLST");
    panel(20, "SPC BOMB");
    panel(21, "ESC OUT");
    panel(22, "M SOUND");
#endif
    gfx_in_arena = 1;
}

void gfx_tile(uint8_t tcol, uint8_t trow, uint8_t tile)
{
    static uint8_t idx;
#if OSI_LAYOUT == 48
    idx = (tile << 1) + tile;
    at(AX0 + (tcol << 1) + tcol, AY0 + trow);
    o_c = tile_c[idx];
    out(tile_g[idx]);
    o_c = tile_c[++idx];
    out(tile_g[idx]);
    o_c = tile_c[++idx];
    out(tile_g[idx]);
#else
    idx = tile << 1;
    at(AX0 + tcol, AY0 + (trow << 1));
    o_c = tile_c[idx];
    out(tile_g[idx]);
    at(AX0 + tcol, AY0 + (trow << 1) + 1);
    o_c = tile_c[++idx];
    out(tile_g[idx]);
#endif
}

/* A bomb on its way (kicked or thrown), in half tiles: one cell, in the
 * tiles play.c redraws once it has gone. */
void gfx_bomb_at(uint8_t halfx, uint8_t halfy, uint8_t dud)
{
    o_c = dud ? C_WHITE : FLYING_C;
#if OSI_LAYOUT == 48
    at(AX0 + (uint8_t)((halfx + halfx + halfx + 2) >> 1), AY0 + (halfy >> 1));
#else
    at(AX0 + (halfx >> 1), AY0 + 1 + halfy);
#endif
    out(FLYING_G);
}

void gfx_stat(uint8_t stat, uint8_t value)
{
    static const char *const name[5] = { "FIRE", "BOMBS", "SPEED", "KICK", "GLOVE" };
    static char buf[9];
#if OSI_LAYOUT == 48
#define STAT_W   7
#define STAT_ROW 3
#else
#define STAT_W   8
#define STAT_ROW 15
#endif
    memset(buf, ' ', STAT_W);
    buf[STAT_W] = 0;
    if (stat < 3 || value) {
        memcpy(buf, name[stat], strlen(name[stat]));
        if (stat < 3) {
            if (value >= 10)
                buf[STAT_W - 2] = '0' + value / 10;
            buf[STAT_W - 1] = '0' + value % 10;
        }
    }
    panel(STAT_ROW + stat, buf);
}

void gfx_round(uint8_t round)
{
    static char buf[8];
#if OSI_LAYOUT == 48
#define ROUND_ROW 0
#else
#define ROUND_ROW 12
#endif
    if (st[OFF_SUDDEN]) {
        panel(ROUND_ROW, "SUDDEN ");
        panel(ROUND_ROW + 1, "DEATH  ");
    } else {
        panel(ROUND_ROW, "ROUND  ");
        strcpy(buf, "1 OF 1 ");
        buf[0] = '0' + round % 10;
        buf[5] = '0' + st[OFF_ROUNDS] % 10;
        panel(ROUND_ROW + 1, buf);
    }
}

#ifdef PLAT_MAP_NEXT
/* The first tile from `from` on, up to map_end (play.c's PLAT_MAP_SPAN:
 * what the commits touched), where map and drawn differ; else TILES (an asm
 * one later). */
uint8_t map_end = TILES;

uint8_t map_next(const uint8_t *map, const uint8_t *drawn, uint8_t from)
{
    for (; from < map_end; ++from)
        if (map[from] != drawn[from])
            return from;
    return TILES;
}
#endif
