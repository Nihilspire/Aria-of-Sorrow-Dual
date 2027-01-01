# Aria of Sorrow Dual

One APK: *Castlevania: Aria of Sorrow* (USA) drawn wide on one screen, with the whole castle map and a companion on the other. Self-contained (mGBA inside). Forked from Circle of the Moon Dual 0.5; the map screen follows the DS Castlevania Duals.

- **Emulator:** mGBA, libretro fork (MPL-2.0, github.com/libretro/mgba @ 7a12d6d) plus `native/mgba-dual.patch` (No slowdown, a vblank-wait counter, trace hooks for desktop builds). `libretro.c` is compiled into `native/gbacore.c` and linked into `libaosdual.so` with the JNI layer (`gbajni.c`) and the first-start title capture (`extract.c`). HLE BIOS built in.
- **Nothing from the game ships in the APK.** You pick your ROM on first launch: USA, game code A2CE, CRC32 `35536183`, MD5 `e7470df4d241f73060d14437011b90ce`. All art, names and tables come from it at run time. The small letters, icon, launcher backdrop, frames and pull tab are drawn for this app.
- **Battery save:** `game.sav` in the app's files, written when it changes, on pause, quit and leaving the app. Import takes a 32 KB `.sav` or a GameShark `.sps` / `.xps`.
- **Nothing you do right after saving costs you the save (0.7).** mGBA writes a save out about a quarter of a second after the game made it. Before a state is loaded, the game reset or left, or HOME, the game first gets those few frames (`gba_save_settle` in `native/gbacore.c`).
- **RetroAchievements:** softcore only, off until turned on. Only the token RA returns is kept. rcheevos 12.3.0 (MIT), unmodified, in `native/rcheevos`. Not affiliated with RetroAchievements.org.
- **RAM / ROM map:** [RAM-MAP.md](RAM-MAP.md), with how each address was established.

## Wide picture (`native/aoswide.c`)
On by default; Settings > Picture. The picture is 284x160 (16:9) instead of 240x160. It isn't stretched: a second compositor draws every scanline from the live registers, palettes and sprites, and takes the 22 columns each side from the room's own block maps.

- The view stays inside the room. A one-screen room stands between stone borders; where its last 16 columns, which a GBA never shows, are bare or one plain colour beside the wall, it counts as 240 wide (`blank_edge`, `plain_edge`; 0.25). The black frames between two rooms keep the wide picture's width (`was_wide` in `gbacore.c`, 0.25). The title, menus and story scenes stay 240 wide. The HUD keeps to the picture's corner, and the names of enemies and items to its bottom corners.
- Off, the picture and memory are the same as without the feature.
- Not checked: whether enemies appear or start moving inside the extra columns. The game's own distances for that are untouched.

## Graphics effects (`LookRenderer.java`, 0.5; `LookFx.java` and `Look3D.java`, 0.6)
Settings > Picture > Graphics. All of them, and Screen look, are off as it comes. From 0.8 to 0.12 the four effects waited behind the playtest codes; since 0.13 they're ordinary settings again, and one that was on before is on again. They were tried out in `../aos-dual-test` first. The 3D view is an experiment, off as it comes (0.18). With one on, `LookView` draws the top screen with OpenGL ES 2, under `GameView`, which keeps the border, bars, cards and messages.

- **Light and mood** (soft, full): the room is shaded in its area's colour, and what is bright and coloured in the picture (flames, souls, spells) lights the stone round it, with a glow and low mist. Nothing is placed by hand. The HUD, names and damage numbers stay exact. 0.9's strengths are gentler than 0.5 to 0.8's, set by a check of every room (`tests/effects_pass`). Since 0.10 the light follows what shines over about a sixth of a second, so what the game blinks (a save point) doesn't blink the room; hits and other events light it at once. In the save rooms, with any effect on, the stone the game blinks between two colours is shown in the middle of the two (0.11, `calm_look` in `native/aoswide.c`). A bat is never taken for a light (0.12, `DULL` there: sprites known by their 16 colours); since 0.18 neither are the Harpy, the Red and Blue Crow, the Red Minotaur, the minotaurs' axe, the Flesh and Wooden Golem and the Merman, whose fireballs still shine.
- **Layered depth:** the back wall sits further back: it slides up to 5 pixels as you move, and stone, ledges and characters throw shadows on it.
- **Souls and hits** (0.6): what glows and moves (souls, spells, fire) leaves a fading trail. A hit, an enemy's end, a wound, a soul taken in (in its own colour) and MP spent each get sparks, a ring or a glow, which light the stone too. `native/aoswatch.c` (`aw_events`) reads them from the game's memory; nothing is written to it. The HUD stays clear of them.
- **Water and shine** (0.6): under water things sway and light plays over the stone; the surface glints and mirrors what is above it. Floors reflect a little, more on marble than on earth (a table by area). The sea in the Castle Corridor's skies moves.
- **Screen look** (0.6; off, a flat or curved CRT, an LCD grid): on both screens. The last step for the game's picture (`LookRenderer.SCREEN`), and a WebGL canvas laid over the Link page and the menus with the same shader (`app/assets/link/screen.js`). LCD: colour stripes and a dark line round each game pixel. CRT: scanlines, a colour mask, and on the curved one bent glass, which taps on the pages allow for. The borders, bars, cards and messages over the game stay plain. Below 3 screen pixels to a game pixel the pattern fades out. **Since 0.15 (Dec 24)** every dark line of the grid is as strong as the next at any size, since a screen pixel takes the share of the line that lies in it; and a CRT's scanline, wider where the picture is bright, no longer carries more light there.
- **3D view (experimental)** (Off, Tilt, Low; benched from the test branch's 0.8 to 0.17, back since 0.18; it is drawn without the screen look on the game's picture): the room as a box seen by a real camera, from above (16 degrees) or from below and the side (10 and 18). The stone in front has tops, sides and undersides that run back to the wall, characters are a few pixels thick, water has a surface. The camera eases in from the flat picture. The HUD, names, boxes of text and every screen that isn't a room stay flat, and nothing in the scene hides a character. The two cameras stay where they are.
  - **0.18's pass over every room**: lamps that hang on the wall stay on their holders, and the save statue on the one painted there; a back wall that is the far picture goes on past the picture's sides; the layers reach 72 rows above the picture, which Low sees; stone the game draws in the wall's layer stands in front like the rest; solid tiles that are black all over are masonry; the top and bottom 48 rows, which the game never shows and often leaves empty, go on with the stone and the wall next to them, turned over.
  - **0.19, the 25 rooms that pass listed:** crates and brackets, of which the game makes only an 8-pixel strip solid, are found as patches of one colour row in the ground's layer (`objects3`) and stand out from the wall whole, but behind Soma, who jumps up through them. A rope that runs through a ceiling stays on the wall. BG3 counts as wall wherever it moves with the room (scroll kind 1; 39 rooms had shown it as a still sky), and goes on past the picture's sides with what the game has there. 10/5's ship (a scroll kind of its own, 31) is solid. A pit's wall and the trees in front go on into the rows the game never shows; the dome of 4/0 doesn't. Drips and single pixels under a stair have no edges.
  - **0.20, a layer's mark:** whether a pixel hangs on the wall, stands back or is the far picture is told by its coverage. That was odd or even, 255 or 254; an Adreno 722 blends a trace of the next pixel in when it reads a pixel's middle from a smoothed texture, so outlines read 254 and were drawn up on the wall. `gbacore.c cover_out` now hands over sixteen steps, a marked one 8 lower, and `Look3D.PLANE` allows for up to 5 of error and puts the 8 back.
  - What is painted on the back wall (statues, shelves, furniture, windows) is flat: there is nothing in the game that says how deep it is.
- **How:** `native/aoswide.c` (`look_frame`) hands over each frame as three pictures (the picture, the wall alone, the far picture alone), what every pixel is, and what happened in it, from the layers and the room's solidity map. With Wide picture off it does so 240 wide. Frames that aren't a room are shown as they are. For the 3D view it also gives the stone, the wall, the sprites and what lies over them as layers of their own, 96 pixels further to each side, 72 further up and 40 further down, and the stone's edges (`line3`, `edges3`). `native/gbacore.h` has the format.
- If the device can't run the shaders, the app says so and draws as before. Frame blend has no effect while one is on.

## Link screen (`app/assets/link`)
The castle map is the whole screen, in the DS Castlevanias' style (`mapart.js`): plum rooms, white walls, red saves, orange warps, on a dark cloth with the game's own castle-in-the-eclipse picture, read from the ROM. Its frame comes in four styles (0.24, Settings > Link panel > Map border: Chain, Scrolls, Bats, Pewter), thin openwork like the DS games' in motifs of the Duals' own, first drawn for Circle of the Moon Dual; here the chain's corners hold the four kinds of soul. When Next's room is off the edge or under a corner, an arrow points to it.

- **Map:** cells walked in are plum; cells only revealed (or on a map bought from Hammer) are dark, as the game draws them grey. The percentage is the game's own RATE. Small squares are items left (pink: used, blue: gear, green: money), gold diamonds are souls that stand in rooms, skulls are bosses. Tap for x2, drag to pan. Next is hidden until tapped. In the Chaotic Realm, which has no map in the game, the page keeps its own of the cells you have been in.
- **Link panel:** the leather tab on the right edge (or the Link panel button, F6 until you bind a pad button; where the Link has its own screen the Link map button, R3 / F4, does it too) slides it in:
  - **Drops:** the last enemy beaten: picture from the ROM, HP, EXP, kills, and its soul and items, each with the chance at your current luck (owned souls come half as often; the Soul Eater Ring and Rare Ring count). Track counts kills until one drops, pinned over the game. Since 0.17 (Dec 25, the DS Duals' layout) the page lists only the area you're in: its name at the top, one large card (the enemy picked, else the one tracked, else the last one beaten, if it lives here), and a row for every other enemy with its picture and each drop's chance. A boss is listed once it's met: beaten, or in this room. One FILTER button: only enemies whose soul you still need. ALL and HERE are gone. A drop tracked from another area keeps a line with STOP.
  - **Quest:** bosses and the souls that open the way, in the game's order, with the two extra souls the true ending needs (Giant Bat's is the third); items found by area. Since 0.21 the Giant Bat comes after Balore and the Black Panther after Graham, whose doors hold you in till they're beaten.
  - **Souls:** all 120, by kind: what each does, how many you have, who gives it, where and how often. (The ROM also names a "Cagnazzo" soul; no enemy or room gives it, so it isn't counted.)
  - **Status:** HP, MP, EXP to the next level, stats, gear, worn souls, progress.
- **End card:** as the credits begin after play. Sign it; it's kept under Signed cards.
- **Quiet screen:** outside play the dimmed logo fills the whole screen. There is no fast-forward button here: it's on L3, and L3 with R1.

## Menu music (0.13; `native/titlemusic.c`, `TitleMusic.java`)
The launcher plays the game's own title theme, recorded from your ROM: it plays once on the title, 24.6 seconds. It's made once, in the background, the first time the launcher is up with a ROM, right after the title's picture; Start game, leaving the app or picking another ROM stops it at once, and it's then made the next time. It boots the game with an empty, throwaway save folder; your save is never opened. The WAV stays in the app's private files.

- **Settings > Gameplay > Menu music** (on as it comes): off is silent. It never plays in the pause menu or during the game, and starts again from the beginning 2 seconds after it ends.
- **Settings > Gameplay > Capture title again** does the logo and the music again, and asks first.
- A recording that fails isn't tried again by itself; the row's line says so.

## Screens
| Setup | What happens |
|---|---|
| Surface Duo, app spanned | Game on one screen, Link on the other, split at the hinge |
| Second display (AYN Thor style, HDMI) | Link on the second display |
| One screen | The game fills it; the arrow, the Link map button (R3, F4) or the pause menu slides Link in over it. The Link panel button (0.14; F6, no pad button until you bind one) brings it with the panel already open, or opens the panel over the map |
| Split by hand | Settings > Picture > Two-screen options |

## Controls
Touch pad (Auto hides it when a controller connects) and controllers with remapping, combos (L3 with a button), rewind, turbo, fast-forward, four save-state slots.

## Build
```
bash tools/setup_toolchain.sh      # once: sysroot, compiler-rt
bash tools/build_apk.sh            # out/Aria of Sorrow Dual X.Y.apk
python3 tools/make_source_zip.py   # the source zip, checked for keys
```
Needs mGBA @ 7a12d6d with the patch at `~/src/mgba-aos`. The signing key is `tools/aosdual.keystore` with its `.pass`: never in git or a zip. After a change to the letters run `python3 tools/letters.py`. `python3 tools/icon.py` draws the launcher icon (adaptive since 0.26: background, foreground, a one-colour layer, and a plain square for Android 7 and older).

## Tests (desktop; none of them runs Android)
`bash tests/all.sh` runs everything, many at a time, in about two minutes. The ROM, states and pictures live in `~/aos-work`, outside this repo.

| Test | Covers |
|---|---|
| `next_order.py` | the order of Next: no soul is shown before the boss whose room is the only way to it, by the ROM's doors and by walking at Balore's and Graham's. Which soul each way on asks for isn't checked |
| `wide_rooms.py`, `wide_play.py` | the wide picture's middle 240 columns against mGBA's own in the rooms, menus, a new game, doors; off = unchanged. Counts frames after Soma has left a room too |
| `wide_spots.py` | the same, counting only frames with Soma in play in the room, from several spots: 297 of 343 rooms; it lists the other 46 |
| `looks_rooms.py` | the effects' layers in every room, 284 and 240 wide: the picture they carry is the wide picture to the bit, and the 3D view's layers laid over each other are that picture again |
| `looks_draw.py test` | `LookRenderer`'s own code, run on the desktop and drawn by headless Chromium's WebGL: both effects off = the game's picture exactly, the HUD exact with them on, fades stay dark, no GL error |
| `looks_draw.py test3` | the same for souls and hits, water and both 3D cameras: the HUD exact, menus flat and exact, each kind of event shows where it happened, everything off = the game's picture |
| `looks_draw.py near` | 0.20: six rooms drawn with a phone's reading error (1/256 of a pixel either way, and twice that) must be the exact picture; 0.19 fails. `NUDGE=1` does it to any drawing |
| `screen_look.py top, link, menu, even` | the screen look on the game's picture, the Link page and the menus: no GL error, as bright as without, scanlines and corners, taps on the curved glass, a lost context, no WebGL; both copies of the shader the same. `even` (`look_even.py`, the same file in every Dual with this shader): a made-up card at every size the app draws at, each patch as bright as without the look and each dark line like the next. 0.14's shader fails it |
| `linktest.py tabs, facts, frames, following, sky, drawer, end, panel, tour` | the pages at five sizes; numbers, totals, every soul, bought maps and the Realm on real saves; the borders; Next's mark for every target; the end card with real touches; the tour |
| `menutest.py`, `keymap/` | menu layout at eleven sizes and its use; controller buttons, the Link map and Link panel keys |
| `watch.py kills, odds, save` | kills against the EXP given in 117 rooms; 2,880 kills against the drop odds; the counts kept on disk |
| `wide_save.py` | the save point's box, whole and in its place in the wide picture, at 15 saves. Fails on 0.7 |
| `wide_plate.py` | the HUD at 284 against the game's own at 240 while a soul's name plate is up and while thrown bones push the HP number down the sprite list: number, bar and plate exact, each in its corner. Fails on 0.21 |
| `boss_plate.py` | the app's boss bar stands clear of the game's own name plate (0.23): the plate measured for all 11 bosses' names, against the room `GameView.java` keeps for it at 240 and 284 |
| `looks_bats.py` | with the effects on, a bat gives no light and leaves no glow, though the lining of its wings has a flame's colours; in the 10 bat rooms its sprites are marked and nothing else is. Fails on 0.11 |
| `looks_dull.py` | the same for the seven enemies of 0.18, each met in a room; the Merman's fireballs still shine. Fails on 0.17 |
| `looks_3d.py` | what 0.18 put right in the 3D view's layers, in seven rooms: lamps and the save statue hang on the wall, stone drawn in the wall's layer stands in front, no black tiles, nothing dark past the rows the game shows. And what 0.19 did, in seven more: crates and brackets whole, the rope, the hedge, the ship, the dome, the specks under the stairs. 0.18 fails those seven, 0.17 the others |
| `looks_calm.py` | with the effects on, the stone of the 20 save rooms, which the game turns orange and teal every 3 frames, stands still; everything else and the palette in memory are the game's. Fails on 0.10 |
| `looks_flicker.py` | by the Top Floor's flickering fire the picture with the effects changes from frame to frame no more than a quarter over the game's own. Fails without 0.10's easing |
| `wide_green.py` | no placeholder tiles at the right-hand door of Chapel 1/6, where a slower layer's map goes on past what the game scrolls to. Fails on 0.8 |
| `wide_flash.py` | every frame of the way through a door into every room: never 240 wide between two wide frames, or the stone border flashes. 0.24 fails it in all 342 |
| `wide_strip.py` | the right edge of every one-screen room: no black strip between the wall and the border, and one width for as long as the room can be seen. 0.24 fails it in 22 |
| `titlemusic.py java, native, page` | the menu music: when it records, stops, gives up and plays; the recording stopped by another thread and made again, the same to the byte; which screens ask for it |
| `savetest.py` | a slot loaded, the game left or reset, HOME with the app closed after it, a rewind, at any moment round a save: `game.sav` is always the player's newest. Fails on 0.6 |
| `apilevel.py` | no class, method or field newer than Android 6 (the manifest's minSdkVersion) is used without asking the version first. Fails on 0.15 (Export save) |
| `save/save.sh`, `rewind/rewind.sh`, `stability/run.py`, `ra/jvm/jvm.sh`, `panel/` | save import, rewind, threads and file faults, RetroAchievements against a mock server, panel sizes |

## The New 3DS version (`native/ctr`, `tests/ctr`)
A port in C for the New 3DS and New 2DS, on the same mGBA, `aoswide.c`, `aoswatch.c` and `ra.c`. [native/ctr/README.md](native/ctr/README.md) has how it's put together, what differs from Android, its build and its tests. `tests/all.sh` doesn't run those.

## Licence and credits
GNU General Public License, version 3 or later (`LICENSE`): `native/ra.c` goes back to SeedlessDS's `ra_client.c`, which is under it. The parts keep their own licences: mGBA (MPL-2.0), rcheevos (MIT). The enemy table's layout and other data formats were first read about in LagoLunatic's DSVEdit (MIT), many RAM addresses in RetroAchievements' code notes; all were then checked on this ROM. Castlevania belongs to Konami; this is a fan project.
