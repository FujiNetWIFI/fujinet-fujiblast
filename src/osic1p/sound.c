/*
 * sound.c -- FujiBlast's sound on the Challenger 1P: the 630 board's tone
 * generator, one square wave of 49152 / N Hz (src/osic1p/osi.h), and no
 * volume. With no 630 there is no sound (the 600's own DAC shares $DF00 with
 * the keyboard, which the game scans every jiffy).
 *
 * One voice for all of it, by turns: an effect, else a jingle, else the
 * round's music (music/play.txt's ch1: its drums and bass, three octaves up:
 * tools/mkmus_osi.py), which keeps its time underneath. The effects and the
 * jingles are the Adam's and MSX's (src/tms9918/tunes.h) on this clock: a
 * fade is a shorter note, noise a divisor drawn at random every jiffy. M
 * cycles all sound, effects only (and the jingles), none.
 *
 * snd_frame runs every jiffy (plat.c's clock).
 */
#include <stdint.h>
#include "sound.h"
#include "osi.h"

#define HZ(freq) ((uint8_t)(49152UL / (freq)))
#define G4 HZ(392)
#define A4 HZ(440)
#define B4 HZ(494)
#define C5 HZ(523)
#define D5 HZ(587)
#define E5 HZ(659)
#define G5 HZ(784)
#define A5 HZ(880)
#define C6 HZ(1047)

/* the codes below a real divisor (tools/mkmus_osi.py's too) */
#define NOISE_HI  1             /* a snare, a fizzle: high up */
#define NOISE_MID 2
#define NOISE_LOW 3             /* a blast: a low rumble */

typedef struct {
    uint8_t div, len;           /* divisor (0 a rest, 1-3 noise), jiffies (0 ends) */
} Tone;
#define END    { 0, 0 }
#define NT(note, len) { note, (len) - 3 }, { 0, 3 }   /* a note, and a gap after */
#define RS(len)  { 0, len }

/* the TMS9918 machines' periods (111861 / Hz) times 49152 / 111861 */
static const Tone s_drop[]   = { { 132, 2 }, { 97, 2 }, { 70, 2 }, END };
static const Tone s_boom[]   = { { NOISE_LOW, 12 }, { NOISE_MID, 3 }, { NOISE_LOW, 9 }, END };
static const Tone s_pickup[] = { { G4, 3 }, { B4, 3 }, { D5, 3 }, { G5, 5 }, END };
static const Tone s_kick[]   = { { 255, 2 }, { 185, 2 }, END };
static const Tone s_throw[]  = { { 62, 2 }, { 79, 2 }, { 105, 2 }, { 158, 2 }, END };
static const Tone s_fizzle[] = { { NOISE_HI, 6 }, { NOISE_MID, 6 }, END };
static const Tone s_die[]    = { { 83, 4 }, { 101, 4 }, { 119, 4 }, { 145, 4 }, { 176, 5 },
                                 { 207, 5 }, { 246, 6 }, { 255, 6 }, END };
static const Tone s_beep[]   = { { A4, 6 }, END };
static const Tone s_go[]     = { { A5, 16 }, END };
static const Tone s_select[] = { { C5, 2 }, END };

static const Tone m_title[] = { NT(G4, 8), NT(C5, 8), NT(E5, 8), NT(G5, 16), NT(E5, 8), NT(G5, 24),
                                RS(8), NT(A5, 8), NT(G5, 8), NT(E5, 8), NT(C6, 32), END };
static const Tone m_round[] = { NT(C5, 6), NT(C5, 6), NT(G5, 18), END };
static const Tone m_win[]   = { NT(E5, 8), NT(G5, 8), NT(C6, 24), RS(4), NT(G5, 8), NT(C6, 32), END };
static const Tone m_game[]  = { NT(C5, 8), NT(E5, 8), NT(G5, 8), NT(C6, 16), NT(A5, 8), NT(C6, 16),
                                NT(G5, 8), NT(E5, 8), NT(G5, 8), NT(C6, 40), END };

static const Tone *const effects[SND_COUNT] = {
    s_drop, s_boom, s_pickup, s_kick, s_throw, s_fizzle, s_die, s_beep, s_go, s_select,
};
static const Tone *const jingles[MUS_COUNT] = { m_title, m_round, m_win, m_game };

extern const uint8_t mus_song[];            /* gen/osic1p/music.c */
extern const uint8_t *const mus_loop, *const mus_end;

static const Tone *fx_p, *jg_p;
static uint8_t fx_left, jg_left;
static const uint8_t *mu_p;
static uint8_t mu_left, mu_code, mu_on;
static uint8_t mode;                        /* 0 all, 1 effects only, 2 none */
static uint8_t shown;                       /* what the 630 plays (0: off) */
static uint8_t lfsr = 0xA5;

/* The divisor out, or the tone off; noise drawn afresh every jiffy. */
static void voice(uint8_t div)
{
    if (div && div <= NOISE_LOW) {
        lfsr = (lfsr >> 1) ^ (-(lfsr & 1) & 0xB8);
        div = div == NOISE_HI ? 16 + (lfsr & 31) : div == NOISE_MID ? 48 + (lfsr & 63) : 128 + (lfsr & 127);
    } else if (div == shown) {
        return;
    }
    shown = div;
    if (!div) {
        TONE_CONTROL = 0;
        return;
    }
    TONE_DIVISOR = div;
    TONE_CONTROL = TONE_ON;
}

void snd_init(void)
{
    TONE_CONTROL = 0;
    fx_p = jg_p = 0;
    mu_on = 0;
    shown = 0;
}

void snd_play(uint8_t sound)
{
    if (!osi_board || mode == 2)
        return;
    fx_p = effects[sound];
    fx_left = fx_p->len;
}

void snd_music(uint8_t tune)
{
    if (!osi_board || mode == 2)
        return;
    jg_p = jingles[tune];
    jg_left = jg_p->len;
}

void snd_stop(void)
{
    fx_p = jg_p = 0;
    mu_on = 0;
    voice(0);
}

void snd_loop(uint8_t play)
{
    mu_on = play && osi_board;
    mu_p = mus_song;
    mu_left = 0;
}

void snd_toggle_mute(void)
{
    if (++mode > 2)
        mode = 0;
    if (mode == 2)
        fx_p = jg_p = 0;
}

void snd_frame(void)
{
    uint8_t div = 0;
    if (!osi_board)
        return;
    if (mu_on) {                            /* (the music keeps its time) */
        if (!mu_left) {
            if (mu_p >= mus_end)
                mu_p = mus_loop;
            mu_code = *mu_p++;
            mu_left = *mu_p++;
        }
        --mu_left;
        if (!mode)
            div = mu_code;
    }
    if (jg_p) {
        if (!jg_left) {
            if (!(jg_left = (++jg_p)->len))
                jg_p = 0;
        }
        if (jg_p) {
            --jg_left;
            div = jg_p->div;
        }
    }
    if (fx_p) {
        if (!fx_left) {
            if (!(fx_left = (++fx_p)->len))
                fx_p = 0;
        }
        if (fx_p) {
            --fx_left;
            div = fx_p->div;
        }
    }
    voice(div);
}
