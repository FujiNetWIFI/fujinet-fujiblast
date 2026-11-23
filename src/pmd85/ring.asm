; ring.asm -- the C build's link ring and frame decoder (src/pmd85/nstrans.c),
; 8080 code; the asm client (src/pmd85asm) decodes as the Astrocade does and
; has none of this.
;
; The ring is 256 bytes of video RAM's hidden columns (48-63, never shown)
; on lines 64-79: byte i at D030H + (i >> 4) * 64 + (i & 15). pmd_ring_in
; reads the Becker port (pmdio.asm's dw_byte) straight into it; nst_cobs
; takes the bytes out through the COBS decoder into nst_buf, up to a
; frame's end, and checks the frame's Fletcher sum: in C it cost about
; 1000 T-states a byte, a third of the arena's time.

    SECTION code_user

    PUBLIC  _pmd_ring_in
    PUBLIC  _nst_cobs
    PUBLIC  _nst_dec

    EXTERN  _nst_rhead
    EXTERN  _nst_rtail
    EXTERN  _nst_taken
    EXTERN  _nst_buf
    EXTERN  pmd_tick
    EXTERN  dw_byte
    EXTERN  dw_args
    EXTERN  dw_ok
    EXTERN  dw_fail

    defc    RING_PAGE = 0xD0            ; video line 64
    defc    FMAX = 136                  ; nst_buf's size (nstrans.c)

; hl = ring byte a's place. Uses a, c.
ring_at:
    ld      c, a
    rlca
    rlca
    and     3
    add     a, RING_PAGE
    ld      h, a
    ld      a, c
    add     a, a
    add     a, a
    and     0xC0
    ld      l, a
    ld      a, c
    and     15
    or      0x30
    or      l
    ld      l, a
    ret

; uint8_t pmd_ring_in(uint8_t at, uint8_t n): n bytes from the port into
; the ring from at on; 1 all came, 0 timed out
_pmd_ring_in:
    call    dw_args                     ; l = at, e = n
    ld      d, l                        ; d = the byte
    ld      a, e
    or      a
    jp      z, dw_ok
    ld      a, d
    call    ring_at
ri_next:
    call    dw_byte                     ; (keeps de, hl)
    jp      c, dw_fail
    ld      (hl), a
    inc     d
    dec     e
    jp      z, dw_ok
    inc     hl                          ; the next, in its row of 16
    ld      a, d
    and     15
    jp      nz, ri_next
    call    pmd_tick                    ; a new row (and the clock: see timer.asm)
    ld      a, d
    call    ring_at
    jp      ri_next

; uint8_t nst_cobs(void): the ring's bytes (nst_rtail up to nst_rhead) to
; a frame's end (a 0). Returns the frame's length, its sum checked; 255 a
; bad frame (too long, cut short, the sum wrong); 0 when the ring ran dry
; first (the frame so far is kept in nst_dec). A code byte n says n-1 bytes
; follow, then a 0 (unless n is FFh, or the frame ends).
_nst_cobs:
nc_next:
    ld      a, (_nst_rtail)
    ld      b, a
    ld      a, (_nst_rhead)
    cp      b
    jp      z, nc_dry
    ld      a, b
    inc     a
    ld      (_nst_rtail), a
    ld      a, b
    and     15
    jp      z, nc_row
    ld      hl, (nc_at)                 ; the last one's place, and on
    inc     hl
    jp      nc_got
nc_row:
    call    pmd_tick                    ; a new row of 16 (and the clock)
    ld      a, b
    call    ring_at
nc_got:
    ld      (nc_at), hl
    ld      c, (hl)                     ; c = the byte
    ld      hl, _nst_taken
    inc     (hl)
    ld      a, c
    or      a
    jp      z, nc_end
    ld      a, (_nst_dec)               ; dlen
    cp      FMAX - 1
    jp      nc, nc_long
    ld      e, a
    ld      d, 0
    ld      hl, _nst_buf
    add     hl, de                      ; hl = nst_buf + dlen
    ld      a, (_nst_dec + 1)           ; drem
    or      a
    jp      nz, nc_data
    ld      a, (_nst_dec + 2)           ; dzero: the 0 the last code stood for
    or      a
    jp      z, nc_code
    ld      (hl), 0
    inc     e
    ld      a, e
    ld      (_nst_dec), a
nc_code:
    ld      a, c
    dec     a
    ld      (_nst_dec + 1), a           ; drem = c - 1
    ld      a, c
    cp      0xFF                        ; (carry: c < FFh)
    sbc     a, a
    ld      (_nst_dec + 2), a           ; dzero
    jp      nc_next
nc_data:
    dec     a
    ld      (_nst_dec + 1), a
    ld      (hl), c
    inc     e
    ld      a, e
    ld      (_nst_dec), a
    jp      nc_next
nc_long:
    ld      a, 1
    ld      (_nst_dec + 3), a           ; dbad: wait for the next 0
    jp      nc_next

nc_end:                                 ; a 0: the frame's end
    ld      hl, _nst_dec
    ld      b, (hl)                     ; dlen
    ld      (hl), 0
    inc     hl
    ld      c, (hl)                     ; drem
    ld      (hl), 0
    inc     hl
    ld      (hl), 0
    inc     hl
    ld      d, (hl)                     ; dbad
    ld      (hl), 0
    ld      a, b
    or      c
    or      d
    jp      z, nc_next                  ; nothing before it: not a frame
    ld      a, c
    or      d
    jp      nz, nc_bad
    ld      a, b
    sub     3
    jp      c, nc_bad
    inc     a
    ld      b, a                        ; b = the length, less the sum
    ld      c, a
    ld      hl, _nst_buf
    ld      de, 0                       ; d, e = Fletcher's sums, mod 255
nc_sum:
    ld      a, d
    add     a, (hl)
    adc     a, 0                        ; (256 is 1, mod 255)
    cp      0xFF
    jp      nz, nc_s1
    xor     a
nc_s1:
    ld      d, a
    add     a, e
    adc     a, 0
    cp      0xFF
    jp      nz, nc_s2
    xor     a
nc_s2:
    ld      e, a
    inc     hl
    dec     c
    jp      nz, nc_sum
    ld      a, (hl)
    cp      d
    jp      nz, nc_bad
    inc     hl
    ld      a, (hl)
    cp      e
    jp      nz, nc_bad
    ld      l, b
    ld      h, 0
    ret
nc_bad:
    ld      hl, 255
    ret
nc_dry:
    ld      hl, 0
    ret

    SECTION bss_user

_nst_dec:   defs    4                   ; dlen, drem, dzero, dbad
nc_at:      defs    2                   ; the last byte's place in the ring
