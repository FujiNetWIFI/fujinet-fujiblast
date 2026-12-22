#!/usr/bin/env bash
# build.sh [NAME] -- the Challenger 1P disk: both layouts of the program and
# the boot track, build/osic1p/NAME.65d (default fujiblst).
#
# The layouts are separate programs of one source (OSI_LAYOUT), each built
# from scratch (build/osic1p/fb24.bin, fb48.bin); boot.s picks one at boot
# from the layout CONFIG saved on the card. SERVER (host:port) is the server
# played when no room was saved (the Makefile's, remembered in gen/server);
# TEST_SCENE builds the offline scenes (src/test.c) instead of the game.
# FNLIB_OSI is the fujinet-lib with the osic1p target (default
# ~/Workspace/fnlib-osic1p). Needs cc65 (cl65, ca65, ld65).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
NAME=${1:-fujiblst}
FNLIB_OSI=${FNLIB_OSI:-$HOME/Workspace/fnlib-osic1p}
cd "$REPO"
mkdir -p build/osic1p
ARGS=(FNLIB_OSI="$FNLIB_OSI" PLATFORMS=osic1p)
[ -n "${SERVER:-}" ] && ARGS+=(SERVER="$SERVER")
[ -n "${TEST_SCENE:-}" ] && ARGS+=(TEST_SCENE="$TEST_SCENE" TEST_ARG="${TEST_ARG:-0}")
for layout in 24 48; do
    # The objects don't depend on OSI_LAYOUT: start each layout from nothing
    rm -rf build/fujiblst/osic1p r2r/osic1p
    make "${ARGS[@]}" OSI_LAYOUT=$layout osic1p > build/osic1p/make-$layout.log 2>&1 ||
        { tail -30 build/osic1p/make-$layout.log; exit 1; }
    cp r2r/osic1p/fujiblst.bin build/osic1p/fb$layout.bin
    awk -v l=$layout '$1 == "BSS" && $3 ~ /^[0-9A-F]+$/ { print "layout " l ": ends at $" $3 }' \
        build/fujiblst-osic1p-$layout.map | head -1
done

ca65 -I tools/osi -o build/osic1p/boot.o tools/osi/boot.s
ld65 -C tools/osi/boot.cfg -S 0x0E00 -o build/osic1p/boot.bin build/osic1p/boot.o
python3 -I tools/osi/mkdisk.py build/osic1p/boot.bin build/osic1p/fb24.bin \
    build/osic1p/fb48.bin build/osic1p/$NAME.65d
