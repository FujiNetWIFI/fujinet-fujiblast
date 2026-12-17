# Tesla PMD 85

FujiBlast runs on the Tesla PMD 85 (models 1, 2, 2A and 3) with a FujiNet on
its Becker port. It draws the 288×256 screen in mono, or in colour on a
ColorACE or RGBM monitor, and plays on the beeper or a MIF 85. The client is
8080 assembly (`src/pmd85`): the Bally Astrocade's Z80 client
(`src/astrocade`) transcribed routine for routine, on the PMD 85's own screen,
keyboard, clock and sound. The server and the protocol are the other ports'.

![PMD 85 title, waiting room, arena and results, in mono and on a ColorACE](pmd85-preview.png)

## Build

Put z88dk (`zcc`, `z88dk-z80asm`, `z88dk-appmake`) on the PATH, then:

```sh
make pmd85                      # r2r/pmd85/fujiblst.ptp, .bin and .rmm
make pmd85 SERVER=host:9910     # the server used when the lobby gave none
```

The build (`src/pmd85/build.sh`) fetches fujinet-lib for the PMD 85
into `_cache/`. The game uses it only to open and close the socket and for
the appkeys. `fujiblst.rmm` is a PMD 85 ROM module, which can be used with
FujiNet (`tools/pmd85/mkrmm.py`). A model 2 or 2A starts it by itself,
showing LOADING FUJIBLAST... while it loads. A model 3 does the same once it
is in model 2 compatibility (`JUMP FFF0`), and on a model 1 type
`JOB 000001100000`. `fujiblst.ptp` is a PMD 85 tape file; `fujiblst.bin` is
the same program as a raw image for 0000H. Load either the usual way and
start it at 0000H.

The program loads at 0000H and must end by 7D00H on every model (video RAM
is C000H-FFFFH; the PMD 85-1's monitor ROM is at 8000H). The link's reply
page is 7D00H-7DFFH and the stack 7E00H-7FFFH, over the monitor's buffers:
the game never goes back to the monitor (RESET leaves it).
`tools/pmd85/memcheck.py` checks the end against the map after every build;
it is about 9K under.

## Keys

| Key | |
|---|---|
| arrows, `\|<-` up, `->\|` down; or Q A O P | walk |
| SPACE or SHIFT | the button: drop a bomb, choose |
| EOL | end a name, choose |
| K0 | ESC: leave the room; on the room list, back to the title |
| DEL, LEFT arrow | rub out (the name) |
| M | the round's music off, then all the sound off, then all on (kept) |
| C | on the title: the colours, mono, RGBM, ColorACE (kept) |
| S | on the title: the sound, off, beeper, MIF 85 (kept) |
| H | on the title: the help, two pages (how to play and the keys, the powerups), FIRE for the next |

The screens say ESC and FIRE as on the other ports. C and S are kept in the
game's preferences appkey.

## How it works

- **Screen** (`spr.inc`, `arena.inc`, `text.inc`, `gfxa.asm`). The game's
  40×25 character layout is a window of 40 bytes by 200 lines in the middle
  of the screen: the Atari's column is a byte (6 dots). The art is the
  Atari's widened by half (two pixels make three dots), and the bombers are
  drawn for it (`gfx/pmd85/sprites.png`: 12×16, from the generic 8×16 ones
  with the middle widened, a dark visor with eyes; `tools/mkgfx_pmd85.py`).
  - **Tiles** are blitted, each with its attribute.
  - **Bombers** are shifted into a buffer of their own, then XORed on, and
    each one's XORed bytes are kept so it can come off by itself (a tile
    drawn under one takes off only that one). Both loops walk their data
    with the stack pointer. Over something lit a bomber shows inverted.
  - **Seats in mono:** full and half bright, then the same with a shirt of
    the other brightness (in text: inverse).
- **Colour** (`colour.inc`, C on the title). A ColorACE colours a byte
  column of two lines together, from their two attributes; an RGBM monitor
  shows the attributes as four colours. Everything is drawn with its colour
  on every byte of its box in the same go, so a line pair is never half one
  thing's. The tiles' colour art is `tools/pmd85/mkcolart.py`'s.
- **Hidden video RAM.** Columns 48-63 of each video line are never shown.
  Lines 0-47 of them hold the bombers' shift tables (built at the start), so
  a shift is one load.
- **Clock** (`timer.asm`, from the Fuji Battleship port). The 8253's counter 1
  is polled for a 50 Hz count, which the game turns into its 60 Hz jiffies.
  There is no interrupt, so everything slow calls `pmd_tick` within 32 ms.
- **Keyboard** (`pmdio.asm`). All 15 columns are read every pass, so an arrow
  and SPACE can be held together.
- **Link** (`dw.inc`, `net.inc`). An N:TCP socket over the FujiNet's
  DriveWire, a command and the fetch of its reply in one exchange, as the
  CoCo does. The frames are decoded (COBS, the Fletcher sum) and the patches
  applied as the Astrocade does. Reads give up after a second.
- **Sound** (`sound.inc`, `saa.inc`).
  - **The beeper** (`beep.asm`, from the Fuji Battleship port) holds the CPU
    while it plays. In the arena the effects are blips of a few ms, and the
    jingles play on the title, the countdown and the results.
  - **In a round the beeper plays the robots' chatter** (ch2 of
    `music/play.txt`, by `tools/pmd85/mkmus_pmd85.py`), as blips of 5-8 ms:
    one at each note's start, and a few at the steps of an arpeggio, warble or
    sweep. They're kept to the jiffy, and a pass plays one at most, only
    when no effect wants the speaker: a blip missed is dropped, never played
    late. It costs about 4% of the passes.
  - **The red LED** (PC3 of the system 8255) lights for 0.3 s at every
    blast, whatever the sound is set to (the yellow one already follows the
    speaker).
  - **A MIF 85** (an SAA1099 on the application connector, ports ECh-EFh) is
    found at the start by its timer interrupt (the only time interrupts are
    on). It plays the Adam's and MSX's notes (`src/tms9918/tunes.h`, by
    `tools/pmd85/mksaa.py`), stepped a jiffy at a time, so nothing waits on a
    sound.
  - **In a round** the MIF 85 also plays the music (`music/play.txt`, by
    `tools/pmd85/mkmus_pmd85.py`): the bass, the drums and the chatter on
    channels 2-4, beside the jingles' 0 and the effects' 1.
  - **The bass** is an octave up (the SMS's is two) with a pluck, 15 then 12;
    `make pmd85 MIF_OCTAVES=0 MIF_BASS="15 13"` tries another.

## Timing

A 2 MHz 8080 with the video's wait states can't run the game's logic and
draw four bombers every jiffy: in a busy arena a pass takes 3 jiffies. Every
pass is drawn. Each pass runs the jiffies the clock says went by (FRAME's
DT, at most 8; `play.inc`), so our bomber walks at the server's speed however
often the screen is drawn.

The clock must see every wrap of the 8253's counter (32 ms), so the link's
loops, the tile and text drawing and the sprite flush call `pmd_tick`.

Measured in the emulator (below):
- **Four walking:** a pass takes 50-55 ms, and nearly every one moves a
  bomber, 18-19 draws a second.
- **Fewer walking:** up to 38 passes and 25 draws a second.

Where the time goes:

| Part | Share |
|---|---|
| The bombers: shifting them into their kept bytes, XORing them on and off | about a quarter |
| The tiles: the blit `CBL` a tenth, the fuses' animation 5% | about a fifth |
| The link's decoding | a tenth |
| The HUD and the powers panel | 6% |

## The rigs

### In the emulator, against a server

`tools/pmd85/arena.py` plays a build in the arena, using:
- fujinet-go-pmd85-desktop's `pmd85-headless`: a PMD 85-2A with no window,
  in real time, with its own in-process FujiNet. It is looked for in
  `../fujinet-go/fujinet-go-pmd85-desktop/build`, or in `PMD85_HEADLESS`.
- A server of its own on port 9911.
- Three `blastbot`s in its fourth room.

It prints the passes and draws a second, every five seconds, and a profile
of the CPU by label (`tools/pmd85/profile.py`). The counters are always in
the build (`_pmd_passes`, then the draws: the passes that moved a bomber).
Build it for the rig's server without touching `gen/server`:

```sh
make server
DEFSRV=localhost:9911 OUT=/tmp/ar/gen R2R=/tmp/ar bash src/pmd85/build.sh
python3 tools/pmd85/arena.py /tmp/ar/fujiblst --shots /tmp/shots
```

`pmd85-headless` itself takes:
- a binary;
- scripted keys (`--key 300:SPACE`, `--key 300:SHIFT`, `--type 400:PMD`);
- screenshots;
- debugger console commands (`--cmd 1300:"mem _pmd_passes 4"`; an address
  in hex is written `8000h`, a bare number is decimal);
- the debugger's profiler.

See the head of its source (`core/tools/pmd85_headless.c`). Its `--key DEL`
is the host's BackSpace, which isn't the PMD 85's DEL; LEFT rubs out too.

### Offline scenes

A test build starts in a scene instead of the title. It runs on
`src/test.c`'s canned state with no FujiNet or server (`src/pmd85/test.inc`;
the regular build has none of it):

```sh
make pmd85 TEST_SCENE=5                    # r2r/pmd85/fujiblst-scene.ptp
make pmd85 TEST_SCENE=1 TEST_ARG=0x31 TEST_CMODE=1   # kick, speed 3, ColorACE
```

The scenes (`TEST_SCENE`):
1. The arena, our bomber walked by the keys (`TEST_ARG`: b0 kick, b1 glove,
   b4-6 speed), with a blast in the top lane every 240 passes.
2. The waiting room.
3. A round's end.
4. The game's end.
5. Four walking, two rows blasting every 60 passes, for timing (`TEST_ARG`
   1: a sound every 20 passes).
6. Every sound and jingle in turn (`TEST_ARG` 1: on the MIF 85).

`TEST_CMODE`: 0 mono, 1 ColorACE, 2 RGBM. In `pmd85-headless` the passes are
`mem _pmd_passes 2`.
