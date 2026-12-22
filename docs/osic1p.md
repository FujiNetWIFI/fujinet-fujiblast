# Ohio Scientific Challenger 1P

FujiBlast runs on the Challenger 1P (and Superboard II) with the FujiNet C1P
card: a `.65d` disk the card's CONFIG boots. It draws with the character ROM's
own glyphs, in the 630 board's colours when there is one, and plays the 630's
tone. The client is the shared C (`src/*.c`) with the C1P's platform code
(`src/osic1p`), its per-byte link loops and keyboard scan in 6502 assembly.
The server and the protocol are the other ports'.

## Build

```sh
make osic1p-dist SERVER=fujinet.online:9910   # build/osic1p/fujiblst.65d
```

- **Toolchain:** cc65 (`cl65`, `ca65`, `ld65`).
- **Library:** fujinet-lib with the osic1p target (`FNLIB_OSI`, default `~/Workspace/fnlib-osic1p`; not on fujinet-lib main yet, so osic1p isn't in `PLATFORMS`).
- **Two programs, one source:** `OSI_LAYOUT` 24 (the stock 24x24 screen) or 48 (the Series II's 48x12). `tools/osi/build.sh` builds both from scratch and packs them behind a boot track (`tools/osi/boot.s`, Battleship's) that asks the card for the layout CONFIG saved and loads that program. `make PLATFORMS=osic1p OSI_LAYOUT=48 osic1p` builds one (`r2r/osic1p/fujiblst.bin`).
- **Memory:** the program loads at $1000 and runs to the C stack under $8000, so it needs the card's RAM at $2000-$7FFF (an 8K C1P). $0200-$0FFF holds the screen's shadow, the link's buffers and the shared modules' variables (`LOWBSS`, cleared at start-up); zero page is all the program's (`src/osic1p/fujiblst.cfg`). Each layout ends near $7520.
- **Generated:** `tools/mkgfx_osi.py` turns `gfx/osi/art.txt` (glyph codes and colours) into `gen/osic1p`; `tools/mkmus_osi.py` the round's music.
- **`SERVER=host:port`** is the server played when the lobby gave none. **`TEST_SCENE=n`** builds an offline scene in (`src/test.c`).

## Run

Put `fujiblst.65d` where CONFIG can mount it, mount it in drive A and boot it.
ESC at the room list or the title puts CONFIG back as drive A and restarts the
ROM, whose D boots CONFIG (with fujinet-firmware #2839; before it, the game
again).

With no C1P at hand, `tools/osirig/play.sh [24|48] [color] [--local]` plays it
in the FujiNet Go OSI desktop's GNOME app on a profile of its own, against the
live server; `--local` against a private one with the live server's house bots.

## Keys

| Key | |
|---|---|
| W A S D, joystick 1 (and 4-7, which share its wires) | walk |
| SPACE, joystick 1's fire | bomb (again on your own bomb, with the glove: throw); start, pick |
| A / D in the room | the host's rounds, fewer / more |
| RETURN | name, rooms |
| letters, digits, RUB OUT | the name |
| ESC | leave the room; at the room list or the title: quit to CONFIG |
| M | sound: all, effects only, none |

The keyboard is a matrix only the program reads: `src/osic1p/kb.s` reads all of
it once a jiffy (longer than a key's bounce), latching what went down, so a tap
shorter than a pass still counts. Joystick 1 is wired into row 7, as the 600
board has it.

## Screen

- **Glyphs:** the C1P can't redefine its characters, so everything is the ROM's: pillars solid blocks, bricks a checkerboard, a bomb the ball with a fuse, flames thick bars, power-ups their letters (F, B, S, K, G), the bombers the little man (standing, striding). The title's word is a 3x6-pixel font in half blocks (48x12) or quarter blocks (24x24).
- **Colour:** with a 630 and CONFIG's screen in colour. The 630 draws a cell's background as a dim version of its colour, so a coloured cell is a tile of it: grey pillars (inverted white), red bricks, yellow fire, power-ups on their colours, the bombers in their seats' (white, red, cyan, yellow). Text is plain (white on black). With no colour, the other players' bombers are their seat digits.
- **48x12** (a cell three times as tall as it is wide): a tile is 3x1 cells (square); the arena is columns 1-39 of rows 0-10 between two walls, the stats in columns 41-47, the names, wins and clock on row 11. A bomber moves a third of a tile across, a tile down.
- **24x24:** a tile is 1x2 cells; the arena is columns 1-13 of rows 1-22 in a frame, the clock, names, round and stats in columns 16-23. A bomber moves a tile across, half a tile down.
- **The other screens** are the shared 40x25 laid onto the C1P's: on 48x12 the 40 columns from column 4 and the rows mapped onto 12 (no screen uses two that land on one row), a BIG row's characters every other column; on 24x24 the middle 24 columns, a BIG row's 20 from column 2. Hooks in `menus.c` and `screens.c` move the room list's columns and shorten two texts.
- **Drawing:** every cell goes straight to the screen and into a shadow; a bomber is one cell over the others, put back from the shadow when it moves. Text goes to the shadow only and its rows out once a frame (the shared screens clear a row and write it again every pass, which straight to the screen would flicker).

## Sound

The 630's tone generator: one square wave of 49152 / N Hz, no volume. One voice by
turns: an effect, else a jingle, else the round's music, which keeps its time
underneath. The effects and jingles are the Adam's and MSX's (`src/tms9918/tunes.h`)
on this clock; a fade is a shorter note, noise a divisor drawn at random every
jiffy. The music is `music/play.txt`'s ch1 (its drums and its bass, three octaves
up). No 630, no sound: the 600's own DAC shares $DF00 with the keyboard.

## Network

The H89's link (`src/h89/nstrans.c`) on the card's pipe at $C200: the FujiNet's
TCP socket, FujiBus packets written whole and their replies gathered over the
passes that follow, never waited on (a STATUS every 2 jiffies, a READ of only the
bytes waiting, a WRITE of the frames queued). SLIP, the COBS and the Fletcher sum
are `src/osic1p/nsfast.s`. The pipe's registers are read and written with plain
`LDA`/`STA` (an NMOS 6502's indexed access reads too, and a read takes a byte).

## Speed

A pass is a jiffy of logic; one that comes late is made up without drawing (the
H89's loop), so the game keeps real time. The clock is the card's millisecond
`TICK` (the C1P has no interrupt and its frame can't be read). In the rig, live
against three bots: 60 passes a second, 33-46 of them drawn; the bench scene
(four walking, two rows blowing up every second): 56 drawn.

## Testing

`tools/osirig` drives the FujiNet Go OSI desktop's headless runner (its emulated
C1P with the card and the in-process FujiNet), built with a few more steps by
`mkprobe.py` (hold and release keys, read memory, a rate, record the sound),
against a private fujiblastd in a network namespace:

```sh
tools/osirig/rig.sh tools/osirig/scenarios/game.steps OUT   # BOTS=3 PREFS=3 (48x12 colour) ...
tools/osirig/matrix.sh      # every scenario in all four screen settings
tools/osirig/sheets.sh      # every screen as contact sheets (build/osirig/sheets)
```

`PREFS` is CONFIG's saved screen (0 24x24, 1 48x12, 2 and 3 the same in colour);
`BOTS`, `NAME`, `ROOM`, `PROXY` (`cut 45`, `drop`, `burst 250`) as the script
says. The scenarios: `game`, `screens`, `walk`, `cut`, `drop`, `burst`, `leave`,
`sound`, `live`, `title`, and on `TEST_SCENE` disks `scene`, `scenewait`,
`sceneres`, `bench`.

## Not tested here

A real C1P, the 1.97 MHz speed-up, the Superboard III's 32x28 (it runs the
24x24 program), and PAL. Quitting to CONFIG waits for the card's firmware to
have #2839.
