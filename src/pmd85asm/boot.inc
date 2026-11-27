; boot.inc -- the rigs' test hook (src/test.c test_check), the lobby's
; appkeys (src/appkey.c), the socket (net_open, net_close) and the messages
; (screens.c message). The Astrocade's p_boot (src/astrocade/src/
; p_boot.inc), transcribed; fujinet-lib does the keys and the open and
; close (fnlib.c's fb_* calls: HL the argument, L the answer).
;
; FujiBlast's own key (fnlib.c: 80H up is creator 8080H, app 1) keeps the
; preferences, as Battleship keeps its (PREFS: AKPREF).
;
; Key 0 is the player's name, key 0x10 FujiBlast's server
; ("tcp://host:port/?table=id"). We keep only the table's id (SRVTBL) and
; FL_ROOM (the key holds our server); the open reads the key again and
; makes SPEC "N:TCP://HOST:PORT/" of it. Without the key, the server is
; the build's (gen/server: DEFSPEC), and the table one picked from its
; list (JOIN then writes the key).

AKNAME  EQU     0
AKROOM  EQU     10H
AKPREF  EQU     80H             ; creator 8080H, app 1, key 0

; the preferences' record, PF_LEN bytes: the colours (Battleship's
; colorMode: 1 mono, 2 RGBM, 3 ColorACE; 0, no key: mono), the sound off
; (1; 2: the round's music only, on the MIF 85), its device (1: the MIF 85,
; if one answers), the rest 0 (spare)
PF_COL  EQU     0
PF_MUTE EQU     1
PF_DEV  EQU     2               ; the sound's device (SDEV: 0 beeper, 1 MIF 85)
PF_LEN  EQU     8
PFC_MONO EQU    1
PFC_RGBM EQU    2
PFC_ACE EQU     3

; ---- test_check, then the keys -------------------------------------------------
; BOOT: a rig pokes TESTHK[0] = 5AH (scene in [2], its argument in [3])
; within 20 frames of seeing [1] = C3H: A = 1. Else the keys read: A = 0.
BOOT:   LD      A,0C3H
        LD      (TESTHK+1),A
        LD      A,20
        LD      (RCOUNT),A
BT1:    CALL    FRAME
        LD      A,(TESTHK)
        CP      5AH
        JR      Z,BT2
        LD      HL,RCOUNT
        DEC     (HL)
        JR      NZ,BT1
        CALL    AKLOAD
        XOR     A
        RET
BT2:    LD      A,0A5H
        LD      (TESTHK),A
        LD      A,1
        RET

; ---- the appkeys ------------------------------------------------------------------
; AKREAD: key B into fb_akbuf: A = its length (Z: none, or it failed).
; Clobbers everything.
AKREAD: LD      L,B
        LD      H,0
        CALL    _fb_akread
        LD      A,L
        OR      A
        RET

; AKLOAD: MYNAME = key 0, letters and digits up to 8, upper-cased (NUL
; padded); SRVTBL and FL_ROOM from key 0x10 (appkey_load).
AKLOAD: CALL    PFLOAD
        LD      HL,MYNAME       ; (MYNAME, then SRVTBL: ram.inc)
        LD      B,NAME_LEN+TABLE_LEN+2
AKL0:   LD      (HL),0
        INC     HL
        DJNZ    AKL0
        LD      A,(FLAGS)
        AND     0FFH-FL_ROOM
        LD      (FLAGS),A
        LD      B,AKNAME        ; the name
        CALL    AKREAD
        JR      Z,AKL3
        LD      B,A             ; B: the key's bytes left
        LD      HL,_fb_akbuf
        LD      DE,MYNAME
        LD      C,NAME_LEN
AKL1:   LD      A,(HL)
        INC     HL
        CALL    UPALNUM
        JR      Z,AKL2
        LD      (DE),A
        INC     DE
        DEC     C
        JR      Z,AKL3
AKL2:   DJNZ    AKL1
AKL3:   LD      B,AKROOM        ; the server: its table, if it has one
        CALL    AKREAD
        CP      5
        RET     C               ; (4 bytes or fewer: none)
        LD      B,A
        LD      HL,_fb_akbuf
AKL4:   LD      A,(HL)          ; to the "="
        INC     HL
        CP      '='
        JR      Z,AKL5
        DJNZ    AKL4
        RET
AKL5:   LD      DE,SRVTBL
        LD      C,TABLE_LEN
AKL6:   DEC     B
        JR      Z,AKL7
        LD      A,(HL)
        INC     HL
        CALL    UPALNUM
        JR      Z,AKL7
        CP      'A'             ; a letter: lower case
        JR      C,AKL6A
        ADD     A,20H
AKL6A:  LD      (DE),A
        INC     DE
        DEC     C
        JR      NZ,AKL6
AKL7:   LD      A,(SRVTBL)
        OR      A
        RET     Z
        LD      A,(FLAGS)
        OR      FL_ROOM
        LD      (FLAGS),A
        RET

; PFLOAD: CMODE, FL_MUTE and SDEV from the preferences' key, if there is one.
PFLOAD: LD      B,AKPREF
        CALL    AKREAD
        RET     Z
        LD      A,(_fb_akbuf+PF_COL)
        CP      PFC_RGBM        ; RGBM: 2, ColorACE: 1, else mono
        JR      Z,PFL1
        SUB     PFC_ACE
        LD      A,0
        JR      NZ,PFL1
        LD      A,CM_ACE
PFL1:   LD      (CMODE),A
        CALL    CSET
        LD      A,(_fb_akbuf+PF_DEV)    ; the MIF 85, if it is there
        LD      HL,MIFOK
        AND     (HL)
        LD      (SDEV),A
        LD      A,(_fb_akbuf+PF_MUTE)
        LD      B,FL_MUTE
        CP      1
        JR      Z,PFL2
        LD      B,FL_NOLP
        CP      2
        RET     NZ
PFL2:   LD      A,(FLAGS)
        OR      B
        LD      (FLAGS),A
        RET

; SAVEPF: the preferences' key = CMODE, FL_MUTE and SDEV (not in a test scene).
SAVEPF: LD      A,(FLAGS)
        AND     FL_TEST
        RET     NZ
        LD      HL,_fb_akbuf
        LD      B,PF_LEN
SPF1:   LD      (HL),0
        INC     HL
        DJNZ    SPF1
        LD      A,(CMODE)       ; 0 mono, 1 ColorACE, 2 RGBM
        CP      CM_RGBM         ; (RGBM: PFC_RGBM, the same)
        JR      Z,SPF2
        OR      A
        LD      A,PFC_MONO
        JR      Z,SPF2
        LD      A,PFC_ACE
SPF2:   LD      (_fb_akbuf+PF_COL),A
        LD      A,(FLAGS)       ; the sound: 1 off, 2 the music off, 0 on
        LD      B,A
        AND     FL_MUTE
        LD      A,1
        JR      NZ,SPF3
        LD      A,B
        AND     FL_NOLP
        LD      A,2
        JR      NZ,SPF3
        XOR     A
SPF3:   LD      (_fb_akbuf+PF_MUTE),A
        LD      A,(SDEV)
        LD      (_fb_akbuf+PF_DEV),A
        LD      HL,AKPREF*256+PF_LEN
        JP      _fb_akwrite

; UPALNUM: A upper-cased if a letter; 0 (Z) if not a letter or a digit.
UPALNUM: CP     'a'
        JR      C,UPA1
        CP      'z'+1
        JR      NC,UPA9
        SUB     20H             ; (NZ)
        RET
UPA1:   CP      'A'
        JR      C,UPA2
        CP      'Z'+1
        JR      NC,UPA9
        OR      A
        RET
UPA2:   CP      '0'
        JR      C,UPA9
        CP      '9'+1
        JR      NC,UPA9
        OR      A
        RET
UPA9:   XOR     A
        RET

; SPSTR: the string at HL (not its NUL) to DE. SPUT: A to DE.
SPSTR:  LD      A,(HL)
        OR      A
        RET     Z
        CALL    SPUT
        INC     HL
        JR      SPSTR
SPUT:   LD      (DE),A
        INC     DE
        RET

; AKSAVE: key H = fb_akbuf up to DE.
AKSAVE: PUSH    HL
        EX      DE,HL
        LD      DE,_fb_akbuf
        LD      A,L
        SUB     E
        POP     HL
        LD      L,A
        JP      _fb_akwrite

; SAVENM: key 0 = MYNAME (appkey_save_name).
SAVENM: LD      HL,MYNAME
        LD      DE,_fb_akbuf
        LD      B,NAME_LEN
SVN1:   LD      A,(HL)
        OR      A
        JR      Z,SVN2
        CALL    SPUT
        INC     HL
        DJNZ    SVN1
SVN2:   LD      H,AKNAME
        JR      AKSAVE

; SAVEROOM: key 0x10 = the build's server + SRVTBL, if the key isn't ours
; already (appkey_save_room).
SAVEROOM: LD    A,(FLAGS)
        AND     FL_ROOM
        RET     NZ
        LD      DE,_fb_akbuf
        LD      HL,DEFURL       ; "tcp://host:port/?table="
        CALL    SPSTR
        LD      HL,SRVTBL       ; the table
        LD      B,TABLE_LEN
SVR3:   LD      A,(HL)
        OR      A
        JR      Z,SVR4
        CALL    SPUT
        INC     HL
        DJNZ    SVR3
SVR4:   LD      H,AKROOM
        CALL    AKSAVE
        LD      A,(FLAGS)
        OR      FL_ROOM
        LD      (FLAGS),A
        RET

; CLRROOM: key 0x10 emptied; no table (appkey_clear_room).
CLRROOM: LD     HL,AKROOM*256
        CALL    _fb_akwrite
        XOR     A
        LD      (SRVTBL),A
        LD      A,(FLAGS)
        AND     0FFH-FL_ROOM
        LD      (FLAGS),A
        RET

; ---- the socket ---------------------------------------------------------------------
; SCLOSE: the socket closed, if it is open; the link down.
SCLOSE: LD      A,(NOPEN)
        OR      A
        JR      Z,SC1
        XOR     A
        LD      (NOPEN),A
        LD      HL,SPEC
        CALL    _fb_close
SC1:    XOR     A
        LD      (NLINK),A
        LD      (NKIND),A
        RET

; SOPEN: the socket "N:TCP://host:port/" (read and write) -- from key
; 0x10 (FL_ROOM), else DEFSPEC; a STATUS says it is connected (a failed
; open answers fine), and a lone 0 ends whatever came before, so our
; first frame is clean (nstrans.c's nst_open). A = 1 open (NLINK), 0 not.
SOPEN:  CALL    SCLOSE
        LD      A,(FLAGS)
        AND     FL_ROOM
        JR      NZ,SO1
        LD      DE,SPEC         ; the build's
        LD      HL,DEFSPEC
        CALL    SPSTR
        JR      SO2
SO1:    LD      B,AKROOM        ; the key again
        CALL    AKREAD
        JR      Z,SOFAIL
        LD      (T2),A          ; T2: its length
        LD      DE,SPEC
        CALL    SPECKEY
SO2:    XOR     A
        LD      (DE),A
        LD      HL,SPEC
        CALL    _fb_open        ; L: its unit (0: it failed)
        LD      A,L
        OR      A
        JR      Z,SOFAIL
        LD      (NUNIT),A
        LD      A,1
        LD      (NOPEN),A
        CALL    DWSTAT
        JR      C,SOFAIL1
        LD      A,(DWR+2)
        OR      A
        JR      Z,SOFAIL1
        XOR     A
        LD      (TXBUF),A
        LD      HL,TXBUF
        LD      E,1
        CALL    DWWRITE
        LD      A,NL_LINK
        LD      (NLINK),A
        LD      A,1
        RET
SOFAIL1: CALL   SCLOSE
SOFAIL: XOR     A
        LD      (NLINK),A
        RET

; SPECKEY: to DE, "N:" + the key's URL (fb_akbuf, T2 bytes) up to its "?"
; (a "/" before it dropped), upper-cased; ":9910" if it has no port; then
; "/".
SPECKEY: LD     HL,_fb_akbuf    ; its end: T2 bytes, or the "?"
        LD      A,(T2)
        LD      B,A
        LD      C,0
SK1:    LD      A,B
        OR      A
        JR      Z,SK2
        LD      A,(HL)
        OR      A
        JR      Z,SK2
        CP      '?'
        JR      Z,SK2
        INC     HL
        INC     C
        DEC     B
        JR      SK1
SK2:    LD      A,C             ; C: the URL's characters
        OR      A
        JR      Z,SK3
        DEC     HL              ; a "/" last: dropped
        LD      A,(HL)
        CP      '/'
        JR      NZ,SK3
        DEC     C
SK3:    LD      A,'N'
        CALL    SPUT
        LD      A,':'
        CALL    SPUT
        LD      B,0             ; B: its colons
        LD      HL,_fb_akbuf
        LD      A,C
        OR      A
        JR      Z,SK6
SK4:    LD      A,(HL)
        INC     HL
        CP      ':'
        JR      NZ,SK5
        INC     B
SK5:    CP      'a'             ; a..z up
        JR      C,SK5A
        CP      'z'+1
        JR      NC,SK5A
        SUB     20H
SK5A:   CALL    SPUT
        DEC     C
        JR      NZ,SK4
SK6:    LD      A,B             ; "tcp://host": one colon, no port
        CP      2
        JR      NC,SK8
        LD      HL,SPORT
        CALL    SPSTR
SK8:    LD      A,'/'
        JP      SPUT
SPORT:  DB      ":9910",0

; CONN: "CONNECTING", the socket (the build's server: the table list).
; A = 1 open.
CONN:   LD      A,M_CONN
        LD      (MSGID),A
        CALL    MSG
        JP      SOPEN

; JOIN: the room kept, "JOINING <table>", the socket. A = 1 open.
JOIN:   CALL    SAVEROOM
        LD      A,M_JOIN
        LD      (MSGID),A
        CALL    MSG
        JP      SOPEN

; FAIL: the socket closed, message MSGID (M_QUIET: none); its b7: the room
; forgotten too.
FAIL:   CALL    SCLOSE
        LD      A,(MSGID)
        AND     80H
        LD      (FAILRM),A      ; b7: the room too
        LD      A,(MSGID)
        AND     7FH
        LD      (MSGID),A
        CP      M_QUIET
        CALL    NZ,MSG
        LD      A,(FAILRM)
        OR      A
        RET     Z
        JP      CLRROOM

; ---- message ------------------------------------------------------------------------
; MSG: message MSGID on a clear screen (screens.c message: row 10 big, 13,
; 18): its two lines (the second the table's id for M_JOIN); then its time
; (1: none at all) or FIRE.
MSG:    CALL    GBEGIN
        LD      A,(MSGID)       ; its first line
        LD      C,A
        LD      B,0
        LD      HL,MSGA
        ADD     HL,BC
        ADD     HL,BC
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        LD      D,10*8
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      A,(MSGID)
        CP      M_JOIN
        JR      Z,MSG2
        LD      C,A             ; its second
        LD      B,0
        LD      HL,MSGB
        ADD     HL,BC
        ADD     HL,BC
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        JR      MSG2A
MSG2:   LD      HL,SRVTBL       ; the table: its id
MSG2A:  LD      D,13*8
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      A,(MSGID)
        LD      C,A
        LD      B,0
        LD      HL,MSGT         ; its time
        ADD     HL,BC
        LD      A,(HL)
        LD      (RCOUNT),A
        CP      1
        RET     Z
        OR      A
        JR      NZ,MSG5
        LD      HL,SFIRE        ; ... or FIRE
        LD      D,18*8
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
MSG4:   CALL    FRAME
        LD      A,(EVBTN)
        OR      A
        RET     NZ
        LD      A,(EVKEY)
        CP      K_ENT
        JR      NZ,MSG4
        RET
MSG5:   CALL    FRAME
        LD      HL,RCOUNT
        DEC     (HL)
        JR      NZ,MSG5
        RET

; the messages: each one's lines and time (0: FIRE, 1: none)
MSGA:   DW      SJOIN,SNOANS,SLOST,SSAIDNO,SSAIDNO,SCONN
MSGB:   DW      SNONE,SFROM,SAGAIN,SNOROOM,SUPDATE,SNONE
MSGT:   DB      1,0,120,0,0,1
SJOIN:  DB      "JOINING",0
SNOANS: DB      "NO ANSWER",0
SFROM:  DB      "FROM THE SERVER",0
SLOST:  DB      "CONNECTION LOST",0
SAGAIN: DB      "TRYING AGAIN",0
SSAIDNO: DB     "SERVER SAID NO",0
SNOROOM: DB     "NO SUCH ROOM",0
SUPDATE: DB     "UPDATE FUJIBLAST",0
SCONN:  DB      "CONNECTING",0
SNONE:  DB      0
SFIRE:  DB      "PRESS FIRE",0
