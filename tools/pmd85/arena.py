#!/usr/bin/env python3
"""arena.py -- a PMD 85 build played in the arena, headless, against a real
server: how many passes and draws a second it manages, and where the time
goes.

    make server
    make pmd85 CFLAGS_EXTRA=-DPMD85_STATS SERVER=localhost:9911
    python3 tools/pmd85/arena.py [r2r/pmd85/fujiblst] [--shots DIR] [--seconds S]
                                 [--keep-profile FILE]

(the pass counters, and the rig's own server; SERVER is remembered in
gen/server, so give the usual one again at the next build). The asm client
always has its counters (its draws: the passes that moved a bomber); build
it for the rig without touching gen/server:

    DEFSRV=localhost:9911 OUT=/tmp/ar/gen R2R=/tmp/ar bash src/pmd85asm/build.sh
    python3 tools/pmd85/arena.py /tmp/ar/fujiblst

It runs fujinet-go-pmd85-desktop's pmd85-headless (PMD85_HEADLESS, or the
sibling checkout's build): a PMD 85-2A in real time with its own FujiNet,
the build loaded at 0000H. The script starts a server of its own on port
9911 (fresh rooms, nobody else's game in them), and three bots
(server/blastbot) sit at its fourth room ("HUMANS ONLY", blast4) and start a game
when the PMD sits down with them: the script types a name, takes that
room, then walks and drops bombs while the counters are read every 5
seconds and the CPU is profiled (tools/pmd85/profile.py groups the profile
by C function).

The room list and timings are the local server's (server/fujiblastd); the
frames are the PMD's 50 Hz ones.
"""
import os
import re
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
HEADLESS = os.environ.get("PMD85_HEADLESS", os.path.join(
    ROOT, "..", "fujinet-go", "fujinet-go-pmd85-desktop", "build", "core", "pmd85-headless"))

PORT = 9911             # the rig's own server
START = 1300            # frames: by then the round is on
STEP = 250              # 5 s between counter reads


def main():
    args = sys.argv[1:]
    base, shots, seconds, keep = "r2r/pmd85/fujiblst", None, 30, None
    while args:
        a = args.pop(0)
        if a == "--shots":
            shots = args.pop(0)
        elif a == "--seconds":
            seconds = int(args.pop(0))
        elif a == "--keep-profile":
            keep = args.pop(0)
        else:
            base = a
    end = START + seconds * 50
    mp = open(base + ".map").read()
    if not os.path.exists(os.path.join(ROOT, "gen", "server")) or \
            open(os.path.join(ROOT, "gen", "server")).read().strip() != f"localhost:{PORT}":
        print(f"arena.py: (is the build's server localhost:{PORT}? gen/server says otherwise;"
              " an asm build with DEFSRV doesn't use it)")
    if not re.search(r"^_pmd_passes\s", mp, re.M):
        sys.exit("arena.py: no pass counters in this build (CFLAGS_EXTRA=-DPMD85_STATS)")

    reads = len(range(START, end + 1, STEP))
    cmd = [HEADLESS, "--load", base + ".bin", "--symbols", base + ".map", "--frames", str(end + 10),
           "--key", "300:SPACE", "--type", "400:PMD", "--key", "430:EOL",
           "--key", "600:DOWN", "--key", "640:DOWN", "--key", "680:DOWN", "--key", "720:SPACE",
           "--profile", str(START)]
    f = START
    while f < end - 130:                # a walk round a square, a bomb on the way
        cmd += ["--key", f"{f}:RIGHT:25", "--key", f"{f + 30}:SPACE", "--key", f"{f + 35}:LEFT:25",
                "--key", f"{f + 65}:DOWN:25", "--key", f"{f + 95}:UP:25"]
        f += 130
    for f in range(START, end + 1, STEP):
        cmd += ["--cmd", f"{f}:mem _pmd_passes 4"]
    if shots:
        os.makedirs(shots, exist_ok=True)
        for f in range(START, end + 1, STEP * 2):
            cmd += ["--shot", f"{f}:{os.path.join(shots, f'f{f}.ppm')}"]
    quiet = dict(stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    server = subprocess.Popen([os.path.join(ROOT, "server", "fujiblastd"), "-stream", f":{PORT}"], **quiet)
    time.sleep(0.5)
    bots = subprocess.Popen([os.path.join(ROOT, "server", "blastbot"), "-addr", f"localhost:{PORT}",
                             "-table", "blast4", "-n", "3", "-start", "4", "-games", "1"], **quiet)
    try:
        run(cmd, shots, keep, reads)
    finally:
        bots.terminate()
        server.terminate()


def run(cmd, shots, keep, nreads):
    with tempfile.TemporaryDirectory() as tmp:
        prof = os.path.join(tmp, "prof.txt")
        # (FujiNet's log capture takes over stdout: the output comes out
        # through it, prefixed, on either stream)
        r = subprocess.run(cmd + ["--profile-out", prof], capture_output=True, text=True)
        out = r.stdout + r.stderr
        reads = re.findall(r"^(?:\[fujinet\] )?[0-9A-F]{4}  ([0-9A-F]{2}) ([0-9A-F]{2}) ([0-9A-F]{2}) ([0-9A-F]{2})",
                           out, re.M)
        # (only the reads asked for: other lines can look like them)
        counts = [(int(a, 16) | int(b, 16) << 8, int(c, 16) | int(d, 16) << 8)
                  for a, b, c, d in reads][:nreads]
        print("every 5 s:  passes/s  draws/s  ms a pass")
        for (p0, d0), (p1, d1) in zip(counts, counts[1:]):
            p, dr = (p1 - p0) & 0xFFFF, (d1 - d0) & 0xFFFF
            print(f"            {p / 5:8.1f}  {dr / 5:7.1f}  {5000 / p if p else 0:9.1f}")
        sys.stdout.flush()
        if keep and os.path.exists(prof):
            import shutil
            shutil.copy(prof, keep)
        if os.path.exists(prof):
            subprocess.run([sys.executable, os.path.join(HERE, "profile.py"), prof, cmd[4], "25"])
    if shots:
        try:
            from PIL import Image
            for n in sorted(os.listdir(shots)):
                if n.endswith(".ppm"):
                    p = os.path.join(shots, n)
                    Image.open(p).save(p[:-4] + ".png")
                    os.remove(p)
        except ImportError:
            pass


if __name__ == "__main__":
    main()
