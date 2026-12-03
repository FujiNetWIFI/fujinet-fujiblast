; exwalk.asm -- move.c's other players walked on between states, for the
; Adam and the MSX (PLAT_EX_ASM): their drawing runs right at a frame's
; edge, where the C's few hundred cycles a seat cost a quarter of the
; redraws.
;
;   void ex_reset(void)                 a new arena: all news
;   void ex_news(void)                  a state came
;   void ex_at(uint8_t s)               (__z88dk_fastcall, s in L) where to
;                                       draw seat s heading for: ex_tx, ex_ty
;
; News (a state that moves a seat, turns it or stops it) puts it where the
; server says; if it was going the same way the news before (walking a
; path, not a bot's dither), it walks on from there along its lane at its
; speed, to the next tile's edge, and across that tile if it is open, for
; EX_JIFFIES at most. IX and IY are kept.

        SECTION code_user

        PUBLIC  _ex_reset, _ex_news, _ex_at, _ex_tx, _ex_ty
        EXTERN  _st, _frame_count, _pend_tile

        defc    SEATS        = 4
        defc    ARENA_W      = 13
        defc    ARENA_H      = 11
        defc    UNIT         = 16
        defc    OFF_MAP      = 88
        defc    OFF_PLAYERS  = 16
        defc    PLAYER_SIZE  = 10
        defc    P_DIR        = 2
        defc    P_SPEED      = 6
        defc    DIR_RIGHT    = 1
        defc    DIR_DOWN     = 2
        defc    DIR_LEFT     = 3
        defc    T_PILLAR     = 1
        defc    T_DUD        = 5
        defc    EX_JIFFIES   = 30

        ; a seat's bytes in ext: ext + s + one of these
        defc    ROOM = 0                ; 1 + the units it may walk on; 0: none
        defc    J    = SEATS            ; the jiffy of its news
        defc    SX   = 2 * SEATS        ; its P_X, P_Y, P_DIR as last seen
        defc    SY   = 3 * SEATS
        defc    SD   = 4 * SEATS

_ex_reset:
        ld      hl,ext + SD             ; (no P_DIR is FFh: news)
        ld      b,SEATS
ex_reset_l:
        ld      (hl),$FF
        inc     hl
        djnz    ex_reset_l
        ret

_ex_news:
        push    ix
        ld      ix,ext
        ld      hl,_st + OFF_PLAYERS
        ld      b,SEATS
ex_news_seat:
        ld      c,(hl)                  ; P_X
        inc     hl
        ld      d,(hl)                  ; P_Y
        inc     hl
        ld      e,(hl)                  ; P_DIR
        ld      a,c
        cp      (ix + SX)
        jr      nz,ex_news_new
        ld      a,d
        cp      (ix + SY)
        jr      nz,ex_news_new
        ld      a,e
        cp      (ix + SD)
        jr      z,ex_news_next
ex_news_new:
        ld      a,e
        sub     (ix + SD)               ; Z: the way it went last news
        ld      (ix + SX),c
        ld      (ix + SY),d
        ld      (ix + SD),e
        ld      (ix + ROOM),0
        jr      nz,ex_news_stamp
        bit     2,e                     ; P_DIR_MOVING
        jr      z,ex_news_stamp
        push    bc
        push    hl
        call    room
        pop     hl
        pop     bc
        ld      (ix + ROOM),a
ex_news_stamp:
        ld      a,(_frame_count)
        ld      (ix + J),a
ex_news_next:
        ld      de,PLAYER_SIZE - 2      ; P_DIR to the next seat's P_X
        add     hl,de
        inc     ix
        djnz    ex_news_seat
        pop     ix
        ret

; C x, D y, E P_DIR: A = 1 + the units it may walk on (0 off its lane).
; B the way, C the units to the next edge; H the lane's tile, L along.
room:
        ld      a,e
        and     3
        ld      b,a
        rra                             ; carry: along x
        jr      nc,room_v
        ld      l,c
        ld      h,d
        jr      room_lane
room_v:
        ld      l,d
        ld      h,c
room_lane:
        ld      a,h
        and     15
        jr      nz,room_off
        srl     h
        srl     h
        srl     h
        srl     h
        ld      a,b
        cp      DIR_RIGHT
        jr      z,room_pos
        cp      DIR_DOWN
        jr      z,room_pos
        ld      a,l                     ; back: to the edge behind
        and     15
        ld      c,a
        ld      a,l
        srl     a
        srl     a
        srl     a
        srl     a
        dec     a                       ; the tile past it (FFh: off the arena)
        jr      room_look
room_pos:
        ld      a,l                     ; on: to the edge ahead
        neg
        and     15
        ld      c,a
        add     a,l
        srl     a
        srl     a
        srl     a
        srl     a
        inc     a
room_look:
        ld      l,a                     ; L the tile along, H across
        bit     0,b
        jr      z,room_vt
        ld      e,l                     ; E column, D row
        ld      d,h
        jr      room_chk
room_vt:
        ld      e,h
        ld      d,l
room_chk:
        ld      a,e
        cp      ARENA_W
        jr      nc,room_shut
        ld      a,d
        cp      ARENA_H
        jr      nc,room_shut
        add     a,a                     ; row * 13 + column
        add     a,d
        add     a,a
        add     a,a
        add     a,d
        add     a,e
        ld      e,a
        ld      a,(_pend_tile)
        cp      e
        jr      z,room_shut
        ld      d,0
        ld      hl,_st + OFF_MAP
        add     hl,de
        ld      a,(hl)
        sub     T_PILLAR                ; a pillar, a block, burning, a bomb, a dud
        cp      T_DUD - T_PILLAR + 1
        jr      c,room_shut
        ld      a,c
        add     a,UNIT + 1
        ret
room_shut:
        ld      a,c
        inc     a
        ret
room_off:
        xor     a
        ret

_ex_at:
        ld      c,l                     ; BC the seat
        ld      b,0
        ld      a,l                     ; its bytes: s * PLAYER_SIZE
        add     a,a
        add     a,a
        add     a,l
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,_st + OFF_PLAYERS
        add     hl,de
        ld      a,(hl)
        ld      (_ex_tx),a
        inc     hl
        ld      a,(hl)
        ld      (_ex_ty),a
        inc     hl
        ex      de,hl                   ; DE: P_DIR
        ld      hl,ext + ROOM
        add     hl,bc
        ld      a,(hl)
        or      a
        ret     z
        ld      b,a                     ; B: 1 + the room
        ld      a,l                     ; HL: its jiffy
        add     a,J
        ld      l,a
        jr      nc,ex_at_j
        inc     h
ex_at_j:
        ld      a,(_frame_count)
        sub     (hl)                    ; jiffies since its news
        cp      EX_JIFFIES + 1
        jr      c,ex_at_k
        ld      a,EX_JIFFIES
ex_at_k:
        ld      c,a                     ; C: them; the units, (SPEED_BASE + lv * SPEED_STEP) / 16 a jiffy
        ld      hl,P_SPEED - P_DIR
        add     hl,de
        ld      l,(hl)                  ; L: lv
        bit     2,l
        jr      z,ex_at_lv
        add     a,c
        jr      ex_at_cap
ex_at_lv:
        ld      h,c
        srl     h
        bit     1,l
        jr      z,ex_at_lv1
        add     a,h                     ; + k / 2
ex_at_lv1:
        srl     h
        bit     0,l
        jr      z,ex_at_cap
        add     a,h                     ; + k / 4
ex_at_cap:
        cp      b
        jr      c,ex_at_go
        ld      a,b
        dec     a
ex_at_go:
        ld      c,a                     ; C: how far on
        ld      a,(de)
        and     3
        ld      hl,_ex_tx
        cp      DIR_RIGHT
        jr      z,ex_at_add
        cp      DIR_LEFT
        jr      z,ex_at_sub
        ld      hl,_ex_ty
        cp      DIR_DOWN
        jr      z,ex_at_add
ex_at_sub:
        ld      a,(hl)
        sub     c
        ld      (hl),a
        ret
ex_at_add:
        ld      a,(hl)
        add     a,c
        ld      (hl),a
        ret

        SECTION bss_user

_ex_tx: defs    1
_ex_ty: defs    1
ext:    defs    5 * SEATS
