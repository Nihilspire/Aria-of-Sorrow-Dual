#!/bin/bash
# make_release.sh: a clean 3DS release of native/ctr's VERSION into the project folder, as the other Duals deliver: "Aria of Sorrow Dual 3DS X.3dsx", ".cia",
# "(SD root).zip" (3ds/aos-dual/ with the .3dsx, readme, mGBA licence and core patch; cias/ the .cia) and "source.zip" (tools/make_source_zip.py --3ds).
set -e -o pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); P=$(dirname "$R")
cd "$R"
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
OUT=$HOME/aos-work/ctr/build
rm -f $OUT/obj/*.o $OUT/obj/shared/*.o "$OUT/Aria of Sorrow Dual 3DS.3dsx" "$OUT/Aria of Sorrow Dual 3DS.cia"
make -C native/ctr -j8 MGBA=$HOME/src/mgba-aos OUT=$OUT 2>&1 | grep -E " error|3dsx$" || true
OUT=$OUT bash native/ctr/cia/build_cia.sh 2>&1 | tail -1
# both must be new: a failed step above used to leave the last release's file in place
[ "$OUT/Aria of Sorrow Dual 3DS.3dsx" -nt native/ctr/Makefile ] && [ "$OUT/Aria of Sorrow Dual 3DS.cia" -nt "$OUT/Aria of Sorrow Dual 3DS.3dsx" ] || { echo "RELEASE FAILED: no new .3dsx or .cia"; exit 1; }
V=$(grep -E '^VERSION' native/ctr/Makefile | sed 's/.*:= *//')
Z=$HOME/aos-work/ctr/sdzip; rm -rf $Z; mkdir -p "$Z/3ds/aos-dual" "$Z/cias"
cp "$OUT/Aria of Sorrow Dual 3DS.3dsx" "$Z/3ds/aos-dual/"
cp "$OUT/Aria of Sorrow Dual 3DS.cia" "$Z/cias/"
cp native/ctr/README.md "$Z/3ds/aos-dual/README.md"
cp app/assets/licenses/mGBA-MPL-2.0.txt native/mgba-dual.patch "$Z/3ds/aos-dual/"
L=/opt/devkitpro/portlibs/3ds/licenses; W="$Z/3ds/aos-dual/licenses"; mkdir -p "$W"                 # what is linked in, each with its own words
cp app/assets/licenses/GPL-3.0.txt app/assets/licenses/rcheevos-MIT.txt "$W/"; cp $L/3ds-curl/COPYING "$W/curl.txt"; for k in mbedtls libpng zlib; do cp $L/3ds-$k/LICENSE "$W/$k.txt"; done
cat > "$Z/3ds/aos-dual/PUT YOUR ROM HERE.txt" <<EOF
Put your own Castlevania: Aria of Sorrow ROM in this folder, as any .gba name:
USA, game code A2CE, CRC32 35536183.
Nothing from the game ships with Aria of Sorrow Dual 3DS.
Sound needs sdmc:/3ds/dspfirm.cdc (dump it from your 3DS with DSP1).
EOF
rm -f "$P/Aria of Sorrow Dual 3DS $V (SD root).zip"
(cd $Z && zip -qr -X "$P/Aria of Sorrow Dual 3DS $V (SD root).zip" 3ds cias)
cp "$OUT/Aria of Sorrow Dual 3DS.3dsx" "$P/Aria of Sorrow Dual 3DS $V.3dsx"
cp "$OUT/Aria of Sorrow Dual 3DS.cia" "$P/Aria of Sorrow Dual 3DS $V.cia"
python3 tools/make_source_zip.py --3ds --force
ls -la "$P" | grep "3DS $V"
sync
