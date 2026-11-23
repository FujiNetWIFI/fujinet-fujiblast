; pmdio.asm -- the PMD 85's keyboard matrix and Becker port (8080 code).
;
; Keyboard: write a column (0-14) to port F4h (the system 8255's port A),
; read port F5h (port B): bits 0-4 are that column's keys, bit 5 SHIFT,
; bit 6 STOP, 0 when down. pmd_kscan reads all 15 at once, so that held
; keys can be read together (an arrow and fire), and finds the one that
; went down: src/pmd85/input.c makes the rest of it.
;
; Becker port: the FujiNet's DriveWire link, status at 3Eh (bit 1: a byte
; waits) and data at 3Fh (fujinet-lib's bus/pmd85). fujinet-lib's dwread
; waits for ever; these give up after about a second without a byte,
; keeping the frame clock (pmd_tick) going meanwhile. dw_byte, dw_args and
; dw_ok/dw_fail are public for ring.asm (the C build's link ring) and the
; asm client (src/pmd85asm).

    SECTION code_user

    PUBLIC  _pmd_kscan
    PUBLIC  _pmd_cols
    PUBLIC  _pmd_dir
    PUBLIC  _pmd_btn
    PUBLIC  _pmd_dw_in
    PUBLIC  _pmd_dw_out
    PUBLIC  _pmd_nocons
    PUBLIC  dw_byte
    PUBLIC  dw_args
    PUBLIC  dw_ok
    PUBLIC  dw_fail

    EXTERN  pmd_tick

    defc    BSTAT = 0x3E
    defc    BDATA = 0x3F
    defc    WAIT_OUTER = 160            ; x 256 polls of 42 cycles: ~1 s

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

    SECTION bss_user

_pmd_cols:  defs    15
kprev:      defs    15
_pmd_dir:   defb    0
_pmd_btn:   defb    0
