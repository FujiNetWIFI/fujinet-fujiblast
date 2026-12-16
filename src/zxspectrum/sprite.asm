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

        PUBLIC  _zx_under, _zx_restore_box, _zx_make_bare, _zx_merge, _zx_bomber
        PUBLIC  _zx_sprites_over, _zx_anim_step, _zx_spr_forget
        EXTERN  _zx_anim_k, _zx_anim_n, _zx_anim_i, _zx_anim_flag, _frame_count
        EXTERN  _zx_dq_pend, dq_pr, dq_put, dq_head, dq_tail, _zx_sbig
        EXTERN  _zx_son, _zx_sx, _zx_sy, _zx_sfr, _zx_sseat, _zx_seat_ink
        EXTERN  asm_NIRVANAP_drawW, asm_NIRVANAP_drawTW
        EXTERN  attribs, deltas, _zx_map1
        EXTERN  _zx_drawn, _zx_dph, _zx_arena_on, _zx_scr_paper, _zx_floor_attr
        EXTERN  _zx_tiles, _tile_bt, _cell_wall, _cell_wall8
        EXTERN  _spr_bits, _spr_inks, _spr_wide, _spr_shifted

        defc    AX = 5
        defc    NONE = $FF
        defc    T_FLOOR = 0
        defc    TS_SLOT0 = 38           ; (gfxdata.h: checked by gfx.c)
        defc    TS_PAPER = 50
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
        ld      a,(un_col)              ; + the column's 8
        add     a,e
        add     a,32                    ; (the attributes follow the bitmap)
        ld      e,a
        ld      d,0
        add     hl,de
        pop     de
        ld      a,(hl)
        ret

; (the tile's column times 8, for its attributes: set before un_arena's last lines)
un_col: defb    0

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
        call    under_c
        pop     hl
        ld      (hl),d
        inc     hl
        ld      (hl),e
        ld      l,a
        ret

; under, with the tile column's attribute offset (8 a column) set first
under_c:
        ld      a,c
        sub     AX
        and     1
        add     a,a
        add     a,a
        add     a,a
        ld      (un_col),a
        jp      under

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

; void zx_restore_box(uint8_t y0, uint8_t c0, uint8_t w0, uint8_t ny, uint8_t nc,
; uint8_t nw): the blocks of the box at (y0, c0), w0 columns wide and 16
; lines tall, that the box at (ny, nc, nw) doesn't cover, as the screen has
; them without sprites
_zx_restore_box:
        ld      hl,2
        add     hl,sp
        ld      de,rb_y0
        ld      bc,6
        ldir
rb_go:
        ld      a,(rb_y0)
        ld      b,a
        ld      e,8                     ; bands
rb_band:
        ld      a,b
        cp      191
        jr      nc,rb_done              ; (off the bottom)
        ld      a,(rb_c0)
        ld      c,a
        ld      a,(rb_w0)
        ld      d,a
rb_col:
        ld      a,c
        cp      32
        jr      nc,rb_next              ; (off the right)
        ld      a,(rb_ny)               ; under the new box?
        neg
        add     a,b
        cp      16
        jr      nc,rb_put
        ld      a,(rb_nc)
        neg
        add     a,c
        ld      hl,rb_nw
        cp      (hl)
        jr      c,rb_next
rb_put:
        push    de
        call    under_c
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
rb_next:
        inc     c
        dec     d
        jr      nz,rb_col
        inc     b
        inc     b
        dec     e
        jr      nz,rb_band
rb_done:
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
mg_go:
        xor     a
        ld      (mg_band),a
mg_bands:
        xor     a
        ld      (mg_k),a
mg_cols:
        ; the block: line y + band * 2, column c + k
        ld      a,(mg_band)
        add     a,a
        ld      hl,mg_y
        add     a,(hl)
        ld      b,a
        ld      a,(mg_k)
        ld      hl,mg_c
        add     a,(hl)
        ld      c,a
        call    under_c                 ; D, E its pixels; A its attribute
        ld      (mg_a),a
        ld      a,d
        or      e
        jr      nz,mg_merge             ; pixels under it: not bare floor
        ld      a,(_zx_arena_on)
        or      a
        jr      z,mg_next               ; (a menu: its paper, as the slot has)
        ld      a,(_zx_floor_attr)
        ld      hl,mg_a
        cp      (hl)
        jr      z,mg_next               ; bare floor: as made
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
mg_next:
        ld      hl,mg_k
        inc     (hl)
        ld      a,(mg_w)
        cp      (hl)
        jp      nz,mg_cols
        ld      hl,mg_band
        inc     (hl)
        ld      a,(hl)
        cp      8
        jp      nz,mg_bands
        ret

; ---- a bomber's sprite, each drawn pass (gfx.c's spr_flush) ------------------
;
; Each bomber has a record (bombers + n * B_SIZE; IX while it is worked on):
; the box its sprite was last given, what its image was made for, and what it
; was wanted as last pass.

        defc    FLOOR_PAPER = $20       ; (gfx.c's PAPER(G))
        defc    DQ_RING = $5F           ; (dq.asm's: the queue's page, and its
        defc    DQ_MOVE = 232           ; bytes in use with room for a move: 5 entries)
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

; The tiles to put back where the old box was, written into the queue after
; its tail (bo_job then puts the move's head there and makes it all seen): the
; arena's tiles the old box touched that the new box (bo_y, bo_c, bo_w_; none
; when bo_nsh is 0) doesn't cover whole; on a menu, its paper.
bo_tiles:
        ld      a,(dq_head)             ; room for a move: its head and 4 tiles
        ld      b,a
        ld      a,(dq_tail)
        sub     b
        cp      DQ_MOVE+1
        jr      nc,bo_tiles             ; (the frame interrupt makes it)
        ld      a,(dq_tail)
        add     a,4
        ld      (bt_t),a
        xor     a
        ld      (bt_n),a
        ld      a,(ix+B_SHOWN)
        or      a
        ret     z                       ; (no old box)
        ld      a,(ix+B_BY)
        ld      (bt_y),a
        ld      a,(ix+B_BC)
        ld      (bt_c),a
        ld      a,(ix+B_BW)
        ld      (bt_w),a
        ld      a,(_zx_arena_on)
        or      a
        jp      z,bt_menu
        ld      a,(bt_y)                ; tile rows: (y - 8) >> 4, and the next if
        sub     8                       ; not on one
        ld      b,a
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      (bt_r),a
        ld      a,b
        and     15
        ld      a,1
        jr      z,bt_r1
        inc     a
bt_r1:  ld      (bt_nr),a
        ld      a,(bt_c)                ; tile columns: (c - 5) >> 1 to (c + w - 6) >> 1
        sub     AX
        ld      b,a
        srl     a
        ld      (bt_c0),a
        ld      a,(bt_w)
        add     a,b
        dec     a
        srl     a
        ld      (bt_c1),a
bt_row: ld      a,(bt_r)
        cp      11
        ret     nc                      ; (past the arena)
        ld      a,(bt_c0)
        ld      (bt_k),a
bt_col: ld      a,(bt_k)
        cp      13
        jr      nc,bt_nrow
        call    bt_one
        ld      hl,bt_k
        ld      a,(bt_c1)
        cp      (hl)
        jr      z,bt_nrow
        inc     (hl)
        jr      bt_col
bt_nrow:
        ld      hl,bt_r
        inc     (hl)
        ld      hl,bt_nr
        dec     (hl)
        jr      nz,bt_row
        ret
; tile (bt_r, bt_k): onto the move's, unless the new box covers it whole
bt_one: ld      a,(bt_k)
        add     a,a
        add     a,AX
        ld      c,a                     ; its column
        ld      a,(bt_r)
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        add     a,8
        ld      b,a                     ; its first line
        ld      a,(bo_nsh)
        or      a
        jr      z,bo_add
        ld      a,(bo_y)
        cp      b
        jr      nz,bo_add
        ld      a,(bo_c)
        cp      c
        jr      z,bo_cin
        jr      nc,bo_add               ; (starts right of it)
bo_cin: ld      hl,bo_w_
        add     a,(hl)                  ; the new box's end
        ld      h,a
        ld      a,c
        add     a,2
        cp      h
        jr      z,bo_none
        jr      nc,bo_add
bo_none:
        ret                             ; covered: the sprite is drawn over it
bo_add: ld      a,(bt_r)                ; k = r * 13 + column
        ld      l,a
        add     a,a
        add     a,l
        add     a,a
        add     a,a
        add     a,l
        ld      hl,bt_k
        add     a,(hl)
        ld      e,a
        ld      d,0
        ld      hl,_zx_drawn
        add     hl,de
        ld      a,(hl)                  ; its kind
        cp      NONE
        jr      nz,bo_kind
        xor     a                       ; (none drawn yet: floor, phase 0)
        ld      l,a
        jr      bo_ph
bo_kind:
        push    af
        ld      hl,_zx_dph
        add     hl,de
        ld      a,(hl)                  ; its phase
        pop     hl
        ld      l,h                     ; L: the kind
bo_ph:  ld      h,0                     ; tile_bt[kind * 4 + phase]
        add     hl,hl
        add     hl,hl
        ld      e,a
        ld      d,0
        add     hl,de
        ld      de,_tile_bt
        add     hl,de
        ld      a,(hl)
        ld      d,b
        ld      e,c
        ld      b,a
        ld      a,d
        add     a,8
        ld      d,a                     ; the engine's line
        ld      a,b
; bt_put: tile A at line D, column E, the move's next
bt_put: push    af
        ld      a,(bt_n)
        cp      4
        jr      nc,bt_full              ; (a box touches 4 at most)
        inc     a
        ld      (bt_n),a
        ld      a,(bt_t)
        ld      l,a
        add     a,4
        ld      (bt_t),a
        ld      h,DQ_RING
        pop     af
        ld      (hl),a
        inc     l
        ld      (hl),d
        inc     l
        ld      (hl),e
        ret
bt_full:
        pop     af
        ret
; a menu: its paper over the old box, unless the new one is the same
bt_menu:
        ld      a,(bt_y)
        cp      8
        ret     c                       ; (row 0: never)
        ld      a,(bo_nsh)
        or      a
        jr      z,bm_go
        ld      a,(bo_y)
        ld      hl,bt_y
        cp      (hl)
        jr      nz,bm_go
        ld      a,(bo_c)
        ld      hl,bt_c
        cp      (hl)
        jr      nz,bm_go
        ld      a,(bo_w_)
        ld      hl,bt_w
        cp      (hl)
        ret     z
bm_go:  ld      a,(_zx_scr_paper)       ; the paper tile's attributes
        ld      hl,bm_paper
        cp      (hl)
        jr      z,bm_same
        ld      (hl),a
        ld      hl,_zx_tiles+TS_PAPER*48+32
        ld      b,16
bm_f:   ld      (hl),a
        inc     hl
        djnz    bm_f
bm_same:
        ld      a,(bt_y)
        add     a,8
        ld      d,a
        ld      a,(bt_c)
        ld      e,a
        ld      a,TS_PAPER
        call    bt_put
        ld      a,(bt_w)
        cp      3
        ret     nz
        ld      a,(bt_y)
        add     a,8
        ld      d,a
        ld      a,(bt_c)
        inc     a
        ld      e,a
        ld      a,TS_PAPER
        jp      bt_put

; the move's head at the tail (D 0, E the sprite, A its tiles), then all of it
; seen by the frame interrupt at once; the sprite waits for it (zx_dq_pend)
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
        ld      a,(bt_t)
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
        call    bo_tiles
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
        call    bo_tiles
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
        pop     af
        call    dq_put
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
bt_y:   defs    1
bt_c:   defs    1
bt_w:   defs    1
bt_r:   defs    1
bt_nr:  defs    1
bt_c0:  defs    1
bt_c1:  defs    1
bt_k:   defs    1
bm_paper: defs  1
bt_t:   defs    1                       ; the move's next tile entry, and how many
bt_n:   defs    1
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
mg_a:   defs    1
mg_has: defs    1
rb_y0:  defs    1
rb_c0:  defs    1
rb_w0:  defs    1
rb_ny:  defs    1
rb_nc:  defs    1
rb_nw:  defs    1
rb_a:   defs    1
mb_n:   defs    1
mb_f:   defs    1
mb_sh:  defs    1
mb_ink: defs    1
mb_paper: defs  1
mb_was: defs    2
