/*
 * zx.h -- the ZX Spectrum's pieces: the FujiNet card's paging, the NIRVANA+
 * engine (gen/zxspectrum/nirvana.asm), the frame interrupt (isr.asm) and the
 * boot (zxboot.asm).
 *
 * The screen: NIRVANA+ shows rows 1-23 in multicolour (two colours for each
 * 8x2 block); row 0 is plain. Its coordinates: a pixel line is the screen's
 * line + 8 (16 is row 1; 0-15 draw nowhere) and even, a column a character's.
 */
#ifndef ZX_H
#define ZX_H

#include <stdint.h>

/* the card (fujinet-firmware pico/zxspectrum/firmware/include/zx_card.h) */
#define ZX_PORT_PAGE_A  0x283B          /* write: the page in window slot 1 (1000h) */
#define ZX_PORT_PAGE_B  0x293B          /* slot 2 (2000h): fujinet-lib's mailbox */
#define ZX_PORT_CONTROL 0x2A3B          /* write bit 0: the window in; read bit 0: in */
#define ZX_FAR_PAGE0    0xD0            /* card RAM pages D0h-DFh: the FAR code's */
#define ZX_SLOT1        ((uint8_t *)0x1000)

/* ---- the engine (nirvana.asm) ---------------------------------------------- */
#define NV_LIN(row)     (8 + (row) * 8)        /* a character row's first line */
#define NV_TILE         48                     /* a 16x16 tile: 32 bitmap, 16 attribute bytes */
#define NV_WIDE         72                     /* a 24x16 tile: 48 and 24 */
#define NV_SPRITES      6
#define NV_HIDDEN       0                      /* a sprite's line that draws nowhere */

#ifdef __SDCC
#define ZX_FASTCALL __z88dk_fastcall
#else
#define ZX_FASTCALL
#endif

extern uint16_t NIRVANAP_TILE_IMAGES;          /* (the operands of the engine's loads) */
extern uint16_t NIRVANAP_WIDE_IMAGES;
extern uint16_t NIRVANAP_CHAR_TABLE;
#define nv_tiles(a) (NIRVANAP_TILE_IMAGES = (uint16_t)(a))
#define nv_wides(a) (NIRVANAP_WIDE_IMAGES = (uint16_t)(a))
#define nv_chars(a) (NIRVANAP_CHAR_TABLE = (uint16_t)(a) - 256)   /* from code 32 */

/* isr.asm: nv_start's timing. The +2A and +3 take the 128K's start 26 T-states
 * later: in MAME (specpl2a, specpls3) the engine's first writes of each 2-line
 * band (columns 0-3 and 22-23) land a line early with the 128K's, and 13 to 39
 * T-states later all land right (tools/zx/enginetest, check.py). */
#define NV_T128 0
#define NV_T48  1
#define NV_TP3  (2 + 2)
void nv_start(uint8_t timing) ZX_FASTCALL;
void nv_tile(uint8_t tile, uint8_t row, uint8_t col);  /* a 16x16 tile at a character row, column */
void nv_paint(const uint8_t *attrs, uint8_t lin, uint8_t col);     /* a cell's 4 attributes */
void nv_print(uint8_t ch, const uint8_t *attrs, uint8_t lin, uint8_t col);
/* Sprite n (0-5): a 16x16 tile (wide 0) or a 24x16 one (wide 1) at lin, col. */
void nv_sprite(uint8_t n, uint8_t tile, uint8_t lin, uint8_t col, uint8_t wide);
extern volatile uint8_t zx_frames;      /* frames the engine drew (the rig's guard) */
extern volatile uint8_t zx_tick;        /* set by the interrupt, cleared by whoever waits */

/* sound.c: a 60th of the sound, from the frame interrupt */
void snd_frame(void);

/* zxboot.asm */
uint8_t zx_load_block(void *to, uint16_t len);         /* the tape's next block: 1 if loaded */
void zx_card_put(uint8_t page, const void *from);      /* 4K into a page of card RAM */
extern uint8_t zx_slot1;                /* the page in slot 1 */
/* Page (low byte) in slot 1, the window in (high byte 1) or out: what was,
 * the same way, for putting back. A resident routine that reads a FAR page's
 * data maps it, and puts back what was before it returns. */
uint16_t zx_map1(uint16_t want) ZX_FASTCALL;
#define ZX_PAGE_A (ZX_FAR_PAGE0)        /* menus.c, screens.c */
#define ZX_PAGE_B (ZX_FAR_PAGE0 + 1)    /* appkey.c, the logo */
#define ZX_PAGE_C (ZX_FAR_PAGE0 + 2)    /* the sprites' frames shifted (sprite.asm) */

/* sprite.asm */
uint8_t zx_under(uint8_t y, uint8_t c, uint8_t *b);
void zx_restore_box(uint8_t y0, uint8_t c0, uint8_t w0, uint8_t ny, uint8_t nc, uint8_t nw);
void zx_make_bare(uint8_t n, uint8_t f, uint8_t sh, uint8_t ink, uint8_t paper);
void zx_merge(uint8_t n, uint8_t y, uint8_t c, uint8_t w);
void zx_bomber(uint8_t n) ZX_FASTCALL;
void zx_spr_forget(void);
/* dq.asm: a tile drawn in the frame interrupt (lin the engine's line); all
 * drawn */
void zx_dq_tile(uint8_t tile, uint8_t lin, uint8_t col);
void zx_dq_wait(void);
void zx_sprites_over(uint8_t col, uint8_t row);
void zx_anim_step(void);

#endif
