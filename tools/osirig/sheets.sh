#!/usr/bin/env bash
# sheets.sh [OUTDIR] -- every screen of FujiBlast's C1P port in all four of
# CONFIG's screen settings, from real builds in the rig, as contact sheets:
# OUTDIR/sheet-24.png and sheet-48.png (colour beside black and white), and
# each run's directory beside them (default build/osirig/sheets).
#
# Builds the rig disk (SERVER=127.0.0.1:$FB_PORT) and the offline scenes 1-4
# (src/test.c: the arena with one of every tile, the waiting room, a round's
# end, the game's), then runs, eight at a time: the menus (no name, no room:
# the private server's rooms), the scenes, and a live round against three
# house bots.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OUT=$(realpath -m "${1:-$REPO/build/osirig/sheets}")
FB_PORT=${FB_PORT:-9951}
cd "$REPO"
SERVER=127.0.0.1:$FB_PORT tools/osi/build.sh fujiblst-rig | tail -1
for sc in 1 2 3 4; do
    TEST_SCENE=$sc TEST_ARG=$([ $sc = 1 ] && echo 35 || echo 0) SERVER=127.0.0.1:$FB_PORT \
        tools/osi/build.sh scene$sc | tail -1
done
# (the rig disk's map last: rig.sh reads symbols from it)
SERVER=127.0.0.1:$FB_PORT tools/osi/build.sh fujiblst-rig > /dev/null
# the runner once, before the runs (each would build it if it were stale)
PROBE=$REPO/build/osirig/osiprobe
[ -x "$PROBE" ] && [ "$PROBE" -nt "$HERE/mkprobe.py" ] ||
    python3 -I "$HERE/mkprobe.py" "${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}" "$PROBE"
rm -rf "$OUT"
mkdir -p "$OUT"
jobs=()
run() {     # NAME PREFS ENV... -- STEPS [DISK]
    local name=$1 prefs=$2
    shift 2
    local envs=()
    while [ "$1" != -- ]; do envs+=("$1"); shift; done
    shift
    local steps=$1 disk=${2:-$REPO/build/osic1p/fujiblst-rig.65d}
    env "${envs[@]}" PREFS=$prefs DISK="$disk" "$HERE/rig.sh" "$HERE/scenarios/$steps" \
        "$OUT/$name-p$prefs" > "$OUT/$name-p$prefs.log" 2>&1 &
    jobs+=($!)
    if [ ${#jobs[@]} -ge 8 ]; then
        wait "${jobs[0]}" || true
        jobs=("${jobs[@]:1}")
    fi
}
for p in 0 1 2 3; do
    run screens $p BOTS=0 NAME=- ROOM=- -- screens.steps
    run scene1 $p -- scene.steps build/osic1p/scene1.65d
    run scene2 $p -- scenewait.steps build/osic1p/scene2.65d
    run scene3 $p -- sceneres.steps build/osic1p/scene3.65d
    run scene4 $p -- sceneres.steps build/osic1p/scene4.65d
    run live $p BOTS=3 -- live.steps
done
wait
fails=0
for log in "$OUT"/*.log; do
    if ! grep -q "^PASS" "${log%.log}/stdout.txt" 2>/dev/null; then
        echo "FAIL: $(basename "${log%.log}")"
        fails=$((fails + 1))
    fi
done
# a sheet a layout: colour on the left, black and white on the right, each
# a 3 x 3 grid of the screens in order
for layout in 24 48; do
    halves=()
    for p in $([ $layout = 24 ] && echo "2 0" || echo "3 1"); do
        cells=()
        for f in screens-p$p/title screens-p$p/name screens-p$p/rooms scene2-p$p/a \
                 scene1-p$p/a scene1-p$p/b live-p$p/arena2 scene3-p$p/a scene4-p$p/a; do
            [ -f "$OUT/$f.png" ] && cells+=("$OUT/$f.png") || cells+=("xc:gray20[768x576]")
        done
        magick montage "${cells[@]}" -tile 3x3 -geometry 512x384+4+4 -background gray30 \
            "$OUT/half-$layout-$p.png"
        halves+=("$OUT/half-$layout-$p.png")
    done
    magick "${halves[@]}" -background gray50 -splice 12x0 +append "$OUT/sheet-$layout.png"
    rm -f "${halves[@]}"
done
echo "sheets: $OUT/sheet-24.png $OUT/sheet-48.png ($fails failed)"
