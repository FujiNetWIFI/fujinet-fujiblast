; zxsnd.asm -- the ZX Spectrum's sound, stepped a jiffy at a time by the frame
; interrupt (plat.c's zx_frame_hook: snd_frame), so a note ends on time however
; long the game is busy. sound.c starts and stops things; this plays them.
;
; With an AY (every 128K, +2, +2A, +3; a 48K's interface; sound.c finds it by
; reading a register back), as the SMS plays its PSG (src/sms/sound.c):
;   voice 0, the jingles: channel A (tunes.h's notes: a divisor, the AY's
;            period at the MSX's clock, 1% flat here; frames; attenuation)
;   voice 1, the effects: channel B, or the noise on B
;   the round's music (gen/zxspectrum/music.asm, tools/mkmus_zx.py): its ch1
;            (the bass, the kick; snare and hat on the noise, kept out while an
;            effect has it) on channel C, its ch2 (the chatter) on channel A
;            while no jingle has it.
; With none (a bare 48K): the effects as beeper bits. The engine's interrupt
; takes four fifths of each frame, so a beeper can sound only in bursts in
; the rest: each frame of an effect's note is ~3.5K T of it ~2.5 octaves up
; (a few cycles of the pitch), or of noise.
;
; sound.c changes the voices only with zs_lock set: a jiffy that finds it set
; plays nothing new (no DI: one over the interrupt would cost the engine a
; frame).

        SECTION code_user

        PUBLIC  _snd_frame, _zs_quiet, _zs_detect
        EXTERN  _zx_frames, dq_budget, dq_left
        PUBLIC  _zs_vp, _zs_vf, _zs_mp, _zs_ml, _zs_ay, _zs_lock, _zs_border

        defc    AY_REG = $FFFD
        defc    AY_DATA = $BFFD
        defc    CALL = $FE
        defc    RET = $FD
        defc    JUMP = $FF
        defc    MIX_OFF = $3F           ; every tone and noise off (the I/O bits: as found)
        defc    BEEP_T = 3500           ; a frame's burst on the beeper (T, about), and
        defc    BEEP_SHORT = 2000       ; on a frame the draw queue had all its tiles:
                                        ; measured, the hook then has ~14.3K T on a 48K

_snd_frame:
        ld      a,(_zs_lock)
        or      a
        ret     nz
        ld      a,(_zs_ay)
        or      a
        jp      z,beep_frame
        xor     a
        call    sv_step
        ld      a,1
        call    sv_step
        jp      mus_step

; ---- the AY -------------------------------------------------------------------

; ay: register A = E. BC, DE, HL kept.
ay:     push    bc
        ld      bc,AY_REG
        out     (c),a
        ld      b,AY_DATA/256
        out     (c),e
        pop     bc
        ret

; the mixer (zs_mix) to the AY
ay_mix: ld      a,(zs_mix)
        ld      e,a
        ld      a,7
        jr      ay

; voice A (0, 1): HL its pointer, DE its frames' byte
sv_at:  ld      l,a
        ld      h,0
        ld      de,_zs_vf
        add     a,e
        ld      e,a
        jr      nc,sv_a1
        inc     d
sv_a1:  add     hl,hl
        ld      bc,_zs_vp
        add     hl,bc
        ret

; one jiffy of voice A
sv_step:
        ld      (sv_v),a
        call    sv_at
        ld      a,(hl)
        inc     hl
        ld      b,(hl)
        or      b
        ret     z                       ; (nothing going)
        ld      a,(de)
        cp      2
        jr      c,sv_next
        dec     a
        ld      (de),a
        ret
sv_next:
        ld      b,(hl)
        dec     hl
        ld      c,(hl)                  ; BC: the note
        push    hl
        ld      h,b
        ld      l,c
        inc     hl
        inc     hl
        ld      a,(hl)                  ; its frames
        or      a
        jr      z,sv_end
        ld      (de),a
        inc     hl
        inc     hl
        ex      de,hl
        pop     hl
        ld      (hl),e                  ; the next
        inc     hl
        ld      (hl),d
        ld      h,b
        ld      l,c
        jp      sv_put
sv_end: pop     hl
        xor     a
        ld      (hl),a
        inc     hl
        ld      (hl),a
        ld      a,(sv_v)
        jp      quiet

; quiet: voice A's channel off (and the noise, if an effect had it)
quiet:  or      a
        jr      nz,qt_b
        ld      a,8                     ; channel A
        ld      e,0
        call    ay
        ld      hl,zs_mix
        ld      a,(hl)
        or      $09
        ld      (hl),a
        jp      ay_mix
qt_b:   ld      a,9                     ; channel B
        ld      e,0
        call    ay
        xor     a
        ld      (zs_fxn),a
        ld      hl,zs_mix
        ld      a,(hl)
        or      $12
        ld      (hl),a
        jp      ay_mix

; sv_put: voice (sv_v)'s note at HL (d, f, a) to its channel
sv_put: ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: d
        inc     hl
        inc     hl
        ld      a,15
        sub     (hl)                    ; the volume: 15 - a
        ld      (sv_vol),a
        ld      a,d
        bit     7,a
        jr      nz,sp_noise
        or      e
        jr      nz,sp_tone
        ld      a,(sv_v)                ; a rest
        jp      quiet
sp_tone:
        ld      a,(sv_v)
        add     a,a                     ; the channel's period registers: 2v, 2v+1
        push    af
        push    de
        call    ay                      ; (E: its low byte)
        pop     de
        pop     af
        inc     a
        ld      e,d
        call    ay
        ld      a,(sv_v)                ; tone on, noise off
        or      a
        ld      a,(zs_mix)
        jr      nz,st_b
        and     $FE
        or      $08
        jr      st_m
st_b:   and     $FD
        or      $10
        push    af
        xor     a
        ld      (zs_fxn),a
        pop     af
st_m:   ld      (zs_mix),a
        jr      sp_vol
sp_noise:
        ld      a,e                     ; the rate: 8 << (d & 3), 31 at most
        and     3
        ld      b,a
        ld      a,8
        jr      z,sn_r
sn_l:   add     a,a
        djnz    sn_l
        cp      32
        jr      c,sn_r
        ld      a,31
sn_r:   ld      e,a
        ld      a,6
        call    ay
        ld      a,1
        ld      (zs_fxn),a              ; (only the effects' voice makes noise)
        ld      a,(zs_mix)              ; noise B on, tone B off (and a drum's on C)
        and     $EF
        or      $22
        ld      (zs_mix),a
sp_vol: call    ay_mix
        ld      a,(sv_v)
        add     a,8
        ld      hl,sv_vol
        ld      e,(hl)
        jp      ay

; ---- the round's music ----------------------------------------------------------

mus_step:
        xor     a
        call    mu_slot
        ld      a,1
mu_slot:
        ld      (mu_s),a
        ld      l,a
        ld      h,0
        ld      de,_zs_ml
        add     hl,de
        ex      de,hl                   ; DE: its frames left
        ld      l,a
        ld      h,0
        add     hl,hl
        ld      bc,_zs_mp
        add     hl,bc                   ; HL: its pointer
        ld      a,(hl)
        inc     hl
        ld      b,(hl)
        dec     hl
        ld      c,a
        or      b
        ret     z                       ; (off)
        ld      a,(de)
        cp      2
        jr      c,mu_go
        dec     a
        ld      (de),a
        ret
mu_go:  push    hl                      ; (its pointer's place)
        push    de
        ld      h,b
        ld      l,c                     ; HL: the next step
mu_dec: ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      a,(hl)
        inc     hl
        cp      CALL
        jr      nz,mu_nc
        push    hl                      ; where it returns
        ld      a,(mu_s)
        add     a,a
        ld      l,a
        ld      h,0
        ld      de,zs_mr
        add     hl,de
        pop     de
        ld      (hl),e
        inc     hl
        ld      (hl),d
        ld      h,b
        ld      l,c
        jr      mu_dec
mu_nc:  cp      RET
        jr      nz,mu_nr
        ld      a,(mu_s)
        add     a,a
        ld      l,a
        ld      h,0
        ld      de,zs_mr
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        jr      mu_dec
mu_nr:  cp      JUMP
        jr      nz,mu_step1
        ld      h,b
        ld      l,c
        jr      mu_dec
mu_step1:
        pop     de
        ld      (de),a                  ; its jiffies
        ex      de,hl
        pop     hl
        ld      (hl),e                  ; the step after
        inc     hl
        ld      (hl),d
        ld      a,(mu_s)                ; C: A, B: B
        or      a
        jr      nz,mu_chat
        ; slot 0, channel C: the bass and kick, or a drum
        bit     7,b
        jr      nz,mu_drum
        ld      a,(zs_fxn)
        or      a
        jr      nz,mu_c0
        ld      a,(zs_mix)              ; (not a drum: no noise on C)
        or      $20
        ld      (zs_mix),a
mu_c0:  ld      a,b
        or      a
        jr      z,mu_coff
        ld      a,4
        call    mu_tone
        ld      a,(zs_mix)              ; tone C on
        and     $FB
        ld      (zs_mix),a
        call    ay_mix
        ld      a,10
        ld      e,d
        jp      ay
mu_coff:
        ld      a,10
        ld      e,0
        call    ay
        jp      ay_mix
mu_drum:
        ld      a,(zs_fxn)
        or      a
        jr      nz,mu_coff              ; (an effect has the noise)
        ld      e,c
        ld      a,6
        call    ay                      ; its period
        ld      a,(zs_mix)              ; noise C on, tone C off
        and     $DF
        or      $04
        ld      (zs_mix),a
        call    ay_mix
        ld      a,b
        and     15
        ld      e,a
        ld      a,10
        jp      ay
mu_chat:
        ; slot 1, channel A: the chatter (sound.c stops the slot for a jingle)
        ld      a,b
        or      a
        jr      z,mu_aoff
        xor     a
        call    mu_tone
        ld      a,(zs_mix)              ; tone A on, noise A off
        and     $FE
        or      $08
        ld      (zs_mix),a
        call    ay_mix
        ld      a,8
        ld      e,d
        jp      ay
mu_aoff:
        ld      a,8
        ld      e,0
        jp      ay

; mu_tone: a tone step (C: A, B: B) to the period registers A, A+1; D its volume
mu_tone:
        push    af
        ld      e,c
        call    ay
        ld      a,b
        and     7
        ld      e,a
        pop     af
        inc     a
        call    ay
        ld      a,b
        rrca
        rrca
        rrca
        and     7
        ld      hl,mu_vols
        add     a,l
        ld      l,a
        jr      nc,mt_1
        inc     h
mt_1:   ld      d,(hl)
        ret

; (tools/mkmus_zx.py's VOLS)
mu_vols:
        defb    0, 3, 5, 6, 7, 8, 9, 13

; void zs_quiet(void): every channel silent, the mixer all off (sound.c, with
; zs_lock set)
_zs_quiet:
        ld      a,(_zs_ay)
        or      a
        ret     z
        ld      a,8
qa_l:   ld      e,0
        push    af
        call    ay
        pop     af
        inc     a
        cp      11
        jr      nz,qa_l
        xor     a
        ld      (zs_fxn),a
        ld      a,(zs_io)
        or      MIX_OFF
        ld      (zs_mix),a
        jp      ay_mix

; uint8_t zs_detect(void): 1 if there's an AY (register 0 reads back what's
; written, twice); the mixer's I/O bits kept as found
_zs_detect:
        ld      a,0
        ld      e,$A5
        call    ay
        ld      bc,AY_REG
        in      a,(c)
        cp      $A5
        jr      nz,zd_no
        ld      a,0
        ld      e,$5A
        call    ay
        ld      bc,AY_REG
        in      a,(c)
        cp      $5A
        jr      nz,zd_no
        ld      a,7
        out     (c),a
        in      a,(c)
        and     $C0
        ld      (zs_io),a
        ld      l,1
        ret
zd_no:  ld      l,0
        ret

; ---- the beeper ---------------------------------------------------------------

beep_frame:
        ld      hl,(_zs_vp+2)           ; the effects' voice only
        ld      a,h
        or      l
        ld      a,32                    ; (the draw queue: 32 units a frame, 24 while
        jr      z,bf_q                  ; there are bursts)
        ld      a,24
bf_q:   ld      (dq_budget),a
        ld      a,h
        or      l
        ret     z
        ld      a,(_zs_vf+1)
        cp      2
        jr      c,bp_next
        dec     a
        ld      (_zs_vf+1),a
        jr      bp_play
bp_next:
        ld      a,(hl)
        ld      (bp_d),a
        inc     hl
        ld      a,(hl)
        ld      (bp_d+1),a
        inc     hl
        ld      a,(hl)                  ; its frames
        or      a
        jr      z,bp_end
        ld      (_zs_vf+1),a
        inc     hl
        ld      a,(hl)
        ld      (bp_a),a
        inc     hl
        ld      (_zs_vp+2),hl
        jr      bp_play
bp_end: ld      hl,0
        ld      (_zs_vp+2),hl
        ret
; a burst of the note (bp_d, bp_a): loud notes only (attenuation under 12);
; one a frame (a frame with two jiffies has one burst)
bp_play:
        ld      a,(_zx_frames)
        ld      hl,bp_last
        cp      (hl)
        ret     z
        ld      (hl),a
        ld      a,(bp_a)
        cp      12
        ret     nc
        ld      hl,(bp_d)
        ld      a,h
        or      l
        ret     z                       ; (a rest)
        ld      a,(dq_left)             ; (the queue's units left this frame: under a
        cp      8                       ; tile's, short)
        ld      de,BEEP_T/45
        ld      b,BEEP_T/220
        jr      nc,bp_long
        ld      de,BEEP_SHORT/45
        ld      b,BEEP_SHORT/220
bp_long:
        ld      (bp_tp),de
        ld      a,b
        ld      (bp_np),a
        ld      a,(_zs_border)
        ld      c,a
        bit     7,h
        jr      nz,bp_noise
        ; a tone ~2.5 octaves up: a half period of d / 16 passes of 45 T (the
        ; note's own is d x 15.6 T), so a few cycles of it in the burst
        ld      b,4
bp_sh:  srl     h
        rr      l
        djnz    bp_sh
        ld      a,h
        or      l
        jr      nz,bp_t1
        inc     l
bp_t1:  ld      (bp_hp),hl
        ld      de,(bp_tp)              ; passes in the burst
bp_tl:  ld      hl,(bp_hp)
bp_th:  dec     de                      ; 6
        ld      a,d                     ; 4
        or      e                       ; 4
        ret     z                       ; 5
        dec     hl                      ; 6
        ld      a,h                     ; 4
        or      l                       ; 4
        jr      nz,bp_th                ; 12
        ld      a,c
        xor     $10
        ld      c,a
        out     ($FE),a
        jr      bp_tl
bp_noise:
        ld      a,(bp_np)               ; toggles, ~220 T apart (measured)
        ld      b,a
bp_nl:  ld      hl,(bp_rnd)             ; xorshift
        ld      a,h
        rra
        ld      a,l
        rra
        xor     h
        ld      h,a
        ld      a,l
        rra
        ld      a,h
        rra
        xor     l
        ld      l,a
        xor     h
        ld      h,a
        ld      (bp_rnd),hl
        and     $10
        xor     c
        ld      c,a
        out     ($FE),a
        ld      a,l
        and     7
        inc     a
bp_nd:  dec     a
        jr      nz,bp_nd
        djnz    bp_nl
        ret

        SECTION data_user
bp_rnd: defw    $ACE1

        SECTION bss_user
_zs_vp: defs    4                       ; each voice's next note (0: off)
_zs_vf: defs    2                       ; jiffies left of its note
_zs_mp: defs    4                       ; each music slot's next step (0: off)
_zs_ml: defs    2                       ; jiffies left of its step
zs_mr:  defs    4                       ; where a call returns
_zs_ay: defs    1                       ; an AY found
_zs_lock: defs  1                       ; sound.c is changing things
_zs_border: defs 1                      ; the border's colour (port FE's low bits)
zs_fxn: defs    1                       ; an effect has the noise
zs_mix: defs    1                       ; the mixer (register 7)
zs_io:  defs    1                       ; its I/O bits, as found
sv_v:   defs    1
sv_vol: defs    1
mu_s:   defs    1
bp_d:   defs    2
bp_a:   defs    1
bp_hp:  defs    2
bp_last: defs   1                       ; the frame of the last burst
bp_tp:  defs    2                       ; this burst's passes (a tone), toggles (noise)
bp_np:  defs    1
