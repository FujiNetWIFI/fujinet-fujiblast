#!/usr/bin/env python3
"""mkmus_pmd85.py -- FujiBlast's in-play music (music/play.txt, tools/mus.py)
for the MIF 85's SAA1099 (src/pmd85/saa.inc): three voices, the channels
the jingles (0) and the effects (1) leave free.

  voice 2, channel 2   ch1's bass and kick (a falling thump)
  voice 3, channel 3   ch1's snare and hat, on noise generator 1 (its own
                       rate: the effects' noise is generator 0)
  voice 4, channel 4   ch2, the robots' chatter

A voice's stream is records of 4 bytes, as mksaa.py's notes (jiffies,
octave or bit 7 + a noise rate, offset, amplitude), and the controls,
jiffies 0: 0,1,lo,hi a call (one level), 0,2,0,0 a return, 0,3,lo,hi a
jump. A pattern's channel is a subroutine (the same data once); each voice
calls them in the song's order, then jumps back to the loop's bar.

The bass is shifted up OCTAVES (default 1: E1 is 41 Hz, 82 Hz after; the
SAA1099 plays it as written too, down to 30.6 Hz), at ATTACK for its first
2 jiffies, then SUSTAIN (amplitudes 0-15; the Intellivision's pluck).

The beeper (sound.inc) gets the chatter alone, as pitched blips: CPU
tones of a few ms (beep.asm blocks), one at each note's start, and for an
arpeggio, a warble or a sweep a few more at its steps; a rise one every
row. BCHAT lists the bars, 0 the end, BCLOOP the loop's place in it; a
bar is records of 4 bytes: the jiffies to the next (0: the bar's end),
the half-period and the count of pmd_tone (0: none).

usage: mkmus_pmd85.py music/play.txt OUT.inc [OCTAVES [ATTACK SUSTAIN]]"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import mus  # noqa: E402
import saa  # noqa: E402

BASS = (15, 12)                 # the amplitudes (0-15): attack, sustain
KICK = 11
SNARE = (11, 8, 6)              # a jiffy each
HAT = 5
CHAT = {0: 0, 1: 3, 2: 5, 3: 6, 4: 7, 5: 8, 6: 9}     # the NES's volume 0-6
RATE_S, RATE_H = 1, 0           # noise rates: 15.6 kHz, 31.3 kHz
MAXN = 250
BLIP_MS = 8                     # the beeper's chatter: a note's blip,
STEP_MS = 5                     #  a step's (arpeggios, warbles, sweeps)
MAX_STEPS = 3                   #  the steps after a note's blip, at most
RISE_CAP = 2500.0               # beep.asm's loops go up to ~4 kHz, coarsely


def amp(v):
    return v | v << 4


def note(hz, v):
    if v == 0:
        return (0, 0, 0)
    o, n = saa.tone(hz)
    return (o, n, amp(v))


def vol(k, steps):
    for until, v in steps:
        if k < until:
            return v
    return steps[-1][1]


def bass(ev, octaves, loud):
    if ev is None or ev[0] in ("S", "H"):
        return (0, 0, 0)
    kind, nt, k = ev
    if kind == "K":
        return note((220.0, 140.0)[k], KICK)
    return note(mus.hz(nt) * 2 ** octaves, loud[0] if k < 2 else loud[1])


def drums(ev):
    if ev is None or ev[0] not in ("S", "H"):
        return (0, 0, 0)
    kind, _, k = ev
    if kind == "S":
        return (0x80 | RATE_S, 0, amp(SNARE[k]))
    return (0x80 | RATE_H, 0, amp(HAT))


def chat(ev):
    if ev is None:
        return (0, 0, 0)
    kind, nt, k = ev
    hz = mus.hz(nt)
    if kind == "blip":
        return note(hz, CHAT[vol(k, ((2, 6), (4, 3), (999, 0)))])
    if kind == "tone":
        return note(hz, CHAT[vol(k, ((2, 6), (999, 4)))])
    if kind in ("arp", "arpmaj", "warble"):
        return note(hz, CHAT[5])
    k &= ~1                             # slides: a step every other jiffy
    if kind == "sweep":
        return note(max(140.0, hz / 1.08 ** k), CHAT[max(1, 6 - k // 4)])
    if kind == "rise":
        return note(min(3500.0, hz / 0.96 ** k), CHAT[vol(k, ((24, 5), (999, 6)))])
    raise SystemExit("no chatter voice for %r" % kind)


def chat_hz(ev):
    kind, nt, k = ev
    hz = mus.hz(nt)
    k &= ~1
    if kind == "sweep":
        return max(140.0, hz / 1.08 ** k)
    if kind == "rise":
        return min(RISE_CAP, hz / 0.96 ** k)
    return hz


def blips(evs, tempo):
    """The beeper's chatter of a bar: (jiffy, hz, ms) each."""
    out, steps, last, prev = [], 0, -9, None
    for j, ev in enumerate(evs):
        if ev is None:
            prev = None
            continue
        kind, _, k = ev
        hz = chat_hz(ev)
        if k == 0:
            out.append((j, hz, BLIP_MS))
            steps, last = 0, j
        elif kind == "rise":
            if k % tempo == 0:
                out.append((j, hz, STEP_MS))
        elif (kind not in ("blip", "tone") and hz != prev and steps < MAX_STEPS
              and j - last >= 2):
            out.append((j, hz, STEP_MS))
            steps, last = steps + 1, j
        prev = hz
    return out


def tone(hz, ms):
    """beep.asm's pmd_tone for hz, ms: (half-period, count), as sound.inc's TONE."""
    return max(1, round(36458 / hz) - 8), max(2, round(hz * ms / 500))


def bar(evs, tempo):
    """A bar's records: (jiffies to the next, half, count), the first at 0."""
    bl = blips(evs, tempo)
    if not bl or bl[0][0] != 0:
        bl.insert(0, (0, None, 0))
    recs = []
    for i, (j, hz, ms) in enumerate(bl):
        n = (bl[i + 1][0] if i + 1 < len(bl) else len(evs)) - j
        if not 1 <= n <= 120:
            raise SystemExit("mkmus_pmd85: a chatter gap of %d jiffies" % n)
        recs.append((n, *(tone(hz, ms) if hz else (0, 0))))
    return tuple(recs)


def steps(recs):
    out = []
    for r in recs:
        if r[2] == 0:
            r = (0, 0, 0)
        if out and tuple(out[-1][1:]) == r and out[-1][0] < MAXN:
            out[-1][0] += 1
        else:
            out.append([1, *r])
    return out


def main():
    src, out = sys.argv[1], sys.argv[2]
    octaves = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    loud = tuple(map(int, sys.argv[4:6])) if len(sys.argv) > 5 else BASS
    song = mus.parse(src)
    voices = (lambda e1, e2: [bass(e, octaves, loud) for e in e1],
              lambda e1, e2: [drums(e) for e in e1],
              lambda e1, e2: [chat(e) for e in e2])
    subs = [{}, {}, {}]
    order = [[], [], []]
    for name in song.order:
        e1, e2 = mus.frames(song, name, 1), mus.frames(song, name, 2)
        if len(e1) != len(e2):
            raise SystemExit("%s: bar %s's channels differ in length" % (src, name))
        for v in range(3):
            key = tuple(map(tuple, steps(voices[v](e1, e2))))
            if key not in subs[v]:
                subs[v][key] = "MUS%d_%d" % (v + 2, len(subs[v]))
            order[v].append(subs[v][key])

    lines = ["; GENERATED by tools/pmd85/mkmus_pmd85.py from %s: edit that, not this." % src,
             "; MUSV2-4: voices 2-4's streams (saa.inc): notes, then 0,1 call, 0,2 return,",
             "; 0,3 jump."]
    size = 0
    for v in range(3):
        top = "MUSV%d" % (v + 2)
        lines.append(top + ":")
        for lab in order[v]:
            lines.append("        DB      0,1")
            lines.append("        DW      " + lab)
        lines.append("        DB      0,3")
        lines.append("        DW      %s+%d" % (top, 4 * song.loop))
        size += 4 * (len(order[v]) + 1)
        for key, lab in subs[v].items():
            lines.append(lab + ":")
            for n, o, f, a in key:
                lines.append("        DB      %d,%03XH,%03XH,%03XH" % (n, o, f, a))
            lines.append("        DB      0,2,0,0")
            size += 4 * (len(key) + 1)
    bars, border = {}, []
    for name in song.order:
        key = bar(mus.frames(song, name, 2), song.tempo)
        if key not in bars:
            bars[key] = "BCH_%d" % len(bars)
        border.append(bars[key])
    lines += ["; BCHAT: the beeper's chatter (sound.inc): the bars, 0 the end;",
              "; a bar's records: jiffies to the next (0: the end), half, count."]
    lines.append("BCHAT:")
    for i, lab in enumerate(border):
        if i == song.loop:
            lines.append("BCLOOP:")
        lines.append("        DW      " + lab)
    lines.append("        DW      0")
    bsize = 2 * (len(border) + 1)
    for key, lab in bars.items():
        lines.append(lab + ":")
        for n, half, cnt in key:
            lines.append("        DB      %d" % n)
            lines.append("        DW      %d" % half)
            lines.append("        DB      %d" % cnt)
        lines.append("        DB      0")
        bsize += 4 * len(key) + 1
    open(out, "w").write("\n".join(lines) + "\n")

    jiffies = sum(len(song.patterns[n]) for n in song.order) * song.tempo
    print("music: %d bars, %.1f s a loop at 60 Hz, %d bytes, %s subroutines, bass %+d octave, %d/%d"
          % (len(song.order), jiffies / 60, size, "+".join(str(len(s)) for s in subs), octaves,
             loud[0], loud[1]))
    print("beeper chatter: %d bytes, %d bars, %d blips"
          % (bsize, len(bars), sum(1 for k in bars for r in k if r[1])))


if __name__ == "__main__":
    main()
