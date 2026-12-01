#!/bin/bash
# Issue #139: a character .txt whose folder lacks some of the files it names loads them from the installed game's copy.
# Needs an MBAACC install the editor can find (remembered folder, Steam or a common path) and loose MBAACC data in $GAME_DATA to
# build the cases from. Headless; machine-specific paths. Run from the repo root after ./build.sh.
#   1. ryougi_0.txt + ryougi_0.ha6 + ryougi_0_r.HA6 only (no ryougi.HA6 / ryougi_r.HA6 / .cg / .pal / .pat): loads, 64 palettes,
#      CG and palette paths point into the mod folder (saves go there, never over the staged game copy).
#   2. savechar on case 1 writes the same ryougi_0_r.HA6 bytes as a save of the complete stack.
#   3. the same .txt under a name no game has: the load fails as before (no other game's file is taken).
set -u
REPO=$(pwd)
GAME_DATA=${GAME_DATA:-/mnt/c/games/mbaacc/data}
TMPW=/mnt/c/Users/$USER/AppData/Local/Temp
w() { wslpath -w "$1"; }
run() { rm -f "$1.log"; (cd "$REPO/build" && timeout 180 ./gonptechan.exe --headless --ui-script "$(w "$1")"); cat "$1.log"; }

A=$TMPW/hc139/data; rm -rf "$TMPW/hc139"; mkdir -p "$A"
cp "$GAME_DATA"/ryougi_0.txt "$GAME_DATA"/ryougi_0.ha6 "$GAME_DATA"/ryougi_0_r.HA6 "$A"/
printf 'openany %s\nwait 5\npalinfo\nsavechar\nwait 2\nquit\n' "$(w "$A/ryougi_0.txt")" > "$TMPW/hc139/s.txt"
echo "== case 1+2 (missing files)"; run "$TMPW/hc139/s.txt"

B=$TMPW/hc139c/data; rm -rf "$TMPW/hc139c"; mkdir -p "$B"
cp "$GAME_DATA"/ryougi_0.txt "$GAME_DATA"/ryougi.HA6 "$GAME_DATA"/ryougi_r.HA6 "$GAME_DATA"/ryougi_0.ha6 "$GAME_DATA"/ryougi_0_r.HA6 \
   "$GAME_DATA"/ryougi.cg "$GAME_DATA"/ryougi.pal "$GAME_DATA"/ryougi.pat "$B"/
printf 'openany %s\nwait 5\nsavechar\nwait 2\nquit\n' "$(w "$B/ryougi_0.txt")" > "$TMPW/hc139c/s.txt"
echo "== control (complete stack)"; run "$TMPW/hc139c/s.txt"
if cmp -s "$A/ryougi_0_r.HA6" "$B/ryougi_0_r.HA6"; then echo "save bytes: SAME"; else echo "save bytes: DIFFER (FAIL)"; fi

C=$TMPW/hc139n/data; rm -rf "$TMPW/hc139n"; mkdir -p "$C"
cp "$GAME_DATA"/ryougi_0.txt "$C"/zzcustom.txt
printf 'openany %s\nwait 5\npalinfo\nquit\n' "$(w "$C/zzcustom.txt")" > "$TMPW/hc139n/s.txt"
echo "== case 3 (no game has this .txt: palinfo must fail)"; run "$TMPW/hc139n/s.txt"
