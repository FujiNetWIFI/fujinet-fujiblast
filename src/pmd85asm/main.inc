; main.inc -- src/main.c: the start, the rooms, a table (the Astrocade's
; main.inc, transcribed). (So far: the title, then a word.)

MAININIT:
        CALL    TITLE
        LD      D,0
        LD      B,200
        CALL    CLRLN
        LD      HL,SOK
        LD      D,96
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
MI9:    CALL    FRAME
        JR      MI9

SOK:    DB      "OK",0
