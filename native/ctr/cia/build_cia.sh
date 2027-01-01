#!/bin/bash
# build_cia.sh - Aria of Sorrow Dual 3DS as a .cia (HOME Menu title), from the .3dsx build's ELF. From Fusion Dual 3DS's.
#   needs: makerom and bannertool in $TOOLS (default $HOME/aos-work/tools/ctr), Pillow. The icon is the Android launcher icon; the banner is silent, thick 3D text, with no game art.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
TOOLS=${TOOLS:-$HOME/aos-work/tools/ctr}
OUT=${OUT:-$HOME/aos-work/ctr/build}
VER=$(grep -E '^VERSION' "$HERE/Makefile" | sed 's/.*:= *//')
B=$OUT/cia; mkdir -p "$B"
python3 -I "$HERE/banner/make_art.py" "$B" "$ROOT/app/res/mipmap-xxxhdpi/ic_launcher.png"
python3 -I -c "import wave,sys; w=wave.open(sys.argv[1],'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(32728); w.writeframes(bytes(4*3273)); w.close()" "$B/silence.wav"
"$TOOLS/bannertool-bin" makebanner -i "$B/banner.png" -a "$B/silence.wav" -o "$B/banner.bnr"
"$TOOLS/bannertool-bin" makesmdh -s "Aria of Sorrow Dual" -l "Aria of Sorrow Dual 3DS $VER: a wide picture + a Link screen" -p "Fan port" -i "$B/icon.png" -o "$B/icon.icn"
"$TOOLS/makerom-bin" -f cia -o "$OUT/Aria of Sorrow Dual 3DS.cia" -target t -exefslogo \
    -elf "$OUT/aosdual3ds.elf" -rsf "$HERE/cia/aosdual.rsf" -icon "$B/icon.icn" -banner "$B/banner.bnr" \
    -major "$(echo "$VER" | cut -d. -f1)" -minor "$(echo "$VER" | cut -d. -f2 | cut -d- -f1)" -micro 0
ls -la "$OUT/Aria of Sorrow Dual 3DS.cia"
