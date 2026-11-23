; gfxa.asm -- the PMD 85's drawing core (8080 code: z80asm -m8080).
;
; Video RAM is 0xC000-0xFFFF, 64 bytes a line (48 shown): a byte is six
; dots, bit 0 the leftmost, and the attribute in bits 6-7. The routines take
; their arguments in memory (g_*, set by src/pmd85/gfx.c): sccz80 would
; push each one, and the 8080 has no index registers to fetch them with.
;
;   g_blit      g_w x g_h bytes from g_src (packed) to g_dst
;   g_fill      g_w x g_h bytes of g_val at g_dst
;   g_glyph     8 lines from g_src, each (byte ^ g_inv) | g_attr
;   g_glyph2    the same, each dot doubled: 2 bytes a line
;   g_at        g_dst and g_shift for the window's dot g_x, line g_y
;   g_sdraw     a bomber: g_src's 16 lines of d0 d1 (its lit dots), shifted
;               g_shift dots (0-5) right, XORed in at g_dst with g_attr on
;               the bytes it touches (checkered with g_dith); the bytes
;               XORed are kept at g_buf (3 a line, 64 bytes apart)
;   g_sxor      g_buf XORed in at g_dst again: the bomber off
;
; g_sdraw shifts through tables in video RAM's hidden columns (48-63 of
; each line, never shown), filled by gfx.c: for shift s, page TBL_PAGE + 2s
; holds the low 6 bits of v << s and the next page the rest, each at v's
; place in the page's hidden columns, (v >> 4) * 64 + 48 + (v & 15). The
; bombers' art (tools/mkgfx_pmd85.py) is stored as those places, so a
; lookup is one load, the page set once a bomber.
;
; Each routine calls pmd_tick (src/pmd85/timer.asm) at least every few ms:
; the 8253 it reads wraps every 32 ms.

    SECTION code_user

    PUBLIC  _g_blit
    PUBLIC  _g_fill
    PUBLIC  _g_glyph
    PUBLIC  _g_glyph2
    PUBLIC  _g_sxor
    PUBLIC  _g_sdraw
    PUBLIC  _map_next
    PUBLIC  _map_bomb
    PUBLIC  _g_at
    PUBLIC  _g_x
    PUBLIC  _g_y

    PUBLIC  _g_src
    PUBLIC  _g_dst
    PUBLIC  _g_buf
    PUBLIC  _g_w
    PUBLIC  _g_h
    PUBLIC  _g_val
    PUBLIC  _g_attr
    PUBLIC  _g_inv
    PUBLIC  _g_shift
    PUBLIC  _g_dith

    EXTERN  pmd_tick

    defc    TILES = 143                 ; src/proto.h
    defc    TBL_PAGE = 0xC0             ; gfx.c: video lines 0-47
    defc    PMD_XB = 4                  ; pmd85.h: the window
    defc    PMD_YT = 28

; void g_blit(void)
_g_blit:
    ld      hl, (_g_src)
    ex      de, hl                      ; de = source
    ld      hl, (_g_dst)
    ld      a, (_g_h)
    ld      c, a
blit_line:
    push    hl
    ld      a, (_g_w)
    ld      b, a
blit_byte:
    ld      a, (de)
    ld      (hl), a
    inc     de
    inc     hl
    dec     b
    jp      nz, blit_byte
    pop     hl
    push    de
    ld      de, 64
    add     hl, de
    pop     de
    ld      a, c
    and     7
    call    z, pmd_tick
    dec     c
    jp      nz, blit_line
    jp      pmd_tick

; void g_fill(void)
_g_fill:
    ld      hl, (_g_dst)
    ld      de, 64
    ld      a, (_g_h)
    ld      c, a
fill_line:
    push    hl
    ld      a, (_g_w)
    ld      b, a
    ld      a, (_g_val)
fill_byte:
    ld      (hl), a
    inc     hl
    dec     b
    jp      nz, fill_byte
    pop     hl
    add     hl, de
    ld      a, c
    and     7
    call    z, pmd_tick
    dec     c
    jp      nz, fill_line
    ret

; void g_glyph(void)
_g_glyph:
    ld      hl, (_g_src)
    ex      de, hl
    ld      hl, (_g_inv)                ; l = g_inv, h = g_attr (they follow)
    ld      b, l
    ld      c, h
    ld      hl, (_g_dst)
    ld      a, 8
glyph_line:
    push    af
    ld      a, (de)
    xor     b
    or      c
    ld      (hl), a
    inc     de
    push    de
    ld      de, 64
    add     hl, de
    pop     de
    pop     af
    dec     a
    jp      nz, glyph_line
    ret

; void g_glyph2(void): g_src and g_dst move on
_g_glyph2:
    ld      a, 8
    ld      (g2_n), a
g2_line:
    ld      hl, (_g_src)
    ld      a, (hl)
    inc     hl
    ld      (_g_src), hl
    ld      c, a                        ; the glyph's line
    and     7
    ld      e, a
    ld      d, 0
    ld      hl, dbl
    add     hl, de
    ld      b, (hl)                     ; its left 3 dots, doubled
    ld      a, c
    rrca
    rrca
    rrca
    and     7
    ld      e, a
    ld      hl, dbl
    add     hl, de
    ld      c, (hl)                     ; its right 3
    ld      hl, (_g_inv)
    ex      de, hl                      ; e = g_inv, d = g_attr
    ld      hl, (_g_dst)
    ld      a, b
    xor     e
    or      d
    ld      (hl), a
    inc     hl
    ld      a, c
    xor     e
    or      d
    ld      (hl), a
    ld      de, 63
    add     hl, de
    ld      (_g_dst), hl
    ld      hl, g2_n
    dec     (hl)
    jp      nz, g2_line
    ret

; void g_sxor(void): g_buf's 3 bytes a line, 16 lines, XORed into g_dst
; (both 64 bytes a line: g_buf is in the hidden columns, gfx.c): a bomber
; g_sdraw drew comes off again
_g_sxor:
    ld      hl, (_g_buf)
    ex      de, hl
    ld      hl, (_g_dst)
    ld      bc, 62
    ld      a, 16
sxor_line:
    push    af
    ld      a, (de)
    xor     (hl)
    ld      (hl), a
    inc     hl
    inc     de
    ld      a, (de)
    xor     (hl)
    ld      (hl), a
    inc     hl
    inc     de
    ld      a, (de)
    xor     (hl)
    ld      (hl), a
    add     hl, bc
    ex      de, hl
    add     hl, bc
    ex      de, hl
    pop     af
    dec     a
    jp      nz, sxor_line
    ret

; void g_sdraw(void): the operands marked (*) are set here first
_g_sdraw:
    ld      a, (_g_shift)
    add     a, a
    add     a, TBL_PAGE
    ld      (sd_pg + 1), a              ; the shift's low-bits table
    ld      a, (_g_attr)
    ld      (sd_at0 + 1), a
    ld      (sd_at1 + 1), a
    ld      (sd_at2 + 1), a
    ld      a, (_g_dith)
    or      a
    ld      a, 0x3F
    jp      z, sd_solid
    ld      a, (_g_dst)                 ; bit 6: the line's parity
    and     0x40
    ld      a, 0x15
    jp      z, sd_even
    ld      a, 0x2A
sd_even:
    ld      (sd_pat), a
    ld      a, 0x3F                     ; the pattern flips every line
    jp      sd_go
sd_solid:
    ld      (sd_pat), a
    xor     a
sd_go:
    ld      (sd_px), a
    ld      a, 16
    ld      (sd_n), a
    ld      hl, (_g_src)
    ld      (sd_src), hl
    ld      hl, (_g_buf)
    ld      (sd_buf), hl
    ld      hl, (_g_dst)
    ld      (sd_dst), hl

sd_line:
    ld      hl, (sd_src)
    ex      de, hl                      ; de = the frame's line
sd_pg:
    ld      h, 0                        ; (*) the low bits' table; the high bits' is the next page
    ld      a, (de)                     ; d0
    inc     de
    ld      l, a
    ld      b, (hl)                     ; D0
    inc     h
    ld      c, (hl)                     ; d0's carry into byte 1
    dec     h
    ld      a, (de)                     ; d1
    inc     de
    ld      l, a
    ld      a, (hl)
    or      c
    ld      c, a                        ; D1
    inc     h
    ld      a, (hl)                     ; D2
    ex      de, hl
    ld      (sd_src), hl
    ld      e, a                        ; b, c, e = D0, D1, D2

    ld      a, (sd_pat)
    ld      d, a                        ; d = this line's dots (checkered or all)
    ld      hl, (sd_buf)
    ld      a, b                        ; byte 0
    and     d
    jp      z, sd_z0
sd_at0:
    or      0                           ; (*) g_attr
sd_z0:
    ld      b, a
    ld      (hl), a                     ; kept, to come off with
    inc     hl
    ld      a, c                        ; byte 1
    and     d
    jp      z, sd_z1
sd_at1:
    or      0                           ; (*)
sd_z1:
    ld      c, a
    ld      (hl), a
    inc     hl
    ld      a, e                        ; byte 2
    and     d
    jp      z, sd_z2
sd_at2:
    or      0                           ; (*)
sd_z2:
    ld      e, a
    ld      (hl), a
    ld      a, 62
    add     a, l
    ld      l, a
    jp      nc, sd_bufok
    inc     h
sd_bufok:
    ld      (sd_buf), hl

    ld      hl, (sd_dst)
    ld      a, b
    xor     (hl)
    ld      (hl), a
    inc     hl
    ld      a, c
    xor     (hl)
    ld      (hl), a
    inc     hl
    ld      a, e
    xor     (hl)
    ld      (hl), a
    ld      de, 62
    add     hl, de
    ld      (sd_dst), hl
    ld      a, (sd_px)
    ld      b, a
    ld      a, (sd_pat)
    xor     b
    ld      (sd_pat), a
    ld      hl, sd_n
    dec     (hl)
    jp      nz, sd_line
    jp      pmd_tick

; void g_at(void): g_dst and g_shift for window dot g_x, line g_y
_g_at:
    ld      a, (_g_y)
    add     a, PMD_YT
    ld      l, a
    ld      h, 0
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl                      ; the line * 64
    ld      de, 0xC000 + PMD_XB
    add     hl, de
    ld      a, (_g_x)
    ld      c, 0                        ; c = x / 6, a = x % 6: 192, 96, 48 ... 6,
    cp      192                         ; each taken at most once
    jp      c, at_96
    sub     192
    ld      c, 32
at_96:
    cp      96
    jp      c, at_48
    sub     96
    ld      b, a
    ld      a, c
    add     a, 16
    ld      c, a
    ld      a, b
at_48:
    cp      48
    jp      c, at_24
    sub     48
    ld      b, a
    ld      a, c
    add     a, 8
    ld      c, a
    ld      a, b
at_24:
    cp      24
    jp      c, at_12
    sub     24
    inc     c
    inc     c
    inc     c
    inc     c
at_12:
    cp      12
    jp      c, at_6
    sub     12
    inc     c
    inc     c
at_6:
    cp      6
    jp      c, at_done
    sub     6
    inc     c
at_done:
    ld      (_g_shift), a
    ld      e, c
    ld      d, 0
    add     hl, de
    ld      (_g_dst), hl
    ret

; uint8_t map_next(const uint8_t *map, const uint8_t *drawn, uint8_t from)
; The first tile from `from` on whose map and drawn differ, or TILES.
_map_next:
    ld      hl, 2
    add     hl, sp
    ld      c, (hl)                     ; from
    inc     hl
    inc     hl
    ld      e, (hl)
    inc     hl
    ld      d, (hl)                     ; drawn
    inc     hl
    ld      a, (hl)
    inc     hl
    ld      h, (hl)
    ld      l, a                        ; map
    ld      b, 0
    add     hl, bc
    ex      de, hl
    add     hl, bc
    ex      de, hl
    ld      b, c                        ; b = the tile
mn_loop:
    ld      a, b
    cp      TILES
    jp      nc, mn_done
    ld      a, (de)
    cp      (hl)
    jp      nz, mn_done
    inc     hl
    inc     de
    inc     b
    jp      mn_loop
mn_done:
    ld      l, b
    ld      h, 0
    ret

; uint8_t map_bomb(const uint8_t *map, uint8_t from), arguments in
; sccz80's order (from at sp+2, map at sp+4). The first tile from `from` on
; that is a bomb or a dud (src/proto.h: T_BOMB 4, T_DUD 5), or TILES.
_map_bomb:
    ld      hl, 2
    add     hl, sp
    ld      c, (hl)                     ; from
    inc     hl
    inc     hl
    ld      a, (hl)
    inc     hl
    ld      h, (hl)
    ld      l, a                        ; map
    ld      b, 0
    add     hl, bc
    ld      a, TILES
    sub     c
    jp      c, mb_none
    jp      z, mb_none
    ld      b, a                        ; b = tiles left
mb_loop:
    ld      a, (hl)
    and     0xFE
    cp      4
    jp      z, mb_found
    inc     hl
    inc     c
    dec     b
    jp      nz, mb_loop
mb_none:
    ld      hl, TILES
    ret
mb_found:
    ld      l, c
    ld      h, 0
    ret

    SECTION rodata_user

dbl:                                    ; 3 dots -> 6, each twice
    defb    0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F

    SECTION bss_user

_g_src:     defw    0
_g_dst:     defw    0
_g_buf:     defw    0
_g_w:       defb    0
_g_h:       defb    0
_g_val:     defb    0
_g_inv:     defb    0                   ; (g_inv then g_attr: read as a word)
_g_attr:    defb    0
_g_shift:   defb    0
_g_dith:    defb    0
g2_n:       defb    0
sd_src:     defw    0
sd_dst:     defw    0
sd_n:       defb    0
sd_px:      defb    0
sd_pat:     defb    0
_g_x:       defb    0
_g_y:       defb    0
sd_buf:     defw    0
