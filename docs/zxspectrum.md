# ZX Spectrum

FujiBlast runs on the ZX Spectrum 48K, 128K, +2, +2A and +3 with the FujiNet
ZX Spectrum card. It is a tape the card's CONFIG boots. The screen is the
NIRVANA+ engine's 8x2 multicolour; there is AY music and sound where there is
an AY, and beeper effects on a bare 48K. The client is the shared C (`src/*.c`)
with the Spectrum's platform code and its hot paths in Z80 assembly
(`src/zxspectrum`). The server and the protocol are the other ports'.

Powered by NIRVANA+ (the NIRVANA+ ENGINE by Einar Saukas, as z88dk carries
it). Its licence asks for that credit; it is on the title screen too.

## Build

```sh
tools/z80/mkfnlib.sh ~/Workspace/fnlib-zx build/fnlib-zx zxspectrum   # once (make does it too)
make zxspectrum                  # r2r/zxspectrum/fujiblst.tap
make zxspectrum SERVER=host:9910 # the server used when the lobby gave none
```

- **Toolchain:** z88dk with zsdcc (from the defoogi container through `tools/z80/z88dk`); `m4` on the host makes the engine (`src/zxspectrum/nirvana.asm.m4` -> `gen/zxspectrum/nirvana.asm`).
- **Library:** fujinet-lib with the Spectrum's bus (`FNLIB_ZX`, default `~/Workspace/fnlib-zx`: the zx-dev branch, not merged yet). The game uses the card's own calls (`fuji_zx_model`, `fuji_zx_reset`, `fujinet-zxspectrum.h`), which the branch had at 6540097 and dropped after; build against that commit (`git archive 6540097` into a folder, `FNLIB_ZX=` it).
- **Generated:**
  - `tools/drawart_zx.py` draws `gfx/zx/*.png` (`--preview DIR` renders mock screens);
  - `tools/mkgfx_zx.py` writes `gen/zxspectrum/` (tiles, sprite frames, the pre-shifted frames, the logo);
  - `tools/mkmus_zx.py` writes the round's music;
  - `tools/zx/mkfar.py` writes the far-call stubs.
- **Tape:** `tools/zx/mktap.py` makes it: a BASIC loader (`CLEAR 24575: LOAD ""CODE: RANDOMIZE USR 24576`), the program and the engine as one block, then the far pages as 4K data blocks. It fails if the program runs into the engine or a page passes 4K.
- **`TEST_SCENE=n`** builds an offline scene in (see Testing), its code (`test.c`) in a FAR page of its own (D). `touch src/test.c` before going back to a normal build: the Makefile doesn't see the define change. A normal build has no scenes (`PLAT_NO_TEST`).

## Run

Put `fujiblst.tap` where the card can mount it and boot it from CONFIG. Tapes
boot only on the card's development firmware (fujinet-firmware #2721) until
that reaches master.

With no Spectrum at hand, `tools/zxrig/play.sh` plays it in a MAME window: the
card and a fujinet-pc, on the live server (fujinet.online:9910). `--local`
plays on a private server here instead, with the live server's house bots
(1, 2 and 3 bots in three rooms);
`--model spectrum` is the 48K (beeper), the default `spec128` has the AY. The
name is kept between runs. Close the window or press Ctrl-C to end. In MAME,
the arrows and Left Ctrl are the card's Kempston, and Left Shift is CAPS SHIFT
(BREAK is Left Shift + SPACE).

## Keys

| Key | |
|---|---|
| Q A O P, 5 6 7 8, CAPS SHIFT + 5-8, Kempston | walk |
| SPACE, Kempston fire | bomb (again on your own bomb, with the glove: throw); start, pick |
| O / P in the room | the host's rounds, fewer / more |
| ENTER | RETURN (name, rooms) |
| letters, digits, DELETE | the name |
| BREAK (CAPS SHIFT + SPACE), EDIT | leave the room; in the room list or on the title: back to CONFIG |
| M | sound: all, effects only, none |

The keyboard and the joystick are read every frame by the frame interrupt
(`keys.asm`), so a quick tap between two of the game's passes still counts;
the full scan runs only when the half-rows or the joystick read otherwise
than the frame before. The Kempston is found at start-up (a floating bus
means none).

## Screen

- **Engine:** NIRVANA+ (`nirvana_cfg.m4`: wide draw and wide sprites, `TOTAL_ROWS` 22).
  - Its interrupt draws six sprites in the top border, then races the beam to give rows 1-22 two colours for every 8x2 block. Row 0 and row 23 are plain.
  - The 48K's timing or the 128K's is set from the model the card reports. The +2A and +3 get the 128K's timing plus two more delay passes (`NV_TP3`): with the 128K's alone the first blocks of each band land a line early in MAME.
- **Layout:** the Adam's 32x24:
  - the HUD on row 0;
  - the 13x11 arena in rows 1-22 from column 5 (tiles 16x16);
  - the wall in columns 4 and 31 and row 23;
  - the stats in columns 0-3.
  - The other screens put a 40-column layout's rows into 32 columns.
  - Menus are bright blue paper with bright inks: a block's ink and paper share BRIGHT.
- **Bombers:** engine sprites 0-3.
  - On a character boundary a bomber is a 16x16 tile; off one, a 24x16 wide sprite from frames pre-shifted 2, 4 and 6 pixels (card RAM page C). They walk in 2-pixel steps.
  - Each has two images, so a new one is never drawn where the old one still shows. The ink is the seat's colour for each 2-line band, the paper the floor's.
  - Over anything but bare floor (its own bomb, flames, a pickup), the image is merged with the tile under it (`sprite.asm`).
- **Drawing:**
  - The arena's tiles and the sprites' moves go through a queue (`dq.asm`) that the engine's interrupt hook draws after the beam race. A tile goes by the engine's `drawT` (1,712 T); an animation whose phases differ only in their attributes (the flames, the pickups: `tile_anim_attr`) writes just its 16 attributes.
  - There the beam is in the bottom border and interrupts are off, and the engine draws its sprites over whatever is drawn there before the beam shows it.
  - A move is the sprite's new record, then what its old place showed, in one frame: no trails, no half moves. Only the 8x2 blocks the new box doesn't cover are put back (`sprite.asm`'s `rb_move`), a column at a time from the arena's map, a few hundred T for a step; a move that leaves most of its old box (a jump, a bomber gone) puts its tiles back whole.
  - The hook's budget is counted in units of ~200 T: a tile 9, its attributes 5, a move its blocks, 2 a column and 3. 32 a frame (24 while a 48K's beeper bursts).
  - The queue is a ring of 4-byte entries in page 5Fh (BASIC's, dead once the program runs).

## Sound

- **AY** (every 128K, +2, +2A, +3, or a 48K's interface; found by reading a register back), played from the frame interrupt so notes keep time:
  - jingles on channel A;
  - effects on channel B, or the noise mixed on B;
  - the round's music (`music/play.txt`, `tools/mkmus_zx.py`, 1,257 bytes):
    - ch1 on channel C: the bass one octave up (82 Hz and over), the kick a falling thump, snare and hat on the noise while no effect has it;
    - ch2, the chatter, on channel A. A jingle ends the loop.
  - `tunes.h`'s notes are pitched for the 128's 1.7734 MHz clock (`TUNE_HZ`).
- **Beeper** (no AY): the effects only, as bursts.
  - The engine's interrupt takes four fifths of every frame, so a beeper sounds only in the rest. Each frame of an effect gets 2-3.5K T of it, ~2.5 octaves up (a few cycles of the pitch) or of noise.
  - The jingles and the music are AY only.
- `zxsnd.asm` plays; `sound.c` starts and stops things under a lock the interrupt respects. No DI: one over the interrupt would cost the engine a frame.

## Link

- **Mailbox:** `src/zxspectrum/nstrans.c` is the SMS's mailbox machine on the card's mailbox (2000h, in the card's window), never waited on: a STATUS a frame at most, a READ of the bytes waiting, queued WRITEs.
- **Paging:** the lib's `fn_page_in`/`fn_page_out` page the mailbox in and out. fujinet-lib opens and closes the socket and reads and writes the appkeys.
- **Asm:** decoding (COBS, the Fletcher sum) and building a frame are `nsfast.asm`'s.

## Memory

| Range | |
|---|---|
| 0000-3FFF | the ROM, or the card's window: slot 1 (1000h) a far page, slot 2 (2000h) the mailbox |
| 4000-5AFF | the screen |
| 5F00-5FFF | the draw queue's ring |
| 6000-D4FF | the program: code, constants, data, variables (about 1.5K free) |
| under DB09 | the stack |
| DB09-FF61 | NIRVANA+ (its IM 2 table at FE00) |

The cold code is in the card's RAM, 4K pages loaded from the tape at start-up and run through slot 1 by far-call stubs (`zxboot.asm`'s `far_tramp`; constants stay resident). Pages:
- D0: the menus and the screens;
- D1: the appkeys' code and the logo;
- D2: the sprite frames, and shifted (`sprite.asm` and the big bomber map it);
- D3: a `TEST_SCENE` build's scenes and checks.

## Speed

The game gets the ~13.5K T a frame the engine leaves. Its logic counts 60ths (every fifth frame twice); a pass stands for as many as went by, up to 8 (shared `PLAT_STEPS`), so the game keeps time down to 7.5 passes a second.

**Asm hot paths:**
- the bombers' sprites: their images made, merged with the tiles under them a column at a time (`zx_merge`), moved;
- a tile drawn (`gfx_tile`: queued, the bombers over it told, on the animation list);
- the other seats' layout (`PLAT_SEATS_ASM`);
- our own walker (`PLAT_MV_ASM`, `walk.asm`; `tools/movetest/mvparity.c`: 24,000 jiffies the same as the C) and its jiffies a pass, the stick to a direction (`PLAT_WALK_ASM`; `tools/movetest/pwparity.c`: 16,000 passes the same as play.c's `try_dirs`);
- frames sent (`PLAT_SEND_ASM`) and a frame's patches applied (`PLAT_PATCH_ASM`);
- the map compared only where the commits since the last look touched it (`PLAT_MAP_SPAN`);
- the key scan, the animation and the HUD's changed characters.

**In MAME against three bots** (`tools/zxrig/rate.py` on the `live` and `walk` scenarios: the 12 seconds after the round starts):
- live play: about 10 passes a second on every model (8-9 walking); a pass costs ~80K T (`tools/zxrig/passes.py`);
- the busiest offline scene (four walkers and two rows blowing up every second): 122 passes in its run.

**The interrupt hook:** its time was measured with `ZX_PROF_CYC=1` (the trace tagged with the CPU's cycles) and `tools/zxrig/hookslack.py`. It starts ~55.2K T after the interrupt on a 48K (~56.0K T on a 128K), leaving ~14.3K (~14.7K) T. The worst frames left 1.5-2.5K T on the 48K, 128K and +2A.

## Testing

`tools/zxrig/run.sh SCENARIO TAP [--model DRIVER]`:
- **Setup:** MAME with the card (a tree grafted with the card's `emu/apply.sh`), a private fujinet-pc and, with `; server N`, a private fujiblastd with N bots: never the real server.
- **Driver:** the scenario's steps (`tools/zxrig/scenarios/*.steps`, the card's zxtext format).
- **Guard:** fails a frame where the engine's interrupt didn't run exactly once.
- **Headers:** `; model`, `; realtime`, `; wav`, `; server N`, `; name`, `; noname`, `; rooms`, `; proxy cut|drop|burst ARG` (`tools/rigs/*proxy.py` in front of the server).
- **Profiling:** `ZX_PROF=1 ZX_PROF_FROM=s ZX_PROF_UNTIL=s` traces for `tools/zxrig/prof.py`; with `ZX_PROF_CYC=1` (the CPU's cycles on each line), `tools/zxrig/passes.py` splits a pass's T-states by group, the hook's too, and `tools/zxrig/hookslack.py` times the hook. A traced run is slower than the server: take rates from an untraced one (`tools/zxrig/rate.py`).

**Scenarios:**
- **live:** a live game.
- **walk:** a live game, our bomber walking.
- **game:** a whole game: three rounds' results, the final, back to the room.
- **menus:** the name typed, a room picked from the server's list, the rounds changed, BREAK out to CONFIG.
- **cut:** the link cut mid-round (CONNECTION LOST, the seat back).
- **drop:** our first frame lost (HELLO again).
- **burst:** the server's bytes in bursts.
- **sound / titlesnd:** recorded.
- **title, scene:** the title, and an offline scene (`make zxspectrum TEST_SCENE=1..5`).
- **trail:** scene 5 built with `TEST_ARG=2`: every second the arena's blocks outside the sprites (and the bombs on the move) against the map; `zx_trail_bad` must be 0.
- **merge:** scene 5 built with `TEST_ARG=4`: `zx_merge` against the merge done block by block, at boxes all over a map of every tile kind, before the scene; `zx_merge_bad` must be 0.
- **engine:** M0's engine test (`tools/zx/enginetest`).

In MAME: the live game and the engine test pass on the 48K, 128K, +2, +2A and +3; the other scenarios on the 48K, with the sound and burst runs on the 128K too and burst on the +2A.

## Not done

- A lobby client for the Spectrum. The server lists one under the lobby's "spectrum" when `FUJIBLAST_CLIENT_ZXSPECTRUM` is set.
- Tapes on the card's release firmware.
