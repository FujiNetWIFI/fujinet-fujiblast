*
* exwalk.asm -- move.c's other players walked on between states, for the
* CoCo builds (PLAT_EX_ASM): CMOC's code for them didn't fit the CoCo 1/2's
* low core.
*
*   void ex_reset(void)         a new arena: all news
*   void ex_news(void)          a state came
*   void ex_at(uint8_t s)       where to draw seat s heading for: ex_tx, ex_ty
*
* News (a state that moves a seat, turns it or stops it) puts it where the
* server says; if it was going the same way the news before (walking a
* path, not a bot's dither), it walks on from there along its lane at its
* speed, to the next tile's edge, and across that tile if it is open, for
* EX_JIFFIES at most.
*
* CMOC: arguments on the stack (a byte as a word, the value its low byte),
* U kept (and Y, which this doesn't use).
*
        section code

        export  _ex_reset
        export  _ex_news
        export  _ex_at
        export  _ex_tx
        export  _ex_ty

        import  _st
        import  _frame_count
        import  _pend_tile

SEATS           equ     4
ARENA_W         equ     13
ARENA_H         equ     11
UNIT            equ     16
OFF_MAP         equ     88
OFF_PLAYERS     equ     16
PLAYER_SIZE     equ     10
P_DIR           equ     2
P_SPEED         equ     6
DIR_RIGHT       equ     1
DIR_DOWN        equ     2
T_PILLAR        equ     1
T_DUD           equ     5
EX_JIFFIES      equ     30

* a seat's bytes: ext + s + one of these
ROOM            equ     0               1 + the units it may walk on; 0: none
J               equ     SEATS           the jiffy of its news
SX              equ     2*SEATS         its P_X, P_Y, P_DIR as last seen
SY              equ     3*SEATS
SD              equ     4*SEATS

_ex_reset
        ldd     #$FFFF                  (no P_DIR is FFh: news)
        std     >ext+SD
        std     >ext+SD+2
        rts

_ex_news
        pshs    u
        ldx     #ext
        ldu     #_st+OFF_PLAYERS
@seat   ldd     ,u                      P_X, P_Y
        cmpa    SX,x
        bne     @new
        cmpb    SY,x
        bne     @new
        lda     P_DIR,u
        cmpa    SD,x
        beq     @next
@new    clr     ROOM,x
        lda     P_DIR,u
        cmpa    SD,x                    the way it went last news?
        pshs    cc
        ldd     ,u
        std     >xy
        sta     SX,x
        stb     SY,x
        lda     P_DIR,u
        sta     SD,x
        puls    cc
        bne     @stamp
        bita    #4                      P_DIR_MOVING
        beq     @stamp
        bsr     room
        sta     ROOM,x
@stamp  lda     >_frame_count+1         (the low byte: big-endian)
        sta     J,x
@next   leau    PLAYER_SIZE,u
        leax    1,x
        cmpx    #ext+SEATS
        blo     @seat
        puls    u,pc

* xy, A P_DIR: A = 1 + the units it may walk on (0 off its lane); X kept.
* way the way, lane the lane's tile, edge the units to the next edge.
room    anda    #3
        sta     >way
        lsra                            carry: along x
        bcc     @v
        ldd     >xy                     A along (x), B across (y)
        bra     @lane
@v      ldd     >xy
        exg     a,b                     A along (y), B across (x)
@lane   bitb    #15
        bne     @off
        lsrb
        lsrb
        lsrb
        lsrb
        stb     >lane
        ldb     >way
        cmpb    #DIR_RIGHT
        beq     @pos
        cmpb    #DIR_DOWN
        beq     @pos
        tfr     a,b                     back: to the edge behind
        andb    #15
        stb     >edge
        lsra
        lsra
        lsra
        lsra
        deca                            the tile past it (FFh: off the arena)
        bra     @look
@pos    tfr     a,b                     on: to the edge ahead
        negb
        andb    #15
        stb     >edge
        adda    >edge
        lsra
        lsra
        lsra
        lsra
        inca
@look   ldb     >way                    A the tile along: B column, A row
        lsrb
        bcc     @vt
        tfr     a,b
        lda     >lane
        bra     @chk
@vt     ldb     >lane
@chk    cmpb    #ARENA_W
        bhs     @shut
        cmpa    #ARENA_H
        bhs     @shut
        pshs    b
        ldb     #ARENA_W
        mul                             row * 13 (in B) + column
        addb    ,s+
        cmpb    >_pend_tile
        beq     @shut
        pshs    x
        ldx     #_st+OFF_MAP
        abx
        lda     ,x
        puls    x
        suba    #T_PILLAR               a pillar, a block, burning, a bomb, a dud
        cmpa    #T_DUD-T_PILLAR
        bls     @shut
        lda     >edge
        adda    #UNIT+1
        rts
@shut   lda     >edge
        inca
        rts
@off    clra
        rts

        endsect

* (ex_at in the high core, beside play.c, its only caller: the CoCo 1/2's
* low core is full)
        section hicode

* void ex_at(uint8_t s)
_ex_at
        pshs    u
        ldb     5,s                     s (after U and the return address: 4,s)
        ldx     #ext
        abx
        lda     #PLAYER_SIZE
        mul
        ldu     #_st+OFF_PLAYERS
        leau    d,u
        ldd     ,u
        std     >_ex_tx                 (ex_ty after it)
        ldb     ROOM,x
        beq     @done
        stb     >edge                   1 + the room
        lda     >_frame_count+1
        suba    J,x                     jiffies since its news
        cmpa    #EX_JIFFIES
        bls     @k
        lda     #EX_JIFFIES
@k      sta     >lane                   them; the units, (SPEED_BASE + lv * SPEED_STEP) / 16 a jiffy
        ldb     P_SPEED,u
        bitb    #4
        beq     @lv
        adda    >lane
        bra     @cap
@lv     lsr     >lane
        bitb    #2
        beq     @lv1
        adda    >lane                   + k / 2
@lv1    lsr     >lane
        bitb    #1
        beq     @cap
        adda    >lane                   + k / 4
@cap    cmpa    >edge
        blo     @go
        lda     >edge
        deca
@go     ldb     P_DIR,u
        andb    #3
        ldx     #_ex_tx
        cmpb    #DIR_RIGHT
        beq     @add
        cmpb    #3                      DIR_LEFT
        beq     @sub
        ldx     #_ex_ty
        cmpb    #DIR_DOWN
        beq     @add
@sub    nega
@add    adda    ,x
        sta     ,x
@done   puls    u,pc

        endsect

        section bss

_ex_tx  rmb     1
_ex_ty  rmb     1                       (after ex_tx: ex_at stores them as one)
ext     rmb     5*SEATS
xy      rmb     2
way     rmb     1
lane    rmb     1
edge    rmb     1

        endsect
