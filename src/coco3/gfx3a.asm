*
* gfx3a.asm -- the CoCo 3's blitters (src/coco3/gfx3.c calls them with its
* arguments in globals: CMOC would push each one).
*
* The screen is 320x192 in 16 colours, 160 bytes a line, 2 pixels (a nibble
* each) a byte, but the lines are 256 bytes apart (the GIME's horizontal
* virtual screen), so an 8K block of the MMU holds 32 lines and the line
* after the one at U is at U + 256. The caller has the right block in the
* window and keeps within it.
*
*   tile_put3   tp_n lines of 8 bytes, tp_src (contiguous) to tp_dst
*   spr_draw3   a bomber: sd_n lines of 8 role bytes and 8 mask bytes from
*               sd_src onto sd_dst, the roles coloured by sd_tab (256 bytes)
*   spr_step3   sm_n lines of a bomber's move: 8 bytes of sm_br back to
*               sm_old (sm_fl bit 0), then sm_new kept in sm_bw and the line
*               at sm_src drawn on it (bit 1)
*   spr_slide3  sm_n lines where the old and the new share bytes: the new's
*               background (sm_row) is the screen's with sm_ovn bytes of the
*               old's buffer (from sm_ovo) at sm_ovr, kept in sm_bw; the
*               old's sm_unn bytes from sm_uno go back; the line is drawn
*               from sm_row
*
        section code

        import  _tp_src,_tp_dst,_tp_n
        import  _sd_src,_sd_dst,_sd_tab,_sd_n,_sd_buf
        import  _sm_old,_sm_new,_sm_br,_sm_bw,_sm_src,_sm_n,_sm_fl
        import  _sm_ovo,_sm_ovr,_sm_ovn,_sm_uno,_sm_unn,_sm_row
        export  _spr_step3
        export  _spr_slide3
        export  _tile_put3
        export  _spr_draw3
        export  _spr_save3
        export  _spr_restore3

_tile_put3
        pshs    u
        ldx     _tp_src
        ldu     _tp_dst
        ldb     _tp_n
        pshs    b
@line
        ldd     ,x++
        std     ,u
        ldd     ,x++
        std     2,u
        ldd     ,x++
        std     4,u
        ldd     ,x++
        std     6,u
        leau    256,u
        dec     ,s
        bne     @line
        leas    1,s
        puls    u,pc

* one byte of a bomber line: X the source, U the screen, Y the colours
SB      macro
        ldb     8+\1,x
        andb    \1,u
        stb     \1,u
        ldb     \1,x
        lda     b,y
        ora     \1,u
        sta     \1,u
        endm

_spr_draw3
        pshs    u,y
        ldx     _sd_src
        ldu     _sd_dst
        ldy     _sd_tab
        ldb     _sd_n
        pshs    b
@line
        SB      0
        SB      1
        SB      2
        SB      3
        SB      4
        SB      5
        SB      6
        SB      7
        leax    16,x
        leau    256,u
        dec     ,s
        bne     @line
        leas    1,s
        puls    y,u,pc

_spr_step3
        pshs    u,y
@line
        lda     _sm_fl
        bita    #1
        beq     @nor
        ldx     _sm_br
        ldu     _sm_old
        ldd     ,x
        std     ,u
        ldd     2,x
        std     2,u
        ldd     4,x
        std     4,u
        ldd     6,x
        std     6,u
        leax    8,x
        stx     _sm_br
        leau    256,u
        stu     _sm_old
@nor
        lda     _sm_fl
        bita    #2
        lbeq    @nod
        ldx     _sm_bw
        ldu     _sm_new
        ldd     ,u
        std     ,x
        ldd     2,u
        std     2,x
        ldd     4,u
        std     4,x
        ldd     6,u
        std     6,x
        leax    8,x
        stx     _sm_bw
        ldx     _sm_src
        ldy     _sd_tab
        SB      0
        SB      1
        SB      2
        SB      3
        SB      4
        SB      5
        SB      6
        SB      7
        leax    16,x
        stx     _sm_src
        leau    256,u
        stu     _sm_new
@nod
        dec     _sm_n
        lbne    @line
        puls    y,u,pc

* one byte of a bomber line on the background in sm_row
SR      macro
        ldb     8+\1,x
        andb    _sm_row+\1
        stb     \1,u
        ldb     \1,x
        lda     b,y
        ora     \1,u
        sta     \1,u
        endm

_spr_slide3
        pshs    u,y
@line
        ldu     _sm_new
        ldd     ,u
        std     _sm_row
        ldd     2,u
        std     _sm_row+2
        ldd     4,u
        std     _sm_row+4
        ldd     6,u
        std     _sm_row+6
        ldx     _sm_br
        ldb     _sm_ovo
        abx
        ldy     #_sm_row
        ldb     _sm_ovr
        leay    b,y
        ldb     _sm_ovn
        beq     @noov
@ov     lda     ,x+
        sta     ,y+
        decb
        bne     @ov
@noov
        ldx     _sm_bw
        ldd     _sm_row
        std     ,x
        ldd     _sm_row+2
        std     2,x
        ldd     _sm_row+4
        std     4,x
        ldd     _sm_row+6
        std     6,x
        leax    8,x
        stx     _sm_bw
        ldb     _sm_unn
        beq     @noun
        ldx     _sm_br
        ldb     _sm_uno
        abx
        ldy     _sm_old
        leay    b,y
        ldb     _sm_unn
@un     lda     ,x+
        sta     ,y+
        decb
        bne     @un
@noun
        ldx     _sm_src
        ldy     _sd_tab
        SR      0
        SR      1
        SR      2
        SR      3
        SR      4
        SR      5
        SR      6
        SR      7
        leax    16,x
        stx     _sm_src
        leau    256,u
        stu     _sm_new
        ldx     _sm_old
        leax    256,x
        stx     _sm_old
        ldx     _sm_br
        leax    8,x
        stx     _sm_br
        dec     _sm_n
        lbne    @line
        puls    y,u,pc

* sd_n lines of 8 bytes: the screen at sd_dst to sd_buf (contiguous), and back
_spr_save3
        pshs    u,y
        ldx     _sd_dst
        ldu     _sd_buf
        ldb     _sd_n
        pshs    b
@l      ldd     ,x
        std     ,u
        ldd     2,x
        std     2,u
        ldd     4,x
        std     4,u
        ldd     6,x
        std     6,u
        leau    8,u
        leax    256,x
        dec     ,s
        bne     @l
        leas    1,s
        puls    y,u,pc

_spr_restore3
        pshs    u,y
        ldx     _sd_dst
        ldu     _sd_buf
        ldb     _sd_n
        pshs    b
@l      ldd     ,u
        std     ,x
        ldd     2,u
        std     2,x
        ldd     4,u
        std     4,x
        ldd     6,u
        std     6,x
        leau    8,u
        leax    256,x
        dec     ,s
        bne     @l
        leas    1,s
        puls    y,u,pc

        endsect
