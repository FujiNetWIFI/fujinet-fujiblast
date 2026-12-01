; core.inc -- the start, the clock and the frame, input, odds and ends.
; The Astrocade's core.inc without its interrupts, raster and paging: the
; PMD 85 has no interrupt, so the clock is the 8253's counter polled
; (src/pmd85/timer.asm: pmd_tick, within every 32 ms) and FRAME waits by
; polling it.

; ---- the start ----------------------------------------------------------------------
_main:  DI                      ; (spr.inc walks data with SP)
        CALL    _pmd_timer_init
        CALL    GATEOFF
        XOR     A               ; mono (C on the title), the beeper (S)
        LD      (CMODE),A
        LD      (SDEV),A
        CALL    CSET
        CALL    MIFDET          ; (a MIF 85: MIFOK)
        CALL    GFXINIT
        LD      A,K_NONE
        LD      (EVKEY),A
        LD      A,NONE
        LD      (MYSEAT),A
        LD      (SNDQ),A
        CALL    _pmd_kscan              ; (keys held at the start are not presses)
        CALL    CLOCK
        LD      HL,(FRAMES)
        LD      (LASTF),HL
        JP      MAININIT

; ---- the clock --------------------------------------------------------------------
; CLOCK: FRAMES (60 Hz) brought up to the 8253's 50 Hz frames: one each, and
; every fifth one twice. Preserves BC, DE, HL.
CLOCK:  CALL    pmd_tick
        PUSH    HL
CK1:    LD      A,(_pmd_frames)
        LD      HL,SEEN50
        CP      (HL)
        JR      Z,CK9
        INC     (HL)
        LD      HL,(FRAMES)
        INC     HL
        LD      A,(FIFTH)
        INC     A
        CP      5
        JR      NZ,CK2
        XOR     A
        INC     HL
CK2:    LD      (FIFTH),A
        LD      (FRAMES),HL
        JR      CK1
CK9:    POP     HL
        RET

; ---- the frame ----------------------------------------------------------------------
; FRAME: the next jiffy (the clock polled meanwhile), DT (jiffies since the
; loop last came round, 1-8) and our clock, the queued sound played
; (sound.inc), the controls; M turns the sound off and on, on the MIF 85
; the round's music off first (not while a name is typed; back on, a blip).
; The sound comes after DT: a gated one started after a long draw isn't
; stepped by the draw's jiffies (the help's select was 2 ms). Clobbers A,
; BC, DE, HL.
FRAME:  LD      HL,(LASTF)
FR1:    CALL    CLOCK
        LD      DE,(FRAMES)
        LD      A,E
        CP      L
        JR      Z,FR1
        LD      (LASTF),DE
        EX      DE,HL           ; frames since the last
        OR      A
        SBC     HL,DE
        LD      A,H
        OR      A
        JR      NZ,FR3
        LD      A,L
        CP      9
        JR      C,FR4
FR3:    LD      A,8
FR4:    LD      (DT),A
        LD      HL,(FRML)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        LD      (FRML),HL
        CALL    SNDTICK
        LD      A,(INDIR)
        LD      (PRVDIR),A
        CALL    INPOLL
        LD      A,(EVKEY)
        CP      K_MUTE
        RET     NZ
        LD      A,(FLAGS)
        AND     FL_TYPE
        RET     NZ
        LD      A,K_NONE        ; (never the game's)
        LD      (EVKEY),A
        LD      A,(SDEV)        ; the beeper: off and on; the MIF 85: on, the
        OR      A               ;  music off (FL_NOLP), all off, on
        LD      A,(FLAGS)
        JR      Z,MU3
        LD      B,A
        AND     FL_MUTE+FL_NOLP
        LD      A,B
        JR      NZ,MU1
        OR      FL_NOLP         ; on: the music off
        JR      MU4
MU1:    AND     FL_MUTE
        LD      A,B
        JR      NZ,MU2
        XOR     FL_NOLP+FL_MUTE ; the music off: all off
        JR      MU4
MU2:    AND     0FFH-FL_MUTE-FL_NOLP    ; off: on
        JR      MU4
MU3:    XOR     FL_MUTE
MU4:    LD      (FLAGS),A
        LD      A,(SNDLP)       ; (the round's music still asked: SAAMUS
        PUSH    AF              ;  starts it again when it is on)
        CALL    SNDOFF          ; (muted: what was queued not played)
        POP     AF
        LD      (SNDLP),A
        CALL    SAAMUTE         ; (and the MIF 85's voices quiet)
        CALL    SAVEPF          ; (kept)
        LD      A,SND_SELECT    ; (queued only when on)
        JP      SNDQUE

; ---- input --------------------------------------------------------------------------
; INPOLL: this frame's controls (pmdio.asm's pmd_kscan reads all 15
; columns). INDIR: directions held (D_*: the arrows, Q A O P). INBTN: SPACE
; or SHIFT held (SPACE is hard to press on many PMD 85s), EVBTN: one went
; down. EVKEY: a key that went down (KEYS: ASCII
; capitals and digits, K_ENT, K_CLR, K_BACK). Clobbers A, BC, DE, HL.
INPOLL: CALL    _pmd_kscan      ; HL: the key that went down (column * 5 + bit)
        LD      C,K_NONE
        XOR     A
        LD      (EVBTN),A
        LD      A,L
        CP      255
        JR      Z,IP1
        LD      E,A
        LD      D,0
        LD      HL,KEYS
        ADD     HL,DE
        LD      A,(HL)
        OR      A
        JR      Z,IP1
        CP      ' '
        JR      NZ,IP0
        LD      A,1             ; SPACE: the button
        LD      (EVBTN),A
        JR      IP1
IP0:    LD      C,A
IP1:    LD      A,C
        LD      (EVKEY),A
        LD      A,(_pmd_dir)
        LD      (INDIR),A
        LD      A,(_pmd_btn)
        LD      (INBTN),A
        AND     20H             ; SHIFT went down: the button too (it is
        LD      HL,SHPREV       ;  no key of KEYS': pmd_kscan doesn't say)
        LD      B,(HL)
        LD      (HL),A
        RET     Z
        CP      B
        RET     Z
        LD      A,1
        LD      (EVBTN),A
        RET

; pmd_kscan's key numbers (column * 5 + bit) as keys (fujinet-lobby's PMD 85
; table, unshifted, in capitals): 0 the rest. The keys that walk are
; pmdio.asm's (_pmd_dir).
KEYS:   DB      K_CLR,"1QA "
        DB      0,"2WSY"
        DB      0,"3EDX"
        DB      0,"4RFC"
        DB      0,"5TGV"
        DB      0,"6ZHB"
        DB      0,"7UJN"
        DB      0,"8IKM"
        DB      0,"9OL,"
        DB      0,"0P;."
        DB      0,"_@:/"
        DB      0,0,0,0,0               ; 11: K11 ...
        DB      0,0,K_BACK,0,0          ; 12: WRK INS LEFT (rubs out too) |<-
        DB      0,K_BACK,0,0,K_ENT      ; 13: C-D DEL UP END EOL
        DB      0,0,0,0,K_ENT           ; 14: CLR RCL RIGHT ->| EOL

; ---- the screen -----------------------------------------------------------------------
; GFXINIT: video RAM cleared, all of it, and the bombers' shift tables
; built in its hidden columns (spr.inc's SBUILD): for shift s, value v's
; place in pages TBLPG + 2s, ((v & 30H) << 2) | 30H | (v & 15), holds the
; low 6 bits of v << s, the next page the rest.
TBLPG   EQU     0C0H
GFXINIT:
        LD      HL,VRAM
        LD      BC,4000H
GI1:    LD      (HL),0
        INC     HL
        DEC     BC
        LD      A,B
        OR      C
        JR      NZ,GI1
        LD      B,0             ; b = s
GI2:    LD      C,0             ; c = v
GI3:    LD      A,C             ; the place
        AND     30H
        ADD     A,A
        ADD     A,A
        OR      30H
        LD      E,A
        LD      A,C
        AND     15
        OR      E
        LD      L,A
        LD      A,B
        ADD     A,A
        ADD     A,TBLPG
        LD      H,A
        PUSH    HL
        LD      L,C             ; de = v << s
        LD      H,0
        LD      A,B
        OR      A
        JR      Z,GI5
GI4:    ADD     HL,HL
        DEC     A
        JR      NZ,GI4
GI5:    LD      A,L
        AND     63
        LD      E,A             ; e = the low 6 bits
        ADD     HL,HL
        ADD     HL,HL
        LD      D,H             ; d = (v << s) >> 6
        POP     HL
        LD      (HL),E
        INC     H
        LD      (HL),D
        INC     C
        LD      A,C
        CP      64
        JR      NZ,GI3
        INC     B
        LD      A,B
        CP      6
        JR      NZ,GI2
        RET

; LINEAT: HL = window line D's byte E. Clobbers A.
LINEAT: LD      L,D
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      A,E
        ADD     A,WLINE0 % 256
        ADD     A,L
        LD      L,A
        LD      A,H
        ADC     A,WLINE0/256
        LD      H,A
        RET

; CLRLN: window lines D.. (B of them) cleared, all 40 bytes: PUSHed, 20
; words a line from its end down (no interrupt: _main's DI). Clobbers A,
; BC, DE, HL.
CLRLN:  LD      E,40
        CALL    LINEAT          ; HL: the line's end
CL1:    EX      DE,HL
        LD      HL,0
        ADD     HL,SP
        LD      (SAVSP),HL
        EX      DE,HL
        LD      SP,HL
        LD      DE,0
        REPT    20
        PUSH    DE
        ENDR
        LD      HL,64+40        ; the next line's end
        ADD     HL,SP
        EX      DE,HL
        LD      HL,(SAVSP)
        LD      SP,HL
        EX      DE,HL
        CALL    pmd_tick
        DEC     B
        JR      NZ,CL1
        RET

; ---- odds and ends --------------------------------------------------------------------
; RAND: A = a random byte: a 16-bit Galois LFSR, seeded from the clock
; (M.U.L.E.'s). Preserves everything else.
RAND:   PUSH    HL
        PUSH    BC
        LD      HL,(RNDS)
        LD      A,H
        OR      L
        JR      NZ,RND1
        LD      HL,(FRAMES)
        LD      A,L
        OR      1
        LD      L,A
RND1:   LD      B,8
RND2:   LD      A,H             ; hl >> 1, the bit out in carry
        OR      A
        RRA
        LD      H,A
        LD      A,L
        RRA
        LD      L,A
        JR      NC,RND3
        LD      A,H
        XOR     0B4H
        LD      H,A
RND3:   DEC     B
        JR      NZ,RND2
        LD      (RNDS),HL
        LD      A,L
        POP     BC
        POP     HL
        RET

; ACTQ: an action to send: B its kind (ACT_*), D E its arguments; the next
; seq (never 0). One waits at a time: a second replaces it. Clobbers A.
ACTQ:   LD      A,B
        LD      (AK),A
        LD      A,D
        LD      (A1),A
        LD      A,E
        LD      (A2),A
        LD      A,(TXF)
        OR      TX_ACT
        LD      (TXF),A
        LD      A,(ASEQ)
        INC     A
        JR      NZ,ACQ1
        INC     A
ACQ1:   LD      (ASEQ),A
        RET

; MARKT: tile A (0-142) to be redrawn: its bit in MAPD. Preserves BC, DE.
MARKT:  PUSH    BC
        PUSH    HL
        LD      C,A
        RRCA
        RRCA
        RRCA
        AND     1FH
        LD      L,A
        LD      H,0
        LD      A,C
        LD      BC,MAPD
        ADD     HL,BC
        AND     7
        LD      B,A
        INC     B
        LD      A,80H
MK1:    RLCA
        DJNZ    MK1
        OR      (HL)
        LD      (HL),A
        POP     HL
        POP     BC
        RET

; SNDOFF: nothing queued, the free tones and the round's music off (a
; beeper sound plays through, so there is nothing else to stop); on the
; MIF 85 the effect playing stopped (a jingle plays out). Clobbers A.
SNDOFF: LD      A,NONE
        LD      (SNDQ),A
        XOR     A
        LD      (SNDLP),A
        LD      A,(SDEV)
        OR      A
        JP      Z,GATEOFF
        JP      SAAFXOFF

; SNDQUE: sound or jingle A (none while muted): played at the next SNDTICK.
; Clobbers A.
SNDQUE: PUSH    BC
        LD      C,A
        LD      A,(FLAGS)
        AND     FL_MUTE
        JR      NZ,SQ9
        LD      A,C
        LD      (SNDQ),A
SQ9:    POP     BC
        RET
