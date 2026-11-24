; dw.inc -- the N: socket's exchanges over DriveWire on the Becker port
; (status 3EH, data 3FH): src/pmd85/nstrans.c's dw_call. A command
; (OP_NET, the unit, the command, its aux big-endian; a WRITE's bytes
; after it) and the fetch of its answer (GET_RESPONSE: n bytes;
; SEND_ERROR: one, 1 is SUCCESS) go out together -- the FujiNet answers
; in order and keeps a reply until it is asked for -- then the answer is
; read. pmdio.asm's dw_byte waits for each byte (the clock kept up) and
; gives up after about a second; then the FujiNet is asked "ready?"
; (fujinet-lib's bus_ready) and the exchange counts as failed.

OP_NET  EQU     0E3H
DW_GETR EQU     01H             ; GET_RESPONSE
DW_SERR EQU     02H             ; SEND_ERROR
BDATA   EQU     3FH

; DWCMD: a command's 5 bytes: OP_NET, the unit, C, aux 0 and A (a fetch
; is one too: C the fetch, A its length). Preserves BC, DE, HL.
DWCMD:  PUSH    AF
        LD      A,OP_NET
        OUT     (BDATA),A
        LD      A,(NUNIT)
        OUT     (BDATA),A
        LD      A,C
        OUT     (BDATA),A
        XOR     A
        OUT     (BDATA),A
        POP     AF
        OUT     (BDATA),A
        RET

; DWOUT: E bytes (1-255) from HL. Clobbers A, E, HL.
DWOUT:  LD      A,(HL)
        OUT     (BDATA),A
        INC     HL
        DEC     E
        JR      NZ,DWOUT
        RET

; DWIN: E bytes from the port to HL. CY: they stopped coming (E: how many
; didn't). Clobbers A, BC, E, HL.
DWIN:   LD      A,E
        OR      A
        RET     Z
DWI1:   CALL    dw_byte
        RET     C
        LD      (HL),A
        INC     HL
        DEC     E
        JR      NZ,DWI1
        RET                     ; (NC: dw_byte's)

; DWASK: command C (aux B), then GET_RESPONSE of A bytes into HL. CY:
; they didn't all come (E: how many didn't). Clobbers A, BC, E, HL.
DWASK:  PUSH    AF
        LD      A,B
        CALL    DWCMD
        POP     AF
        LD      C,DW_GETR
        CALL    DWCMD
        LD      E,A
        CALL    DWIN
        RET     NC
        PUSH    DE
        CALL    _bus_ready
        POP     DE
        SCF
        RET

; DWSTAT: STATUS into DWR: bytes waiting (big-endian), connected, an
; error. CY: no answer. Clobbers A, BC, DE, HL.
DWSTAT: LD      C,'S'
        LD      B,0
        LD      A,4
        LD      HL,DWR
        JR      DWASK

; DWWRITE: a WRITE of E bytes (1-255) from HL, then SEND_ERROR. CY: no
; answer, or not SUCCESS. Clobbers A, BC, DE, HL.
DWWRITE: LD     C,'W'
        LD      A,E
        CALL    DWCMD
        CALL    DWOUT
        LD      C,DW_SERR
        LD      A,1
        CALL    DWCMD
        LD      HL,DWR
        LD      E,1
        CALL    DWIN
        JR      C,DWW9
        LD      A,(DWR)
        CP      1
        RET     Z
        SCF
        RET
DWW9:   CALL    _bus_ready
        SCF
        RET
