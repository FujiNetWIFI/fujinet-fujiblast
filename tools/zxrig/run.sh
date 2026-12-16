#!/usr/bin/env bash
# run.sh SCENARIO TAP [--model DRIVER] [--show]
#
# FujiBlast's ZX Spectrum rig: MAME's Spectrum with the FujiNet card in its
# expansion slot ($MAME: a tree grafted with the dev card's emu/apply.sh), a
# private fujinet-pc (a copy of $FNPC's, FUJI_EOL "\r", its BoIP port moved),
# TAP in slot 1, and the scenario's steps (tools/zxrig/scenarios/*.steps, the
# card's zxtext.lua format) driving it. 5 Card Stud's support/zxspectrum/
# run.sh, cut down; a live game's server comes with M3.
#
# Header lines of a scenario:
#   ; timeout <seconds>      wall clock for the whole run (default 180)
#   ; model <DRIVER>         spectrum (default), spec128, specpls2, specpl2a, specpls3
#   ; realtime               run at real speed
#   ; wav                    record the sound to sound.wav
#   ; server <BOTS>          a private fujiblastd on $FB_PORT (never the live one) with BOTS
#                            bots at table dev1 (the first is host: it starts once BOTS + 1
#                            are seated); the appkeys seeded: the name, and the room
#   ; name <NAME>            the player's name appkey (default ZX)
#   ; noname                 no name appkey (the game asks for one)
#   ; rooms                  the room appkey without a table (the game lists the server's rooms)
#   ; proxy <KIND> [ARG]     the room through tools/rigs/<KIND>proxy.py on $FB_PORT + 1: cut SECS
#                            (the link cut once, SECS after the start), drop (our first frame
#                            lost), burst MS (the server's bytes held, let through every MS)
# Output: build/zxrig/<scenario>[-<driver>]/: mame.log (dumps, SNAP and GUARD lines),
# snap/<driver>/NNNN.png, fn.log. The guard (shots.lua) watches the program's
# zx_frames (from the map beside TAP): the engine's interrupt, once every frame.
#
#   ZX_CARD=~/Workspace/fn-zx/pico/zxspectrum   the card's tree (zxtext.lua, fnmount.py)
#   MAME=~/Workspace/mame-zx-fb  ROMS=~/Workspace/mame/roms  FNPC=~/Workspace/fnpc-zx
#   BOIP=1958 WEB=8078
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
ZX_CARD=${ZX_CARD:-$HOME/Workspace/fn-zx/pico/zxspectrum}
MAME=${MAME:-$HOME/Workspace/mame-zx-fb}
ROMS=${ROMS:-$HOME/Workspace/mame/roms}
FNPC=${FNPC:-$HOME/Workspace/fnpc-zx}
BOIP=${BOIP:-1958}
WEB=${WEB:-8078}
FB_PORT=${FB_PORT:-9931}

usage="usage: run.sh SCENARIO TAP [--model DRIVER] [--show]"
SCEN=${1:?$usage}
TAP=${2:?$usage}
shift 2
SHOW= MODEL_ARG=
while [ $# -gt 0 ]; do
    case $1 in
    --show) SHOW=1 ;;
    --model) MODEL_ARG=$2; shift ;;
    *) echo "run.sh: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
[ -f "$SCEN" ] || SCEN=$HERE/scenarios/${SCEN%.steps}.steps
[ -f "$SCEN" ] || { echo "run.sh: no scenario $1" >&2; exit 2; }
[ -f "$TAP" ] || { echo "run.sh: no tape $TAP" >&2; exit 2; }
TAP=$(cd "$(dirname "$TAP")" && pwd)/$(basename "$TAP")
MAP=${TAP%.tap}.map
NAME=$(basename "$SCEN" .steps)
OUT=$REPO/build/zxrig/$NAME${MODEL_ARG:+-$MODEL_ARG}
rm -rf "$OUT"
mkdir -p "$OUT/snap"

TIMEOUT=180 MODEL=spectrum THROTTLE=-nothrottle WAV= BOTS= PLAYER=ZX ROOMS= PROXY= PROXY_ARG=
while read -r semi key rest; do
    [ "$semi" = ";" ] || continue
    case $key in
    timeout) TIMEOUT=$rest ;;
    model) MODEL=$rest ;;
    realtime) THROTTLE=-throttle ;;
    wav) WAV=1 ;;
    server) BOTS=$rest ;;
    name) PLAYER=$rest ;;
    noname) PLAYER= ;;
    rooms) ROOMS=1 ;;
    proxy) read -r PROXY PROXY_ARG <<< "$rest" ;;
    esac
done < "$SCEN"
[ -z "$MODEL_ARG" ] || MODEL=$MODEL_ARG

pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT

for port in $BOIP $WEB ${BOTS:+$FB_PORT} ${PROXY:+$((FB_PORT + 1))}; do
    if ss -ltn | grep -q ":$port "; then echo "run.sh: port $port is taken" >&2; exit 1; fi
done

# A copy of the card's fujinet-pc, its BoIP port moved, a fresh SD with the tape
FN=$OUT/fn
mkdir -p "$FN/SD/FujiNet" "$FN/SD/zx/run"
cp -a "$FNPC/data" "$FN/"
cp "$FNPC/fujinet" "$FN/fujinet"
sed -e "s/@HOST@/127.0.0.1/" -e "s/@PORT@/$BOIP/" "$ZX_CARD/emu/fnconfig.ini" > "$FN/fnconfig.ini"
cp "$TAP" "$FN/SD/zx/run/fujiblst.tap"
# the lobby's appkeys (creator 1, app 1): the name (key 0), the room (key 10h)
if [ -n "$BOTS" ]; then
    [ -z "$PLAYER" ] || printf '%s' "$PLAYER" > "$FN/SD/FujiNet/00010100.key"
    ROOM_PORT=$FB_PORT
    [ -z "$PROXY" ] || ROOM_PORT=$((FB_PORT + 1))
    if [ -n "$ROOMS" ]; then
        printf 'tcp://127.0.0.1:%s/' "$ROOM_PORT" > "$FN/SD/FujiNet/00010110.key"
    else
        printf 'tcp://127.0.0.1:%s/?table=dev1' "$ROOM_PORT" > "$FN/SD/FujiNet/00010110.key"
    fi
    ( cd "$REPO/server" && go build -o "$OUT/fujiblastd" ./cmd/fujiblastd && go build -o "$OUT/blastbot" ./cmd/blastbot )
    "$OUT/fujiblastd" -stream "127.0.0.1:$FB_PORT" -seed 7 -bots "" > "$OUT/server.log" 2>&1 &
    pids+=($!)
    for _wait in $(seq 40); do ss -ltn | grep -q ":$FB_PORT " && break; sleep 0.25; done
    if [ -n "$PROXY" ]; then
        python3 "$REPO/tools/rigs/${PROXY}proxy.py" "$ROOM_PORT" "$FB_PORT" $PROXY_ARG > "$OUT/proxy.log" 2>&1 &
        pids+=($!)
        for _wait in $(seq 40); do ss -ltn | grep -q ":$ROOM_PORT " && break; sleep 0.25; done
    fi
    if [ "$BOTS" -gt 0 ]; then
        "$OUT/blastbot" -addr "127.0.0.1:$FB_PORT" -table dev1 -n "$BOTS" -start "$((BOTS + 1))" \
            -rounds 3 > "$OUT/bots.log" 2>&1 &
        pids+=($!)
    fi
fi
( cd "$FN" && exec ./fujinet -u "http://127.0.0.1:$WEB" -c fnconfig.ini -s SD ) \
    > "$OUT/fn.log" 2>&1 &
pids+=($!)
for _wait in $(seq 50); do
    ss -ltn | grep -q ":$BOIP " && break
    sleep 0.2
done
ss -ltn | grep -q ":$BOIP " || { echo "run.sh: no BoIP listener on $BOIP" >&2; exit 1; }

export FUJINET_TCP=127.0.0.1:$BOIP
python3 -I "$ZX_CARD/../common/tools/fnmount.py" --clear --no-mount "0=/zx/run/fujiblst.tap" \
    > "$OUT/mount.log"

# @symbol@ in the steps: its address from the map, in hex
if [ -f "$MAP" ] && grep -q "@" "$SCEN"; then
    cp "$SCEN" "$OUT/steps"
    for sym in $(grep -o "@[A-Za-z0-9_]*@" "$SCEN" | sort -u | tr -d @); do
        addr=$(awk -v s="$sym" '$1 == s { sub(/^\$/, "", $3); print $3 }' "$MAP")
        [ -n "$addr" ] || { echo "run.sh: no $sym in $MAP" >&2; exit 2; }
        sed -i "s/@$sym@/$addr/g" "$OUT/steps"
    done
    SCEN=$OUT/steps
fi
# the screen read in the game's font (the Namco) and the card's (CONFIG's)
export ZX_STEPS=$SCEN ZX_FONTS=$REPO/gfx/namco.bin:$ZX_CARD/build/gen/font.bin${ZX_FONTS:+:$ZX_FONTS}
export ZX_TEXT_LUA=${ZX_TEXT_LUA:-$ZX_CARD/emu/zxtext.lua}
if [ -f "$MAP" ]; then
    guard=$(awk '$1 == "_zx_frames" { sub(/^\$/, "", $3); print $3 }' "$MAP")
    [ -z "$guard" ] || export ZX_GUARD=$guard
fi
# ZX_PROF=1: prof.lua traces the Z80 from ZX_PROF_FROM to ZX_PROF_UNTIL into trace.log
AUTOBOOT=$HERE/shots.lua
if [ -n "${ZX_PROF:-}" ]; then
    export ZX_SHOTS_LUA=$HERE/shots.lua ZX_PROF_FILE=$OUT/trace.log
    AUTOBOOT=$HERE/prof.lua
    MAME_EXTRA="${MAME_EXTRA:-} -debug -debugger none"
fi
ARGS=("$MODEL" -exp fujinet -rompath "$ROMS" -skip_gameinfo
      -autoboot_script "$AUTOBOOT" -snapshot_directory "$OUT/snap"
      -cfg_directory "$OUT/cfg" -nvram_directory "$OUT/nvram")
[ -z "$WAV" ] || ARGS+=(-wavwrite "$OUT/sound.wav")
# shellcheck disable=SC2206
[ -z "${MAME_EXTRA:-}" ] || ARGS+=($MAME_EXTRA)
if [ -n "$SHOW" ]; then
    ZX_KEEP=1 "$MAME/zx" "${ARGS[@]}" -window 2>&1 | tee "$OUT/mame.log" || true
    exit 0
fi
[ "$THROTTLE" = -throttle ] && export FUJINET_ASYNC=1
[ -n "$WAV" ] || ARGS+=(-sound none)
set +e
timeout -s KILL "$TIMEOUT" "$MAME/zx" "${ARGS[@]}" -video none "$THROTTLE" \
    > "$OUT/mame.log" 2>&1
set -e

grep -E "^\||VERDICT" "$OUT/mame.log" | tail -n 26     # the last screen dump
grep "^GUARD" "$OUT/mame.log" | tail -n 1 || true
if grep -q "^VERDICT PASS" "$OUT/mame.log"; then
    echo "$NAME: PASS"
    exit 0
fi
echo "$NAME: FAIL ($(grep '^VERDICT' "$OUT/mame.log" || echo 'no verdict'); see $OUT/mame.log)"
exit 1
