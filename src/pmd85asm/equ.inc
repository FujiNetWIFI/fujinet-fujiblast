; equ.inc -- the PMD 85's screen and keys, the modules' entries, FujiBlast's
; own numbers. The protocol's are in proto.inc (tools/o2/mkproto.py from
; src/proto.h), the art's in artequ.inc (the same from gen/pmd85/gfxcodes.h).
;
; Names follow the Astrocade's (src/astrocade/src/equ.inc) wherever the
; logic is transcribed, so the two read side by side.

; ---- the screen ------------------------------------------------------------------
; Video RAM C000H-FFFFH: 256 lines of 64 bytes, 48 shown; a byte is six
; dots, bit 0 the leftmost, bits 6-7 the attribute. The game's screen is a
; window of 40 bytes by 200 lines (25 rows of 8) at byte 4, line 28 (the C
; client's src/pmd85/pmd85.h).
VRAM    EQU     0C000H
WXB     EQU     4               ; the window's first byte
WYT     EQU     28              ;  and line
WLINE0  EQU     VRAM+WXB+WYT*64 ; window line 0, byte 0
ROWS    EQU     25              ; text rows of 8 lines

; styles: the attribute (bits 6-7) | 1 for inverse
ST_FULL EQU     00H
ST_HALF EQU     40H
ST_INV  EQU     01H
ST_HINV EQU     41H

; the arena: the HUD on row 0, a 4-line wall, 13 x 11 tiles of 2 bytes by
; 16 lines from byte 9, line 12; the powers' counts on the left
AR_BYTE EQU     9
AR_LINE EQU     12

; ---- input -------------------------------------------------------------------------
D_UP    EQU     01H             ; INDIR bits (pmdio.asm's pmd_dir)
D_DOWN  EQU     02H
D_LEFT  EQU     04H
D_RIGHT EQU     08H
K_NONE  EQU     0FFH            ; EVKEY: a key that went down (ASCII capitals,
K_ENT   EQU     0DH             ;  digits), or: EOL
K_CLR   EQU     1BH             ;  K0: leave
K_BACK  EQU     08H             ;  DEL, LEFT
K_MUTE  EQU     'M'             ;  (FRAME takes it, but not while a name is typed)

; ---- sounds (src/platform-specific/sound.h), then the jingles ----------------------
SND_DROP   EQU  0
SND_BOOM   EQU  1
SND_PICKUP EQU  2
SND_KICK   EQU  3
SND_THROW  EQU  4
SND_FIZZLE EQU  5
SND_DIE    EQU  6
SND_BEEP   EQU  7
SND_GO     EQU  8
SND_SELECT EQU  9
MUS_TITLE  EQU  10
MUS_ROUND  EQU  11
MUS_WIN    EQU  12
MUS_GAME   EQU  13

; ---- the link ------------------------------------------------------------------------
NK_READ  EQU    1               ; NKIND: the transaction out
NK_STATUS EQU   2
NK_WRITE EQU    3
NL_LINK  EQU    1               ; NLINK: the socket is open
NL_JOINED EQU   2               ;   HELLO sent: at a table
NL_HEARD EQU    4               ;   a commit came since
EV_STATE EQU    1               ; NEVT: what this frame's step brought
EV_ERROR EQU    2
EV_LOST  EQU    4
EV_NOANS EQU    8               ;   no state in JOIN_WAIT frames
TX_HELLO EQU    01H             ; TXF: what the next WRITE carries
TX_ACT   EQU    02H
TX_MOVE  EQU    04H
TX_CREDIT EQU   08H
TX_PING  EQU    10H
TX_RESYNC EQU   20H
TX_TABLES EQU   40H
TX_BYE   EQU    80H
MF_MAP   EQU    01H             ; MFLAGS: the patches since the arena looked
MF_BOOM  EQU    02H
MF_FIZZ  EQU    04H
MF_MOVERS EQU   08H
FL_ROOM  EQU    01H             ; FLAGS: key 0x10 holds our server and table
FL_TEST  EQU    02H             ;   an offline test scene: the link is quiet
FL_MUTE  EQU    04H             ;   all sound off
FL_NOLP  EQU    08H             ;   (the Astrocade's: no music loop)
FL_TYPE  EQU    10H             ;   a name is being typed: M is a letter

; ---- the screens at a table (src/main.c) ---------------------------------------------
S_NONE  EQU     0
S_WAIT  EQU     1
S_ARENA EQU     2
S_ROUND EQU     3
S_GAME  EQU     4

; ---- the boot's messages (boot.inc MSG; b7 on FAIL's: the room forgotten) -----------
M_JOIN   EQU    0
M_NOANS  EQU    1
M_LOST   EQU    2
M_NOROOM EQU    3
M_VERSION EQU   4
M_CONN   EQU    5
M_QUIET  EQU    6               ; (none)

NONE    EQU     0FFH
MAX_TABLES EQU  8
MOVE_EVERY EQU  4               ; jiffies between our moves, at least
JOIN_WAIT EQU   600             ; frames for the first state before giving up
