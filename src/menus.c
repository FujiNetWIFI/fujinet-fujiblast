/*
 * menus.c -- the screens before a table: the title, the name, the rooms.
 * (The Apple II keeps them in an overlay: src/apple2/overlay.c.)
 */
#ifdef NO_MENUS                         /* a test build takes no menus (the 7800's bank 0 is small) */
#include "game.h"
void title(void)
{
}
void name_entry(void)
{
}
uint8_t table_list(void)
{
    return 0;
}
#else
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "gfxcodes.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#ifndef TAGLINE
#define TAGLINE "BOMBS, BLOCKS AND BLASTS FOR 2-4"
#endif
#ifndef NAME_HELP
#define NAME_HELP "LETTERS AND DIGITS, THEN " KEY_END_NAME
#endif
#ifndef NAME_PROMPT
#define NAME_PROMPT "WHAT IS YOUR NAME?"
#endif
#ifndef TITLE_Y
#define TITLE_Y(n) 96           /* the title's bombers walk along one line */
#endif
/* the title's clock for bomber n, and whether the title waits */
#if defined(_CMOC_VERSION_) && !defined(COCO3)
/* the CoCo 1/2's CPU is the sound too: the bombers, the keys and the stick
 * wait for the jingle's end, then one bomber steps a jiffy, each every fourth */
#define TITLE_T(t, n) (((t) >= (n) ? (t) - (n) : (t) + 672 - (n)) & 0xFFFC)
uint8_t snd_jingle(void);
extern uint8_t kb_off;
#define TITLE_HOLD() (kb_off = snd_jingle())
#else
#define TITLE_T(t, n) (t)
#define TITLE_HOLD() 0
#endif

#ifndef KEY_END_NAME
#define KEY_END_NAME "RETURN"   /* (the PC's key says ENTER) */
#endif
#ifndef TXT_PRESS
#define TXT_PRESS "PRESS FIRE"  /* (the H89's button is SPACE) */
#endif
#ifndef TXT_PICK
#define TXT_PICK "STICK: CHOOSE    FIRE: JOIN"
#endif
/* the room list: a room's row, and where its line's parts go (a narrow
 * screen moves them: the C1P's) */
#ifndef ROOM_ROW
#define ROOM_ROW(idx) (5 + (idx) * 2)
#endif
#ifndef ROOM_MARK_COL
#define ROOM_MARK_COL 2
#endif
#ifndef ROOM_NAME_AT
#define ROOM_NAME_AT 4
#endif
#ifndef ROOM_COUNT_AT
#define ROOM_COUNT_AT 18
#endif
#ifndef ROOM_PHASE_AT
#define ROOM_PHASE_AT 24
#endif

void title(void)
{
    uint8_t n, x, f;
    uint16_t t = 0, tn;
#ifdef __AMIGA__
redraw:
#endif
    gfx_begin();
    gfx_logo(3);
    gfx_row(8, ROW_BIG, PAL_MENU);
    centre(8, "FOR FUJINET", 0, 20);
#ifdef __AMIGA__
    centre(17, "PRESS FIRE TO START", 0, 40);
    centre(19, "PRESS F1 TO SETUP", 0, 40);
#else
    centre(18, TXT_PRESS, 0, 40);
#endif
    centre(21, TAGLINE, 0, 40);
#ifdef TITLE_CREDIT
    centre(16, TITLE_CREDIT, 0, 40);    /* (a licence that asks for it: the ZX's NIRVANA+) */
#endif
#ifdef QUIT_HINT
    centre(23, QUIT_HINT, 0, 40);       /* (a platform that can quit) */
#endif
    gfx_show();
    snd_music(MUS_TITLE);
    for (;;) {
        if (TITLE_HOLD()) {
            frame_wait();
            continue;
        }
        tick();
        if (++t == 672)                 /* two laps of 168 places: 21 turns of the walk's four frames */
            t = 0;
        for (n = 0; n < SEATS; ++n) {
            tn = TITLE_T(t, n);
            x = (uint8_t)((tn >= 336 ? tn - 336 : tn) >> 1);
            if (x >= 168 - n * 40)
                x -= 168 - n * 40;
            else
                x += n * 40;
            f = (uint8_t)(tn >> 3) + 2 * (n & 1);       /* stand, a step, stand, the other */
            spr_at(n, x, TITLE_Y(n), FR_RIGHT0 + (f & 1 ? (f & 2) / 2 + 1 : 0), n, 0);
        }
#ifdef __AMIGA__
        if (ev_key == KEY_SETUP) {
            snd_stop();
            spr_hide_all();
            amiga_setup();
            goto redraw;
        }
#endif
        if (ev_btn || ev_key == KEY_RETURN)
            break;
#ifdef QUIT_HINT
        if (ev_key == KEY_ESC)
            plat_quit();
#endif
    }
    snd_stop();
    spr_hide_all();
}

#ifdef PLAT_NAME_WHEEL
/* No keyboard: the stick up and down turns a wheel (letters, digits, then
 * the end), fire or right takes the one at the cursor, left backs up. */
void name_entry(void)
{
    static const char wheel[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    uint8_t n = 0, w = 0;
    char b[2];
    gfx_begin();
    gfx_row(6, ROW_BIG, PAL_MENU);
    centre(6, NAME_PROMPT, 0, 20);
    gfx_row(10, ROW_BIG, PAL_MENU);
    centre(14, NAME_HELP, 0, 40);
    gfx_show();
    my_name[0] = 0;
    b[1] = 0;
    for (;;) {
        gfx_clear_row(10);
        gfx_text(10, 6, my_name, 1);
        if (n < NAME_LEN) {
            b[0] = w == 36 ? '>' : wheel[w];
            gfx_text(10, 6 + n, b, 0);
        }
        prev_dir = inp_dir;
        tick();
        if (pressed(IN_UP))
            w = w ? w - 1 : 36;
        if (pressed(IN_DOWN))
            w = w < 36 ? w + 1 : 0;
        if (pressed(IN_LEFT) && n)
            my_name[--n] = 0;
        if (ev_btn || pressed(IN_RIGHT)) {
            if (w == 36) {
                if (n >= 2)
                    break;
            } else if (n < NAME_LEN) {
                my_name[n++] = wheel[w];
                my_name[n] = 0;
                snd_play(SND_SELECT);
            }
        }
    }
}
#else
void name_entry(void)
{
    uint8_t n = 0;
    char c;
    gfx_begin();
    gfx_row(6, ROW_BIG, PAL_MENU);
    centre(6, NAME_PROMPT, 0, 20);
    gfx_row(10, ROW_BIG, PAL_MENU);
    centre(14, NAME_HELP, 0, 40);
    gfx_show();
    my_name[0] = 0;
    for (;;) {
        gfx_clear_row(10);
        gfx_text(10, 6, my_name, 1);
        if (n < NAME_LEN)
            gfx_text(10, 6 + n, "-", 0);
        tick();
        c = ev_key;
        if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && n < NAME_LEN) {
            my_name[n++] = c;
            my_name[n] = 0;
            snd_play(SND_SELECT);
        } else if (c == KEY_BACK && n) {
            my_name[--n] = 0;
        } else if (c == KEY_RETURN && n >= 2) {
            break;
        }
    }
}
#endif

#ifndef __AMIGA__
static void phase_name(char *b, uint8_t ph)
{
    strcpy(b, ph == PH_WAIT ? "WAITING" : "PLAYING");
}

#endif
uint8_t table_list(void)
{
#ifdef __AMIGA__
    return amiga_table_list();
#else
    static char b[41];
    uint8_t n, i, sel = 0, *t;
    message("CONNECTING", srv_host, 1);
    n = net_tables();
    if (!n) {
        net_close();
        message("NO ANSWER FROM", srv_host, 0);
        return 0;
    }
    gfx_begin();
    gfx_row(1, ROW_BIG, PAL_MENU);
    centre(1, "PICK A ROOM", 0, 20);
    for (i = 0; i < n; ++i) {
        t = tables[i];
        memset(b, ' ', 40);
        memcpy(b + ROOM_NAME_AT, t + 8, 12);
        for (sel = ROOM_NAME_AT; sel < ROOM_NAME_AT + 12; ++sel)
            if (!b[sel])
                b[sel] = ' ';
        b[ROOM_COUNT_AT] = '0' + t[20];
        b[ROOM_COUNT_AT + 1] = '/';
        b[ROOM_COUNT_AT + 2] = '0' + t[21];
        phase_name(b + ROOM_PHASE_AT, t[22]);
        gfx_text(ROOM_ROW(i), 0, b, 0);
    }
    centre(22, TXT_PICK, 0, 40);
#ifdef __AMIGA__
    centre(24, "ESC: TITLE", 0, 40);
#endif
#ifdef QUIT_ROOMS
    centre(24, QUIT_HINT, 0, 40);
#endif
    gfx_show();
    sel = 0;
    for (;;) {
        for (i = 0; i < n; ++i)
            gfx_text(ROOM_ROW(i), ROOM_MARK_COL, i == sel ? ">" : " ", 0);
        prev_dir = inp_dir;
#ifdef __AMIGA__
        frame_wait(); input_poll(); input_take();
        if (ev_key == KEY_ESC || ev_key == KEY_SETUP) {
            net_close();
            return 0;
        }
        if (ev_key == 'M') snd_toggle_mute();
#else
        tick();
#endif
#if defined(__H89__) || defined(QUIT_ROOMS)
        if (ev_key == KEY_ESC) {
            net_close();
#ifdef QUIT_ROOMS
            plat_quit();
#else
            return 0;                   /* back to the title, where ESC quits */
#endif
        }
#endif
        net_poll();
        if (pressed(IN_UP) && sel) {
            --sel;
            snd_play(SND_SELECT);
        }
        if (pressed(IN_DOWN) && sel + 1 < n) {
            ++sel;
            snd_play(SND_SELECT);
        }
        if (ev_btn || ev_key == KEY_RETURN)
            break;
    }
    memcpy(srv_table, tables[sel], TABLE_LEN);
    srv_table[TABLE_LEN] = 0;
    return 1;
#endif
}
#endif
