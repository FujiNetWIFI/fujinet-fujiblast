; spr.inc -- the bombers (src/pmd85/gfx.c's sprites, in asm).
;
; A bomber is XORed on (gfxa.asm g_sdraw) and the bytes it XORed are kept in
; video RAM's hidden columns (SV0 + 3n, 64 bytes a line) to XOR it off again
; (g_sxor): on the dark floor it is itself, over something lit it shows
; through inverted, and each one comes off and goes on by itself, in any
; order. What the game wants is WST (SPRAT, SPRHIDE), what is on the screen
; SST; SPRFLUSH brings the screen to the wants. Anything drawn under a
; bomber first lifts it (LIFTIF; SPRFLUSH puts it back).
;
;   WST     on[4], x[4] (a dot of the window), y[4] (a line), frame[4]
;   SST     the same, then byte[4] (its first byte of the window)
;   SDST    where each is in video RAM (2 bytes each)
;
; Bomber n is seat n's: its look (attribute, checkered) is the seat's.

SV0     EQU     VRAM+48*64+48   ; bomber n's XORed bytes at SV0 + 3n

; WSTN, SSTN: HL = WST + C, SST + C. Clobbers A.
WSTN:   LD      HL,WST
SN1:    LD      A,C
        ADD     A,L
        LD      L,A
        RET     NC
        INC     H
        RET
SSTN:   LD      HL,SST
        JR      SN1

; ADD4: HL and DE 4 on. Preserves BC.
ADD4:   PUSH    BC
        LD      BC,4
        ADD     HL,BC
        EX      DE,HL
        ADD     HL,BC
        EX      DE,HL
        POP     BC
        RET

; SPRAT: bomber C wanted at window dot E, line D, frame B. Clobbers A, HL.
SPRAT:  CALL    WSTN
        LD      (HL),1
        INC     HL
        INC     HL
        INC     HL
        INC     HL
        LD      (HL),E
        INC     HL
        INC     HL
        INC     HL
        INC     HL
        LD      (HL),D
        INC     HL
        INC     HL
        INC     HL
        INC     HL
        LD      (HL),B
        RET

; SPRHIDE: bomber C not wanted. SPRHALL: none. Clobber A, HL.
SPRHIDE: CALL   WSTN
        LD      (HL),0
        RET
SPRHALL: LD     HL,WST
        XOR     A
        LD      (HL),A
        INC     HL
        LD      (HL),A
        INC     HL
        LD      (HL),A
        INC     HL
        LD      (HL),A
        RET

; GBEGIN: a fresh screen (gfx_begin): the window cleared, no bombers wanted
; and none on it (the clear took them). Clobbers A, BC, DE, HL.
GBEGIN: CALL    SPRHALL
        LD      HL,SST
        XOR     A
        LD      (HL),A
        INC     HL
        LD      (HL),A
        INC     HL
        LD      (HL),A
        INC     HL
        LD      (HL),A
        LD      D,0
        LD      B,200
        JP      CLRLN

; SVN: HL = bomber C's kept bytes (SV0 + 3C). Clobbers A, DE.
SVN:    LD      A,C
        ADD     A,A
        ADD     A,C
        LD      L,A
        LD      H,0
        LD      DE,SV0
        ADD     HL,DE
        RET

; LIFT: bomber C off the screen, if it is on. Preserves BC, DE.
LIFT:   CALL    SSTN
        LD      A,(HL)
        OR      A
        RET     Z
        LD      (HL),0
        PUSH    BC
        PUSH    DE
        CALL    SVN
        LD      (_g_buf),HL
        LD      L,C
        LD      H,0
        ADD     HL,HL
        LD      DE,SDST
        ADD     HL,DE
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        LD      (_g_dst),HL
        CALL    _g_sxor         ; (clobbers everything)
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
        LD      DE,8            ; its line: above the bottom,
        ADD     HL,DE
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
        ADD     HL,DE           ; its byte: left of the right,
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
        CALL    ADD4
        DEC     B
        JR      NZ,SF2
        JR      SF9
SF3:    CALL    LIFT            ; off, the wants taken
        CALL    WSTN
        EX      DE,HL
        CALL    SSTN
        LD      B,4
SF4:    LD      A,(DE)
        LD      (HL),A
        CALL    ADD4
        DEC     B
        JR      NZ,SF4
        CALL    SSTN
        LD      A,(HL)
        OR      A
        JR      Z,SF9
        LD      DE,4            ; on: g_x, g_y, the frame's art
        ADD     HL,DE
        LD      A,(HL)
        LD      (_g_x),A
        ADD     HL,DE
        LD      A,(HL)
        LD      (_g_y),A
        ADD     HL,DE
        LD      A,(HL)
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
        LD      (_g_src),HL
        CALL    _g_at           ; g_dst, g_shift (clobbers everything)
        POP     BC
        POP     HL
        LD      DE,4            ; its byte, for LIFTIF
        ADD     HL,DE
        LD      A,(_g_dst)
        AND     63
        SUB     WXB
        LD      (HL),A
        LD      L,C             ; where it is, for LIFT
        LD      H,0
        ADD     HL,HL
        LD      DE,SDST
        ADD     HL,DE
        LD      A,(_g_dst)
        LD      (HL),A
        INC     HL
        LD      A,(_g_dst+1)
        LD      (HL),A
        CALL    SVN
        LD      (_g_buf),HL
        LD      A,C             ; the seat's look: odd ones half bright,
        RRCA                    ;  2 and 3 checkered
        RRCA
        AND     40H
        LD      (_g_attr),A
        LD      A,C
        AND     2
        LD      (_g_dith),A
        PUSH    BC
        CALL    _g_sdraw        ; (clobbers everything)
        POP     BC
SF9:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,SF1
        RET
