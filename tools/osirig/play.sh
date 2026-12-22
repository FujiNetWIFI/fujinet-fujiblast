#!/usr/bin/env bash
# play.sh [24|48] [color] [--local] -- FujiBlast on the Challenger 1P in a FujiNet
# Go OSI window (the desktop's GNOME app, on a profile of its own), the disk on
# its SD card.
#
#   tools/osirig/play.sh            the 24x24 program, black and white
#   tools/osirig/play.sh 48 color   the 48x12 program with the 630's colour and tone
#
# The live server's rooms (fujinet.online:9910, the disk's default).
# --local: a private fujiblastd here instead, with house bots at blast1-blast3
# (1, 2 and 3 bots), as the live server seats them: pick a room and you're its
# host; SPACE starts the game.
#
# In CONFIG: RETURN on the SD host, D twice (past the FujiNet folder and the
# header) to FUJIBLST.65D, RETURN, RETURN (read only), then ESC twice to boot it.
# Keys: W A S D or the arrows (joystick 1) walk; SPACE bombs; RETURN; ESC leaves;
# M cycles the sound. The app's keys are positional (held as long as yours are).
# The name you give is kept for next time, with CONFIG's, in build/osirig/play-live
# (play-local): delete that folder to start over. Close the window to end.
#
#   OSI=~/Workspace/fujinet-go-osi-desktop (built in build-gnome); FB_PORT=9961
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
APP=$OSI/build-gnome/frontends/gnome/fujinet-go-osi-gnome
FB_PORT=${FB_PORT:-9961}
PREFS=0 LOCAL=
for arg in "$@"; do
    case $arg in
    24) ;;
    48) PREFS=$((PREFS | 1)) ;;
    color|colour) PREFS=$((PREFS | 2)) ;;
    --local) LOCAL=1 ;;
    -h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
    *) echo "play.sh: unknown argument $arg" >&2; exit 2 ;;
    esac
done
DISK=$REPO/build/osic1p/fujiblst.65d
if [ ! -f "$DISK" ] || ! grep -aq "fujinet.online:9910" "$DISK"; then
    SERVER=fujinet.online:9910 "$REPO/tools/osi/build.sh" | tail -1
fi
[ -x "$APP" ] || { echo "play.sh: no $APP (build the desktop)" >&2; exit 2; }
OUT=$REPO/build/osirig/play-$([ -n "$LOCAL" ] && echo local || echo live)
SD=$OUT/data/fujinet-go-osi/fujinet/SD
mkdir -p "$OUT/config/fujinet-go-osi" "$SD/FujiNet"
cp "$DISK" "$SD/fujiblst.65d"
printf 'card_prefs=%d\nkey_mode=1\n' "$PREFS" > "$OUT/config/fujinet-go-osi/settings.ini"
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT
if [ -n "$LOCAL" ]; then
    if ss -ltn | grep -q ":$FB_PORT "; then echo "play.sh: port $FB_PORT is taken" >&2; exit 1; fi
    # the lobby's room appkey (creator 1, app 1, key 10h): this server, no table (its list)
    printf 'tcp://127.0.0.1:%s/' "$FB_PORT" > "$SD/FujiNet/00010110.key"
    ( cd "$REPO/server" && go build -o "$OUT/fujiblastd" ./cmd/fujiblastd )
    # never registered with the lobby; the house bots are the default
    env -u FUJIBLAST_LOBBY -u FUJIBLAST_BOTS "$OUT/fujiblastd" -stream "127.0.0.1:$FB_PORT" \
        > "$OUT/server.log" 2>&1 &
    pids+=($!)
    for _wait in $(seq 40); do ss -ltn | grep -q ":$FB_PORT " && break; sleep 0.25; done
    ss -ltn | grep -q ":$FB_PORT " || { echo "play.sh: no server on $FB_PORT (see $OUT/server.log)" >&2; exit 1; }
fi
XDG_CONFIG_HOME=$OUT/config XDG_DATA_HOME=$OUT/data "$APP"
