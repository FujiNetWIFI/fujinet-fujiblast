#!/usr/bin/env bash
# rig.sh STEPS OUTDIR -- FujiBlast's Challenger 1P rig: a scenario on the C1P
# disk in the rig's runner (tools/osirig/mkprobe.py: FujiNet Go OSI's headless
# runner, the emulated C1P with the FujiNet card and the in-process FujiNet,
# with steps to hold keys and read memory), against a private fujiblastd in a
# network namespace: never the live server, which isn't even reachable from
# it.
#
# The runner boots CONFIG from the card, which mounts the disk from the SD
# folder; scenarios/boot.inc does that, and STEPS go on from the game's
# start. In STEPS, "shot @/NAME.ppm" writes OUTDIR/NAME.png, and "include
# FILE" takes the steps of scenarios/FILE.
#
# Env:
#   DISK    the disk (default build/osic1p/fujiblst-rig.65d: tools/osi/build.sh
#           with SERVER=127.0.0.1:$FB_PORT)
#   PREFS   CONFIG's saved screen: 0 24x24 (default), 1 48x12, 2 24x24 in
#           colour, 3 48x12 in colour (the 630 board is always there)
#   BOTS    house bots at table dev1 (blastbot; the first is its host and
#           starts once BOTS + 1 are seated); unset: no server at all
#   NAME    the player's name appkey (default OSI; - for none: the game asks)
#   ROOM    the room appkey: dev1 (default), - for one with no table (the game
#           lists the server's rooms), none for no appkey (the disk's server)
#   PROXY   KIND [ARG]: the room through tools/rigs/<KIND>proxy.py on FB_PORT + 1:
#           "cut SECS" (the link cut once, SECS after the start), "drop" (our
#           first frame lost), "burst MS" (the server's bytes held, let through
#           every MS)
#   TMO     seconds before the runner is stopped (default 600)
#   LIVE_OK 1: a disk built for the live server all the same (a boot test: the
#           live server can't be reached from the namespace)
#   FB_PORT the private server's port (default 9951)
#   OSI     the desktop's tree (default ~/Workspace/fujinet-go-osi-desktop, built
#           in build-gnome)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
STEPS=$(realpath -m "$1")
OUT=$(realpath -m "$2")
FB_PORT=${FB_PORT:-9951}
DISK=$(realpath -m "${DISK:-$REPO/build/osic1p/fujiblst-rig.65d}")
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
PROBE=$REPO/build/osirig/osiprobe
[ -x "$PROBE" ] && [ "$PROBE" -nt "$HERE/mkprobe.py" ] ||
    python3 -I "$HERE/mkprobe.py" "$OSI" "$PROBE"
[ -f "$DISK" ] && [ -f "$STEPS" ] || { echo "rig.sh: need $DISK and $STEPS" >&2; exit 2; }
if grep -aq "fujinet.online" "$DISK" && [ -z "${LIVE_OK:-}" ]; then
    echo "rig.sh: $DISK plays the live server (SERVER=127.0.0.1:$FB_PORT tools/osi/build.sh)" >&2
    exit 2
fi
rm -rf "$OUT"
mkdir -p "$OUT/data/fujinet/SD/FujiNet"
cp "$DISK" "$OUT/fujiblst.65d"
# the lobby's appkeys (creator 1, app 1): the name (key 0), the room (key 10h)
KEYS=$OUT/data/fujinet/SD/FujiNet
NAME=${NAME:-OSI}
ROOM=${ROOM:-dev1}
ROOM_PORT=$FB_PORT
[ -z "${PROXY:-}" ] || ROOM_PORT=$((FB_PORT + 1))
[ "$NAME" = - ] || printf '%s' "$NAME" > "$KEYS/00010100.key"
if [ "$ROOM" = none ]; then
    :
elif [ "$ROOM" = - ]; then
    printf 'tcp://127.0.0.1:%s/' "$ROOM_PORT" > "$KEYS/00010110.key"
else
    printf 'tcp://127.0.0.1:%s/?table=%s' "$ROOM_PORT" "$ROOM" > "$KEYS/00010110.key"
fi
# the steps: the boot's, then the scenario's
cat "$HERE/scenarios/boot.inc" "$STEPS" |
awk -v dir="$HERE/scenarios" '$1 == "include" {
        while ((getline line < (dir "/" $2)) > 0) print line; next } { print }' |
sed "s|@/|$OUT/|g" > "$OUT/steps.in"
# @symbol@: its address in the program of PREFS's layout (the build's map)
MAP=$REPO/build/fujiblst-osic1p-$(( ${PREFS:-0} % 2 ? 48 : 24 )).map
python3 -I - "$MAP" "$OUT/steps.in" "$OUT/steps" <<'PY'
import re, sys
syms = {}
for line in open(sys.argv[1]):
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+[A-Z]+", line):
        syms[name] = addr[2:]
text = open(sys.argv[2]).read()
def sub(m):
    if m.group(1) not in syms:
        sys.exit("rig.sh: no symbol %s in the map" % m.group(1))
    return syms[m.group(1)]
open(sys.argv[3], "w").write(re.sub(r"@([A-Za-z_][A-Za-z0-9_]*)@", sub, text))
PY
if [ -n "${BOTS:-}" ]; then
    ( cd "$REPO/server" && go build -o "$OUT/fujiblastd" ./cmd/fujiblastd &&
      go build -o "$OUT/blastbot" ./cmd/blastbot )
fi
FNLIB=$OSI/tools/fujinet/work/out/libfujinet.so
export OUT PROBE FNLIB FB_PORT ROOM_PORT BOTS="${BOTS:-}" TMO="${TMO:-600}" PREFS="${PREFS:-0}"
export PROXY="${PROXY:-}" PROXIES=$REPO/tools/rigs
unshare -rn bash -c '
    ip link set lo up
    trap "kill -9 \$(jobs -p) 2>/dev/null; true" EXIT
    if [ -n "$BOTS" ]; then
        "$OUT/fujiblastd" -stream "127.0.0.1:$FB_PORT" -seed 7 -bots "" > "$OUT/server.log" 2>&1 &
        for i in $(seq 40); do ss -ltn | grep -q ":$FB_PORT " && break; sleep 0.25; done
        if [ -n "$PROXY" ]; then
            set -- $PROXY
            python3 -I "$PROXIES/${1}proxy.py" "$ROOM_PORT" "$FB_PORT" ${2:-} > "$OUT/proxy.log" 2>&1 &
            for i in $(seq 40); do ss -ltn | grep -q ":$ROOM_PORT " && break; sleep 0.25; done
        fi
        if [ "$BOTS" -gt 0 ]; then
            "$OUT/blastbot" -addr "127.0.0.1:$FB_PORT" -table dev1 -n "$BOTS" -start "$((BOTS + 1))" \
                -rounds 3 > "$OUT/bots.log" 2>&1 &
        fi
    fi
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL "$TMO" \
        "$PROBE" --data "$OUT/data" --fujinet-lib "$FNLIB" --set card_prefs="$PREFS" \
        --set enable_gamepad=0 --import "$OUT/fujiblst.65d" --steps "$OUT/steps" \
        > "$OUT/stdout.txt" 2>&1
    echo "exit $?" >> "$OUT/stdout.txt"
'
for f in "$OUT"/*.ppm; do
    [ -e "$f" ] || continue
    # 384x192 frames, shown 4:3
    magick "$f" -filter point -resize 768x576! "${f%.ppm}.png" && rm -f "$f"
done
grep -E "^(PASS|FAIL|RATE|PEEK)|exit [0-9]" "$OUT/stdout.txt" | tail -n 20
