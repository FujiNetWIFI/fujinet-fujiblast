# Tesla PMD 85

FujiBlast runs on the Tesla PMD 85 (models 1, 2, 2A and 3) with a FujiNet on
its Becker port. It draws the 288×256 screen in mono; a colour monitor shows
it in its mono attributes. The server, the protocol and the shared client
(`src/*.c`) are the other ports'.

![PMD 85 title, waiting room, arena and results](pmd85-preview.png)

## Build

Put z88dk (`zcc`, `z88dk-z80asm`, `z88dk-appmake`) on the PATH, then:

```sh
make pmd85                      # r2r/pmd85/fujiblst.ptp and fujiblst.bin
make pmd85 PMD85_SOFT_TIMER=1   # r2r/pmd85/fujiblst-soft.*: no 8253 (see Timing)
make pmd85 SERVER=host:9910     # the server used when the lobby gave none
```

The build fetches fujinet-lib 5.1.0 for the PMD 85 into `_cache/` (the
Becker port bus). `fujiblst.ptp` is a PMD 85 tape file; `fujiblst.bin` is the
same program as a raw image for 0000H. Load either the usual way and start
it at 0000H.

The program loads at 0000H and must end by 7E00H on every model (video RAM
is C000H-FFFFH; the PMD 85-1's monitor ROM is at 8000H). It sets its own stack
at 7E00H-7FFFH, over the monitor's buffers: the game never goes back to the
monitor (RESET leaves it). `tools/pmd85/memcheck.py` checks the end against
the map after every build; it is about 0.5K under.

## Keys

| Key | |
|---|---|
| arrows, `\|<-` up, `->\|` down; or Q A O P | walk |
| SPACE | the button: drop a bomb, choose |
| EOL | end a name, choose |
| K0 | ESC: leave the room |
| DEL, LEFT arrow | rub out (the name) |
| M | sound off and on (asm client on a MIF 85: music off, all off, on) |
| C | on the title, asm client: the colours, mono, RGBM, ColorACE (kept) |
| S | on the title, asm client: the sound, off, beeper, MIF 85 (kept) |

The screens say ESC and FIRE as on the other ports.

## How it works

- **Screen** (`src/pmd85/gfx.c`, `gfxa.asm`). The game's 40×25 character
  layout is a window of 40 bytes by 200 lines in the middle of the screen: the
  Atari's column is a byte (6 dots). The art is the Atari's widened by half
  (two pixels make three dots), and the bombers are drawn for it
  (`gfx/pmd85/sprites.png`: 12×16, from the generic 8×16 ones with the middle
  widened, a dark visor with eyes; `tools/mkgfx_pmd85.py`). Tiles are blitted. The bombers are
  XORed on, and each one's XORed bytes are kept so it can come off by itself
  (a tile drawn under one takes off only that one); over something lit a
  bomber shows inverted. The seats are full and half
  bright, then the same with a shirt of the other brightness (in text:
  inverse).
- **Hidden video RAM.** Columns 48-63 of each video line are never shown.
  They hold the bombers' shift tables (lines 0-47), the bytes each bomber
  XORed (48-63) and the link's 256-byte ring (64-79): 1.2K the program's 32K
  doesn't have to give.
- **Clock** (`timer.asm`, from the Fuji Battleship port). The 8253's counter 1
  is polled for a 50 Hz count, which the game turns into its 60 Hz jiffies.
  There is no interrupt, so everything slow calls `pmd_tick` within 32 ms.
- **Keyboard** (`pmdio.asm`). All 15 columns are read every pass, so an arrow
  and SPACE can be held together (a column as it was costs little).
- **Link** (`nstrans.c`, `pmdio.asm`). An N:TCP socket over the FujiNet's
  DriveWire, a command and the fetch of its reply in one exchange, as the
  CoCo does. fujinet-lib opens and closes it and does the appkeys. Reads give
  up after a second. The bytes go straight from the port into the ring, and
  the COBS decoding and the Fletcher sum are 8080 code (`nst_cobs` in
  `pmdio.asm`): in C they took a third of the arena's time. So are two of
  `net.c`'s loops, behind `PLAT_NET_ASM` (`neta.asm`, after the Astrocade's
  link): a patch frame's applying and a frame's encoding for sending, 2.7
  times faster than sccz80's C (2.4 for the patches, 5.7 for sending).
- **Sound** (`sound.c`, `beep.asm` from the Fuji Battleship port). The beeper
  holds the CPU while it plays: in the arena the effects are blips of a few
  ms, and the jingles play on the title, the countdown and the results. There
  is no music in play. The asm client (`src/pmd85asm`) also plays on a
  MIF 85 (an SAA1099 on the application connector, ports ECh-EFh): found at
  the start by its timer interrupt (the only time interrupts are on), chosen
  with S on the title (off, beeper, MIF 85; kept in its preferences appkey),
  the Adam's and MSX's notes (`src/tms9918/tunes.h`, by
  `tools/pmd85/mksaa.py`) stepped a jiffy at a time, so nothing waits on a
  sound (`saa.inc`). In a round it plays the music too (`music/play.txt`,
  by `tools/pmd85/mkmus_pmd85.py`: the bass, the drums and the chatter on
  channels 2-4, beside the jingles' 0 and the effects' 1); there M turns
  the music off first, then all the sound, then both on again. The bass is
  an octave up (the SMS's is two) with a pluck, 15 then 12; `make pmd85asm
  MIF_OCTAVES=0 MIF_BASS="15 13"` tries another.

## Timing

A 2 MHz 8080 with the video's wait states can't run the game's logic and
draw four bombers every jiffy: in a busy arena a pass takes 4-6 jiffies.
Every pass is drawn, and play.c steps our bomber (and the deaths' and the
dropped bomb's clocks) by the jiffies the pass took (`PLAT_WALK_ELAPSED`,
as the Amiga does), so it walks at the server's speed however often the
screen is drawn. (The H89 and the CoCo run a pass of logic for every jiffy
instead, drawing only when caught up: here that hardly ever drew.)

The clock must see every wrap of the 8253's counter (32 ms), so the link's
loops, the tile and text drawing and the sprite flush call `pmd_tick`; in
the arena it keeps 1199 jiffies of 1200 (measured in the emulator, below).

`PMD85_SOFT_TIMER=1` is for a PMD 85 whose 8253 reads unreliably. It counts
time only while it waits, so with drawing to do the game runs slower than
real time.

## The rigs

### In the emulator, against a server

`tools/pmd85/arena.py` plays a build in the arena: fujinet-go-pmd85-desktop's
`pmd85-headless` (a PMD 85-2A with no window, in real time, with its own
in-process FujiNet; looked for in `../fujinet-go/fujinet-go-pmd85-desktop/build`,
or `PMD85_HEADLESS`), a server of its own on port 9911 and three `blastbot`s
in its fourth room. It prints the passes and draws a second, every five seconds, and a
profile of the CPU by C function (`tools/pmd85/profile.py`). The counters
need a build with them:

```sh
make server
make pmd85 CFLAGS_EXTRA=-DPMD85_STATS SERVER=localhost:9911
python3 tools/pmd85/arena.py r2r/pmd85/fujiblst --shots /tmp/shots
make pmd85 SERVER=localhost:9910   # (SERVER sticks, in gen/server)
```

`pmd85-headless` itself takes a binary, scripted keys (`--key 300:SPACE`,
`--type 400:PMD`), screenshots, debugger console commands (`--cmd
1300:"mem _pmd_passes 4"`) and the debugger's profiler; see the head of its
source (`core/tools/pmd85_headless.c`).

In the arena with four players (the start of a round is the busiest), a
pass takes 30-40 ms and the arena is drawn 7-10 times a second; it was 50 ms
and 6 before the link's decoding went to asm.

The asm client (`src/pmd85asm`) has its counters always; arena.py's head
says how to build it for the rig. Its draws are the passes that moved a
bomber. With four walking a pass takes 50-55 ms, and nearly every one
draws: 18-19 a second, twice the C client's. With fewer walking it reaches
38 passes and 25 draws a second. The time goes to the bombers (a quarter:
shifting them into their kept bytes, XORing them on and off), the tiles (a
fifth: the blit `CBL` a tenth, the fuses' animation 5%), the link's decoding
(a tenth), and the HUD and the powers panel (6%).

### The asm client's offline scenes

A test build of the asm client starts in a scene instead of the title, on
`src/test.c`'s canned state with no FujiNet or server
(`src/pmd85asm/test.inc`; the regular build has none of it):

```sh
make pmd85asm TEST_SCENE=5                    # r2r/pmd85asm/fujiblst-scene.ptp
make pmd85asm TEST_SCENE=1 TEST_ARG=0x31 TEST_CMODE=1   # kick, speed 3, ColorACE
```

1 the arena, our bomber walked by the keys (`TEST_ARG`: b0 kick, b1 glove,
b4-6 speed), a blast in the top lane every 240 passes; 2 the waiting room;
3 a round's end; 4 the game's end; 5 four walking, two rows blasting every
60 passes, for timing (`TEST_ARG` 1: a sound every 20 passes); 6 every
sound and jingle in turn (`TEST_ARG` 1: on the MIF 85). `TEST_CMODE`: 0
mono, 1 ColorACE, 2 RGBM. In `pmd85-headless` the passes are
`mem _pmd_passes 2`.

### Without the PMD 85: z88dk-ticks

`tools/pmd85/rig.py` runs a build in z88dk-ticks (a bare 8080) and saves its
screen as a PNG. It also prints how long a pass took. Use the soft clock, a
test scene (`src/test.c`) and a stack out of the way (a test build doesn't
fit a PMD 85):

```sh
make pmd85 PMD85_SOFT_TIMER=1 TEST_SCENE=1 PMD85_SP=0xC000
python3 tools/pmd85/rig.py r2r/pmd85/fujiblst-soft arena.png
```

Scene 5 is the four-walkers timing scene.
`CFLAGS_EXTRA=-DPMD85_NODRAW` times a pass that doesn't draw.
`CFLAGS_EXTRA=-DNO_APPKEYS`, with no `TEST_SCENE`, shows the title (the
appkeys would wait for a FujiNet that isn't there).
