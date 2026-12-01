; colour.inc -- the colour modes (CMODE): 1 ColorACE, 2 RGBM; 0 is
; mono, as it always was (on a mono PMD 85 attribute bit 7 blinks, so the
; colours are a choice, C on the title, not the default).
;
; ColorACE colours a byte column of two lines (2k, 2k+1) together, from the
; two lines' attributes d and e: d|e | (d&e ? 0 : 4) over black red blue
; magenta green yellow cyan white. So 00+00 green, 01+01 red, 10+10 blue,
; 11+11 magenta, 00+01 yellow, 00+10 cyan, 00+11 white. A colour here
; (C_*) is such a pair: CPAIR's attribute for the even line, the odd line.
; Whatever is drawn is given its colour on every byte of its box, dots or
; not, so a pair is never half one thing's: in the same go as its dots
; where it can change while shown (tiles: CBL, text: GLY1/GLY2), else after
; (COLBOX: the walls, the trophies).
;
; The look (agreed 2026-11-25): the art in TILEART (tools/pmd85/mkcolart.py),
; the colours in TCOL (tiles), SEATC (bombers), SEATSTC and HUDSTC (the
; names), styles STC_* for text (otherwise full is white, half yellow); RGBM
; (agreed 2026-11-27) the same with four colours (CRGBM).

C_GRN   EQU     0
C_RED   EQU     1
C_BLU   EQU     2
C_MAG   EQU     3
C_YEL   EQU     4
C_CYN   EQU     5
C_WHT   EQU     6

; The tables (ram.inc: CPAIR, TCOL, SEATC, SEATSTC, HUDSTC), CSET's copy
; of CACE or CRGBM.
; CPAIR: a colour's attributes, the even line's, the odd line's
; TCOL: a tile's colour, its top 4 lines' (a bomb's fuse), the rest's
; SEATC: the seats' colours (bombers); SEATSTC: their names' styles (the
; rooms); HUDSTC: the HUD's columns' styles (the seats', the clock)
CACE:   DB      000H,000H       ; green
        DB      040H,040H       ; red
        DB      080H,080H       ; blue
        DB      0C0H,0C0H       ; magenta
        DB      000H,040H       ; yellow
        DB      000H,080H       ; cyan
        DB      000H,0C0H       ; white
        DB      C_GRN,C_GRN     ; floor
        DB      C_WHT,C_WHT     ; pillar
        DB      C_RED,C_RED     ; bricks
        DB      C_RED,C_RED     ; burning
        DB      C_YEL,C_BLU     ; bomb: the fuse, the body
        DB      C_MAG,C_MAG     ; dud
        DB      C_YEL,C_YEL     ; the blast, all yellow
        DB      C_YEL,C_YEL
        DB      C_YEL,C_YEL
        DB      C_YEL,C_YEL
        DB      C_YEL,C_YEL
        DB      C_YEL,C_YEL
        DB      C_YEL,C_YEL
        DB      C_RED,C_RED     ; fire
        DB      C_GRN,C_GRN     ; bomb up
        DB      C_MAG,C_MAG     ; speed
        DB      C_CYN,C_CYN     ; kick
        DB      C_YEL,C_YEL     ; glove
        DB      C_YEL,C_YEL     ; trophy
        DB      C_WHT,C_RED,C_CYN,C_YEL ; as the other ports' seats
        DB      STC_WHT,STC_RED,STC_CYN,STC_YEL
        DB      STC_WHT,STC_WHT,STC_WHT,STC_WHT
        DB      STC_RED,STC_RED,STC_RED,STC_RED
        DB      STC_WHT,STC_WHT,STC_WHT,STC_WHT ; (the clock)
        DB      STC_CYN,STC_CYN,STC_CYN,STC_CYN
        DB      STC_YEL,STC_YEL,STC_YEL,STC_YEL

; RGBM: a byte's attribute is its colour (green red blue magenta), line by
; line, so ColorACE's mixed pairs (yellow, cyan, white) would be stripes:
; they are magenta, green, green here (the text: full green, half
; magenta), and the things that had them are given one of the four.
CRGBM:  DB      000H,000H       ; green
        DB      040H,040H       ; red
        DB      080H,080H       ; blue
        DB      0C0H,0C0H       ; magenta
        DB      0C0H,0C0H       ; (yellow: magenta)
        DB      000H,000H       ; (cyan: green)
        DB      000H,000H       ; (white: green)
        DB      C_GRN,C_GRN     ; floor
        DB      C_GRN,C_GRN     ; pillar
        DB      C_RED,C_RED     ; bricks
        DB      C_RED,C_RED     ; burning
        DB      C_RED,C_BLU     ; bomb: the fuse, the body
        DB      C_MAG,C_MAG     ; dud
        DB      C_GRN,C_GRN     ; the blast, all green
        DB      C_GRN,C_GRN
        DB      C_GRN,C_GRN
        DB      C_GRN,C_GRN
        DB      C_GRN,C_GRN
        DB      C_GRN,C_GRN
        DB      C_GRN,C_GRN
        DB      C_RED,C_RED     ; fire
        DB      C_GRN,C_GRN     ; bomb up
        DB      C_MAG,C_MAG     ; speed
        DB      C_BLU,C_BLU     ; kick
        DB      C_MAG,C_MAG     ; glove
        DB      C_GRN,C_GRN     ; trophy
        DB      C_GRN,C_RED,C_BLU,C_MAG
        DB      STC_GRN,STC_RED,STC_BLU,STC_MAG
        DB      STC_GRN,STC_GRN,STC_GRN,STC_GRN
        DB      STC_RED,STC_RED,STC_RED,STC_RED
        DB      STC_GRN,STC_GRN,STC_GRN,STC_GRN ; (the clock)
        DB      STC_BLU,STC_BLU,STC_BLU,STC_BLU
        DB      STC_MAG,STC_MAG,STC_MAG,STC_MAG
CREND:

; mono: the tiles full or half bright (CPAIR, TCOL only: mono's bombers and
; text have their own ways)
M_FULL  EQU     C_GRN
M_HALF  EQU     C_RED
CMONO:  DB      000H,000H       ; full
        DB      040H,040H       ; half
        DB      0,0,0,0,0,0,0,0,0,0
        DB      M_FULL,M_FULL   ; floor
        DB      M_FULL,M_FULL   ; pillar
        DB      M_HALF,M_HALF   ; bricks
        DB      M_HALF,M_HALF   ; burning
        DB      M_FULL,M_FULL   ; bomb
        DB      M_FULL,M_FULL   ; dud
        DB      M_FULL,M_FULL   ; the blast
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL   ; the powers
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL
        DB      M_FULL,M_FULL   ; trophy
CMEND:

CM_ACE  EQU     1               ; CMODE
CM_RGBM EQU     2

; CSET: the tables for CMODE. Clobbers A, BC, DE, HL.
CSET:   LD      HL,CMONO
        LD      B,CMEND-CMONO
        LD      A,(CMODE)
        OR      A
        JR      Z,CS1
        LD      B,CLEN
        LD      HL,CACE
        CP      CM_RGBM
        JR      NZ,CS1
        LD      HL,CRGBM
CS1:    LD      DE,CPAIR
CS2:    LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DJNZ    CS2
        RET

; a text style in a colour (bits 1-3: the colour + 1; mono ignores them)
STC_WHT EQU     (C_WHT+1)*2
STC_YEL EQU     (C_YEL+1)*2
STC_CYN EQU     (C_CYN+1)*2
STC_MAG EQU     (C_MAG+1)*2
STC_GRN EQU     (C_GRN+1)*2
STC_RED EQU     (C_RED+1)*2
STC_BLU EQU     (C_BLU+1)*2

; COLBOX: colour A on B lines of C bytes from video RAM HL: every byte's
; attribute (bits 6-7) the colour's for its line. Clobbers A, BC, DE, HL.
COLBOX: PUSH    HL
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,CPAIR
        ADD     HL,DE
        LD      D,(HL)          ; D: this line's attribute, E: the next's
        INC     HL
        LD      E,(HL)
        POP     HL
        LD      A,L             ; (an odd line first: the other way round)
        AND     40H
        JR      Z,CB1
        LD      A,D
        LD      D,E
        LD      E,A
CB1:    PUSH    BC
        PUSH    HL
CB2:    LD      A,(HL)
        AND     3FH
        OR      D
        LD      (HL),A
        INC     HL
        DEC     C
        JR      NZ,CB2
        POP     HL
        LD      A,L
        ADD     A,64
        LD      L,A
        JR      NC,CB3
        INC     H
CB3:    POP     BC
        LD      A,D
        LD      D,E
        LD      E,A
        DEC     B
        JR      NZ,CB1
        JP      pmd_tick

; CATSET: CBE, CBO = colour A's attributes for the line of video RAM HL
; and the next. Preserves BC, HL.
CATSET: PUSH    HL
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,CPAIR
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        POP     HL
        LD      A,L
        AND     40H
        JR      Z,CA1
        LD      A,E
        LD      E,D
        LD      D,A
CA1:    LD      A,E
        LD      (CBE),A
        LD      A,D
        LD      (CBO),A
        RET

; CBL: B lines of 2 bytes from g_src to video RAM HL, each byte given its
; line's attribute (CBE, CBO, taken in turn): the art and its colour in one
; go, so the beam never catches it uncoloured. g_src moves on, HL is the
; line after. Clobbers A, BC, DE.
CBL:    PUSH    HL
        LD      HL,(_g_src)
        EX      DE,HL
        POP     HL
CBL1:   LD      A,(CBE)         ; this line's attribute; the next line's next
        LD      C,A
        LD      A,(CBO)
        LD      (CBE),A
        LD      A,C
        LD      (CBO),A
        LD      A,(DE)
        OR      C
        LD      (HL),A
        INC     DE
        INC     HL
        LD      A,(DE)
        OR      C
        LD      (HL),A
        INC     DE
        PUSH    DE
        LD      DE,63
        ADD     HL,DE
        POP     DE
        DEC     B
        JR      NZ,CBL1
        EX      DE,HL
        LD      (_g_src),HL
        EX      DE,HL
        RET

; GLY1, GLY2: gfxa.asm's g_glyph, g_glyph2 (g_src, g_dst, g_inv: a
; character, normal or BIG), in a colour mode with TXC's attributes line by
; line, drawn in one go; then the clock ticked, as gfxa.asm's do. Clobber
; everything.
GLY1:   LD      A,(CMODE)
        OR      A
        JP      Z,_g_glyph
        CALL    GLYAT
        LD      HL,(_g_src)
        EX      DE,HL
        LD      A,(_g_inv)
        LD      B,A
        LD      HL,(_g_dst)
        LD      A,8
GY1:    PUSH    AF
        CALL    GLYNX           ; C: this line's attribute
        LD      A,(DE)
        XOR     B
        OR      C
        LD      (HL),A
        INC     DE
        PUSH    DE
        LD      DE,64
        ADD     HL,DE
        POP     DE
        POP     AF
        DEC     A
        JR      NZ,GY1
        JP      pmd_tick        ; (a page of text is many wraps)
GLY2:   LD      A,(CMODE)
        OR      A
        JP      Z,_g_glyph2
        CALL    GLYAT
        LD      A,8
        LD      (GLYN),A
GY2:    LD      HL,(_g_src)
        LD      A,(HL)
        INC     HL
        LD      (_g_src),HL
        LD      C,A             ; the glyph's line
        AND     7
        LD      E,A
        LD      D,0
        LD      HL,DBL3
        ADD     HL,DE
        LD      B,(HL)          ; its left 3 dots, doubled
        LD      A,C
        RRCA
        RRCA
        RRCA
        AND     7
        LD      E,A
        LD      HL,DBL3
        ADD     HL,DE
        LD      E,(HL)          ; its right 3
        CALL    GLYNX
        LD      A,(_g_inv)
        LD      D,A
        LD      HL,(_g_dst)
        LD      A,B
        XOR     D
        OR      C
        LD      (HL),A
        INC     HL
        LD      A,E
        XOR     D
        OR      C
        LD      (HL),A
        LD      DE,63
        ADD     HL,DE
        LD      (_g_dst),HL
        LD      HL,GLYN
        DEC     (HL)
        JR      NZ,GY2
        JP      pmd_tick
GLYAT:  LD      HL,(_g_dst)     ; the first line's attributes
        LD      A,(TXC)
        JP      CATSET
GLYNX:  LD      A,(CBE)         ; C: this line's attribute, the next's next
        LD      C,A
        LD      A,(CBO)
        LD      (CBE),A
        LD      A,C
        LD      (CBO),A
        RET
DBL3:   DB      00H,03H,0CH,0FH,30H,33H,3CH,3FH

; TROCOL: in a colour mode, the trophy just drawn at window line D, byte E
; given its colour. Preserves BC, DE.
TROCOL: LD      A,(CMODE)
        OR      A
        RET     Z
        PUSH    BC
        PUSH    DE
        CALL    LINEAT
        LD      BC,16*256+2
        LD      A,(TCOL+37)     ; (the trophy's tile's colour)
        CALL    COLBOX
        POP     DE
        POP     BC
        RET
