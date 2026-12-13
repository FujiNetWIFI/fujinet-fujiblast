; screens.asm -- bank 5: the text screens (waiting room, round end, game over,
; connecting, link lost, the name keyboard, the room list), on the cartridge's
; 36-column kernel: 14 rows of 36.
;
; The kernel is Omegamatrix's "36 Character Kernel (redux)" (AtariAge, 2021),
; used with his permission. Its glyphs are the immediate operands of unrolled
; code, so the CARTRIDGE writes that code from the text it is sent (firmware
; vcs_k36.c) and serves it as banks K36BK0 up; this bank does his bank 0's
; set-up, jumps in through KGO, and gets the frame back at $17FD (the last
; thing in this bank). The frame layer is M.U.L.E.'s disp36.inc on this
; client's hops: a frame draws, then hops to PLAY and NET, which hand back.
;
; The arena keeps its own kernel, which draws the planes. The cartridge
; renders text for one or the other, so a text screen turns the 36 columns on
; as it is set up, and ENLEAVE turns them off before the arena. Both happen in
; BLANK frames, and only while no transaction is out: the cartridge holds
; text rows and blits until a transaction is back, and it has one row buffer
; and one blit slot. The link posts nothing meanwhile (net.asm HELD). A
; screen takes as many blank frames as its rows need: each goes on from where
; the last one stopped (MOLD), as the real cartridge takes longer a row than
; Stella's.
;
; Names, wins and the room list are written by the decoder as they arrive
; (netdec.asm, at scrpos.inc's places); the rest that changes -- the keyboard,
; the room bar, the rounds, the host, the winner, the countdown -- is redrawn
; here in the vblank, a little a frame.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "fbdefs.inc"
        INCLUDE "../../build/a26/tail.inc"
        INCLUDE "../../build/a26/scrpos.inc"

K36P1X  EQU     64              ; his P1_POSITION
K36MX   EQU     143             ; his M0_POS; the odd frame's missiles are 4 on
; A frame: 3 vsync + K36VB + K36KP (the set-up) + 199 picture + the overscan,
; whose timer (OSTIM) is the arena's and the old screens', so the link's and
; the decoder's budgets are what they were. Tuned in Stella: 262 (PAL 311).
        IF      PAL
K36VB   EQU     58
        ELSE
K36VB   EQU     27
        ENDIF
K36KP   EQU     9
SBMINV  EQU     4               ; ticks a wait for the cartridge leaves: the
                                ;   vblank (its set-up waits the timer out)
SBMINB  EQU     40              ;   a blank frame (the link's hop follows: an OPEN)
ROWMIN  EQU     14              ; ticks a row (36 stores and its wait) wants
C_KEY   EQU     $42             ; the keyboard's cursor row
C_WIN   EQU     $14             ; the winner's row
C_NAME  EQU     $1E
C_KEYS  EQU     $0E

; pool cells (this bank's own time: no hop is running)
LSTP    EQU     POOL+10         ; 2: the screen's row list
KRW     EQU     POOL+12         ; a row being redrawn; a wanted mark
KINK    EQU     POOL+13         ; the row's ink
KDIG    EQU     POOL+14         ; 3: the countdown's digits
KMIN    EQU     POOL+17         ; the ticks a wait leaves (SBMINV, SBMINB)

        ORG     $1000
SENTRY: lda     MENT
        cmp     #ENFRAME
        bne     SE0
        jmp     SFR
SE0:    cmp     #ENENTER
        bne     SE1
        lda     #SU_OFF         ; a new screen: from the start
        sta     MOLD
        bne     SEN
SE1:    cmp     #ENRESUME
        beq     SEN
        cmp     #ENLEAVE
        beq     SLV
        cmp     #ENHOLD
        beq     SHD
        jmp     SRST            ; the rest of a blank frame

; ---------------------------------------------------------------- blank frames
; A new screen: its first frames are blank, its rows are composed while the
; picture's time goes by (every frame stays 262 lines), and the link has a
; turn there too. What did not fit goes on in the next frame (ENRESUME).
SEN:    jsr     SBLANK
        jsr     SETUP
        lda     #(BKSCR<<4)|ENBLANK
        bcc     SHOP
        lda     #(BKSCR<<4)|ENREDO
        bne     SHOP
; Off to the arena: the 36 columns off, then the arena's own blank first frame.
SLV:    jsr     SBLANK
        jsr     SLEAVE
        lda     #(BKSCR<<4)|ENGONE
        bcc     SHOP
        lda     #(BKSCR<<4)|ENRELV
        bne     SHOP
; A blank frame for a WRITE too big for an overscan (the HELLO): the screen is
; kept, only its picture's time is the link's.
SHD:    jsr     SBLANK
        lda     #(BKSCR<<4)|ENBLANK
SHOP:   sta     MRET
        lda     #ENWORK
        sta     MENT
        lda     #BKNET
        jmp     MGOTO

; SBLANK -- VSYNC, the vblank, then the picture's time with VBLANK still on.
SBLANK: lda     #VBTIM
        jsr     SVSYNC
SBL1:   bit     TIMINT
        bpl     SBL1
        sta     WSYNC
        lda     #VITIM
        sta     TIM64T
        rts

; SRST -- the rest of a blank frame: the picture's time out, the overscan's
; hop, then what MENT says comes next.
SRST:   bit     TIMINT
        bpl     SRST
        sta     WSYNC
        lda     #OSTIM
        sta     TIM64T
        lda     #(BKSCR<<4)|ENFRAME
        ldx     MENT
        cpx     #ENBLANK
        beq     SRST1
        lda     NEXTAB-ENREDO,x
SRST1:  jmp     SOS2

; SVSYNC -- the overscan's end, VSYNC, then the vblank's timer: A ticks.
SVSYNC: bit     TIMINT
        bpl     SVSYNC
        sta     WSYNC
        ldx     #2
        stx     VSYNC
        sta     WSYNC
        sta     WSYNC
        sta     WSYNC
        ldx     #0
        stx     VSYNC
        ldx     #2
        stx     VBLANK
        sta     TIM64T
        inc     MFRAME
        rts

; ---------------------------------------------------------------- one frame
SFR:    lda     #K36VB
        jsr     SVSYNC
        jsr     SVBL            ; the screen's own redraws

; His VBLANK set-up, in the time the mark keeps: P1, then the missiles by
; parity, then the motions every kernel line's HMOVE applies. Four lines.
; The carry KPOS leaves is part of his sum.
SF1:    bit     TIMINT
        bpl     SF1
        lda     #K36KP
        sta     TIM64T
        lda     #K36P1X
        ldx     #1
        jsr     KPOS
        lda     K36PAR
        eor     #4
        and     #4
        sta     K36PAR
        adc     #K36MX-1
        tay
        inx
        jsr     KPOS            ; M0
        tya
        inx
        jsr     KPOS            ; M1
        sta     WSYNC
        sta     HMOVE
        lda     #$60            ; HMP0: LEFT74_14
        sta     HMP0
        lda     #$C0            ; HMM0, HMM1: LEFT74_4
        sta     HMM0
        sta     HMM1
        asl     a               ; HMP1: RIGHT_8
        sta     HMP1
SF2:    bit     TIMINT
        bpl     SF2
        sta     WSYNC
        lda     #0
        sta     VBLANK

; The picture. S is the kernel's: its PHA/PHP clear the missiles through it,
; and both frames' first push is ENAM1's. Nothing here returns through the
; stack: DLBACK starts it again, as a bank switch does.
        sta     WSYNC
        ldx     #ENAM1
        txs
        lda     #K36BK0
        ldy     K36PAR
        beq     SF3
        lda     #K36BK0+K36NBK
SF3:    jmp     KGO             ; the kernel comes back at $17FD

; DLBACK -- the bottom edge, into the overscan, and its hop. The timer is
; armed at the cycle the arena's and the old text kernel's were: boot's
; restart (BPOLL) waits it out with a few cycles more than SVSYNC does, and
; armed later its WSYNC fell a line late (a 263-line frame).
DLBACK: sta     WSYNC
        lda     #2
        sta     VBLANK
        lda     #OSTIM
        sta     TIM64T
        lda     #0
        sta     COLUBK
        ldx     #$FF
        txs
SOS:    lda     #(BKSCR<<4)|ENFRAME
SOS2:   sta     MRET
        lda     #ENWORK
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO

; ---------------- KPOS: put object X (1 P1, 2 M0, 3 M1) at pixel A ----------------
; His Positioning. The divide loop must not cross a page, and the HMxx store
; must be the absolute,X form for its fifth cycle.
        IF      ((*+3)&$FF)>=$FC
        DS      4
        ENDIF
KPOS:   sec
        sta     WSYNC
KPOS1:  sbc     #15
        bcs     KPOS1
        IF      (KPOS1>>8)<>((KPOS1+3)>>8)
        ERROR   "KPOS's divide loop crosses a page"
        ENDIF
        eor     #7
        asl     a
        asl     a
        asl     a
        asl     a
        DB      $9D,HMP0,$00    ; sta HMP0,x, absolute
        sta     RESP0,x
        rts

; ---------------------------------------------------------------- set-up
; SETUP -- MSCR is the new screen: the kernel on and blank, then its rows, as
; far as this frame goes. MOLD is how far: SU_OFF, SU_ON, then the offset of
; the next row in the screen's list. Carry set: not done (the next frame goes
; on).
SU_OFF  EQU     $FE             ; the 36 columns to turn off,
SU_ON   EQU     $FD             ;   then on (mkscr.py keeps a list shorter)
SETUP:  lda     #SBMINB
        sta     KMIN
        lda     #ROWMIN+SBMINB  ; the link idle, with time left for a row
        jsr     LWAIT
        bcs     SU0
        jsr     DINIT
        lda     MOLD            ; off and on again: on starts it blank, whatever
        cmp     #SU_OFF         ;   screen (or console RESET) came before
        bne     SUA
        lda     #0
        jsr     K36SET
        bcs     SU0
        lda     #SU_ON
        sta     MOLD
SUA:    lda     MOLD
        cmp     #SU_ON
        bne     SU0A
        lda     #1
        jsr     K36SET
        bcs     SU0
        lda     #0
        sta     MOLD
SU0A:   ldx     MSCR
        lda     SCRL-1,x
        clc
        adc     MOLD
        sta     LSTP
        lda     SCRH-1,x
        adc     #0
        sta     LSTP+1
        bne     SU1             ; (always: the lists are in this bank)
SU0:    rts
SU1:    ldy     #0
        lda     (LSTP),y        ; the row ($FF: no more)
        bmi     SU8
        pha
        jsr     TLEFT
        cmp     #ROWMIN+SBMINB
        pla
        bcc     SU9             ; (carry clear: not enough time is a failure)
        jsr     FNROWA
        iny
        lda     (LSTP),y        ; its column
        beq     SU2
        jsr     FNSPC
SU2:    iny
        lda     (LSTP),y        ; its ink (bit 7: a seat's)
        bpl     SU3
        and     #3
        tax
        lda     SEATCOL,x
SU3:    sta     KINK
SU4:    iny
        lda     (LSTP),y
        beq     SU5
        sta     FNRSEL+FH_TCHR
        bne     SU4
SU5:    iny                     ; the next row's entry
        tya
        clc
        adc     LSTP
        sta     LSTP
        bcc     SU6
        inc     LSTP+1
SU6:    lda     KINK
        jsr     ENDROW          ; (keeps Y: the row's length in the list)
        bcs     SU0
        tya                     ; drawn: the next frame starts after it
        clc
        adc     MOLD
        sta     MOLD
        jmp     SU1
SU8:    lda     #$FF            ; nothing drawn yet
        sta     MOLD
        sta     MSHOW
        ldx     MSCR
        cpx     #SC_NAME
        bne     SU8A
        lda     #KR_NAME|$0F    ; the keyboard: every row, the cursor on A
        sta     MSHOW
        lda     #0
        sta     MSEL
SU8A:   cpx     #SC_ROUND       ; the countdown: none drawn (MSHOW is the
        beq     SU8B            ;   decoder's value, MSEL the one drawn)
        cpx     #SC_OVER
        bne     SU8C
SU8B:   sta     MSEL
SU8C:   lda     LFLAGS          ; the screen is ready for the names: ask for
        and     #LF_GOT         ;   the whole state again (what came before
        beq     SU8D            ;   it went to the last screen)
        lda     LFLAGS
        ora     #LF_RESYNC
        sta     LFLAGS
SU8D:   clc
        rts
SU9:    sec
        rts

; SLEAVE -- the 36 columns off, and the TIA as the arena's kernel and the
; planes' text rows want it. Carry set: the cartridge was busy.
SLEAVE: lda     #SBMINB
        sta     KMIN
        lda     #40
        jsr     LWAIT
        bcs     SL9
        lda     #0
        jsr     K36SET
        bcs     SL9
        lda     #0
        sta     ENAM0
        sta     ENAM1
        sta     PF0
        sta     PF1
        sta     PF2
        sta     COLUBK
        sta     GRP0
        sta     GRP1
        sta     HMCLR
        clc
SL9:    rts

; DINIT -- the TIA set-up every frame of the kernel shares: three close
; copies of each player, no vertical delay, and PF0 as a black border down
; both edges -- over the left one, where the kernel's HMOVE on every line
; combs. The arena's kernel leaves its own registers set, so everything it
; touches is put back here.
DINIT:  lda     #0
        sta     VDELP0
        sta     VDELP1
        sta     GRP0
        sta     GRP1
        sta     PF1
        sta     PF2
        sta     COLUPF
        sta     COLUBK
        sta     ENAM0
        sta     ENAM1
        sta     ENABL
        sta     RESMP0
        sta     RESMP1
        sta     REFP0
        sta     REFP1
        sta     HMCLR
        lda     #$30
        sta     PF0
        lda     #$03
        sta     NUSIZ0
        sta     NUSIZ1
        lda     #$05            ; ball 1 clock, playfield in front, reflected
        sta     CTRLPF
        rts

; ---------------------------------------------------------------- the cart
; TLEFT -- A = the timer's ticks left; 0 once it has run out. The latch is
; tested first: INTIM read after the underflow clears it.
TLEFT:  bit     TIMINT
        bmi     TL0
        lda     INTIM
        cmp     #$F0            ; underflowed between the BIT and the read:
        bcc     TL9             ;   put the latch back
        lda     #1
        sta     TIM64T
TL0:    lda     #0
TL9:    rts

; LFREE -- Z set: no transaction is out, so the cartridge takes a row or a
; blit now (it holds them while one is out).
LFREE:  lda     LREQ
        beq     LF9
        cmp     #$FF            ; held: no name yet
        beq     LF9
        lda     FNACKS
        cmp     FNSEQ
LF9:    rts

; LWAIT -- wait for LFREE while the timer has more than A ticks. Carry clear:
; free.  ENDROW, SBLIT: their waits leave KMIN ticks.
LWAIT:  sta     MTMP2
LW1:    jsr     LFREE
        beq     LW8
        jsr     TLEFT
        cmp     MTMP2
        bcs     LW1
        sec                     ; not in time
        rts
LW8:    clc
        rts

; ENDROW -- render the row being composed in ink A, then wait for the
; cartridge to take it (FNBTXG's bit 7 flips): it has one row buffer. Carry
; clear: taken.
ENDROW: ldx     FNBTXG
        stx     MTMP
        sta     FNRSEL+FH_TEND
        IFDEF   CARTLAG
        lda     #CARTLAG
        jsr     CLAG
        ENDIF
ER1:    lda     FNBTXG
        eor     MTMP
        bmi     ER8
        jsr     TLEFT
        cmp     KMIN
        bcs     ER1
        sec                     ; not in time
        rts
ER8:    clc
        rts

; SBLIT -- one blit: A = source high, X = source low, Y = the transform,
; CBD/CBD+1 the destination, CBC the count; then wait for it to land (FNBGEN
; moves: one slot, no queue). Carry clear: it landed.
SBLIT:  sta     FNRSEL+FH_BSH
        stx     FNRSEL+FH_BSL
        lda     CBD
        sta     FNRSEL+FH_BDL
        lda     CBD+1
        sta     FNRSEL+FH_BDH
        lda     CBC
        sta     FNRSEL+FH_BCNT
        lda     FNBGEN
        sta     MTMP
        sty     FNRSEL+FH_BGO
        IFDEF   CARTLAG
        lda     #CARTLAG
        jsr     CLAG
        cpy     #FB_K36
        bne     SB0
        lda     #CARTINIT
        jsr     CLAG
SB0:
        ENDIF
SB1:    lda     FNBGEN
        cmp     MTMP
        bne     SB8
        jsr     TLEFT
        cmp     KMIN
        bcs     SB1
        sec                     ; not in time
        rts
SB8:    clc
        rts

        IFDEF   CARTLAG
; CLAG -- rig only (build.sh CARTLAG): about A ticks before looking for the
; cartridge's answer, the time the real one's core0 takes (A >= 1). Keeps
; X, Y.
CLAG:   sta     MTMP2
CLG1:   lda     #8
CLG2:   sec
        sbc     #1
        bne     CLG2
        dec     MTMP2
        bne     CLG1
        rts
        ENDIF

; K36SET -- FB_K36 with source low A: 1 on, 0 off; no band.
K36SET: tax
        lda     #0
        sta     CBD
        sta     CBD+1
        sta     CBC
        lda     #$FF            ; no band row
        ldy     #FB_K36
        jmp     SBLIT

; KBG -- row X's background = A.
KBG:    sta     CBC
        stx     CBD
        lda     #0
        sta     CBD+1
        tax
        ldy     #FB_K36BG
        jmp     SBLIT

; SCELL -- character A at row X, column Y.
SCELL:  pha
        tya
        clc
        adc     T36L,x
        sta     CBD
        lda     T36H,x
        adc     #0
        sta     CBD+1
        lda     #0
        sta     CBC
        pla
        tax
        lda     #0
        ldy     #FB_TCELL
        jmp     SBLIT

; ---------------------------------------------------------------- the vblank
; SVBL -- the screen's own redraws, while no transaction is out (a cell sent
; then would wait in the cartridge's one slot). Each does a little and marks
; what it finished, so one the time ran out on is done again next frame.
SVBL:   lda     #SBMINV
        sta     KMIN
        jsr     LFREE
        bne     SV9
        lda     MSCR
        cmp     #SC_NAME
        bne     SV1
        jmp     KVBL
SV1:    cmp     #SC_ROOMS
        bne     SV2
        jmp     RVBL
SV2:    cmp     #SC_WAIT
        bne     SV3
        jmp     WVBL
SV3:    cmp     #SC_ROUND
        beq     SV4
        cmp     #SC_OVER
        bne     SV9
SV4:    jmp     VVBL
SV9:    rts

; WVBL -- the waiting room: the rounds when they change, "HOST" on the host's
; row (MOLD: the seat it is drawn on).
WVBL:   lda     ROUNDS
        cmp     MSHOW
        beq     WV1
        clc
        adc     #'0'
        ldx     #ROUNDR
        ldy     #ROUNDC
        jsr     SCELL
        bcs     SV9
        lda     ROUNDS
        sta     MSHOW
        rts
WV1:    ldx     #$FF            ; the seat that should say HOST
        lda     HOST
        cmp     #4
        bcs     WV2
        tax
WV2:    cpx     MOLD
        beq     SV9
        stx     KRW
        lda     MOLD            ; off the old row first
        cmp     #4
        bcs     WV3
        ldy     #4              ; (spaces)
        jsr     WHOST
        bcs     SV9
        lda     #$FF
        sta     MOLD
WV3:    lda     KRW
        cmp     #4
        bcs     WV4
        ldy     #0
        jsr     WHOST
        bcs     SV9
WV4:    lda     KRW
        sta     MOLD
        rts
; WHOST -- seat A's row, at HOSTC: the 4 characters from HOSTW+Y.
WHOST:  asl     a
        adc     #SEATR0
        sta     KINK            ; (the row)
        lda     #HOSTC
        sta     KDIG
        lda     #4
        sta     KDIG+1
WH1:    sty     KDIG+2
        lda     HOSTW,y
        ldx     KINK
        ldy     KDIG
        jsr     SCELL
        bcs     WH9
        inc     KDIG
        ldy     KDIG+2
        iny
        dec     KDIG+1
        bne     WH1
WH9:    rts

; VVBL -- round over / game over: the winner's row lit (MOLD: the seat lit),
; then the countdown (MSHOW: the decoder's value; MSEL: the one drawn).
VVBL:   ldx     #$FF
        lda     PHASE
        cmp     #PH_ROUNDEND
        bcc     VV1
        lda     RESULT
        cmp     #4
        bcs     VV1
        tax
VV1:    cpx     MOLD
        beq     VV4
        stx     KRW
        lda     MOLD
        cmp     #4
        bcs     VV2
        asl     a
        adc     #SEATR0
        tax
        lda     #0
        jsr     KBG
        bcs     VV9
        lda     #$FF
        sta     MOLD
VV2:    lda     KRW
        cmp     #4
        bcs     VV3
        asl     a
        adc     #SEATR0
        tax
        lda     #C_WIN
        jsr     KBG
        bcs     VV9
VV3:    lda     KRW
        sta     MOLD
VV9:    rts
VV4:    lda     MSHOW           ; the countdown: three digits
        cmp     MSEL
        beq     VV9
        ldx     #'0'-1
VV5:    inx
        sec
        sbc     #100
        bcs     VV5
        adc     #100
        stx     KDIG
        ldx     #'0'-1
VV6:    inx
        sec
        sbc     #10
        bcs     VV6
        adc     #10+'0'
        stx     KDIG+1
        sta     KDIG+2
        lda     #0
        sta     KRW
VV7:    lda     KRW
        clc
        adc     #TIMERC
        tay
        ldx     KRW
        lda     KDIG,x
        ldx     #TIMERR
        jsr     SCELL
        bcs     VV9
        inc     KRW
        lda     KRW
        cmp     #3
        bne     VV7
        lda     MSHOW
        sta     MSEL
        rts

; RVBL -- the room list: the cartridge's bar on the cursor's row, by a '>' in
; column 0 (MOLD: the row index it is on). The decoder writes the same '>'
; when it draws the cursor's record.
RVBL:   ldx     #$FF
        lda     MSHOW           ; how many rooms ($FF: not known yet)
        cmp     #$FF
        beq     RV1
        lda     MSEL
        cmp     MSHOW
        bcs     RV1
        cmp     #ROOMN
        bcs     RV1
        tax
RV1:    cpx     MOLD
        beq     RV9
        stx     KRW
        lda     MOLD
        cmp     #ROOMN
        bcs     RV2
        adc     #ROOMR0
        tax
        lda     #' '
        ldy     #0
        jsr     SCELL
        bcs     RV9
        lda     #$FF
        sta     MOLD
RV2:    lda     KRW
        cmp     #ROOMN
        bcs     RV3
        adc     #ROOMR0
        tax
        lda     #'>'
        ldy     #0
        jsr     SCELL
        bcs     RV9
RV3:    lda     KRW
        sta     MOLD
RV9:    rts

; KVBL -- the keyboard: the rows play.asm's KEYS marked in MSHOW, one a frame
; (a row is most of the vblank).
KVBL:   lda     MSHOW
        and     #KR_NAME
        beq     KV1
        jsr     KNAME
        bcs     KV9
        lda     #(~KR_NAME)&$FF
        and     MSHOW
        sta     MSHOW
        rts
KV1:    ldx     #0
KV2:    lda     MSHOW
        and     KRBIT,x
        bne     KV3
        inx
        cpx     #4
        bne     KV2
KV9:    rts
KV3:    stx     KRW
        jsr     KROW
        bcs     KV9
        ldx     KRW
        lda     KRBIT,x
        eor     #$FF
        and     MSHOW
        sta     MSHOW
        rts

; KNAME -- the name so far, a '-' a letter still to come.
KNAME:  lda     #KNAMER
        jsr     FNROWA
        lda     #KNAMEC
        jsr     FNSPC
        ldx     #0
KN1:    lda     NAME,x
        bne     KN2
        lda     #'-'
KN2:    sta     FNRSEL+FH_TCHR
        inx
        cpx     #8
        bne     KN1
        lda     #C_NAME
        jmp     ENDROW

; KROW -- key row KRW (0-2 the grid, 3 OK and DEL): its keys, the cursor's
; in brackets, and the row red when the cursor is on it. Carry clear: drawn.
KROW:   lda     MSEL
        ldy     #0
KR0:    cmp     #KGRIDW
        bcc     KR0A
        sbc     #KGRIDW
        iny
        cpy     #3
        bne     KR0
KR0A:   tya                     ; the cursor's row
        ldy     #0              ; (black)
        cmp     KRW
        bne     KR1
        ldy     #C_KEY
KR1:    lda     KRW
        asl     a
        adc     #KROWR0
        tax
        stx     KINK
        tya
        jsr     KBG
        bcs     KR9
        jsr     TLEFT
        cmp     #ROWMIN
        bcc     KR9
        lda     KINK
        jsr     FNROWA
        lda     KRW
        cmp     #3
        beq     KROK
        asl     a               ; the row's first key: row * 12
        asl     a
        sta     MTMP
        asl     a
        adc     MTMP
        tax
        ldy     #KGRIDW
KR2:    jsr     KOPEN
        lda     KCHARS,x
        sta     FNRSEL+FH_TCHR
        jsr     KSHUT
        inx
        dey
        bne     KR2
        lda     #C_KEYS
        jmp     ENDROW
KROK:   lda     #12
        jsr     FNSPC
        ldx     #KOK
        jsr     KOPEN
        lda     #'O'
        sta     FNRSEL+FH_TCHR
        lda     #'K'
        sta     FNRSEL+FH_TCHR
        jsr     KSHUT
        lda     #4
        jsr     FNSPC
        ldx     #KDEL
        jsr     KOPEN
        lda     #'D'
        sta     FNRSEL+FH_TCHR
        lda     #'E'
        sta     FNRSEL+FH_TCHR
        lda     #'L'
        sta     FNRSEL+FH_TCHR
        jsr     KSHUT
        lda     #C_KEYS
        jmp     ENDROW
KR9:    sec
        rts

; KOPEN / KSHUT -- '[' / ']' if key X is the cursor's, else ' '. Keep X, Y.
KOPEN:  lda     #'['
        bne     KSH1
KSHUT:  lda     #']'
KSH1:   cpx     MSEL
        beq     KSH2
        lda     #' '
KSH2:   sta     FNRSEL+FH_TCHR
        rts

DSTART:
NEXTAB: DB      (BKSCR<<4)|ENRESUME,(BKSCR<<4)|ENLEAVE,(BKARENA<<4)|ENENTER
HOSTW:  DB      "HOST    "
KRBIT:  DB      1,2,4,8
SEATCOL: DB     $0E,$4C,$9C,$CC
KCHARS: DB      "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
T36L:   DB      0,36,72,108,144,180,216,252,288&$FF,324&$FF,360&$FF,396&$FF,432&$FF,468&$FF
T36H:   DB      0,0,0,0,0,0,0,0,1,1,1,1,1,1
        INCLUDE "../../build/a26/scr.inc"

; the kernel's way back into this bank: its last bank selects this one back
; from $17FA, so the next fetch is $17FD of this bank
        IF      * > K36BACK
        ERROR   "the bank runs into $17FD, where the kernel comes back"
        ENDIF
        ORG     K36BACK
        jmp     DLBACK
        END
