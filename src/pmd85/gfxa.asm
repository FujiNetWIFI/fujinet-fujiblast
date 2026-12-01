; gfxa.asm -- the PMD 85's drawing core (8080 code: z80asm -m8080).
;
; Video RAM is 0xC000-0xFFFF, 64 bytes a line (48 shown): a byte is six
; dots, bit 0 the leftmost, and the attribute in bits 6-7. The routines take
; their arguments in memory (g_*): from the C client this was, where sccz80
; would have pushed each one; the asm client sets them the same way.
;
;   g_blit      g_w x g_h bytes from g_src (packed) to g_dst
;   g_fill      g_w x g_h bytes of g_val at g_dst
;   g_glyph     8 lines from g_src, each (byte ^ g_inv) | g_attr
;   g_glyph2    the same, each dot doubled: 2 bytes a line
;   g_at        g_dst and g_shift for the window's dot g_x, line g_y (the
;               bombers' place: spr.inc draws them)
;
; Each routine calls pmd_tick (timer.asm) at least every few ms: the 8253
; it reads wraps every 32 ms.

    SECTION code_user

    PUBLIC  _g_blit
    PUBLIC  _g_fill
    PUBLIC  _g_glyph
    PUBLIC  _g_glyph2
    PUBLIC  _g_at
    PUBLIC  _g_x
    PUBLIC  _g_y

    PUBLIC  _g_src
    PUBLIC  _g_dst
    PUBLIC  _g_w
    PUBLIC  _g_h
    PUBLIC  _g_val
    PUBLIC  _g_attr
    PUBLIC  _g_inv
    PUBLIC  _g_shift

    EXTERN  pmd_tick

    defc    PMD_XB = 4                  ; the window (equ.inc: WXB, WYT)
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

    SECTION rodata_user

dbl:                                    ; 3 dots -> 6, each twice
    defb    0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F

    SECTION bss_user

_g_src:     defw    0
_g_dst:     defw    0
_g_w:       defb    0
_g_h:       defb    0
_g_val:     defb    0
_g_inv:     defb    0                   ; (g_inv then g_attr: read as a word)
_g_attr:    defb    0
_g_shift:   defb    0
g2_n:       defb    0
_g_x:       defb    0
_g_y:       defb    0
