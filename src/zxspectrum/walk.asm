; walk.asm -- move.c's own walking (mv_step, PLAT_MV_ASM) in Z80: the player's
; walker, a jiffy at a time, exactly as the C (and so as the server's
; internal/game/move.go); tools/movetest/mvparity.c checks the two agree.
;
;   uint8_t mv_step(uint8_t d, uint8_t lv)   one jiffy toward d (NONE: still)
;                                            at speed level lv: 1 if it moved
;   uint8_t plat_walk(uint8_t lv)            play.c's walking (PLAT_WALK_ASM):
;                                            plat_steps jiffies of try_dirs, the
;                                            stick (inp_dir) to a direction; 1 if
;                                            any moved (tools/movetest/pwparity.c)
;
; zsdcc's call: arguments pushed right to left, a byte as one byte; the result
; in L; IX and IY kept.

        SECTION code_user

        PUBLIC  _mv_step, _plat_walk
        EXTERN  _mv_x, _mv_y, _mv_dir, _mv_acc, _mv_bump, _pend_tile, _st
        EXTERN  _inp_dir, _plat_steps

        defc    NONE = $FF
        defc    DIR_RIGHT = 1           ; (proto.h)
        defc    DIR_DOWN = 2
        defc    DIR_LEFT = 3
        defc    ARENA_W = 13
        defc    ARENA_H = 11
        defc    OFF_MAP = 88
        defc    T_PILLAR = 1            ; T_PILLAR, T_BLOCK, T_BURN, T_BOMB, T_DUD:
        defc    T_BOMB = 4              ; 1-5, the tiles that stop you
        defc    T_DUD = 5
        defc    UNIT = 16
        defc    LANE = 6
        defc    SPEED_BASE = 16
        defc    SPEED_STEP = 4

; plat_walk: play.c's loop of try_dirs: on a diagonal, the turn first (the
; way we aren't going), and if that's walled, on as we were
_plat_walk:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (pw_lv),a
        xor     a
        ld      (pw_moved),a
        ld      a,(_plat_steps)
        or      a
        jr      z,pw_done
        ld      (pw_n),a
pw_l:   call    pw_try
        ld      a,l
        ld      hl,pw_moved
        or      (hl)
        ld      (hl),a
        ld      hl,pw_n
        dec     (hl)
        jr      nz,pw_l
pw_done:
        ld      a,(pw_moved)
        ld      l,a
        ret
pw_try: ld      a,(_inp_dir)            ; v: up, else down; h: left, else right
        ld      c,a
        ld      d,NONE
        bit     0,c
        jr      z,pw_dn
        ld      d,0                     ; (DIR_UP)
        jr      pw_hz
pw_dn:  bit     1,c
        jr      z,pw_hz
        ld      d,DIR_DOWN
pw_hz:  ld      e,NONE
        bit     2,c
        jr      z,pw_rt
        ld      e,DIR_LEFT
        jr      pw_ax
pw_rt:  bit     3,c
        jr      z,pw_ax
        ld      e,DIR_RIGHT
pw_ax:  ld      a,e
        cp      NONE
        jr      z,pw_v                  ; no h: v (or NONE)
        ld      a,d
        cp      NONE
        jr      z,pw_h                  ; no v: h
        ld      a,(_mv_dir)             ; a diagonal: going left or right, v first
        and     1
        jr      nz,pw_two
        ld      a,d                     ; (going up or down: h first)
        ld      d,e
        ld      e,a
pw_two: ld      a,(_mv_x)
        ld      (pw_x),a
        ld      a,(_mv_y)
        ld      (pw_y),a
        ld      a,(_mv_acc)
        ld      (pw_acc),a
        push    de
        ld      a,d
        call    pw_step
        pop     de
        ld      a,l
        or      a
        ret     nz
        ld      a,(pw_x)
        ld      (_mv_x),a
        ld      a,(pw_y)
        ld      (_mv_y),a
        ld      a,(pw_acc)
        ld      (_mv_acc),a
        ld      a,e
        jr      pw_step
pw_v:   ld      a,d
        jr      pw_step
pw_h:   ld      a,e
pw_step:                                ; mv_step(A, lv)
        ld      l,a
        ld      a,(pw_lv)
        ld      h,a
        push    hl
        call    _mv_step
        pop     bc
        ret

_mv_step:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; d
        inc     hl
        ld      b,(hl)                  ; lv
        ld      a,NONE
        ld      (_mv_bump),a
        ld      a,c
        cp      NONE
        jr      nz,ms_go
        xor     a
        ld      (_mv_acc),a
        ld      l,a
        ret
ms_go:  ld      (_mv_dir),a
        ld      a,b                     ; mv_acc += SPEED_BASE + lv * SPEED_STEP
        add     a,a
        add     a,a
        add     a,SPEED_BASE
        ld      hl,_mv_acc
        add     a,(hl)
        ld      b,a
        and     15
        ld      (hl),a
        ld      a,b
        rrca
        rrca
        rrca
        rrca
        and     15                      ; n: units this jiffy
        ld      (ms_n),a
        xor     a
        ld      (ms_moved),a
ms_l:   ld      a,(ms_n)
        or      a
        jr      z,ms_done
        call    unit_step
        or      a
        jr      z,ms_stop
        ld      a,1
        ld      (ms_moved),a
        ld      hl,ms_n
        dec     (hl)
        jr      ms_l
ms_stop:
        xor     a
        ld      (_mv_acc),a
ms_done:
        ld      a,(ms_moved)
        ld      l,a
        ret

; unit_step: one unit toward mv_dir: A 1 if it moved
unit_step:
        ld      a,(_mv_dir)
        cp      DIR_LEFT
        jr      z,us_h
        cp      DIR_RIGHT
        jr      z,us_h
        ; up or down: dy in B
        ld      b,1
        cp      DIR_DOWN
        jr      z,us_vd
        ld      b,$FF
us_vd:  ld      a,(_mv_x)
        ld      e,a
        and     15
        ld      (us_off),a              ; off = mv_x & 15
        ld      a,e
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      c,a                     ; c = mv_x >> 4
        ld      a,(_mv_y)               ; r = (mv_y + (dy == 1 ? UNIT : 0xFF)) >> 4
        call    us_ahead
        ld      d,a
        ld      a,(us_off)
        or      a
        jr      z,us_von
        cp      LANE+1                  ; off the lane: slide onto it
        jr      nc,us_v2
        call    walkable
        jr      z,us_v2
        ld      hl,_mv_x
        dec     (hl)
        ld      a,1
        ret
us_v2:  ld      a,(us_off)
        cp      UNIT-LANE
        jr      c,us_no
        inc     c
        call    walkable
        jr      z,us_no
        ld      hl,_mv_x
        inc     (hl)
        ld      a,1
        ret
us_von: ld      a,(_mv_y)               ; on it: the tile ahead
        ld      hl,_mv_y
        jr      us_on
us_h:   ; left or right: dx in B
        ld      b,1
        cp      DIR_RIGHT
        jr      z,us_hd
        ld      b,$FF
us_hd:  ld      a,(_mv_y)
        ld      e,a
        and     15
        ld      (us_off),a              ; off = mv_y & 15
        ld      a,e
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      d,a                     ; r = mv_y >> 4
        ld      a,(_mv_x)               ; c = (mv_x + (dx == 1 ? UNIT : 0xFF)) >> 4
        call    us_ahead
        ld      c,a
        ld      a,(us_off)
        or      a
        jr      z,us_hon
        cp      LANE+1
        jr      nc,us_h2
        call    walkable
        jr      z,us_h2
        ld      hl,_mv_y
        dec     (hl)
        ld      a,1
        ret
us_h2:  ld      a,(us_off)
        cp      UNIT-LANE
        jr      c,us_no
        inc     d
        call    walkable
        jr      z,us_no
        ld      hl,_mv_y
        inc     (hl)
        ld      a,1
        ret
us_hon: ld      a,(_mv_x)
        ld      hl,_mv_x
; on a lane, A the coordinate along it (HL its variable), B the step: from the
; tile's edge, or part way into it unless it's under our centre (a bomb that
; came while we stood on it), the tile ahead (C, D) must be walkable
us_on:  and     15
        jr      z,us_chk
        xor     b
        and     8
        jr      nz,us_go
us_chk: push    hl
        call    walkable
        pop     hl
        jr      nz,us_go
        call    bumped
us_no:  xor     a
        ret
us_go:  ld      a,(hl)
        add     a,b
        ld      (hl),a
        ld      a,1
        ret

; A: (A + (B == 1 ? UNIT : 0xFF)) >> 4, the row or column ahead
us_ahead:
        dec     a
        djnz    us_ah1                  ; (B 1: +UNIT; B FF: -1, B kept below)
        add     a,UNIT+1
        inc     b
        jr      us_ah2
us_ah1: inc     b
us_ah2: rrca
        rrca
        rrca
        rrca
        and     15
        ret

; walkable: tile (C, D) (either may be FF: out) can be walked onto? NZ (A 1)
; if so, Z (A 0) if not. BC, D kept.
walkable:
        call    wk_tile
        jr      c,wk_no
        ld      a,(_pend_tile)
        cp      e
        jr      z,wk_no
        ld      a,(hl)
        cp      T_PILLAR
        jr      c,wk_yes
        cp      T_DUD+1
        jr      c,wk_no
wk_yes: ld      a,1
        or      a
        ret
wk_no:  xor     a
        ret

; bumped: a bomb or a dud at tile (C, D) is what stopped us (mv_bump)
bumped:
        call    wk_tile
        ret     c
        ld      a,(hl)
        cp      T_BOMB
        jr      z,bp_yes
        cp      T_DUD
        ret     nz
bp_yes: ld      a,e
        ld      (_mv_bump),a
        ret

; wk_tile: C (carry) if (C, D) is out of the arena; else E the tile, HL its
; place in the map. BC, D kept.
wk_tile:
        ld      a,c
        cp      ARENA_W
        ccf
        ret     c
        ld      a,d
        cp      ARENA_H
        ccf
        ret     c
        ld      a,d
        ld      e,a
        add     a,a
        add     a,e
        add     a,a
        add     a,a
        add     a,e                     ; r * 13
        add     a,c
        ld      e,a
        ld      hl,_st+OFF_MAP
        add     a,l
        ld      l,a
        ld      a,h
        adc     a,0
        ld      h,a
        or      a                       ; (no carry: in)
        ret

        SECTION bss_user
pw_lv:  defs    1                       ; (plat_walk's)
pw_moved: defs  1
pw_n:   defs    1
pw_x:   defs    1
pw_y:   defs    1
pw_acc: defs    1
ms_n:   defs    1
ms_moved: defs  1
us_off: defs    1
