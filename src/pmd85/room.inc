; room.inc -- the screens at a table besides the arena (src/screens.c):
; the waiting room, the trophies after a round and after the game. Which
; one is SHOWN's (main.inc). The Astrocade's p_room.inc for the logic; the
; PMD 85's layout: each seat's BIG rows in its own style (SEATST), its
; bomber at dot 12 beside its name.

SEATST: DB      ST_FULL,ST_HALF,ST_INV,ST_HINV
; (SEATSTC, a colour mode's: colour.inc's)

; SEATSTY: A = seat A's style. Preserves BC, DE.
SEATSTY: PUSH   HL
        LD      HL,SEATST
        PUSH    AF
        LD      A,(CMODE)
        OR      A
        JR      Z,SST0
        LD      HL,SEATSTC
SST0:   POP     AF
        ADD     A,L
        LD      L,A
        JR      NC,SST1
        INC     H
SST1:   LD      A,(HL)
        POP     HL
        RET

; NAMEW: HL = WORK = seat C's name, NUL-ended; DE its end. Preserves BC.
NAMEW:  PUSH    BC
        LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,ST+OFF_NAMES
        ADD     HL,DE
        LD      DE,WORK
        LD      B,NAME_LEN
NW1:    LD      A,(HL)
        OR      A
        JR      Z,NW2
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JR      NZ,NW1
NW2:    XOR     A
        LD      (DE),A
        LD      HL,WORK
        POP     BC
        RET

; SEATED: NZ if seat C is seated. Clobbers A; preserves BC.
SEATED: PUSH    BC
        LD      A,C
        CALL    SBITN
        LD      A,(ST+OFF_SEATED)
        AND     B
        POP     BC
        RET

; SNAP: B bytes at HL against their copy at DE (both moved on), the copy
; brought up to date: T3 set if any differed. Clobbers A, B.
SNAP:   LD      A,(DE)
        CP      (HL)
        JR      Z,SNP1
        LD      A,(HL)
        LD      (DE),A
        LD      A,1
        LD      (T3),A
SNP1:   INC     HL
        INC     DE
        DEC     B
        JR      NZ,SNAP
        RET

; ---- the waiting room --------------------------------------------------------
; Row 1 the room (big); rows 4, 8, 12, 16 the seats (big, in the seat's
; style: its name, HOST by the host's, its bomber); row 20 the rounds;
; row 22 what happens next; row 24 the keys.
WENTER: CALL    SNDOFF
        CALL    GBEGIN
        LD      HL,SROOM        ; ROOM <table>
        LD      DE,WORK
        CALL    SPSTR
        LD      HL,SRVTBL
        CALL    SPSTR
        XOR     A
        LD      (DE),A
        LD      HL,WORK
        LD      D,8
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SKEYS
        LD      D,192
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      A,0FFH          ; (the copy's seated never a state's, 4
        LD      (WSNAP+2),A     ;  bits: all drawn)
; WSTATE: a new state: redrawn if what the room shows changed; if only the
; rounds did, only their digit (1-9, over the old one).
WSTATE: XOR     A
        LD      (T3),A
        LD      DE,WSNAP
        LD      HL,ST+OFF_ROUNDS        ; the rounds
        LD      B,1
        CALL    SNAP
        LD      A,(T3)
        PUSH    AF              ; (the rounds changed)
        XOR     A
        LD      (T3),A
        LD      B,1             ; the host (OFF_ROUNDS + 1)
        CALL    SNAP
        LD      HL,ST+OFF_SEATED
        LD      B,1
        CALL    SNAP
        LD      HL,ST+OFF_NAMES
        LD      B,SEATS*NAME_LEN
        CALL    SNAP
        LD      HL,MYSEAT
        LD      B,1
        CALL    SNAP
        POP     BC              ; B: the rounds changed
        LD      A,(T3)
        OR      A
        JR      NZ,WS0
        OR      B
        RET     Z
        LD      A,(ST+OFF_ROUNDS)       ; only the rounds: their digit
        LD      DE,160*256+20
        LD      BC,ST_FULL      ; (B 0: not BIG)
        JP      NUMAT
WS0:    XOR     A
        LD      (T2),A          ; T2: players seated
        LD      C,0
WS1:    LD      A,C             ; seat C's row: line 32 + 32 C
        RRCA
        RRCA
        RRCA
        ADD     A,32
        LD      (T0),A          ; T0: its line, T1: its style
        LD      A,C
        CALL    SEATSTY
        LD      (T1),A
        PUSH    BC
        LD      A,(T0)
        LD      D,A
        LD      B,8
        CALL    CLRL
        POP     BC
        CALL    SEATED
        JR      Z,WS4
        LD      HL,T2
        INC     (HL)
        CALL    NAMEW           ; seated: its name,
        CALL    WSTXT
        LD      A,(ST+OFF_HOST) ;  HOST by the host's,
        CP      C
        JR      NZ,WS3
        LD      HL,SHOST
        LD      E,28
        CALL    WSTXT1
WS3:    LD      A,(T0)          ;  its bomber
        LD      D,A
        LD      E,12
        LD      B,FR_DOWN0
        CALL    SPRAT
        JR      WS5
WS4:    LD      HL,SDASH        ; empty: dashes, no bomber
        CALL    WSTXT
        CALL    SPRHIDE
WS5:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,WS1
        LD      D,160           ; ROUNDS: n  (LEFT/RIGHT)
        LD      B,8
        CALL    CLRL
        LD      HL,SROUNDS
        LD      DE,160*256+12
        LD      C,ST_FULL
        CALL    TXTAT
        LD      A,(ST+OFF_ROUNDS)
        LD      E,20
        LD      B,0
        CALL    NUMAT
        CALL    AMHOST
        JR      NZ,WS6
        LD      HL,SHINTLR
        LD      DE,160*256+23
        LD      C,ST_FULL
        CALL    TXTAT
WS6:    LD      D,176           ; what next
        LD      B,8
        CALL    CLRL
        LD      C,ST_FULL
        LD      HL,SWATCH
        LD      A,(MYSEAT)
        CP      NONE
        JR      Z,WS7
        LD      HL,SWAITH
        CALL    AMHOST
        JR      NZ,WS7
        LD      HL,SNEED2
        LD      A,(T2)
        CP      2
        JR      C,WS7
        LD      HL,SSTART
        LD      C,ST_HALF
WS7:    LD      D,176
        LD      B,0
        JP      CENTRE

; WSTXT: the string at HL big at byte 8 of seat C's row (T0), its style
; (T1). WSTXT1: at byte E. Preserves BC.
WSTXT:  LD      E,8
WSTXT1: PUSH    BC
        LD      A,(T0)
        LD      D,A
        LD      A,(T1)
        LD      C,A
        CALL    BIGAT
        POP     BC
        RET

; AMHOST: Z if we are seated and the host. Clobbers A.
AMHOST: LD      A,(MYSEAT)
        CP      NONE
        JR      Z,AMH1
        PUSH    HL
        LD      HL,ST+OFF_HOST
        CP      (HL)
        POP     HL
        RET
AMH1:   OR      A               ; (A = NONE: NZ)
        RET

; WFRAME: the host's: left and right (pushed) the rounds, FIRE starts.
WFRAME: CALL    AMHOST
        RET     NZ
        LD      A,(PRVDIR)      ; pushed this frame
        CPL
        LD      B,A
        LD      A,(INDIR)
        AND     B
        LD      (T0),A
        AND     D_LEFT
        JR      Z,WF1
        LD      A,(ST+OFF_ROUNDS)
        CP      2
        JR      C,WF1
        DEC     A
        LD      D,A
        LD      B,ACT_ROUNDS
        LD      E,0
        CALL    ACTQ
        SND     SND_SELECT
WF1:    LD      A,(T0)
        AND     D_RIGHT
        JR      Z,WF2
        LD      A,(ST+OFF_ROUNDS)
        CP      MAX_ROUNDS
        JR      NC,WF2
        INC     A
        LD      D,A
        LD      B,ACT_ROUNDS
        LD      E,0
        CALL    ACTQ
        SND     SND_SELECT
WF2:    LD      A,(EVBTN)
        OR      A
        RET     Z
        LD      B,ACT_START
        LD      DE,0
        CALL    ACTQ
        SND     SND_SELECT
        RET

; ---- the trophies ---------------------------------------------------------------
; RENTERR, RENTERG: after a round, after the game. Row 1 the winner (or a
; draw), big, in its style; row 2 the round (or sudden death); each seated
; seat on rows 4 + 5k (its name, its wins, its bomber), a trophy a win
; under it (15 at most); the game's winner cheering at dot 204, line 96;
; row 24 the time to the next. The winner's bomber cheers.
RENTERR: XOR    A
        JR      RESENTER
RENTERG: LD     A,1
RESENTER:
        LD      (RESFIN),A
        CALL    SNDOFF          ; (a draw has no jingle)
        LD      A,(ST+OFF_RESULT)
        LD      (RESSEAT),A
        LD      A,NONE
        LD      (RESTMR),A
        CALL    GBEGIN
        LD      A,(RESSEAT)     ; the winner: <name> WINS(!)
        CP      SEATS
        JR      NC,RE2
        LD      C,A
        CALL    NAMEW
        LD      HL,SWINS
        CALL    SPSTR
        LD      A,(RESFIN)
        OR      A
        JR      Z,RE1
        LD      A,'!'
        CALL    SPUT
RE1:    XOR     A
        LD      (DE),A
        LD      A,(RESSEAT)
        CALL    SEATSTY
        LD      C,A
        LD      HL,WORK
        JR      RE3
RE2:    LD      C,ST_FULL       ; none
        LD      HL,SDRAW
        LD      A,(RESFIN)
        OR      A
        JR      Z,RE3
        LD      HL,SNOWIN
RE3:    LD      D,8
        LD      B,1
        CALL    CENTRE
        LD      A,(RESFIN)      ; a round's: ROUND n, or SUDDEN DEATH
        OR      A
        JR      NZ,RE5
        LD      A,(ST+OFF_SUDDEN)
        OR      A
        JR      Z,RE4
        LD      HL,SSUDDEN
        LD      DE,16*256+14
        LD      C,ST_FULL
        CALL    TXTAT
        JR      RE5
RE4:    LD      HL,SRROUND
        LD      DE,16*256+19
        LD      C,ST_FULL
        CALL    TXTAT
        LD      A,(ST+OFF_ROUND)
        LD      B,0
        CALL    NUMAT
RE5:    LD      A,32            ; T0: the next row's line (32 + 40 k)
        LD      (T0),A
        LD      C,0
RE6:    LD      HL,RESROW       ; RESROW: each seat's line (0: none)
        LD      B,0
        ADD     HL,BC
        LD      (HL),0
        CALL    SEATED
        JP      Z,RE9
        LD      A,(T0)
        LD      (HL),A
        LD      A,C
        CALL    SEATSTY
        LD      (T1),A
        CALL    NAMEW           ; its name,
        CALL    WSTXT
        LD      A,C             ; its wins: ST + OFF_PLAYERS + 10 C + P_WINS
        ADD     A,A
        LD      E,A
        ADD     A,A
        ADD     A,A
        ADD     A,E
        LD      E,A
        LD      D,0
        LD      HL,ST+OFF_PLAYERS+P_WINS
        ADD     HL,DE
        LD      A,(HL)
        LD      (T2),A
        PUSH    BC
        LD      E,26
        LD      A,(T0)
        LD      D,A
        LD      A,(T1)
        LD      C,A
        LD      A,(T2)
        LD      B,1
        CALL    NUMAT
        POP     BC
        LD      A,(T0)          ; its bomber
        LD      D,A
        LD      E,12
        LD      B,FR_DOWN0
        CALL    SPRAT
        LD      A,(T2)          ; a trophy a win, 15 at most, on the row under
        OR      A
        JR      Z,RE8
        CP      16
        JR      C,RE7
        LD      A,15
RE7:    PUSH    BC
        LD      B,A
        LD      A,(T0)
        ADD     A,8
        LD      D,A
        LD      E,8
        CALL    TROPHIES
        POP     BC
RE8:    LD      A,(T0)
        ADD     A,40
        LD      (T0),A
RE9:    INC     C
        LD      A,C
        CP      SEATS
        JP      NZ,RE6
        LD      A,(RESSEAT)     ; the game's winner, big as the rest here
        CP      SEATS
        JR      NC,RE10
        LD      C,A
        LD      A,(RESFIN)
        OR      A
        JR      Z,RE11
        LD      DE,96*256+204
        LD      B,FR_WIN0
        CALL    SPRAT
        SND     MUS_GAME
        RET
RE10:   LD      A,(RESFIN)      ; the jingle
        OR      A
        RET     Z
        SND     MUS_GAME
        RET
RE11:   SND     MUS_WIN
        RET

; TROPHIES: B trophies from window line D, byte E (2 bytes each).
TROPHIES:
        LD      A,(TANIM+T_TROPHY*4)
        LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        PUSH    DE
        LD      DE,TILEART
        ADD     HL,DE
        POP     DE
        LD      (TROSRC),HL
TR1:    LD      A,E
        CP      39
        RET     NC
        PUSH    BC
        PUSH    DE
        CALL    LINEAT
        LD      (_g_dst),HL
        LD      HL,(TROSRC)
        LD      (_g_src),HL
        LD      A,2
        LD      (_g_w),A
        LD      A,16
        LD      (_g_h),A
        CALL    _g_blit
        POP     DE
        POP     BC
        CALL    TROCOL
        INC     E
        INC     E
        DEC     B
        JR      NZ,TR1
        RET

; RESFRAME: the winner cheers (two frames, 16 jiffies each); the timer,
; when it changes.
RESFRAME:
        LD      A,(RESSEAT)
        CP      SEATS
        JR      NC,RF2
        LD      C,A
        LD      A,(FRML)
        RRCA
        RRCA
        RRCA
        RRCA
        AND     1
        ADD     A,FR_WIN0
        LD      B,A
        LD      A,(RESFIN)
        OR      A
        JR      Z,RF1
        LD      DE,96*256+204
        CALL    SPRAT
        JR      RF2
RF1:    LD      HL,RESROW
        LD      E,C
        LD      D,0
        ADD     HL,DE
        LD      A,(HL)
        OR      A
        JR      Z,RF2
        LD      D,A
        LD      E,12
        CALL    SPRAT
RF2:    LD      A,(ST+OFF_TIMER)
        LD      HL,RESTMR
        CP      (HL)
        RET     Z
        LD      B,(HL)
        LD      (HL),A
        LD      A,B             ; the first: the line, its number's place
        CP      NONE
        JR      NZ,RF4
        LD      D,192
        LD      B,8
        CALL    CLRL
        LD      HL,SNEXT
        LD      A,(RESFIN)
        OR      A
        JR      Z,RF3
        LD      HL,SBACK
RF3:    LD      DE,192*256+8
        LD      C,ST_FULL
        CALL    TXTAT
        LD      A,E
        LD      (RESTXE),A
RF4:    LD      A,(RESTXE)      ; then only the number (15-0: below 10 a
        LD      E,A             ;  space after it, over a 1 of 10-15)
        LD      D,192
        LD      BC,ST_FULL      ; (B 0: not BIG)
        LD      A,(RESTMR)
        CALL    NUMAT           ; (E past it: TXTAT's)
        LD      A,(RESTMR)
        CP      10
        RET     NC
        LD      HL,SSPACE
        JP      TXTAT

SROOM:  DB      "ROOM ",0
SKEYS:  DB      "K0: LEAVE    M: SOUND",0
SHOST:  DB      "HOST",0
SDASH:  DB      "--------",0
SROUNDS: DB     "ROUNDS:",0
SHINTLR: DB     "(LEFT/RIGHT)",0
SWATCH: DB      "WATCHING: THE ROOM IS FULL",0
SWAITH: DB      "WAITING FOR THE HOST TO START",0
SNEED2: DB      "WAITING FOR PLAYERS",0
SSTART: DB      "PRESS FIRE TO START",0
SWINS:  DB      " WINS",0
SDRAW:  DB      "DRAW",0
SNOWIN: DB      "NO WINNER",0
SSUDDEN: DB     "SUDDEN DEATH",0
SRROUND: DB     "ROUND ",0
SNEXT:  DB      "NEXT ROUND IN ",0
SBACK:  DB      "BACK TO THE ROOM IN ",0
SSPACE: DB      " ",0
