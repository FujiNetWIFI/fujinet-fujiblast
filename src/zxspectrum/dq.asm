; dq.asm -- the draw queue: the arena's tiles, and the sprites' moves, drawn in
; the frame interrupt's hook (isr.asm's isr_frame), after the engine has raced
; the beam. There the beam is in the bottom border, interrupts are off, and
; NIRVANA's drawT (1,712 T a tile; it moves SP, so nothing may interrupt it)
; is safe; and the engine draws its sprites over whatever is drawn there before
; the beam shows any of it.
;
; The queue is a ring of 4-byte entries filling page 5Fh (BASIC's, under the
; program at 6000h: free once the program runs), so an entry is H 5Fh, L its
; offset. An entry is a tile (A tile, D the engine's line: screen line + 8, E
; column; then 0, or 1 for its attributes only: an animation that changes
; only them) or the head of a sprite's move: A its cost, D 0, E the sprite; then
; an entry with its old box (line, column, width) and the new box's width.
; A move is done in one frame or not started: the sprite's record (dq_pr)
; into the engine, then the blocks of its old box the new one doesn't cover
; put back (sprite.asm's rb_move). So no frame shows a sprite at its old
; place over what was put back, or half moved. (sprite.asm writes a move's
; entries past the tail, then moves the tail: the hook never sees half of
; one.)
;
; The budget is in units of ~200 T: a tile 9, a move its blocks, 2 for each
; column, and 3 (sprite.asm's bo_box). At most DQ_BUDGET a frame (~6.5K T of
; the ~14.3K the hook has); a move dearer than that goes in a frame of its own.

        SECTION code_user

        PUBLIC  dq_drain, dq_put, dq_putc, _zx_dq_tile, _zx_dq_wait
        PUBLIC  _zx_dq_pend, dq_pr, dq_head, dq_tail, dq_budget, dq_left
        EXTERN  asm_NIRVANAP_drawT, main_engine, rb_move, rr_at, _zx_tiles
        EXTERN  rb_y0, rb_c0, rb_w0, rb_ny, rb_nc, rb_nw

        defc    DQ_RING = $5F           ; the ring's page
        defc    DQ_FULL = 252           ; bytes in use when full (63 entries)
        defc    DQ_BUDGET = 32          ; units a frame (24 while a 48K's beeper bursts:
                                        ; zxsnd.asm sets dq_budget)
        defc    DQ_TILE = 9             ; a tile's
        defc    DQ_ATTR = 5             ; a tile's attributes only
        defc    SPR0 = main_engine + 14 ; (isr.asm's: a sprite's record)

; ---- the hook's side ------------------------------------------------------

dq_drain:
        ld      a,(dq_budget)
        ld      (dq_left),a
dd_l:   ld      a,(dq_head)
        ld      hl,dq_tail
        cp      (hl)
        ret     z                       ; empty
        ld      l,a
        ld      h,DQ_RING
        inc     l
        ld      a,(hl)                  ; its line
        dec     l
        or      a
        jr      z,dd_move
        inc     l                       ; a tile, or its attributes
        inc     l
        inc     l
        ld      a,(hl)
        dec     l
        dec     l
        dec     l
        or      a
        ld      a,(dq_left)
        jr      nz,dd_at
        sub     DQ_TILE
        ret     c
        ld      (dq_left),a
        call    dd_draw
        jp      dd_l
dd_at:  sub     DQ_ATTR
        ret     c
        ld      (dq_left),a
        ld      a,(hl)                  ; its 16 attributes, 8 a column
        inc     l
        ld      d,(hl)
        inc     l
        ld      e,(hl)
        ld      hl,dq_head
        inc     (hl)
        inc     (hl)
        inc     (hl)
        inc     (hl)
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      b,h
        ld      c,l
        add     hl,hl
        add     hl,bc                   ; x48
        ld      bc,_zx_tiles+32
        add     hl,bc
        ex      de,hl                   ; DE: the attributes
        ld      a,h
        sub     8
        ld      b,a                     ; the screen's line
        ld      c,l                     ; the column
        call    da_col
        inc     c
        call    da_col
        jp      dd_l
; da_col: 8 attributes from DE down column C from line B (DE past them; B, C kept)
da_col: push    bc
        push    de
        call    rr_at                   ; (sprite.asm's: IX the first)
        pop     de
        push    ix
        pop     hl
        ld      bc,82
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        add     hl,bc
        ld      a,(de)
        ld      (hl),a
        inc     de
        pop     bc
        ret
dd_move:
        ld      b,(hl)                  ; its cost
        ld      a,(dq_budget)
        ld      c,a
        ld      a,(dq_left)
        cp      c
        jr      z,dd_go                 ; (a whole frame's: always)
        cp      b
        ret     c                       ; not this frame
dd_go:  sub     b
        jr      nc,dd_le
        xor     a
dd_le:  ld      (dq_left),a
        inc     l
        inc     l
        ld      a,(hl)                  ; the sprite
        push    af
        call    dd_record
        pop     af
        ld      c,a                     ; the new box: its record's column and line
        add     a,a
        add     a,a
        add     a,c
        ld      e,a
        ld      d,0
        ld      hl,dq_pr
        add     hl,de
        ld      a,(hl)
        ld      (rb_nc),a
        inc     hl
        ld      a,(hl)
        sub     8
        ld      (rb_ny),a
        ld      a,(dq_head)             ; the old box: the next entry
        add     a,4
        ld      l,a
        ld      h,DQ_RING
        ld      a,(hl)
        ld      (rb_y0),a
        inc     l
        ld      a,(hl)
        ld      (rb_c0),a
        inc     l
        ld      a,(hl)
        ld      (rb_w0),a
        inc     l
        ld      a,(hl)
        ld      (rb_nw),a
        ld      hl,dq_head
        ld      a,(hl)
        add     a,8
        ld      (hl),a
        call    rb_move
        jp      dd_l

; dd_draw: the tile at entry HL drawn; the head past it
dd_draw:
        ld      a,(hl)
        inc     l
        ld      d,(hl)
        inc     l
        ld      e,(hl)
        call    asm_NIRVANAP_drawT
        ld      hl,dq_head
        ld      a,(hl)
        add     a,4
        ld      (hl),a
        ret

; dd_record: sprite A's waiting record into the engine's: its column, line,
; tile and call (drawW or drawTW): dq_pr + 5 x A, in that order
dd_record:
        ld      c,a
        ld      b,0
        ld      hl,_zx_dq_pend
        add     hl,bc
        ld      (hl),b
        ld      l,c
        ld      h,b
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,SPR0+1
        add     hl,de
        ex      de,hl                   ; DE: its column in the engine
        ld      a,c
        add     a,a
        add     a,a
        add     a,c
        ld      l,a
        ld      h,b
        ld      bc,dq_pr
        add     hl,bc
        ldi                             ; column
        ldi                             ; line
        inc     de
        ldi                             ; tile
        inc     de
        ldi                             ; the call
        ldi
        ret

; ---- the program's side ---------------------------------------------------

; dq_put: a tile (A tile, D line, E column) on the queue, waiting for room
dq_put:
        ld      c,0
dq_putc:                                ; (C: 0 a whole tile, 1 its attributes only)
        push    af
dp_wait:
        ld      a,(dq_head)
        ld      b,a
        ld      a,(dq_tail)
        sub     b
        cp      DQ_FULL
        jr      nc,dp_wait              ; full: the hook will empty it
        ld      a,(dq_tail)
        ld      l,a
        ld      h,DQ_RING
        pop     af
        ld      (hl),a
        inc     l
        ld      (hl),d
        inc     l
        ld      (hl),e
        inc     l
        ld      (hl),c
        ld      a,(dq_tail)
        add     a,4
        ld      (dq_tail),a             ; (the hook sees it whole)
        ret

; void zx_dq_tile(uint8_t tile, uint8_t lin, uint8_t col)
_zx_dq_tile:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        jp      dq_put

; void zx_dq_wait(void): until the hook has drawn all there is
_zx_dq_wait:
        ld      a,(dq_head)
        ld      hl,dq_tail
        cp      (hl)
        jr      nz,_zx_dq_wait
        ret

        SECTION data_user
dq_budget:      defb    DQ_BUDGET

        SECTION bss_user
dq_head:        defs    1               ; (offsets into the ring)
dq_tail:        defs    1
dq_left:        defs    1
_zx_dq_pend:    defs    6               ; a sprite's move waiting
dq_pr:          defs    30              ; its record, waiting: 5 bytes a sprite
