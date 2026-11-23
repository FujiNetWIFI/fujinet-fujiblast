; neta.asm -- src/net.c's two per-frame loops in 8080 code (PLAT_NET_ASM):
; a patch frame's applying and a frame's sending. In the shape of the
; Bally Astrocade's link (src/astrocade/src/p_net.inc: BSUM, COBSOUT), with
; net.c's semantics kept (the patches into stage, the span widened for the
; commit): sccz80's C took a few hundred T-states a byte here.

    SECTION code_user

    PUBLIC  _net_patch
    PUBLIC  _nst_send

    EXTERN  _nst_buf
    EXTERN  _stage
    EXTERN  _span_lo
    EXTERN  _span_hi
    EXTERN  _nst_obuf
    EXTERN  _nst_olen
    EXTERN  _nst_flush

    defc    STATE_SIZE = 247            ; src/proto.h
    defc    OFF_MAP = 88
    defc    TILES = 143

; uint8_t net_patch(uint8_t n) __z88dk_fastcall
; nst_buf[1..n): (off, len, len bytes)... into stage + off, as net.c's
; CS_PATCH: a patch that runs past the frame or the state ends it. The span
; [span_lo, span_hi) takes each in; 1 if one touched the map.
_net_patch:
    ld      b, l                        ; b = n
    ld      c, 1                        ; c = p
    xor     a
    ld      (np_map), a
np_next:
    ld      a, c
    add     a, 2
    ld      e, a                        ; p + 2 (p <= n: no carry)
    ld      a, b
    cp      e
    jp      c, np_done                  ; p + 2 > n
    ld      l, c
    ld      h, 0
    ld      de, _nst_buf
    add     hl, de
    ld      a, (hl)
    ld      (np_off), a                 ; off
    inc     hl
    ld      d, (hl)                     ; d = len
    inc     hl                          ; hl = its bytes
    inc     c
    inc     c                           ; p += 2
    ld      a, c
    add     a, d
    jp      c, np_done
    cp      b
    jp      z, np_fits
    jp      nc, np_done                 ; p + len > n
np_fits:
    ld      c, a                        ; c = the next patch's p
    ld      a, (np_off)
    ld      e, a                        ; e = off
    add     a, d
    jp      c, np_done
    cp      STATE_SIZE + 1
    jp      nc, np_done                 ; off + len > STATE_SIZE
    push    hl
    ld      hl, _span_hi
    cp      (hl)
    jp      c, np_hi
    jp      z, np_hi
    ld      (hl), a                     ; span_hi = off + len
np_hi:
    ld      hl, _span_lo
    ld      a, e
    cp      (hl)
    jp      nc, np_lo
    ld      (hl), a                     ; span_lo = off
np_lo:
    cp      OFF_MAP + TILES             ; (a = off) the map: off < its end...
    jp      nc, np_copy
    add     a, d
    cp      OFF_MAP + 1                 ; ...and off + len > its start
    jp      c, np_copy
    ld      a, 1
    ld      (np_map), a
np_copy:
    pop     hl                          ; hl = the bytes, d = len, e = off
    ld      a, d
    or      a
    jp      z, np_next
    push    bc
    ld      b, d
    push    hl
    ld      l, e
    ld      h, 0
    ld      de, _stage
    add     hl, de                      ; hl = stage + off
    pop     de                          ; de = the bytes
np_cp:
    ld      a, (de)
    ld      (hl), a
    inc     de
    inc     hl
    dec     b
    jp      nz, np_cp
    pop     bc
    jp      np_next
np_done:
    ld      a, (np_map)
    ld      l, a
    ld      h, 0
    ret

; void nst_send(uint8_t type, const uint8_t *p, uint8_t n)
; A frame: type, n bytes of payload and the Fletcher-16 sums (mod 255),
; COBS-encoded into nst_obuf with its closing 0, then nst_flush. (net.c's
; send; its frames are at most 1 + 18 + 2 bytes, obuf holds 64.)
_nst_send:
    ld      hl, 2
    add     hl, sp
    ld      c, (hl)                     ; c = n
    inc     hl
    inc     hl
    ld      e, (hl)
    inc     hl
    ld      d, (hl)                     ; de = p
    inc     hl
    ld      a, (hl)                     ; type
    ld      hl, ns_raw
    ld      (hl), a
    inc     hl
    ld      a, c
    or      a
    jp      z, ns_sum
    ld      b, c
ns_copy:
    ld      a, (de)
    ld      (hl), a
    inc     de
    inc     hl
    dec     b
    jp      nz, ns_copy
ns_sum:
    inc     c                           ; c = type + payload
    ld      b, c
    ld      hl, ns_raw
    ld      de, 0                       ; d, e = the sums
ns_s:
    ld      a, d
    add     a, (hl)
    adc     a, 0                        ; (256 is 1, mod 255)
    cp      0xFF
    jp      nz, ns_s1
    xor     a
ns_s1:
    ld      d, a
    add     a, e
    adc     a, 0
    cp      0xFF
    jp      nz, ns_s2
    xor     a
ns_s2:
    ld      e, a
    inc     hl
    dec     b
    jp      nz, ns_s
    ld      (hl), d
    inc     hl
    ld      (hl), e
    inc     c
    inc     c
    ld      b, c                        ; b = the raw frame's length
    ld      a, (_nst_olen)              ; (0: a frame's start)
    ld      e, a
    ld      d, 0
    ld      hl, _nst_obuf
    add     hl, de                      ; hl = where it goes
    ld      de, ns_raw
; COBS: each run of non-zero bytes after its length + 1; a zero ends a run
ns_run:
    ld      (ns_code), hl               ; the run's code byte goes here
    inc     hl
    ld      c, 1
ns_byte:
    ld      a, b
    or      a
    jp      z, ns_end
    ld      a, (de)
    inc     de
    dec     b
    or      a
    jp      z, ns_zero
    ld      (hl), a
    inc     hl
    inc     c
    jp      ns_byte
ns_zero:
    call    ns_put_code
    jp      ns_run
ns_end:
    call    ns_put_code
    ld      (hl), 0
    inc     hl
    ld      de, _nst_obuf
    ld      a, l
    sub     e
    ld      (_nst_olen), a              ; (obuf is 64 bytes: the low bytes do)
    jp      _nst_flush
ns_put_code:
    push    hl
    ld      hl, (ns_code)
    ld      (hl), c
    pop     hl
    ret

    SECTION bss_user

np_map:     defb    0
np_off:     defb    0
ns_code:    defw    0
ns_raw:     defs    24
