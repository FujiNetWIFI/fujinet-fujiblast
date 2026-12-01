; test.inc -- the rigs' offline scenes (src/test.c), in a test build only:
; `make pmd85 TEST_SCENE=n [TEST_ARG=a] [TEST_CMODE=m]` (build.sh's
; testcfg.inc: TESTSC, TESTARG, TESTCM; r2r/pmd85/fujiblst-scene.*). It
; starts in the scene, no FujiNet asked: the state is test.c's canned one
; (canned.inc, tools/astro/mkcanned.py), the link quiet (FL_TEST: NSTEP
; brings nothing), and the main loop runs the table's screens, TTICK its
; own part. The Astrocade's p_test.inc, transcribed, and test.c's walkers:
;   1  the arena, seat 0 (ANN) walked by the keys; TEST_ARG b0 kick, b1
;      glove, b4-6 speed; a blast in the top lane every 240 passes, and back
;   2  the waiting room       3  a round's end       4  the game's end
;   5  four walking, for timing: ours up and down the left lane, the others
;      back and forth on theirs, two rows blasting and clearing every 60
;      passes; TEST_ARG b0: a sound every 20 passes (boom, drop, kick)
;   6  the sound board: every sound and jingle in turn, 150 jiffies apart;
;      TEST_ARG b0: on the MIF 85, if one answered
; TEST_CMODE: the colours (0 mono, 1 ColorACE, 2 RGBM).

TSTART: LD      A,TESTCM
        LD      (CMODE),A
        CALL    CSET
        LD      A,TESTSC
        CP      6
        JP      Z,TSND
        LD      HL,CANNED       ; the canned state
        LD      DE,ST
        LD      BC,STATE_SIZE
        LDIR
        LD      HL,TNAME        ; ANN at blast1
        LD      DE,MYNAME
        LD      BC,NAME_LEN+1
        LDIR
        LD      HL,TTABLE
        LD      DE,SRVTBL
        LD      BC,TABLE_LEN+1
        LDIR
        LD      A,(FLAGS)
        OR      FL_TEST
        LD      (FLAGS),A
        LD      A,NL_LINK|NL_JOINED|NL_HEARD
        LD      (NLINK),A
        XOR     A               ; seat 0 is ours (ANN)
        LD      (MYSEAT),A
        LD      HL,0
        LD      (TSTC),HL
        LD      A,TESTSC
        CP      1
        JR      NZ,TS4
        LD      A,TESTARG       ; 1: the arena, our powers
        AND     PF_KICK|PF_GLOVE
        LD      (ST+OFF_PLAYERS+P_FLAGS),A
        LD      A,TESTARG/16
        AND     7
        LD      (ST+OFF_PLAYERS+P_SPEED),A
        JP      TABLE2
TS4:    CP      2
        JR      NZ,TS5
        LD      A,PH_WAIT       ; 2: the waiting room
        LD      (ST+OFF_PHASE),A
        JP      TABLE2
TS5:    CP      5
        JR      Z,TSW
        LD      B,PH_ROUNDEND   ; 3, 4: the trophies
        CP      3
        JR      Z,TS6
        LD      B,PH_GAMEOVER
TS6:    LD      A,B
        LD      (ST+OFF_PHASE),A
        LD      A,5
        LD      (ST+OFF_TIMER),A
        LD      A,3             ; DOT wins: the most trophies (test.c's
        LD      (ST+OFF_RESULT),A       ;  canned state says CAT)
        JP      TABLE2
TSW:    LD      HL,ST+OFF_MAP   ; 5: the lanes open: the first and last
        LD      DE,ARENA_W-1    ;  columns, rows 2 and 10
        LD      B,ARENA_H
TSW1:   LD      (HL),T_FLOOR
        ADD     HL,DE
        LD      (HL),T_FLOOR
        INC     HL
        DEC     B
        JR      NZ,TSW1
        LD      HL,ST+OFF_MAP+10*ARENA_W
        CALL    TROW0
        LD      HL,ST+OFF_MAP+2*ARENA_W
        CALL    TROW0
        LD      A,0FH           ; all four in
        LD      (ST+OFF_ALIVE),A
        XOR     A
        LD      (WKP),A
        LD      (WKB),A
        LD      (WKT),A
        LD      (WKON),A
        LD      (WKSN),A
        LD      A,D_DOWN
        LD      (WKD),A
        JP      TABLE2

; TROW0: the row at HL floor. Clobbers A, B, HL.
TROW0:  LD      B,ARENA_W
TZROW1:    LD      (HL),T_FLOOR
        INC     HL
        DEC     B
        JR      NZ,TZROW1
        RET

; TTICK: a pass of the scene: the first brings "a state"; then in the
; arena (1) every 240 passes the top lane's blocks blast, or come back; the
; walkers (5) walk.
TTICK:  LD      HL,(TSTC)
        INC     L               ; (L: passes, H: blasts so far)
        LD      (TSTC),HL
        LD      A,H
        OR      A
        JR      NZ,TT1
        LD      A,L
        CP      1
        JR      NZ,TT1
        LD      A,(NEVT)
        OR      EV_STATE
        LD      (NEVT),A
        RET
TT1:    LD      A,TESTSC
        CP      5
        JP      Z,TWALK
        CP      1
        RET     NZ
        LD      A,L             ; 240 passes
        CP      240
        RET     C
        INC     H
        LD      L,0
        LD      (TSTC),HL
        LD      C,2             ; tiles 2-10 of the top row
TT2:    LD      A,H
        AND     1
        LD      A,T_FLAME_H     ; on: a blast across
        JR      NZ,TT5
        LD      A,C             ; off: the blocks back, the lane's ends floor
        CP      2
        JR      Z,TT4
        CP      10
        LD      A,T_BLOCK
        JR      NZ,TT5
TT4:    XOR     A
TT5:    PUSH    HL
        CALL    TSET
        POP     HL
        INC     C
        LD      A,C
        CP      11
        JR      NZ,TT2
        LD      A,(ST+OFF_TIMER)
        DEC     A
        LD      (ST+OFF_TIMER),A
        LD      A,H             ; a blast's boom
        AND     1
        LD      A,MF_MAP
        JR      Z,TT7
        LD      A,MF_MAP|MF_BOOM
TT7:    LD      HL,MFLAGS
        OR      (HL)
        LD      (HL),A
TT8:    LD      A,(NEVT)
        OR      EV_STATE
        LD      (NEVT),A
        RET

; TSET: tile C (0-142) = A, and redrawn if it changed. Clobbers A, B, HL.
TSET:   LD      HL,ST+OFF_MAP
        LD      B,0
        ADD     HL,BC
        CP      (HL)
        RET     Z
        LD      (HL),A
        LD      A,C
        JP      MARKT

; TWALK: scene 5's pass (test.c walkers): ours turns at the lane's ends,
; seats 1-3 at p (0-160 and back) on theirs, a sound every 20 passes,
; rows 0 and 8 on fire and back every 60.
TWALK:  LD      A,(MVY)         ; ours: down the left lane, and up
        OR      A
        JR      NZ,TK1
        LD      A,D_DOWN
        LD      (WKD),A
TK1:    LD      A,(MVY)
        CP      MAX_Y
        JR      C,TK2
        LD      A,D_UP
        LD      (WKD),A
TK2:    LD      A,(WKD)
        LD      (INDIR),A
        LD      HL,WKP          ; p on, or back
        LD      A,(WKB)
        OR      A
        LD      A,(HL)
        JR      NZ,TK3
        INC     A
        INC     A
TK3:    DEC     A
        LD      (HL),A
        CP      160
        JR      Z,TK4
        OR      A
        JR      NZ,TK5
TK4:    LD      A,(WKB)
        XOR     1
        LD      (WKB),A
TK5:    LD      A,TESTARG       ; the sounds
        AND     1
        JR      Z,TK6
        LD      A,(WKT)
        OR      A
        JR      Z,TK5A
        CP      20
        JR      Z,TK5A
        CP      40
        JR      NZ,TK6
TK5A:   LD      A,(WKSN)
        LD      C,A
        LD      B,0
        LD      HL,WKSND
        ADD     HL,BC
        LD      A,(HL)
        CALL    SNDQUE
        LD      A,C
        INC     A
        CP      3
        JR      C,TK5B
        XOR     A
TK5B:   LD      (WKSN),A
TK6:    LD      A,(WKB)         ; seats 1-3: E the way's flip, D p
        ADD     A,A
        LD      E,A
        LD      A,(WKP)
        LD      D,A
        LD      HL,ST+OFF_PLAYERS+PLAYER_SIZE   ; 1: along the bottom row
        LD      A,MAX_X
        SUB     D
        LD      (HL),A
        INC     HL
        LD      (HL),MAX_Y
        INC     HL
        LD      A,DIR_LEFT
        XOR     E
        OR      P_DIR_MOVING
        LD      (HL),A
        LD      HL,ST+OFF_PLAYERS+2*PLAYER_SIZE ; 2: down the right lane
        LD      (HL),MAX_X
        INC     HL
        LD      (HL),D
        INC     HL
        LD      A,DIR_DOWN
        XOR     E
        OR      P_DIR_MOVING
        LD      (HL),A
        LD      HL,ST+OFF_PLAYERS+3*PLAYER_SIZE ; 3: along row 2
        LD      (HL),D
        INC     HL
        LD      (HL),2*UNIT
        INC     HL
        LD      A,DIR_RIGHT
        XOR     E
        OR      P_DIR_MOVING
        LD      (HL),A
        LD      HL,WKT          ; every 60: the rows
        INC     (HL)
        LD      A,(HL)
        CP      60
        RET     NZ
        LD      (HL),0
        LD      A,(WKON)
        XOR     1
        LD      (WKON),A
        LD      C,1             ; tiles 1-11 of rows 0 and 8
TK7:    LD      A,(WKON)        ; row 0: on fire, or blocks 3-9
        OR      A
        LD      A,T_FLAME_H
        JR      NZ,TK8
        LD      A,C
        CP      3
        LD      A,T_FLOOR
        JR      C,TK8
        LD      A,C
        CP      10
        LD      A,T_BLOCK
        JR      C,TK8
        LD      A,T_FLOOR
TK8:    CALL    TSET
        LD      A,(WKON)        ; row 8: on fire, or blocks at 4 and 8
        OR      A
        LD      A,T_FLAME_H
        JR      NZ,TK9
        LD      A,C
        CP      4
        LD      A,T_BLOCK
        JR      Z,TK9
        LD      A,C
        CP      8
        LD      A,T_BLOCK
        JR      Z,TK9
        LD      A,T_FLOOR
TK9:    PUSH    BC
        LD      B,A
        LD      A,C
        ADD     A,8*ARENA_W
        LD      C,A
        LD      A,B
        CALL    TSET
        POP     BC
        INC     C
        LD      A,C
        CP      ARENA_W-1
        JR      NZ,TK7
        LD      HL,MFLAGS
        LD      A,(HL)
        OR      MF_MAP
        LD      (HL),A
        JP      TT8

WKSND:  DB      SND_BOOM,SND_DROP,SND_KICK

; TSND: scene 6, the sound board: every sound and jingle in turn, 150
; jiffies apart (pmd85-headless --wav records it), then quiet.
TSND:   CALL    GBEGIN
        LD      HL,SBOARD
        LD      D,96
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      A,TESTARG       ; b0: the MIF 85, if it answered
        AND     1
        JR      Z,TBD0
        LD      A,(MIFOK)
        LD      (SDEV),A
TBD0:   XOR     A
TBD1:   PUSH    AF
        CALL    SNDQUE
        LD      B,150
TBD2:   PUSH    BC
        CALL    FRAME
        POP     BC
        DEC     B
        JR      NZ,TBD2
        POP     AF
        INC     A
        CP      MUS_GAME+1
        JR      NZ,TBD1
TBD3:   CALL    FRAME
        JR      TBD3
SBOARD: DB      "THE SOUND BOARD",0

TNAME:  DB      "ANN",0,0,0,0,0,0
TTABLE: DB      "blast1",0,0,0
