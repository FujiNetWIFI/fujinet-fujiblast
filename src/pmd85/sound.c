/*
 * sound.c -- the PMD 85's beeper (src/pmd85/beep.asm, from the Fuji
 * Battleship port): square waves and noise on the speaker line. A sound
 * holds the CPU while it plays, so in the arena the effects are blips of a
 * few ms; the jingles (title, countdown, results) are longer, and come only
 * where the game waits anyway. No music in play. M (input.c) turns it all
 * off and on.
 *
 * A sound is a list of steps: a tone of hz for ms, or (hz under NOISE) the
 * noise at that rate (higher rumbles), loud.
 */
#include "sound.h"
#include "pmd85.h"

/* beep.asm's loops at ~1750 effective cycles a ms (src/pmd85/timer.asm) */
#define HALF_PERIOD_HZ  36458u  /* 1750000 / 48: half-period loops for 1 Hz */
#define TONE_OVERHEAD   8
#define NOISE           50
#define NOISE_STEP      200     /* a noise step's cycles, past its rate's loops */

typedef struct {
    uint16_t hz;
    uint8_t ms;
} Step;

static const Step s_drop[] = { { 220, 8 }, { 0, 0 } };
static const Step s_boom[] = { { 4, 20 }, { 12, 15 }, { 0, 0 } };
static const Step s_pickup[] = { { 1000, 6 }, { 1500, 8 }, { 0, 0 } };
static const Step s_kick[] = { { 150, 8 }, { 0, 0 } };
static const Step s_throw[] = { { 600, 5 }, { 800, 5 }, { 0, 0 } };
static const Step s_fizzle[] = { { 2, 10 }, { 0, 0 } };
static const Step s_die[] = { { 300, 12 }, { 200, 12 }, { 120, 12 }, { 0, 0 } };
static const Step s_beep[] = { { 880, 15 }, { 0, 0 } };
static const Step s_go[] = { { 1320, 30 }, { 0, 0 } };
static const Step s_select[] = { { 1000, 5 }, { 0, 0 } };
static const Step *const effects[SND_COUNT] = {
    s_drop, s_boom, s_pickup, s_kick, s_throw, s_fizzle, s_die, s_beep, s_go, s_select,
};

static const Step m_title[] = { { 523, 90 }, { 659, 90 }, { 784, 90 }, { 1047, 180 }, { 0, 0 } };
static const Step m_round[] = { { 392, 80 }, { 523, 80 }, { 659, 160 }, { 0, 0 } };
static const Step m_win[] = { { 523, 80 }, { 659, 80 }, { 784, 80 }, { 659, 80 }, { 1047, 240 }, { 0, 0 } };
static const Step m_game[] = { { 784, 100 }, { 659, 100 }, { 523, 100 }, { 659, 100 }, { 784, 100 },
                               { 1047, 250 }, { 0, 0 } };
static const Step *const jingles[MUS_COUNT] = { m_title, m_round, m_win, m_game };

static uint8_t muted;

static void play(const Step *s)
{
    uint16_t hz;
    if (muted)
        return;
    for (; s->ms; ++s) {
        hz = s->hz;
        if (hz < NOISE)
            pmd_noise((uint8_t)hz, 1, (uint16_t)s->ms * 1750u / ((uint8_t)hz * 24u + NOISE_STEP));
        else
            pmd_tone(HALF_PERIOD_HZ / hz - TONE_OVERHEAD, (hz / 10) * s->ms / 50);   /* half-periods */
    }
}

void snd_init(void)
{
}

void snd_play(uint8_t id)
{
    play(effects[id]);
}

void snd_music(uint8_t id)
{
    play(jingles[id]);
}

void snd_stop(void)
{
}

void snd_toggle_mute(void)
{
    muted ^= 1;
    if (!muted)
        snd_play(SND_SELECT);
}
