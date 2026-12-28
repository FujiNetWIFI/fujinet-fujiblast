; gs.inc -- where the IIgs's assembly keeps its own (engine.s, gslow.s).
; Bank 0's page 3, up to $03BF (the machine's vectors end it), is the
; engine's direct page, and how the C hands it what to do (gs.h has the
; same offsets).

GDP     = $0300

; the screen: bank 1's; the hardware copies its writes to bank $E1, which
; shows, unless the shadow is off
SCREEN  = $2000
SCB     = $9D00
PALS    = $9E00
LINE_B  = 160

AR_BX   = 28                    ; the arena's first byte across
AR_Y    = 16                    ; and line
ARENA_W = 13
ARENA_H = 11
TILES   = 143

; ---- the direct page: what the C hands over ----
AX      = $10                   ; a rectangle: bytes across, line
AY      = $12
AW      = $14                   ; bytes, lines
AH      = $16
ASRC    = $18                   ; art in bank 0
ACH     = $1A                   ; a character, its style, twice as wide
AST     = $1C
ABIG    = $1E
SHOWING = $20                   ; the screen shows bank 1's: what is drawn goes out
SET     = $22                   ; the palettes: 0 the arena's, 1 the title's, 2 the menus'
PHASE   = $24                   ; the bombs' and duds' frame (0-3)
VBLS    = $26                   ; blanks counted while drawing (a byte)
DREW    = $28                   ; what the last render copied: sprites, rectangles
; the sprites wanted: four words of each
W_ON    = $30
W_X     = $38
W_Y     = $40
W_FR    = $48
W_SE    = $50
W_BIG   = $58
; ---- the engine's own ----
LIFTED  = $60                   ; the sprites are out of bank 1's picture
NDIRTY  = $62
SHON    = $64                   ; $C035 with the shadow on, and off (a byte each)
SHOFF   = $65
T0      = $66
T1      = $68
T2      = $6A
T3      = $6C
CNT     = $6E
ROWS    = $70
DSTP    = $72
ENDY    = $74
NN      = $76                   ; the sprite at hand, times 2
BXX     = $78
WW      = $7A
FGW     = $7C
BGW     = $7E
SKIPY   = $80
CHG     = $82                   ; a bit a sprite: it changed
U0      = $84
U1      = $86
U2      = $88
U3      = $8A
INV     = $8C
TT      = $8E
; ($C0 on is the page's end the machine keeps)
