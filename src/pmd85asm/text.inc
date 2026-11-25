; text.inc -- text on the PMD 85's window: the 6x8 font (gen/pmd85's
; font_gfx, 64 glyphs from space), a byte a character, or BIG (each dot
; doubled: 2 bytes); a style each (ST_*: full or half bright, inverse).
; gfxa.asm draws them (g_glyph, g_glyph2).

; STYLE: g_attr and g_inv for style C; in a colour mode no attribute (the
; character drawn in its colour: TXC, GLY1/GLY2 in colour.inc), the
; colour bits' (STC_*) or full white, half yellow. Clobbers A.
STYLE:  LD      A,C
        AND     1
        JR      Z,STY1
        LD      A,3FH
STY1:   LD      (_g_inv),A
        LD      A,(CMODE)
        OR      A
        JR      NZ,STY2
        LD      A,C
        AND     0C0H
        LD      (_g_attr),A
        RET
STY2:   XOR     A
        LD      (_g_attr),A
        LD      A,C
        AND     0EH
        JR      Z,STY3
        RRCA
        DEC     A
        JR      STY4
STY3:   LD      A,C
        AND     40H
        LD      A,C_WHT
        JR      Z,STY4
        LD      A,C_YEL
STY4:   LD      (TXC),A
        RET

; GLYPH: g_src = character A's glyph (lower case as capitals, controls as
; space). Clobbers A, HL.
GLYPH:  CP      96
        JR      C,GL1
        SUB     32
GL1:    CP      32
        JR      NC,GL2
        LD      A,32
GL2:    SUB     32
        LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        PUSH    DE
        LD      DE,_font_gfx
        ADD     HL,DE
        POP     DE
        LD      (_g_src),HL
        RET

; TXTAT: the string at HL (NUL-ended) at window line D, byte E, style C,
; up to byte 40. Returns E past it. Clobbers A, HL.
TXTAT:  CALL    STYLE
TA1:    LD      A,(HL)
        OR      A
        RET     Z
        LD      A,E
        CP      40
        RET     NC
        LD      A,(HL)
        INC     HL
        PUSH    HL
        PUSH    DE
        PUSH    BC
        CALL    GLYPH
        CALL    LINEAT
        LD      (_g_dst),HL
        CALL    GLY1            ; (they clobber everything)
        POP     BC
        POP     DE
        POP     HL
        INC     E
        JR      TA1

; BIGAT: the same in BIG characters (2 bytes each).
BIGAT:  CALL    STYLE
BA1:    LD      A,(HL)
        OR      A
        RET     Z
        LD      A,E
        CP      39
        RET     NC
        LD      A,(HL)
        INC     HL
        PUSH    HL
        PUSH    DE
        PUSH    BC
        CALL    GLYPH
        CALL    LINEAT
        LD      (_g_dst),HL
        CALL    GLY2
        POP     BC
        POP     DE
        POP     HL
        INC     E
        INC     E
        JR      BA1

; CHARAT: character A at window line D, byte E, style C (BIG if B is
; non-zero). Clobbers A, HL.
CHARAT: PUSH    AF
        CALL    STYLE
        POP     AF
        CALL    GLYPH
        CALL    LINEAT
        LD      (_g_dst),HL
        PUSH    DE
        PUSH    BC
        LD      A,B
        OR      A
        JR      Z,CH1
        CALL    GLY2
        JR      CH2
CH1:    CALL    GLY1
CH2:    POP     BC
        POP     DE
        RET

; NUMAT: A (0-255) in decimal at window line D, byte E, style C (BIG if B
; is non-zero), no leading zeros. Clobbers A, HL.
NUMAT:  PUSH    BC
        LD      HL,NUMB+3
        LD      (HL),0
NU1:    LD      C,0             ; A / 10 by subtraction: C the quotient
NU2:    CP      10
        JR      C,NU3
        SUB     10
        INC     C
        JR      NU2
NU3:    ADD     A,'0'
        DEC     HL
        LD      (HL),A
        LD      A,C
        OR      A
        JR      NZ,NU1
        POP     BC
        LD      A,B
        OR      A
        JP      Z,TXTAT
        JP      BIGAT

; CENTRE: the string at HL centred on window line D (BIG if B is
; non-zero), style C. Clobbers A, DE, HL.
CENTRE: PUSH    HL
        LD      E,0             ; its length
CE1:    LD      A,(HL)
        OR      A
        JR      Z,CE2
        INC     HL
        INC     E
        JR      CE1
CE2:    POP     HL
        LD      A,B
        OR      A
        LD      A,40
        JR      Z,CE3
        LD      A,20            ; (BIG: in 2-byte columns)
CE3:    SUB     E
        JR      NC,CE4
        XOR     A
CE4:    OR      A
        RRA                     ; (the margin, halved)
        LD      E,A
        LD      A,B
        OR      A
        JP      Z,TXTAT
        LD      A,E
        ADD     A,A
        LD      E,A
        JP      BIGAT
