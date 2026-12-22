#!/usr/bin/env bash
# matrix.sh [OUTDIR] -- every rig scenario of FujiBlast's C1P port in all four of
# CONFIG's screen settings (24x24 and 48x12, black and white and colour), eight
# runs at a time, against private servers (each run in its own network
# namespace); a PASS/FAIL line each, and the count failed (the exit status).
# Default OUTDIR build/osirig/matrix. Builds the rig disk first.
#
#   menus    the title, the name asked for, the server's rooms, into one and out
#   game     a whole game against three bots, to the waiting room again
#   walk     W/A/S/D and joystick 1 walk; SPACE drops a bomb
#   cut      the link cut in a round: CONNECTION LOST, the seat back
#   drop     our first frame lost: HELLO again, into the round
#   burst    the server's bytes in bursts: the round plays on
#   leave    ESC out of a room, out of the rooms, to the ROM's prompt
#   sound    the title's jingle and a round's sound, recorded
set -uo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OUT=$(realpath -m "${1:-$REPO/build/osirig/matrix}")
FB_PORT=${FB_PORT:-9951}
cd "$REPO"
SERVER=127.0.0.1:$FB_PORT tools/osi/build.sh fujiblst-rig | tail -1
# the runner once, before the runs (each would build it if it were stale)
PROBE=$REPO/build/osirig/osiprobe
[ -x "$PROBE" ] && [ "$PROBE" -nt "$HERE/mkprobe.py" ] ||
    python3 -I "$HERE/mkprobe.py" "${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}" "$PROBE"
rm -rf "$OUT"
mkdir -p "$OUT"
jobs=()
run() {     # NAME PREFS ENV... -- STEPS
    local name=$1 prefs=$2
    shift 2
    local envs=()
    while [ "$1" != -- ]; do envs+=("$1"); shift; done
    env "${envs[@]}" PREFS=$prefs "$HERE/rig.sh" "$HERE/scenarios/$2" "$OUT/$name-p$prefs" \
        > "$OUT/$name-p$prefs.log" 2>&1 &
    jobs+=($!)
    if [ ${#jobs[@]} -ge 8 ]; then
        wait "${jobs[0]}"
        jobs=("${jobs[@]:1}")
    fi
}
for p in 0 1 2 3; do
    run game $p BOTS=3 TMO=1500 -- game.steps
    run menus $p BOTS=0 NAME=- ROOM=- -- screens.steps
    run walk $p BOTS=3 -- walk.steps
    run cut $p BOTS=3 PROXY="cut 45" -- cut.steps
    run drop $p BOTS=3 PROXY=drop -- drop.steps
    run burst $p BOTS=3 PROXY="burst 250" -- burst.steps
    run leave $p BOTS=0 ROOM=- -- leave.steps
    run sound $p BOTS=3 -- sound.steps
done
wait
fails=0
for log in "$OUT"/*.log; do
    name=$(basename "${log%.log}")
    if grep -q "^PASS" "${log%.log}/stdout.txt" 2>/dev/null; then
        echo "PASS $name"
    else
        echo "FAIL $name"
        fails=$((fails + 1))
    fi
done
echo "matrix: $fails failed"
exit $fails
