; saa.inc -- the MIF 85: an SAA1099 on the application connector
; (pmd85.borik.net/wiki/MIF_85), the sounds when it is fitted and chosen
; (SDEV, S on the title).
;
; The SAA1099 is written only: OUT 0EFh selects a register, OUT 0EEh writes
; it; it plays on its own. The notes are the Adam's and the MSX's
; (src/tms9918/tunes.h, by tools/pmd85/mksaa.py: saadata.inc's SAATAB), and
; as there voices take them a jiffy at a time: voice 0 the jingles on
; channel 0, voice 1 the effects on channel 1 (its noise from noise
; generator 0); in a round voices 2-4 play its music on channels 2-4
; (music/play.txt, by tools/pmd85/mkmus_pmd85.py: mifmus.inc). SAATICK
; steps them by the jiffies gone (FRAMES), so a note lasts its time whatever
; the pass's rate, and nothing waits on a sound.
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
; idle, each on its channel (VCHAN). Clobbers A, BC, DE, HL.
SAAINIT: LD     HL,SAAI
SI1:    LD      A,(HL)
        CP      0FFH
        JR      Z,SI2
        INC     HL
        LD      C,(HL)
        INC     HL
        CALL    SAAOUT
        JR      SI1
SI2:    LD      HL,SAAOCT       ; the shadows: SAAOCT (3), SAANZ, SAAFEN,
        LD      B,6             ;  SAANEN in a row (ram.inc)
        XOR     A
SI3:    LD      (HL),A
        INC     HL
        DEC     B
        JR      NZ,SI3
        LD      (MUSON),A
        LD      HL,SAAV
        LD      DE,VCHAN
        LD      C,NVOICE
SI4:    LD      B,VSZ-1
SI5:    LD      (HL),A
        INC     HL
        DEC     B
        JR      NZ,SI5
        LD      A,(DE)          ; its channel
        LD      (HL),A
        INC     HL
        INC     DE
        XOR     A
        DEC     C
        JR      NZ,SI4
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
; SAAV: NVOICE records of VSZ: the next record's address (0: idle), the
; jiffies left of this note, where a call returns to, the channel. Voice 0
; the jingles, 1 the effects, 2-4 the round's music (mkmus_pmd85.py: the
; bass and kick, the drums on noise generator 1, the chatter). A stream is
; notes of 4 bytes (jiffies, octave or bit 7 + a noise rate, offset,
; amplitude) and controls (jiffies 0): 0,0 the end, 0,1,lo,hi a call (one
; level), 0,2,0,0 a return, 0,3,lo,hi a jump.
NVOICE  EQU     5
VSZ     EQU     6
VCHAN:  DB      0,1,2,3,4

; SAASND: SNDTICK's turn on the MIF 85: the voices stepped, the round's
; music started or stopped, then the queued sound started. Clobbers
; everything.
SAASND: CALL    SAATICK
        CALL    SAAMUS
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
        LD      HL,SAAV+VSZ
        CP      MUS_TITLE
        JR      C,SAS1
        LD      HL,SAAV
SAS1:   PUSH    HL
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

; SAAMUS: the round's music as asked: on when the round wants it (SNDLP)
; and neither the sound nor the music is off (FL_MUTE, FL_NOLP), from the
; top; else off. Clobbers everything.
SAAMUS: LD      A,(SNDLP)
        OR      A
        JR      Z,SMU0
        LD      A,(FLAGS)
        AND     FL_MUTE+FL_NOLP
        JR      NZ,SMU0
        LD      A,(MUSON)
        OR      A
        RET     NZ              ; going
        INC     A
        LD      (MUSON),A
        LD      HL,SAAV+2*VSZ
        LD      DE,MUSV2
        CALL    SAANX
        LD      HL,SAAV+3*VSZ
        LD      DE,MUSV3
        CALL    SAANX
        LD      HL,SAAV+4*VSZ
        LD      DE,MUSV4
        JP      SAANX
SMU0:   LD      A,(MUSON)
        OR      A
        RET     Z
; SAAMOFF: the music's voices idle and quiet. Clobbers A, BC, HL.
SAAMOFF: XOR    A
        LD      (MUSON),A
        LD      HL,SAAV+2*VSZ
        LD      C,3
SMO1:   PUSH    BC              ; (SVEND takes B and C)
        PUSH    HL
        XOR     A
        CALL    SVEND
        POP     HL
        POP     BC
        LD      A,L
        ADD     A,VSZ
        LD      L,A
        JR      NC,SMO2
        INC     H
SMO2:   DEC     C
        JR      NZ,SMO1
        RET

; SAATICK: every voice on by the jiffies since the last time, the clock
; caught up first (SNDTICK runs before FRAME's own CLOCK, and after a long
; draw FRAMES lags). At most 4 a time: after a stall (a screen drawn, a
; FujiNet call) a note sounds longer rather than the tune running on
; through the notes missed (and the music's voices stay together).
; Clobbers everything.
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
        LD      B,NVOICE
ST2:    PUSH    BC
        PUSH    HL
        CALL    SAAVT
        POP     HL
        LD      DE,VSZ
        ADD     HL,DE
        POP     BC
        DEC     B
        JR      NZ,ST2
        POP     BC
        DEC     C
        JR      NZ,ST1
        RET

; SAAVT: voice HL a jiffy on: its note's last jiffy gone, the next.
; Clobbers A, BC, DE, HL.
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
; SAANX: voice HL on to the stream at DE: the controls followed to a note,
; which is set going on the voice's channel; idle at the end. Clobbers A,
; BC, DE, HL.
SAANX:  LD      A,(DE)          ; a note's jiffies, or 0: a control
        OR      A
        JR      NZ,SVNOTE
        INC     DE
        LD      A,(DE)
        INC     DE
        OR      A
        JR      Z,SVEND         ; 0: the end (A: 0)
        CP      2
        JR      Z,SVRET
        LD      C,A             ; 1 a call, 3 a jump: to its address
        LD      A,(DE)
        INC     DE
        LD      B,A
        LD      A,(DE)
        INC     DE              ; (DE: where a call comes back to)
        PUSH    AF
        LD      A,C
        CP      1
        JR      NZ,SVJ
        PUSH    HL
        INC     HL
        INC     HL
        INC     HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        POP     HL
SVJ:    POP     AF
        LD      D,A
        LD      E,B
        JR      SAANX
SVRET:  PUSH    HL              ; back after the call
        INC     HL
        INC     HL
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        POP     HL
        JR      SAANX
SVNOTE: PUSH    HL
        INC     HL
        INC     HL
        LD      (HL),A          ; its jiffies
        INC     HL
        INC     HL
        INC     HL
        LD      B,(HL)          ; B: the channel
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
        LD      A,(SNAMP)       ; a rest: only its loudness, 0
        OR      A
        JR      Z,SVA1
        LD      A,(SNOCT)
        OR      A
        JP      M,SVNZ
        LD      A,(SNOFS)       ; a tone: its offset first, then its octave
        LD      C,A             ; (the SAA1099 takes them in that order)
        LD      A,8
        ADD     A,B
        CALL    SAAOUT
        LD      A,B             ; the octaves: two channels a register
        AND     0FEH
        RRCA
        LD      E,A             ; E: which (16 + E)
        LD      D,0
        LD      HL,SAAOCT
        ADD     HL,DE
        LD      A,(SNOCT)
        LD      C,A
        LD      A,B
        AND     1
        LD      A,(HL)
        JR      NZ,SVO1
        AND     0F0H            ; an even channel: the low nibble
        OR      C
        JR      SVO2
SVO1:   AND     0FH             ; an odd one: the high
        LD      D,A
        LD      A,C
        RLCA
        RLCA
        RLCA
        RLCA
        OR      D
SVO2:   LD      (HL),A
        LD      C,A
        LD      A,16
        ADD     A,E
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
SVNZ:   AND     3               ; noise: its generator's rate (channels 0-2
        LD      C,A             ;  generator 0, bits 0-1; 3-5 generator 1,
        LD      A,B             ;  bits 4-5)
        CP      3
        LD      A,(SAANZ)
        JR      NC,SVZ1
        AND     0F0H
        OR      C
        JR      SVZ2
SVZ1:   AND     0FH
        LD      D,A
        LD      A,C
        RLCA
        RLCA
        RLCA
        RLCA
        OR      D
SVZ2:   LD      (SAANZ),A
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
SVA1:   LD      C,A
        LD      A,B
        JP      SAAOUT
; SVEND: voice HL idle (A: 0), its channel quiet. Clobbers A, BC, HL.
SVEND:  LD      (HL),A
        INC     HL
        LD      (HL),A
        INC     HL
        INC     HL
        INC     HL
        INC     HL
        LD      B,(HL)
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

; SAAMSK: A = channel B's bit (1 << B). Preserves BC.
SAAMSK: PUSH    BC
        LD      A,1
        INC     B
SMK1:   DEC     B
        JR      Z,SMK2
        RLCA
        JR      SMK1
SMK2:   POP     BC
        RET

; SAAFXOFF: the effect playing stopped (SNDOFF). SAASTOP: every voice (the
; sound off, or changed). Preserve BC, DE, HL.
SAASTOP: PUSH   BC
        PUSH    HL
        LD      HL,SAAV
        XOR     A
        CALL    SVEND
        CALL    SAAMOFF
        JR      SAX1
SAAFXOFF: PUSH  BC
        PUSH    HL
SAX1:   LD      HL,SAAV+VSZ
        XOR     A
        CALL    SVEND
        POP     HL
        POP     BC
        RET

; SAAMUTE: the voices stopped if the sound has just been turned off on the
; MIF 85 (M; the music alone, FL_NOLP, SAAMUS stops). Clobbers A.
SAAMUTE: LD     A,(FLAGS)
        AND     FL_MUTE
        RET     Z
        LD      A,(SDEV)
        OR      A
        RET     Z
        JP      SAASTOP
