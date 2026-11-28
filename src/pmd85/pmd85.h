/*
 * pmd85.h -- the Tesla PMD 85's own (src/pmd85): video RAM, the frame
 * clock (timer.asm), the beeper (beep.asm), the drawing core (gfxa.asm)
 * and the keyboard and Becker port (pmdio.asm).
 *
 * Video RAM is 0xC000-0xFFFF: 256 lines of 64 bytes, the first 48 shown. A
 * byte is six dots, bit 0 the leftmost, and an attribute in bits 6-7 (on a
 * mono monitor 00 full, 01 half bright, 10 blinking). The game's screen is
 * a window of 40 bytes by 200 lines (25 rows of 8), centred: the Atari's
 * 40 columns, a byte a column.
 */
#ifndef PMD85_H
#define PMD85_H

#include <stdint.h>

#define PMD_VRAM  ((uint8_t *)0xC000)
#define PMD_XB    4             /* the window's first byte, */
#define PMD_YT    28            /* its first line */
/* line y of the window, at its byte 0 */
#define PMD_LINE(y) (PMD_VRAM + PMD_XB + ((uint16_t)(uint8_t)((y) + PMD_YT) << 6))

#define PMD_FULL  0x00          /* attributes */
#define PMD_HALF  0x40

/* timer.asm (from the Fuji Battleship port): a 50 Hz frame count from the
 * 8253, or with PMD85_SOFT_TIMER from busy waits alone */
void pmd_timer_init(void);
void pmd_tick(void);
void pmd_wait_frame(void);
extern uint16_t pmd_frames;

/* beep.asm (from the Fuji Battleship port): blocking square waves and noise */
void pmd_tone(uint16_t half, uint16_t count) __z88dk_callee;
void pmd_noise(uint8_t rate, uint8_t mask, uint16_t count) __z88dk_callee;

/* gfxa.asm: its arguments, then the call */
extern const uint8_t *g_src;
extern uint8_t *g_dst, *g_buf;
extern uint8_t g_w, g_h, g_val;     /* g_blit, g_fill: bytes, lines; g_fill's byte */
extern uint8_t g_attr, g_inv;       /* g_glyph(2), g_sdraw: ORed in; XORed (0x3F: inverse) */
extern uint8_t g_shift, g_two;      /* g_sdraw: the dot it starts on (0-5); a shirt of the other brightness */
extern uint8_t g_x, g_y;            /* g_at: a dot and a line of the window */
void g_blit(void);              /* g_w x g_h bytes from g_src (packed) */
void g_fill(void);              /* g_w x g_h bytes of g_val */
void g_glyph(void);             /* 8 lines of a byte */
void g_glyph2(void);            /* 8 lines, each dot doubled: 2 bytes (g_src, g_dst move on) */
void g_sdraw(void);             /* a bomber frame (16 lines of d0 d1) XORed on; kept at g_buf */
void g_sxor(void);              /* and off again (g_buf 3 bytes a line, 64 apart) */
void g_at(void);                /* g_dst, g_shift for g_x, g_y */

/* pmdio.asm */
uint8_t pmd_kscan(void);        /* the key that went down (column * 5 + bit) or 255 */
extern uint8_t pmd_cols[15], pmd_dir, pmd_btn;      /* held: 1 = down; IN_* bits; SPACE */
uint8_t pmd_dw_in(uint8_t *buf, uint16_t n);        /* 1: they came; 0: timed out */
void pmd_dw_out(const uint8_t *buf, uint16_t n);
uint8_t pmd_ring_in(uint8_t at, uint8_t n);         /* into the link's ring, from at on */
uint8_t map_bomb(const uint8_t *map, uint8_t from);  /* gfxa.asm */
uint8_t nst_cobs(void);
void nst_flush(void);           /* nstrans.c: obuf's frame, sent */         /* nstrans.c's frame decoder, in asm */
extern uint8_t nst_dec[4];      /* its state: dlen, drem, dzero, dbad */

/* Video RAM's hidden columns (48-63 of each line, never shown) hold:
 *   lines 0-47    g_sdraw's shift tables (TBL_PAGE in gfxa.asm)
 *   lines 48-63   the bytes each bomber XORed on, 3 columns each
 *   lines 64-79   the link's ring (RING_PAGE in pmdio.asm) */
#define PMD_TBL_PAGE 0xC0
#define PMD_SV(n)    (PMD_VRAM + 48 * 64 + 48 + 3 * (n))

#endif
