#!/bin/bash
# all.sh - every test, eight at a time (more only slows the timed page tests), each one's log in ~/aos-work/log. A minute or two on a 24-core PC. Exit code 1 if any fails.
# Needs ~/aos-work: rom.gba, saves/*.sav, st/*.st, t/e_*.bin, t/t.kit (README.md, Tests).   all.sh quick: without the slow WIDE rounds
T=$(cd "$(dirname "$0")" && pwd); L=$HOME/aos-work/log; rm -rf "$L"; mkdir -p "$L"; cd "$T"
S=$HOME/aos-work/saves; B=$HOME/.cache/aos-dual-build; export NOBUILD=1
make -C $B/native ROOT=$B TARGET=host MGBA=$HOME/src/mgba-aos -j12 host > "$L/build.log" 2>&1 || { tail -5 "$L/build.log"; exit 1; }
{ for x in drops tabs facts frames following end panel tour drawer sky here; do echo "link_$x|python3 linktest.py $x"; done
  for k in 1 2 3 4 5 6; do echo "menu_$k|python3 menutest.py layout $k/6"; done; echo "menu_ways|python3 menutest.py ways"
  for x in java native page; do echo "music_$x|python3 titlemusic.py $x"; done
  for x in kills odds save; do echo "watch_$x|python3 watch.py $x"; done
  echo "apilevel|python3 apilevel.py"; echo "next|python3 next_order.py"; echo "keymap|bash keymap/keymap.sh"; echo "stability|python3 stability/run.py"; echo "rewind|bash rewind/rewind.sh"; echo "save|bash save/save.sh $S/*.sav"; echo "savetest|python3 savetest.py"; echo "ra|bash ra/jvm/jvm.sh"; echo "looks_draw|python3 looks_draw.py test"; echo "looks_draw3|python3 looks_draw.py test3"; echo "looks_flicker|python3 looks_flicker.py"; echo "looks_calm|python3 looks_calm.py"; echo "looks_bats|python3 looks_bats.py"; echo "looks_dull|python3 looks_dull.py"; echo "looks_3d|python3 looks_3d.py"; echo "looks_near|python3 looks_draw.py near"
  for x in top link menu even; do echo "screen_$x|python3 screen_look.py $x"; done
  echo 'panel|O=$(mktemp -d); javac -d $O ../app/src/com/jack/aosdual/LayoutPick.java ../app/src/com/jack/aosdual/PanelGeom.java panel/*.java && for c in LayoutPickTest PanelGeomTest; do java -ea -cp $O com.jack.aosdual.$c || exit 1; done'
  [ "$1" = quick ] || { for x in menus new doors off; do echo "play_$x|python3 wide_play.py $x"; done; echo "play_hud|python3 wide_hud.py"; echo "play_names|python3 wide_names.py"; echo "play_plate|python3 wide_plate.py"; echo "play_boss|python3 boss_plate.py"; echo "play_save|python3 wide_save.py"; echo "play_green|python3 wide_green.py"; echo "play_flash|python3 wide_flash.py"; echo "play_strip|python3 wide_strip.py"; for k in 1 2 3 4 5 6 7 8; do echo "looks_$k|python3 looks_rooms.py p${k}of8"; done; for k in 1 2 3 4 5 6 7 8; do echo "rooms_$k|python3 wide_rooms.py p${k}of8"; echo "spots_$k|python3 wide_spots.py p${k}of8"; done; }
} | tr '\n' '\0' | xargs -0 -P 8 -I{} bash -c 'l="$1"; n="${l%%|*}"; s=$(date +%s); timeout 400 bash -c "${l#*|}" > "$2/$n.log" 2>&1; r=$?; echo "$([ $r = 0 ] && echo ok || echo "FAIL $r") $n $(( $(date +%s) - s ))s: $(tail -1 "$2/$n.log" | cut -c1-150)"' _ {} "$L" | tee "$L/summary"
! grep -q '^FAIL' "$L/summary"
