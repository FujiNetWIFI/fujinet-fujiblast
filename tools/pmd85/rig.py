#!/usr/bin/env python3
"""rig.py -- run a PMD 85 build headless in z88dk-ticks (an 8080, no PMD 85
around it) and look at the screen: a test scene drawn, and how long a pass
of the game takes.

    make pmd85 PMD85_SOFT_TIMER=1 TEST_SCENE=1 PMD85_SP=0xC000
    python3 tools/pmd85/rig.py r2r/pmd85/fujiblst-soft OUT.png [CYCLES]

Scenes (src/test.c): 1 the arena, 2 the waiting room, 3 a round's end, 4 the
game's end, 5 four walking (the timing one). The build must have
PMD85_SOFT_TIMER (ticks has no 8253: the soft clock counts its own waits)
and its stack out of the way (a test scene's build ends past 8000H). With
CFLAGS_EXTRA=-DPMD85_NODRAW frame_wait never draws: a pass of logic alone.
With CFLAGS_EXTRA=-DNO_APPKEYS instead of TEST_SCENE: the title screen (the
appkeys would wait on the FujiNet for ever).

ticks has no keyboard (its odd ports read FFH: no key down) and no Becker
port. OUT.png is the whole 288x256 screen, twice the size: full-bright
dots light, half-bright grey. The pass counts (plat.c's, test builds only)
and the cycles per pass that weren't the soft clock's waits are printed.
"""
import os
import re
import subprocess
import sys
import tempfile

WAIT_CYCLES = 1455 * 24         # timer.asm's soft frame (FRAME_LOOPS loops)


def render(ram, out):
    from PIL import Image
    im = Image.new("RGB", (288 * 2, 256 * 2))
    px = im.load()
    colour = {0x00: (235, 255, 235), 0x40: (120, 150, 120), 0x80: (255, 200, 200), 0xC0: (150, 100, 100)}
    for y in range(256):
        for b in range(48):
            v = ram[0xC000 + y * 64 + b]
            c = colour[v & 0xC0]
            for k in range(6):
                if v >> k & 1:
                    x = (b * 6 + k) * 2
                    for dx in (0, 1):
                        for dy in (0, 1):
                            px[x + dx, y * 2 + dy] = c
    im.save(out)


def main():
    base, out = sys.argv[1], sys.argv[2]
    cycles = int(sys.argv[3]) if len(sys.argv) > 3 else 30000000
    with tempfile.TemporaryDirectory() as tmp:
        dump = os.path.join(tmp, "ram.bin")
        subprocess.run(["z88dk-ticks", "-m8080", "-pc", "0", "-counter", str(cycles), "-output", dump,
                        base + ".bin"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ram = open(dump, "rb").read()
    render(ram, out)
    mp = open(base + ".map").read()

    def word(name):
        m = re.search(r"^_%s\s*=\s*\$([0-9A-F]+)" % name, mp, re.M)
        if not m:
            return None
        a = int(m.group(1), 16)
        return ram[a] | ram[a + 1] << 8

    passes, draws, waits = word("pmd_passes"), word("pmd_draws"), word("pmd_waits")
    if passes:
        work = cycles - waits * WAIT_CYCLES
        print(f"{passes} passes, {draws} drawn; {work / passes:.0f} cycles a pass "
              f"({work / passes / 1750:.1f} ms; a jiffy is 16.7)")
    print(f"{out}: the screen after {cycles} cycles")


if __name__ == "__main__":
    main()
