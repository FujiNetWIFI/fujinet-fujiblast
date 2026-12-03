; exwalk.s -- move.c's other players walked on between states, for the
; cc65 builds (PLAT_EX_ASM; the Atari, 5200, 7800, Apple II and NES): cc65
; made the C some 700 bytes, which the Apple II and the carts haven't.
;
;   void ex_reset(void)         a new arena: all news
;   void ex_news(void)          a state came
;   void ex_at(uint8_t s)       (s in A) where to draw seat s heading for:
;                               ex_tx, ex_ty
;
; News (a state that moves a seat, turns it or stops it) puts it where the
; server says; if it was going the same way the news before (walking a
; path, not a bot's dither), it walks on from there along its lane at its
; speed, to the next tile's edge, and across that tile if it is open, for
; EX_JIFFIES at most. Uses cc65's scratch tmp1-tmp4.

        .export _ex_reset, _ex_news, _ex_at, _ex_tx, _ex_ty
        .import _st, _frame_count, _pend_tile
        .importzp tmp1, tmp2, tmp3, tmp4

SEATS           = 4
ARENA_W         = 13
ARENA_H         = 11
UNIT            = 16
OFF_MAP         = 88
OFF_PLAYERS     = 16
PLAYER_SIZE     = 10
P_DIR           = 2
P_SPEED         = 6
P_DIR_MOVING    = 4
DIR_RIGHT       = 1
DIR_DOWN        = 2
T_PILLAR        = 1
T_DUD           = 5
EX_JIFFIES      = 30

.ifdef EX_LOWBSS
        .segment "LOWDATA"
.else
        .bss
.endif
_ex_tx: .res    1
_ex_ty: .res    1               ; (after ex_tx: ex_at indexes them)
room:   .res    SEATS           ; 1 + the units it may walk on; 0: none
jiffy:  .res    SEATS           ; the jiffy of its news
seen_x: .res    SEATS           ; its P_X, P_Y, P_DIR as last seen
seen_y: .res    SEATS
seen_d: .res    SEATS
edge:   .res    1
seat:   .res    1

; where a full machine has room: the NES's always-mapped bank 0, the
; 7800's bank 0 window (as play.c's tables), the Apple II's variables below
; its HGR pages
.if .defined(EX_CODE0)
        .segment "CODE0"
.elseif .defined(EX_OVL1)
        .segment "OVL1RO"
.else
        .rodata
.endif
row13:  .byte   0, 13, 26, 39, 52, 65, 78, 91, 104, 117, 130
back:   .byte   $FF, 0, 0, $FF  ; up, right, down, left: minus?
axis:   .byte   1, 0, 1, 0      ; ex_ty or ex_tx (after it)

.if .defined(EX_CODE0)
        .segment "CODE0"
.elseif .defined(EX_OVL1)
        .segment "OVERLAY1"
.else
        .code
.endif

_ex_reset:
        lda     #$FF            ; (no P_DIR is FFh: news)
        ldx     #SEATS - 1
:       sta     seen_d,x
        dex
        bpl     :-
        rts

_ex_news:
        ldx     #0              ; X the seat, Y its P_X in st
        ldy     #OFF_PLAYERS
@seat:  lda     _st,y
        cmp     seen_x,x
        bne     @new
        lda     _st+1,y
        cmp     seen_y,x
        bne     @new
        lda     _st+P_DIR,y
        cmp     seen_d,x
        beq     @next
@new:   lda     #0
        sta     room,x
        lda     _st+P_DIR,y
        cmp     seen_d,x        ; the way it went last news?
        bne     @seen
        and     #P_DIR_MOVING
        beq     @seen
        jsr     room_of
        sta     room,x
@seen:  lda     _st,y
        sta     seen_x,x
        lda     _st+1,y
        sta     seen_y,x
        lda     _st+P_DIR,y
        sta     seen_d,x
        lda     _frame_count
        sta     jiffy,x
@next:  tya
        clc
        adc     #PLAYER_SIZE
        tay
        inx
        cpx     #SEATS
        bne     @seat
        rts

; Y the seat's P_X in st: A = 1 + the units it may walk on (0 off its lane);
; X and Y kept. tmp1 the way, tmp2 along, tmp3 the lane's tile.
room_of:
        stx     seat
        lda     _st+P_DIR,y
        and     #3
        sta     tmp1
        lsr     a               ; carry: along x
        bcc     @v
        lda     _st,y
        sta     tmp2
        lda     _st+1,y
        jmp     @lane
@v:     lda     _st+1,y
        sta     tmp2
        lda     _st,y
@lane:  tax
        and     #15
        beq     @on
        lda     #0              ; off its lane
        ldx     seat
        rts
@on:    txa
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     tmp3
        lda     tmp1
        cmp     #DIR_RIGHT
        beq     @pos
        cmp     #DIR_DOWN
        beq     @pos
        lda     tmp2            ; back: to the edge behind
        and     #15
        sta     edge
        lda     tmp2
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sec
        sbc     #1              ; the tile past it (FFh: off the arena)
        jmp     @look
@pos:   lda     tmp2            ; on: to the edge ahead
        eor     #$FF
        clc
        adc     #1
        and     #15
        sta     edge
        clc
        adc     tmp2
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        clc
        adc     #1
@look:  sta     tmp4            ; the tile along
        lda     tmp1
        lsr     a
        bcs     @h
        lda     tmp4            ; down or up: the row along, the lane's column
        ldx     tmp3
        jmp     @chk
@h:     lda     tmp3            ; right or left: the lane's row, the column along
        ldx     tmp4
@chk:   cmp     #ARENA_H        ; A the row, X the column
        bcs     @shut
        cpx     #ARENA_W
        bcs     @shut
        stx     tmp4
        tax
        lda     row13,x
        clc
        adc     tmp4
        cmp     _pend_tile
        beq     @shut
        tax
        lda     _st+OFF_MAP,x
        sec
        sbc     #T_PILLAR       ; a pillar, a block, burning, a bomb, a dud
        cmp     #T_DUD - T_PILLAR + 1
        bcc     @shut
        lda     edge
        clc
        adc     #UNIT + 1
        ldx     seat
        rts
@shut:  ldx     edge
        inx
        txa
        ldx     seat
        rts

_ex_at:
        tax                     ; X the seat
        asl     a               ; its P_X in st: OFF_PLAYERS + s * 10
        asl     a
        stx     tmp1
        adc     tmp1            ; (carry clear: s * 4 is small)
        asl     a
        adc     #OFF_PLAYERS
        tay
        lda     _st,y
        sta     _ex_tx
        lda     _st+1,y
        sta     _ex_ty
        lda     room,x
        bne     @on
        rts
@on:    sta     tmp2            ; 1 + the room
        lda     _frame_count
        sec
        sbc     jiffy,x         ; jiffies since its news
        cmp     #EX_JIFFIES + 1
        bcc     @k
        lda     #EX_JIFFIES
@k:     sta     tmp1            ; them; the units, (SPEED_BASE + lv * SPEED_STEP) / 16 a jiffy
        sta     tmp4
        lda     _st+P_SPEED,y
        sta     tmp3
        and     #4
        beq     @lv2
        asl     tmp4            ; 2k
        jmp     @cap
@lv2:   lsr     tmp1
        lda     tmp3
        and     #2
        beq     @lv1
        lda     tmp4
        clc
        adc     tmp1            ; + k / 2
        sta     tmp4
@lv1:   lsr     tmp1
        lda     tmp3
        and     #1
        beq     @cap
        lda     tmp4
        clc
        adc     tmp1            ; + k / 4
        sta     tmp4
@cap:   lda     tmp4
        cmp     tmp2
        bcc     @go
        ldx     tmp2
        dex
        stx     tmp4
@go:    lda     _st+P_DIR,y     ; on it: ex_tx or ex_ty, plus or minus
        and     #3
        tax
        lda     back,x
        lsr     a               ; (carry: minus; ~units + 1)
        lda     tmp4
        eor     back,x
        ldy     axis,x
        adc     _ex_tx,y
        sta     _ex_tx,y
        rts
