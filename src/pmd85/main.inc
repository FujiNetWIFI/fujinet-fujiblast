; main.inc -- src/main.c: the start, the rooms, a table (the Astrocade's
; main.inc, transcribed).
;
; The lobby's appkeys say who we are and where to play; else we ask, and
; list the rooms. At a table each frame runs the link's step (net.inc),
; then the screen the state's phase wants: the waiting room and the
; trophies (room.inc), the arena (arena.inc); then the bombers.

; ---- the start ----------------------------------------------------------------
MAININIT:
        IF      TESTSC
        JP      TSTART          ; a test build: its offline scene (test.inc)
        ENDIF
        CALL    AKLOAD          ; the appkeys
GOTITLE: CALL   TITLE           ; (K0 on the room list comes back here)
        LD      A,(MYNAME)      ; no name: ask, and keep it
        OR      A
        JR      NZ,TOP
        CALL    NAMEIN
        CALL    SAVENM

; ---- the rooms, when no table is known (menus.c table_list) ---------------------
TOP:    LD      A,(SRVTBL)
        OR      A
        JR      NZ,TABLE
        CALL    CONN            ; "CONNECTING", the socket: A = 1 open
        OR      A
        JR      Z,TOPNA
        CALL    NINIT
        CALL    TLSTART         ; the list asked for
TOPL:   CALL    FRAME
        CALL    NSTEP
        LD      A,(EVKEY)       ; K0: the socket closed, the title again
        CP      K_CLR
        JR      Z,TOPBK
        LD      A,(NEVT)
        AND     EV_LOST
        JR      NZ,TOPNA
        CALL    TLTICK          ; A: 0 on, 1 picked, 2 no list
        OR      A
        JR      Z,TOPL
        DEC     A
        JR      Z,TABLE
TOPNA:  LD      A,M_NOANS       ; (no room to forget)
        JP      TFAIL
TOPBK:  CALL    SCLOSE
        JP      GOTITLE

; ---- at a table (main.c play_table) ----------------------------------------------
TABLE:  CALL    JOIN            ; the room kept, "JOINING", the socket
        OR      A
        JP      Z,TNOANS
        CALL    NHELLO          ; the link's counters, the state zeroed, HELLO
TABLE2: XOR     A               ; (a test scene comes in here)
        LD      (SHOWN),A
MAINLP: CALL    FRAME
        LD      HL,(_pmd_passes)
        INC     HL
        LD      (_pmd_passes),HL
        CALL    NSTEP           ; the link's step: NEVT
        IF      TESTSC
        CALL    TTICK           ; the scene's own (the blasts, the walkers)
        ENDIF
        LD      A,(NEVT)
        AND     EV_ERROR
        JP      NZ,TERR
        LD      A,(NEVT)
        AND     EV_LOST
        JP      NZ,TLOST
        LD      A,(NEVT)
        AND     EV_NOANS
        JP      NZ,TNOANS
        LD      A,(EVKEY)
        CP      K_CLR
        JP      Z,TLEAVE
        LD      A,(NLINK)       ; no state yet: nothing to show
        AND     NL_HEARD
        JR      Z,MAINLP
        LD      A,(NEVT)        ; a screen is picked only at a commit (ST is
        AND     EV_STATE        ;  patched as frames come: half a state between)
        JR      Z,ML7
        LD      A,(ST+OFF_PHASE)        ; the screen it wants (net.inc found our seat)
        CP      PH_GAMEOVER+1
        JR      C,ML4
        LD      A,PH_WAIT
ML4:    LD      C,A
        LD      B,0
        LD      HL,SCRFOR
        ADD     HL,BC
        LD      A,(HL)
        LD      HL,SHOWN
        CP      (HL)
        JR      NZ,ML5
        CP      S_ARENA         ; the arena again: a new round's
        JR      NZ,ML6
        LD      A,(ST+OFF_SEQ)
        LD      HL,SHSEQ
        CP      (HL)
        JR      Z,ML6
        LD      A,S_ARENA
ML5:    LD      (SHOWN),A       ; another screen: drawn afresh
        LD      A,(ST+OFF_SEQ)
        LD      (SHSEQ),A
        LD      HL,SCRENT
        JR      ML6A
ML6:    LD      HL,SCRST        ; the same one: the new state on it
ML6A:   CALL    SCRCALL
ML7:    LD      HL,SCRTK        ; and its frame
        CALL    SCRCALL
        CALL    SPRFLUSH
        JP      MAINLP

; SCRCALL: the routine table HL holds for the screen SHOWN.
SCRCALL: LD     A,(SHOWN)
        ADD     A,A
        ADD     A,L
        LD      L,A
        JR      NC,SCC1
        INC     H
SCC1:   LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        JP      (HL)

; by phase: the screen; by screen: what draws it afresh, takes a new state,
; runs its frame
SCRFOR: DB      S_WAIT,S_ARENA,S_ARENA,S_ROUND,S_GAME
SCRENT: DW      RETN,WENTER,AENTER,RENTERR,RENTERG
SCRST:  DW      RETN,WSTATE,ASTATE,RETN,RETN
SCRTK:  DW      RETN,WFRAME,ATICK,RESFRAME,RESFRAME
RETN:   RET

; the server said no
TERR:   LD      A,(NERR)
        CP      ERR_VERSION
        LD      A,M_NOROOM+80H
        JR      NZ,TFAIL
        LD      A,M_VERSION+80H
        JR      TFAIL
; the link went: say so, then join again (the room kept)
TLOST:  LD      A,M_LOST
        JR      TFAIL
; K0: give the seat up, BYE (a few passes to get it out), close
TLEAVE: LD      A,(NLINK)
        AND     NL_JOINED
        JR      Z,TLV1
        LD      B,ACT_LEAVE
        LD      DE,0
        CALL    ACTQ
TLV1:   LD      A,(TXF)
        OR      TX_BYE
        LD      (TXF),A
        LD      A,30
        LD      (RCOUNT),A
TLV2:   CALL    FRAME
        CALL    NSTEP
        LD      A,(TXF)
        OR      A
        JR      Z,TLV4
        LD      HL,RCOUNT
        DEC     (HL)
        JR      NZ,TLV2
TLV4:   LD      A,M_QUIET+80H
        JR      TFAIL
; no answer: give the table up
TNOANS: LD      A,M_NOANS+80H
; TFAIL: the socket closed, message A (b7: the room forgotten too), then
; the rooms again.
TFAIL:  LD      (MSGID),A
        CALL    SNDOFF
        CALL    FAIL
        JP      TOP
