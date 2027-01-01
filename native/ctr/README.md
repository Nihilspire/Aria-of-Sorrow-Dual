# Aria of Sorrow Dual 3DS (alpha)

*Castlevania: Aria of Sorrow* (USA) on a New 3DS or New 2DS: the game drawn wide on the top screen, the whole castle map and the companion on the bottom one, by touch. A port of Aria of Sorrow Dual for Android, on Metroid Fusion Dual 3DS's frame. The old 3DS and 2DS aren't a target: they lack the processor core this needs.

**0.3 hasn't run on a real 3DS yet.** 0.2 has, for about ten minutes: 60 frames a second nearly throughout, with the 3D slider and Smooth scaling on and the other effects off. Everything else here was checked in the Azahar emulator and by tests on a computer. "Not confirmed on a 3DS", at the end, says what only the console can show.

## Install
1. Extract the SD zip at the card's root. It holds `3ds/aos-dual` and `cias`.
2. Put your own ROM in `sdmc:/3ds/aos-dual`, as any `.gba` name: USA, game code A2CE, CRC32 `35536183`. The app checks it and says so if it's another one. Nothing from the game ships in these files.
3. Install `cias/Aria of Sorrow Dual 3DS.cia` with FBI, or run `3ds/aos-dual/Aria of Sorrow Dual 3DS.3dsx` from the Homebrew Launcher.
4. Sound needs `sdmc:/3ds/dspfirm.cdc` (the DSP1 homebrew makes it, once for all homebrew).

On its first start the launcher takes the logo and records the title theme from your ROM, in the background, with an empty throwaway save. It's done once. Your save is never opened for it.

**Your saves.** `game.sav` in the same folder is a plain 32 KB `.sav`, the same as the Android app's Export save and most emulators'. To bring one over, name it `import.sav` (or `.srm`, `.sps`, `.xps`), put it in `sdmc:/3ds/aos-dual` and use Settings > Gameplay > Import save; it asks before it replaces anything. Android's save *states* don't fit here, only saves.

## Buttons
All but the D-pad can be changed in Settings > Controller buttons, the combos too.

| 3DS | Does |
|---|---|
| D-pad, Circle Pad | The D-pad |
| A, B, L, R, START, SELECT | As on the GBA |
| X, Y | Turbo A, turbo B |
| ZR, or SELECT + START | Pause menu |
| ZL, tapped | Fast forward on or off |
| ZL (held) + L | Save to slot 1 |
| ZL (held) + R | Load slot 1 |
| ZL (held) + X | Rewind, for as long as it's held |
| ZL (held) + Y | Fast forward on or off |
| 3D slider | Depth in rooms, once Settings > Picture > Graphics > 3D slider is on (not on a New 2DS) |

## The picture
The game is drawn wide by the app, from the room's own maps, not stretched. Settings > Picture > Wide picture:

| Choice | Picture | On the screen |
|---|---|---|
| Fill 1.5x (as it comes) | 266x160 | 400x240, 1.5 screen pixels to one of the game's: the whole screen, no borders |
| Full width | 284x160 | 400x225, a little smaller |
| 1:1 | 320x160 | 1:1, small, with borders |
| Off | 240x160 | 360x240, with borders |

**Smooth scaling** (on as it comes, new in 0.2) gives every one of the game's pixels the same width: at 1.4 to 1.5 screen pixels each, taken one for one, every other one came out twice as wide as the next, and letters looked ragged. Off: hard pixels. It does nothing at 1:1.

Integer scale draws any of them 1:1. Fill the screen, under Picture shape, stretches to 400x240.

## Parity with Android 0.24

| Android | 3DS |
|---|---|
| Game core, HLE BIOS, No slowdown | **Ported**: the same mGBA with the same patch, with its hot loops rewritten for this processor (`armfast.c`, `dmafast.c`, `proxyfast.c`, `sound3ds.c`) |
| ROM checked by CRC32 | **Ported.** Change ROM: not here, the ROM is a file you put on the card |
| Battery save, written through a new file; import of `.sav`, `.sps`, `.xps` | **Ported.** Import is by file name; export isn't needed, `game.sav` is on the card |
| Nothing you do right after saving costs you the save | **Ported** |
| Wide picture, its room edges, HUD in the corner, names in the bottom corners | **Ported** (the same `aoswide.c`), at other widths, as above |
| Stone borders | **Ported**, where the picture leaves room |
| Boss HP, tracked drop, Show FPS over the game | **Ported** |
| Castle map, its four borders, percent, items, souls, bosses, Next and the arrow to it, x2, pan, the Chaotic Realm's own map | **Ported**, pixel for pixel. Borders new in 0.3: Chain (as it comes, and for whoever had one of the older five), Scrolls, Bats, Pewter |
| Link panel: Drops, Quest, Souls, Status, FILTER, Track | **Ported**, pixel for pixel |
| End card with a signature, Signed cards, quiet screen, both tours | **Ported.** A signature is kept to 6000 points |
| Launcher with its scene, pause menu, settings, help lines | **Ported.** One row less on the launcher (Change ROM) |
| Menu music and the title's logo from your ROM | **Ported** |
| Four save-state slots with pictures, Continue, quick save | **Ported** |
| Rewind, fast forward, turbo | **Ported.** Rewind keeps fewer moments, to fit the memory |
| Controller buttons and combos | **Changed**: the 3DS's buttons, and one combo key |
| GBA LCD colors, Frame blend | **Ported** |
| Screen look: LCD grid, CRT curved, CRT flat, both screens | **Changed**: the pattern is laid over the picture at the screen's own pixels. With 1.5 screen pixels to one of the game's, or one to one on the bottom screen, it is coarser than on a phone |
| Light and mood | **Changed**: the light is worked out on a coarse grid and laid over wall, stone and characters apart. No low mist, no relief on the stone |
| Layered depth | **Ported** |
| Souls and hits | **Changed**: sparks, rings and glows. No fading trails |
| Water and shine | **Changed**: the water sways, mirrors and glints, floors reflect. No play of light on the stone under water |
| 3D view, Tilt and Low | **Not here.** It draws four pictures of 512x272 a frame and a pixel shader over a built scene; this console has no pixel shaders, and it would cost full speed. Instead: the 3D slider gives the flat picture real depth, the wall behind the stone behind the characters |
| RetroAchievements | **Ported**, see below |
| Playtest codes | **Ported** |
| Touch pad, screen layouts, two-screen options, hinge, notification, file picker | **Not here**: Android's own |
| Link panel's tab by a button | **Not here**: the Link page is always up, its tab is a tap away |

**Since Android 0.24:** the source here shares `aoswide.c` with Android 0.25, so the next build has its fix for the black strip at the right edge of some rooms. 0.25's other fix, the stone border at doors, is in Android's `gbacore.c`, and isn't in `gbacore3ds.c`. So `wide_same.py` now finds black frames between rooms 240 wide here and wide on Android (110 of 2328 pictures, all of them black); every other picture is the same.

All Graphics settings are off as they come. Light, Layered depth, Souls, Water and the 3D slider need the picture drawn in separate layers, which costs time: see below.

### RetroAchievements
Softcore only, off until you turn it on (Settings > RetroAchievements), as on Android, with the same rcheevos 12.3.0. You log in with the 3DS's own keyboard. The password goes to retroachievements.org once, over an encrypted connection, and isn't kept; the login token RA sends back is, in `ra.cfg` on the SD card, so treat that file as private. The app names itself `AosDual` to RA's server.

- The connection is libcurl and mbedTLS, with 25 root certificates built in (`cacert.inc`, made by `gen_ca.py` from Mozilla's list). The server's certificate is always checked, so **the 3DS's date must be right**.
- Unlocks and the set's card show over the game, the whole list is in the pause menu and under RetroAchievements. With no network the game goes on, and an unlock is sent when there is one again while the app is open.
- Tested against a stand-in server on a computer. On a console, 0.2 logged in to the real service over Wi-Fi and followed a challenge's progress; whether an unlock arrives there hasn't been checked.

## Speed
On a New 3DS, 0.2 kept 60 frames a second and showed 60 pictures nearly throughout its first ten minutes, with the 3D slider and Smooth scaling on. 0.1 with every effect, the LCD grid and 3D on showed 38 to 44 pictures a second.

Azahar counts instructions, so it can't say how fast a real console is. By its count, ordinary rooms run at full speed with the wide picture, and the busiest places (the first fight, the entrance hall, the clock tower's gears, the game's own file menu) at 40 to 60 frames a second. On a console, other ports have taken anything from half to twice the time Azahar gave. With Light, Layered depth or Water on, the heavy rooms fall behind there. When drawing falls behind, pictures are left out before the game slows down.

`aos-3ds.log`, in the same folder, has a line every five seconds: the frame rate, pictures shown and left out, and how long the game, the drawing core, the bottom screen, the effects and the achievements took. **Read it from a console before changing anything for speed.**

## Files on the card
All in `sdmc:/3ds/aos-dual`: `game.sav` (the save), `auto.st` (Continue), `quick.st`, `slot1.st` to `slot4.st` with their pictures `.th`, `.ra` beside a state (its achievements' progress), `watch.bin` (kills, the tracked drop), `realm.bin`, `aos-dual.cfg` (settings), `ra.cfg` and `ra/` (RetroAchievements), the title's logo and music, `aos-3ds.log`. Everything is written to a new file first and only then takes the old one's place, on a thread of its own, so the game doesn't wait for the card and a power cut leaves a whole file.

## How it's put together
- `main.c`: the loop, states, launcher, log. `gbacore3ds.c`: mGBA's face. `aoswide.c`, `aoswatch.c` and `ra.c`, one folder up, are shared with Android.
- **Cores:** the game runs on the first core. The third core draws: mGBA's own scanlines and the wide picture, from a queue. The bottom screen, the SD card and the network have threads of their own.
- `aoslink.c`, `aosgfx.c`, `aosmenu.c`, `aosscene.c`, `aoskit.c` are `link.js`, `mapart.js`, `aosgfx.js`, `menu.js` and the rest in C, over `canvas.c`, which draws as a browser's canvas does. `gen_tables.py` makes their tables from the pages' own.
- **Effects without pixel shaders** (`wideplanes.inc`, `looks3ds.c`, `top.c`): the wide picture is cut into wall, stone, characters and what lies flat on top. Each is one rectangle for the GPU, whose texture stages multiply in the shade and add the light. Sparks are quads. The 3D slider draws them twice, moved apart by depth.
- `ra3ds.c`: Android's `Ra.java` in C, with the network on a thread under the drawing one.

## Build
```
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
make -C native/ctr -j8 MGBA=/path/to/mgba OUT=/path/to/build
OUT=/path/to/build bash native/ctr/cia/build_cia.sh
```
Needs devkitARM, libctru, citro3d and the 3DS portlibs curl, mbedtls, libpng and zlib; makerom and bannertool for the `.cia`. mGBA is the libretro fork at 7a12d6d with `native/mgba-dual.patch`. `tests/ctr/make_release.sh` makes the four files of a release.

## Tests
They need the ROM and the work folder of the main README.

| Test | Covers |
|---|---|
| `core_same.py [frames]` | the rewritten loops against plain mGBA: memory and picture the same after every frame |
| `wide_same.py [every]` | the fast wide picture against Android's, at all widths: the rooms, saves, doors and a new game's opening |
| `planes_same.py [every]` | the effects' layers laid over each other are the wide picture again |
| `link_parity.py`, `menu_parity.py` | the bottom screen against Android's pages in headless Chromium, pixel by pixel, from the same memory; and the menus' use, 90,000 checks |
| `ra.sh plain, big, tls, badtls, offline` | RetroAchievements against the stand-in server: login, set, unlock, a certificate that isn't right, no network |
| `build_test.sh SCRIPT`, `azahar_run.sh` | a build that plays a script by frame and takes pictures, in Azahar. Every read of unmapped memory is listed: Azahar goes on, a console would crash |
| `sd_boot.sh VERSION` | the delivered zip on a clean card, as `.3dsx` and as installed `.cia` |
| `smooth_same.py HARD SMOOTH` | a still with Smooth scaling on, against what it should be, worked out from the same still with it off |
| `play_keys.sh NAME DISPLAY VERSION STEPS` | the delivered zip played with Azahar's own keys: a new game into play, an existing save, saving at a statue, a state, the power cut, Continue |

## Not confirmed on a 3DS
- That it starts as `.3dsx` (0.1 did as `.cia`).
- The frame rate in the heaviest rooms, and with each Graphics setting on in this version.
- Sound without crackle. ZL and ZR. Sleep and wake.
- An achievement unlocked from the console.
- How strong the 3D slider's depth should be, and how the screen looks read on the real screens.

## Credits and licences
Aria of Sorrow Dual 3DS is free software under the GNU General Public License, version 3 or later. Its parts keep their own licences: mGBA (MPL-2.0; its licence and this project's patch are beside this file on the card), rcheevos (MIT), libcurl (curl licence), mbedTLS (Apache-2.0), libpng, zlib, libctru and citro3d (zlib). Their texts are in `licenses`. `ra.c` follows the structure of SeedlessDS's RetroAchievements client (GPL-3.0-or-later). Not affiliated with RetroAchievements.org. Castlevania belongs to Konami; this is a fan project, and you need your own copy of the game.
