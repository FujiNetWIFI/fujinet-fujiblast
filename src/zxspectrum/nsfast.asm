; nsfast.asm -- the ZX Spectrum's hot paths for the link and the map, in asm:
; the game gets a fifth of a frame under the multicolour engine.
;
;   nst_frame   (nstrans.h) the bytes read up to a frame's end, the COBS undone
;               as they come, its Fletcher-16 checked at its 0: nstrans.c's (the
;               SMS's) C, a byte at a time
;   map_next    (gfx.h, PLAT_MAP_NEXT) the first tile from `from` on whose map
;               entry differs from what is drawn, or TILES
;
; zsdcc's calls: arguments pushed right to left, a byte as one byte; the result
; in L; IX and IY kept.

        SECTION code_user

        PUBLIC  _nst_frame, _map_next, _nst_send, _map_end, _net_patch
        EXTERN  _stage, _span_lo, _span_hi, _stage_map, _stage_mlo, _stage_mhi
        EXTERN  _ns_obuf, _ns_olen, _ns_oover, _nst_put
        EXTERN  _ns_refill, _ns_rbuf, _ns_rlen, _ns_rpos, _ns_dlen, _ns_drem, _ns_dzero, _ns_dbad
        EXTERN  _nst_buf, _nst_taken

        defc    FMAX = 136              ; (nstrans.c's: an encoded frame, at most)
        defc    TILES = 143

; uint8_t nst_frame(void): 0 none yet, 255 a bad one, else its length (type and
; payload) in nst_buf
_nst_frame:
        call    _ns_refill
nf_loop:
        ld      hl,(_ns_rpos)
        ld      de,(_ns_rlen)
        or      a
        sbc     hl,de
        jr      nc,nf_none              ; all taken
        add     hl,de
        ld      de,_ns_rbuf
        add     hl,de
        ld      c,(hl)                  ; the byte
        ld      hl,(_ns_rpos)
        inc     hl
        ld      (_ns_rpos),hl
        ld      hl,_nst_taken
        inc     (hl)
        ld      a,c
        or      a
        jr      nz,nf_byte
        ; a 0: a frame's end
        ld      a,(_ns_dlen)
        ld      hl,_ns_drem
        or      (hl)
        ld      hl,_ns_dbad
        or      (hl)
        ld      b,0
        call    nz,frame_end            ; (B its result)
        xor     a
        ld      (_ns_dlen),a
        ld      (_ns_drem),a
        ld      (_ns_dzero),a
        ld      (_ns_dbad),a
        ld      a,b
        or      a
        jr      z,nf_loop
        ld      l,a
        ret
nf_none:
        ld      l,0
        ret
nf_byte:
        ld      a,(_ns_dlen)
        cp      FMAX-1
        jr      c,nf_room
        ld      a,1                     ; too long: wait for the next 0
        ld      (_ns_dbad),a
        jp      nf_loop
nf_room:
        ld      e,a
        ld      d,0
        ld      hl,_nst_buf
        add     hl,de                   ; HL: the next byte's place
        ld      a,(_ns_drem)
        or      a
        jr      nz,nf_data
        ; a code byte: c - 1 bytes follow, then a 0 (unless c is FFh)
        ld      a,(_ns_dzero)
        or      a
        jr      z,nf_code
        ld      (hl),0
        ld      hl,_ns_dlen
        inc     (hl)
nf_code:
        ld      a,c
        dec     a
        ld      (_ns_drem),a
        inc     a
        inc     a                       ; (c + 1: 0 when c is FFh)
        jr      z,nf_nozero
        ld      a,1
nf_nozero:
        ld      (_ns_dzero),a
        jp      nf_loop
nf_data:
        ld      (hl),c
        ld      hl,_ns_dlen
        inc     (hl)
        ld      hl,_ns_drem
        dec     (hl)
        jp      nf_loop

; frame_end: B the frame's length checked (its Fletcher sum), or 255
frame_end:
        ld      b,255
        ld      a,(_ns_dbad)
        ld      hl,_ns_drem
        or      (hl)
        ret     nz
        ld      a,(_ns_dlen)
        cp      3
        ret     c
        sub     2
        ld      b,a                     ; o: the bytes summed
        ld      hl,_nst_buf
        ld      de,0                    ; D s1, E s2
fe_l:   ld      a,d
        add     a,(hl)
        adc     a,0                     ; (mod 255: the carry back in)
        cp      255
        jr      nz,fe_1
        xor     a
fe_1:   ld      d,a
        add     a,e
        adc     a,0
        cp      255
        jr      nz,fe_2
        xor     a
fe_2:   ld      e,a
        inc     hl
        djnz    fe_l
        ld      a,(hl)                  ; HL: nst_buf + o
        cp      d
        jr      nz,fe_bad
        inc     hl
        ld      a,(hl)
        cp      e
        jr      nz,fe_bad
        ld      a,(_ns_dlen)
        sub     2
        ld      b,a
        ret
fe_bad: ld      b,255
        ret

; uint8_t map_next(const uint8_t *map, const uint8_t *drawn, uint8_t from):
; the first tile from `from` up to map_end (play.c's, PLAT_MAP_SPAN) whose map
; entry differs from what is drawn, or TILES
_map_next:
        ld      hl,2
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: map
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)                  ; BC: drawn
        inc     hl
        ld      a,(_map_end)
        sub     (hl)                    ; the tiles to look at
        jr      c,mn_none
        jr      z,mn_none
        push    af
        ld      a,(hl)                  ; from
        ld      l,a
        ld      h,0
        add     hl,de
        ex      de,hl                   ; DE: map + from
        ld      l,a
        ld      h,0
        add     hl,bc                   ; HL: drawn + from
        pop     bc                      ; B: how many
mn_l:   ld      a,(de)
        cp      (hl)
        jr      nz,mn_at
        inc     de
        inc     hl
        djnz    mn_l
mn_none:
        ld      l,TILES
        ret
mn_at:  ld      a,(_map_end)            ; the tile: map_end - B
        sub     b
        ld      l,a
        ret

        SECTION data_user
_map_end:       defb    TILES           ; (play.c sets it each time)
        SECTION bss_user
np_n:           defs    1               ; (net_patch's)
        SECTION code_user

; void net_patch(uint8_t n): net.c's CS_PATCH (PLAT_PATCH_ASM): nst_buf[1..n)
; as patches (an offset, a length, the bytes) into stage, the commit's span
; (span_lo, span_hi) widened over each, and the map's (stage_map; stage_mlo,
; stage_mhi its tiles) where one touches it. One that runs past the frame or
; the state ends it, as the C's.
        defc    STATE_SIZE = 247        ; (proto.h's)
        defc    OFF_MAP = 88
_net_patch:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (np_n),a
        ld      c,1                     ; p
np_l:   ld      a,(np_n)                ; p + 2 <= n
        ld      b,a
        ld      a,c
        add     a,2
        cp      b
        jr      z,np_ok
        ret     nc
np_ok:  ld      b,0
        ld      hl,_nst_buf
        add     hl,bc
        ld      e,(hl)                  ; off
        inc     hl
        ld      d,(hl)                  ; len
        inc     hl                      ; HL: its bytes
        add     a,d                     ; the next p: p + 2 + len (<= n)
        ret     c
        ld      c,a
        ld      a,(np_n)
        cp      c
        ret     c
        ld      a,e                     ; off + len <= STATE_SIZE
        add     a,d
        ret     c
        cp      STATE_SIZE+1
        ret     nc
        ld      b,a                     ; B: off + len
        ld      a,(_span_hi)
        cp      b
        jr      nc,np_h
        ld      a,b
        ld      (_span_hi),a
np_h:   ld      a,(_span_lo)
        cp      e
        jr      c,np_lo
        ld      a,e
        ld      (_span_lo),a
np_lo:  ld      a,b                     ; on the map? off < OFF_MAP + TILES, off + len > OFF_MAP
        cp      OFF_MAP+1
        jr      c,np_cp
        ld      a,e
        cp      OFF_MAP+TILES
        jr      nc,np_cp
        ld      a,1
        ld      (_stage_map),a
        ld      a,e                     ; its first tile: off - OFF_MAP, at least 0
        sub     OFF_MAP
        jr      nc,np_m0
        xor     a
np_m0:  push    hl
        ld      hl,_stage_mlo
        cp      (hl)
        jr      nc,np_m1
        ld      (hl),a
np_m1:  ld      a,b                     ; its end: off + len - OFF_MAP, at most TILES
        sub     OFF_MAP
        cp      TILES+1
        jr      c,np_m2
        ld      a,TILES
np_m2:  ld      hl,_stage_mhi
        cp      (hl)
        jr      c,np_m3
        jr      z,np_m3
        ld      (hl),a
np_m3:  pop     hl
np_cp:  ld      a,d                     ; the bytes: stage + off
        or      a
        jr      z,np_l
        push    bc
        ld      c,d
        ld      b,0
        ld      d,b
        push    hl
        ld      hl,_stage
        add     hl,de
        ex      de,hl
        pop     hl
        ldir
        pop     bc
        jr      np_l

; void nst_send(uint8_t type, const uint8_t *p, uint8_t n): a frame put
; (net.c's send, PLAT_SEND_ASM): COBS of the type, the payload and their
; Fletcher-16 into the frame being put (nstrans.c's obuf), then nst_put's 0,
; which queues it. Too long for OMAX: oover, as nst_put would have said.
        defc    OMAX = 64               ; (nstrans.c's)
_nst_send:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; type
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; p
        inc     hl
        ld      b,(hl)                  ; n
        ld      hl,ss_raw
        ld      (hl),a
        inc     hl
        ld      a,b
        add     a,3
        ld      (ss_len),a              ; type, payload, the two sums
        ld      a,b
        or      a
        jr      z,ss_sum
        ld      c,b
        ld      b,0
        ex      de,hl
        ldir
ss_sum: ld      a,(ss_len)
        sub     2
        ld      h,a                     ; bytes summed
        ld      de,ss_raw
        ld      bc,0                    ; C s1, B s2
ss_l:   ld      a,(de)
        inc     de
        add     a,c                     ; (the sums mod 255, the carry around)
        adc     a,0
        cp      255
        jr      nz,ss_1
        xor     a
ss_1:   ld      c,a
        add     a,b
        adc     a,0
        cp      255
        jr      nz,ss_2
        xor     a
ss_2:   ld      b,a
        dec     h
        jr      nz,ss_l
        ld      a,c
        ld      (de),a
        inc     de
        ld      a,b
        ld      (de),a
        ; COBS: a code (the run's length + 1) before each run of non-zeros
        ld      a,(_ns_olen)
        ld      e,a
        ld      hl,ss_len
        add     a,(hl)
        add     a,2                     ; (the first code, and the 0)
        cp      OMAX+1
        jr      nc,ss_over
        ld      d,0
        ld      hl,_ns_obuf
        add     hl,de                   ; HL: where it goes
        ld      (ss_cp),hl
        inc     hl
        ld      c,1
        ld      de,ss_raw
        ld      a,(ss_len)
        ld      b,a
se_l:   ld      a,(de)
        inc     de
        or      a
        jr      z,se_z
        ld      (hl),a
        inc     hl
        inc     c
        djnz    se_l
        jr      se_end
se_z:   push    hl
        ld      hl,(ss_cp)
        ld      (hl),c
        pop     hl
        ld      (ss_cp),hl
        inc     hl
        ld      c,1
        djnz    se_l
se_end: push    hl
        ld      hl,(ss_cp)
        ld      (hl),c
        pop     hl
        ld      de,_ns_obuf
        or      a
        sbc     hl,de
        ld      a,l
        ld      (_ns_olen),a
        jr      ss_put
ss_over:
        ld      a,1
        ld      (_ns_oover),a
ss_put: xor     a                       ; nst_put(0): it goes
        push    af
        inc     sp
        call    _nst_put
        inc     sp
        ret

        SECTION bss_user
ss_raw: defs    64
ss_len: defs    1
ss_cp:  defs    2
