; arena.inc -- the arena as a new state draws it (src/play.c play_enter,
; play_state, hud, stats_draw; the Astrocade's p_arena.inc), laid out as
; the C client lays it out (src/pmd85/gfx.c); its frame (walking, bombs,
; the bombers) is play.inc's.
;
; The screen: the HUD on row 0 in BIG characters (each seat's name and
; wins in its style, the clock between); a 4-line wall; 13 x 11 tiles of 2
; bytes by 16 lines from byte 9, line 12, walled on the left and right;
; a wall. Left of it the powers (their icons at byte 2, the counts beside)
; and the round.
;
; The decoder marks the tiles its patches change (MAPD); a state redraws
; them (DIRTY), with our bomb shown before the server has it (PEND).
; DRAWN keeps what each tile shows, so the bombs and duds are found when
; their fuses turn (ANIM, every 8 jiffies). A bomb in flight (a mover) is
; drawn at half-tile steps on top of the tiles, which are marked to be
; redrawn when it moves on.

HUDB    EQU     WORK            ; HUD: the line built (20 characters)
STLN    EQU     14              ; power i's line: 14 + 24 i (its icon, byte 2)

; ---- play_enter -------------------------------------------------------------
AENTER: CALL    SNDOFF
        CALL    GBEGIN          ; (the bombers off, none wanted)
        LD      HL,WALLS        ; the walls
        LD      B,4
AEN0:   PUSH    BC
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      C,(HL)
        INC     HL
        LD      B,(HL)
        INC     HL
        PUSH    HL
        CALL    WALL
        POP     HL
        POP     BC
        DEC     B
        JR      NZ,AEN0
        LD      A,NONE          ; nothing ours or flying shown
        LD      (PEND),A
        LD      (HUDTMR),A
        LD      HL,MOVT
        LD      B,MOVERS
        CALL    FILLB
        XOR     A               ; the HUD all drawn afresh
        LD      HL,HUDCH
        LD      B,20
        CALL    FILLB
        LD      HL,DIET
        LD      B,SEATS
        CALL    FILLB
        LD      A,(FRML)        ; the fuses' phase now
        CALL    PHASEOF
        LD      (APHASE),A
        LD      C,0             ; each drawn where the server has it
AEN1:   CALL    PLREC
        LD      A,(HL)          ; P_X
        INC     HL
        LD      E,(HL)          ; P_Y
        LD      B,0
        LD      HL,DISPX
        ADD     HL,BC
        LD      (HL),A
        LD      HL,DISPY
        ADD     HL,BC
        LD      (HL),E
        INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,AEN1
        LD      A,(ST+OFF_ALIVE)
        LD      (WASALV),A
        LD      A,(ST+OFF_PHASE)
        LD      (LASTPH),A
        LD      A,(MYSEAT)      ; we walk from where it has us
        CP      NONE
        JR      Z,AEN2
        LD      C,A
        CALL    PLREC
        LD      A,(HL)
        LD      (MVX),A
        INC     HL
        LD      A,(HL)
        LD      (MVY),A
        LD      DE,P_WARP-P_Y
        ADD     HL,DE
        LD      A,(HL)
        LD      (MYWARP),A
        LD      A,DIR_DOWN
        LD      (MVDIR),A
        XOR     A
        LD      (MVACC),A
AEN2:   LD      A,1             ; our powers, all drawn (no sound)
        CALL    STATDRAW
        TXT     SRNDL,140,2,ST_FULL     ; the round
        LD      A,(ST+OFF_ROUND)
        CALL    TWODIG
        TXT     NUMB,150,3,ST_HALF
        CALL    DRALL           ; every tile
        XOR     A
        LD      (MFLAGS),A
        CALL    ASTATE
        LD      A,(ST+OFF_PHASE)
        CP      PH_COUNTDOWN
        JR      NZ,AEN3
        SND     MUS_ROUND
        RET
AEN3:   CP      PH_PLAY         ; (joined mid-round)
        RET     NZ
        LOOP    1
        RET
SRNDL:  DB      "RND",0

; the walls: byte, line, bytes, lines
WALLS:  DB      AR_BYTE-1,AR_LINE-4,28,4
        DB      AR_BYTE-1,AR_LINE+176,28,4
        DB      AR_BYTE-1,AR_LINE,1,176
        DB      AR_BYTE+26,AR_LINE,1,176

; WALL: the wall's pattern (cell_gfx's, by line) on window line D.., byte
; E.., C bytes by B lines. Clobbers A, BC, DE, HL.
WALL:   PUSH    BC              ; (for the colour)
        PUSH    DE
        LD      HL,_cell_gfx+CELL_WALL*8
        LD      A,(CMODE)
        OR      A
        JR      Z,WL0
        LD      HL,WALLC        ; (a colour mode's bricks)
WL0:    LD      (WALLP),HL
        CALL    LINEAT
WL1:    PUSH    HL
        LD      A,D
        AND     7
        LD      HL,(WALLP)
        ADD     A,L
        LD      L,A
        JR      NC,WL2
        INC     H
WL2:    LD      A,(HL)
        POP     HL
        PUSH    HL
        PUSH    BC
WL3:    LD      (HL),A
        INC     HL
        DEC     C
        JR      NZ,WL3
        POP     BC
        POP     HL
        PUSH    DE
        LD      DE,64
        ADD     HL,DE
        POP     DE
        INC     D
        CALL    pmd_tick
        DEC     B
        JR      NZ,WL1
        POP     DE
        POP     BC
        LD      A,(CMODE)
        OR      A
        RET     Z
        CALL    LINEAT
        LD      A,C_BLU
        JP      COLBOX

; FILLB: B bytes of A from HL. Clobbers B, HL.
FILLB:  LD      (HL),A
        INC     HL
        DEC     B
        JR      NZ,FILLB
        RET

; PLREC: HL = seat C's record in ST (OFF_PLAYERS + 10 C). Clobbers A, DE.
PLREC:  LD      A,C
        ADD     A,A
        LD      E,A
        ADD     A,A
        ADD     A,A
        ADD     A,E             ; 10 C
        LD      E,A
        LD      D,0
        LD      HL,ST+OFF_PLAYERS
        ADD     HL,DE
        RET

; PHASEOF: A = the fuses' phase at frame A (its bits 3-4: every 8 jiffies).
PHASEOF: RRCA
        RRCA
        RRCA
        AND     3
        RET

; ---- play_state -----------------------------------------------------------------
ASTATE: LD      A,(MYSEAT)      ; our own position, when the server says so
        CP      NONE
        JR      Z,AS1
        LD      C,A
        CALL    PLREC
        PUSH    HL
        LD      DE,P_WARP
        ADD     HL,DE
        LD      A,(HL)
        LD      HL,MYWARP
        CP      (HL)
        POP     HL
        JR      Z,AS1
        LD      (MYWARP),A
        LD      A,(HL)
        LD      (MVX),A
        INC     HL
        LD      A,(HL)
        LD      (MVY),A
        XOR     A
        LD      (MVACC),A
AS1:    LD      A,(PEND)        ; our bomb: the server has it (or the tile is taken)
        CP      NONE
        JR      Z,AS2
        LD      C,A
        CALL    MAPAT
        OR      A
        JR      Z,AS2
        LD      A,NONE
        LD      (PEND),A
        LD      A,C
        CALL    MARKT
AS2:    LD      A,(MFLAGS)      ; a blast, a dud
        LD      C,A
        XOR     A
        LD      (MFLAGS),A
        LD      A,C
        AND     MF_BOOM
        JR      Z,AS3
        SND     SND_BOOM
        JR      AS4
AS3:    LD      A,C
        AND     MF_FIZZ
        JR      Z,AS4
        SND     SND_FIZZLE
AS4:    CALL    MVOLD           ; the movers' tiles, the patched ones, the movers
        CALL    DIRTY
        CALL    MVNEW
; a seat knocked out in play: its fall, a sound
        LD      C,0
AD1:    LD      A,C
        CALL    SBITN
        LD      A,(WASALV)
        AND     B
        JR      Z,AD2
        LD      A,(ST+OFF_ALIVE)
        AND     B
        JR      NZ,AD2
        LD      A,(ST+OFF_PHASE)
        CP      PH_PLAY
        JR      NZ,AD2
        LD      B,0
        LD      HL,DIET
        ADD     HL,BC
        LD      (HL),1
        SND     SND_DIE
AD2:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,AD1
; the countdown's beeps, then GO
        LD      A,(ST+OFF_PHASE)
        CP      PH_COUNTDOWN
        JR      NZ,AB1
        LD      A,(ST+OFF_TIMER)
        LD      HL,HUDTMR
        CP      (HL)
        JR      Z,AB2
        SND     SND_BEEP
        JR      AB2
AB1:    CP      PH_PLAY
        JR      NZ,AB2
        LD      A,(LASTPH)
        CP      PH_COUNTDOWN
        JR      NZ,AB2
        SND     SND_GO
        LOOP    1               ; the round's music
AB2:    LD      A,(ST+OFF_PHASE)
        LD      (LASTPH),A
        CALL    HUD
        LD      A,(ST+OFF_ALIVE)
        LD      (WASALV),A
        XOR     A               ; our powers, those that changed
        JP      STATDRAW

; ---- the tiles ----------------------------------------------------------------------
; DRALL: every tile (nothing left marked).
DRALL:  LD      HL,MAPD
        LD      B,18
        XOR     A
        CALL    FILLB
DA1:    PUSH    AF
        CALL    DRTILE
        POP     AF
        INC     A
        CP      TILES
        JR      NZ,DA1
        RET

; DIRTY: the tiles marked (MAPD), all of them, the marks cleared.
DIRTY:  LD      HL,MAPD
        LD      C,0             ; the tile of bit 0 of (HL)
DI1:    LD      A,(HL)
        OR      A
        JR      Z,DI4
        LD      (HL),0
        PUSH    HL
        LD      B,C
DI2:    OR      A               ; the lowest bit out
        RRA
        JR      NC,DI3
        PUSH    AF
        PUSH    BC
        LD      A,B
        CALL    DRTILE
        POP     BC
        POP     AF
DI3:    INC     B
        OR      A
        JR      NZ,DI2
        POP     HL
DI4:    INC     HL
        LD      A,C
        ADD     A,8
        LD      C,A
        CP      TILES
        JR      C,DI1
        RET

; ANIM: the fuses' next phase (every 8 jiffies): each bomb and dud again;
; in a colour mode, when the phase turns even, each power too (its box
; blinks: TSRC).
ANIM:   LD      A,(FRML)
        CALL    PHASEOF
        LD      HL,APHASE
        CP      (HL)
        RET     Z
        LD      (HL),A
        LD      E,0             ; E: the powers to redraw (5, or 0: none)
        AND     1
        JR      NZ,AN0
        LD      A,(CMODE)
        OR      A
        JR      Z,AN0
        LD      E,T_GLOVE-T_FIRE+1
AN0:    LD      HL,DRAWN        ; HL: the tile's DRAWN, C: the tile, B: left
        LD      BC,TILES*256
AN1:    LD      A,(HL)          ; a bomb or a dud (T_BOMB, T_DUD = T_BOMB+1)
        SUB     T_BOMB
        CP      2
        JR      C,AN2
        SUB     T_FIRE-T_BOMB   ; a power (T_FIRE-T_GLOVE)
        CP      E
        JR      C,AN2
AN3:    INC     HL
        INC     C
        DEC     B
        JR      NZ,AN1
        RET
AN2:    PUSH    HL
        PUSH    BC
        PUSH    DE
        LD      A,C
        CALL    DRTILE
        POP     DE
        POP     BC
        POP     HL
        JR      AN3

; DRTILE: tile A (0-142) as it shows: the map's, or our bomb (PEND) not
; yet in it. Clobbers A, BC, DE, HL.
DRTILE: LD      (DTT),A
        LD      C,A
        LD      HL,PEND
        CP      (HL)
        LD      A,T_BOMB
        JR      Z,DT1
        LD      A,C
        CALL    MAPAT
        CP      N_TILES
        JR      C,DT1
        XOR     A               ; (T_FLOOR)
DT1:    LD      B,0
        LD      HL,DRAWN
        ADD     HL,BC
        LD      (HL),A
        CALL    TSRC            ; its art
        PUSH    HL
        LD      A,(DTT)
        CALL    TROW            ; row C, column A
        ADD     A,A
        ADD     A,AR_BYTE
        LD      E,A
        LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,AR_LINE
        LD      D,A
        POP     HL
; BLIT16: the art at HL (2 bytes by 16 lines) at window line D, byte E,
; any bomber there lifted first; in a colour mode coloured as the tile TSRC
; last gave (TCODE). Clobbers A, BC, DE, HL.
BLIT16: PUSH    HL
        PUSH    DE
        LD      B,E
        LD      C,2
        LD      E,16
        CALL    LIFTIF
        POP     DE
        CALL    LINEAT
        LD      (_g_dst),HL
        LD      (BDST),HL
        POP     HL
        LD      (_g_src),HL
        LD      A,2
        LD      (_g_w),A
        LD      A,16
        LD      (_g_h),A
        LD      A,(CMODE)
        OR      A
        JP      Z,_g_blit
        LD      A,(TCODE)       ; a colour mode: TSRC's tile in its colours,
        ADD     A,A             ;  its top 4 lines', the rest's, as it goes
        LD      E,A
        LD      D,0
        LD      HL,TCOL
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        PUSH    DE
        LD      HL,(BDST)
        LD      A,E
        CALL    CATSET
        LD      B,4
        CALL    CBL
        POP     DE
        LD      A,D
        CALL    CATSET
        LD      B,12
        CALL    CBL
        JP      pmd_tick

; TSRC: HL = the art of tile code A (a colour mode's COLTILE; TCODE = A):
; its frame (tile_anim) the fuses' phase for a bomb or dud; for a power 2
; (boxed), but in a colour mode the phase (the box blinks: 0-1 bare);
; else 0. TSRCP: a power, boxed (the panel). Clobbers A, DE.
TSRCP:  LD      (TCODE),A
        LD      E,A
        LD      D,2
        JR      TS3
TSRC:   LD      (TCODE),A
        LD      E,A
        LD      D,0
        CP      T_BOMB
        JR      Z,TS1
        CP      T_DUD
        JR      NZ,TS2
TS1:    LD      A,(APHASE)
        LD      D,A
        JR      TS3
TS2:    CP      T_FIRE
        JR      C,TS3
        CP      T_GLOVE+1
        JR      NC,TS3
        LD      D,2
        LD      A,(CMODE)
        OR      A
        JR      NZ,TS1
TS3:    LD      A,E             ; tile_anim[code][f]
        ADD     A,A
        ADD     A,A
        ADD     A,D
        LD      L,A
        LD      H,0
        LD      DE,_tile_anim
        ADD     HL,DE
        LD      L,(HL)          ; tile_gfx[it]: 32 bytes each
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      DE,_tile_gfx
        LD      A,(CMODE)
        OR      A
        JR      Z,TS4
        LD      DE,COLTILE      ; (a colour mode's art)
TS4:    ADD     HL,DE
        RET

; TROW: tile A's row (C) and column (A). Preserves B, DE, HL.
TROW:   LD      C,0
TRW1:   CP      ARENA_W
        RET     C
        SUB     ARENA_W
        INC     C
        JR      TRW1

; ROW13: A = 13 A. Preserves the rest.
ROW13:  PUSH    BC
        LD      B,A
        ADD     A,A
        ADD     A,B
        ADD     A,A
        ADD     A,A
        ADD     A,B
        POP     BC
        RET

; ---- the movers (bombs in flight) --------------------------------------------------
; MVOLD: the tiles under each one drawn marked, to be redrawn.
MVOLD:  LD      C,0
MO1:    LD      B,0
        LD      HL,MOVT
        ADD     HL,BC
        LD      A,(HL)
        CP      NONE
        JR      Z,MO2
        LD      (HL),NONE
        LD      E,A             ; its half-tile column,
        LD      HL,MOVHY
        ADD     HL,BC
        LD      D,(HL)          ;  and row
        CALL    MVMARK
MO2:    INC     C
        LD      A,C
        CP      MOVERS
        JR      NZ,MO1
        RET

; MVMARK: the tiles a bomb at half-tile column E, row D covers, marked
; (play.c dirty). Preserves BC, DE.
MVMARK: PUSH    BC
        PUSH    HL
        LD      A,D
        OR      A
        RRA
        LD      C,A             ; its row,
        CALL    ROW13
        LD      B,A
        LD      A,E
        OR      A
        RRA
        LD      L,A             ;  column,
        ADD     A,B
        LD      B,A             ;  tile
        CALL    MARKT
        LD      A,E             ; a half on: the next column's too
        AND     1
        JR      Z,MVK2
        LD      A,L
        CP      ARENA_W-1
        JR      NC,MVK2
        LD      A,B
        INC     A
        CALL    MARKT
MVK2:   LD      A,D             ; and the next row's
        AND     1
        JR      Z,MVK9
        LD      A,C
        CP      ARENA_H-1
        JR      NC,MVK9
        LD      A,B
        ADD     A,ARENA_W
        CALL    MARKT
        LD      A,E
        AND     1
        JR      Z,MVK9
        LD      A,L
        CP      ARENA_W-1
        JR      NC,MVK9
        LD      A,B
        ADD     A,ARENA_W+1
        CALL    MARKT
MVK9:   POP     HL
        POP     BC
        RET

; MVNEW: each mover drawn where the state has it, a bomb (or a dud) at
; half-tile steps: 1 byte, 8 lines. MOVT, MOVHY: where.
MVNEW:  LD      C,0
MN1:    LD      A,C             ; its record: OFF_MOVERS + 4 C
        ADD     A,A
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,ST+OFF_MOVERS
        ADD     HL,DE
        LD      A,(HL)
        LD      (T1),A          ; its kind
        AND     3
        JR      Z,MN9
        INC     HL
        LD      A,(HL)
        LD      B,ARENA_W*2
        CALL    HALFP
        LD      E,A
        INC     HL
        LD      A,(HL)
        LD      B,ARENA_H*2
        CALL    HALFP
        LD      D,A
        LD      B,0
        LD      HL,MOVT
        ADD     HL,BC
        LD      (HL),E
        LD      HL,MOVHY
        ADD     HL,BC
        LD      (HL),D
        PUSH    BC
        PUSH    DE
        LD      A,(T1)
        AND     M_DUD
        LD      A,T_BOMB
        JR      Z,MN2
        LD      A,T_DUD
MN2:    CALL    TSRC
        POP     DE
        LD      A,D             ; window line AR_LINE + 8 row, byte AR_BYTE + column
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,AR_LINE
        LD      D,A
        LD      A,E
        ADD     A,AR_BYTE
        LD      E,A
        CALL    BLIT16
        POP     BC
MN9:    INC     C
        LD      A,C
        CP      MOVERS
        JR      NZ,MN1
        RET

; HALFP: A = ((A + 4) >> 3) mod B, but B - 1 (wrapping) shown as B - 2.
; Preserves the rest.
HALFP:  ADD     A,4
        RRCA
        RRCA
        RRCA
        AND     1FH
        CP      B
        JR      C,HP1
        SUB     B
HP1:    INC     A
        CP      B
        JR      NZ,HP2
        DEC     A
HP2:    DEC     A
        RET

; ---- hud --------------------------------------------------------------------------
; HUD: row 0, 20 BIG characters: each seat in play, 3 letters of its name
; ("---" once it is out) and its wins' last digit, in its style; the clock
; between (m:ss; the countdown's second). Only the characters that changed
; are drawn (HUDCH).
HUD:    LD      HL,HUDB
        LD      B,20
        LD      A,' '
        CALL    FILLB
        LD      C,0
HU1:    LD      A,C
        CALL    SBITN
        LD      A,(ST+OFF_INPLAY)
        AND     B
        JR      Z,HU5
        LD      HL,HUDCOL       ; where: DE
        LD      A,C
        ADD     A,L
        LD      L,A
        JR      NC,HU1A
        INC     H
HU1A:   LD      E,(HL)
        LD      D,0
        LD      HL,HUDB
        ADD     HL,DE
        EX      DE,HL
        LD      A,C             ; its name: HL
        ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      L,A
        LD      H,0
        PUSH    DE
        LD      DE,ST+OFF_NAMES
        ADD     HL,DE
        POP     DE
        LD      A,(ST+OFF_ALIVE)
        AND     B
        JR      NZ,HU2
        LD      A,(ST+OFF_PHASE)
        CP      PH_PLAY
        JR      NZ,HU2
        LD      A,'-'           ; out
        LD      (DE),A
        INC     DE
        LD      (DE),A
        INC     DE
        LD      (DE),A
        INC     DE
        JR      HU4
HU2:    LD      B,3
HU3:    LD      A,(HL)
        INC     HL
        OR      A
        JR      NZ,HU3A
        LD      A,' '
HU3A:   LD      (DE),A
        INC     DE
        DEC     B
        JR      NZ,HU3
HU4:    PUSH    DE              ; its wins
        CALL    PLREC
        LD      DE,P_WINS
        ADD     HL,DE
        LD      A,(HL)
        POP     DE
        CALL    DIGIT
        LD      (DE),A
HU5:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,HU1
        LD      A,(ST+OFF_TIMER)        ; the clock
        LD      (HUDTMR),A
        LD      E,A
        LD      A,(ST+OFF_PHASE)
        CP      PH_COUNTDOWN
        LD      A,E
        JR      NZ,HC1
        CALL    DIGIT
        LD      (HUDB+9),A
        JR      HD0
HC1:    LD      B,'0'           ; m:ss
HC2:    CP      60
        JR      C,HC3
        SUB     60
        INC     B
        JR      HC2
HC3:    LD      E,A
        LD      A,B
        LD      (HUDB+8),A
        LD      A,':'
        LD      (HUDB+9),A
        LD      A,E
        LD      B,'0'
HC4:    CP      10
        JR      C,HC5
        SUB     10
        INC     B
        JR      HC4
HC5:    ADD     A,'0'
        LD      (HUDB+11),A
        LD      A,B
        LD      (HUDB+10),A
HD0:    LD      C,0             ; those that changed, drawn
HD1:    LD      B,0
        LD      HL,HUDB
        ADD     HL,BC
        LD      A,(HL)
        LD      HL,HUDCH
        ADD     HL,BC
        CP      (HL)
        JR      Z,HD2
        LD      (HL),A
        PUSH    BC
        LD      HL,HUDSTT
        LD      A,(CMODE)
        OR      A
        JR      Z,HD1A
        LD      HL,HUDSTC
HD1A:   ADD     HL,BC
        PUSH    HL              ; (A again: the character)
        LD      HL,HUDB
        ADD     HL,BC
        LD      A,(HL)
        POP     HL
        LD      B,A             ; (the character)
        LD      A,C
        ADD     A,A
        LD      E,A             ; byte 2 i, line 0
        LD      D,0
        LD      C,(HL)          ; its style
        LD      A,B
        LD      B,1
        CALL    CHARAT
        POP     BC
HD2:    INC     C
        LD      A,C
        CP      20
        JR      NZ,HD1
        RET

HUDCOL: DB      0,4,12,16       ; each seat's first column
HUDSTT: DB      ST_FULL,ST_FULL,ST_FULL,ST_FULL         ; each column's style
        DB      ST_HALF,ST_HALF,ST_HALF,ST_HALF
        DB      ST_FULL,ST_FULL,ST_FULL,ST_FULL         ;  (the clock)
        DB      ST_INV,ST_INV,ST_INV,ST_INV
        DB      ST_HINV,ST_HINV,ST_HINV,ST_HINV
HUDSTC: DB      STC_WHT,STC_WHT,STC_WHT,STC_WHT         ; a colour mode's: the
        DB      STC_YEL,STC_YEL,STC_YEL,STC_YEL         ;  seats' colours, plain
        DB      STC_WHT,STC_WHT,STC_WHT,STC_WHT
        DB      STC_MAG,STC_MAG,STC_MAG,STC_MAG
        DB      STC_GRN,STC_GRN,STC_GRN,STC_GRN

; DIGIT: A = A's last digit, a character.
DIGIT:  SUB     10
        JR      NC,DIGIT
        ADD     A,10+'0'
        RET

; TWODIG: NUMB = A (0-99) in two characters, a space for no tens.
; Clobbers A, B.
TWODIG: LD      B,'0'
DG1:    CP      10
        JR      C,DG2
        SUB     10
        INC     B
        JR      DG1
DG2:    ADD     A,'0'
        LD      (NUMB+1),A
        LD      A,B
        CP      '0'
        JR      NZ,DG3
        LD      A,' '
DG3:    LD      (NUMB),A
        XOR     A
        LD      (NUMB+2),A
        RET

; ---- stats_draw ---------------------------------------------------------------------
; STATDRAW: our powers on the left -- range, bombs, speed (counts beside
; their icons), kick, glove (their icons, when had) -- those that changed
; (A = 1: all, and no sound; one that grew is a pickup's).
STATDRAW: LD    (T2),A
        LD      C,0
SD1:    LD      A,(MYSEAT)      ; watching: all 0
        CP      NONE
        LD      A,0
        JR      Z,SD3
        PUSH    BC
        LD      A,(MYSEAT)
        LD      C,A
        CALL    PLREC
        POP     BC
        LD      B,0
        PUSH    HL
        LD      HL,STFLD
        ADD     HL,BC
        LD      E,(HL)
        LD      D,0
        POP     HL
        ADD     HL,DE
        LD      A,(HL)
        LD      HL,STADD
        ADD     HL,BC
        ADD     A,(HL)
        LD      HL,STMASK
        ADD     HL,BC
        AND     (HL)
SD3:    LD      (T1),A          ; the value
        LD      B,0
        LD      HL,STATS
        ADD     HL,BC
        LD      E,A
        LD      A,(T2)
        OR      A
        JR      NZ,SD5          ; all: drawn
        LD      A,E
        CP      (HL)
        JR      Z,SD9
        JR      C,SD5           ; (less: quietly)
        SND     SND_PICKUP
SD5:    LD      A,(T1)
        LD      (HL),A
        PUSH    BC
        CALL    GSTAT
        POP     BC
SD9:    INC     C
        LD      A,C
        CP      5
        JR      NZ,SD1
        RET

STFLD:  DB      P_RANGE,P_BOMBS,P_SPEED,P_FLAGS,P_FLAGS
STADD:  DB      0,0,1,0,0
STMASK: DB      0FFH,0FFH,0FFH,PF_KICK,PF_GLOVE

; GSTAT: power C (0-4) with value T1: its icon at byte 2, line 14 + 24 C
; (kick, glove: only when had), the count at bytes 5-6 (gfx.c gfx_stat).
; Clobbers A, BC, DE, HL.
GSTAT:  LD      A,C
        ADD     A,A
        ADD     A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A             ; 24 C
        ADD     A,STLN
        LD      D,A
        LD      E,2
        LD      A,C
        CP      3
        JR      C,GS1
        LD      A,(T1)
        OR      A
        JR      NZ,GS1
        CALL    LINEAT          ; not had: nothing
        LD      (_g_dst),HL
        LD      A,2
        LD      (_g_w),A
        LD      A,16
        LD      (_g_h),A
        XOR     A
        LD      (_g_val),A
        JP      _g_fill
GS1:    PUSH    DE
        PUSH    BC
        LD      A,C
        ADD     A,T_FIRE
        CALL    TSRCP
        POP     BC
        POP     DE
        PUSH    DE
        PUSH    BC
        CALL    BLIT16
        POP     BC
        POP     DE
        LD      A,C
        CP      3
        RET     NC
        LD      A,D             ; the count
        ADD     A,4
        LD      D,A
        LD      E,5
        LD      A,(T1)
        CALL    TWODIG
        LD      HL,NUMB
        LD      C,ST_FULL
        JP      TXTAT
