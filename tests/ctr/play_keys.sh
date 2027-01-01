#!/bin/bash
# play_keys.sh NAME DISPLAY VERSION "STEPS": the delivered "(SD root).zip" on an emulated card of its own, played with Azahar's own keys, as a player would.
# STEPS: k:KEY[:SECONDS] a key held (a s z x: A B X Y; m n: START SELECT; q w 1 2: L R ZL ZR; t g f h: up down left right), w:SECONDS wait, s:NAME a picture of both screens.
# KEEP=1 goes on with the card as the last run left it. SAVE=file: its game.sav (SAVEAS: another name, import.sav). HARD=1: the power goes at the end. Nothing here touches a real card.
# What had made keys seem impossible headless: Azahar asks about an update as it starts, and that box takes them. It is told not to look for one.
R=$(cd "$(dirname "$0")/../.." && pwd); P=$(dirname "$R"); A=$HOME/aos-work/ctr/keys/$1; O=$A/out; SD=$A/data/azahar-emu/sdmc; D=$SD/3ds/aos-dual; CFG=$A/config/azahar-emu/qt-config.ini
AZ=${AZAHAR:-$HOME/aos-work/tools/azahar/azahar}
if [ -z "$KEEP" ]; then
  rm -rf "$A"; mkdir -p "$A/config/azahar-emu" "$SD/3ds"; cp "$HOME/aos-work/ctr/az6/config/azahar-emu/qt-config.ini" "$CFG" || exit 1
  (cd "$SD" && unzip -q "$P/Aria of Sorrow Dual 3DS $3 (SD root).zip") || exit 1
  cp "${ROM:-$HOME/aos-work/rom.gba}" "$D/Castlevania - Aria of Sorrow (USA).gba"; cp "$HOME/aos-work/ctr/az6/data/azahar-emu/sdmc/3ds/dspfirm.cdc" "$SD/3ds/" 2>/dev/null
  [ -n "$SAVE" ] && cp "$SAVE" "$D/${SAVEAS:-game.sav}"
fi
sed -i -E 's/^(check_for_update_on_start)=.*/\1=false/; s/^(check_for_update_on_start.default)=.*/\1=false/; s/^is_new_3ds=.*/is_new_3ds=true/; s/^(is_new_3ds.default)=.*/\1=false/' "$CFG"
mkdir -p "$O"; rm -f "$O"/*.png "$D/aos-3ds.log" "$A/data/azahar-emu/log/azahar_log.txt"
export XDG_CONFIG_HOME=$A/config XDG_DATA_HOME=$A/data DISPLAY=:$2 LIBGL_ALWAYS_SOFTWARE=1 QT_QPA_PLATFORM=xcb
Xvfb ":$2" -screen 0 1280x1024x24 >/dev/null 2>&1 & XV=$!; sleep 1
"$AZ" -w "$D/Aria of Sorrow Dual 3DS.3dsx" > "$O/az.log" 2>&1 & AP=$!
for i in $(seq 60); do sleep .5; grep -q 'the launcher$' "$D/aos-3ds.log" 2>/dev/null && break; done; sleep 1.5
WIN=$(xdotool search --pid $AP --onlyvisible 2>/dev/null | head -1); [ -n "$WIN" ] || { echo "no window"; kill $AP $XV; exit 1; }
xdotool windowmove "$WIN" 0 0 windowsize "$WIN" 853 526 windowfocus "$WIN"; sleep .7
for s in $4; do
  IFS=: read -r op a b <<< "$s"
  case $op in
    w) sleep "$a" ;;
    s) xdotool windowmove "$WIN" 0 0; sleep .2; import -window root -crop 853x526+0+0 +repage "$O/$a.png" ;;
    k) xdotool keydown "$a"; sleep "${b:-.25}"; xdotool keyup "$a"; sleep .25 ;;
  esac
done
if [ -n "$HARD" ]; then kill -9 $AP; else kill $AP; fi; sleep 1; kill -9 $AP 2>/dev/null; kill $XV
U=$(grep -c UnmappedAccess "$A/data/azahar-emu/log/azahar_log.txt"); echo "== $1: $U unmapped memory accesses"; tail -"${LOGLINES:-4}" "$D/aos-3ds.log" | cut -c1-230
[ "$U" = 0 ]
