#!/usr/bin/env python3
"""sounds.py -- a script for rig.sh that records the IIgs's sounds, each
alone: the ten effects, the four jingles, the round's music (all of it). They
are started by poking snd.s's voices while the title stands.

    tools/gsrig/sounds.py > SCRIPT
"""
import os

here = os.path.dirname(os.path.abspath(__file__))
at = {}
for row in open(os.path.join(here, "../../build/apple2gs/link.lbl")):
    words = row.split()
    at.setdefault(words[2][1:], int(words[1], 16))


def start(voice, label):
    print("poke %d 0" % (at["s_left"] + voice))
    print("poke %d %d" % (at["s_lo"] + voice, at[label] & 255))
    print("poke %d %d" % (at["s_hi"] + voice, at[label] >> 8))


print("until @test_hook+1 0xC3 900\nwait 320")
effects = "drop boom pickup kick throw fizzle die beep go select".split()
for num, name in enumerate(effects):
    start(0, "trk_fx_%s_a" % name)
    start(1, "trk_fx_%s_b" % name)
    print("wav 75 fx-%d-%s.wav" % (num, name))
for name in ("title", "round", "win", "game"):
    start(2, "trk_mus_%s_a" % name)
    start(3, "trk_mus_%s_b" % name)
    print("wav %d jingle-%s.wav" % ({"title": 170, "round": 60, "win": 120, "game": 160}[name], name))
for num in range(4):
    start(4 + num, "loop_%d" % num)
print("wav 1600 music.wav")
