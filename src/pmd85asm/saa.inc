; saa.inc -- the MIF 85: an SAA1099 on the application connector
; (pmd85.borik.net/wiki/MIF_85), the sounds when it is fitted and chosen
; (SDEV, S on the title).
;
; The SAA1099 is written only: OUT 0EFh selects a register, OUT 0EEh writes
; it; it plays on its own. The notes are the Adam's and the MSX's
; (src/tms9918/tunes.h, by tools/pmd85/mksaa.py: saa.inc's SAATAB), and as
; there two voices take them a jiffy at a time: voice 0 the jingles on
; channel 0, voice 1 the effects on channel 1 (its noise from noise
; generator 0). SAATICK steps them by the jiffies gone (FRAMES), so a note
; lasts its time whatever the pass's rate, and nothing waits on a sound.
;
; The MIF 85 can't be read back: MIFDET finds it as its wiki's MifDetect
; does, by its interrupt (the interface's 8253 counter 0 at 50 Hz, enabled
; by bit 0 of port 0ECh, RST 7: 0038H). Only that once: the game runs with
; interrupts off (spr.inc), and the sounds need none.

SAAREG  EQU     0EFH            ; the register to write
SAADAT  EQU     0EEH            ; its value
MIFIE   EQU     0ECH            ; bit 0: the timer's interrupt on
TIM0    EQU     5CH             ; the interface's 8253: counter 0,
TIMCW   EQU     5FH             ;  the control word

; SAAOUT: register A = C. Preserves BC, DE, HL.
SAAOUT: OUT     (SAAREG),A
        LD      A,C
        OUT     (SAADAT),A
        RET

; ---- is it there ----------------------------------------------------------------------
; MIFDET: MIFOK = 1 if a MIF 85 interrupts within 4 frames of its timer set
; going, and then the SAA1099 made quiet (SAAINIT); interrupts off after.
; Clobbers everything.
MIFDET: XOR     A
        LD      (MIFOK),A
        OUT     (MIFIE),A       ; its interrupt off
        LD      A,24H           ; counter 0: mode 2, its MSB only
        OUT     (TIMCW),A
        LD      A,0A0H          ; 2.048 MHz / A000H: 50 Hz
        OUT     (TIM0),A
        LD      A,0C3H          ; JP MIFINT at the RST 7 (over the crt's JP to
        LD      (0038H),A       ;  its im1 handler: no other interrupt is used)
        LD      HL,MIFINT
        LD      (0039H),HL
        LD      A,1
        OUT     (MIFIE),A
        LD      A,(_pmd_frames)
        ADD     A,4
        LD      B,A
        EI
MD1:    CALL    pmd_tick
        LD      A,(MIFOK)
        OR      A
        JR      NZ,MD2
        LD      A,(_pmd_frames)
        CP      B
        JR      NZ,MD1
MD2:    DI
        XOR     A
        OUT     (MIFIE),A
        LD      A,(MIFOK)
        OR      A
        RET     Z
        JP      SAAINIT
MIFINT: PUSH    AF              ; (and interrupts stay off: once is enough)
        LD      A,1
        LD      (MIFOK),A
        POP     AF
        RET

; SAAINIT: the SAA1099 reset, every channel quiet, the sound on; the voices
; idle. Clobbers A, BC, HL.
SAAINIT: LD     HL,SAAI
SI1:    LD      A,(HL)
        CP      0FFH
        JR      Z,SI2
        INC     HL
        LD      C,(HL)
        INC     HL
        CALL    SAAOUT
        JR      SI1
SI2:    XOR     A
        LD      (SAAOCT),A
        LD      (SAAFEN),A
        LD      (SAANEN),A
        LD      HL,SAAV
        LD      B,6
SI3:    LD      (HL),A
        INC     HL
        DEC     B
        JR      NZ,SI3
        LD      A,(FRAMES)
        LD      (SAALF),A
        RET
SAAI:   DB      28,2            ; reset (sync), sound off
        DB      0,0,1,0,2,0,3,0,4,0,5,0 ; amplitudes 0
        DB      16,0,17,0,18,0  ; octaves
        DB      20,0,21,0,22,0  ; tones and noise off, the noise rates
        DB      24,0,25,0       ; envelopes off
        DB      28,1            ; the sound on
        DB      0FFH

; ---- the voices -----------------------------------------------------------------------
; SAAV: voice 0, 1: the next note's address (0: idle), the jiffies left of
; this one.

; SAASND: SNDTICK's turn on the MIF 85: the voices stepped, then the queued
; sound started. Clobbers everything.
SAASND: CALL    SAATICK
        LD      A,(SNDQ)
        CP      NONE
        RET     Z
        LD      C,A
        LD      A,NONE
        LD      (SNDQ),A
        LD      A,C
; SAASTART: sound or jingle A started: a jingle (MUS_*) on voice 0, an
; effect on voice 1, whatever that one was playing cut. Clobbers everything.
SAASTART: LD    C,A
        LD      HL,SAAV+3
        LD      B,1
        CP      MUS_TITLE
        JR      C,SAS1
        LD      HL,SAAV
        LD      B,0
SAS1:    PUSH    HL
        LD      L,C
        LD      H,0
        ADD     HL,HL
        LD      DE,SAATAB
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        POP     HL
        JP      SAANX

; SAATICK: both voices on by the jiffies since the last time, the clock
; caught up first (SNDTICK runs before FRAME's own CLOCK, and after a long
; draw FRAMES lags). At most 4 a time: after a stall (a screen drawn, a
; FujiNet call) a note sounds longer rather than the tune running on
; through the notes missed. Clobbers everything.
SAATICK: CALL   CLOCK
        LD      A,(FRAMES)
        LD      HL,SAALF
        LD      C,(HL)
        LD      (HL),A
        SUB     C
        RET     Z
        CP      5
        JR      C,ST0
        LD      A,4
ST0:    LD      C,A
ST1:    PUSH    BC
        LD      HL,SAAV
        LD      B,0
        CALL    SAAVT
        LD      HL,SAAV+3
        LD      B,1
        CALL    SAAVT
        POP     BC
        DEC     C
        JR      NZ,ST1
        RET

; SAAVT: voice HL (on channel B) a jiffy on: its note's last jiffy gone,
; the next. Clobbers A, C, DE, HL.
SAAVT:  LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      A,D
        OR      E
        RET     Z               ; idle
        DEC     (HL)
        RET     NZ              ; its note goes on
        DEC     HL
        DEC     HL
; SAANX: voice HL (channel B) on to the note at DE, or idle at the end.
SAANX:  LD      A,(DE)          ; its jiffies: 0 ends
        OR      A
        JR      Z,SVEND
        PUSH    HL
        INC     HL
        INC     HL
        LD      (HL),A
        INC     DE
        LD      A,(DE)
        LD      (SNOCT),A
        INC     DE
        LD      A,(DE)
        LD      (SNOFS),A
        INC     DE
        LD      A,(DE)
        LD      (SNAMP),A
        INC     DE
        POP     HL
        LD      (HL),E          ; (the next)
        INC     HL
        LD      (HL),D
        LD      A,(SNOCT)
        OR      A
        JP      M,SVNZ
        LD      A,(SNOFS)       ; a tone: its offset first, then its octave
        LD      C,A             ; (the SAA1099 takes them in that order)
        LD      A,8
        ADD     A,B
        CALL    SAAOUT
        LD      A,(SNOCT)
        LD      C,A
        LD      A,B
        OR      A
        LD      A,(SAAOCT)
        JR      NZ,SVO1
        AND     0F0H            ; channel 0: the low nibble
        OR      C
        JR      SVO2
SVO1:   AND     0FH             ; channel 1: the high
        LD      E,A
        LD      A,C
        RLCA
        RLCA
        RLCA
        RLCA
        OR      E
SVO2:   LD      (SAAOCT),A
        LD      C,A
        LD      A,16
        CALL    SAAOUT
        CALL    SAAMSK          ; its tone on, its noise off
        LD      HL,SAAFEN
        OR      (HL)
        LD      (HL),A
        CALL    SAAMSK
        CPL
        LD      HL,SAANEN
        AND     (HL)
        LD      (HL),A
        JR      SVA
SVNZ:    AND     3               ; noise: generator 0's rate
        LD      C,A
        LD      A,22
        CALL    SAAOUT
        CALL    SAAMSK          ; its noise on, its tone off
        LD      HL,SAANEN
        OR      (HL)
        LD      (HL),A
        CALL    SAAMSK
        CPL
        LD      HL,SAAFEN
        AND     (HL)
        LD      (HL),A
SVA:    CALL    SAAEN
        LD      A,(SNAMP)       ; its loudness last
        LD      C,A
        LD      A,B
        JP      SAAOUT
SVEND:  LD      (HL),A          ; idle (A: 0)
        INC     HL
        LD      (HL),A
; SAAQ: channel B quiet. Clobbers A, C, HL.
SAAQ:   LD      C,0
        LD      A,B
        CALL    SAAOUT
        CALL    SAAMSK
        CPL
        LD      C,A
        LD      HL,SAAFEN
        AND     (HL)
        LD      (HL),A
        LD      A,C
        LD      HL,SAANEN
        AND     (HL)
        LD      (HL),A
; SAAEN: the tones' and the noises' enables written. Clobbers A, C.
SAAEN:  LD      A,(SAAFEN)
        LD      C,A
        LD      A,20
        CALL    SAAOUT
        LD      A,(SAANEN)
        LD      C,A
        LD      A,21
        JP      SAAOUT

; SAAMSK: A = channel B's bit (B is 0 or 1).
SAAMSK: LD      A,B
        INC     A
        RET

; SAAFXOFF: the effect playing stopped (SNDOFF). SAASTOP: both voices
; (muted, or the sound changed). Preserve BC, DE, HL.
SAASTOP: PUSH   BC
        PUSH    HL
        LD      HL,SAAV
        LD      B,0
        XOR     A
        CALL    SVEND
        JR      SAX1
SAAFXOFF: PUSH  BC
        PUSH    HL
SAX1:   LD      HL,SAAV+3
        LD      B,1
        XOR     A
        CALL    SVEND
        POP     HL
        POP     BC
        RET

; SAAMUTE: the voices stopped if the sound has just been turned off on the
; MIF 85 (M). Clobbers A.
SAAMUTE: LD     A,(FLAGS)
        AND     FL_MUTE
        RET     Z
        LD      A,(SDEV)
        OR      A
        RET     Z
        JP      SAASTOP
