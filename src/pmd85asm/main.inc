; main.inc -- src/main.c: the start, the rooms, a table (the Astrocade's
; main.inc, transcribed). So far a link test: the rooms asked for, the
; first joined, and each commit's state shown as numbers.

; ---- the start ----------------------------------------------------------------
MAININIT:
        CALL    BOOT            ; the rigs' test hook, the appkeys
        CALL    TITLE
        LD      A,(MYNAME)      ; (no name yet: the menus will ask)
        OR      A
        JR      NZ,TOP
        LD      HL,SDEFNM
        LD      DE,MYNAME
        LD      BC,7
        LDIR

; ---- the rooms, when no table is known (menus.c table_list) ---------------------
TOP:    LD      A,(SRVTBL)
        OR      A
        JR      NZ,TABLE
        CALL    CONN            ; "CONNECTING", the socket: A = 1 open
        OR      A
        JR      Z,TOPNA
        CALL    NINIT
        LD      HL,0            ; (the jiffies waited)
        LD      (JOINT),HL
        LD      A,TX_TABLES
        LD      (TXF),A
TOPL:   CALL    FRAME
        CALL    NSTEP
        LD      A,(NEVT)
        AND     EV_LOST
        JR      NZ,TOPNA
        LD      A,(TBLN)        ; the count, and every record in
        CP      0FFH
        JR      Z,TOPW
        OR      A
        JR      Z,TOPNA
        LD      C,A
        LD      B,0
        LD      HL,TMASK-1
        ADD     HL,BC
        LD      A,(TBLHAVE)
        AND     (HL)
        CP      (HL)
        JR      NZ,TOPW
        LD      HL,TBLS-TABLE_REC       ; the last: SRVTBL = its id
        LD      DE,TABLE_REC
TOPR:   ADD     HL,DE
        DEC     C
        JR      NZ,TOPR
        LD      DE,SRVTBL
        LD      BC,TABLE_LEN
        LDIR
        XOR     A
        LD      (SRVTBL+TABLE_LEN),A
        JR      TABLE
TOPW:   LD      HL,(JOINT)      ; 600 jiffies at most
        LD      A,(DT)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        LD      (JOINT),HL
        LD      DE,-600
        ADD     HL,DE
        JR      NC,TOPL
TOPNA:  LD      A,M_NOANS       ; (no room to forget)
        JP      TFAIL
TMASK:  DB      1,3,7,0FH,1FH,3FH,7FH,0FFH
SDEFNM: DB      "PMDASM",0

; ---- at a table (main.c play_table) ----------------------------------------------
TABLE:  CALL    JOIN            ; the room kept, "JOINING", the socket
        OR      A
        JP      Z,TNOANS
        CALL    NHELLO          ; the link's counters, the state zeroed, HELLO
        XOR     A
        LD      (SHOWN),A
        LD      (COMMITS),A
        CALL    LTSCR
MAINLP: CALL    FRAME
        LD      HL,(_pmd_passes)
        INC     HL
        LD      (_pmd_passes),HL
        CALL    NSTEP           ; the link's step: NEVT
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
        LD      A,(NEVT)
        AND     EV_STATE
        CALL    NZ,LTSHOW
        JP      MAINLP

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
        CALL    FAIL
        JP      TOP

; ---- the link test's screen --------------------------------------------------------
; LTSCR: the labels. LTSHOW: a commit's numbers, the seats' names.
LTSCR:  LD      D,0
        LD      B,200
        CALL    CLRLN
        LD      HL,SLTEST
        LD      D,8
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,LTLAB
        LD      D,40
LTS1:   LD      A,(HL)
        OR      A
        RET     Z
        LD      E,4
        LD      C,ST_HALF
        CALL    TXTAT
        INC     HL
        LD      A,D
        ADD     A,12
        LD      D,A
        JR      LTS1
SLTEST: DB      "LINK TEST",0
LTLAB:  DB      "TABLE",0,"SEAT",0,"PHASE",0,"SEQ",0,"TIMER",0,"SEATED",0
        DB      "COMMITS",0,"TAKEN",0,"BAD",0,"XFAIL",0,0

LTSHOW: LD      HL,COMMITS
        INC     (HL)
        LD      HL,SRVTBL
        LD      DE,40*256+14
        LD      C,ST_FULL
        CALL    TXTAT
        LD      HL,LTVALS
        LD      D,52
LTW1:   LD      C,(HL)          ; each value's place
        INC     HL
        LD      B,(HL)
        INC     HL
        LD      A,B
        OR      C
        JR      Z,LTW2
        PUSH    HL
        PUSH    DE
        LD      A,(BC)
        PUSH    AF
        LD      E,14            ; its old digits off
        LD      HL,SBLANK
        LD      C,ST_FULL
        CALL    TXTAT
        POP     AF
        LD      E,14
        LD      B,0
        CALL    NUMAT
        POP     DE
        POP     HL
        LD      A,D
        ADD     A,12
        LD      D,A
        JR      LTW1
LTW2:   LD      C,0             ; the seats' names, row 21 on
LTW3:   LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        PUSH    BC
        LD      E,A
        LD      D,0
        LD      HL,ST+OFF_NAMES
        ADD     HL,DE
        LD      DE,WORK
        LD      BC,NAME_LEN
        LDIR
        XOR     A
        LD      (DE),A
        POP     BC
        PUSH    BC
        LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,160
        LD      D,A
        LD      E,4
        LD      HL,SBLANK
        LD      C,ST_FULL
        CALL    TXTAT
        LD      E,4
        LD      HL,WORK
        CALL    TXTAT
        POP     BC
        INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,LTW3
        RET
; (a 0 ends it)
LTVALS: DW      MYSEAT,ST+OFF_PHASE,ST+OFF_SEQ,ST+OFF_TIMER,ST+OFF_SEATED
        DW      COMMITS,TAKEN,NBAD,NXFAIL,0
SBLANK: DB      "        ",0
