; compose.asm -- bank 2: turn the map's dirty rows into playfield table bytes
; in the cartridge's planes. No firmware change: the bytes are streamed into
; path buffer PB_COMP (one store each, no poll) and PATHPOKE blits land them.
;
; A row is composed in UNITS small enough for what a vblank or an overscan
; has left: the prelude (pick the row, its odd-entry colour), one unit for
; each of the six playfield registers (its 6 entries appended to PB_COMP), and
; the COMMIT (six PATHPOKEs, then the colour POKE). Nothing reaches the planes
; before the commit, and the commit runs only between pictures, so the kernel
; never shows half a row. Every row uses one art set (the walls are always on
; the even entries), so the colour is the only thing a row's contents decide.
;
; The arena hops here twice a frame: in the vblank (MRET = the jobs bank,
; which must still fit before the picture) and at the end of the overscan
; (MRET = the arena's next frame).
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "fbdefs.inc"
        INCLUDE "../../build/a26/tail.inc"

; Timer ticks (64 cycles) a unit may take at most (tools/a26sim/units.lua
; measures them live: the worst prelude 899 cycles, register 720, commit 433
; with one register and 104 more a register), and what must still fit after
; it: WLOOP's next look (~150 cycles) and then, in the vblank, the jobs bank
; (1109), TXTPOS (up to 3 lines) and the hops; before the decoder (ENCPRE),
; the decode bank's look and the way home; after it, the way home to FSTART.
UC_PRE  EQU     15
UC_REG  EQU     13
UC_C0   EQU     6               ; the commit: 6, and 2 a register it lands
RES_V   EQU     25
RES_O   EQU     4
RES_P   EQU     6
ZLEN    EQU     120-PFB         ; AINIT zeroes plane bytes PFB..119
RCB     EQU     FNTEXT+$80+109  ; the row colours, as the kernel reads them

        ORG     $1000
CENTRY: lda     MENT
        cmp     #ENARENA
        bne     WLOOP
        jmp     AINIT
; The arena enters three times a frame: the vblank (MRET = the jobs bank),
; the overscan before the decoder (ENCPRE: one unit at most) and after it.
WLOOP:  lda     CROW            ; nothing to do (no row started, none dirty):
        cmp     #$FF            ;   out at once
        bne     WL0
        lda     DIRTYL
        ora     DIRTYH
        beq     WDONE
WL0:    bit     TIMINT          ; past zero INTIM free-runs: the latch first
        bmi     WDONE
        lda     INTIM
        cmp     #$F0            ; underflowed between the BIT and the read (a
                                ;   blank frame's timer holds up to 227)
        bcs     WLATCH
        sta     MTMP            ; ticks left
        jsr     UCOST           ; what the next unit may cost, and after it:
        clc
        ldy     MENT
        cpy     #ENCPRE
        bne     WL1
        adc     #RES_P
        jmp     WL2
WL1:    ldy     MRET
        cpy     #(BKJOBS<<4)|ENWORK
        bne     WL1A
        adc     #RES_V
        jmp     WL2
WL1A:   adc     #RES_O
WL2:    cmp     MTMP
        beq     WL3
        bcs     WDONE           ; it might not fit
WL3:    jsr     UNIT
        bcs     WDONE           ; nothing to do
        lda     MENT
        cmp     #ENCPRE
        bne     WLOOP           ; (before the decoder: one unit)
        jmp     WDONE
WLATCH: lda     #1              ; the read cleared the latch: put it back
        sta     TIM64T
WDONE:  lda     MENT
        cmp     #ENCPRE
        bne     WD1
        lda     #ENWORK         ; on to the decoder, which comes back here
        sta     MENT
        lda     #BKDEC
        jmp     MGOTO
WD1:    lda     MRET
        and     #$0F
        sta     MENT
        lda     MRET
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jmp     MGOTO

; UCOST -- A = the ticks the next unit may take.
UCOST:  lda     CROW
        cmp     #$FF
        bne     UCS1
        lda     #UC_PRE
        rts
UCS1:   lda     CREG
        cmp     #6
        bcs     UCS2
        lda     #UC_REG
        rts
UCS2:   lda     CMASK           ; the commit: by the registers it lands
        ldx     #UC_C0
        ldy     #6
UCS3:   lsr     a
        bcc     UCS4
        inx
        inx
UCS4:   dey
        bne     UCS3
        txa
        rts

; UNIT -- one unit of work. Carry set: nothing to do.
UNIT:   lda     CROW
        cmp     #$FF
        bne     UGO
; pick the lowest dirty row
        ldx     #0
PK1:    cpx     #8
        bcs     PKH
        lda     DIRTYL
        and     BITS,x
        bne     PKF
        beq     PKN
PKH:    lda     DIRTYH
        and     BITS-8,x
        bne     PKF
PKN:    inx
        cpx     #ROWS
        bne     PK1
        sec
        rts
PKF:    cpx     #8              ; clear its bit now: a change that lands while
        bcs     PKFH            ; the row composes marks it again
        lda     DIRTYL
        eor     BITS,x
        sta     DIRTYL
        jmp     PKG
PKFH:   lda     DIRTYH
        eor     BITS-8,x
        sta     DIRTYH
PKG:    stx     CROW
        jmp     PRELUDE
UGO:    lda     CREG            ; the next register in the row's mask, or the commit
        cmp     #6
        bcc     REGUNIT
        jmp     COMMIT

; NEXTREG -- CREG on to the next register in CMASK (6: none left, the commit).
NEXTREG:
        lda     CREG
NR1:    cmp     #6
        bcs     NR2
        tax
        lda     CMASK
        and     BITS,x
        bne     NR2
        inc     CREG
        lda     CREG
        jmp     NR1
NR2:    clc
        rts

; CRSET -- CRPTR = row CROW's map bytes (in the planes).
CRSET:  ldx     CROW
        lda     MROWL,x
        sta     CRPTR
        lda     MROWH,x
        sta     CRPTR+1
        rts

; ---- the prelude: the row's registers to redo (its mask, taken and cleared:
; a change from here on marks them again), its colour; the buffer emptied ----
PRELUDE:
        ldx     CROW
        lda     RMASK,x
        sta     CMASK
        beq     PR1
        txa
        clc
        adc     #RMASKB
        sta     CBD
        lda     #0
        sta     CBD+1
        ldx     #0
        ldy     #FB_POKE        ; (A = 0: clear it)
        jsr     FBLIT
PR1:    jsr     CRSET
        lda     #0
        sta     CMAXC
        ldy     #COLS-1
PL1:    lda     (CRPTR),y
        tax
        lda     KCLASS,x
        cmp     CMAXC
        bcc     PL2
        sta     CMAXC
PL2:    dey
        bpl     PL1
        ldx     CMAXC           ; flames, then bombs, then power-ups
        lda     CBTAB,x
        sta     CCOL
        lda     #PB_COMP
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        lda     #0
        sta     CREG
        jmp     NEXTREG

; ---- one register of the row: its 6 entries onto PB_COMP ----
REGUNIT:
        jsr     CRSET
        lda     #PB_COMP        ; (the decoder selects its own between units)
        sta     FNRSEL+FH_PATHO
        ldx     #ENTS-1
        lda     #0
RZ:     sta     RACC,x
        dex
        bpl     RZ
        ldx     CREG
        lda     RHEAD,x
        sta     CJ
        lda     RCOUNT,x
        sta     CJN
        lda     #(ART>>8)
        sta     CARTP+1
        lda     #(CTAB>>8)
        sta     CTP+1
JL:     ldx     CJ
        ldy     LCOL,x          ; the tile's column
        lda     (CRPTR),y       ; its kind
        beq     JNEXT           ; floor: nothing to add
        tax
        lda     K6,x            ; art offset = kind*6
        sta     CARTP
        lda     CJ
        asl     a
        asl     a
        asl     a
        sta     CTP             ; 8 contribution bytes a tile
        lda     KCLASS,x        ; a wall: the even entries; the rest: the odd
        cmp     #2
        bcs     JLO
        jmp     JLE
        INCLUDE "jloop.inc"
JNEXT:  inc     CJ
        dec     CJN
        bne     JL
        ldx     #0
EM:     lda     RACC,x
        sta     FNRSEL+FH_PATHC
        inx
        cpx     #ENTS
        bne     EM
        inc     CREG
        jmp     NEXTREG

; ---- the commit: the mask's registers' entries -> their planes, bytes PFB +
; 6*row (PB_COMP holds them in register order, 6 each); then the colour ->
; plane 1, byte 109+row, if it changed. A blit that never landed: all again.
COMMIT: lda     #PB_COMP
        sta     FNRSEL+FH_PATHO
        lda     #0
        sta     CJ              ; the next source: 7 a changed register
        lda     CROW
        asl     a
        sta     MTMP2
        asl     a
        adc     MTMP2           ; row*6 (carry clear: < 128)
        adc     #PFB
        sta     CBD             ; (< 128)
        lda     #ENTS
        sta     CBC
        lda     #0
        sta     MTMP2           ; the register
CM1:    ldx     MTMP2
        lda     CMASK
        and     BITS,x
        beq     CM3
        txa
        lsr     a
        sta     CBD+1           ; reg>>1 pages of 256
        lda     CBD
        and     #$7F
        bcc     CM2
        ora     #$80            ; an odd register: +128
CM2:    sta     CBD
        lda     CJ
        ldx     #0
        ldy     #FB_PPOKE
        jsr     FBLIT
        bcs     CMR
        lda     CJ
        clc
        adc     #ENTS
        sta     CJ
CM3:    inc     MTMP2
        lda     MTMP2
        cmp     #6
        bne     CM1
        ldx     CROW
        lda     CCOL
        cmp     RCB,x
        beq     CM4
        txa
        clc
        adc     #$80+109        ; plane 1 (109+row < 128: no carry)
        sta     CBD
        lda     #0
        sta     CBD+1
        lda     CCOL
        ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
        bcs     CMR
CM4:    lda     #$FF            ; the row is done
        sta     CROW
CMR:    clc
        rts

        INCLUDE "blit.inc"

; AINIT -- the arena was just entered (the screens bank turned the 36-column
; kernel off first, so text goes to the planes again). Zero the playfield
; tables, the map rows and the row colours (plane bytes PFB..119, all six
; planes: a state sends no floor tiles, and zero is floor), render the HUD
; and status rows, then ask for the whole state: rows are composed as it
; fills them, and nothing sent before now reached these planes.
AINIT:  lda     #$FF
        sta     CROW
        lda     #0
        sta     DIRTYL
        sta     DIRTYH
        lda     #PB_COMP
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        ldx     #ZLEN
        lda     #0
AI1:    sta     FNRSEL+FH_PATHC
        dex
        bne     AI1
        stx     MTMP2           ; the plane
AI2:    lda     MTMP2
        lsr     a
        sta     CBD+1
        lda     #PFB
        bcc     AI3
        ora     #$80
AI3:    sta     CBD
        lda     #ZLEN
        sta     CBC
        lda     #0
        tax
        ldy     #FB_PPOKE
        jsr     FBLIT
        inc     MTMP2
        lda     MTMP2
        cmp     #6
        bne     AI2
        lda     #0
        jsr     FNROWA
        ldx     #0
AI4:    lda     HUDS,x
        beq     AI5
        jsr     FNCHR
        inx
        bne     AI4
AI5:    lda     FNBTXG          ; the cartridge has one row buffer: wait for it
        sta     MTMP            ;   to take this row before the next
        lda     #0
        sta     FNRSEL+FH_TEND
        tax
AI5A:   lda     FNBTXG
        eor     MTMP
        bmi     AI5B
        dex
        bne     AI5A
AI5B:   lda     #20
        jsr     FNROWA
        ldx     #0
AI6:    lda     STAS,x
        beq     AI7
        jsr     FNCHR
        inx
        bne     AI6
AI7:    lda     #0
        sta     FNRSEL+FH_TEND
        lda     LFLAGS          ; ready for the map: ask for it all again
        and     #LF_GOT
        beq     AI8
        lda     LFLAGS
        ora     #LF_RESYNC
        sta     LFLAGS
AI8:    jmp     WDONE

DSTART:
HUDS:   DB      "000  0 0 0 0",0
STAS:   DB      "FUJIBLAST",0
BITS:   DB      1,2,4,8,16,32,64,128,1,2,4

        INCLUDE "../../build/a26/art.inc"
        END
