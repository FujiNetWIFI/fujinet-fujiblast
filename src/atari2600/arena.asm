; arena.asm -- bank 1: the arena kernel and its frame.
;
; One frame:
;   overscan end -> VSYNC -> vblank (a hop: compose units, then the jobs bank
;   builds player 1's jobs) -> HUD text row -> position player 0 -> the 11
;   tile rows -> status text row -> pad
; then a hop chain through the overscan (play, net, netdec, compose) that
; comes back here.
;
; The kernel (build/a26/rows.inc, tools/a26/mkarena.py) keeps Y = the entry
; index the whole way down: every row's PF tables, and both players' shape
; pointers, are indexed by it, so a seam must never touch Y.
        CPU     6502UNDOC
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "fbdefs.inc"
        INCLUDE "../../build/a26/tail.inc"

P0H     EQU     6               ; the bombers' rows (entries)
P1H     EQU     6

MT0     EQU     PFT0
MT1     EQU     PFT1
MT2     EQU     PFT2
MT3     EQU     PFT3
MT4     EQU     PFT4
MT5     EQU     PFT5
RCB     EQU     FNTEXT+$80+109  ; row colours: plane 1, byte 109+row

        ORG     $1000
AENTRY: lda     MENT
        cmp     #ENVB
        beq     AVB
        cmp     #ENBLANK
        beq     ABL
        cmp     #ENENTER
        bne     AFR
; a new arena: its first frame is blank, the planes are set up while its
; picture's time goes by (every frame stays 262 lines)
        jsr     FSTART
AE1:    bit     TIMINT
        bpl     AE1
        sta     WSYNC
        lda     #VITIM          ; (VBLANK stays on)
        sta     TIM64T
        lda     #(BKARENA<<4)|ENBLANK
        sta     MRET
        lda     #ENARENA        ; the compose bank sets the planes up
        sta     MENT
        lda     #BKCOMP
        jmp     MGOTO
ABL:    bit     TIMINT
        bpl     ABL
        sta     WSYNC
        lda     #OSTIM
        sta     TIM64T
        jmp     AOS
AFR:    jsr     FSTART
        lda     #(BKJOBS<<4)|ENWORK ; the vblank's hop: the walker, compose units,
        sta     MRET            ;   then the jobs
        lda     #ENWALK
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO
AVB:    jsr     FBODY
AOS:    lda     #(BKARENA<<4)|ENFRAME
        sta     MRET
        lda     #ENWORK         ; the overscan's hop: the walker, then the link
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO

; ---------------------------------------------------------------- the frame
FSTART: bit     TIMINT
        bpl     FSTART
        sta     WSYNC
        lda     #2
        sta     VSYNC
        sta     WSYNC
        sta     WSYNC
        sta     WSYNC
        lda     #0
        sta     VSYNC
        lda     #2
        sta     VBLANK
        lda     #VBTIM
        sta     TIM64T
        inc     MFRAME
FS1:    rts

FBODY:

; ---- vblank work (the jobs are built: the jobs bank ran last) ----
        lda     #0
        sta     CTRLPF
        sta     NUSIZ0
        sta     NUSIZ1
        sta     ROW
        jsr     TXTPOS          ; players for the text, two lines
        lda     #C_TEXT
        sta     COLUP0
        sta     COLUP1
DVBLP:  bit     TIMINT
        bpl     DVBLP
        sta     WSYNC
        lda     #0
        sta     VBLANK
        lda     #VITIM
        sta     TIM64T
; ---- the HUD row (text row 0) ----
        ldy     #0
        jsr     TINK5
; ---- player 0: position it, HMOVE, then the colours ----
        lda     #0
        sta     NUSIZ0          ; text left it at 3: a different reset delay
        sta     NUSIZ1
        lda     #C_WALL         ; the top wall band: player 0's two positioning
        sta     COLUBK          ;   lines, floor colour from the HMOVE on
        lda     P0X             ; placed as SEAM1 places player 1, store for
        sta     WSYNC           ;   store (POSOBJ's indexed stores land it 6
        sec                     ;   clocks right of player 1: jobs.asm XPIX)
P0POS:  sbc     #15
        bcs     P0POS
        IF (P0POS>>8) <> ((P0POS+3)>>8)
        ERROR   "P0POS loop crosses a page"
        ENDIF
        eor     #7
        asl     a
        asl     a
        asl     a
        asl     a
        sta     HMP0
        sta     RESP0
        sta     WSYNC
        sta     HMOVE           ; 3
        lda     #C_FLOOR        ; 5
        sta     COLUBK          ; 8
        lda     P0COL           ; 11 (bit 0: face left, the shape mirrored)
        sta     COLUP0          ; 14
        and     #1              ; 16
        asl     a               ; 18
        asl     a               ; 20
        asl     a               ; 22
        sta     REFP0           ; 25
        sta     HMCLR           ; 28: 25 after the HMOVE; the seams' HMOVEs move player 1 only
        lda     #0              ; 30
        sta     VDELP1          ; 33: player 1 direct (line A's `stx GRP1`)
        sta     GRP0            ; 36: (delayed) player 0 at the seam above row 0: none
        tax                     ; 38: ...nor player 1
        tay                     ; 40: entry index
        lda     #1              ; 42
        sta     VDELP0          ; 45: player 0 held until line A's GRP1 store

; ---- the seam: three lines, always (a row where player 1 moves uses them;
; the rows below never move when the jobs change). For the players it is one
; more entry, the virtual one under the row above (fbdefs.inc): both show its
; row and fetch the next with the old pointer, then step the pointer on.
; In: Y = the row's first entry, X = player 1's seam row, GRP0 (delayed)
; player 0's. ----
SEAM0:  sta     WSYNC
        stx     GRP1            ; 3: player 1's seam row; latches player 0's
        lda     #0              ; 5
        sta     PF0             ; 8
        sta     PF1             ; 11
        sta     PF2             ; 14
        ldx     ROW             ; 17
        cpx     #ROWS           ; 19
        bne     SEAMGO          ; 22
        jmp     ARENADONE
SEAMGO: lda     RCB,x           ; 26
        sta     CB              ; 29
        cpx     NSEAM           ; 32
        beq     JOB             ; 35
        inc     ROW             ; 39
        lda     #P0H-1          ; 41: player 0 at entry 0
        dcp     P0CNT           ; 46
        bcs     SG1             ; 48
        lda     #0              ; 50
        db      $2C             ; 54 (bit abs: skips the fetch)
SG1:    lda     (P0PTR),y       ; 54
        sta     GRP0            ; 57 (delayed: from line A on)
        inc     P0PTR           ; 62
        sta     WSYNC           ; (SEAM1's line)
        lax     (P1PTR),y       ; 5: player 1 at entry 0
        inc     P1PTR           ; 10
        sta     WSYNC           ; (SEAM2's)
        jmp     P0A

; a job row: player 1 shows nothing in it (the jobs bank: the previous one is
; done with); position it, then its pointer
JOB:    inc     ROW             ; 40
        ldx     JOBI            ; 43
        lda     JX,x            ; 47
        jmp     SEAM1           ; 50

; SEAM1: the coarse position of player 1 (the classic divide by 15).
SEAM1:  sta     WSYNC
        sec
SPOS:   sbc     #15
        bcs     SPOS
        IF (SPOS>>8) <> ((SPOS+4)>>8)
        ERROR   "SPOS loop crosses a page"
        ENDIF
        eor     #7
        asl     a
        asl     a
        asl     a
        asl     a
        sta     HMP1
        sta     RESP1
; SEAM2: HMOVE at the start of the line; the job's colour and pointer; both
; players at entry 0.
        sta     WSYNC
        sta     HMOVE           ; 3
        lda     JCOL,x          ; 7
        sta     COLUP1          ; 10
        lda     JPL,x           ; 14
        sta     P1PTR           ; 17 (the high byte is constant: the jobs bank)
        inx                     ; 19
        stx     JOBI            ; 22
        lda     JROW,x          ; 26
        sta     NSEAM           ; 29
        lda     #P0H-1          ; 31: player 0 at entry 0
        dcp     P0CNT           ; 36
        bcs     S2A             ; 38
        lda     #0              ; 40
        db      $2C             ; 44
S2A:    lda     (P0PTR),y       ; 44
        sta     GRP0            ; 47
        inc     P0PTR           ; 52
        lax     (P1PTR),y       ; 57: player 1 at entry 0
        inc     P1PTR           ; 62
        jmp     P0A             ; 65

        INCLUDE "../../build/a26/rows.inc"

; ---- after the last row: the status text row ----
ARENADONE:
        lda     #0
        sta     GRP0
        sta     GRP1            ; (latches the delayed GRP0)
        sta     WSYNC           ; the bottom wall band: one line (TXTPOS blacks
        lda     #C_WALL         ;   the background again inside its HBLANK)
        sta     COLUBK
        jsr     TXTPOS
        lda     #C_TEXT
        sta     COLUP0
        sta     COLUP1
        ldy     #20*FNTCLH
        jsr     TINK5
DFPAD:  bit     TIMINT
        bpl     DFPAD
        sta     WSYNC
        lda     #2
        sta     VBLANK
        lda     #OSTIM          ; the kernel is 183 lines, jobs or not: the visible
        sta     TIM64T          ;   timer always ends the picture
        rts

        INCLUDE "textkern.inc"

DSTART:
        IF      * > P1BLK
        ERROR   "the arena's code runs into player 1's shapes"
        ENDIF
        ORG     P1BLK
; player 1's shapes, padded (fbdefs.inc): stand, then walk; the zeros after
; the walk run on to P1Z's reach. The others face front: the master figure
; (gfx/sprites.png) in 6 rows: head, visor slit, neck, arms, legs, feet
        DB      0,0,0,0,0,0
        DB      $3C,$E7,$3C,$BD,$24,$66
        REPT    71
        DB      0
        ENDM
        DB      0,0,0,0,0,0
        DB      $3C,$E7,$3C,$BD,$24,$62
        REPT    77
        DB      0
        ENDM
        IF      * <> P1S1+83
        ERROR   "player 1's shapes are not where fbdefs.inc says"
        ENDIF

        ORG     SHAPES
; player 0: 6 shapes of 6 rows, 8 bytes apart: down, up, side; stand then
; walk. The visor is a slit (one colour a player); up has none; side faces
; right with the visor in front and the arm behind (left = REFP0)
        DB      $3C,$E7,$3C,$BD,$24,$66,0,0
        DB      $3C,$E7,$3C,$BD,$24,$62,0,0
        DB      $3C,$FF,$3C,$BD,$24,$66,0,0
        DB      $3C,$FF,$3C,$BD,$24,$62,0,0
        DB      $3C,$F3,$3C,$7C,$24,$26,0,0
        DB      $3C,$F3,$3C,$7C,$42,$C3,0,0
        END
