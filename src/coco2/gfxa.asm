*
* gfxa.asm -- the CoCo 1/2's blitters (src/coco2/gfx.c calls them with its
* arguments in globals: CMOC would push each one).
*
* The screen is PMODE 4, 32 bytes a line, 4 pixels (2 bits) a byte.
*
*   tile_put    16 lines of 2 bytes, tp_src to tp_dst
*   spr_draw    a bomber: 16 lines, sd_src's role and mask bytes (3 + 3 a
*               line) onto sd_dst, the roles coloured by sd_tab (256 bytes)
*   spr_draw_s  the same with two tables (sd_tab, then the 256 after it) on
*               alternate lines: the fourth seat's stripes
*   spr_step    sm_n lines of a bomber's move: 3 bytes of sm_br back to
*               sm_old (sm_fl bit 0), then sm_new kept in sm_bw and the line
*               at sm_src drawn on it (bit 1); sd_tab and sm_tab2 change
*               places each line (the stripes)
*   spr_slide   sm_n lines where the new is at most a byte (sm_d) from the
*               old: its background is the old's kept rows (sm_br) and the
*               screen's byte beyond them, moved into sm_bw and drawn from
*               there. sm_tx flips the table a line (the stripes).
*               Interrupts are off while it draws
*   spr_scan    which bombers changed (fl_in) and each one's span (fl_xl..):
*               B is 1 if any did
*   spr_near    B's bits: the pairs (0-1, 0-2, 0-3, 1-2, 1-3, 2-3) whose
*               spans come within a bomber of each other
*   spr_keep    bomber fl_n as it is wanted is how it is now
*   spr_under   B is 1 if a bomber on the screen is in pixels un_x to
*               un_xe - 1, lines un_y to un_ye - 1
*   tile_find   from tile tf_at on, the next that is tf_a or tf_b: its
*               index in B (tf_at after it), or 255
*
        section code

        import  _tp_src,_tp_dst
        import  _sd_src,_sd_dst,_sd_tab,_sd_buf
        export  _spr_save
        export  _spr_restore
        export  _tile_put
        export  _spr_draw
        export  _spr_draw_s
        import  _sm_old,_sm_new,_sm_br,_sm_bw,_sm_src,_sm_n,_sm_fl,_sm_tab2
        import  _sm_d,_sm_tx
        export  _spr_step
        export  _spr_slide
        import  _w_on,_w_x,_w_y,_w_fr,_w_seat,_w_big
        import  _s_on,_s_x,_s_y,_s_fr,_s_seat,_s_big
        import  _fl_in,_fl_xl,_fl_xh,_fl_yl,_fl_yh,_fl_n
        import  _tile_at,_tf_at,_tf_a,_tf_b
        export  _spr_scan
        export  _spr_near
        export  _spr_keep
        export  _tile_find
        import  _un_x,_un_y,_un_xe,_un_ye
        export  _spr_under

TL      macro
        ldd     ,x++
        std     ,u
        leau    32,u
        endm

_tile_put
        pshs    u,y
        ldx     _tp_src
        ldu     _tp_dst
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        TL
        puls    y,u,pc

* one line of a bomber: X the source (3 roles, 3 masks), U the screen, Y the colours
SL      macro
        ldb     3,x
        andb    ,u
        stb     ,u
        ldb     ,x
        lda     b,y
        ora     ,u
        sta     ,u+
        ldb     4,x
        andb    ,u
        stb     ,u
        ldb     1,x
        lda     b,y
        ora     ,u
        sta     ,u+
        ldb     5,x
        andb    ,u
        stb     ,u
        ldb     2,x
        lda     b,y
        ora     ,u
        sta     ,u+
        leax    6,x
        leau    29,u
        endm

_spr_draw
        pshs    u,y
        ldx     _sd_src
        ldu     _sd_dst
        ldy     _sd_tab
        ldb     #16
        pshs    b
@line
        SL
        dec     ,s
        bne     @line
        leas    1,s
        puls    y,u,pc

_spr_draw_s
        pshs    u,y
        ldx     _sd_src
        ldu     _sd_dst
        ldy     _sd_tab
        ldb     #8
        pshs    b
@pair
        SL
        leay    256,y
        SL
        leay    -256,y
        dec     ,s
        bne     @pair
        leas    1,s
        puls    y,u,pc

* the next line's table
TS      macro
        ldd     _sd_tab
        ldx     _sm_tab2
        stx     _sd_tab
        std     _sm_tab2
        endm

_spr_step
        pshs    u,y
@line
        lda     _sm_fl
        bita    #1
        beq     @nor
        ldx     _sm_br
        ldu     _sm_old
        ldd     ,x++
        std     ,u
        lda     ,x+
        sta     2,u
        stx     _sm_br
        leau    32,u
        stu     _sm_old
@nor
        lda     _sm_fl
        bita    #2
        lbeq    @nod
        ldx     _sm_bw
        ldu     _sm_new
        ldd     ,u
        std     ,x++
        lda     2,u
        sta     ,x+
        stx     _sm_bw
        ldx     _sm_src
        ldy     _sd_tab
        SL
        stx     _sm_src
        stu     _sm_new
        TS
@nod
        dec     _sm_n
        lbne    @line
        puls    y,u,pc

* one byte of a bomber line on its kept background, which S reads
DB      macro
        ldb     \1,x
        lda     b,y
        ldb     3+\1,x
        andb    ,s+
        stb     \1,u
        ora     \1,u
        sta     \1,u
        endm

_spr_slide
        pshs    cc,u,y
        ldx     _sm_br
        ldy     _sm_bw
        ldu     _sm_new
        lda     _sm_n
        sta     @n
        ldb     _sm_d
        beq     @same
        bmi     @left
@right  lda     ,x+             ; a byte right: the old's first byte back
        sta     -1,u
        ldd     ,x++
        std     ,y++
        lda     2,u
        sta     ,y+
        leau    32,u
        dec     @n
        bne     @right
        bra     @draw
@left   lda     ,u              ; a byte left: the old's last byte back
        sta     ,y+
        ldd     ,x++
        std     ,y++
        lda     ,x+
        sta     3,u
        leau    32,u
        dec     @n
        bne     @left
        bra     @draw
@same   ldd     ,x++
        std     ,y++
        lda     ,x+
        sta     ,y+
        dec     @n
        bne     @same
@draw   ldx     _sm_src
        ldy     _sd_tab
        ldu     _sm_new
        sts     @ss
        orcc    #$50            ; S reads the rows: nothing may push
        lds     _sm_bw
@line   DB      0
        DB      1
        DB      2
        leax    6,x
        leau    32,u
        tfr     y,d             ; the other table (the stripes)
        eora    _sm_tx
        tfr     d,y
        dec     _sm_n
        bne     @line
        lds     @ss
        puls    cc,y,u,pc
@n      fcb     0
@ss     fdb     0

* (the flush's own go in the high core: the low one is full)
        endsect
        section hicode

_spr_scan
        clr     @any
        ldx     #3
@n      clr     _fl_in,x
        lda     _w_on,x
        cmpa    _s_on,x
        bne     @chg
        tsta
        beq     @box
        lda     _w_x,x
        cmpa    _s_x,x
        bne     @chg
        lda     _w_y,x
        cmpa    _s_y,x
        bne     @chg
        lda     _w_fr,x
        cmpa    _s_fr,x
        bne     @chg
        lda     _w_seat,x
        cmpa    _s_seat,x
        bne     @chg
        lda     _w_big,x
        cmpa    _s_big,x
        beq     @box
@chg    lda     #1
        sta     @any
        tst     _s_on,x
        beq     @c1
        tst     _s_big,x
        bne     @c3
@c1     tst     _w_on,x
        beq     @c2
        tst     _w_big,x
        beq     @c2
@c3     lda     #3
@c2     sta     _fl_in,x
@box    lda     #255
        sta     _fl_xl,x
        tst     _s_on,x
        beq     @nw
        lda     _s_x,x
        sta     _fl_xl,x
        sta     _fl_xh,x
        lda     _s_y,x
        sta     _fl_yl,x
        sta     _fl_yh,x
@nw     tst     _w_on,x
        beq     @next
        lda     _fl_xl,x
        cmpa    #255
        bne     @both
        lda     _w_x,x
        sta     _fl_xl,x
        sta     _fl_xh,x
        lda     _w_y,x
        sta     _fl_yl,x
        sta     _fl_yh,x
        bra     @next
@both   lda     _w_x,x
        cmpa    _fl_xl,x
        bhs     @xh
        sta     _fl_xl,x
        bra     @y
@xh     sta     _fl_xh,x
@y      lda     _w_y,x
        cmpa    _fl_yl,x
        bhs     @yh
        sta     _fl_yl,x
        bra     @next
@yh     sta     _fl_yh,x
@next   leax    -1,x
        cmpx    #$FFFF
        lbne    @n
        ldb     @any
        rts
@any    fcb     0

_spr_near
        pshs    u,y
        clr     @m
        lda     #1
        sta     @bit
        ldu     #@pairs
@p      clra
        ldb     ,u+
        tfr     d,x
        ldb     ,u+
        tfr     d,y
        lda     _fl_xl,x
        cmpa    #255
        beq     @no
        lda     _fl_xl,y
        cmpa    #255
        beq     @no
        lda     _fl_xh,y
        adda    #16
        cmpa    _fl_xl,x
        bls     @no
        lda     _fl_xh,x
        adda    #16
        cmpa    _fl_xl,y
        bls     @no
        lda     _fl_yh,y
        adda    #32
        cmpa    _fl_yl,x
        bls     @no
        lda     _fl_yh,x
        adda    #32
        cmpa    _fl_yl,y
        bls     @no
        lda     @m
        ora     @bit
        sta     @m
@no     lsl     @bit
        lda     @bit
        cmpa    #64
        bne     @p
        ldb     @m
        puls    y,u,pc
@m      fcb     0
@bit    fcb     0
@pairs  fcb     0,1,0,2,0,3,1,2,1,3,2,3

_spr_keep
        clra
        ldb     _fl_n
        tfr     d,x
        lda     _w_on,x
        sta     _s_on,x
        lda     _w_x,x
        sta     _s_x,x
        lda     _w_y,x
        sta     _s_y,x
        lda     _w_fr,x
        sta     _s_fr,x
        lda     _w_seat,x
        sta     _s_seat,x
        lda     _w_big,x
        sta     _s_big,x
        rts

_spr_under
        ldx     #3
@j      tst     _s_on,x
        beq     @next
        lda     _s_x,x
        cmpa    _un_xe
        bhs     @next
        ldb     #8
        lda     #16
        tst     _s_big,x
        beq     @sm
        ldb     #16
        lda     #32
@sm     sta     @h
        addb    _s_x,x
        cmpb    _un_x
        bls     @next
        lda     _s_y,x
        cmpa    _un_ye
        bhs     @next
        adda    @h
        cmpa    _un_y
        bls     @next
        ldb     #1
        rts
@next   leax    -1,x
        cmpx    #$FFFF
        bne     @j
        clrb
        rts
@h      fcb     0

_tile_find
        ldx     #_tile_at
        ldb     _tf_at
        abx
@l      cmpb    #143            ; TILES
        bhs     @none
        lda     ,x+
        incb
        cmpa    _tf_a
        beq     @hit
        cmpa    _tf_b
        bne     @l
@hit    stb     _tf_at
        decb
        rts
@none   stb     _tf_at
        ldb     #255
        rts

        endsect
        section code

* a bomber's 3 bytes of 16 lines: the screen at sd_dst to sd_buf, and back
_spr_save
        pshs    u,y
        ldx     _sd_dst
        ldu     _sd_buf
        ldy     #16
@l      ldd     ,x
        std     ,u++
        lda     2,x
        sta     ,u+
        leax    32,x
        leay    -1,y
        bne     @l
        puls    y,u,pc

_spr_restore
        pshs    u,y
        ldx     _sd_dst
        ldu     _sd_buf
        ldy     #16
@l      ldd     ,u++
        std     ,x
        lda     ,u+
        sta     2,x
        leax    32,x
        leay    -1,y
        bne     @l
        puls    y,u,pc

        endsect
