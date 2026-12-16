; sprite.asm -- gfx.c's hot paths for the sprites: what lies under a block
; of the screen, putting a box's uncovered blocks back, and a sprite's slot
; image on bare floor (or a menu's paper).
;
; A block is 8 pixels by 2 lines (an even line y, a column c): two bitmap
; bytes and an attribute, the engine's (race_raster + attribs[y + 8] +
; deltas[c]) on rows 1-22, the attribute file's on rows 0 and 23.
;
; zsdcc's calls: arguments pushed right to left, a byte as one byte; IX and
; IY kept.

        SECTION code_user

        PUBLIC  _zx_under, _zx_make_bare, _zx_merge, _zx_bomber, rb_move
        PUBLIC  _zx_sprites_over, _zx_anim_step, _zx_spr_forget, _gfx_tile
        PUBLIC  rb_y0, rb_c0, rb_w0, rb_ny, rb_nc, rb_nw, rr_at
        EXTERN  _zx_anim_k, _zx_anim_n, _zx_anim_i, _zx_anim_flag, _zx_anim_in, _tile_anim_attr, _frame_count
        EXTERN  _zx_dq_pend, dq_pr, dq_put, dq_putc, dq_head, dq_tail, _zx_sbig
        EXTERN  _zx_son, _zx_sx, _zx_sy, _zx_sfr, _zx_sseat, _zx_seat_ink
        EXTERN  asm_NIRVANAP_drawW, asm_NIRVANAP_drawTW, asm_NIRVANAP_drawT
        EXTERN  attribs, deltas, bitmaps, _zx_map1
        EXTERN  _zx_drawn, _zx_dph, _zx_arena_on, _zx_scr_paper, _zx_floor_attr
        EXTERN  _zx_tiles, _tile_bt, _cell_wall, _cell_wall8
        EXTERN  _spr_bits, _spr_inks, _spr_wide, _spr_shifted

        defc    AX = 5
        defc    NONE = $FF
        defc    T_FLOOR = 0
        defc    TS_SLOT0 = 38           ; (gfxdata.h: checked by gfx.c)
        defc    NV_WIDE = 72
        defc    PAGE_C = $D2            ; (zx.h's ZX_PAGE_C)
        defc    BLACK_PAPER = $40       ; ink 0, paper 0, BRIGHT

; under: B line y (even), C column -> D, E the bitmap of lines y, y+1; A the
; attribute. BC kept.
under:
        ld      a,(_zx_arena_on)
        or      a
        jr      nz,un_arena
        ld      a,(_zx_scr_paper)       ; a menu: its paper, ink the same
        ld      d,a
        rrca
        rrca
        rrca
        and     7
        or      d
        ld      de,0
        ret
un_black:
        ld      de,0
        ld      a,BLACK_PAPER
        ret
un_wall8:
        ld      a,b
        and     7
        ld      e,a
        ld      d,0
        ld      hl,_cell_wall8
        add     hl,de
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        ld      a,(_cell_wall8+8)
        ret
un_wall:
        ld      a,b
        and     7
        ld      l,a
        ld      h,0
        push    hl
        ld      de,_cell_wall
        add     hl,de
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        pop     hl
        srl     l                       ; the band
        push    de
        ld      de,_cell_wall+8
        add     hl,de
        pop     de
        ld      a,(hl)
        ret
un_arena:
        ld      a,b
        cp      8
        jr      c,un_black              ; row 0: the HUD's
        ld      a,c
        cp      4
        jr      c,un_black              ; the panel
        jr      z,un_wall
        cp      31
        jr      z,un_wall
        ld      a,b
        cp      184
        jr      nc,un_wall8             ; row 23
        ; the tile: k = ((y - 8) >> 4) * 13 + ((c - 5) >> 1)
        sub     8
        push    af                      ; (y - 8)
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      l,a
        add     a,a
        add     a,l
        add     a,a
        add     a,a
        add     a,l                     ; x13
        ld      l,a
        ld      a,c
        sub     AX
        push    af                      ; (c - 5)
        srl     a
        add     a,l
        ld      e,a
        ld      d,0                     ; DE = k
        ld      hl,_zx_drawn
        add     hl,de
        ld      a,(hl)                  ; the tile kind
        inc     a
        cp      T_FLOOR+2
        jr      nc,un_tile
        pop     af                      ; bare floor (or none drawn yet): no
        pop     af                      ; bitmap, the floor's attribute
        ld      de,0
        ld      a,(_zx_floor_attr)
        ret
un_tile:
        dec     a
        push    af
        ld      hl,_zx_dph
        add     hl,de
        ld      a,(hl)                  ; the phase
        pop     hl                      ; (H the kind)
        ld      l,h
un_kind:
        ld      h,0
        add     hl,hl
        add     hl,hl                   ; kind x4
        ld      e,a
        add     hl,de                   ; + phase
        ld      de,_tile_bt
        add     hl,de
        ld      l,(hl)                  ; the tile
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; x16
        ld      d,h
        ld      e,l
        add     hl,hl                   ; x32
        add     hl,de                   ; x48
        ld      de,_zx_tiles
        add     hl,de                   ; HL: the tile
        pop     af                      ; (c - 5)
        and     1
        ld      e,a                     ; the tile's column
        pop     af                      ; (y - 8)
        and     15                      ; the tile's line
        push    hl
        push    af
        add     a,a
        add     a,e
        ld      e,a
        ld      d,0
        add     hl,de
        ld      d,(hl)                  ; line, column
        inc     hl
        inc     hl
        ld      e,(hl)                  ; the next line
        pop     af
        rra                             ; the band
        and     7
        pop     hl
        push    de
        ld      e,a
        ld      a,c                     ; + the tile column's 8
        sub     AX
        and     1
        rlca
        rlca
        rlca
        add     a,e
        add     a,32                    ; (the attributes follow the bitmap)
        ld      e,a
        ld      d,0
        add     hl,de
        pop     de
        ld      a,(hl)
        ret

; uint8_t zx_under(uint8_t y, uint8_t c, uint8_t *b): under, for C (gfx.c's
; merge over tiles)
_zx_under:
        ld      hl,2
        add     hl,sp
        ld      b,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de
        call    under
        pop     hl
        ld      (hl),d
        inc     hl
        ld      (hl),e
        ld      l,a
        ret

; scr: HL the bitmap of line B, column C
scr:
        ld      a,b
        and     $C0
        rrca
        rrca
        rrca
        or      $40
        ld      h,a
        ld      a,b
        and     7
        or      h
        ld      h,a
        ld      a,b
        and     $38
        rlca
        rlca
        or      c
        ld      l,a
        ret

; att: HL the attribute of the block at line B, column C (DE changed)
att:
        ld      a,b
        cp      8
        jr      c,at_file
        cp      184
        jr      nc,at_file
        add     a,8
        ld      l,a
        ld      h,0
        ld      de,attribs
        add     hl,de
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; the band's
        ld      hl,deltas
        ld      a,l
        add     a,c
        ld      l,a
        ld      l,(hl)
        ld      h,0
        add     hl,de
        ret
at_file:
        ld      a,b
        rrca
        rrca
        rrca
        and     $1F                     ; the row
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      a,l
        or      c
        ld      l,a
        ld      a,h
        or      $58
        ld      h,a
        ret

; ---- a sprite's move: what its old box covered, put back ---------------------
;
; rb_move (dq.asm's, in the frame interrupt's hook: every register may
; change): the blocks of the old box (rb_y0 its first line, even; rb_c0,
; rb_w0 columns; 16 lines; w0 0: none) that the new box (rb_ny, rb_nc, rb_nw;
; nw 0: none) doesn't cover, as the screen has them without sprites. Column
; by column, each a run of 2-line bands: the whole column, or what is above or
; below the new box.
rb_move:
        ld      a,(rb_w0)
        or      a
        ret     z
        ld      a,(rb_nw)               ; (bit 7: by whole tiles, bo_box's choice)
        add     a,a
        jp      c,rb_tiles
        ld      a,(rb_c0)
        ld      c,a
rm_col: ld      a,(rb_nw)
        or      a
        jr      z,rm_all
        ld      a,c                     ; in the new box's columns?
        ld      hl,rb_nc
        sub     (hl)
        ld      hl,rb_nw
        cp      (hl)
        jr      nc,rm_all
        ld      a,(rb_y0)
        ld      b,a
        ld      a,(rb_ny)
        sub     b                       ; ny - y0
        jr      z,rm_next               ; (the same lines: covered)
        jr      c,rm_up
        cp      16
        jr      nc,rm_all               ; (no line in common)
        rrca                            ; the bands above the new box
        ld      e,a
        call    rr_run
        jr      rm_next
rm_up:  neg                             ; y0 - ny: the bands below it
        cp      16
        jr      nc,rm_all
        rrca
        ld      e,a
        ld      a,(rb_ny)
        add     a,16
        ld      b,a
        call    rr_run
        jr      rm_next
rm_all: ld      a,(rb_y0)
        ld      b,a
        ld      e,8
        call    rr_run
rm_next:
        inc     c
        ld      a,(rb_w0)
        ld      hl,rb_c0
        add     a,(hl)
        cp      c
        jr      nz,rm_col
        ret

; rb_tiles: the arena's tiles the old box touches, whole (the engine's drawT:
; 1,712 T a tile, ~107 a block): a move that leaves most of its old box
rb_tiles:
        ld      a,(rb_y0)               ; tile rows: (y - 8) >> 4, and the next if
        sub     8                       ; not on one
        ld      b,a
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      (rt_r),a
        ld      a,b
        and     15
        ld      a,1
        jr      z,rt_1
        inc     a
rt_1:   ld      (rt_nr),a
        ld      a,(rb_c0)               ; tile columns: (c - 5) >> 1 to (c + w - 6) >> 1
        sub     AX
        ld      b,a
        srl     a
        ld      (rt_k0),a
        ld      a,(rb_w0)
        add     a,b
        dec     a
        srl     a
        ld      (rt_k1),a
rt_row: ld      a,(rt_r)
        cp      11
        ret     nc                      ; (past the arena)
        ld      a,(rt_k0)
        ld      (rt_k),a
rt_col: ld      a,(rt_k)
        cp      13
        jr      nc,rt_nrow
        ld      a,(rt_r)                ; k = r * 13 + column
        ld      l,a
        add     a,a
        add     a,l
        add     a,a
        add     a,a
        add     a,l
        ld      hl,rt_k
        add     a,(hl)
        ld      e,a
        ld      d,0
        ld      hl,_zx_drawn
        add     hl,de
        ld      a,(hl)                  ; its kind (none drawn yet: floor, phase 0)
        ld      c,0
        cp      NONE
        jr      z,rt_fl
        ld      hl,_zx_dph
        add     hl,de
        ld      c,(hl)
        jr      rt_kd
rt_fl:  xor     a
rt_kd:  ld      l,a                     ; tile_bt[kind * 4 + phase]
        ld      h,0
        add     hl,hl
        add     hl,hl
        ld      b,0
        add     hl,bc
        ld      de,_tile_bt
        add     hl,de
        ld      a,(rt_r)                ; its line: 16 + r x 16 (the engine's)
        inc     a
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      d,a
        ld      a,(rt_k)                ; its column: 5 + k x 2
        add     a,a
        add     a,AX
        ld      e,a
        ld      a,(hl)
        call    asm_NIRVANAP_drawT
        ld      hl,rt_k
        ld      a,(rt_k1)
        cp      (hl)
        jr      z,rt_nrow
        inc     (hl)
        jr      rt_col
rt_nrow:
        ld      hl,rt_r
        inc     (hl)
        ld      hl,rt_nr
        dec     (hl)
        jr      nz,rt_row
        ret

; rr_run: E bands (1-8) of column C from line B (even) put back. C kept.
; The arena's columns (and a menu's rows 1-22) by the engine's tables, a run
; cut where it crosses a row of tiles, each piece one tile's (or bare floor);
; anything else a block at a time. IX the attribute (82 bytes a band on); the
; alternate registers: B' a piece's bands, C' the run's left, HL' DE' a
; tile's bytes.
rr_run:
        ld      a,(_zx_arena_on)
        or      a
        jp      z,rr_menu
        ld      a,c
        sub     AX
        cp      26
        jp      nc,rr_slow              ; (not the arena's columns)
        ld      l,a                     ; c - 5
        ld      a,b
        sub     8
        jp      c,rr_slow               ; (row 0)
        ld      d,a                     ; y - 8: the arena's line
        add     a,e
        add     a,e
        cp      177
        jp      nc,rr_slow              ; (past its last line)
        ld      a,e
        exx
        ld      c,a
        exx
        ld      a,l
        and     1
        ld      (rr_cb),a               ; the tile's column
        srl     l                       ; the tile column
        ld      a,d
        and     15
        ld      (rr_lt),a               ; the tile's line
        ld      a,d
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      h,a
        add     a,a
        add     a,h
        add     a,a
        add     a,a
        add     a,h                     ; the tile row x 13
        add     a,l
        ld      (rr_k),a
        ld      a,(_zx_floor_attr)
        ld      (rr_fa),a
        call    rr_at
rr_seg: ld      a,(rr_lt)               ; a piece: to the tile's end, at most
        rrca
        neg
        add     a,8
        exx
        cp      c
        jr      c,rr_sn
        ld      a,c
rr_sn:  ld      b,a
        neg
        add     a,c
        ld      c,a
        exx
        call    rr_kind
        jr      z,rr_sf
        push    hl
        push    de
        exx
        pop     de
        pop     hl
        exx
        call    rr_tile
        jr      rr_snx
rr_sf:  call    rr_floor
rr_snx: exx
        ld      a,c
        exx
        or      a
        ret     z
        xor     a                       ; the next row of tiles, from its top
        ld      (rr_lt),a
        ld      a,(rr_k)
        add     a,13
        ld      (rr_k),a
        jr      rr_seg
rr_menu:
        ld      a,b
        cp      8
        jp      c,rr_slow               ; (row 0)
        ld      a,e
        add     a,a
        add     a,b
        cp      185
        jp      nc,rr_slow              ; (row 23)
        ld      a,e
        exx
        ld      b,a
        exx
        ld      a,(_zx_scr_paper)       ; under's: the paper, its ink the same
        ld      d,a
        rrca
        rrca
        rrca
        and     7
        or      d
        ld      (rr_fa),a
        call    rr_at
        jr      rr_floor

; rr_at: IX the attribute of line B, column C in the engine's table, B made
; the engine's line (C kept)
rr_at:  ld      hl,deltas
        ld      a,l
        add     a,c
        ld      l,a
        ld      e,(hl)
        ld      d,0
        ld      a,b
        add     a,8
        ld      b,a
        ld      l,a
        ld      h,d
        push    de
        ld      de,attribs
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        pop     de
        add     hl,de
        push    hl
        pop     ix
        ret

; rr_floor: B' bands of bare floor (rr_fa) down from engine line B, column C,
; attributes at IX; B, IX past them
rr_floor:
        ld      h,bitmaps/256
        ld      l,b
        ld      a,(hl)
        add     a,c
        ld      e,a
        inc     l
        ld      d,(hl)
        xor     a
        ld      (de),a
        inc     d
        ld      (de),a
        ld      a,(rr_fa)
        ld      (ix+0),a
        ld      de,82
        add     ix,de
        inc     b
        inc     b
        exx
        dec     b
        exx
        jr      nz,rr_floor
        ret

; rr_tile: B' bands of a tile (HL' its bitmap's bytes, DE' its attributes)
; down from engine line B, column C, attributes at IX; B, IX past them
rr_tile:
        ld      h,bitmaps/256
        ld      l,b
        ld      a,(hl)
        add     a,c
        ld      e,a
        inc     l
        ld      d,(hl)
        exx
        ld      a,(hl)
        inc     hl
        inc     hl
        exx
        ld      (de),a
        inc     d
        exx
        ld      a,(hl)
        inc     hl
        inc     hl
        exx
        ld      (de),a
        exx
        ld      a,(de)
        inc     de
        exx
        ld      (ix+0),a
        ld      de,82
        add     ix,de
        inc     b
        inc     b
        exx
        dec     b
        exx
        jr      nz,rr_tile
        ret

; rr_kind: tile rr_k, line rr_lt, column rr_cb, by tile_at (B, C kept)
rr_kind:
        push    bc
        ld      a,(rr_k)
        ld      e,a
        ld      a,(rr_lt)
        ld      b,a
        ld      a,(rr_cb)
        ld      c,a
        call    tile_at
        pop     bc
        ret

; tile_at: the arena's tile E: Z if bare floor (or none drawn yet); else HL
; its bitmap's byte for line B (even, 0-14) of column C (0, 1), DE its
; attribute's. Registers only: the hook (rr_run) and the program (zx_merge)
; both use it. BC kept.
tile_at:
        ld      d,0
        ld      hl,_zx_drawn
        add     hl,de
        ld      a,(hl)
        inc     a
        cp      T_FLOOR+2
        jr      nc,ta_tile
        xor     a
        ret
ta_tile:
        dec     a
        ld      l,a                     ; tile_bt[kind * 4 + phase]
        ld      h,0
        add     hl,hl
        add     hl,hl
        push    hl
        ld      hl,_zx_dph
        add     hl,de
        ld      e,(hl)
        pop     hl
        add     hl,de
        ld      de,_tile_bt
        add     hl,de
        ld      l,(hl)
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,de                   ; x48
        ld      de,_zx_tiles
        add     hl,de
        ld      e,c
        ld      d,0
        add     hl,de                   ; its column's bytes
        push    hl
        ld      a,b
        add     a,a
        ld      e,a
        add     hl,de
        ex      (sp),hl                 ; (the bitmap: + line x 2)
        ld      a,b                     ; the attribute: + 32 + 7 x the column + line / 2
        rrca
        add     a,32
        ld      e,a
        ld      a,c
        or      a
        jr      z,ta_0
        ld      a,7
        add     a,e
        ld      e,a
ta_0:   add     hl,de
        ex      de,hl
        pop     hl
        xor     a
        inc     a                       ; (NZ)
        ret

; rr_slow: E blocks from line B down column C, each from under (the HUD's row,
; the walls, the panel)
rr_slow:
        push    de
        call    under                   ; (BC kept)
        ld      (rb_a),a
        push    de
        call    scr
        pop     de
        ld      (hl),d
        inc     h
        ld      (hl),e
        call    att
        ld      a,(rb_a)
        ld      (hl),a
        pop     de
        inc     b
        inc     b
        dec     e
        jr      nz,rr_slow
        ret

; void zx_make_bare(uint8_t n, uint8_t f, uint8_t sh, uint8_t ink, uint8_t paper):
; sprite n's slot image: frame f, shifted sh (0, 2, 4, 6), its pixels in ink
; (the seat's colour where the frame's block says, else black) on paper (and
; BRIGHT) alone. Narrow (sh 0): zx_tiles' slot TS_SLOT0 + n; wide: spr_wide's
; n, from page C's frames shifted.
_zx_make_bare:
        ld      hl,2
        add     hl,sp
        ld      de,mb_n
        ld      bc,5
        ldir
mb_go:
        ld      a,(mb_sh)
        or      a
        jr      nz,mb_wide
        ; narrow: the frame's 32 bytes, then its 16 attributes (column by column)
        ld      a,(mb_n)
        add     a,TS_SLOT0
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,de
        ld      de,_zx_tiles
        add     hl,de
        push    hl                      ; the slot
        ld      hl,$100 + PAGE_C        ; (the frames: page C's)
        call    _zx_map1
        ld      (mb_was),hl
        ld      a,(mb_f)
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; x32
        ld      de,_spr_bits
        add     hl,de
        pop     de
        ld      bc,32
        ldir                            ; DE: the slot's attributes
        call    mb_pq                   ; C black ink's, B the seat's
        ld      a,(mb_f)
        ld      l,a
        ld      h,0
        add     hl,hl
        push    de
        ld      de,_spr_inks
        add     hl,de
        pop     de
        ld      a,(hl)                  ; column 0's inks
        inc     hl
        push    hl
        call    mb_col8
        pop     hl
        ld      a,(hl)
        call    mb_col8
        ld      hl,(mb_was)
        jp      _zx_map1
mb_col8:                                ; 8 bands of A's inks (bit 0 first) into DE
        ld      l,a
        ld      h,8
mb_c8:  srl     l
        ld      a,c
        jr      nc,mb_c8b
        ld      a,b
mb_c8b: ld      (de),a
        inc     de
        dec     h
        jr      nz,mb_c8
        ret
; C: the attribute with black ink (the paper), B with the seat's ink
mb_pq:  ld      a,(mb_paper)
        ld      c,a
        ld      hl,mb_ink
        or      (hl)
        ld      b,a
        ret

mb_wide:
        ; wide: page C's frame f >> sh, 48 bytes, then 3 inks (a byte a column)
        ld      hl,$100 + PAGE_C        ; page C, the window in
        call    _zx_map1
        ld      (mb_was),hl
        ld      a,(mb_n)
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; x72
        ld      de,_spr_wide
        add     hl,de
        push    hl                      ; the slot
        ld      a,(mb_f)                ; f * 3 + sh / 2 - 1
        ld      l,a
        add     a,a
        add     a,l
        ld      l,a
        ld      a,(mb_sh)
        srl     a
        dec     a
        add     a,l
        ld      l,a
        ld      h,0
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; x17
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,de                   ; x51
        ld      de,_spr_shifted
        add     hl,de
        pop     de
        ld      bc,48
        ldir                            ; DE: the slot's attributes (band by band)
        ld      a,(hl)
        ld      (mw_0),a
        inc     hl
        ld      a,(hl)
        ld      (mw_1),a
        inc     hl
        ld      a,(hl)
        ld      (mw_2),a
        call    mb_pq
        ld      hl,(mw_0)               ; L column 0's inks, H column 1's
        ld      a,8
        ld      (mw_n),a
mb_w8:  srl     l
        ld      a,c
        jr      nc,mb_wa
        ld      a,b
mb_wa:  ld      (de),a
        inc     de
        srl     h
        ld      a,c
        jr      nc,mb_wb
        ld      a,b
mb_wb:  ld      (de),a
        inc     de
        push    hl
        ld      hl,mw_2
        srl     (hl)
        pop     hl
        ld      a,c
        jr      nc,mb_wc
        ld      a,b
mb_wc:  ld      (de),a
        inc     de
        ld      a,(mw_n)
        dec     a
        ld      (mw_n),a
        jr      nz,mb_w8
        ld      hl,(mb_was)
        jp      _zx_map1

; void zx_merge(uint8_t n, uint8_t y, uint8_t c, uint8_t w): sprite n's slot
; image (zx_make_bare's, on bare floor) merged with what lies under its box at
; (y, c), w columns: a block over anything but bare floor takes that block's
; pixels under the sprite's, and its paper (and BRIGHT), the sprite's ink
; where the sprite has pixels, else that block's attribute whole.
_zx_merge:
        ld      hl,2
        add     hl,sp
        ld      de,mg_n
        ld      bc,4
        ldir
mg_start:
        ld      a,(mg_w)
        cp      3
        ld      a,(mg_n)
        jr      z,mg_wide
        add     a,TS_SLOT0              ; narrow: zx_tiles' slot, 2 bytes a line,
        ld      l,a                     ; attributes column by column
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,de
        ld      de,_zx_tiles
        add     hl,de
        ld      (mg_bm),hl
        ld      de,32
        add     hl,de
        ld      (mg_at),hl
        ld      a,2
        ld      (mg_line),a             ; bytes a line
        jr      mg_go
mg_wide:
        ld      l,a                     ; wide: spr_wide's, 3 bytes a line,
        ld      h,0                     ; attributes band by band
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de
        ld      de,_spr_wide
        add     hl,de
        ld      (mg_bm),hl
        ld      de,48
        add     hl,de
        ld      (mg_at),hl
        ld      a,3
        ld      (mg_line),a
mg_go:  xor     a
        ld      (mg_k),a
mg_col: ld      a,(mg_y)
        sub     8
        cp      161
        jp      nc,mg_slow              ; (not the arena's lines: block by block)
        ld      a,(mg_k)                ; column c + k: its 8 bands
        ld      hl,mg_c
        add     a,(hl)
        ld      c,a
        sub     AX
        cp      26
        jp      nc,mg_slow              ; (the wall: block by block)
        ld      l,a
        and     1
        ld      (mg_cb),a               ; the tile's column
        srl     l
        ld      a,(mg_y)
        sub     8
        ld      d,a
        and     15
        ld      (mg_lt),a               ; the tile's line
        ld      a,d
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      h,a
        add     a,a
        add     a,h
        add     a,a
        add     a,a
        add     a,h
        add     a,l
        ld      (mg_kk),a               ; the tile
        xor     a
        ld      (mg_band),a
mg_seg: ld      a,(mg_lt)               ; a piece: to the tile's end, at most
        rrca
        neg
        add     a,8
        ld      e,a
        ld      a,(mg_band)
        neg
        add     a,8
        cp      e
        jr      c,mg_sn
        ld      a,e
mg_sn:  ld      (mg_cnt),a
        ld      a,(mg_kk)
        ld      e,a
        ld      a,(mg_lt)
        ld      b,a
        ld      a,(mg_cb)
        ld      c,a
        call    tile_at
        jr      z,mg_skip               ; bare floor: as made
mg_tb:  push    hl                      ; a band of the tile's: its two bytes, its attribute
        push    de
        ld      a,(de)
        ld      (mg_a),a
        ld      d,(hl)
        inc     hl
        inc     hl
        ld      e,(hl)
        call    mg_merge
        pop     de
        pop     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     de
        ld      a,(mg_band)
        inc     a
        ld      (mg_band),a
        ld      a,(mg_cnt)
        dec     a
        ld      (mg_cnt),a
        jr      nz,mg_tb
        jr      mg_nseg
mg_skip:
        ld      a,(mg_cnt)
        ld      hl,mg_band
        add     a,(hl)
        ld      (hl),a
mg_nseg:
        ld      a,(mg_band)
        cp      8
        jr      nc,mg_ncol
        xor     a                       ; the next row of tiles, from its top
        ld      (mg_lt),a
        ld      a,(mg_kk)
        add     a,13
        ld      (mg_kk),a
        jr      mg_seg
mg_slow:                                ; the wall's column: each block from under
        xor     a
        ld      (mg_band),a
mg_sl:  ld      a,(mg_band)
        add     a,a
        ld      hl,mg_y
        add     a,(hl)
        ld      b,a
        ld      a,(mg_k)
        ld      hl,mg_c
        add     a,(hl)
        ld      c,a
        call    under                   ; D, E its pixels; A its attribute
        ld      (mg_a),a
        call    mg_merge                ; (the wall is never bare floor)
        ld      hl,mg_band
        inc     (hl)
        ld      a,(hl)
        cp      8
        jr      c,mg_sl
mg_ncol:
        ld      hl,mg_k
        inc     (hl)
        ld      a,(mg_w)
        cp      (hl)
        jp      nz,mg_col
        ret

; mg_merge: block (mg_band, mg_k) of the slot merged with D, E (the pixels
; under it) and mg_a (its attribute)
mg_merge:
        ; the slot's two bytes: bm + band * (4 narrow, 6 wide) + k, and + line
        ld      a,(mg_band)
        add     a,a
        ld      c,a                     ; band * 2
        add     a,a                     ; band * 4
        ld      h,a
        ld      a,(mg_w)
        cp      3
        ld      a,h
        jr      nz,mg_b4
        add     a,c                     ; band * 6
mg_b4:  ld      hl,mg_k
        add     a,(hl)
        ld      l,a
        ld      h,0
        push    de
        ld      de,(mg_bm)
        add     hl,de
        pop     de
        ld      a,(hl)                  ; the sprite's first line
        ld      (mg_has),a
        or      d
        ld      (hl),a
        ld      a,(mg_line)
        push    de
        ld      e,a
        ld      d,0
        add     hl,de
        pop     de
        ld      a,(hl)                  ; and its second
        ld      b,a
        ld      a,(mg_has)
        or      b
        ld      (mg_has),a
        ld      a,b
        or      e
        ld      (hl),a
        ; the attribute: narrow at + k * 8 + band, wide at + band * 3 + k
        ld      a,(mg_w)
        cp      3
        jr      z,mg_aw
        ld      a,(mg_k)
        add     a,a
        add     a,a
        add     a,a
        ld      hl,mg_band
        add     a,(hl)
        jr      mg_ao
mg_aw:  ld      a,(mg_band)
        ld      b,a
        add     a,a
        add     a,b
        ld      hl,mg_k
        add     a,(hl)
mg_ao:  ld      e,a
        ld      d,0
        ld      hl,(mg_at)
        add     hl,de
        ld      a,(mg_has)
        or      a
        ld      a,(mg_a)
        jr      z,mg_set                ; no pixels of the sprite's: what's there
        and     $78                     ; its paper and BRIGHT,
        ld      b,a
        ld      a,(hl)
        and     7                       ; the sprite's ink
        or      b
mg_set: ld      (hl),a
        ret

; ---- a bomber's sprite, each drawn pass (gfx.c's spr_flush) ------------------
;
; Each bomber has a record (bombers + n * B_SIZE; IX while it is worked on):
; the box its sprite was last given, what its image was made for, and what it
; was wanted as last pass.

        defc    FLOOR_PAPER = $20       ; (gfx.c's PAPER(G))
        defc    DQ_RING = $5F           ; (dq.asm's: the queue's page, and its
        defc    DQ_MOVE = 244           ; bytes in use with room for a move: 2 entries)
        defc    B_SHOWN = 0             ; its box drawn: line (even), column, width
        defc    B_BY = 1
        defc    B_BC = 2
        defc    B_BW = 3
        defc    B_MFR = 4               ; its image made for: frame, shift, seat,
        defc    B_MSH = 5               ; bare floor, and (not bare) line, column
        defc    B_MSEAT = 6
        defc    B_MBARE = 7
        defc    B_MY = 8
        defc    B_MC = 9
        defc    B_DIRTY = 10            ; drawn under since: made again
        defc    B_BUF = 11              ; which of its two images it shows
        defc    B_KSX = 12              ; wanted last pass: x, y, frame, on, big, seat
        defc    B_KSY = 13
        defc    B_KFR = 14
        defc    B_KON = 15
        defc    B_KBIG = 16
        defc    B_KSEAT = 17
        defc    B_SIZE = 18

bo_tab: defw    bombers, bombers+B_SIZE, bombers+2*B_SIZE, bombers+3*B_SIZE

; A: sprite (bo_n)'s offset in E (D 0)
bo_de:  ld      a,(bo_n)
        ld      e,a
        ld      d,0
        ret

; the box (bo_y, bo_c, bo_w_) over bare floor only? A 1 if so
bo_bare:
        ld      a,(_zx_arena_on)
        or      a
        ld      a,1
        ret     z                       ; a menu: its paper everywhere
        ld      a,(bo_c)
        cp      AX
        jr      c,bb_no
        ld      hl,bo_w_
        add     a,(hl)
        cp      32
        jr      nc,bb_no                ; (into the wall)
        ld      a,(bo_y)
        cp      8
        jr      c,bb_no
        cp      169
        jr      nc,bb_no
        sub     8
        ld      b,a                     ; y - 8
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      l,a
        add     a,a
        add     a,l
        add     a,a
        add     a,a
        add     a,l                     ; tile row x 13
        ld      l,a
        ld      a,(bo_c)
        sub     AX
        ld      c,a
        srl     a
        add     a,l
        ld      l,a
        ld      h,0
        ld      de,_zx_drawn
        add     hl,de                   ; HL: the first tile
        ld      a,(bo_w_)
        add     a,c
        dec     a
        srl     a
        srl     c
        sub     c
        ld      e,a                     ; d: 0 or 1 (a second column of tiles)
        ld      d,0
        call    bb_two
        jr      nz,bb_no
        ld      a,b
        and     15
        ld      a,1
        ret     z                       ; one row of tiles
        ld      bc,13
        add     hl,bc
        call    bb_two
        jr      nz,bb_no
        ld      a,1
        ret
bb_no:  xor     a
        ret
; NZ unless the tiles at HL and HL + DE are bare floor (or none drawn)
bb_two: ld      a,(hl)
        inc     a
        cp      2
        jr      nc,bb_nz
        push    hl
        add     hl,de
        ld      a,(hl)
        pop     hl
        inc     a
        cp      2
        jr      nc,bb_nz
        xor     a
        ret
bb_nz:  or      1
        ret

; the record wanted for sprite bo_n (dq.asm's dq_pr, until its move is
; done): tile A, line B, column C, wide (bo_sh)
bo_pend:
        push    af
        ld      a,(bo_n)
        ld      e,a
        add     a,a
        add     a,a
        add     a,e
        ld      l,a
        ld      h,0
        push    de
        ld      de,dq_pr
        add     hl,de
        pop     de
        ld      (hl),c                  ; column
        inc     hl
        ld      (hl),b                  ; line
        inc     hl
        pop     af
        ld      (hl),a                  ; tile
        inc     hl
        ld      a,(bo_sh)
        or      a
        ld      bc,asm_NIRVANAP_drawW
        jr      nz,bp_w
        ld      bc,asm_NIRVANAP_drawTW
bp_w:   ld      a,e
        or      a
        jr      z,bp_0
        inc     bc
        inc     bc
        inc     bc
        inc     bc                      ; (all but the first: past its SP keeping)
bp_0:   ld      (hl),c
        inc     hl
        ld      (hl),b
        ret

; bo_box: the move's second entry, after the queue's tail (bo_job puts its
; head at the tail and makes both seen): the old box (line, column, width; width
; 0 when none was shown) and the new box's width (0: hidden, bo_nsh 0); and its
; cost for the hook's budget (bt_n, dq.asm's units): the blocks the new box
; leaves uncovered, 2 for each column they are in, and 3. Over 16 blocks (in
; the arena), the old box's tiles are drawn whole instead (the new width's
; bit 7): 4 tiles' cost and 3.
bo_box:
        ld      a,(dq_head)             ; room for its two entries
        ld      b,a
        ld      a,(dq_tail)
        sub     b
        cp      DQ_MOVE+1
        jr      nc,bo_box               ; (the frame interrupt makes it)
        ld      a,(dq_tail)
        add     a,4
        ld      l,a
        ld      h,DQ_RING
        ld      a,3
        ld      (bt_n),a
        ld      a,(ix+B_SHOWN)
        or      a
        jr      nz,bx_old
        ld      (hl),a                  ; (no old box: width 0)
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),a
        ret
bx_old: ld      a,(ix+B_BY)
        ld      (hl),a
        inc     l
        ld      a,(ix+B_BC)
        ld      (hl),a
        inc     l
        ld      a,(ix+B_BW)
        ld      (hl),a
        inc     l
        ld      c,a                     ; C: the columns with blocks to put back
        add     a,a
        add     a,a
        add     a,a
        ld      (bt_n),a                ; the blocks: all of them
        ld      a,(bo_nsh)
        or      a
        jr      z,bx_nw
        ld      a,(bo_w_)
bx_nw:  ld      (hl),a
        or      a
        jr      z,bx_cost               ; (hidden: all of the old box)
        ld      a,(bo_y)                ; the bands in common: 8 - |dy| / 2
        sub     (ix+B_BY)
        jr      nc,bx_dy
        neg
bx_dy:  cp      16
        jr      nc,bx_cost
        rrca
        neg
        add     a,8
        ld      d,a
        ld      a,(ix+B_BC)             ; the columns in common: from max(c0, nc)
        ld      e,a
        ld      a,(bo_c)
        cp      e
        jr      c,bx_lo
        ld      e,a
bx_lo:  ld      a,(ix+B_BC)             ; to min(c0 + w0, nc + nw)
        add     a,(ix+B_BW)
        ld      b,a
        ld      a,(bo_c)
        ld      hl,bo_w_
        add     a,(hl)
        cp      b
        jr      c,bx_hi
        ld      a,b
bx_hi:  sub     e
        jr      c,bx_cost
        jr      z,bx_cost
        ld      b,a
        ld      a,d
        cp      8
        jr      nz,bx_m0
        ld      a,c                     ; (the same lines: those columns have none)
        sub     b
        ld      c,a
bx_m0:  ld      a,(bt_n)
bx_m:   sub     d
        djnz    bx_m
        ld      (bt_n),a
bx_cost:
        ld      a,(_zx_arena_on)
        or      a
        jr      z,bx_c
        ld      a,(bt_n)
        cp      17
        jr      c,bx_c
        ld      a,(dq_tail)             ; most of it: the arena's tiles, whole
        add     a,7
        ld      l,a
        ld      h,DQ_RING
        set     7,(hl)
        ld      a,4*9+3
        ld      (bt_n),a
        ret
bx_c:   ld      a,c                     ; + 2 a column, + 3
        add     a,a
        add     a,3
        ld      hl,bt_n
        add     a,(hl)
        ld      (hl),a
        ret

; the move's head at the tail (A its cost, D 0, E the sprite), then both its
; entries seen by the frame interrupt at once; the sprite waits for it
; (zx_dq_pend)
bo_job: call    bo_de
        ld      hl,_zx_dq_pend
        add     hl,de
        ld      (hl),1
        ld      a,(dq_tail)
        ld      l,a
        ld      h,DQ_RING
        ld      a,(bt_n)
        ld      (hl),a
        inc     l
        ld      (hl),0
        inc     l
        ld      (hl),e
        ld      a,(dq_tail)
        add     a,8
        ld      (dq_tail),a             ; all of it seen at once
        ret

; void zx_bomber(uint8_t n) __z88dk_fastcall: bomber n's sprite as wanted
; (zx_son, zx_sx...): hidden, or its image made again if anything it shows
; changed; then moved, with the tiles its old box covered, by the frame
; interrupt (dq.asm)
_zx_bomber:
        ld      a,l
        ld      (bo_n),a
        ld      e,a
        ld      d,0
        ld      hl,_zx_dq_pend
        add     hl,de
        ld      a,(hl)
        or      a
        ret     nz                      ; its last move not done yet: next pass
        push    ix
        ld      hl,bo_tab
        add     hl,de
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        push    hl
        pop     ix
        ld      hl,_zx_sx               ; what it's wanted as
        add     hl,de
        ld      a,(hl)
        ld      (w_sx),a
        ld      hl,_zx_sy
        add     hl,de
        ld      a,(hl)
        ld      (w_sy),a
        ld      hl,_zx_sfr
        add     hl,de
        ld      a,(hl)
        ld      (w_fr),a
        ld      hl,_zx_son
        add     hl,de
        ld      a,(hl)
        ld      (w_on),a
        ld      hl,_zx_sbig
        add     hl,de
        ld      a,(hl)
        ld      (w_big),a
        ld      hl,_zx_sseat
        add     hl,de
        ld      a,(hl)
        ld      (w_seat),a
        ; as last pass, and nothing drawn under it since? then as it is
        ld      a,(ix+B_DIRTY)
        or      a
        jr      nz,bo_key
        ld      a,(w_sx)
        cp      (ix+B_KSX)
        jr      nz,bo_key
        ld      a,(w_sy)
        cp      (ix+B_KSY)
        jr      nz,bo_key
        ld      a,(w_fr)
        cp      (ix+B_KFR)
        jr      nz,bo_key
        ld      a,(w_on)
        cp      (ix+B_KON)
        jr      nz,bo_key
        ld      a,(w_big)
        cp      (ix+B_KBIG)
        jr      nz,bo_key
        ld      a,(w_seat)
        cp      (ix+B_KSEAT)
        jp      z,bo_out
bo_key: ld      a,(w_sx)
        ld      (ix+B_KSX),a
        ld      a,(w_sy)
        ld      (ix+B_KSY),a
        ld      a,(w_fr)
        ld      (ix+B_KFR),a
        ld      a,(w_on)
        ld      (ix+B_KON),a
        ld      a,(w_big)
        ld      (ix+B_KBIG),a
        ld      a,(w_seat)
        ld      (ix+B_KSEAT),a
        xor     a
        ld      (bo_rb),a
        ld      a,(w_sy)
        and     $FE
        ld      (bo_y),a
        ld      a,(w_sx)
        ld      b,a
        rrca
        rrca
        rrca
        and     $1F
        ld      (bo_c),a
        ld      a,b
        and     6
        ld      (bo_sh),a
        ld      a,2
        jr      z,bo_w2
        inc     a
bo_w2:  ld      (bo_w_),a
        ld      a,(w_on)
        or      a
        jp      z,bo_hide
        ld      a,(w_big)
        or      a
        jp      nz,bo_hide              ; (the big bomber: tiles)
        ld      a,(bo_c)                ; (past the right, or the bottom: the engine's
        ld      hl,bo_w_                ; tables end there)
        add     a,(hl)
        cp      33
        jp      nc,bo_hide
        ld      a,(bo_y)
        cp      177
        jp      nc,bo_hide
        call    bo_bare
        ld      (bo_bb),a
        ; made again?
        ld      a,(ix+B_DIRTY)
        or      a
        jr      nz,bo_make
        ld      a,(w_fr)
        cp      (ix+B_MFR)
        jr      nz,bo_make
        ld      a,(bo_sh)
        cp      (ix+B_MSH)
        jr      nz,bo_make
        ld      a,(w_seat)
        cp      (ix+B_MSEAT)
        jr      nz,bo_make
        ld      a,(bo_bb)
        cp      (ix+B_MBARE)
        jr      nz,bo_make
        or      a
        jp      nz,bo_place             ; bare floor, as made
        ld      a,(bo_y)
        cp      (ix+B_MY)
        jr      nz,bo_make
        ld      a,(bo_c)
        cp      (ix+B_MC)
        jp      z,bo_place
bo_make:
        ld      a,1
        ld      (bo_rb),a
        ld      a,(ix+B_BUF)
        xor     1
        ld      (ix+B_BUF),a            ; the other image: the engine may be drawing this one
        call    bo_slot
        ld      (mb_n),a
        ld      a,(w_fr)
        ld      (mb_f),a
        ld      a,(bo_sh)
        ld      (mb_sh),a
        ld      a,(w_seat)
        ld      e,a
        ld      d,0
        ld      hl,_zx_seat_ink
        add     hl,de
        ld      a,(hl)
        ld      (mb_ink),a
        ld      a,(_zx_arena_on)
        or      a
        ld      a,FLOOR_PAPER
        jr      nz,bo_paper
        ld      a,(_zx_scr_paper)
bo_paper:
        ld      (mb_paper),a
        call    mb_go
        ld      a,(bo_bb)
        or      a
        jr      nz,bo_made
        call    bo_slot
        ld      (mg_n),a
        ld      a,(bo_y)
        ld      (mg_y),a
        ld      a,(bo_c)
        ld      (mg_c),a
        ld      a,(bo_w_)
        ld      (mg_w),a
        call    mg_start
bo_made:
        ld      a,(w_fr)
        ld      (ix+B_MFR),a
        ld      a,(w_seat)
        ld      (ix+B_MSEAT),a
        ld      a,(bo_sh)
        ld      (ix+B_MSH),a
        ld      a,(bo_bb)
        ld      (ix+B_MBARE),a
        ld      a,(bo_y)
        ld      (ix+B_MY),a
        ld      a,(bo_c)
        ld      (ix+B_MC),a
        ld      (ix+B_DIRTY),0
bo_place:
        ld      a,(bo_rb)               ; as it is? then nothing to do
        or      a
        jr      nz,bo_move
        ld      a,(ix+B_SHOWN)
        or      a
        jr      z,bo_move
        ld      a,(bo_y)
        cp      (ix+B_BY)
        jr      nz,bo_move
        ld      a,(bo_c)
        cp      (ix+B_BC)
        jr      nz,bo_move
        ld      a,(bo_w_)
        cp      (ix+B_BW)
        jr      z,bo_out
bo_move:
        ld      a,(bo_y)
        add     a,8
        ld      b,a
        ld      a,(bo_c)
        ld      c,a
        call    bo_slot
        ld      h,a
        ld      a,(bo_sh)
        or      a
        ld      a,h
        jr      nz,bo_tile
        add     a,TS_SLOT0
bo_tile:
        call    bo_pend
        ld      a,1
        ld      (bo_nsh),a
        call    bo_box
        call    bo_job
        ld      (ix+B_SHOWN),1
        ld      a,(bo_y)
        ld      (ix+B_BY),a
        ld      a,(bo_c)
        ld      (ix+B_BC),a
        ld      a,(bo_w_)
        ld      (ix+B_BW),a
bo_out: pop     ix
        ret
bo_hide:
        ld      a,(ix+B_SHOWN)
        or      a
        jr      z,bo_out
        xor     a
        ld      (bo_sh),a
        ld      (bo_nsh),a
        ld      bc,0                    ; line 0: nowhere
        call    bo_pend
        call    bo_box
        call    bo_job
        ld      (ix+B_SHOWN),0
        jr      bo_out

; A: the bomber's image slot (IX's), n + 6 x its buffer (zx_tiles' TS_SLOT0 +
; it, or spr_wide's it)
bo_slot:
        ld      a,(ix+B_BUF)
        or      a
        ld      a,(bo_n)
        ret     z
        add     a,6
        ret

; void zx_spr_forget(void): a new screen: no box drawn, every image to make
_zx_spr_forget:
        ld      hl,bombers
        ld      de,B_SIZE
        ld      b,4
sf_l:   ld      (hl),0                  ; B_SHOWN
        push    hl
        ld      a,NONE
        ld      c,B_MFR
        call    sf_at
        ld      a,1
        ld      c,B_DIRTY
        call    sf_at
        pop     hl
        add     hl,de
        djnz    sf_l
        ret
sf_at:  push    hl
        push    bc
        ld      b,0
        add     hl,bc
        ld      (hl),a
        pop     bc
        pop     hl
        ret

; void gfx_tile(uint8_t c, uint8_t r, uint8_t tile) (gfx.h): the arena's
; tile c, r drawn as `tile`: in zx_drawn and zx_dph (its phase now), queued
; for the frame interrupt, the bombers over it told (sprites_over), and on
; the animation list if its kind animates and it isn't there yet
        defc    ANIM_MAX = 48           ; (gfx.c's)
_gfx_tile:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; c
        inc     hl
        ld      b,(hl)                  ; r
        inc     hl
        ld      a,(hl)
        ld      (gt_t),a                ; the tile
        ld      a,b                     ; k = r * 13 + c
        add     a,a
        add     a,b
        add     a,a
        add     a,a
        add     a,b
        add     a,c
        ld      e,a
        ld      d,0
        ld      hl,_zx_drawn
        add     hl,de
        ld      a,(gt_t)
        ld      (hl),a
        ld      a,(_frame_count)        ; its phase: (jiffies >> 3) & 3
        rrca
        rrca
        rrca
        and     3
        ld      (gt_ph),a
        ld      hl,_zx_dph
        add     hl,de
        ld      (hl),a
        push    bc
        ld      a,(gt_t)                ; animated, not on the list, room: on it
        ld      l,a
        ld      h,0
        ld      bc,_zx_anim_flag
        add     hl,bc
        ld      a,(hl)
        or      a
        jr      z,gt_q
        ld      hl,_zx_anim_in
        add     hl,de
        ld      a,(hl)
        or      a
        jr      nz,gt_q
        ld      a,(_zx_anim_n)
        cp      ANIM_MAX
        jr      nc,gt_q
        ld      (hl),1
        ld      c,a
        ld      b,0
        ld      hl,_zx_anim_k
        add     hl,bc
        ld      (hl),e
        inc     a
        ld      (_zx_anim_n),a
gt_q:   pop     bc
        ld      a,(gt_t)                ; tile_bt[tile * 4 + phase]
        add     a,a
        add     a,a
        ld      hl,gt_ph
        add     a,(hl)
        ld      e,a
        ld      d,0
        ld      hl,_tile_bt
        add     hl,de
        ld      a,b                     ; its first line: (1 + 2r) x 8
        add     a,a
        inc     a
        add     a,a
        add     a,a
        add     a,a
        ld      b,a
        add     a,8
        ld      d,a                     ; (the engine's)
        ld      a,c                     ; its column: 5 + 2c
        add     a,a
        add     a,AX
        ld      c,a
        ld      e,a
        ld      a,(hl)
        push    bc
        call    dq_put
        pop     bc
        jr      so_go

; void zx_sprites_over(uint8_t col, uint8_t row): a tile drawn at (col, row)
; (character units, 2x2): the bombers whose boxes it touches take what's
; under them again (their images made again)
_zx_sprites_over:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; col
        inc     hl
        ld      a,(hl)
        add     a,a
        add     a,a
        add     a,a
        ld      b,a                     ; its first line
so_go:  push    ix
        ld      ix,bombers
        ld      h,4
so_l:   ld      a,(ix+B_SHOWN)
        or      a
        jr      z,so_next
        ld      a,c                     ; col + 2 > box_c
        add     a,2
        cp      (ix+B_BC)
        jr      c,so_next
        jr      z,so_next
        ld      a,(ix+B_BC)             ; col < box_c + box_w
        add     a,(ix+B_BW)
        ld      l,a
        ld      a,c
        cp      l
        jr      nc,so_next
        ld      a,b                     ; y + 16 > box_y
        add     a,16
        cp      (ix+B_BY)
        jr      c,so_next
        jr      z,so_next
        ld      a,(ix+B_BY)             ; y < box_y + 16
        add     a,16
        ld      l,a
        ld      a,b
        cp      l
        jr      nc,so_next
        ld      (ix+B_DIRTY),1
so_next:
        ld      de,B_SIZE
        add     ix,de
        dec     h
        jr      nz,so_l
        pop     ix
        ret

; void zx_anim_step(void): the animated tiles redrawn for the phase, two at
; most (gfx.c's list: a tile that no longer animates leaves it)
_zx_anim_step:
        ld      a,(_frame_count)
        rrca
        rrca
        rrca
        and     3
        ld      (an_ph),a
        ld      a,2
        ld      (an_left),a
        ld      a,(_zx_anim_n)
        ld      (an_cnt),a
an_l:   ld      a,(an_cnt)
        or      a
        ret     z
        dec     a
        ld      (an_cnt),a
        ld      a,(_zx_anim_n)
        ld      b,a
        ld      a,(_zx_anim_i)
        cp      b
        jr      c,an_i
        xor     a
        ld      (_zx_anim_i),a
an_i:   ld      e,a
        ld      d,0
        ld      hl,_zx_anim_k
        add     hl,de
        ld      c,(hl)                  ; k
        ld      (an_kp),hl
        ld      b,0
        ld      hl,_zx_drawn
        add     hl,bc
        ld      a,(hl)                  ; t
        cp      NONE
        jr      z,an_drop
        ld      e,a
        ld      d,0
        ld      hl,_zx_anim_flag
        add     hl,de
        ld      a,(hl)
        or      a
        jr      nz,an_lives
an_drop:                                ; not animated now: the last in its place
        ld      hl,_zx_anim_in
        add     hl,bc
        ld      (hl),0
        ld      hl,_zx_anim_n
        dec     (hl)
        ld      a,(hl)
        ld      e,a
        ld      d,0
        ld      hl,_zx_anim_k
        add     hl,de
        ld      a,(hl)
        ld      hl,(an_kp)
        ld      (hl),a
        jr      an_l
an_lives:
        ld      hl,_zx_dph
        add     hl,bc
        ld      a,(an_ph)
        cp      (hl)
        jr      z,an_next
        ld      (hl),a                  ; this phase now
        ld      a,e
        ld      (an_kind),a
        ld      a,e                     ; t * 4 + ph: its tile
        add     a,a
        add     a,a
        ld      hl,an_ph
        add     a,(hl)
        ld      e,a
        ld      d,0
        ld      hl,_tile_bt
        add     hl,de
        ld      a,(hl)
        push    af
        ld      a,c                     ; k: its row and column (k / 13, k % 13)
        ld      d,0
an_div: cp      13
        jr      c,an_dv
        sub     13
        inc     d
        jr      an_div
an_dv:  add     a,a
        add     a,AX
        ld      e,a                     ; the column
        ld      a,d
        add     a,a
        inc     a                       ; (AY 1)
        ld      d,a                     ; the row
        pop     af
        push    de
        push    af
        ld      a,d
        add     a,a
        add     a,a
        add     a,a
        add     a,8
        ld      d,a                     ; the engine's line
        ld      hl,(an_kind)            ; (its kind: only the attributes change?)
        ld      h,0
        push    de
        ld      de,_tile_anim_attr
        add     hl,de
        pop     de
        ld      c,(hl)
        pop     af
        call    dq_putc
        pop     de
        ld      c,e
        ld      a,d
        add     a,a
        add     a,a
        add     a,a
        ld      b,a
        call    so_go
        ld      hl,an_left
        dec     (hl)
        jr      z,an_out
an_next:
        ld      hl,_zx_anim_i
        inc     (hl)
        jp      an_l
an_out: ld      hl,_zx_anim_i
        inc     (hl)
        ret

        SECTION bss_user
an_ph:  defs    1
an_kind: defs   1
gt_t:   defs    1                       ; (gfx_tile's)
gt_ph:  defs    1
an_left: defs   1
an_cnt: defs    1
an_kp:  defs    2
bo_n:   defs    1
bo_y:   defs    1
bo_c:   defs    1
bo_sh:  defs    1
bo_w_:  defs    1
bo_bb:  defs    1
bo_rb:  defs    1                       ; its image made again this pass
bo_nsh: defs    1                       ; shown at its new box (not hidden)
bt_n:   defs    1                       ; a move's cost
w_sx:   defs    1                       ; what the bomber is wanted as
w_sy:   defs    1
w_fr:   defs    1
w_on:   defs    1
w_big:  defs    1
w_seat: defs    1
bombers: defs   4*B_SIZE                ; the bombers' records
mw_0:   defs    1                       ; (make's wide inks: 0 and 1 a word)
mw_1:   defs    1
mw_2:   defs    1
mw_n:   defs    1
mg_n:   defs    1
mg_y:   defs    1
mg_c:   defs    1
mg_w:   defs    1
mg_bm:  defs    2
mg_at:  defs    2
mg_line: defs   1
mg_band: defs   1
mg_k:   defs    1
mg_cb:  defs    1
mg_lt:  defs    1
mg_kk:  defs    1
mg_cnt: defs    1
mg_a:   defs    1
mg_has: defs    1
rb_y0:  defs    1
rb_c0:  defs    1
rb_w0:  defs    1
rb_ny:  defs    1
rb_nc:  defs    1
rb_nw:  defs    1
rb_a:   defs    1
rr_cb:  defs    1                       ; (rr_run's)
rt_r:   defs    1                       ; (rb_tiles')
rt_nr:  defs    1
rt_k0:  defs    1
rt_k1:  defs    1
rt_k:   defs    1
rr_lt:  defs    1
rr_k:   defs    1
rr_fa:  defs    1
mb_n:   defs    1
mb_f:   defs    1
mb_sh:  defs    1
mb_ink: defs    1
mb_paper: defs  1
mb_was: defs    2
