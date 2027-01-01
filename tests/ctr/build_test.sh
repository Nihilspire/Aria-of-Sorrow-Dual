#!/bin/bash
# build_test.sh SCRIPTFILE [OUT]: the build with CTR_TEST, which starts the game at once and plays a compiled-in script by frame, because Azahar's input can't be driven
# headless (Fusion Dual 3DS's). SCRIPTFILE is C:
#   #define TEST_SCRIPT { frame, frames, 3DS buttons, tap x, tap y, act, a }, ...      buttons: libctru's KEY_A | KEY_DLEFT ...; tap x -1: none
#   #define TEST_STATE "sdmc:/3ds/aos-dual/x.st"        (loaded at frame 2; optional)
#   #define TEST_QUIT 3000                              (optional)
#   #define TEST_PREFS pf.wide = WIDE_ONE;              (optional: settings, after the saved ones are read)
#   #define TEST_LAUNCHER                               (optional: stay on the launcher)
# act: 1 both screens to shot_a.ppm, 2 WIDE a, 3 save slot a, 4 load slot a, 5 start (a 1: CONTINUE), 6 quit to the launcher, 7 track (enemy << 16 | item), 8 import, 9 code a (refill, souls, potions, gold).
set -e
HERE=$(cd "$(dirname "$0")/../../native/ctr" && pwd)
B=${B:-$HOME/aos-work/ctr/build}
T=${2:-$HOME/aos-work/ctr/test}
mkdir -p "$T/obj"
cmp -s "$1" "$T/test_script.h" || cp "$1" "$T/test_script.h"
cp -ru "$B/obj/." "$T/obj/"; rm -f "$T/obj/main.o" "$T/obj/ra3ds.o"
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
cd "$HERE" && make -j8 OUT="$T" OBJDIR="$T/obj" MGBA="${MGBA:-$HOME/src/mgba-aos}" EXTRA="-DCTR_TEST -I$T $CTR_EXTRA" 2>&1 | grep -E 'error|undefined|3dsx$' | tail -8 | cut -c1-220
