; zxboot.asm -- the ZX Spectrum's boot and FAR code (zx.h).
;
; The tape (tools/zx/mktap.py) is a BASIC loader, the program (5E00h up, and
; the NIRVANA+ engine at DB09h, one block), then the FAR pages: code compiled
; to run at 1000h, where the FujiNet card's window shows a page of its RAM in
; slot 1. The program loads each with the ROM's LD-BYTES (zx_load_block: the
; card serves the tape's blocks at once) and copies it into a card RAM page
; (zx_card_put).
;
; A FAR function is reached through a stub (tools/zx/mkfar.py: `call
; far_tramp; defb page; defw NAME_far`): far_tramp keeps the caller's slot 1
; page and whether the window was in, puts the window in with the callee's
; page in slot 1, calls it with the stack as a direct call leaves it, and puts
; both back. Slot 2 is fujinet-lib's mailbox and stays its own, so FAR code
; may call the lib, and anything resident. The interrupt never touches either.
;
; The window covers the Spectrum's ROM (0000h-3FFFh): slot 0 is the card's
; ROM, slot 3 its own RAM. Nothing calls the ROM once the boot is done.

        SECTION FARA
        org     $1000
        SECTION FARB
        org     $1000
        SECTION FARC
        org     $1000
        SECTION FARD                    ; (a TEST_SCENE build's test.c)
        org     $1000

        SECTION code_user

        PUBLIC  _zx_load_block, _zx_card_put, _zx_slot1, _zx_map1, far_tramp

        defc    PORT_PAGE_A = $283B
        defc    PORT_CONTROL = $2A3B
        defc    LD_BYTES = $0556
        defc    FS_DEPTH = 8            ; FAR calls inside FAR calls, at most

; uint8_t zx_load_block(void *to, uint16_t len): the tape's next data block
; (flag FFh), with the ROM in (as at boot): 1 if it loaded. The ROM's
; interrupt runs while it loads, so IY is the system variables' for it.
_zx_load_block:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        inc     hl
        ld      b,(hl)          ; to
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; len
        push    ix
        push    iy
        push    bc
        pop     ix
        ld      iy,$5C3A
        ld      a,$FF
        scf
        call    LD_BYTES
        di
        pop     iy
        pop     ix
        ld      l,0
        ret     nc
        inc     l
        ret

; void zx_card_put(uint8_t page, const void *from): 4K into card RAM page
; through slot 1 (the window as it was after)
_zx_card_put:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)          ; page
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; from
        ld      (_zx_slot1),a
        ld      bc,PORT_PAGE_A
        out     (c),a
        ld      bc,PORT_CONTROL
        in      a,(c)
        and     1
        push    af              ; was the window in?
        ld      a,1
        out     (c),a
        ex      de,hl
        ld      de,$1000
        ld      bc,$1000
        ldir
        pop     af
        ld      bc,PORT_CONTROL
        out     (c),a
        ret

; uint16_t zx_map1(uint16_t want) __z88dk_fastcall: page L in slot 1 with the
; window in (H 1) or out (H 0); the result is what was (as it takes it), for
; putting back. A resident routine reading a FAR page's data maps it so, and
; puts back what was before it returns.
_zx_map1:
        ld      a,(_zx_slot1)
        ld      e,a             ; the page that was
        ld      a,l
        ld      (_zx_slot1),a
        ld      bc,PORT_PAGE_A
        out     (c),a
        ld      bc,PORT_CONTROL
        in      a,(c)
        and     1
        ld      d,a             ; the window that was
        ld      a,h
        out     (c),a
        ex      de,hl           ; L the page, H the window that were
        ret

; the stub's call: (SP) -> page, target; under it the caller's return
far_tramp:
        pop     hl
        ld      b,(hl)          ; the page
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; the target
        pop     hl              ; the caller's return
        push    de
        ex      de,hl
        ld      hl,(fs_ptr)     ; a frame: the return, the window, slot 1
        dec     hl
        ld      (hl),d
        dec     hl
        ld      (hl),e
        push    bc
        ld      bc,PORT_CONTROL
        in      a,(c)
        and     1
        dec     hl
        ld      (hl),a
        ld      a,(_zx_slot1)
        dec     hl
        ld      (hl),a
        ld      (fs_ptr),hl
        pop     af              ; (A the page)
        ld      (_zx_slot1),a
        ld      bc,PORT_PAGE_A
        out     (c),a
        ld      bc,PORT_CONTROL
        ld      a,1
        out     (c),a
        pop     hl
        call    ft_jp           ; the target sees its arguments as a direct call leaves them
        push    hl              ; (the result: L, HL or DEHL)
        push    de
        ld      hl,(fs_ptr)
        ld      a,(hl)
        ld      (_zx_slot1),a
        ld      bc,PORT_PAGE_A
        out     (c),a
        inc     hl
        ld      a,(hl)
        ld      bc,PORT_CONTROL
        out     (c),a
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      (fs_ptr),hl
        ld      (ft_ret),de
        pop     de
        pop     hl
        push    hl
        ld      hl,(ft_ret)
        ex      (sp),hl
        ret
ft_jp:  jp      (hl)

        SECTION data_user
fs_ptr:         defw    fs_stack + FS_DEPTH * 4

        SECTION bss_user
_zx_slot1:      defs    1
ft_ret:         defs    2
fs_stack:       defs    FS_DEPTH * 4
