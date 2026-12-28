;
; engine.s -- the IIgs's picture: the 65816 in its native mode, in bank 1
; beside the screen it draws. (The C is in bank 0, in emulation mode; it
; calls with gs_call, gslow.s, and what it hands over is on the direct
; page, gs.inc.)
;
; The screen is bank 1's $2000-$9FFF; the hardware copies every write to
; bank $E1, which is what shows, unless the shadow is off. So bank 1 is a
; second copy of the picture to work in: where a sprite is, things are put
; together there with the shadow off, and the finished boxes are then
; stored over themselves with it on. Nothing on the screen is ever erased
; and redrawn. What touches no sprite is drawn with the shadow on, once.
;
; A sprite is drawn over what it covers, which is kept and put back before
; anything under it changes ("lifted"). A bomber's pictures in its seat's
; colours are made as they are first wanted, and stay in the language card's
; bank 1 half until the room is needed: a word is then a mask, a colour and
; a store.
;
; A pixel is four bits, the left of a byte's two high. The art is
; tools/mkgfx_shr.py's: the bombers here in bank 1, in codes that a seat's
; table makes colours; the tiles, the palettes in bank 0.
;
        .setcpu "65816"
        .include "gs.inc"

        .import gs_unders
        .import shr_sprites, shr_sprites_odd, shr_big, shr_colours, shr_masks, shr_font
        .import shr_tilep, shr_tile8p, shr_pals, shr_lines, shr_backs, shr_fire, shr_styles, shr_inv

        .segment "B1CODE"
        .a16
        .i16

; native mode, 16-bit registers; the direct page GDP, the data bank 1; X
; the call. It must be the segment's first.
entry:  jsr     (calls,x)
        rtl
calls:  .addr   init, begin, show, fill, put, putkey, char, tile
        .addr   bomb, anim, fire, render

SMALL_W = 10                    ; bytes across a bomber's box, and a cheer's
BIG_W   = 18
MAXD    = 16
LCARD   = $D000                 ; bank 1's
MADE    = SMALL_W*16*2          ; a picture: its colours, then its mask
MADES   = 36                    ; that many; after them,
made_at = LCARD+MADES*MADE      ; a seat's frame at an even or odd pixel: where it is, or 0
N_MADE  = 256
made_what = made_at+N_MADE*2    ; which each is (2 more, 0 none)
UNDERS  = 256                   ; what a bomber covers has a page (gfx.c's gs_under)

.macro  A8
        sep     #$20
        .a8
.endmacro
.macro  A16
        rep     #$20
        .a16
.endmacro
.macro  SHADOW which            ; the shadow on (SHON) or off (SHOFF)
        A8
        lda     which
        sta     f:$00C035
        A16
.endmacro

; A = a line's address, from its number
rowad:  sta     T0
        asl
        asl
        clc
        adc     T0              ; 5
        asl
        asl
        asl
        asl
        asl                     ; 160
        clc
        adc     #SCREEN
        rts

; a blank that began meanwhile is counted (keeps X, Y)
vpoll:  A8
        lda     f:$00C046
        and     #$08
        beq     :+
        sta     f:$00C047
        inc     VBLS
:       A16
        rts

; ---- start-up --------------------------------------------------------------
init:   stz     SHOWING
        stz     LIFTED
        stz     NDIRTY
        stz     PHASE
        stz     VBLS
        ldx     #6
:       stz     W_ON,x
        stz     S_ON,x
        dex
        dex
        bpl     :-
        jsr     lcard           ; nothing made yet
        ldx     #N_MADE*2-2
:       stz     made_at,x
        dex
        dex
        bpl     :-
        ldx     #MADES*2-2
:       stz     made_what,x
        dex
        dex
        bpl     :-
        stz     made_next
        A8
        lda     f:$00C035
        and     #$F7
        sta     SHON
        ora     #$08
        sta     SHOFF
        A16
        rts

; the language card can be written (it is read already: the C has code there)
lcard:  A8
        lda     f:$00C083
        lda     f:$00C083
        A16
        rts

; ---- a new screen, out of sight: its backdrop --------------------------------
begin:  stz     SHOWING
        stz     LIFTED
        stz     NDIRTY
        ldx     #6
:       stz     S_ON,x
        dex
        dex
        bpl     :-
        SHADOW  SHOFF
        lda     SET             ; its lines' backdrop, a word each
        jsr     x200
        tax
        ldy     #0
:       lda     f:shr_backs,x
        and     #$FF
        sta     T0
        xba
        ora     T0
        sta     backw,y
        inx
        iny
        iny
        cpy     #400
        bne     :-
        stz     AX
        stz     AY
        lda     #LINE_B
        sta     AW
        lda     #200
        sta     AH
        jmp     fill1

; A * 200
x200:   asl
        asl
        asl
        sta     T0              ; 8
        asl
        asl
        asl
        sta     T1              ; 64
        asl
        clc
        adc     T1
        adc     T0
        rts

; ---- and into sight ------------------------------------------------------------
; The colours go black, the picture out, the lines' palettes and the colours
; on.
show:   SHADOW  SHON
        lda     #0
        ldx     #$1FE
:       sta     PALS,x
        dex
        dex
        bpl     :-
        ldx     #SCREEN
@line:  jsr     vpoll
        ldy     #8
@run:
        .repeat 10, I
        lda     a:I*2,x
        sta     a:I*2,x
        .endrepeat
        txa
        clc
        adc     #20
        tax
        dey
        bne     @run
        cpx     #SCREEN+200*LINE_B
        bcc     @line
        lda     SET
        jsr     x200
        tax
        ldy     #0
:       lda     f:shr_lines,x
        sta     SCB,y
        inx
        inx
        iny
        iny
        cpy     #200
        bne     :-
        lda     SET
        xba
        asl
        tax
        ldy     #0
:       lda     f:shr_pals,x
        sta     PALS,y
        inx
        inx
        iny
        iny
        cpy     #$200
        bne     :-
        lda     #1
        sta     SHOWING
        rts

; ---- the way out for a rectangle -------------------------------------------------
; Before AX, AY, AW, AH is drawn: over no sprite, the shadow is on and it
; shows as it is drawn. Over one: the sprites are lifted, the shadow is
; off, and render sends it out with them.
prep:   jsr     vpoll
        lda     SHOWING
        bne     :+
        SHADOW  SHOFF
        rts
:       ldx     #6
@spr:   lda     S_ON,x
        beq     @next
        lda     S_B,x           ; sprite < rect's end, rect < sprite's end
        sec
        sbc     AX
        bmi     :+
        cmp     AW
        bcs     @next
:       lda     AX
        sec
        sbc     S_B,x
        bmi     :+
        cmp     S_W,x
        bcs     @next
:       lda     S_Y,x
        sec
        sbc     AY
        bmi     :+
        cmp     AH
        bcs     @next
:       lda     AY
        sec
        sbc     S_Y,x
        bmi     @under
        cmp     S_H,x
        bcc     @under
@next:  dex
        dex
        bpl     @spr
        SHADOW  SHON
        rts
@under: jsr     lift
        ldx     NDIRTY
        cpx     #MAXD*2
        bcs     @grow
        lda     AX
        sta     D_B,x
        lda     AW
        sta     D_W,x
        lda     AY
        sta     D_Y,x
        lda     AH
        sta     D_H,x
        inx
        inx
        stx     NDIRTY
        rts
@grow:  dex                     ; no room: the last one takes it in
        dex
        lda     D_B,x
        clc
        adc     D_W,x
        sta     T2
        lda     AX
        clc
        adc     AW
        cmp     T2
        bcs     :+
        lda     T2
:       sta     T2
        lda     AX
        cmp     D_B,x
        bcs     :+
        sta     D_B,x
:       lda     T2
        sec
        sbc     D_B,x
        sta     D_W,x
        lda     D_Y,x
        clc
        adc     D_H,x
        sta     T2
        lda     AY
        clc
        adc     AH
        cmp     T2
        bcs     :+
        lda     T2
:       sta     T2
        lda     AY
        cmp     D_Y,x
        bcs     :+
        sta     D_Y,x
:       lda     T2
        sec
        sbc     D_Y,x
        sta     D_H,x
        rts

; the sprites out of bank 1's picture: what each covers back, the last
; first. The shadow is off after.
lift:   SHADOW  SHOFF
        lda     LIFTED
        beq     :+
        rts
:       inc     LIFTED
        ldx     #6
@spr:   lda     S_ON,x
        bne     :+
        jmp     @next
:       phx
        lda     S_H,x
        sta     ROWS
        lda     S_W,x
        cmp     #SMALL_W+1
        bcs     :+
        jmp     @small
:       ldy     S_AT,x
        ldx     #under_big
@big:
        .repeat BIG_W/2, I
        lda     a:I*2,x
        sta     a:I*2,y
        .endrepeat
        txa
        clc
        adc     #BIG_W
        tax
        tya
        adc     #LINE_B
        tay
        dec     ROWS
        bne     @big
@on:    plx
@next:  dex
        dex
        bmi     :+
        jmp     @spr
:       rts
@small: ldy     S_AT,x
        lda     S_U,x           ; its page the direct page
        tcd
        tyx
        .repeat 16, L
        .repeat SMALL_W/2, I
        lda     z:L*SMALL_W+I*2
        sta     a:L*LINE_B+I*2,x
        .endrepeat
        .endrepeat
        lda     #GDP
        tcd
        jmp     @on

; ---- the backdrop in a rectangle ----------------------------------------------
fill:   jsr     prep
fill1:  lda     AY
        asl
        sta     T1              ; the line's word in backw
        lda     AY
        jsr     rowad
        clc
        adc     AX
        sta     DSTP
        lda     AH
        sta     ROWS
@line:  jsr     vpoll
        ldx     T1
        lda     backw,x
        inx
        inx
        stx     T1
        ldy     AW
        ldx     DSTP
@word:  sta     a:0,x           ; (AW is a multiple of 4: a cell's)
        sta     a:2,x
        inx
        inx
        inx
        inx
        dey
        dey
        dey
        dey
        bne     @word
        lda     DSTP
        clc
        adc     #LINE_B
        sta     DSTP
        dec     ROWS
        bne     @line
        rts

; ---- art from bank 0: ASRC, AW bytes a line --------------------------------------
put:    jsr     prep
put1:   lda     AY
        jsr     rowad
        clc
        adc     AX
        tay
        ldx     ASRC
        lda     AH
        sta     ROWS
        lda     AW
        cmp     #8
        bne     @any
@tile:                          ; a tile's: 8
        .repeat 4, I
        lda     f:I*2,x
        sta     a:I*2,y
        .endrepeat
        txa
        clc
        adc     #8
        tax
        tya
        adc     #LINE_B
        tay
        dec     ROWS
        bne     @tile
        rts
@any:   lda     #LINE_B
        sec
        sbc     AW
        sta     SKIPY
@line:  lda     AW
        lsr
        sta     CNT
@word:  lda     f:0,x
        sta     a:0,y
        inx
        inx
        iny
        iny
        dec     CNT
        bne     @word
        tya
        clc
        adc     SKIPY
        tay
        dec     ROWS
        bne     @line
        rts

; the same, over what is there where a pixel is 15
putkey: jsr     prep
        lda     AY
        jsr     rowad
        clc
        adc     AX
        tay
        ldx     ASRC
        lda     AH
        sta     ROWS
        lda     #LINE_B
        sec
        sbc     AW
        sta     SKIPY
@line:  lda     AW
        sta     CNT
        A8
@byte:  lda     f:0,x
        cmp     #$FF
        beq     @skip
        sta     T0
        and     #$F0
        cmp     #$F0
        bne     :+
        lda     a:0,y           ; its left pixel clear
        and     #$F0
        sta     T1
        lda     T0
        and     #$0F
        ora     T1
        bra     @put
:       lda     T0
        and     #$0F
        cmp     #$0F
        bne     :+
        lda     a:0,y
        and     #$0F
        sta     T1
        lda     T0
        and     #$F0
        ora     T1
        bra     @put
:       lda     T0
@put:   sta     a:0,y
@skip:  inx
        iny
        dec     CNT
        bne     @byte
        A16
        tya
        clc
        adc     SKIPY
        tay
        dec     ROWS
        bne     @line
        rts

; ---- a letter ----------------------------------------------------------------------
; ACH at AX, AY in style AST (style 6 on its own bright bar), ABIG twice as
; wide.
char:   lda     #4
        ldx     ABIG
        beq     :+
        asl
:       sta     AW
        lda     #8
        sta     AH
        jsr     prep
        lda     ACH             ; its eight lines
        sec
        sbc     #32
        asl
        asl
        asl
        clc
        adc     #.loword(shr_font)
        sta     T1
        lda     AST             ; its colours, a word a line
        cmp     #6
        php
        asl
        asl
        asl
        asl
        clc
        adc     #.loword(shr_styles)
        sta     T2
        plp
        bne     @sky
        lda     #.loword(shr_inv)
        sta     T3
        stz     INV
        bra     :+
@sky:   lda     AY
        asl
        sta     T3
        lda     #1
        sta     INV
:       lda     AY
        jsr     rowad
        clc
        adc     AX
        tay
        lda     #8
        sta     ROWS
@line:  ldx     T3
        lda     INV
        beq     :+
        lda     backw,x
        bra     @bg
:       lda     f:0,x
@bg:    sta     BGW
        inx
        inx
        stx     T3
        ldx     T2
        lda     f:0,x
        eor     BGW
        sta     FGW             ; (paper to ink)
        inx
        inx
        stx     T2
        ldx     T1
        lda     f:0,x
        inc     T1
        and     #$FF
        sta     T0
        and     #$F0            ; the left four pixels
        lsr
        lsr
        ldx     ABIG
        bne     @wide
        lsr
        tax
        lda     nib,x
        and     FGW
        eor     BGW
        sta     a:0,y
        lda     T0
        and     #$0F
        asl
        tax
        lda     nib,x
        and     FGW
        eor     BGW
        sta     a:2,y
        bra     @next
@wide:  tax
        lda     nib2,x
        and     FGW
        eor     BGW
        sta     a:0,y
        lda     nib2+2,x
        and     FGW
        eor     BGW
        sta     a:2,y
        lda     T0
        and     #$0F
        asl
        asl
        tax
        lda     nib2,x
        and     FGW
        eor     BGW
        sta     a:4,y
        lda     nib2+2,x
        and     FGW
        eor     BGW
        sta     a:6,y
@next:  tya
        clc
        adc     #LINE_B
        tay
        dec     ROWS
        beq     :+
        jmp     @line
:       rts

; ---- the arena's tiles -----------------------------------------------------------------
; Tile ACH at column AX, row AY (tiles).
tile:   ldx     AY
        lda     row13,x
        and     #$FF
        clc
        adc     AX
        tax
        A8
        lda     ACH
        sta     tile_at,x
        A16
        jsr     look
        lda     AX
        asl
        asl
        asl
        clc
        adc     #AR_BX
        sta     AX
        lda     AY
        asl
        asl
        asl
        asl
        clc
        adc     #AR_Y
        sta     AY
tput:   lda     #8
        sta     AW
        lda     #16
        sta     AH
        jmp     put

; ASRC: tile ACH's picture in this phase
look:   lda     ACH
        asl
        asl
        ora     PHASE
        asl
        tax
        lda     f:shr_tilep,x
        sta     ASRC
        rts

; A bomb (ACH 0) or a dud (1) on its way: at AX, AY, half tiles.
bomb:   lda     ACH
        asl
        asl
        ora     PHASE
        asl
        tax
        lda     AY
        lsr
        bcs     :+
        lda     f:shr_tilep+4*8,x       ; (T_BOMB, T_DUD)
        bra     @at
:       lda     f:shr_tile8p,x  ; half a tile down: the art for those lines
@at:    sta     ASRC
        lda     AX
        asl
        asl
        clc
        adc     #AR_BX
        sta     AX
        lda     AY
        asl
        asl
        asl
        clc
        adc     #AR_Y
        sta     AY
        bra     tput

; A new PHASE: every bomb and dud that lies in the arena again.
anim:   ldx     #0
        stz     T2              ; column, row
        stz     T3
@tile:  lda     tile_at,x
        and     #$FF
        cmp     #4
        beq     @draw
        cmp     #5
        beq     @draw
@next:  inc     T2
        lda     T2
        cmp     #ARENA_W
        bne     :+
        stz     T2
        inc     T3
:       inx
        cpx     #TILES
        bne     @tile
        rts
@draw:  sta     ACH
        phx
        lda     T2
        pha
        sta     AX
        lda     T3
        pha
        sta     AY
        jsr     tile
        pla
        sta     T3
        pla
        sta     T2
        plx
        bra     @next

; The fire's two colours, step ACH (0-3) of their breath.
fire:   SHADOW  SHON
        lda     ACH
        asl
        asl
        tax
        lda     f:shr_fire,x
        sta     T0
        lda     f:shr_fire+2,x
        sta     T1
        ldx     #0
:       lda     T0
        sta     PALS+20,x
        lda     T1
        sta     PALS+22,x
        txa
        clc
        adc     #32
        tax
        cpx     #$200
        bne     :-
        rts

; ---- the sprites ----------------------------------------------------------------------------
; What changed since they were last drawn, onto the screen. DREW: how many
; boxes went out.
render: stz     DREW
        lda     SHOWING
        beq     @none
        stz     CHG
        ldx     #6
@cmp:   lda     W_ON,x
        cmp     S_ON,x
        bne     @diff
        tay
        beq     @same
        lda     W_X,x
        cmp     S_X,x
        bne     @diff
        lda     W_Y,x
        cmp     S_Y,x
        bne     @diff
        lda     W_FR,x
        cmp     S_FR,x
        bne     @diff
        lda     W_SE,x
        cmp     S_SE,x
        bne     @diff
        lda     W_BIG,x
        cmp     S_BIG,x
        beq     @same
@diff:  lda     bits,x
        tsb     CHG
@same:  dex
        dex
        bpl     @cmp
        lda     CHG
        ora     LIFTED
        bne     :+
@none:  rts
:       jsr     lift            ; (if a tile hasn't; the shadow off)
        ldx     #6              ; where they were
:       lda     S_ON,x
        sta     O_ON,x
        lda     S_B,x
        sta     O_B,x
        lda     S_Y,x
        sta     O_Y,x
        lda     S_W,x
        sta     O_W,x
        lda     S_H,x
        sta     O_H,x
        dex
        dex
        bpl     :-
        stz     NN
@draw:  ldx     NN
        lda     W_ON,x
        sta     S_ON,x
        beq     :+
        jsr     sprite
        jsr     vpoll
:       ldx     NN
        inx
        inx
        stx     NN
        cpx     #8
        bne     @draw
        stz     LIFTED
        jsr     vpoll
        SHADOW  SHON
; out: a changed sprite's old box and new, the rectangles drawn under one
        stz     NN
@out:   ldx     NN
        lda     bits,x
        and     CHG
        beq     @next
        lda     S_ON,x
        bne     :+
        lda     O_ON,x
        beq     @next
        jsr     old
        bra     @next
:       lda     O_ON,x
        beq     @new
        ; both: one box if they are near (a step), else two
        lda     S_B,x
        sec
        sbc     O_B,x
        bpl     :+
        eor     #$FFFF
        inc
:       cmp     #7
        bcs     @two
        lda     S_Y,x
        sec
        sbc     O_Y,x
        bpl     :+
        eor     #$FFFF
        inc
:       cmp     #9
        bcs     @two
        jsr     both
        bra     @next
@two:   jsr     old
        ldx     NN
@new:   lda     S_B,x
        sta     AX
        lda     S_Y,x
        sta     AY
        lda     S_W,x
        sta     AW
        lda     S_H,x
        sta     AH
        jsr     out
@next:  inc     NN
        inc     NN
        lda     NN
        cmp     #8
        bne     @out
@rects: ldx     NDIRTY
        beq     @done
        dex
        dex
        stx     NDIRTY
        lda     D_B,x
        sta     AX
        lda     D_Y,x
        sta     AY
        lda     D_W,x
        sta     AW
        lda     D_H,x
        sta     AH
        jsr     out
        bra     @rects
@done:  rts

old:    lda     O_B,x
        sta     AX
        lda     O_Y,x
        sta     AY
        lda     O_W,x
        sta     AW
        lda     O_H,x
        sta     AH
        bra     out

; the box round where sprite X was and is
both:   lda     S_B,x
        clc
        adc     S_W,x
        sta     T2
        lda     O_B,x
        clc
        adc     O_W,x
        cmp     T2
        bcs     :+
        lda     T2
:       sta     T2              ; the further end
        lda     S_B,x
        cmp     O_B,x
        bcc     :+
        lda     O_B,x
:       sta     AX
        lda     T2
        sec
        sbc     AX
        sta     AW
        lda     S_Y,x
        clc
        adc     S_H,x
        sta     T2
        lda     O_Y,x
        clc
        adc     O_H,x
        cmp     T2
        bcs     :+
        lda     T2
:       sta     T2
        lda     S_Y,x
        cmp     O_Y,x
        bcc     :+
        lda     O_Y,x
:       sta     AY
        lda     T2
        sec
        sbc     AY
        sta     AH
        ; into out

; AX, AY, AW, AH of bank 1's picture over itself, the shadow
; on. Columns of 20 bytes at most, a loop unrolled and entered at the width.
out:    inc     DREW
        lda     AW              ; (whole words: a byte more is over itself too)
        inc
        and     #$FFFE
        sta     AW
        lda     AY
        jsr     rowad
        clc
        adc     AX
        sta     DSTP
ocol:   lda     AW
        cmp     #21
        bcc     :+
        lda     #20
:       sta     WW
        lda     #20
        sec
        sbc     WW              ; the pairs skipped, 3 bytes and 3 each
        sta     T0
        asl
        clc
        adc     T0              ; (words * 6)
        adc     #copy
        sta     TT
        lda     AH
        sta     ROWS
        ldx     DSTP
orow:   jmp     (jcopy)
copied: txa
        clc
        adc     #LINE_B
        tax
        dec     ROWS
        bne     orow
        lda     DSTP
        clc
        adc     WW
        sta     DSTP
        lda     AW
        sec
        sbc     WW
        sta     AW
        bne     ocol
        rts
copy:
        .repeat 10, I
        lda     a:18-I*2,x
        sta     a:18-I*2,x
        .endrepeat
        jmp     copied

; Sprite NN as it is wanted: its box, what is under it kept, itself.
sprite: lda     under_at,x
        clc
        adc     f:gs_unders
        sta     S_U,x
        lda     W_FR,x
        sta     S_FR,x
        lda     W_SE,x
        sta     S_SE,x
        lda     W_BIG,x
        sta     S_BIG,x
        lda     W_Y,x
        sta     S_Y,x
        lda     #16
        ldy     W_BIG,x
        beq     :+
        asl
:       sta     S_H,x
        lda     #SMALL_W
        cpy     #0
        beq     :+
        lda     #BIG_W
:       sta     S_W,x
        lda     W_X,x
        sta     S_X,x
        lsr
        sta     BXX             ; its byte
        sta     S_B,x
        clc                     ; (no further than the line's end)
        adc     S_W,x
        cmp     #LINE_B+1
        php
        bcc     :+
        lda     #LINE_B
        sec
        sbc     S_W,x
        sta     S_B,x
:       lda     S_Y,x
        jsr     rowad
        sta     T1
        clc
        adc     S_B,x
        sta     S_AT,x
        plp                     ; whole on the screen, a bomber: the quick way
        bcs     :+
        lda     S_BIG,x
        bne     :+
        jmp     quick
:       lda     S_H,x           ; keep what is under it
        sta     ROWS
        lda     S_W,x
        cmp     #SMALL_W+1
        lda     S_AT,x
        bcc     :+
        jmp     @wide
:       pha
        lda     S_U,x
        tcd
        plx
        .repeat 16, L
        .repeat SMALL_W/2, I
        lda     a:L*LINE_B+I*2,x
        sta     z:L*SMALL_W+I*2
        .endrepeat
        .endrepeat
        lda     #GDP
        tcd
        jmp     @kept
@wide:  tax
        ldy     #under_big
@big:
        .repeat BIG_W/2, I
        lda     a:I*2,x
        sta     a:I*2,y
        .endrepeat
        tya
        clc
        adc     #BIG_W
        tay
        txa
        adc     #LINE_B
        tax
        dec     ROWS
        bne     @big
; its picture: Y in it, from shr_sprites
@kept:  ldx     NN
        lda     S_FR,x
        ldy     S_BIG,x
        bne     @large
        pha
        lda     S_X,x
        lsr
        pla
        bcs     @odd
        xba                     ; an even pixel: 8 bytes a line, 128 a frame
        lsr
        tay
        lda     #8
        bra     @have
@odd:   asl                     ; an odd one: 9, 144
        asl
        asl
        asl
        sta     T0
        asl
        asl
        asl
        adc     T0
        adc     #shr_sprites_odd-shr_sprites
        tay
        lda     #9
        bra     @have
@large: sec                     ; the cheer: 16, 512 (FR_WIN0 is 12)
        sbc     #12
        xba
        asl
        clc
        adc     #shr_big-shr_sprites
        tay
        lda     #16
@have:  sta     WW
        lda     S_H,x
        sta     ROWS
        lda     BXX             ; what of a line is on the screen
        clc
        adc     WW
        sec
        sbc     #LINE_B
        bpl     :+
        lda     #0
:       sta     T2              ; (bytes that aren't)
        cmp     WW
        bcs     @gone
        tya                     ; DSTP + Y is the place
        eor     #$FFFF
        sec
        adc     T1
        clc
        adc     BXX
        sta     DSTP
        lda     #LINE_B
        sec
        sbc     WW
        sta     SKIPY
        tya                     ; a line's end, in Y
        clc
        adc     WW
        sec
        sbc     T2
        sta     ENDY
        lda     S_SE,x          ; the seat's tables: the high byte stays
        xba
        A8
@byte:  lda     shr_sprites,y   ; two pixels' codes
        beq     @clear
        tax
        lda     (DSTP),y
        and     shr_masks,x
        ora     shr_colours,x
        sta     (DSTP),y
@clear: iny
        cpy     ENDY
        bne     @byte
        rep     #$21            ; (and the carry)
        .a16
        pha
        lda     DSTP
        adc     SKIPY
        sta     DSTP
        tya
        clc
        adc     T2
        tay
        adc     WW
        sec
        sbc     T2
        sta     ENDY
        pla
        A8
        dec     ROWS
        bne     @byte
        A16
@gone:  rts
        .a16

; a bomber whole on the screen: what it covers kept and itself put there at
; once
quick:  lda     S_SE,x          ; which of its pictures
        xba
        lsr
        lsr
        lsr                     ; 32 a seat
        ora     S_FR,x
        asl
        sta     T0
        lda     S_X,x
        and     #1              ; an odd pixel's its own
        ora     T0
        asl
        tay
        lda     made_at,y
        bne     :+
        jsr     make
:       tay
        lda     S_AT,x
        pha
        lda     S_U,x
        tcd
        plx
        .repeat 16, L
        .repeat SMALL_W/2, I
        lda     a:L*LINE_B+I*2,x
        sta     z:L*SMALL_W+I*2
        and     a:MADE/2+L*SMALL_W+I*2,y
        ora     a:L*SMALL_W+I*2,y
        sta     a:L*LINE_B+I*2,x
        .endrepeat
        .endrepeat
        lda     #GDP
        tcd
        rts

; picture Y (a word of made_at) of sprite X, made in the place of the one
; that has been there longest: its address
make:   jsr     lcard
        phx
        sty     U0
        ldy     made_next
        ldx     made_what,y     ; (what was there is there no more)
        beq     :+
        stz     made_at-2,x
:       lda     U0
        inc
        inc
        sta     made_what,y
        tya                     ; * 160: this one's place
        jsr     rowad
        clc
        adc     #LCARD-SCREEN
        sta     U1
        iny
        iny
        cpy     #MADES*2
        bne     :+
        ldy     #0
:       sty     made_next
        ldx     U0
        sta     made_at,x
        plx
        phx
        lda     S_SE,x          ; the seat's tables: the high byte
        xba
        sta     U2
        lda     S_X,x
        lsr
        lda     S_FR,x
        bcs     @odd
        xba                     ; an even pixel: 8 bytes a line, 128 a frame
        lsr
        tay
        lda     #8
        bra     :+
@odd:   asl                     ; an odd one: 9, 144
        asl
        asl
        asl
        sta     T0
        asl
        asl
        asl
        adc     T0
        adc     #shr_sprites_odd-shr_sprites
        tay
        lda     #9
:       sta     WW
        lda     #16
        sta     ROWS
@line:  lda     WW
        sta     CNT
        stz     U3              ; bytes across
        lda     U2
@byte:  A8
        lda     shr_sprites,y
        iny
        tax                     ; (the seat above it)
        lda     shr_masks,x
        xba
        lda     shr_colours,x
        ldx     U1
        sta     a:0,x
        xba
        sta     a:MADE/2,x
        A16
        inc     U1
        inc     U3
        lda     U2
        dec     CNT
        bne     @byte
@pad:   A8                      ; the box's last bytes: clear
        ldx     U1
        lda     #0
        sta     a:0,x
        dec
        sta     a:MADE/2,x
        A16
        inc     U1
        inc     U3
        lda     U3
        cmp     #SMALL_W
        bne     @pad
        dec     ROWS
        bne     @line
        plx
        lda     U0
        tay
        lda     made_at,y
        rts

        .segment "B1DATA"
jcopy   := GDP + TT             ; (bank 0's: jmp (abs) reads it there)
row13:  .repeat ARENA_H, I
        .byte   I*ARENA_W
        .endrepeat
        .byte   0
bits:   .word   1, 2, 4, 8
under_at: .word 0, UNDERS, UNDERS*2, UNDERS*3
; four pixels' mask from four bits; and eight from four
nib:    .repeat 16, I
        .byte   ((I>>3)&1)*$F0 | ((I>>2)&1)*$0F, ((I>>1)&1)*$F0 | (I&1)*$0F
        .endrepeat
nib2:   .repeat 16, I
        .byte   ((I>>3)&1)*$FF, ((I>>2)&1)*$FF, ((I>>1)&1)*$FF, (I&1)*$FF
        .endrepeat

        .segment "B1BSS"
S_ON:   .res 8                  ; the sprites as drawn
S_X:    .res 8
S_Y:    .res 8
S_FR:   .res 8
S_SE:   .res 8
S_BIG:  .res 8
S_B:    .res 8                  ; their boxes: byte across, bytes, lines, address
S_W:    .res 8
S_H:    .res 8
S_AT:   .res 8
S_U:    .res 8                  ; the page (bank 0's) for what is under it
O_ON:   .res 8                  ; and before that
O_B:    .res 8
O_Y:    .res 8
O_W:    .res 8
O_H:    .res 8
D_B:    .res MAXD*2             ; rectangles drawn under a sprite
D_W:    .res MAXD*2
D_Y:    .res MAXD*2
D_H:    .res MAXD*2
tile_at: .res TILES+1
backw:  .res 400                ; each line's backdrop, a word
under_big: .res 576             ; what the cheer covers (one at a time)
made_next: .res 2
