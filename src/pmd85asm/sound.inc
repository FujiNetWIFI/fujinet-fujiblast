; sound.inc -- the beeper (src/pmd85/beep.asm, the C client's): the C
; client's effects and jingles (src/pmd85/sound.c), step for step.
;
; The PMD 85 has one speaker line and no interrupt: PC2 of the system 8255,
; toggled by the CPU (PC0 and PC1 only gate fixed 1 kHz and 4 kHz tones).
; So a sound holds the CPU while it plays, as in the C client: the effects
; are blips of 5-36 ms, the jingles come where the game waits anyway (the
; title, the countdown, the results), and there is no round loop (LOOP's
; SNDLP is kept for a sound that could play one). beep.asm calls pmd_tick
; as it goes, so CLOCK catches FRAMES up afterwards.
;
; SNDQUE (core.inc) queues one sound; SNDTICK, at the top of FRAME, plays it.
;
; The clock: beep.asm reckons pmd_tick's turn (the 8253 wraps every 32 ms)
; by its delay loops alone, not a step's own work, which for a low noise
; rate is most of the time: a blast's two noise steps (~36 ms) ran past a
; wrap and lost it, ~80 jiffies a minute of play. So the clock is caught up
; before every step here; no step is longer than ~21 ms.

; a step: a tone of hz for ms, or noise at rate (under 50: higher rumbles)
; for ms, in beep.asm's loops (~1750 cycles a ms: sound.c's sums)
TONE    MACRO   hz,ms
        DW      36458/hz-8, (hz/10)*ms/50
        ENDM
NOISE   MACRO   rate,ms
        DW      8000H+rate, ms*1750/(rate*24+200)
        ENDM
SEND    MACRO
        DW      0
        ENDM

; SNDTICK: the queued sound (SNDQ) played through. Clobbers A, BC, DE, HL.
SNDTICK: LD     A,(SNDQ)
        CP      NONE
        RET     Z
        LD      L,A
        LD      A,NONE
        LD      (SNDQ),A
        LD      H,0
        ADD     HL,HL
        LD      DE,SNDTAB
        ADD     HL,DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        EX      DE,HL           ; HL: its steps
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

SNDTAB: DW      S_DROP,S_BOOM,S_PICK,S_KICK,S_THROW,S_FIZZ,S_DIE,S_BEEP,S_GO,S_SEL
        DW      M_TITLE,M_ROUND,M_WIN,M_GAME

S_DROP: TONE    220,8
        SEND
S_BOOM: NOISE   4,20
        NOISE   12,15
        SEND
S_PICK: TONE    1000,6
        TONE    1500,8
        SEND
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
S_BEEP: TONE    880,15
        SEND
S_GO:   TONE    1320,30
        SEND
S_SEL:  TONE    1000,5
        SEND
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
