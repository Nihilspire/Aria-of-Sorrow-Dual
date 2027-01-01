#!/bin/bash
# azahar_run.sh APP OUTDIR "STEPS": boots a build in Azahar headless under Xvfb with Mesa's software OpenGL, as a New 3DS, with its own config and SD card in $AZHOME.
# From Fusion Dual 3DS's. STEPS: "w:SECONDS" wait, "s:NAME" save OUTDIR/NAME.png of the window (top screen above, bottom below), "e:SECONDS" wait until the app has ended, at most this long.
# Input can't be driven headless: see build_test.sh. Prints Azahar's errors and the app's log. KEEP=1 keeps the SD card's data folder (title capture, saves). EXTRA_FILES: copied into it.
# NOROM=1: no ROM there. Its own X display (:95), so it can't take another project's. Pictures hold game art: they stay on the desktop or in Renders.
APP=$(readlink -f "$1"); OUT=$2; STEPS=$3
AZ=${AZAHAR:-$HOME/aos-work/tools/azahar/azahar}
AZHOME=${AZHOME:-$HOME/aos-work/ctr/az}
DISP=${DISP:-95}
SD="$AZHOME/data/azahar-emu/sdmc/3ds/aos-dual"
[ -n "$KEEP" ] || rm -rf "$SD"
mkdir -p "$OUT" "$AZHOME/config/azahar-emu" "$SD"; rm -f "$OUT"/*.png
CFG="$AZHOME/config/azahar-emu/qt-config.ini"
[ -f "$CFG" ] || cp "$HOME/sma3d/azahar/config/azahar-emu/qt-config.ini" "$CFG" 2>/dev/null || cp "$HOME/.config/azahar-emu/qt-config.ini" "$CFG"
sed -i -e 's/^is_new_3ds=.*/is_new_3ds=true/' -e 's/^is_new_3ds\\default=.*/is_new_3ds\\default=false/' "$CFG"
[ -n "$NOROM" ] || ls "$SD"/*.gba >/dev/null 2>&1 || cp -f "${ROM:-$HOME/aos-work/rom.gba}" "$SD/game.gba"
[ -f "$AZHOME/data/azahar-emu/sdmc/3ds/dspfirm.cdc" ] || cp "$HOME/sma3d/azahar/data/azahar-emu/sdmc/3ds/dspfirm.cdc" "$AZHOME/data/azahar-emu/sdmc/3ds/" 2>/dev/null
for f in ${EXTRA_FILES:-}; do cp "$f" "$SD/"; done
export XDG_CONFIG_HOME="$AZHOME/config" XDG_DATA_HOME="$AZHOME/data"
export DISPLAY=:$DISP LIBGL_ALWAYS_SOFTWARE=1 QT_QPA_PLATFORM=xcb
rm -f "$AZHOME/data/azahar-emu/log/azahar_log.txt" "$SD/aos-3ds.log"
if ! pgrep -f "Xvfb :$DISP " >/dev/null; then rm -f /tmp/.X$DISP-lock; Xvfb :$DISP -screen 0 1280x1024x24 >/dev/null 2>&1 & XV=$!; sleep 1; fi
"$AZ" -w "$APP" >"$OUT/azahar.log" 2>&1 & AP=$!
WIN=; for i in $(seq 30); do sleep 0.5; WIN=$(xdotool search --pid $AP --onlyvisible 2>/dev/null | head -1); [ -n "$WIN" ] && break; done
[ -n "$WIN" ] && xdotool windowmove "$WIN" 0 0 windowsize "$WIN" 853 526 2>/dev/null
for s in $STEPS; do
  IFS=: read -r op a b <<< "$s"
  case $op in
    w) sleep "$a" ;;
    s) import -window root -crop 853x526+0+0 +repage "$OUT/$a.png" ;;
    e) for i in $(seq "$a"); do sleep 1; grep -q '^closed' "$SD/aos-3ds.log" 2>/dev/null && break; kill -0 $AP 2>/dev/null || break; done ;;
  esac
done
kill $AP 2>/dev/null; sleep 1; kill -9 $AP 2>/dev/null; [ -n "$XV" ] && kill $XV 2>/dev/null
echo "--- azahar errors"; grep -iE 'error|critical|unimpl|unknown svc|fail' "$OUT/azahar.log" | grep -viE 'libEGL|MESA|ZINK' | sed -E 's/^\[[^]]*\] *//' | sort | uniq -c | sort -rn | cut -c1-200 | head -${AZLINES:-8}
# Azahar's own log, a file of its own: an unmapped access reads 0 here and is a crash on a real 3DS
AZLOG="$AZHOME/data/azahar-emu/log/azahar_log.txt"; cp "$AZLOG" "$OUT/azahar_log.txt" 2>/dev/null || echo "!!! no log from Azahar"
U=$(grep -c "UnmappedAccess" "$AZLOG" 2>/dev/null)
if [ "${U:-0}" != 0 ]; then echo "!!! $U UNMAPPED MEMORY ACCESSES: a real 3DS crashes on these"; grep "UnmappedAccess" "$AZLOG" | sed -E 's/^.*UnmappedAccess:[0-9]*: //' | sort | uniq -c | head -8; else echo "--- no unmapped memory accesses"; fi
for p in "$SD"/shot_*.ppm; do [ -f "$p" ] && convert "$p" "$OUT/$(basename "${p%.ppm}").png" && rm -f "$p"; done
echo "--- app log"; tail -${LOGLINES:-20} "$SD/aos-3ds.log" 2>/dev/null | cut -c1-420
[ -n "$LS" ] && ls -la "$SD" | cut -c24- | head -30
sync
