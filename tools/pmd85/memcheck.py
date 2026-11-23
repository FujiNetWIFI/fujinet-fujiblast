#!/usr/bin/env python3
"""memcheck.py MAP TOP -- the PMD 85 build's end (z88dk's __tail: code,
data and BSS) must be under TOP: the monitor keeps its stack at 7FFFH and
its buffers from 7F00H, so the stack needs the room between."""
import re
import sys

mapfile, top = sys.argv[1], int(sys.argv[2], 0)
tail = None
for line in open(mapfile):
    m = re.match(r"__tail\s*=\s*\$([0-9A-Fa-f]+)", line)
    if m:
        tail = int(m.group(1), 16)
if tail is None:
    sys.exit(f"{mapfile}: no __tail")
room = top - tail
print(f"pmd85: the program ends at {tail:04X}H, {room} bytes under {top:04X}H")
if room < 0:
    sys.exit("pmd85: too big")
