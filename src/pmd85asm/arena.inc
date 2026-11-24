; arena.inc -- the arena (src/play.c; the Astrocade's p_arena and p_play).
; So far a stand-in: the round, its time and who is still in, as text.

AENTER: CALL    SNDOFF
        CALL    GBEGIN
        LD      HL,SARND
        LD      DE,40*256+12
        LD      C,ST_FULL
        CALL    BIGAT
        LD      A,(ST+OFF_ROUND)
        LD      B,1
        CALL    NUMAT
        LD      HL,SASOON
        LD      D,176
        LD      B,0
        LD      C,ST_HALF
        CALL    CENTRE
ASTATE: LD      D,80            ; the time, then each seat in play
        LD      B,8
        CALL    CLRL
        LD      HL,SATIME
        LD      DE,80*256+12
        LD      C,ST_FULL
        CALL    TXTAT
        LD      A,(ST+OFF_TIMER)
        LD      B,0
        CALL    NUMAT
        LD      C,0
AS1:    LD      A,C             ; its line: 104 + 12 C
        ADD     A,A
        ADD     A,C
        ADD     A,A
        ADD     A,A
        ADD     A,104
        LD      (T0),A
        PUSH    BC
        LD      D,A
        LD      B,8
        CALL    CLRL
        POP     BC
        CALL    SEATED
        JR      Z,AS3
        CALL    NAMEW
        LD      A,(T0)
        LD      D,A
        LD      E,12
        PUSH    BC
        LD      A,C
        CALL    SEATSTY
        LD      C,A
        CALL    TXTAT
        POP     BC
        PUSH    BC
        LD      A,C
        CALL    SBITN
        LD      A,(ST+OFF_ALIVE)
        AND     B
        LD      HL,SAOUT
        JR      Z,AS2
        LD      HL,SAIN
AS2:    LD      E,22
        LD      C,ST_FULL
        CALL    TXTAT
        POP     BC
AS3:    INC     C
        LD      A,C
        CP      SEATS
        JR      NZ,AS1
        RET
ATICK:  RET

SARND:  DB      "ROUND ",0
SATIME: DB      "TIME ",0
SAIN:   DB      "IN",0
SAOUT:  DB      "OUT",0
SASOON: DB      "(THE ARENA COMES NEXT)",0
