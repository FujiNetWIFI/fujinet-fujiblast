; pmdio.asm -- the PMD 85's keyboard matrix and Becker port (8080 code).
;
; Keyboard: write a column (0-14) to port F4h (the system 8255's port A),
; read port F5h (port B): bits 0-4 are that column's keys, bit 5 SHIFT,
; bit 6 STOP, 0 when down. pmd_kscan reads all 15 at once, so that held
; keys can be read together (an arrow and fire), and finds the one that
; went down: src/pmd85/input.c makes the rest of it.
;
; nst_cobs (src/pmd85/nstrans.c's frame decoder, the hot part of the link):
; the ring's bytes through the COBS decoder into nst_buf, up to a frame's
; end, and the frame's Fletcher sum checked: in C it cost about 1000
; T-states a byte, a third of the arena's time.
;
; Becker port: the FujiNet's DriveWire link, status at 3Eh (bit 1: a byte
; waits) and data at 3Fh (fujinet-lib's bus/pmd85). fujinet-lib's dwread
; waits for ever; these give up after about a second without a byte,
; keeping the frame clock (pmd_tick) going meanwhile.
;
; The link's ring (src/pmd85/nstrans.c) is 256 bytes of video RAM's hidden
; columns (48-63, never shown) on lines 64-79: byte i at
; D030H + (i >> 4) * 64 + (i & 15). pmd_ring_in reads the port straight
; into it, nst_cobs takes the bytes out.

    SECTION code_user

    PUBLIC  _pmd_kscan
    PUBLIC  _pmd_cols
    PUBLIC  _pmd_dir
    PUBLIC  _pmd_btn
    PUBLIC  _pmd_dw_in
    PUBLIC  _pmd_dw_out
    PUBLIC  _pmd_ring_in
    PUBLIC  _pmd_nocons
    PUBLIC  _nst_cobs
    PUBLIC  _nst_dec

    EXTERN  _nst_rhead
    EXTERN  _nst_rtail
    EXTERN  _nst_taken
    EXTERN  _nst_buf

    EXTERN  pmd_tick

    defc    BSTAT = 0x3E
    defc    BDATA = 0x3F
    defc    WAIT_OUTER = 160            ; x 256 polls of 42 cycles: ~1 s
    defc    RING_PAGE = 0xD0            ; video line 64
    defc    FMAX = 136                  ; nst_buf's size (nstrans.c)

; The crt's console (fputc_cons) is redirected here (the Makefile's
; -pragma-redirect): the game draws its own text, and z88dk's generic
; console would bring 1.5K and a font along.
_pmd_nocons:
    ret

; uint8_t pmd_kscan(void): all 15 columns into pmd_cols (1 = down), the
; first key that went down since the last scan (column * 5 + bit, or 255),
; and pmd_dir (input.h's IN_* bits) and pmd_btn (SPACE) from what is held
_pmd_kscan:
    ld      hl, _pmd_cols
    ld      de, kprev
    ld      b, 0                        ; the column
    ld      c, 255                      ; the key that went down
ks_col:
    ld      a, b
    out     (0xF4), a
    in      a, (0xF5)
    cpl
    and     0x7F
    ld      (hl), a
    ex      de, hl                      ; hl = kprev, de = pmd_cols
    cp      (hl)
    jp      z, ks_next                  ; (most columns: as they were)
    push    de
    ld      e, a                        ; e = down now
    ld      a, (hl)
    cpl
    and     e
    and     0x1F
    ld      d, a                        ; d = went down
    ld      (hl), e
    ld      a, c
    cp      255
    jp      nz, ks_pop                  ; (one a scan)
    ld      a, d
    or      a
    jp      z, ks_pop
    ld      a, b
    add     a, a
    add     a, a
    add     a, b
    ld      c, a                        ; column * 5
ks_bit:
    ld      a, d
    rrca
    ld      d, a
    jp      c, ks_pop
    inc     c
    jp      ks_bit
ks_pop:
    pop     de
ks_next:
    ex      de, hl
    inc     hl
    inc     de
    inc     b
    ld      a, b
    cp      15
    jp      nz, ks_col

; the keys that walk (input.h: 1 up, 2 down, 4 left, 8 right): column 0
; Q (04h) and A (08h); 8 O, 9 P (04h); 12 |<- (08h) and LEFT (04h); 13 UP
; (04h) and END (08h); 14 ->| (08h) and RIGHT (04h)
    ld      hl, _pmd_cols
    ld      a, (_pmd_cols + 13)
    or      (hl)
    rrca
    rrca
    and     3
    ld      b, a                        ; Q, UP: up; A, END: down
    ld      a, (_pmd_cols + 12)
    ld      e, a
    and     0x08
    jp      z, ks_w1
    ld      a, b
    or      1                           ; |<-: up
    ld      b, a
ks_w1:
    ld      hl, _pmd_cols + 8
    ld      a, e
    or      (hl)
    and     0x04
    jp      z, ks_w2
    ld      a, b
    or      4                           ; LEFT, O: left
    ld      b, a
ks_w2:
    ld      a, (_pmd_cols + 14)
    ld      e, a
    and     0x08
    jp      z, ks_w3
    ld      a, b
    or      2                           ; ->|: down
    ld      b, a
ks_w3:
    inc     hl                          ; column 9
    ld      a, e
    or      (hl)
    and     0x04
    jp      z, ks_w4
    ld      a, b
    or      8                           ; RIGHT, P: right
    ld      b, a
ks_w4:
    ld      a, b
    ld      (_pmd_dir), a
    ld      a, (_pmd_cols)
    and     0x10                        ; SPACE
    ld      (_pmd_btn), a
    ld      l, c
    ld      h, 0
    ret

; hl = the first argument, de = the second, from sccz80's stack (the
; first pushed first)
dw_args:
    ld      hl, 4                       ; (past this call's return too)
    add     hl, sp
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    inc     hl
    ld      a, (hl)
    inc     hl
    ld      h, (hl)
    ld      l, a
    ret

; void pmd_dw_out(const uint8_t *buf, uint16_t n)
_pmd_dw_out:
    call    dw_args
dwo_loop:
    ld      a, d
    or      e
    ret     z
    ld      a, (hl)
    out     (BDATA), a
    inc     hl
    dec     de
    jp      dwo_loop

; A byte from the port into a; carry set if none came. Keeps de and hl.
dw_byte:
    ld      b, WAIT_OUTER
dwb_outer:
    ld      c, 0
dwb_wait:
    in      a, (BSTAT)
    and     2
    jp      nz, dwb_got
    dec     c
    jp      nz, dwb_wait
    call    pmd_tick
    dec     b
    jp      nz, dwb_outer
    scf
    ret
dwb_got:
    in      a, (BDATA)
    or      a                           ; (carry clear)
    ret

; uint8_t pmd_dw_in(uint8_t *buf, uint16_t n): 1 all came, 0 timed out
_pmd_dw_in:
    call    dw_args
dwi_next:
    ld      a, d
    or      e
    jp      z, dw_ok
    call    dw_byte
    jp      c, dw_fail
    ld      (hl), a
    inc     hl
    dec     de
    jp      dwi_next
dw_ok:
    ld      hl, 1
    ret
dw_fail:
    ld      hl, 0
    ret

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

_pmd_cols:  defs    15
kprev:      defs    15
_pmd_dir:   defb    0
_pmd_btn:   defb    0
_nst_dec:   defs    4                   ; dlen, drem, dzero, dbad
nc_at:      defs    2                   ; the last byte's place in the ring
