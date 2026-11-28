; spr.inc -- the bombers (src/pmd85/gfx.c's sprites, in asm of our own).
;
; A bomber is XORed on and the bytes it XORed are kept (SVB, 48 a bomber:
; 16 lines of 3) to XOR it off again: on the dark floor it is itself, over
; something lit it shows through inverted, and each one comes off and goes
; on by itself, in any order. What the game wants is WST (SPRAT, SPRHIDE),
; what is on the screen SST; SPRFLUSH brings the screen to the wants.
; Anything drawn under a bomber first lifts it (LIFTIF; SPRFLUSH puts it
; back).
;
;   WST     4 bytes a bomber: on, x (a dot of the window), y (a line), frame
;   SST     8 bytes a bomber: the same, then its first byte of the window,
;           where it is in video RAM (2), a spare
;
; Bomber n is seat n's: its look is the seat's. In mono 0 is full bright,
; 1 half, 2 full with a half-bright shirt (lines 8-11), 3 half with a full
; one.
;
; The drawing is gfxa.asm's g_sdraw/g_sxor (the C client's, which stay as
; they were) made faster: a bomber is shifted into its kept bytes first
; (SBUILD), then those are XORed in (SXOR), which is also what takes it off.
; Both walk their data with the stack pointer (POP: two bytes in 10
; cycles): the PMD 85 has no interrupt to land on it (_main does DI). The
; shift is gfxa.asm's: tables in video RAM's hidden columns (GFXINIT), the
; art stored as places in them.

; WSTN: HL = WST + 4C. SSTN: HL = SST + 8C. Clobber A.
WSTN:   LD      HL,WST
        LD      A,C
        ADD     A,A
        ADD     A,A
SN1:    ADD     A,L
        LD      L,A
        RET     NC
        INC     H
        RET
SSTN:   LD      HL,SST
        LD      A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        JR      SN1

; SVN: HL = bomber C's kept bytes (SVB + 54C: 16 lines of 3, and in a
; colour mode a line above and below them). Clobbers A, DE.
SVN:    LD      A,C
        ADD     A,A
        LD      L,A
        LD      H,0
        LD      DE,SVNT
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        EX      DE,HL
        RET
SVNT:   DW      SVB,SVB+54,SVB+108,SVB+162

; SPRAT: bomber C wanted at window dot E, line D, frame B. Clobbers A, HL.
SPRAT:  CALL    WSTN
        LD      (HL),1
        INC     HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        LD      (HL),B
        RET

; SPRHIDE: bomber C not wanted. SPRHALL: none. Clobber A, HL.
SPRHIDE: CALL   WSTN
        LD      (HL),0
        RET
SPRHALL: LD     HL,WST
        XOR     A
        LD      (WST),A
        LD      (WST+4),A
        LD      (WST+8),A
        LD      (WST+12),A
        RET

; GBEGIN: a fresh screen (gfx_begin): the window cleared, no bombers wanted
; and none on it (the clear took them). GBAND: the same, but only lines
; D.. (B of them) cleared: the bombers' (the rest is drawn over). Clobbers
; A, BC, DE, HL.
GBEGIN: LD      D,0
        LD      B,200
GBAND:  CALL    SPRHALL
        LD      (SST),A
        LD      (SST+8),A
        LD      (SST+16),A
        LD      (SST+24),A
        JP      CLRLN

; LIFT: bomber C off the screen, if it is on. Preserves BC, DE.
LIFT:   CALL    SSTN
        LD      A,(HL)
        OR      A
        RET     Z
        LD      (HL),0
        PUSH    BC
        PUSH    DE
        LD      DE,5            ; where it is
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        PUSH    DE
        CALL    SVN
        EX      DE,HL
        POP     HL
        LD      A,(CMODE)       ; a colour mode: its box, a line more each way
        OR      A
        JR      Z,LF1
        LD      BC,-64
        ADD     HL,BC
        CALL    SXOR18
        JR      LF2
LF1:    CALL    SXOR
LF2:    POP     DE
        POP     BC
        RET

; LIFTIF: the bombers on the screen over window bytes B..B+C-1, lines
; D..D+E-1 lifted (before something is drawn there). Preserves BC, DE.
LIFTIF: PUSH    BC
        PUSH    DE
        LD      A,B
        LD      (LFX),A
        ADD     A,C
        LD      (LFR),A         ; past its right
        LD      A,D
        LD      (LFY),A
        ADD     A,E
        INC     A               ; (a colour mode's box: a line more each way)
        LD      (LFB),A         ; and its bottom
        LD      C,0
LI1:    CALL    SSTN
        LD      A,(HL)
        OR      A
        JR      Z,LI9
        INC     HL              ; its line: above the bottom,
        INC     HL
        LD      A,(LFB)
        LD      B,A
        LD      A,(HL)
        CP      B
        JR      NC,LI9
        ADD     A,17            ;  and its bottom below the top
        LD      B,A
        LD      A,(LFY)
        CP      B
        JR      NC,LI9
        INC     HL              ; its byte: left of the right,
        INC     HL
        LD      A,(LFR)
        LD      B,A
        LD      A,(HL)
        CP      B
        JR      NC,LI9
        ADD     A,3             ;  and its right of the left
        LD      B,A
        LD      A,(LFX)
        CP      B
        CALL    C,LIFT
LI9:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,LI1
        POP     DE
        POP     BC
        RET

; CLRL: window lines D.. (B of them) cleared, the bombers there lifted
; first (gfx_clear_row). Clobbers A, BC, DE, HL.
CLRL:   PUSH    BC
        LD      E,B
        LD      BC,0*256+40
        CALL    LIFTIF
        POP     BC
        JP      CLRLN

; SPRFLUSH: the bombers that changed, off and on again; a pass that
; moved any counts in NDRAWS (tools/pmd85/arena.py). Clobbers A, BC, DE, HL.
SPRFLUSH:
        XOR     A
        LD      (SFDREW),A
        LD      C,0
SF1:    CALL    pmd_tick
        CALL    WSTN            ; the same on, x, y, frame: nothing to do
        EX      DE,HL
        CALL    SSTN
        LD      B,4
SF2:    LD      A,(DE)
        CP      (HL)
        JR      NZ,SF3
        INC     DE
        INC     HL
        DEC     B
        JR      NZ,SF2
        JR      SF9
SF3:    LD      A,1
        LD      (SFDREW),A
        CALL    LIFT            ; off, the wants taken
        CALL    WSTN
        EX      DE,HL
        CALL    SSTN
        PUSH    HL
        LD      B,4
SF4:    LD      A,(DE)
        LD      (HL),A
        INC     DE
        INC     HL
        DEC     B
        JR      NZ,SF4
        POP     HL
        LD      A,(HL)
        OR      A
        CALL    NZ,SPRON        ; on
SF9:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,SF1
        LD      A,(SFDREW)
        OR      A
        RET     Z
        LD      HL,(NDRAWS)
        INC     HL
        LD      (NDRAWS),HL
        RET

; SPRON: bomber C on as its record HL says (x, y, frame), the record's
; byte and place filled in. Preserves C.
SPRON:  INC     HL
        LD      A,(HL)
        LD      (_g_x),A
        INC     HL
        LD      A,(HL)
        LD      (_g_y),A
        INC     HL
        LD      A,(HL)          ; the frame's art: _spr_gfx + 32 frame
        LD      (SDFRM),A
        PUSH    HL
        PUSH    BC
        LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      DE,_spr_gfx
        ADD     HL,DE
        LD      (SDART),HL
        CALL    _g_at           ; g_dst, g_shift (clobbers everything)
        POP     BC
        POP     HL
        INC     HL              ; its byte, for LIFTIF
        LD      A,(_g_dst)
        AND     63
        SUB     WXB
        LD      (HL),A
        INC     HL              ; where it is, for LIFT
        LD      A,(_g_dst)
        LD      (HL),A
        INC     HL
        LD      A,(_g_dst+1)
        LD      (HL),A
        LD      A,(CMODE)
        OR      A
        JP      NZ,SPRONC
        LD      A,C             ; the helmet: odd ones half bright
        RRCA
        RRCA
        AND     40H
        LD      (SBA0A+1),A
        LD      (SBA0B+1),A
        LD      (SBA0C+1),A
        LD      (SBA1A+1),A
        LD      (SBA1B+1),A
        LD      (SBA1C+1),A
        LD      A,C             ; the shirt: 2 and 3 the other brightness
        AND     2
        RRCA
        RRCA
        RRCA
        LD      (SBTWO+1),A
        PUSH    BC
        CALL    SVN
        EX      DE,HL           ; DE: its kept bytes
        LD      A,(_g_shift)    ; the shift's table
        ADD     A,A
        ADD     A,TBLPG
        LD      HL,(SDART)
        PUSH    DE
        CALL    SBUILD
        POP     DE
        LD      HL,(_g_dst)
        CALL    SXOR
        POP     BC
        RET

; SPRONC: SPRON's colour-mode half: solid, in the seat's colour (SEATC) on
; every byte of its box, which is a line more each way (the line above and
; below: the attribute alone, so a line pair is never half its own). The
; box's line above is 0 unless the bomber's first line is odd (the pair's
; second), the line below likewise. Only the byte columns the frame's dots
; reach at its shift (SPREXT) are given it: up or down a tile column a
; bomber is 2 bytes, and its box's third is the next tile's. Preserves C.
SPRONC: PUSH    BC              ; SCMSK: the columns (bits 0-2) it reaches
        LD      A,(SDFRM)
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,SPREXT
        ADD     HL,DE
        LD      A,(_g_shift)
        LD      B,A
        LD      A,(HL)
        ADD     A,B
        LD      C,A             ; C: its first dot in the box
        INC     HL
        LD      A,(HL)
        ADD     A,B
        LD      B,A             ; B: its last
        LD      E,0
        LD      A,C
        CP      6
        JR      NC,SPM2
        LD      E,1
SPM2:   LD      A,C
        CP      12
        JR      NC,SPM3
        LD      A,B
        CP      6
        JR      C,SPM3
        LD      A,E
        OR      2
        LD      E,A
SPM3:   LD      A,B
        CP      12
        JR      C,SPM4
        LD      A,E
        OR      4
        LD      E,A
SPM4:   LD      A,E
        LD      (SCMSK),A
        POP     BC
        PUSH    BC
        LD      B,0
        LD      HL,SEATC
        ADD     HL,BC
        LD      A,(HL)
        ADD     A,A
        LD      C,A
        LD      HL,CPAIR
        ADD     HL,BC
        LD      E,(HL)          ; E: the even lines' attribute
        INC     HL
        LD      D,(HL)          ; D: the odd lines'
        LD      A,(_g_dst)
        AND     40H
        JR      NZ,SPO1
        LD      A,E             ; its first line even: the lines past it 0
        LD      B,D
        LD      DE,0
        JR      SPO2
SPO1:   LD      A,D             ; odd: the one above even (E), below odd (D)
        LD      B,E
SPO2:   LD      C,A             ; C, B: the first line's, the second's
        LD      A,(SCMSK)       ; a column it doesn't reach: 0
        AND     1
        JR      NZ,SPO3
        LD      (SCA0A+1),A
        LD      (SCA1A+1),A
        JR      SPO4
SPO3:   LD      A,C
        LD      (SCA0A+1),A
        LD      A,B
        LD      (SCA1A+1),A
SPO4:   LD      A,(SCMSK)
        AND     2
        JR      NZ,SPO5
        LD      (SCA0B+1),A
        LD      (SCA1B+1),A
        JR      SPO6
SPO5:   LD      A,C
        LD      (SCA0B+1),A
        LD      A,B
        LD      (SCA1B+1),A
SPO6:   LD      A,(SCMSK)
        AND     4
        JR      NZ,SPO7
        LD      (SCA0C+1),A
        LD      (SCA1C+1),A
        JR      SPO8
SPO7:   LD      A,C
        LD      (SCA0C+1),A
        LD      A,B
        LD      (SCA1C+1),A
SPO8:   POP     BC
        PUSH    BC
        PUSH    DE
        CALL    SVN             ; HL: its kept bytes
        POP     DE
        LD      C,E             ; the line above
        CALL    SPXL
        PUSH    HL
        LD      BC,48
        ADD     HL,BC
        LD      C,D             ; the line below
        CALL    SPXL
        POP     DE              ; DE: the 16 lines'
        LD      A,(_g_shift)
        ADD     A,A
        ADD     A,TBLPG
        LD      HL,(SDART)
        CALL    SBUILDC
        POP     BC
        PUSH    BC
        CALL    SVN
        EX      DE,HL
        LD      HL,(_g_dst)
        LD      BC,-64
        ADD     HL,BC
        CALL    SXOR18
        POP     BC
        RET

; SPXL: a box's extra line at HL: attribute C on the columns SCMSK has, 0
; elsewhere; HL past it. Clobbers A, B.
SPXL:   LD      A,(SCMSK)
        LD      B,A
        CALL    SPXB
        CALL    SPXB
SPXB:   LD      A,B
        RRCA
        LD      B,A
        LD      A,C
        JR      C,SPXB1
        XOR     A
SPXB1:  LD      (HL),A
        INC     HL
        RET

; SBLINE: a line of SBUILD (SP at its art: the places of d0, d1; H the low
; bits' table, BC the kept bytes): D0 = lo(d0), D1 = hi(d0) | lo(d1), D2 =
; hi(d1), each, when not 0, given the attribute (at). (The tables hold 6
; dots at most: no mask.)
SBLINE  MACRO   at0,z0,at1,z1,at2,z2
        POP     DE
        LD      L,E
        LD      A,(HL)
        OR      A
        JP      Z,z0
at0:    OR      0
z0:     LD      (BC),A
        INC     BC
        INC     H
        LD      E,(HL)
        DEC     H
        LD      L,D
        LD      A,(HL)
        OR      E
        JP      Z,z1
at1:    OR      0
z1:     LD      (BC),A
        INC     BC
        INC     H
        LD      A,(HL)
        DEC     H
        OR      A
        JP      Z,z2
at2:    OR      0
z2:     LD      (BC),A
        INC     BC
        ENDM

; SBUILD: frame art HL (16 lines of 2 places) shifted through table page A
; into the 48 bytes at DE, the attributes as SPRON patched them: the
; helmet's (SBA*) for lines 0-7, the shirt's (that ^ SBTWO) for 8-11, the
; helmet's again for the legs, 12-15.
; Clobbers A, BC, DE, HL.
SBUILD: LD      B,D
        LD      C,E
        EX      DE,HL
        LD      HL,0
        ADD     HL,SP
        LD      (SAVSP),HL
        EX      DE,HL
        LD      SP,HL
        LD      H,A
        LD      A,C             ; the helmet's end, the end (low bytes)
        ADD     A,24
        LD      (SBEND+1),A
        ADD     A,24
        LD      (SBEND2+1),A
SB1:    SBLINE  SBA0A,SB2,SBA0B,SB3,SBA0C,SB4
        SBLINE  SBA1A,SB5,SBA1B,SB6,SBA1C,SB7
        LD      A,C
SBEND:  CP      0
        JP      NZ,SB1
SBEND2: CP      0
        JP      Z,SBDONE
        ADD     A,12            ; the helmet done, or the shirt: the
        LD      (SBEND+1),A     ;  next 4 lines the other way
        LD      A,(SBA0A+1)
SBTWO:  XOR     0
        LD      (SBA0A+1),A
        LD      (SBA0B+1),A
        LD      (SBA0C+1),A
        LD      (SBA1A+1),A
        LD      (SBA1B+1),A
        LD      (SBA1C+1),A
        JP      SB1
SBDONE: LD      HL,(SAVSP)
        LD      SP,HL
        RET

; SBLINEC: a line of SBUILDC: SBLINE's dots, all of them, every byte
; given the attribute (at).
SBLINEC MACRO   at0,at1,at2
        POP     DE
        LD      L,E
        LD      A,(HL)
at0:    OR      0
        LD      (BC),A
        INC     BC
        INC     H
        LD      E,(HL)
        DEC     H
        LD      L,D
        LD      A,(HL)
        OR      E
at1:    OR      0
        LD      (BC),A
        INC     BC
        INC     H
        LD      A,(HL)
        DEC     H
at2:    OR      0
        LD      (BC),A
        INC     BC
        ENDM

; SBUILDC: SBUILD in a colour mode: the attributes as SPRONC patched them,
; the first line's, the second's. Clobbers A, BC, DE, HL.
SBUILDC: LD     B,D
        LD      C,E
        EX      DE,HL
        LD      HL,0
        ADD     HL,SP
        LD      (SAVSP),HL
        EX      DE,HL
        LD      SP,HL
        LD      H,A
        LD      A,C
        ADD     A,48
        LD      (SCEND+1),A
SBC1:   SBLINEC SCA0A,SCA0B,SCA0C
        SBLINEC SCA1A,SCA1B,SCA1C
        LD      A,C
SCEND:  CP      0
        JP      NZ,SBC1
        LD      HL,(SAVSP)
        LD      SP,HL
        RET

; SXPAIR: two lines of SXOR: six bytes, three POPs.
SXPAIR  MACRO
        POP     BC
        LD      A,C
        XOR     (HL)
        LD      (HL),A
        INC     L
        LD      A,B
        XOR     (HL)
        LD      (HL),A
        INC     L
        POP     BC
        LD      A,C
        XOR     (HL)
        LD      (HL),A
        ADD     HL,DE
        LD      A,B
        XOR     (HL)
        LD      (HL),A
        INC     L
        POP     BC
        LD      A,C
        XOR     (HL)
        LD      (HL),A
        INC     L
        LD      A,B
        XOR     (HL)
        LD      (HL),A
        ADD     HL,DE
        ENDM

; SXOR: the 48 kept bytes at DE XORed into video RAM at HL (3 a line, 16
; lines): a bomber on, or off again. SXOR18: 54 bytes, 18 lines (a colour
; mode's box). Clobbers A, BC, DE, HL.
SXOR18: LD      A,1
        JR      SX0
SXOR:   XOR     A
SX0:    LD      (SXN),A
        EX      DE,HL
        LD      (SXBUF),HL
        LD      HL,0
        ADD     HL,SP
        LD      (SAVSP),HL
        LD      HL,(SXBUF)
        LD      SP,HL
        EX      DE,HL
        LD      DE,62           ; (a line's third byte to the next's first)
        LD      A,(SXN)
        OR      A
        JP      Z,SX1
        SXPAIR
SX1:
        REPT    8
        SXPAIR
        ENDR
        LD      HL,(SAVSP)
        LD      SP,HL
        JP      pmd_tick
