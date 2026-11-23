; menu.inc -- the title, the name, the rooms (src/menus.c; the Astrocade's
; p_menu.inc for the logic, the C client's PMD 85 layout).

; ---- the title ----------------------------------------------------------------------
; TITLE: the logo, the tag line; FIRE (or EOL) goes on.
TITLE:  LD      D,0
        LD      B,200
        CALL    CLRLN
        CALL    LOGO
        LD      HL,SFORFN
        LD      D,64
        LD      B,1
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,SPRESS
        LD      D,144
        LD      B,0
        LD      C,ST_FULL
        CALL    CENTRE
        LD      HL,STAG
        LD      D,168
        LD      B,0
        LD      C,ST_HALF
        CALL    CENTRE
TI1:    CALL    FRAME
        LD      A,(EVBTN)
        OR      A
        RET     NZ
        LD      A,(EVKEY)
        CP      K_ENT
        RET     Z
        JR      TI1

SFORFN: DB      "FOR FUJINET",0
SPRESS: DB      "PRESS FIRE",0
STAG:   DB      "BOMBS AND BLASTS FOR 2-4",0

; LOGO: the logo at window line 24, centred (src/pmd85/gfx.c gfx_logo): each
; of its LOGO_LINES lines one of logo_rows (logo_line says which).
LOGO:   LD      B,0             ; b = the line
LG1:    LD      A,B
        ADD     A,24
        LD      D,A
        LD      E,(40-LOGO_BYTES)/2
        CALL    LINEAT
        LD      (_g_dst),HL
        LD      L,B
        LD      H,0
        LD      DE,_logo_line
        ADD     HL,DE
        LD      L,(HL)          ; logo_rows + LOGO_BYTES * logo_line[b]
        LD      H,0
        LD      D,H
        LD      E,L
        LD      C,LOGO_BYTES-1
LG2:    ADD     HL,DE
        DEC     C
        JR      NZ,LG2
        LD      DE,_logo_rows
        ADD     HL,DE
        LD      (_g_src),HL
        LD      A,LOGO_BYTES
        LD      (_g_w),A
        LD      A,1
        LD      (_g_h),A
        PUSH    BC
        CALL    _g_blit         ; (clobbers everything)
        POP     BC
        INC     B
        LD      A,B
        CP      LOGO_LINES
        JR      NZ,LG1
        RET
