; macros.inc -- the macros every module uses. Included before any code.
;
; The Astrocade's program is paged (GOPAGE, FAR); the PMD 85's 32K is flat,
; so a module's entries are plain labels and these are plain calls, kept
; so the transcribed code reads as the Astrocade's.

; GOPAGE: a module's entry (the Astrocade's page and entry: here a label).
GOPAGE  MACRO   ent
        CALL    ent
        ENDM

; SND: queue a sound or jingle (SND_*, MUS_*).
SND     MACRO   id
        LD      A,id
        CALL    SNDQUE
        ENDM

; LOOP: the round's music asked on (1) or off (0); the sound's tick does it.
LOOP    MACRO   on
        LD      A,on
        LD      (SNDLP),A
        ENDM

; TXT: the string at adr, window line lin, column cl (a byte), style st.
TXT     MACRO   adr, lin, cl, st
        LD      HL,adr
        LD      DE,(lin)*256+(cl)
        LD      C,st
        CALL    TXTAT
        ENDM

; BIGTXT: the same in BIG characters (2 bytes each).
BIGTXT  MACRO   adr, lin, cl, st
        LD      HL,adr
        LD      DE,(lin)*256+(cl)
        LD      C,st
        CALL    BIGAT
        ENDM
