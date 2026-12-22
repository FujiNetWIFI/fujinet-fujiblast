/*
 * osi.h -- the Ohio Scientific Challenger 1P (Superboard II) with the
 * FujiNet card: its memory map, the two screen layouts, and what the files
 * of src/osic1p share among themselves.
 *
 * The 600 board: a 0.983 MHz 6502, the screen's 1K at $D000 (32 x 32
 * characters, or 64 x 16 with $D800 bit 0), the keyboard matrix at $DF00
 * (write a row select, read the columns, active low both ways), $D800
 * (write only: the layout, the 630's colour, the 600's DAC). A 630 board
 * adds a nibble of colour memory a cell at $D400 and a tone generator. The
 * card: 24K of RAM at $2000-$7FFF and its FujiBus pipe at $C200 (GETC/PUTC,
 * STATUS/CONTROL, and TICK, a free-running millisecond count). Nothing on a
 * stock C1P drives an interrupt, and the frame (exactly 60 a second) can't
 * be read: the clock is the card's TICK.
 *
 * OSI_LAYOUT is the screen the program draws for (a build each, the boot
 * track picks one): 24, the stock 24 x 24 a TV shows of the 32 x 32, or 48,
 * the Series II's 48 x 12 of the 64 x 16.
 */
#ifndef OSI_H
#define OSI_H

#include <stdint.h>

#define OSI_VRAM   ((uint8_t *)0xD000)
#define OSI_CRAM   ((uint8_t *)0xD400)
#define OSI_VCTRL  (*(volatile uint8_t *)0xD800)
#define OSI_KBD    (*(volatile uint8_t *)0xDF00)
#define VCTRL_48   0x01
#define VCTRL_CLR  0x02

/* The pipe. Every register is a constant address, read and written by
 * plain LDA and STA: an NMOS 6502's indexed or read-modify-write access also
 * reads, and a read of GETC takes a byte. */
#define PIPE_GETC    (*(volatile uint8_t *)0xC200)
#define PIPE_PUTC    (*(volatile uint8_t *)0xC200)
#define PIPE_STATUS  (*(volatile uint8_t *)0xC201)
#define PIPE_CONTROL (*(volatile uint8_t *)0xC201)
#define PIPE_TICK    (*(volatile uint8_t *)0xC202)
#define ST_AVAIL     0x80
#define ST_TXFULL    0x01
#define CTL_FLUSH    0x08
#define CTL_INFO     0x60       /* the card's settings: 'C' '1', four bytes */
#define PREF_48X12   0x01       /* (the last: CONFIG's screen) */
#define PREF_COLOR   0x02

/* The 630's tone: a square wave of 49152 Hz over the divisor */
#define TONE_DIVISOR (*(volatile uint8_t *)0xF7C0)
#define TONE_CONTROL (*(volatile uint8_t *)0xF7E0)
#define TONE_ON      0x02

#if OSI_LAYOUT == 48
#define SCR_W   48
#define SCR_H   12
#define VFIRST  0x8B            /* the first cell a TV shows */
#define VSTRIDE 64
#define VCTRL_LAYOUT VCTRL_48
#else
#define SCR_W   24
#define SCR_H   24
#define VFIRST  0x85
#define VSTRIDE 32
#define VCTRL_LAYOUT 0
#endif
#define SCR_CELLS (SCR_W * SCR_H)   /* 576 in both */

/* The 630's colours: a nibble a cell, bit 0 inverting it, bits 3-1 its red,
 * green and blue. The 630 draws a cell's background as a dim version of its
 * colour, so only C_PLAIN is white on black. */
#define C_PLAIN   0x00
#define C_INVERT  0x01
#define C_RED     0x02
#define C_GREEN   0x04
#define C_YELLOW  0x06
#define C_BLUE    0x08
#define C_MAGENTA 0x0A
#define C_CYAN    0x0C
#define C_WHITE   0x0E

/* plat.c */
extern uint8_t osi_color;       /* the 630's colour is on */
extern uint8_t osi_board;       /* a 630 is there (its tone) */
extern uint8_t plat_will_draw;
extern uint16_t osi_passes, osi_skip, osi_drawn;    /* for a rig */
extern uint8_t osi_stall;
uint16_t osi_ms(void);          /* the card's milliseconds, widened */

/* kb.s: the matrix */
extern uint8_t kb_rows[8];      /* held, a bit a column (1: down) */
extern uint8_t kb_hits[8];      /* went down since input_take (latched) */
void kb_scan(void);

/* gfx.c: the bombers out to the screen (frame_wait) */
void gfx_sync(void);

/* sound.c: a jiffy of sound (frame_wait) */
void snd_frame(void);

#endif
