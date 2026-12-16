#!/usr/bin/env bash
# play.sh [TAP] [--model DRIVER] [--local] -- FujiBlast in a MAME window: a Spectrum
# with the FujiNet card (the rig's MAME and fujinet-pc), TAP in slot 1, booted from
# CONFIG. Close the window (or Ctrl-C here) to end.
#
# The live server's rooms (fujinet.online:9910, the tape's default).
# --local: a private fujiblastd here instead, with house bots at blast1-blast3 (1, 2
# and 3 bots), as the live server seats them: pick a room and you're its host; FIRE
# starts the game. (--live, the default, is still taken.)
# The name you give is kept for next time, in build/zxrig/play-live (play): delete
# that folder to start over.
#
# TAP: r2r/zxspectrum/fujiblst.tap (make zxspectrum). DRIVER: spec128 (the default,
# AY music), spectrum (48K: beeper), specpls2, specpl2a, specpls3.
# Keys: Q A O P or the arrows (the card's Kempston) walk; SPACE or Left Ctrl (the
# Kempston's fire) bombs; ENTER; BREAK is Left Shift + SPACE; M cycles the sound.
#
#   ZX_CARD, MAME, ROMS, FNPC as run.sh; BOIP=1968 WEB=8088 FB_PORT=9941
#   MAME_EXTRA="..."  more MAME options
#   PLAY_STEPS=FILE   steps after the boot, zxtext.lua's format (for testing)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
ZX_CARD=${ZX_CARD:-$HOME/Workspace/fn-zx/pico/zxspectrum}
MAME=${MAME:-$HOME/Workspace/mame-zx-fb}
ROMS=${ROMS:-$HOME/Workspace/mame/roms}
FNPC=${FNPC:-$HOME/Workspace/fnpc-zx}
BOIP=${BOIP:-1968}
WEB=${WEB:-8088}
FB_PORT=${FB_PORT:-9941}

TAP=$REPO/r2r/zxspectrum/fujiblst.tap MODEL=spec128 LIVE=1
while [ $# -gt 0 ]; do
    case $1 in
    --model) MODEL=${2:?play.sh: --model needs a driver}; shift ;;
    --live) LIVE=1 ;;
    --local) LIVE= ;;
    -h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
    -*) echo "play.sh: unknown option $1" >&2; exit 2 ;;
    *) TAP=$1 ;;
    esac
    shift
done
[ -f "$TAP" ] || { echo "play.sh: no tape $TAP (make zxspectrum)" >&2; exit 2; }
TAP=$(cd "$(dirname "$TAP")" && pwd)/$(basename "$TAP")
for need in "$MAME/zx" "$FNPC/fujinet" "$ZX_CARD/emu/zxtext.lua"; do
    [ -e "$need" ] || { echo "play.sh: no $need" >&2; exit 2; }
done
ports="$BOIP $WEB"
[ -n "$LIVE" ] || ports="$ports $FB_PORT"
for port in $ports; do
    if ss -ltn | grep -q ":$port "; then echo "play.sh: port $port is taken" >&2; exit 1; fi
done

OUT=$REPO/build/zxrig/play${LIVE:+-live}
FN=$OUT/fn
mkdir -p "$FN/SD/FujiNet" "$FN/SD/zx/run" "$OUT/snap"

pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT

# fujinet-pc: its binary, data and config fresh; the SD (the name) kept
rm -rf "$FN/data"
cp -a "$FNPC/data" "$FN/"
cp "$FNPC/fujinet" "$FN/fujinet"
sed -e "s/@HOST@/127.0.0.1/" -e "s/@PORT@/$BOIP/" "$ZX_CARD/emu/fnconfig.ini" > "$FN/fnconfig.ini"
cp "$TAP" "$FN/SD/zx/run/fujiblst.tap"

if [ -z "$LIVE" ]; then
    # the lobby's room appkey (creator 1, app 1, key 10h): this server, no table (its list)
    printf 'tcp://127.0.0.1:%s/' "$FB_PORT" > "$FN/SD/FujiNet/00010110.key"
    ( cd "$REPO/server" && go build -o "$OUT/fujiblastd" ./cmd/fujiblastd )
    # never registered with the lobby; the house bots are the default
    env -u FUJIBLAST_LOBBY -u FUJIBLAST_BOTS "$OUT/fujiblastd" -stream "127.0.0.1:$FB_PORT" \
        > "$OUT/server.log" 2>&1 &
    pids+=($!)
    for _wait in $(seq 40); do ss -ltn | grep -q ":$FB_PORT " && break; sleep 0.25; done
    ss -ltn | grep -q ":$FB_PORT " || { echo "play.sh: no server on $FB_PORT (see $OUT/server.log)" >&2; exit 1; }
fi

( cd "$FN" && exec ./fujinet -u "http://127.0.0.1:$WEB" -c fnconfig.ini -s SD ) \
    > "$OUT/fn.log" 2>&1 &
pids+=($!)
for _wait in $(seq 50); do ss -ltn | grep -q ":$BOIP " && break; sleep 0.2; done
ss -ltn | grep -q ":$BOIP " || { echo "play.sh: no fujinet-pc on $BOIP (see $OUT/fn.log)" >&2; exit 1; }
# the card in MAME and fnmount.py find this fujinet-pc through FUJINET_TCP
export FUJINET_TCP=127.0.0.1:$BOIP
python3 -I "$ZX_CARD/../common/tools/fnmount.py" --clear --no-mount "0=/zx/run/fujiblst.tap" \
    > "$OUT/mount.log"

# past CONFIG into the tape (BREAK boots slot 1), then the window is yours
{
    echo boot
    [ -z "${PLAY_STEPS:-}" ] || cat "$PLAY_STEPS"
    echo pass
} > "$OUT/steps"
export ZX_STEPS=$OUT/steps ZX_KEEP=1
export ZX_FONTS=$REPO/gfx/namco.bin:$ZX_CARD/build/gen/font.bin
ARGS=("$MODEL" -exp fujinet -rompath "$ROMS" -skip_gameinfo -window
      -autoboot_script "$ZX_CARD/emu/zxtext.lua" -snapshot_directory "$OUT/snap"
      -cfg_directory "$OUT/cfg" -nvram_directory "$OUT/nvram")
# shellcheck disable=SC2206
[ -z "${MAME_EXTRA:-}" ] || ARGS+=($MAME_EXTRA)
where="a private server"
[ -z "$LIVE" ] || where="the live server"
echo "play.sh: $MODEL, $where; logs in $OUT"
"$MAME/zx" "${ARGS[@]}" > "$OUT/mame.log" 2>&1 &
mame=$!
# MAME takes SIGINT and SIGTERM as an SDL quit, which it ignores: Ctrl-C kills it
trap 'kill -KILL $mame 2>/dev/null' INT TERM
wait $mame || true
