; isr.asm -- the ZX Spectrum's frame interrupt and its drawing, on the NIRVANA+
; engine (gen/zxspectrum/nirvana.asm, zx.h).
;
; The engine owns the interrupt (IM 2, its table at FE00h): each frame it
; draws its six sprites in the top border, then races the beam to give rows
; 1-23 their attributes two lines at a time, then calls its hook, which is
; ours (isr_frame): the frame count, then _zx_frame_hook (the program's: the
; clock, the sound, the keys). From then until the next interrupt (~12.5K
; T-states) the beam is in the bottom border: that is all the time the program
; gets, and what it draws then can't tear.
;
; The program never turns interrupts off, so no frame is ever missed. The
; arena's tiles and the sprites' moves are drawn here, in the hook, by NIRVANA's
; drawT (which moves SP and must not be interrupted: dq.asm); what the program
; draws itself is by nv_tile (ours), and the attributes through paintC and
; printC, which are safe. A drawing an interrupt lands in shows half done for
; one frame at most.
;
; zsdcc's calls: arguments pushed right to left, a byte as one byte; the result
; in L; IX and IY kept.

        SECTION code_user

        PUBLIC  _nv_start, _nv_tile, _nv_paint, _nv_print, _nv_sprite, nv_tile_go
        PUBLIC  _zx_frames, _zx_tick
        EXTERN  main_engine, delay_128k, _NIRVANAP_ISR_HOOK, _NIRVANAP_TILE_IMAGES
        EXTERN  asm_NIRVANAP_paintC, asm_NIRVANAP_printC
        EXTERN  asm_NIRVANAP_drawW, asm_NIRVANAP_drawTW
        EXTERN  _zx_frame_hook, dq_drain, kb_frame
        EXTERN  race_raster, deltas
        PUBLIC  _race_raster, _deltas, _nv_spr0, _nv_drawW

; (the engine's attribute table and column offsets, under C's names: gfx.c;
; its sprites' records and its wide draw: test.c's trail check)
        defc    _race_raster = race_raster
        defc    _deltas = deltas
        defc    _nv_spr0 = main_engine + 14
        defc    _nv_drawW = asm_NIRVANAP_drawW

; a sprite's record in the engine's interrupt routine: ld de,(col, lin); ld a,
; tile; call drawW or drawTW (+4 for every sprite but the first: the first
; keeps the stack pointer for all)
        defc    SPR0 = main_engine + 14
        defc    SPR_SIZE = 8

; void nv_start(uint8_t timing) __z88dk_fastcall: the engine on, with a 48K's
; timing (L 1), a 128K's or +2's (L 0), or a +2A's or +3's (L 2+n: the 128K's
; delay n passes longer). (The engine's own start reads 48K or 128K from byte
; 004Ch of the ROM paged in; the card says which.)
_nv_start:
        di
        ld      a,l
        cp      2
        jr      c,ns_old
        sub     2
        add     a,57-22         ; the 128K's passes, and n more
        ld      (delay_128k+1),a
        xor     a
        jr      ns_128
ns_old: or      a
        jr      z,ns_128
        ld      a,2             ; jr over the 128K's delay
ns_128: ld      (delay_128k-1),a
        ld      a,$CD           ; the hook: call isr_frame
        ld      (_NIRVANAP_ISR_HOOK),a
        ld      hl,isr_frame
        ld      (_NIRVANAP_ISR_HOOK+1),hl
        ld      hl,SPR0+1       ; every sprite hidden
        ld      de,SPR_SIZE-3
        ld      b,6
ns_spr: ld      (hl),0          ; column
        inc     hl
        ld      (hl),0          ; line 0: nowhere
        inc     hl
        inc     hl
        ld      (hl),0          ; tile
        add     hl,de
        djnz    ns_spr
        ld      a,$FE
        ld      i,a
        im      2
        ld      hl,main_engine
        ld      ($FDFE),hl
        ei
        ret

; the engine's hook: every register may change (it restores them all)
isr_frame:
        ld      hl,_zx_frames
        inc     (hl)
        ld      a,1
        ld      (_zx_tick),a
        call    kb_frame                ; (keys.asm: the keys, every frame)
        call    dq_drain                ; (dq.asm: the tiles and moves waiting)
        jp      _zx_frame_hook

; void nv_tile(uint8_t tile, uint8_t row, uint8_t col): a 16x16 tile from the
; engine's table at character row, column (row 1-22, col 0-30). Its bitmap is a
; line at a time (2 bytes), then the first column's eight 2-line attributes,
; then the second's.
_nv_tile:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)          ; the tile
        inc     hl
        ld      d,(hl)          ; row
        inc     hl
        ld      e,(hl)          ; column
; (nv_tile_go: the same, A tile, D row, E column)
nv_tile_go:
        ld      l,a
        ld      h,0
        ld      b,h
        ld      c,l
        add     hl,hl
        add     hl,bc           ; x3
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl           ; x48
        ld      bc,(_NIRVANAP_TILE_IMAGES)
        add     hl,bc           ; HL: the tile
        push    de
        push    hl
        call    cell2           ; the top two cells
        pop     hl
        pop     de
        push    de
        push    hl
        ld      bc,16
        add     hl,bc
        inc     d
        call    cell2           ; the bottom two
        pop     hl
        pop     de
        ; the attributes: column 0 top, bottom; column 1 top, bottom
        ld      bc,32
        add     hl,bc
        ld      b,h
        ld      c,l
        call    paint1          ; (d row, e column, bc the 4)
        inc     d
        call    paint1
        dec     d
        inc     e
        call    paint1
        inc     d
paint1: push    bc
        push    de
        ld      a,d
        add     a,a
        add     a,a
        add     a,a
        add     a,8
        ld      d,a             ; the cell's first line, the engine's way
        call    asm_NIRVANAP_paintC
        pop     de
        pop     bc
        ld      hl,4
        add     hl,bc
        ld      b,h
        ld      c,l
        ret

; cell2: the 8 lines of two cells side by side from HL (2 bytes a line), at
; character row D, column E
cell2:  ld      a,d
        and     $18
        or      $40
        ld      b,a             ; the third
        ld      a,d
        and     7
        rrca
        rrca
        rrca
        or      e
        ld      c,a             ; BC: the first line's address
        ld      a,8
c2_l:   ex      af,af'
        ld      a,(hl)
        ld      (bc),a
        inc     hl
        inc     c
        ld      a,(hl)
        ld      (bc),a
        inc     hl
        dec     c
        inc     b
        ex      af,af'
        dec     a
        jr      nz,c2_l
        ret

; void nv_paint(const uint8_t *attrs, uint8_t lin, uint8_t col)
_nv_paint:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        jp      asm_NIRVANAP_paintC

; void nv_print(uint8_t ch, const uint8_t *attrs, uint8_t lin, uint8_t col)
_nv_print:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        jp      asm_NIRVANAP_printC

; void nv_sprite(uint8_t n, uint8_t tile, uint8_t lin, uint8_t col, uint8_t wide)
_nv_sprite:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)          ; n
        inc     hl
        ld      c,(hl)          ; tile
        inc     hl
        ld      d,(hl)          ; lin
        inc     hl
        ld      e,(hl)          ; col
        inc     hl
        ld      b,(hl)          ; wide
        push    bc
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      bc,SPR0+1
        add     hl,bc           ; HL: its column
        pop     bc
        or      a
        push    af              ; (Z: the first sprite)
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        inc     hl
        ld      (hl),c          ; the tile
        inc     hl
        inc     hl              ; the call's address
        ld      a,b
        or      a
        ld      de,asm_NIRVANAP_drawW
        jr      nz,sp_w
        ld      de,asm_NIRVANAP_drawTW
sp_w:   pop     af
        jr      z,sp_0
        inc     de
        inc     de
        inc     de
        inc     de
sp_0:   ld      (hl),e
        inc     hl
        ld      (hl),d
        ret

        SECTION bss_user

_zx_frames:     defs    1
_zx_tick:       defs    1
