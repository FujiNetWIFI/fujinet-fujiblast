/* gs.h -- what the IIgs's assembly gives its C: the engine that draws
 * (engine.s, the 65816 in bank 1), the clock and the switches (gslow.s).
 * The game's C runs in emulation mode in bank 0, as every Apple II's does;
 * gs_call goes over to the engine. */
#ifndef GS_H
#define GS_H

#include <stdint.h>

/* the engine's calls (engine.s's table: twice the number) */
enum {
    GS_INIT = 0, GS_BEGIN = 2, GS_SHOW = 4, GS_FILL = 6, GS_PUT = 8, GS_PUTKEY = 10, GS_CHAR = 12,
    GS_TILE = 14, GS_BOMB = 16, GS_ANIM = 18, GS_FIRE = 20, GS_RENDER = 22
};
void __fastcall__ gs_call(uint8_t what);

/* what goes with a call: the engine's direct page (gs.inc) */
#define GP(at)  (*(uint16_t *)(0x0300 + (at)))
#define gp_x     GP(0x10)               /* bytes (two pixels each) or tiles */
#define gp_y     GP(0x12)
#define gp_w     GP(0x14)
#define gp_h     GP(0x16)
#define gp_src   GP(0x18)
#define gp_ch    GP(0x1A)
#define gp_style GP(0x1C)
#define gp_big   GP(0x1E)
#define gp_shows GP(0x20)
#define gp_set   GP(0x22)
#define gp_phase GP(0x24)
#define gp_drew  GP(0x28)
/* the sprites wanted, four words of each */
#define gp_won   ((uint16_t *)0x0330)
#define gp_wx    ((uint16_t *)0x0338)
#define gp_wy    ((uint16_t *)0x0340)
#define gp_wfr   ((uint16_t *)0x0348)
#define gp_wseat ((uint16_t *)0x0350)
#define gp_wbig  ((uint16_t *)0x0358)

enum { SET_ARENA, SET_TITLE, SET_MENU };

void gs_setup(void);
void gs_on(void);                       /* gslow.s: Super Hi-Res shows, black round it */
void gs_off(void);                      /* ...and the machine as it was, the text screen */
uint8_t gs_booted(void);              /* what the machine started with: 1 GS/OS */

#endif
