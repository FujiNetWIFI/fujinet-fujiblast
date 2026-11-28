#!/usr/bin/env python3
"""profile.py -- a profile from pmd85-headless --profile-out (ADDR T-STATES
lines) by label: each address goes to the symbol at or below it in the
build's z88dk map, and a sccz80 local label (i_NN) to the C function the map
says it is in (fnlib.c, fujinet-lib). The asm client's inner labels (SB1,
SX1) count apart from their routine's.

    python3 tools/pmd85/profile.py PROFILE.txt r2r/pmd85/fujiblst.map [N]
"""
import bisect
import re
import sys


def main():
    prof, mapf = sys.argv[1], sys.argv[2]
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    syms = {}
    for line in open(mapf):
        m = re.match(r'^(\S+)\s*=\s*\$([0-9A-F]+)\s*;\s*addr,\s*(\w+),[^,]*,\s*(\S*),\s*(\S*),\s*(\S*)', line)
        if not m:
            continue
        name, a, sect, where = m.group(1), int(m.group(2), 16), m.group(5), m.group(6)
        if a >= 0xC000 or not sect.startswith(('code', 'rodata')) and sect != '':
            continue
        f = re.search(r'::(\w+)::', where)
        label = f.group(1) + '()' if f and where.endswith(tuple('0123456789')) and '.c::' in where else name
        if a not in syms or not name.startswith('i_'):
            syms[a] = label
    addrs = sorted(syms)
    by, total = {}, 0
    for line in open(prof):
        a, t = line.split()
        a, t = int(a, 16), int(t)
        total += t
        i = bisect.bisect_right(addrs, a) - 1
        k = syms[addrs[i]] if i >= 0 else '?'
        by[k] = by.get(k, 0) + t
    print(f"{total} T-states ({total / 2048000:.1f} s of a 2.048 MHz CPU)")
    for k, t in sorted(by.items(), key=lambda kv: -kv[1])[:n]:
        print(f"{100 * t / total:5.1f}%  {k}")


if __name__ == "__main__":
    main()
