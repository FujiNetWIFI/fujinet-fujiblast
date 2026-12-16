/*
 * plat.c -- the ZX Spectrum with the FujiNet card: start-up, the 60 Hz clock
 * and quitting.
 *
 * Start-up: the tape's FAR pages (tools/zx/mktap.py) into the card's RAM
 * (zxboot.asm), while the Spectrum's ROM is still in; then the NIRVANA+
 * engine, with the timing of the model the card found.
 *
 * The clock is the engine's frame interrupt (isr.asm calls zx_frame_hook),
 * counting 60ths of a second: the Spectrum's frame is 50 Hz, so every fifth
 * counts twice (and steps the sound twice), as on a PAL Master System.
 *
 * Under the engine the game has about 13.5K T-states a frame, and a pass of
 * its logic costs most of that: a pass a jiffy, as the other platforms run,
 * would leave nothing to draw with. So a pass stands for the jiffies since
 * the last (plat_steps, play.c's PLAT_STEPS: the walking stepped that many
 * times), and every pass is drawn: about 25 a second, 2 or 3 jiffies each.
 */
#ifdef __SPECTRUM__

#include <string.h>
#include <arch/z80.h>
#include "plat.h"
#include "gfx.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "zx.h"
#include "fujinet-zxspectrum.h"

#ifndef ZX_FAR_PAGES
#define ZX_FAR_PAGES 0                  /* the Makefile says how many the tape has */
#endif
#define STEPS_MAX 8                     /* jiffies a pass stands for, at most (a stall: let go): the game keeps time down to 7.5 passes a second */

uint16_t frame_count;
uint8_t zx_model;
uint16_t zx_passes, zx_late;            /* for a profile: frame_wait calls; ones STEPS_MAX cut */
uint8_t plat_steps = 1;                 /* (play.c: PLAT_STEPS) */
static uint8_t hz50 = 5;
static uint16_t seed = 0x1234;

/* the engine's interrupt, at the bottom of the picture (all registers free) */
void zx_frame_hook(void)
{
    if (!--hz50) {
        hz50 = 5;
        ++frame_count;                  /* the fifth 50th: two 60ths */
        snd_frame();
    }
    ++frame_count;
    snd_frame();
}

/* The tape's FAR pages, each a block of 4K, through the screen (its
 * attributes black: nothing shows) into the card's RAM. Without them the game
 * can't run: a red border, and nothing more. */
static void boot_pages(void)
{
    uint8_t i;
    memset((void *)0x5800, 0, 768);
    for (i = 0; i < ZX_FAR_PAGES; ++i) {
        if (!zx_load_block((void *)0x4000, 4096)) {
            z80_outp(0xFE, 2);
            for (;;)
                ;
        }
        zx_card_put(ZX_FAR_PAGE0 + i, (void *)0x4000);
    }
}

void plat_init(void)
{
    boot_pages();
    zx_model = fuji_zx_model();
    gfx_init();
    snd_init();
    input_init();
    nv_start(zx_model == FUJI_ZX_MODEL_48K ? NV_T48 : zx_model == FUJI_ZX_MODEL_PLUS3 ? NV_TP3 : NV_T128);
    gfx_begin();
}

/* Back to the card's CONFIG, having said goodbye to the server. If the card
 * won't, there is nowhere to go. */
void plat_quit(void)
{
    nst_close();
    snd_stop();
    fuji_zx_reset(FUJI_ZX_RESET_CONFIG);
    gfx_begin();
    gfx_row(10, ROW_BIG, PAL_MENU);
    gfx_text(10, 0, "GOODBYE!", 0);
    gfx_text(13, 4, "YOU CAN TURN THE SPECTRUM OFF", 0);
    gfx_show();
    for (;;)
        frame_wait();
}

void frame_wait(void)
{
    static uint16_t seen;
    uint16_t now;
    ++zx_passes;
    while ((now = *(volatile uint16_t *)&frame_count) == seen)
        ;
    now -= seen;
    seen += now;
    if (now > STEPS_MAX) {
        now = STEPS_MAX;
        ++zx_late;
    }
    plat_steps = (uint8_t)now;
    seed += seen;
    spr_flush();
}

uint8_t plat_rand(void)
{
    /* xorshift, stirred by the frame count */
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}

#endif
