; menu.inc -- the title, the name, the rooms (src/menus.c; the Astrocade's
; p_menu.inc for the logic; the PMD 85's layout: text row r is window
; line 8r, a BIG row's column c is byte 2c).

; ---- the title ----------------------------------------------------------------------
; TITLE: the logo, FOR FUJINET, the four bombers walking along line 96,
; PRESS FIRE, the tag line, the colours (C changes them: mono, ColorACE),
; the sound (S: off, the beeper, the MIF 85 if one answered); FIRE (or EOL)
; goes on.
TITLE:  SND     MUS_TITLE
TITLE1: CALL    GBEGIN
TITLE2: CALL    LOGO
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
        LD      D,160
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SHELP
        LD      D,176
        LD      B,0
        LD      C,ST_HALF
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
        CALL    TISND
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
        LD      D,94            ; all drawn again in the new colours, over
        LD      B,20            ;  what was: only the bombers' lines and
        CALL    GBAND           ;  the C line (its text's length) cleared
        LD      D,184
        LD      B,8
        CALL    CLRLN
        JP      TITLE2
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
        LD      D,192           ; only its line again
        LD      B,8
        CALL    CLRLN
        CALL    TISND
        JP      TI1
TI8A:   CP      'H'             ; H: the help, then the title again
        JR      NZ,TI8B
        SND     SND_SELECT
        CALL    HELP
        JP      TITLE1
TI8B:   CP      K_ENT
        JP      NZ,TI1
TI9:    JP      SNDOFF

; TISND: the sound's line (S: off, the beeper, the MIF 85). Clobbers A,
; BC, DE, HL.
TISND:  LD      HL,SSOFF
        LD      A,(FLAGS)
        AND     FL_MUTE
        JR      NZ,TSN1
        LD      HL,SSBEEP
        LD      A,(SDEV)
        OR      A
        JR      Z,TSN1
        LD      HL,SSMIF
TSN1:   LD      D,192
        LD      B,0
        LD      C,ST_HALF
        JP      CENTRE

SFORFN: DB      "FOR FUJINET",0
SPRESS: DB      "PRESS FIRE",0
STAG:   DB      "BOMBS AND BLASTS FOR 2-4",0
SCMONO: DB      "C: MONO",0
SCACE:  DB      "C: COLORACE",0
SCRGBM: DB      "C: RGBM",0
SSOFF:  DB      "S: SOUND OFF",0
SSBEEP: DB      "S: SOUND BEEPER",0
SSMIF:  DB      "S: SOUND MIF 85",0
SHELP:  DB      "H: HELP",0

; HELP: the help, two pages (H on the title), each till FIRE. Clobbers A,
; BC, DE, HL.
HELP:   LD      HL,HLP1
        CALL    HPAGE
        SND     SND_SELECT
        LD      HL,HLP2
HPAGE:  PUSH    HL
        CALL    GBEGIN
        POP     HL
        CALL    PAGE
HPW:    CALL    FRAME
        LD      A,(EVBTN)
        OR      A
        JR      Z,HPW
        RET

; PAGE: the page at HL, entries of: line, byte, kind and the kind's data;
; line 0FFH ends it. Kind: a text style (ST_*, STC_*) and a NUL-ended
; string, at the byte or centred (byte 0FFH); HD_1, HD_2: a heading, BIG,
; in HDSTY's style for the mode, and its string; HD_A: HD_1's style, not
; BIG; HD_ICON: a power's icon, boxed as in the panel, its tile code.
; Clobbers A, BC, DE, HL.
HD_1    EQU     0F0H
HD_2    EQU     0F1H
HD_A    EQU     0F2H
HD_ICON EQU     0FEH
PAGE:   LD      A,(HL)
        CP      0FFH
        RET     Z
        LD      D,A
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      A,(HL)
        INC     HL
        CP      HD_ICON
        JR      NZ,PG1
        LD      A,(HL)          ; the icon
        INC     HL
        PUSH    HL
        PUSH    DE
        CALL    TSRCP
        POP     DE
        CALL    BLIT16
        POP     HL
        JR      PAGE
PG1:    LD      C,A
        LD      B,0             ; (not BIG)
        CP      HD_1
        JR      C,PG3           ; a style as it is
        CP      HD_A
        JR      Z,PG2
        INC     B               ; a heading: BIG
PG2:    AND     1               ; HDSTY[CMODE][kind & 1]
        PUSH    HL
        LD      L,A
        LD      A,(CMODE)
        ADD     A,A
        ADD     A,L
        LD      L,A
        LD      H,0
        PUSH    DE
        LD      DE,HDSTY
        ADD     HL,DE
        POP     DE
        LD      C,(HL)
        POP     HL
PG3:    PUSH    HL
        LD      A,E
        CP      0FFH
        JR      Z,PG4
        LD      A,B
        OR      A
        JR      Z,PG3A
        CALL    BIGAT
        JR      PG5
PG3A:   CALL    TXTAT
        JR      PG5
PG4:    CALL    CENTRE
PG5:    POP     HL
PG6:    LD      A,(HL)          ; past the string
        INC     HL
        OR      A
        JR      NZ,PG6
        JR      PAGE

; the headings' styles: mono full; ColorACE cyan, yellow; RGBM blue, magenta
HDSTY:  DB      ST_FULL,ST_FULL
        DB      STC_CYN,STC_YEL
        DB      STC_BLU,STC_MAG

; the help's pages: the banner's text (How to play, Powerups) and the keys
HLP1:   DB      0,1,HD_1,"HOW TO PLAY",0
        DB      16,1,HD_A,"1",0
        DB      16,3,ST_FULL,"DROP BOMBS. BLAST THE BLOCKS, AND THE",0
        DB      24,3,ST_FULL,"OTHER BOMBERS.",0
        DB      36,1,HD_A,"2",0
        DB      36,3,ST_FULL,"GRAB THE POWERUPS THE BLOCKS LEAVE",0
        DB      44,3,ST_FULL,"BEHIND.",0
        DB      56,1,HD_A,"3",0
        DB      56,3,ST_FULL,"ONCE IN A WHILE A BOMB IS A DUD.",0
        DB      64,3,ST_FULL,"TOUCH IT AND IT MIGHT GO OFF AGAIN.",0
        DB      76,1,HD_A,"4",0
        DB      76,3,ST_FULL,"THE LAST ONE STANDING WINS THE ROUND",0
        DB      84,3,ST_FULL,"AND A TROPHY. MOST TROPHIES WINS; A",0
        DB      92,3,ST_FULL,"TIE GOES TO SUDDEN DEATH.",0
        DB      112,1,HD_1,"KEYS",0
        DB      128,1,ST_FULL,"SPACE OR SHIFT",0
        DB      128,20,HD_A,"FIRE",0
        DB      128,24,ST_HALF,": A BOMB, CHOOSE",0
        DB      136,1,ST_FULL,"ARROWS OR Q A O P",0
        DB      136,20,ST_HALF,"WALK",0
        DB      144,1,ST_FULL,"EOL",0
        DB      144,20,ST_HALF,"END A NAME, CHOOSE",0
        DB      152,1,ST_FULL,"K0",0
        DB      152,20,ST_HALF,"LEAVE, BACK",0
        DB      160,1,ST_FULL,"DEL OR LEFT",0
        DB      160,20,ST_HALF,"RUB OUT",0
        DB      168,1,ST_FULL,"M",0
        DB      168,20,ST_HALF,"SOUND OFF AND ON",0
        DB      176,1,ST_FULL,"C  S",0
        DB      176,20,ST_HALF,"COLOURS, SOUND",0
        DB      192,0FFH,ST_HALF,"PRESS FIRE",0
        DB      0FFH
HLP2:   DB      0,1,HD_2,"POWERUPS",0
        DB      24,1,HD_ICON,T_FIRE
        DB      24,4,ST_FULL,"FIRE",0
        DB      32,4,ST_HALF,"A LONGER BLAST.",0
        DB      52,1,HD_ICON,T_BOMBUP
        DB      52,4,ST_FULL,"BOMB UP",0
        DB      60,4,ST_HALF,"ONE MORE BOMB AT A TIME.",0
        DB      80,1,HD_ICON,T_SPEED
        DB      80,4,ST_FULL,"SPEED",0
        DB      88,4,ST_HALF,"FASTER ON YOUR FEET.",0
        DB      108,1,HD_ICON,T_KICK
        DB      108,4,ST_FULL,"KICK",0
        DB      116,4,ST_HALF,"WALK INTO A BOMB AND IT SLIDES AWAY.",0
        DB      136,1,HD_ICON,T_GLOVE
        DB      136,4,ST_FULL,"GLOVE",0
        DB      144,4,ST_HALF,"FIRE AGAIN ON YOUR OWN BOMB TO",0
        DB      152,4,ST_HALF,"THROW IT.",0
        DB      192,0FFH,ST_HALF,"PRESS FIRE",0
        DB      0FFH

; LOGO: FUJIBLAST in 6x6 blocks (LOGOM, colart.inc: a column's block rows,
; bit 0 the top), with a shadow 2 dots right and down, from window line 24
; (even: ColorACE's line pairs), centred. The letters and the shadow in
; LGCOL's colours, the mode's: mono full and half bright, ColorACE yellow
; and red, RGBM red and blue (not mono's attributes: C shows a change).
LOGO:   LD      A,1
        LD      (LGM),A         ; the block row's bit
        LD      D,24            ; D: the window line
LGR:    LD      C,0             ; C: the line in the block row
LGL:    LD      A,C
        CP      2
        SBC     A,A
        LD      (LGTOP),A       ; (its first 2: the row above's shadow)
        PUSH    BC
        PUSH    DE
        LD      A,(CMODE)
        ADD     A,A
        LD      L,A
        LD      H,0
        LD      BC,LGCOL
        ADD     HL,BC
        LD      A,(HL)          ; the letters'
        PUSH    HL
        CALL    LGAT
        LD      (LGAL),A
        POP     HL
        INC     HL
        LD      A,(HL)          ; the shadow's
        CALL    LGAT
        LD      (LGAS),A
        LD      E,(40-LOGOW)/2
        CALL    LINEAT
        LD      DE,LOGOM        ; (a 0 before the first column)
        LD      B,LOGOW
LGB:    LD      A,(LGM)
        LD      C,A
        LD      A,(DE)          ; the column to the left
        LD      (LGLF),A
        INC     DE
        LD      A,(DE)          ; this column
        AND     C
        JR      Z,LGB1
        LD      A,(LGAL)        ; a letter's block
        OR      3FH
        JR      LGB5
LGB1:   LD      A,(LGTOP)
        OR      A
        JR      NZ,LGB2
        LD      A,(LGLF)        ; lines 2-5: the left block's, dots 0-1
        AND     C
        JR      Z,LGB5
        LD      A,03H
        JR      LGB4
LGB2:   LD      A,C             ; lines 0-1: the block above's, dots 2-5,
        RRCA                    ;  the one above left's, dots 0-1
        LD      C,A
        LD      A,(DE)
        AND     C
        JR      Z,LGB3
        LD      A,3CH
LGB3:   LD      (LGT),A
        LD      A,(LGLF)
        AND     C
        JR      Z,LGB3A
        LD      A,03H
LGB3A:  PUSH    HL
        LD      HL,LGT
        OR      (HL)
        POP     HL
        JR      Z,LGB5
LGB4:   PUSH    HL              ; a shadow's dots
        LD      HL,LGAS
        OR      (HL)
        POP     HL
LGB5:   LD      (HL),A
        INC     HL
        DEC     B
        JR      NZ,LGB
        POP     DE
        POP     BC
        CALL    pmd_tick
        INC     D
        INC     C
        LD      A,C
        CP      6
        JR      NZ,LGL
        LD      A,(LGM)
        ADD     A,A
        LD      (LGM),A
        CP      40H             ; (rows 0-4, then the shadow's)
        JR      NZ,LGR
        RET
LGCOL:  DB      M_FULL,M_HALF   ; mono
        DB      C_YEL,C_RED     ; ColorACE
        DB      C_RED,C_BLU     ; RGBM
; LGAT: A = colour A's attribute for window line D (CPAIR). Clobbers E.
LGAT:   ADD     A,A
        LD      E,A
        LD      A,D
        AND     1
        ADD     A,E
        PUSH    HL
        LD      L,A
        LD      H,0
        PUSH    DE
        LD      DE,CPAIR
        ADD     HL,DE
        POP     DE
        LD      A,(HL)
        POP     HL
        RET

; ---- the name (menus.c name_entry, the keyboard's) --------------------------------
; Letters and digits type it (8 at most), DEL or LEFT rubs out, EOL ends it
; (two letters at least). FL_TYPE meanwhile: M is a letter, not the sound.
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
        LD      HL,SNRUB
        LD      D,128
        LD      B,0
        LD      C,ST_HALF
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
SNRUB:  DB      "DEL OR LEFT RUBS OUT",0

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
        LD      A,(CMODE)       ; the title in the mode's (PKST)
        LD      E,A
        LD      D,0
        LD      HL,PKST
        ADD     HL,DE
        LD      C,(HL)
        LD      HL,SPICK
        LD      D,8
        LD      B,1
        CALL    CENTRE
        LD      HL,SCHOOSE      ; the help half bright (ColorACE yellow,
        LD      D,176           ;  RGBM magenta)
        LD      B,0
        LD      C,ST_HALF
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
; PKST: the room list's title, by CMODE: mono full bright, ColorACE
; yellow, RGBM red (the rooms full: white, green)
PKST:   DB      ST_FULL,STC_YEL,STC_RED
SPICK:  DB      "PICK A ROOM",0
SCHOOSE: DB     "UP/DOWN: CHOOSE  FIRE: JOIN  K0: BACK",0
SWAITG: DB      "WAITING"
SPLAYG: DB      "PLAYING"
