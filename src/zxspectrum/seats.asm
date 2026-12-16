; seats.asm -- plat_seats (play.c's PLAT_SEATS_ASM): play_frame's loop laying
; out the four seats' sprites, a pass at a time, in asm: the C took a fifth
; of the game's time under the multicolour engine. The same rules:
;
;   not in play             hidden
;   dead                    the knock-out frames (die_t / 12) for 48 jiffies, then hidden
;   ours, playing           where we walked (mv_x, mv_y), our walking frame
;   another's               walked on (ex_at), the shown place gliding to it at
;                           3 units a jiffy (toward), its frame by its state
;
; spr_arena (gfx.h) is gfx.c's wants: zx_son, zx_sx = 40 + x, zx_sy = 8 + y,
; zx_sfr, zx_sseat, zx_sbig.

        SECTION code_user

        PUBLIC  _plat_seats
        EXTERN  _st, _my_seat, _mv_x, _mv_y, _mv_dir, _walk_f, _plat_steps
        EXTERN  _disp_x, _disp_y, _die_t, _ex_at, _ex_tx, _ex_ty
        EXTERN  _zx_son, _zx_sx, _zx_sy, _zx_sfr, _zx_sseat, _zx_sbig

        defc    OFF_ALIVE = 7           ; (proto.h)
        defc    OFF_INPLAY = 8
        defc    OFF_PLAYERS = 16
        defc    PLAYER_SIZE = 10
        defc    P_DIR = 2
        defc    P_DIR_MOVING = 4
        defc    FR_DIE0 = 14            ; (gfxcodes.h)
        defc    TOWARD_SNAP = 48        ; (play.c: 3 * UNIT)

; void plat_seats(uint8_t me, uint8_t moved)
_plat_seats:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (ps_me),a
        inc     hl
        ld      a,(hl)
        ld      (ps_moved),a
        ld      a,(_plat_steps)         ; the glide's step: 3 a jiffy
        ld      b,a
        add     a,a
        add     a,b
        ld      (ps_step),a
        xor     a
        ld      (ps_s),a
        ld      a,1
        ld      (ps_bit),a
ps_seat:
        ld      a,(ps_s)
        ld      e,a
        ld      d,0
        ld      a,(ps_bit)
        ld      b,a
        ld      a,(_st+OFF_INPLAY)
        and     b
        jr      z,ps_hide
        ld      a,(_st+OFF_ALIVE)
        and     b
        jr      nz,ps_alive
        ; dead: knocked out for 48 jiffies
        ld      hl,_die_t
        add     hl,de
        ld      a,(hl)
        or      a
        jr      z,ps_hide
        cp      48
        jr      nc,ps_hide
        ld      c,a                     ; die_t / 12
        ld      b,FR_DIE0
ps_div: sub     12
        jr      c,ps_dv
        inc     b
        jr      ps_div
ps_dv:  ld      a,c
        ld      hl,_plat_steps
        add     a,(hl)
        ld      hl,_die_t
        add     hl,de
        ld      (hl),a
        ld      a,b
        ld      (ps_fr),a
        ld      hl,_disp_x
        add     hl,de
        ld      a,(hl)
        ld      (ps_x),a
        ld      hl,_disp_y
        add     hl,de
        ld      a,(hl)
        ld      (ps_y),a
        jp      ps_put
ps_hide:
        ld      hl,_zx_son
        add     hl,de
        ld      (hl),0
        jp      ps_next
ps_alive:
        ld      a,(ps_me)
        or      a
        jr      z,ps_other
        ld      a,(_my_seat)
        cp      e
        jr      nz,ps_other
        ; ours: where we walked
        ld      a,(_mv_x)
        ld      (ps_x),a
        ld      hl,_disp_x
        add     hl,de
        ld      (hl),a
        ld      a,(_mv_y)
        ld      (ps_y),a
        ld      hl,_disp_y
        add     hl,de
        ld      (hl),a
        ld      a,1
        ld      (ps_mine),a
        ld      a,(ps_moved)
        ld      c,a
        ld      a,(_mv_dir)
        call    ps_frame
        jr      ps_put
ps_other:
        ld      l,e
        call    _ex_at                  ; (move.c: ex_tx, ex_ty)
        ld      a,(ps_s)
        ld      e,a
        ld      d,0
        ld      hl,_disp_x
        add     hl,de
        ld      a,(_ex_tx)
        call    ps_toward
        ld      (ps_x),a
        ld      hl,_disp_y
        add     hl,de
        ld      a,(_ex_ty)
        call    ps_toward
        ld      (ps_y),a
        ld      a,e                     ; its direction: PL(s, P_DIR)
        add     a,a
        ld      c,a
        add     a,a
        add     a,a
        add     a,c                     ; x 10
        add     a,OFF_PLAYERS + P_DIR
        ld      l,a
        ld      h,0
        ld      bc,_st
        add     hl,bc
        ld      a,(hl)
        ld      c,a
        xor     a
        ld      (ps_mine),a
        ld      a,c
        call    ps_frame
ps_put:
        ld      a,(ps_s)
        ld      e,a
        ld      d,0
        ld      hl,_zx_son
        add     hl,de
        ld      (hl),1
        ld      hl,_zx_sx
        add     hl,de
        ld      a,(ps_x)
        add     a,40
        ld      (hl),a
        ld      hl,_zx_sy
        add     hl,de
        ld      a,(ps_y)
        add     a,8
        ld      (hl),a
        ld      hl,_zx_sfr
        add     hl,de
        ld      a,(ps_fr)
        ld      (hl),a
        ld      hl,_zx_sseat
        add     hl,de
        ld      (hl),e
        ld      hl,_zx_sbig
        add     hl,de
        ld      (hl),0
ps_next:
        ld      hl,ps_bit
        sla     (hl)
        ld      hl,ps_s
        inc     (hl)
        ld      a,(hl)
        cp      4
        jp      nz,ps_seat
        ret

; ps_frame: (ps_fr) the frame of direction A (low 2 bits), walking when C's
; P_DIR_MOVING bit (or C non-zero, for ours: ps_mine) says so
ps_frame:
        and     3
        ld      hl,fr_base
        add     a,l
        ld      l,a
        jr      nc,pf_b
        inc     h
pf_b:   ld      b,(hl)
        ld      a,(ps_mine)
        or      a
        ld      a,c
        jr      nz,pf_mine
        and     P_DIR_MOVING
pf_mine:
        or      a
        ld      a,b
        jr      z,pf_still
        ld      hl,_walk_f
        add     a,(hl)
pf_still:
        ld      (ps_fr),a
        ret

; ps_toward: (HL) a step toward A (3 units a jiffy; put there from further than
; TOWARD_SNAP), kept in (HL) and returned in A; DE kept
ps_toward:
        ld      b,a                     ; to
        ld      c,(hl)                  ; at
        sub     c
        jr      z,pt_set                ; (there)
        jr      c,pt_down
        cp      TOWARD_SNAP+1           ; to > at: d = to - at
        jr      nc,pt_set
        push    hl
        ld      hl,ps_step
        cp      (hl)
        jr      c,pt_up1
        ld      a,(hl)
pt_up1: pop     hl
        add     a,c
        ld      b,a
        jr      pt_set
pt_down:
        neg                             ; d = at - to
        cp      TOWARD_SNAP+1
        jr      nc,pt_set
        push    hl
        ld      hl,ps_step
        cp      (hl)
        jr      c,pt_dn1
        ld      a,(hl)
pt_dn1: pop     hl
        ld      b,a
        ld      a,c
        sub     b
        ld      b,a
pt_set: ld      (hl),b
        ld      a,b
        ret

fr_base: defb   3, 6, 0, 9              ; FR_UP0, FR_RIGHT0, FR_DOWN0, FR_LEFT0

        SECTION bss_user
ps_me:  defs    1
ps_moved: defs  1
ps_step: defs   1
ps_s:   defs    1
ps_bit: defs    1
ps_x:   defs    1
ps_y:   defs    1
ps_fr:  defs    1
ps_mine: defs   1
