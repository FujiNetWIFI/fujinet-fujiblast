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
; Bomber n is seat n's: its look (attribute, checkered) is the seat's.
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

; SVN: HL = bomber C's kept bytes (SVB + 48C). Clobbers A, DE.
SVN:    LD      A,C
        ADD     A,A
        ADD     A,C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      L,A
        LD      H,0
        LD      DE,SVB
        ADD     HL,DE
        RET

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
; and none on it (the clear took them). Clobbers A, BC, DE, HL.
GBEGIN: CALL    SPRHALL
        LD      (SST),A
        LD      (SST+8),A
        LD      (SST+16),A
        LD      (SST+24),A
        LD      D,0
        LD      B,200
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
        CALL    SXOR
        POP     DE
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
        ADD     A,16            ;  and its bottom below the top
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

; SPRFLUSH: the bombers that changed, off and on again. Clobbers A, BC,
; DE, HL.
SPRFLUSH:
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
SF3:    CALL    LIFT            ; off, the wants taken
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
        LD      E,3FH           ; the lines' dots: all, or 2 and 3 checkered,
        LD      D,0             ;  flipping every line from the first's parity
        LD      A,C
        AND     2
        JR      Z,SPM1
        LD      D,3FH
        LD      E,15H
        LD      A,(_g_dst)
        AND     40H
        JR      Z,SPM1
        LD      E,2AH
SPM1:   LD      A,E
        LD      (SBM0A+1),A
        LD      (SBM0B+1),A
        LD      (SBM0C+1),A
        XOR     D
        LD      (SBM1A+1),A
        LD      (SBM1B+1),A
        LD      (SBM1C+1),A
        LD      A,C             ; odd ones half bright
        RRCA
        RRCA
        AND     40H
        LD      (SBA0A+1),A
        LD      (SBA0B+1),A
        LD      (SBA0C+1),A
        LD      (SBA1A+1),A
        LD      (SBA1B+1),A
        LD      (SBA1C+1),A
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

; SBLINE: a line of SBUILD (SP at its art: the places of d0, d1; H the low
; bits' table, BC the kept bytes): D0 = lo(d0), D1 = hi(d0) | lo(d1), D2 =
; hi(d1), each masked (mk) and, when not 0, given the attribute (at).
SBLINE  MACRO   mk0,at0,z0,mk1,at1,z1,mk2,at2,z2
        POP     DE
        LD      L,E
        LD      A,(HL)
mk0:    AND     3FH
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
mk1:    AND     3FH
        JP      Z,z1
at1:    OR      0
z1:     LD      (BC),A
        INC     BC
        INC     H
        LD      A,(HL)
        DEC     H
mk2:    AND     3FH
        JP      Z,z2
at2:    OR      0
z2:     LD      (BC),A
        INC     BC
        ENDM

; SBUILD: frame art HL (16 lines of 2 places) shifted through table page A
; into the 48 bytes at DE, the masks and attribute as SPRON patched them.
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
        LD      A,C             ; the end (its low byte)
        ADD     A,48
        LD      (SBEND+1),A
SB1:    SBLINE  SBM0A,SBA0A,SB2,SBM0B,SBA0B,SB3,SBM0C,SBA0C,SB4
        SBLINE  SBM1A,SBA1A,SB5,SBM1B,SBA1B,SB6,SBM1C,SBA1C,SB7
        LD      A,C
SBEND:  CP      0
        JP      NZ,SB1
        LD      HL,(SAVSP)
        LD      SP,HL
        RET

; SXOR: the 48 kept bytes at DE XORed into video RAM at HL (3 a line, 16
; lines): a bomber on, or off again. Clobbers A, BC, DE, HL.
SXOR:   EX      DE,HL
        LD      (SXBUF),HL
        LD      HL,0
        ADD     HL,SP
        LD      (SAVSP),HL
        LD      HL,(SXBUF)
        LD      SP,HL
        EX      DE,HL
        LD      DE,62           ; (a line's third byte to the next's first)
        REPT    8               ; two lines: six bytes, three POPs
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
        ENDR
        LD      HL,(SAVSP)
        LD      SP,HL
        JP      pmd_tick
