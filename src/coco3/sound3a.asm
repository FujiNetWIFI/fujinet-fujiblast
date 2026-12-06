*
* sound3a.asm -- the CoCo 3's sound: the GIME timer's FIRQ, once a half wave
* of the tone (src/coco3/sound3.c sets the timer to the half wave's length),
* flips the 6-bit DAC between the volume and 0. The FIRQ's RAM vector
* ($010F) jumps to one of these three entries; a FIRQ stacks only CC and PC,
* so each keeps A.
*
*   firq3   a tone: _ph toggles $00/$FF, the DAC is _lev & _ph
*   firq3h  a tone too low for the 12-bit timer: every second FIRQ
*   firq3n  noise: an LFSR a step, the DAC _lev or 0 by its low bit
*   snd_vec the vector to _sv_f
*
        section code

        import  _ph,_hf,_lev,_lf,_sv_f
        export  _firq3,_firq3h,_firq3n,_snd_vec

_firq3
        pshs    a
        lda     $FF93           ; the GIME's FIRQ sources, acknowledged
        com     _ph
        lda     _lev
        anda    _ph
        ora     #2              ; (bit 1: the serial line, marking)
        sta     $FF20
        puls    a
        rti

_firq3h
        pshs    a
        lda     $FF93
        com     _hf
        bmi     @skip           ; (every second one)
        com     _ph
        lda     _lev
        anda    _ph
        ora     #2
        sta     $FF20
@skip   puls    a
        rti

_firq3n
        pshs    a
        lda     $FF93
        lda     _lf             ; the LFSR a step
        lsra
        bcc     @nf
        eora    #$B8
@nf     sta     _lf
        anda    #1
        beq     @o
        lda     _lev
@o      ora     #2
        sta     $FF20
        puls    a
        rti

_snd_vec
        pshs    cc
        orcc    #$50
        lda     #$7E            ; JMP
        sta     $010F
        ldx     _sv_f
        stx     $0110
        puls    cc,pc

        endsect
