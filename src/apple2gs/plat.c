/*
 * plat.c -- the Apple IIgs's start-up, clock and way out (src/apple2/
 * plat.c's counterpart: FUJIBLGS is the second program on the Apple II's
 * disk, which the loader picks on a IIgs).
 *
 * The game's loop is one pass a jiffy (src/main.c). frame_wait draws as a
 * blank begins; when the game is behind the clock it returns at once and
 * the pass is logic only. A long stall (a SmartPort call, an appkey) is let
 * go rather than raced after; jiffies lost in one are put back from the
 * server's round timer (clock_check).
 */
#include <apple2.h>
#include <stdlib.h>
#include "plat.h"
#include "gfx.h"
#include "input.h"
#include "sound.h"
#include "game.h"
#include "gs.h"
#include "fujinet-fuji.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#define MAX_SKIP 6              /* passes without drawing, at most, when behind */

uint8_t plat_drew;                      /* this pass drew (input.c reads the stick then) */
uint8_t plat_will_draw = 1;             /* (play.c: PLAT_SEATS_WHEN_DRAWN) */
const char *quit_hint = "ESC: LOBBY";
static uint16_t seed = 0x1234;

/* gslow.s, gfx.c */
void clk_init(void);
uint8_t vbl_pal(void);
void frame_tick(void);
uint8_t __fastcall__ mli(uint8_t cmd, void *parms);
extern uint8_t clk_pal;
void gfx_render(void);

#define DEVCNT   (*(volatile uint8_t *)0xBF31)
#define DEVLST   ((volatile uint8_t *)0xBF32)
#define DEVADR32 (*(volatile uint16_t *)0xBF26)      /* slot 3, drive 2 */
#define NODEV    (*(volatile uint16_t *)0xBF10)

/* ---- start-up, once: a constructor (before main, before BSS is cleared
 * and the language card's code copied: nothing here may write BSS), in
 * the ONCE segment, which BSS takes over after. ----------------------- */
#pragma code-name (push, "ONCE")
#pragma static-locals (push, off)

/* /RAM lives in bank 1, where the screen and the engine are: unplug it
 * (ProDOS TN #8). */
static void ram_off(void)
{
    uint8_t i, j;
    if (DEVADR32 == NODEV)
        return;
    for (i = DEVCNT + 1; i--;) {
        if ((DEVLST[i] & 0xF0) == 0xB0) {
            for (j = i; j < DEVCNT; ++j)
                DEVLST[j] = DEVLST[j + 1];
            DEVLST[DEVCNT] = 0;
            --DEVCNT;
            DEVADR32 = NODEV;
            return;
        }
    }
}

void plat_boot(void)
{
    ram_off();
    *(volatile uint8_t *)0xC000 = 0;    /* 80STORE off: main memory's own pages */
    *(volatile uint8_t *)0xC054 = 0;
}

#pragma static-locals (pop)
#pragma code-name (pop)

void plat_init(void)
{
    if (gs_booted() == 1)
        quit_hint = "ESC: QUIT";
    clk_pal = vbl_pal();
    clk_init();
    gs_setup();
    snd_init();
    input_init();
    gfx_init();
}

/* To the lobby, by a cold start; to the Finder, if we came from it. */
void plat_quit(void)
{
    snd_stop();
    gs_off();
    if (gs_booted() == 1)
        exit(0);
    fuji_set_boot_mode(FUJI_BOOT_MODE_LOBBY);
    __asm__("bit $C082");               /* ROM in */
    __asm__("dec $03F4");               /* spoil the power-up byte: a cold start */
    __asm__("jmp ($FFFC)");
}

/* src/apple2/plat.c's: each second the server's round timer ticks, the
 * jiffies counted since are set against 60, and what is missing goes back
 * on the clock, one a pass. */
static uint8_t tm_last = 0xFF;
static uint16_t tm_at;
static int8_t drift;

static void clock_check(void)
{
    uint8_t t = st[OFF_TIMER];
    int16_t d;
    if (t != tm_last) {
        if ((uint8_t)(tm_last - t) == 1) {
            d = drift + 60 - (int16_t)(frame_count - tm_at);
            drift = d > 90 ? 90 : d < -90 ? -90 : (int8_t)d;
        }
        tm_last = t;
        tm_at = frame_count;
    }
    if (drift > 0) {
        ++frame_count;
        --drift;
    }
}

void frame_wait(void)
{
    static uint16_t seen;
    static uint8_t skipped;     /* passes since the last that drew */
    uint16_t d;
    frame_tick();
    clock_check();
    d = frame_count - seen;
    if (d > CATCH_UP) {
        seen = frame_count - 1;
        d = 1;
    }
    seed += frame_count;
    if (d >= 2 && skipped < MAX_SKIP) {
        ++skipped;
        ++seen;                 /* behind: a pass with no drawing */
        plat_drew = 0;
    } else {
        skipped = 0;
        while (frame_count == seen)
            frame_tick();
        ++seen;
        gfx_render();
        plat_drew = 1;
    }
    /* the next pass is likely drawn if it starts this soon */
    plat_will_draw = (uint16_t)(frame_count - seen) < 2 || skipped >= MAX_SKIP;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
