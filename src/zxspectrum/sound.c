/*
 * sound.c -- the ZX Spectrum's sound (sound.h): what plays, and when;
 * zxsnd.asm plays it, a jiffy at a time in the frame interrupt. An AY (every
 * 128K, +2, +2A, +3, or a 48K's interface) has the effects, the jingles and
 * the round's music, as the SMS's PSG does (src/sms/sound.c); a bare 48K
 * has the effects only, as beeper bits.
 *
 * The voices change only with zs_lock set (zxsnd.asm then plays nothing new
 * that jiffy): no DI, which over the interrupt would cost the engine a frame.
 */
#ifdef __SPECTRUM__

#include "sound.h"
#include "zx.h"
#include "tunes.h"

extern const Note *zs_vp[2];            /* zxsnd.asm's: the voices, the music */
extern uint8_t zs_vf[2];
extern const uint8_t *zs_mp[2];
extern uint8_t zs_ml[2];
extern uint8_t zs_ay, zs_lock, zs_border;
void zs_quiet(void);
uint8_t zs_detect(void);
extern const uint8_t m_loop1[], m_loop2[];      /* gen/zxspectrum/music.asm */

static uint8_t muted;                   /* 0 all; 2 the effects (no music); 3 none */

void snd_init(void)
{
    zs_border = (*(volatile uint8_t *)0x5C48 >> 3) & 7;        /* BORDCR's */
    zs_ay = zs_detect();
    zs_lock = 1;
    zs_quiet();
    zs_lock = 0;
}

void snd_play(uint8_t id)
{
    if (muted & 1)
        return;
    zs_lock = 1;
    zs_vp[1] = fx[id];
    zs_vf[1] = 1;
    zs_lock = 0;
}

/* the loop's slots off and quiet (zs_lock set) */
static void music_off(void)
{
    zs_mp[0] = zs_mp[1] = 0;
    zs_quiet();
}

void snd_music(uint8_t id)
{
    if ((muted & 1) || !zs_ay)
        return;
    zs_lock = 1;
    music_off();                        /* the jingle has channel A */
    zs_vp[0] = mus[id];
    zs_vf[0] = 1;
    zs_lock = 0;
}

/* The round's music, both slots from the top on the same jiffy; or off.
 * Already playing, it plays on. A jingle ends. */
void snd_loop(uint8_t on)
{
    if (on && zs_mp[0] && !zs_vp[0])
        return;
    if (muted || !zs_ay)
        on = 0;
    zs_lock = 1;
    zs_vp[0] = 0;
    music_off();
    if (on) {
        zs_ml[0] = zs_ml[1] = 1;
        zs_mp[0] = m_loop1;
        zs_mp[1] = m_loop2;
    }
    zs_lock = 0;
}

void snd_stop(void)
{
    zs_lock = 1;
    zs_vp[0] = zs_vp[1] = 0;
    music_off();
    zs_lock = 0;
}

/* all, the effects (no music), none */
void snd_toggle_mute(void)
{
    muted = muted == 0 ? 2 : muted == 2 ? 3 : 0;
    if (muted == 3)
        snd_stop();
    else if (muted)
        snd_loop(0);
}

#endif
