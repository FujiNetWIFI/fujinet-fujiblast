/*
 * plat.c -- the Challenger 1P with the FujiNet card: start-up, the frame
 * clock, randomness and quitting.
 *
 * Nothing on a C1P interrupts and its frame can't be read, so the clock is
 * the card's TICK, a free-running millisecond count, counted here in 60ths
 * of a second (3 jiffies to 50 ms). One pass of the game is a jiffy of
 * logic, so a pass that comes after the next jiffy has already come is
 * made up by one that neither waits nor draws (the H89's way): the game
 * keeps real time though the drawing can't keep up with 60 a second. A
 * long stall (a call through fujinet-lib, an appkey) is let go rather than
 * raced after; TICK must be read at least every quarter second, or a lap
 * of it is lost.
 *
 * At start-up: the 630 board (its colour memory keeps a nibble), and the
 * card's settings: CONFIG's screen (its colour) is the card's INFO.
 */
#include <stdint.h>
#include <string.h>
#include "plat.h"
#include "gfx.h"
#include "input.h"
#include "sound.h"
#include "osi.h"
#include "fujinet-fuji.h"

#define CATCH_UP  20            /* jiffies behind we make up; further, we let go */
#define INFO_LEN  6
#define INFO_WAIT 300           /* ms for each byte of the card's INFO */

uint16_t frame_count;
uint8_t osi_color, osi_board;
uint8_t plat_will_draw = 1;     /* (play.c: PLAT_SEATS_WHEN_DRAWN) */
uint16_t osi_passes, osi_skip, osi_drawn;  /* for a rig: passes, made up, drawn */
uint8_t osi_stall;              /* most jiffies one pass took (a rig clears it) */

static uint8_t tick_last;
static uint16_t ms_total;
static uint8_t ms_part;         /* ms * 3 toward the next jiffy, 0-49 */
static uint16_t seed = 0x1234;

/* The card's TICK into ms_total and frame_count. */
static void clock_run(void)
{
    static uint8_t now, d;
    now = PIPE_TICK;
    d = now - tick_last;
    if (!d)
        return;
    tick_last = now;
    ms_total += d;
    /* d * 3 / 50 jiffies, the rest kept (d is a few ms at a time) */
    while (d >= 17) {
        d -= 17;
        ms_part += 51;
        ++frame_count;
        snd_frame();
        ms_part -= 50;
    }
    ms_part += d * 3;
    while (ms_part >= 50) {
        ms_part -= 50;
        ++frame_count;
        snd_frame();
    }
}

uint16_t osi_ms(void)
{
    clock_run();
    return ms_total;
}

/* A 630 board's colour memory keeps 4 bits; with none, nothing is there. */
static uint8_t probe_630(void)
{
    static uint8_t old, low, high;
    old = OSI_CRAM[0];
    OSI_CRAM[0] = 0x05;
    low = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = 0x0A;
    high = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = old;
    return low == 0x05 && high == 0x0A;
}

/* CONFIG's screen setting, from the card's INFO ('C' '1', then four
 * settings, the last the screen); 0 when no card answers. */
static uint8_t card_prefs(void)
{
    static uint8_t info[INFO_LEN], i, last;
    static uint16_t waited;
    PIPE_CONTROL = CTL_FLUSH;
    PIPE_CONTROL = CTL_INFO;
    for (i = 0; i < INFO_LEN; ++i) {
        for (waited = 0; !(PIPE_STATUS & ST_AVAIL); ) {
            last = PIPE_TICK;
            while (PIPE_TICK == last && !(PIPE_STATUS & ST_AVAIL))
                ;
            if (++waited > INFO_WAIT)
                return 0;
        }
        info[i] = PIPE_GETC;
    }
    if (info[0] != 'C' || info[1] != '1')
        return 0;
    return info[5];
}

/* LOWBSS ($0200-$0FFF, below the program: fujiblst.cfg) is not in the file
 * and not cleared by cc65's start-up: the shared modules' variables there
 * (the Makefile's --bss-name) start at 0 as BSS's do. */
extern uint8_t _LOWBSS_RUN__[], _LOWBSS_SIZE__[];

void plat_init(void)
{
    memset(_LOWBSS_RUN__, 0, (uint16_t)_LOWBSS_SIZE__);
    tick_last = PIPE_TICK;
    osi_board = probe_630();
    osi_color = osi_board && (card_prefs() & PREF_COLOR);
    OSI_VCTRL = VCTRL_LAYOUT | (osi_color ? VCTRL_CLR : 0);
    seed ^= PIPE_TICK;
    snd_init();
    gfx_init();
    input_init();
}

/* There is no lobby on the C1P: the card puts CONFIG back as drive A and the
 * ROM starts over, to its D/C/W/M prompt, whose D boots CONFIG. */
void plat_quit(void)
{
    snd_stop();
    TONE_CONTROL = 0;
    OSI_VCTRL = 0;
    memset(OSI_VRAM, ' ', 0x400);
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    __asm__("jmp $FF00");
}

void frame_wait(void)
{
    static uint16_t seen, d, scanned;
    clock_run();
    d = frame_count - seen;
    ++osi_passes;
    if (d > CATCH_UP) {
        seen = frame_count - 1;
        d = 1;
    }
    if (d >= 2) {
        ++seen;                 /* behind: a pass with no drawing */
        ++osi_skip;
    } else {
        ++osi_drawn;
        gfx_sync();
        while (frame_count == seen)
            clock_run();
        d = frame_count - seen;
        if (d > osi_stall && d < 256)
            osi_stall = (uint8_t)d;
        ++seen;
        seed += seen;
    }
    /* the keys once a jiffy: made-up passes come closer together than a
     * key's bounce */
    if (frame_count != scanned) {
        scanned = frame_count;
        kb_scan();
    }
    /* the next pass is likely drawn if it starts this soon (play.c lays
     * the seats out only then) */
    plat_will_draw = (uint16_t)(frame_count - seen) < 2;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
