; fujiblst.asm -- FujiBlast for the Tesla PMD 85, in 8080 assembly.
;
; The Bally Astrocade's Z80 client (src/astrocade) transcribed: its logic
; and link, routine for routine and name for name (z88dk-z80asm -m8080
; takes its zmac syntax and makes the 8080's own of jr, djnz, ldir, sbc hl
; and the 16-bit loads), on the PMD 85's own layer: the C client's
; src/pmd85 asm (the 8253 clock, the keyboard and Becker port, the drawing
; core, the beeper) and its art (gen/pmd85/gfxdata.c). The PMD 85's 32K is
; flat: the Astrocade's pages are plain modules here, its mailbox the
; DriveWire link. fujinet-lib opens and closes the socket and does the
; appkeys. Built by src/pmd85asm/build.sh with zcc +pmd85 (its start-up
; sets the stack and calls _main).

        INCLUDE "testcfg.inc"
        INCLUDE "proto.inc"
        INCLUDE "artequ.inc"
        INCLUDE "equ.inc"
        INCLUDE "macros.inc"
        INCLUDE "ram.inc"

        SECTION code_user

        PUBLIC  _main
        EXTERN  _pmd_timer_init
        EXTERN  pmd_tick
        EXTERN  _pmd_frames
        EXTERN  _pmd_kscan
        EXTERN  _pmd_dir
        EXTERN  _pmd_btn
        EXTERN  _pmd_tone
        EXTERN  _pmd_noise
        EXTERN  _g_glyph
        EXTERN  _g_glyph2
        EXTERN  _g_blit
        EXTERN  _g_fill
        EXTERN  _g_val
        EXTERN  _cell_gfx
        EXTERN  _g_sdraw
        EXTERN  _g_sxor
        EXTERN  _g_at
        EXTERN  _g_shift
        EXTERN  _g_x
        EXTERN  _g_y
        EXTERN  _g_buf
        EXTERN  _g_dith
        EXTERN  _spr_gfx
        EXTERN  _tile_gfx
        EXTERN  _tile_anim
        EXTERN  _g_src
        EXTERN  _g_dst
        EXTERN  _g_w
        EXTERN  _g_h
        EXTERN  _g_attr
        EXTERN  _g_inv
        EXTERN  _font_gfx
        EXTERN  _logo_rows
        EXTERN  _logo_line
        EXTERN  dw_byte
        EXTERN  _bus_ready
        EXTERN  _fb_akread
        EXTERN  _fb_akwrite
        EXTERN  _fb_open
        EXTERN  _fb_close
        EXTERN  _fb_akbuf

        INCLUDE "config.inc"

        INCLUDE "core.inc"
        INCLUDE "text.inc"
        INCLUDE "main.inc"
        INCLUDE "menu.inc"
        INCLUDE "room.inc"
        INCLUDE "arena.inc"
        INCLUDE "play.inc"
        INCLUDE "spr.inc"
        INCLUDE "boot.inc"
        INCLUDE "dw.inc"
        INCLUDE "net.inc"
        INCLUDE "sound.inc"
        INCLUDE "saa.inc"
        INCLUDE "saadata.inc"
        INCLUDE "mifmus.inc"
        INCLUDE "colour.inc"
        INCLUDE "colart.inc"
        IF      TESTSC
        INCLUDE "test.inc"
        INCLUDE "canned.inc"
        ENDIF
