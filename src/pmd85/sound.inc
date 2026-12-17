; sound.inc -- the beeper (beep.asm, the Fuji Battleship port's): the
; effects and jingles as steps of tone and noise. (The MIF 85: saa.inc.)
;
; The PMD 85 has one speaker line and no interrupt: PC2 of the system 8255,
; toggled by the CPU (PC0 and PC1 only gate fixed 1 kHz and 4 kHz tones).
; So a sound holds the CPU while it plays: the effects
; are blips of 5-36 ms, the jingles come where the game waits anyway (the
; title, the countdown, the results), and of the round's music (LOOP's
; SNDLP) only the robots' chatter plays, as blips of 5-8 ms between the
; effects (BCTICK, below). beep.asm calls pmd_tick as it goes, so CLOCK
; catches FRAMES up afterwards.
;
; SNDQUE (core.inc) queues one sound; SNDTICK, at the top of FRAME, plays
; it, or starts it on the free tones (below).
;
; The clock: beep.asm reckons pmd_tick's turn (the 8253 wraps every 32 ms)
; by its delay loops alone, not a step's own work, which for a low noise
; rate is most of the time: a blast's two noise steps (~36 ms) ran past a
; wrap and lost it, ~80 jiffies a minute of play. So the clock is caught up
; before every step here; no step is longer than ~21 ms.

; a step: a tone of hz for ms, or noise at rate (under 50: higher rumbles)
; for ms, in beep.asm's loops (~1750 cycles a ms)
TONE    MACRO   hz,ms
        DW      36458/hz-8, (hz/10)*ms/50
        ENDM
NOISE   MACRO   rate,ms
        DW      8000H+rate, ms*1750/(rate*24+200)
        ENDM
SEND    MACRO
        DW      0
        ENDM

; The free tones: PC0 lets the video counter's ~1 kHz through to the
; speaker, PC1 its ~4 kHz (wired-OR with PC2). Set, they sound with no CPU
; at all, so the blips that come in play (a pickup, the menus' select)
; are these (the countdown's beeps are the CPU's: their pitch counts more):
; a gated sound (GATED, then steps of the tones on, G1K/G4K, for so many
; jiffies) is started and left; SNDTICK steps it by DT, at the pass's rate
; (a jiffy's step lasts a pass at least, the first a whole jiffy at least).
G1K     EQU     1
G4K     EQU     2
GATED   MACRO
        DW      0FFFFH
        ENDM
GATE    MACRO   tones,jif
        DB      tones,jif
        ENDM
PPICW   EQU     0F7H            ; the system 8255's control word: bit set/reset

; GATEOFF: both tones off, no gated sound going. Clobbers A.
GATEOFF: XOR    A
        LD      (GATEJ),A
        OUT     (PPICW),A       ; PC0 = 0
        LD      A,2
        OUT     (PPICW),A       ; PC1 = 0
        RET

; GATESET: the tones A (G1K, G4K) on, the others off. Clobbers A.
GATESET: PUSH   BC
        LD      C,A
        AND     G1K             ; PC0: 0000 000s
        OUT     (PPICW),A
        LD      A,C
        AND     G4K
        RRCA
        OR      2               ; PC1: 0000 001s
        OUT     (PPICW),A
        POP     BC
        RET

; ---- the red LED ---------------------------------------------------------------------
; PC3 is the keyboard's red LED (the yellow one shows the speaker itself):
; lit LEDJIF jiffies by a blast (LEDON, arena.inc), whatever the sound, a
; new one lighting it again; FRAME counts it down (LEDTK).
LEDJIF  EQU     18

; LEDON: the red LED lit for LEDJIF jiffies. Clobbers A.
LEDON:  LD      A,07H           ; PC3 = 1
        OUT     (PPICW),A
        LD      A,LEDJIF
        LD      (LEDJ),A
        RET

; LEDTK: the LED's jiffies DT on: off at their end. Clobbers A, HL.
LEDTK:  LD      A,(LEDJ)
        OR      A
        RET     Z
        LD      HL,DT
        SUB     (HL)
        LD      (LEDJ),A
        JR      Z,LEDOFF
        RET     NC
; LEDOFF: the red LED off. Clobbers A.
LEDOFF: XOR     A
        LD      (LEDJ),A
        LD      A,06H           ; PC3 = 0
        OUT     (PPICW),A
        RET

; GATETK: the gated sound DT jiffies on: its next step when one ends.
; Clobbers A, HL.
GATETK: LD      A,(GATEJ)
        OR      A
        RET     Z
        LD      HL,DT
        SUB     (HL)
        JR      Z,GTK1
        JR      C,GTK1
        LD      (GATEJ),A
        RET
GTK1:   LD      HL,(GATEP)
GTK2:   LD      A,(HL)          ; the next step: the tones, the jiffies
        OR      A
        JP      Z,GATEOFF
        CALL    GATESET
        INC     HL
        LD      A,(HL)
        INC     HL
        LD      (GATEJ),A
        LD      (GATEP),HL
        RET

; SNDTICK: the gated sound and the chatter stepped, then the queued sound
; (SNDQ) started: a gated one left going, the others played through; with
; none, and no gated one going, the chatter's blip due (BCPLAY). On the
; MIF 85 (SDEV) saa.inc's SAASND instead. Clobbers A, BC, DE, HL.
SNDTICK: LD     A,(SDEV)
        OR      A
        JP      NZ,SAASND
        CALL    GATETK
        CALL    BCTICK
        LD      A,(SNDQ)
        CP      NONE
        JR      Z,BCPLAY
        LD      L,A
        LD      A,NONE
        LD      (SNDQ),A
        CALL    GATEOFF         ; (the last gated one cut)
        LD      H,0
        ADD     HL,HL
        LD      DE,SNDTAB
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        EX      DE,HL           ; HL: its steps
        LD      A,(HL)          ; gated: its first step, left going
        INC     HL
        AND     (HL)
        INC     HL
        INC     A
        JR      Z,GSTART
        DEC     HL
        DEC     HL
SNT1:   LD      E,(HL)          ; DE: the half-period, or 8000H + the rate
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      A,D
        OR      E
        RET     Z
        LD      C,(HL)          ; BC: the count
        INC     HL
        LD      B,(HL)
        INC     HL
        CALL    pmd_tick        ; (see below)
        PUSH    HL
        LD      A,D
        OR      A
        JP      M,SNT2
        PUSH    DE              ; pmd_tone(half, count), callee: all clobbered
        PUSH    BC
        CALL    _pmd_tone
        JR      SNT3
SNT2:   LD      D,0             ; pmd_noise(rate, 1, count)
        PUSH    DE
        LD      E,1
        PUSH    DE
        PUSH    BC
        CALL    _pmd_noise
SNT3:   POP     HL
        JR      SNT1

; GSTART: the gated sound at HL started: its first step a jiffy longer, as
; it starts part way into one (the next tick may come at once). Clobbers
; A, HL.
GSTART: CALL    GTK2
        LD      HL,GATEJ
        LD      A,(HL)
        OR      A
        RET     Z
        INC     (HL)
        RET

; ---- the chatter ---------------------------------------------------------------------
; The round's music on the beeper: ch2 of music/play.txt, the robots'
; chatter, as blips (mifmus.inc's BCHAT, by tools/pmd85/mkmus_pmd85.py).
; Its records are kept to the jiffy (DT), not the pass; a pass plays one
; blip at most, the last one due, if it is 2 jiffies late at most and no
; effect wants the speaker: the effects come first, and a blip missed is
; dropped, never played late.

; BCTICK: the chatter DT jiffies on, if the round wants its music (SNDLP)
; and neither the sound nor the music is off (FL_MUTE, FL_NOLP; it starts
; from the top), else stopped. BCH, BCN: the blip due (BCH 0: none).
; Clobbers A, BC, DE, HL.
BCTICK: LD      HL,0
        LD      (BCH),HL
        LD      A,(SNDLP)
        OR      A
        JR      Z,BCT0
        LD      A,(FLAGS)
        AND     FL_MUTE+FL_NOLP
        JR      NZ,BCT0
        LD      A,(BCON)
        OR      A
        JR      NZ,BCT1
        INC     A               ; starting: the first bar, due now
        LD      (BCON),A
        LD      HL,BCHAT
        LD      (BCO),HL
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        EX      DE,HL
        XOR     A
        LD      (BCJ),A
        JR      BCT3
BCT0:   XOR     A
        LD      (BCON),A
        RET
BCT1:   LD      A,(DT)          ; BCJ: jiffies to the next record (-8 to 120)
        LD      B,A
        LD      A,(BCJ)
        SUB     B
        LD      (BCJ),A
        JR      Z,BCT2
        RET     P               ; not yet
BCT2:   LD      HL,(BCP)
BCT3:   LD      A,(HL)          ; the jiffies to the next (0: the bar's end)
        OR      A
        JR      NZ,BCT5
        LD      HL,(BCO)        ; the next bar
        INC     HL
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        DEC     HL
        LD      A,D
        OR      E
        JR      NZ,BCT4
        LD      HL,BCLOOP       ; (the song's end: its loop)
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        DEC     HL
BCT4:   LD      (BCO),HL
        EX      DE,HL
        JR      BCT3
BCT5:   LD      C,A
        INC     HL
        LD      E,(HL)          ; DE: the half-period (0: no blip)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      B,(HL)          ; B: the count
        INC     HL
        LD      A,D
        OR      E
        JR      Z,BCT6
        LD      A,(BCJ)         ; 0-2 jiffies late: kept (a later one replaces it)
        ADD     A,2
        CP      3
        JR      NC,BCT6
        LD      (BCH),DE
        LD      A,B
        LD      (BCN),A
BCT6:   LD      A,(BCJ)
        ADD     A,C
        LD      (BCJ),A
        JR      Z,BCT3          ; the next is due too
        JP      M,BCT3
        LD      (BCP),HL
        RET

; BCPLAY: the chatter's blip due (BCTICK), unless a gated sound is going.
; Clobbers A, BC, DE, HL.
BCPLAY: LD      A,(GATEJ)
        OR      A
        RET     NZ
        LD      HL,(BCH)
        LD      A,H
        OR      L
        RET     Z
        CALL    pmd_tick
        PUSH    HL              ; pmd_tone(half, count), callee
        LD      A,(BCN)
        LD      L,A
        LD      H,0
        PUSH    HL
        CALL    _pmd_tone
        RET

SNDTAB: DW      S_DROP,S_BOOM,S_PICK,S_KICK,S_THROW,S_FIZZ,S_DIE,S_BEEP,S_GO,S_SEL
        DW      M_TITLE,M_ROUND,M_WIN,M_GAME

S_DROP: TONE    220,8
        SEND
S_BOOM: NOISE   4,20
        NOISE   12,15
        SEND
S_PICK: GATED                   ; (1000 Hz 6 ms, 1500 Hz 8 ms)
        GATE    G1K,1
        GATE    G4K,1
        DB      0
S_KICK: TONE    150,8
        SEND
S_THROW: TONE   600,5
        TONE    800,5
        SEND
S_FIZZ: NOISE   2,10
        SEND
S_DIE:  TONE    300,12
        TONE    200,12
        TONE    120,12
        SEND
S_BEEP: TONE    880,15          ; the countdown: the CPU's beeps (the user's
        SEND                    ;  pick over the free tones)
S_GO:   TONE    1320,30
        SEND
S_SEL:  GATED                   ; (1000 Hz 5 ms)
        GATE    G1K,1
        DB      0
M_TITLE: TONE   523,90
        TONE    659,90
        TONE    784,90
        TONE    1047,180
        SEND
M_ROUND: TONE   392,80
        TONE    523,80
        TONE    659,160
        SEND
M_WIN:  TONE    523,80
        TONE    659,80
        TONE    784,80
        TONE    659,80
        TONE    1047,240
        SEND
M_GAME: TONE    784,100
        TONE    659,100
        TONE    523,100
        TONE    659,100
        TONE    784,100
        TONE    1047,250
        SEND
