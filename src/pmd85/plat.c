/*
 * plat.c -- the Tesla PMD 85 (models 1, 2, 2A, 3): start-up, the jiffy
 * clock, randomness.
 *
 * The clock is the 8253's counter 1 read by polling (src/pmd85/timer.asm,
 * from the Fuji Battleship port; PMD85_SOFT_TIMER: busy waits), 50 frames
 * a second; the game counts 60, so every fifth frame counts twice. There
 * is no interrupt: everything that takes long calls pmd_tick, so that the
 * counter's 32 ms wraps are all seen.
 *
 * A pass of the game is drawn (spr_flush) and, when it was quick, waits
 * for the next jiffy. In a busy arena a pass takes 4-6 jiffies (the link's
 * frames alone can take more than one), and the game can't make jiffies of
 * logic up the way the H89 and the CoCo do (a pass with no drawing for
 * each jiffy behind): it would hardly ever draw. Instead play.c steps our
 * bomber, and runs its other clocks, by the jiffies each pass took
 * (PLAT_WALK_ELAPSED), so a pass can take several. MAX_SKIP (0) can still
 * allow that many passes in a row that only catch up; a long stall (an
 * appkey, the link opening) is let go rather than raced after.
 */
#include "plat.h"
#include "gfx.h"
#include "input.h"
#include "sound.h"
#include "pmd85.h"

#define CATCH_UP 20             /* jiffies behind we make up; further, we let go */
#ifndef MAX_SKIP
#define MAX_SKIP 0              /* passes in a row with no drawing, at most */
#endif

uint16_t frame_count;
uint8_t plat_will_draw = 1;     /* (play.c: PLAT_SEATS_WHEN_DRAWN) */
static uint16_t seed = 0x1234, frames_seen, seen;
static uint8_t fifth, skipped;
#if defined TEST_SCENE || defined PMD85_STATS
uint16_t pmd_passes, pmd_draws, pmd_waits;  /* for the rigs (tools/pmd85/) */
#define COUNT(v) (++(v))
#else
#define COUNT(v)
#endif

/* frame_count brought up to the clock */
static void clock(void)
{
    pmd_tick();
    while (frames_seen != pmd_frames) {
        ++frames_seen;
        ++frame_count;
        if (++fifth == 5) {
            fifth = 0;
            ++frame_count;
        }
    }
}

void plat_init(void)
{
    pmd_timer_init();
    frames_seen = pmd_frames;
    gfx_init();
    snd_init();
    input_init();
}

void plat_quit(void)
{
    /* (no QUIT_HINT: the game is left with RESET) */
}

void frame_wait(void)
{
    uint16_t d;
    COUNT(pmd_passes);
    clock();
    d = frame_count - seen;
    if (d > CATCH_UP) {
        seen = frame_count - 1;
        d = 1;
    }
    if (d >= 2 && skipped < MAX_SKIP) {
        ++seen;                 /* behind: a pass with no drawing */
        ++skipped;
    } else if (d >= 2) {
        COUNT(pmd_draws);       /* behind, but it's been too long: drawn, no wait */
        skipped = 0;
        ++seen;
#ifndef PMD85_NODRAW
        spr_flush();
#endif
    } else {
        skipped = 0;
        COUNT(pmd_draws);
#ifndef PMD85_NODRAW            /* (a rig's measure of a pass without drawing) */
        spr_flush();
#endif
        do {
#ifdef PMD85_SOFT_TIMER
            COUNT(pmd_waits);
            pmd_wait_frame();   /* (the soft clock moves only while it waits) */
#endif
            clock();
        } while (frame_count == seen);
        ++seen;
        seed += seen;
    }
    clock();
    /* the next pass is likely drawn if it starts this soon (play.c lays
     * the seats out only then) */
    plat_will_draw = (uint16_t)(frame_count - seen) < 2 || skipped >= MAX_SKIP;
#ifdef PMD85_NODRAW
    plat_will_draw = 0;
#endif
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
