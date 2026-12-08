; jobs.asm -- bank 7: the arena's bomber jobs. The vblank's hop chain comes
; here after the compose units (whose scratch aliases these cells) and goes
; back to the arena.
;
; Own bomber -> player 0 (steady). The others -> player 1's job list, in top
; order. Two whose windows overlap cannot both be drawn: even frames keep
; the higher one, odd frames the lower, so both flicker instead of one
; vanishing.
;
; Tops are VIRTUAL entries (fbdefs.inc: the seam under a row counts as one).
; The kernel fetches a player's NEXT entry, and the first seam fetches entry
; 0 and steps the pointer: so player 0's counter starts at top + 6 and its
; pointer at SHAPES + 8*shape - top; a job's JPL (its pointer at its seam) is
; P1S0/P1S1 + row - top. A job's row is top/7 (the seam under row r is still
; reached from row r's seam); its last row, the one whose seam it may still
; draw in, is (top+6)/7, and the next job must start after it.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "fbdefs.inc"
        INCLUDE "../../build/a26/tail.inc"

P0H     EQU     6
P1H     EQU     6
SL      EQU     JX              ; the candidates' seats, in top order (3)
NCAND   EQU     TUSED           ; how many

        ORG     $1000
JENTRY: jsr     BUILDJOBS
        lda     #ENVB
        sta     MENT
        lda     #BKARENA
        jmp     MGOTO

BUILDJOBS:
; shown: the seated; in play, only the alive -- me too (dead, I am gone)
        lda     SEATED
        ldy     PHASE
        cpy     #PH_PLAY
        bne     BJ0
        and     ALIVE
BJ0:    sta     BVIS
        ldx     MYSEAT
        bmi     P0OFF
        and     SBITS,x
        bne     P0ON
P0OFF:  lda     #$FF            ; player 0's window never opens
        sta     P0CNT
        lda     #SHAPES&$FF
        sta     P0PTR
        lda     #SHAPES>>8
        sta     P0PTR+1
        jmp     BJC
P0ON:   lda     BY,x
        tay
        lda     YENT,y
        sta     P0TOP
        clc
        adc     #P0H
        sta     P0CNT
        lda     BX,x
        jsr     XPIX
        sta     P0X
        lda     BDIR,x          ; the frame: the way I face, walking toggles it
        and     #3
        tay
        lda     DIRSH,y
        sta     MTMP
        lda     REFTAB,y
        sta     MTMP2
        lda     BDIR,x
        and     #4
        beq     BP1
        lda     MFRAME
        and     #8
        beq     BP1
        inc     MTMP
BP1:    lda     MTMP
        asl     a
        asl     a
        asl     a
        adc     #SHAPES&$FF     ; (carry clear: shape*8 < 64)
        sec
        sbc     P0TOP
        sta     P0PTR
        lda     #SHAPES>>8
        sta     P0PTR+1
        lda     SEATCOL,x
        ora     MTMP2
        sta     P0COL
; the others: candidate tops, kept sorted (SL = seats, top order)
BJC:    lda     #0
        sta     NCAND
        ldx     #3
BJ1:    cpx     MYSEAT
        beq     BJ2
        lda     BVIS
        and     SBITS,x
        beq     BJ2
        stx     MTMP2           ; the seat
        ldy     BY,x
        lda     YENT,y
        sta     TEOP,x
        sta     MTMP            ; its top
        ldy     NCAND           ; insertion: move the later ones up
BI1:    dey
        bmi     BI2
        ldx     SL,y
        lda     TEOP,x
        cmp     MTMP
        bcc     BI2
        beq     BI2
        txa
        sta     SL+1,y
        jmp     BI1
BI2:    iny
        lda     MTMP2
        sta     SL,y
        inc     NCAND
        ldx     MTMP2
BJ2:    dex
        bpl     BJ1
; selection. A job's row must be past the previous job's last row.
        lda     #0
        sta     TACC            ; bit k: SL[k] is drawn
        lda     MFRAME
        lsr     a
        bcs     SELUP
        lda     #0              ; even frames: from the top
        sta     TLAST           ; (the first row the next job may have)
        ldy     #0
SD1:    cpy     NCAND
        beq     SELDONE
        ldx     SL,y
        lda     TEOP,x
        tax
        lda     E2ROW,x
        cmp     TLAST
        bcc     SD2             ; inside the previous window: dropped
        lda     TACC
        ora     SBITS,y
        sta     TACC
        lda     E2ROW+P1H,x     ; its last row + 1
        clc
        adc     #1
        sta     TLAST
SD2:    iny
        bne     SD1
SELUP:  lda     #$FF            ; odd frames: from the bottom
        sta     TLAST           ; (the row of the job below)
        ldy     NCAND
SU1:    dey
        bmi     SELDONE
        ldx     SL,y
        lda     TEOP,x
        tax
        lda     E2ROW+P1H,x
        cmp     TLAST
        bcs     SU1             ; reaches the job below: dropped
        lda     TACC
        ora     SBITS,y
        sta     TACC
        lda     E2ROW,x
        sta     TLAST
        jmp     SU1
; the drawn, in top order. SL is JX: JX[y] is written only after SL[k], k >= y,
; was read.
SELDONE:
        ldy     #0              ; jobs built
        sty     TLAST           ; k
EM1:    ldx     TLAST
        cpx     NCAND
        beq     EMEND
        inc     TLAST
        lda     TACC
        and     SBITS,x
        beq     EM1
        lda     SL,x
        tax                     ; the seat
        stx     MTMP2
        lda     SEATCOL,x
        sta     JCOL,y
        lda     #P1S0&$FF       ; its shape: walking, the other frame
        sta     MTMP
        lda     BDIR,x
        and     #4
        beq     EMW
        lda     MFRAME
        and     #8
        beq     EMW
        lda     #P1S1&$FF
        sta     MTMP
EMW:    lda     TEOP,x
        tax
        lda     E2ROW,x
        sta     JROW,y
        clc                     ; JPL = shape + row - top
        adc     MTMP
        stx     MTMP
        sec
        sbc     MTMP
        sta     JPL,y
        ldx     MTMP2
        lda     BX,x
        jsr     XPIX
        sta     JX,y
        iny
        jmp     EM1
EMEND:  lda     #$FF
        sta     JROW,y
        lda     JROW
        sta     NSEAM
        lda     #P1Z&$FF        ; player 1 reads zeros until a job starts
        sta     P1PTR
        lda     #P1S0>>8
        sta     P1PTR+1
        lda     #0
        sta     JOBI            ; (TEOP[2]: last)
        rts

; XPIX -- world x (A) -> the value the positioning loops take: x*3/4 + 5. A
; tile is 12 clocks and a bomber 8, so x*3/4 + 2 is centred; the loops
; (arena.asm P0POS, SEAM1) land a player 3 clocks left of their value
; (measured on Stella and MAME: a bomber's left edge by column).
XPIX:   sta     MTMP
        lsr     a
        lsr     a
        eor     #$FF
        sec
        adc     MTMP            ; x - x/4 (carry stays set: x >= x/4)
        adc     #4              ; + 5
        rts

DSTART:
SBITS:  DB      1,2,4,8
SEATCOL: DB     $0E,$4C,$9C,$CC
DIRSH:  DB      2,4,0,4         ; up, right, down, left -> the shape pair
REFTAB: DB      0,0,0,1         ; left is the right shape mirrored

        INCLUDE "../../build/a26/ptab.inc"
        END
