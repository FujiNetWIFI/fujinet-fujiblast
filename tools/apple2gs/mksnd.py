#!/usr/bin/env python3
"""mksnd.py -- the Apple IIgs's sounds (gen/apple2gs/gssnd.s) for its
Ensoniq chip: the waves, the effects and jingles (src/atari/sound.c's, the
same tunes and times, with more to them), the round's music
(music/play.txt, tools/mus.py).

    tools/apple2gs/mksnd.py music/play.txt gen/apple2gs/gssnd.s

A track is a list of steps of three bytes, as snd.s plays them: how many
sixtieths (1-124; KEEP added, the wave isn't begun again), an instrument, a
pitch (freq_lo's and freq_hi's). For a length, 0 ends the track; 125 returns
from a pattern; 126 plays the pattern at the next two bytes; 127 goes on at
them. An instrument is a wave, a volume, what it gains a sixtieth and what
the pitch does (in_*'s tables).

With 32 oscillators the chip makes 26320 samples a second: a wave of 256
bytes sounds at F / 131072 of that, and the noise is read at F / 512 of it.
"""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import mus  # noqa: E402

RATE = 894886.25 / 34
SINE, LEAD, BASS, BELL, CHIP, NOISE = range(6)
KEEP = 0x80
END, RET, CALL, JUMP = 0, 125, 126, 127


def wave(parts):
    """256 bytes of these harmonics ((which, how loud), ...); never 0,
    which stops the chip"""
    raw = [sum(amp * math.sin(2 * math.pi * num * idx / 256) for num, amp in parts) for idx in range(256)]
    top = max(map(abs, raw))
    return [max(1, min(255, 128 + round(127 * val / top))) for val in raw]


WAVES = {
    SINE: wave([(1, 1)]),
    LEAD: wave([(1, 1), (2, .45), (3, .3), (4, .12), (5, .1)]),
    BASS: wave([(1, 1), (2, .7), (3, .45), (4, .3), (5, .2), (6, .12)]),
    BELL: wave([(1, 1), (3, .35), (6, .3), (9, .12)]),
    CHIP: wave([(num, 1 / num) for num in range(1, 14, 2)]),    # a robot's square
}


def tone(hertz):
    return round(hertz * 131072 / RATE)


def hiss(hertz):
    """the noise, read at so many samples a second"""
    return round(hertz * 512 / RATE)


def pitch(name):
    return tone(mus.hz(mus.midi(name, name)))


freqs, insts = [], []


def index(table, val, most):
    if val not in table:
        table.append(val)
        if len(table) > most:
            raise SystemExit("mksnd: more than %d of them" % most)
    return table.index(val)


def step(kind, vol, dvol, freq, dfreq, frames, keep=False):
    if not 0 < frames < RET:
        raise SystemExit("mksnd: a step of %d" % frames)
    return [frames | (KEEP if keep else 0), index(insts, (kind, vol, dvol, dfreq), 256),
            index(freqs, max(1, min(65535, freq)), 256)]


def rest(frames):
    return step(SINE, 0, 0, tone(100), 0, frames)


# ---- the effects: two voices each. The Atari's frequencies: 63921 / (2 (N + 1))
def atari(num):
    return tone(63921 / (2 * (num + 1)))


EFFECTS = {
    # a bomb put down: the thud, its fuse lit
    "drop": ([step(BASS, 210, -12, atari(0xC0), -tone(8), 7)],
             [step(NOISE, 60, -8, hiss(9000), 0, 7)]),
    # the blast: a crack, the roar falling away; the floor shaking under it
    "boom": ([step(NOISE, 255, -8, hiss(20000), -28, 6), step(NOISE, 220, -5, hiss(11000), -10, 14, True),
              step(NOISE, 150, -4, hiss(5200), -2, 32, True)],
             [step(SINE, 255, -3, tone(150), -tone(7), 12), step(SINE, 215, -7, tone(62), -tone(.6), 28, True)]),
    "pickup": ([step(BELL, 170, -14, pitch(name), 0, long) for name, long in
                (("G4", 3), ("B4", 3), ("D5", 3), ("G5", 12))],
               [rest(3)] + [step(CHIP, 40, -5, pitch(name), 0, long) for name, long in
                            (("G5", 3), ("B5", 3), ("D6", 10))]),
    "kick": ([step(BASS, 235, -40, tone(240), -tone(22), 5)], [step(NOISE, 120, -34, hiss(12000), 0, 3)]),
    # up and away: a rush of air
    "throw": ([step(NOISE, 60, 14, hiss(4000), 30, 6), step(NOISE, 140, -20, hiss(13000), 20, 7, True)],
              [step(SINE, 60, 6, tone(260), tone(38), 9), step(SINE, 100, -25, tone(640), tone(20), 4, True)]),
    "fizzle": ([step(NOISE, 90, -2, hiss(15000), -6, 34)],
               [step(CHIP, 36, -2, tone(1500), -tone(40), 16)]),
    "die": ([step(CHIP, 150 - 14 * num, -6, atari(val), -tone(4), long) for num, (val, long) in
             enumerate(((60, 4), (72, 4), (85, 4), (100, 5), (121, 6), (144, 6), (170, 8), (200, 12)))],
            [step(LEAD, 110 - 10 * num, -5, atari(val) // 2, -tone(2), long) for num, (val, long) in
             enumerate(((60, 4), (72, 4), (85, 4), (100, 5), (121, 6), (144, 6), (170, 8), (200, 12)))]),
    "beep": ([step(LEAD, 150, -12, pitch("A4"), 0, 8)], []),
    "go": ([step(LEAD, 190, -7, pitch("A5"), 0, 22)], [step(BELL, 110, -4, pitch("A6"), 0, 24)]),
    "select": ([step(BELL, 120, -16, pitch("C5"), 0, 6)], []),
}
NAMES = ["drop", "boom", "pickup", "kick", "throw", "fizzle", "die", "beep", "go", "select"]    # (sound.h's order)

# ---- the jingles: the tune (note, sixtieths), and under it
JINGLES = {
    "title": ("G4 8 C5 8 E5 8 G5 16 E5 8 G5 24 - 8 A5 8 G5 8 E5 8 C6 32",
              "C3 24 G3 24 C3 24 - 8 F3 8 G3 8 G3 8 C3 32"),
    "round": ("C5 6 C5 6 G5 18", "C3 12 G3 18"),
    "win": ("E5 8 G5 8 C6 24 - 4 G5 8 C6 32", "C3 16 G3 24 - 4 G3 8 C3 32"),
    "game": ("C5 8 E5 8 G5 8 C6 16 A5 8 C6 16 G5 8 E5 8 G5 8 C6 40",
             "C3 24 F3 24 A3 16 G3 24 C3 40"),
}


def jingle(text, kind, vol, fall):
    out = []
    words = text.split()
    for name, long in zip(words[::2], map(int, words[1::2])):
        if name == "-":
            out.append(rest(long))
        else:                           # a note, and its fall over the last three
            hold = -max(1, fall * 8 // long) if long > 3 else 0
            out.append(step(kind, vol, hold, pitch(name), 0, long - 3))
            out.append(step(kind, vol // 2, -vol // 8, pitch(name), 0, 3, True))
    if sum(each[0] & 127 for each in out) != sum(map(int, words[1::2])):
        raise SystemExit("mksnd: a jingle's length")
    return out


# ---- the round's music: four voices, a pattern at a time: the bass, the
# drums, the robots, and the robots again behind themselves
def notes(events):
    """runs of one note: (kind, notes a sixtieth)"""
    out = []
    for event in events:
        if event is None:
            if out and out[-1][0] is None:
                out[-1][1].append(None)
            else:
                out.append([None, [None]])
        elif event[2] == 0 or not out or out[-1][0] != event[0]:
            out.append([event[0], [event[1]]])
        else:
            out[-1][1].append(event[1])
    return out


def bass(run):
    kind, vals = run
    if kind != "bass":
        return [rest(len(vals))]
    # (E1 is 41 Hz, which a small speaker hasn't: its overtones, an octave up)
    return [step(BASS, 150, -5, tone(mus.hz(vals[0] + 12)), 0, len(vals))]


def drum(run):
    kind, vals = run
    long = len(vals)
    if kind == "K":
        return [step(SINE, 235, -26, tone(190), -tone(17), long)]
    if kind == "S":
        return [step(NOISE, 130, -18, hiss(14000), -25, long)]
    if kind == "H":
        return [step(NOISE, 44, -13, hiss(25000), 0, long)]
    return [rest(long)]


def chatter(run, loud):
    kind, vals = run
    long = len(vals)

    def vol(val):
        return max(1, round(val * loud))
    if kind is None:
        return [rest(long)]
    if kind == "blip":
        return [step(CHIP, vol(110), -vol(14), tone(mus.hz(vals[0])), 0, long)]
    if kind == "tone":
        return [step(CHIP, vol(100), -vol(3), tone(mus.hz(vals[0])), 0, long)]
    out = []
    if kind in ("sweep", "rise"):       # by the ear: so much of itself a sixtieth
        rate = 1 / 1.08 if kind == "sweep" else 1 / 0.96
        for at in range(0, long, 4):
            here = mus.hz(vals[0]) * rate ** at
            count = min(4, long - at)
            there = here * rate ** count
            here, there = max(110, min(3600, here)), max(110, min(3600, there))
            loudness = vol(max(20, 105 - 4 * at)) if kind == "sweep" else vol(90)
            out.append(step(CHIP, loudness, 0, tone(here), round((tone(there) - tone(here)) / count), count, at > 0))
        return out
    at = 0                              # an arpeggio, a warble: the pitch alone moves
    while at < long:
        end = at
        while end < long and vals[end] == vals[at]:
            end += 1
        out.append(step(CHIP, vol(max(50, 92 - at)), 0, tone(mus.hz(vals[at])), 0, end - at, at > 0))
        at = end
    return out


def music(path):
    song = mus.parse(path)
    patterns, orders = {}, [[], [], [], []]
    behind = song.tempo * 2             # the echo's: two sixteenths
    later = [None] * behind             # (what the last pattern leaves it)
    for turn in range(2):               # (the loop's start hears the song's end)
        orders = [[], [], [], []]
        for name in song.order:
            one, two = mus.frames(song, name, 1), mus.frames(song, name, 2)
            low = [each if each and each[0] == "bass" else None for each in one]
            hits = [each if each and each[0] != "bass" else None for each in one]
            echo = later + two[:-behind]
            later = two[-behind:]
            voices = ([val for run in notes(low) for val in bass(run)],
                      [val for run in notes(hits) for val in drum(run)],
                      [val for run in notes(two) for val in chatter(run, 1)],
                      [val for run in notes(echo) for val in chatter(run, .32)])
            for num, voice in enumerate(voices):
                if sum(each[0] & 127 for each in voice) != len(one):
                    raise SystemExit("mksnd: %s's voices differ in length" % name)
                key = tuple(val for each in voice for val in each)
                if turn:
                    orders[num].append(patterns.setdefault(key, "pat_%d" % len(patterns)))
    return song, patterns, orders


def main():
    src, out = sys.argv[1:3]
    lines = []

    def data(label, vals):
        lines.append(label + ":")
        for idx in range(0, len(vals), 16):
            lines.append("        .byte   " + ", ".join("$%02X" % (val & 255) for val in vals[idx:idx + 16]))

    def track(label, steps):
        data(label, [val for each in steps for val in each] + [END])

    song, patterns, orders = music(src)
    tracks = {"none": []}
    for name in NAMES:
        tracks["fx_%s_a" % name], tracks["fx_%s_b" % name] = EFFECTS[name]
    for name, (tune, under) in JINGLES.items():
        tracks["mus_%s_a" % name] = jingle(tune, LEAD, 170, 60)
        tracks["mus_%s_b" % name] = jingle(under, BASS, 130, 80)
    if len(JINGLES["title"][0].split()) % 2:
        raise SystemExit("mksnd: a jingle's words")
    lines.append("snd_waves:")
    for num in range(NOISE):
        data("wave_%d" % num, WAVES[num])
    for label, steps in tracks.items():
        track("trk_" + label, steps)
    for key, label in patterns.items():
        data(label, list(key) + [RET])
    for num, order in enumerate(orders):
        lines.append("loop_%d:" % num)
        for idx, label in enumerate(order):
            if idx == song.loop:
                lines.append("loop_%d_at:" % num)
            lines.append("        .byte   %d" % CALL)
            lines.append("        .addr   " + label)
        lines.append("        .byte   %d" % JUMP)
        lines.append("        .addr   loop_%d_at" % num)

    def table(label, names):
        lines.append("%s_lo: .lobytes %s" % (label, ", ".join(names)))
        lines.append("%s_hi: .hibytes %s" % (label, ", ".join(names)))
    table("fx_a", ["trk_fx_%s_a" % name for name in NAMES])
    table("fx_b", ["trk_fx_%s_b" % name for name in NAMES])
    table("jin_a", ["trk_mus_%s_a" % name for name in JINGLES])
    table("jin_b", ["trk_mus_%s_b" % name for name in JINGLES])
    table("loops", ["loop_%d" % num for num in range(4)])
    data("in_wave", [each[0] for each in insts])
    data("in_vol", [each[1] for each in insts])
    data("in_dvol", [each[2] for each in insts])
    data("in_dlo", [each[3] for each in insts])
    data("in_dhi", [each[3] >> 8 for each in insts])
    data("freq_lo", freqs)
    data("freq_hi", [each >> 8 for each in freqs])
    head = ["; GENERATED by tools/apple2gs/mksnd.py: do not edit.",
            "        .export snd_waves, fx_a_lo, fx_a_hi, fx_b_lo, fx_b_hi, jin_a_lo, jin_a_hi, jin_b_lo, jin_b_hi",
            "        .export loops_lo, loops_hi, in_wave, in_vol, in_dvol, in_dlo, in_dhi, freq_lo, freq_hi",
            "        .export " + ", ".join(["trk_" + label for label in tracks] + ["loop_%d" % num for num in range(4)]) +
            "    ; (for tools/gsrig/sounds.py)", '        .segment "B0ART"']
    with open(out, "w") as dest:
        dest.write("\n".join(head + lines) + "\n")
    long = sum(sum(val & 127 for val in key[::3]) for name in orders[0] for key, label in patterns.items() if label == name)
    print("%s: %.1f s, %d patterns of %d bytes, %d instruments, %d pitches" % (
        src, long / 60, len(patterns), sum(map(len, patterns)), len(insts), len(freqs)))


if __name__ == "__main__":
    main()
