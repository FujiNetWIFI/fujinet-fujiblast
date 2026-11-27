; menu.inc -- the title, the name, the rooms (src/menus.c; the Astrocade's
; p_menu.inc for the logic, the C client's PMD 85 layout: text row r is
; window line 8r, a BIG row's column c is byte 2c).

; ---- the title ----------------------------------------------------------------------
; TITLE: the logo, FOR FUJINET, the four bombers walking along line 96,
; PRESS FIRE, the tag line, the colours (C changes them: mono, ColorACE),
; the sound (S: off, the beeper, the MIF 85 if one answered); FIRE (or EOL)
; goes on.
TITLE:  SND     MUS_TITLE
TITLE1: CALL    GBEGIN
        CALL    LOGO
        LD      HL,SFORFN
        LD      D,64
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SPRESS
        LD      D,144
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,STAG
        LD      D,168
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SCMONO
        LD      A,(CMODE)
        OR      A
        JR      Z,TI0
        LD      HL,SCACE
        CP      CM_RGBM
        JR      NZ,TI0
        LD      HL,SCRGBM
TI0:    LD      D,184
        LD      B,0
        LD      C,ST_HALF
        CALL    CENTRE
        LD      HL,SSOFF        ; the sound
        LD      A,(FLAGS)
        AND     FL_MUTE
        JR      NZ,TI0A
        LD      HL,SSBEEP
        LD      A,(SDEV)
        OR      A
        JR      Z,TI0A
        LD      HL,SSMIF
TI0A:   LD      D,192
        LD      B,0
        LD      C,ST_HALF
        CALL    CENTRE
        XOR     A
        LD      (T0),A          ; T0: the walk (Atari dots, 0-167), T1: jiffies
        LD      (T1),A          ;  to its next (one every other)
TI1:    CALL    FRAME
        LD      A,(DT)          ; the walk on
        LD      HL,T1
        ADD     A,(HL)
TI2:    CP      2
        JR      C,TI3
        SUB     2
        PUSH    AF
        LD      A,(T0)
        INC     A
        CP      168
        JR      C,TI2A
        XOR     A
TI2A:   LD      (T0),A
        POP     AF
        JR      TI2
TI3:    LD      (HL),A
        LD      C,0
TI4:    LD      A,C             ; bomber n: 40 n on, mod 168
        ADD     A,A
        ADD     A,A
        ADD     A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      HL,T0
        ADD     A,(HL)
        JR      C,TI4A
        CP      168
        JR      C,TI4B
TI4A:   SUB     168
TI4B:   CP      153             ; (off the right: not shown)
        JR      C,TI5
        CALL    SPRHIDE
        JR      TI7
TI5:    LD      E,A             ; dots: half again
        OR      A
        RRA
        ADD     A,E
        LD      E,A
        LD      B,FR_RIGHT0     ; its step: right0, or right1/2 by seat
        LD      A,(FRML)
        AND     8
        JR      Z,TI6
        LD      A,C
        AND     1
        ADD     A,FR_RIGHT1
        LD      B,A
TI6:    LD      D,96
        CALL    SPRAT
TI7:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,TI4
        CALL    SPRFLUSH
        LD      A,(EVBTN)
        OR      A
        JR      NZ,TI9
        LD      A,(EVKEY)
        CP      'C'             ; C: mono, RGBM, ColorACE, the title again
        JR      NZ,TI8
        LD      A,(CMODE)       ; (0 -> 2 -> 1 -> 0)
        DEC     A
        JP      P,TIC1
        LD      A,CM_RGBM
TIC1:   LD      (CMODE),A
        CALL    CSET
        CALL    SAVEPF          ; (kept)
        SND     SND_SELECT
        JP      TITLE1
TI8:    CP      'S'             ; S: off, the beeper, the MIF 85, off again
        JR      NZ,TI8A
        CALL    SNDOFF
        CALL    SAASTOP
        LD      HL,FLAGS
        LD      A,(HL)
        AND     FL_MUTE
        JR      Z,TS8B
        LD      A,(HL)          ; off: the beeper (and the music on again)
        AND     0FFH-FL_MUTE-FL_NOLP
        LD      (HL),A
        XOR     A
        JR      TS8D
TS8B:   LD      A,(SDEV)        ; the beeper: the MIF 85 (if it answered), or off
        OR      A
        JR      NZ,TS8C
        LD      A,(MIFOK)
        OR      A
        JR      NZ,TS8D
TS8C:   LD      A,(HL)          ; off
        OR      FL_MUTE
        LD      (HL),A
        XOR     A
TS8D:   LD      (SDEV),A
        CALL    SAVEPF          ; (kept)
        SND     SND_SELECT      ; (none when off)
        JP      TITLE1
TI8A:   CP      K_ENT
        JR      NZ,TI1
TI9:    JP      SNDOFF

SFORFN: DB      "FOR FUJINET",0
SPRESS: DB      "PRESS FIRE",0
STAG:   DB      "BOMBS AND BLASTS FOR 2-4",0
SCMONO: DB      "C: MONO",0
SCACE:  DB      "C: COLORACE",0
SCRGBM: DB      "C: RGBM",0
SSOFF:  DB      "S: SOUND OFF",0
SSBEEP: DB      "S: SOUND BEEPER",0
SSMIF:  DB      "S: SOUND MIF 85",0

; LOGO: the logo at window line 24, centred (src/pmd85/gfx.c gfx_logo): each
; of its LOGO_LINES lines one of logo_rows (logo_line says which).
LOGO:   LD      B,0             ; b = the line
LG1:    LD      A,B
        ADD     A,24
        LD      D,A
        LD      E,(40-LOGO_BYTES)/2
        CALL    LINEAT
        LD      (_g_dst),HL
        LD      L,B
        LD      H,0
        LD      DE,_logo_line
        ADD     HL,DE
        LD      L,(HL)          ; logo_rows + LOGO_BYTES * logo_line[b]
        LD      H,0
        LD      D,H
        LD      E,L
        LD      C,LOGO_BYTES-1
LG2:    ADD     HL,DE
        DEC     C
        JR      NZ,LG2
        LD      DE,_logo_rows
        ADD     HL,DE
        LD      (_g_src),HL
        LD      A,LOGO_BYTES
        LD      (_g_w),A
        LD      A,1
        LD      (_g_h),A
        PUSH    BC
        CALL    _g_blit         ; (clobbers everything)
        POP     BC
        INC     B
        LD      A,B
        CP      LOGO_LINES
        JR      NZ,LG1
        RET

; ---- the name (menus.c name_entry, the keyboard's) --------------------------------
; Letters and digits type it (8 at most), DEL rubs out, EOL ends it (two
; at least). FL_TYPE meanwhile: M is a letter, not the sound.
NAMEIN: CALL    GBEGIN
        LD      HL,SYNAME       ; row 6 big, row 14
        LD      D,48
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SNHELP
        LD      D,112
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,MYNAME
        LD      B,NAME_LEN+1
        XOR     A
NM0:    LD      (HL),A
        INC     HL
        DJNZ    NM0
        LD      (T0),A          ; T0: letters so far
        LD      A,(FLAGS)
        OR      FL_TYPE
        LD      (FLAGS),A
NMSHOW: LD      D,80            ; row 10: the name, the cursor after it
        LD      B,8
        CALL    CLRL
        LD      HL,MYNAME
        LD      DE,80*256+12
        LD      C,ST_HALF
        CALL    BIGAT
        LD      A,(T0)
        CP      NAME_LEN
        JR      NC,NM1
        LD      A,'-'
        LD      B,1
        LD      C,ST_FULL
        CALL    CHARAT
NM1:    CALL    FRAME
        LD      A,(EVKEY)
        CP      K_ENT
        JR      Z,NMEND
        CP      K_BACK
        JR      Z,NMRUB
        CALL    UPALNUM         ; (boot.inc: a letter or a digit, upper case)
        JR      Z,NM1
        LD      C,A
        LD      A,(T0)
        CP      NAME_LEN
        JR      NC,NM1
        CALL    NMAT
        LD      (HL),C
        INC     A
        LD      (T0),A
        SND     SND_SELECT
        JR      NMSHOW
NMRUB:  LD      A,(T0)
        OR      A
        JR      Z,NM1
        DEC     A
        LD      (T0),A
        CALL    NMAT
        LD      (HL),0
        JR      NMSHOW
NMEND:  LD      A,(T0)          ; two letters at least
        CP      2
        JR      C,NM1
        LD      A,(FLAGS)
        AND     0FFH-FL_TYPE
        LD      (FLAGS),A
        SND     SND_SELECT
        RET
; NMAT: HL = MYNAME + A. Preserves A, BC.
NMAT:   LD      HL,MYNAME
        ADD     A,L
        LD      L,A
        LD      A,H
        ADC     A,0
        LD      H,A
        LD      A,L
        SUB     MYNAME % 256
        RET

SYNAME: DB      "WHAT IS YOUR NAME?",0
SNHELP: DB      "LETTERS AND DIGITS, THEN EOL",0

; ---- the rooms (menus.c table_list, net.c net_tables) -----------------------------
; TLSTART: T asked for (again every ASK_AGAIN jiffies until the count
; comes); TLTICK, each frame after the link's step: the list drawn once
; every record is in (JOIN_WAIT jiffies at most); then up and down choose,
; FIRE or EOL joins: SRVTBL = its id. A: 0 on, 1 picked, 2 no list.
TLSTART: LD     A,0FFH
        LD      (TBLN),A
        XOR     A
        LD      (TBLHAVE),A
        LD      (SEL),A
        LD      (NSEL),A        ; (0: the list not drawn yet)
        LD      (TLASK),A
        LD      HL,0            ; (the jiffies waited)
        LD      (JOINT),HL
        LD      A,(TXF)
        OR      TX_TABLES
        LD      (TXF),A
        RET

TLTICK: LD      A,(NSEL)
        OR      A
        JP      NZ,TLUI
        LD      A,(DT)          ; waiting: JOIN_WAIT jiffies at most
        LD      E,A
        LD      D,0
        LD      HL,(JOINT)
        ADD     HL,DE
        LD      (JOINT),HL
        LD      BC,-JOIN_WAIT
        ADD     HL,BC
        JR      NC,TL1
TLFAIL: LD      A,2
        RET
TL1:    LD      A,(TBLN)
        CP      0FFH
        JR      NZ,TL3
        LD      HL,TLASK        ; no count yet: T again every ASK_AGAIN
        LD      A,(HL)
        ADD     A,E
        LD      (HL),A
        CP      ASK_AGAIN
        JR      C,TLON
        LD      (HL),0
        LD      A,(TXF)
        OR      TX_TABLES
        LD      (TXF),A
TLON:   XOR     A
        RET
TL3:    OR      A               ; the count: none is no answer
        JR      Z,TLFAIL
        LD      C,A             ; every record in?
        LD      B,0
        LD      HL,TMASK-1
        ADD     HL,BC
        LD      A,(TBLHAVE)
        AND     (HL)
        CP      (HL)
        JR      NZ,TLON
        LD      A,C
        LD      (NSEL),A        ; the list
        LD      A,0FFH
        LD      (SELD),A
        CALL    GBEGIN
        LD      HL,SPICK
        LD      D,8
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SCHOOSE
        LD      D,176
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        CALL    TLROWS
        XOR     A               ; asked again in LIST_AGAIN
        LD      (TLASK),A
        LD      HL,0
        LD      (JOINT),HL
        JP      TLON

; TLROWS: the rooms' lines (NSEL of them), the cursor's column blank.
; Clobbers A, BC, DE, HL.
TLROWS: LD      C,0
TL4:    PUSH    BC              ; room i on row 5 + 2i
        CALL    TBLREC
        PUSH    HL
        LD      HL,WORK         ; its line in WORK: 40 spaces,
        LD      B,40
TL5:    LD      (HL),' '
        INC     HL
        DJNZ    TL5
        LD      (HL),0
        POP     HL
        PUSH    HL
        LD      DE,8            ; its name (12) at 4,
        ADD     HL,DE
        LD      DE,WORK+4
        LD      B,12
TL6:    LD      A,(HL)
        OR      A
        JR      Z,TL7
        LD      (DE),A
        INC     HL
        INC     DE
        DJNZ    TL6
TL7:    POP     HL
        LD      DE,20           ; seated/seats at 18,
        ADD     HL,DE
        LD      A,(HL)
        ADD     A,'0'
        LD      (WORK+18),A
        LD      A,'/'
        LD      (WORK+19),A
        INC     HL
        LD      A,(HL)
        ADD     A,'0'
        LD      (WORK+20),A
        INC     HL
        LD      A,(HL)          ; and what it does at 24
        OR      A
        LD      HL,SWAITG
        JR      Z,TL8
        LD      HL,SPLAYG
TL8:    LD      DE,WORK+24
        LD      BC,7
        LDIR
        POP     BC
        PUSH    BC
        CALL    TLLINE
        LD      E,0
        LD      HL,WORK
        LD      C,ST_FULL
        CALL    TXTAT
        POP     BC
        INC     C
        LD      A,(NSEL)
        CP      C
        JR      NZ,TL4
        RET

; TLREF: while the list is up, it is asked for again every LIST_AGAIN
; jiffies: the seats and what each room does stay current, and the answer
; keeps the link alive (the server answers a PING only at a table, so
; without it the link was given up after DEAD_AFTER). A whole answer
; redraws the lines (TLASK: one is awaited), or the list afresh when the
; count changed (NSEL 0). Clobbers A, BC, DE, HL.
TLREF:  LD      A,(TLASK)
        OR      A
        JR      Z,TLR2
        LD      A,(TBLN)        ; awaited: all in?
        CP      0FFH
        JR      Z,TLR2
        OR      A
        JR      Z,TLR1           ; (no rooms: the list kept)
        LD      C,A
        LD      B,0
        LD      HL,TMASK-1
        ADD     HL,BC
        LD      A,(TBLHAVE)
        AND     (HL)
        CP      (HL)
        JR      NZ,TLR2
        LD      A,(NSEL)
        CP      C
        JR      Z,TLR0
        XOR     A               ; another count: drawn afresh
        LD      (NSEL),A
        LD      (SEL),A
        LD      (TLASK),A
        LD      HL,0
        LD      (JOINT),HL
        RET
TLR0:    CALL    TLROWS
        LD      A,0FFH          ; (the cursor again)
        LD      (SELD),A
TLR1:    XOR     A
        LD      (TLASK),A
TLR2:    LD      A,(DT)          ; the next ask
        LD      E,A
        LD      D,0
        LD      HL,(JOINT)
        ADD     HL,DE
        LD      (JOINT),HL
        LD      BC,-LIST_AGAIN
        ADD     HL,BC
        RET     NC
        LD      HL,0
        LD      (JOINT),HL
        LD      A,0FFH
        LD      (TBLN),A
        XOR     A
        LD      (TBLHAVE),A
        INC     A
        LD      (TLASK),A
        LD      A,(TXF)
        OR      TX_TABLES
        LD      (TXF),A
        RET

; TBLREC: HL = record C (TBLS + 24 C). Clobbers A, DE.
TBLREC: LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      E,A
        ADD     A,A
        ADD     A,E
        LD      E,A
        LD      D,0
        LD      HL,TBLS
        ADD     HL,DE
        RET

; TLLINE: D = room C's line (row 5 + 2C). Clobbers A.
TLLINE: LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,40
        LD      D,A
        RET

TLUI:   CALL    TLREF           ; asked again
        LD      A,(NSEL)
        OR      A
        JP      Z,TLON          ; (to be drawn afresh)
        LD      A,(PRVDIR)      ; up, down (pushed, not held)
        CPL
        LD      B,A
        LD      A,(INDIR)
        AND     B
        LD      B,A
        AND     D_UP
        JR      Z,TLU1
        LD      A,(SEL)
        OR      A
        JR      Z,TLU1
        DEC     A
        LD      (SEL),A
        SND     SND_SELECT
TLU1:   LD      A,B
        AND     D_DOWN
        JR      Z,TLU2
        LD      A,(SEL)
        INC     A
        LD      HL,NSEL
        CP      (HL)
        JR      Z,TLU2
        LD      (SEL),A
        SND     SND_SELECT
TLU2:   LD      A,(SEL)         ; the cursor, when it moved
        LD      HL,SELD
        CP      (HL)
        JR      Z,TLU5
        LD      (HL),A
        LD      C,0
TLU3:   CALL    TLLINE
        LD      E,2
        LD      A,(SEL)
        CP      C
        LD      A,' '
        JR      NZ,TLU4
        LD      A,'>'
TLU4:   PUSH    BC
        LD      B,0
        LD      C,ST_FULL
        CALL    CHARAT
        POP     BC
        INC     C
        LD      A,(NSEL)
        CP      C
        JR      NZ,TLU3
TLU5:   LD      A,(EVBTN)       ; FIRE or EOL: that one
        OR      A
        JR      NZ,TLU6
        LD      A,(EVKEY)
        CP      K_ENT
        JP      NZ,TLON
TLU6:   LD      A,(SEL)         ; SRVTBL = its id
        LD      C,A
        CALL    TBLREC
        LD      DE,SRVTBL
        LD      BC,TABLE_LEN
        LDIR
        XOR     A
        LD      (SRVTBL+TABLE_LEN),A
        SND     SND_SELECT
        LD      A,1
        RET

LIST_AGAIN EQU  300             ; jiffies between the list's asks (DEAD_AFTER 900)

TMASK:  DB      1,3,7,0FH,1FH,3FH,7FH,0FFH
SPICK:  DB      "PICK A ROOM",0
SCHOOSE: DB     "STICK: CHOOSE    FIRE: JOIN",0
SWAITG: DB      "WAITING"
SPLAYG: DB      "PLAYING"
