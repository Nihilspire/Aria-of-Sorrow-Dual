# Aria of Sorrow Dual 0.27

*Castlevania: Aria of Sorrow* (Game Boy Advance, USA) on two screens: the game drawn wide on the main screen, and the whole castle map on the other (the Link screen). A panel slides in over the map with every enemy's soul and items at your real chance, the bosses and the souls that open the way, all 120 souls, and your stats. Mainly for dual-screen handhelds, but it works on single-screen ones too, with the Link screen sliding in over the game.

![Aria of Sorrow Dual, for Castlevania: Aria of Sorrow on the Game Boy Advance. A mod by nihilspire](social-preview.png)

## AI assisted?
- Feel free to skip if you feel strongly about the topic. Initial RAM mapping and code was done with assistance of Claude's `Opus 5.5` and `Opus 5.6` models. Code is open source so feel free to human it up if you want to.

An unofficial fan project for Android. You need your own copy of the game: nothing from the game comes with the app. The recordings on this page show the game in the app.

## Design Philosophy
The goal of these projects is to take the most common complaints of a game and see if they can be mitigated through more information. Old reviews, internet forums, and videos are researched beforehand to see where extra information can help.

## What it does
- **Wide picture:** more of each room at both sides, at 16:9 instead of the GBA's 3:2. It isn't stretched: the extra columns are drawn from the room itself. Rooms one screen wide get stone borders, and the title, menus and story scenes keep the GBA's shape.

  ![The GBA's own picture opens out to the wide one](gifs/01-see-more-of-the-castle.gif)

- **The whole castle on the second screen:** the map fills in as you explore and follows Soma, with the game's own percentage. Rooms you only know from a bought map are dark. Small squares are items you left behind, gold diamonds are souls that stand in rooms, skulls are bosses. Tap to zoom, drag to look around. **Next** names the next boss or key soul, and stays hidden until you tap it. If its room is off the edge of the map, an arrow points the way.
- **A map for the Chaotic Realm:** the game has none there, so the app keeps its own of where you have been.

  ![Soma goes through a door and down to the water, and the map follows](gifs/02-mini-map-that-follows.gif)

- **The Link panel:** tap the tab at the map's right edge to slide in **Drops**, **Quest**, **Souls** and **Status**, and again to put it away.

  ![The Link panel slides in over the map, then its four pages](gifs/03-drops-quests-souls-and-stats.gif)

- **Track a soul or a drop:** the panel lists the enemies of the area you're in and what they leave. The last one you beat gets a large card with its picture, HP, EXP, and its soul and items with the chance at your current luck. Tap **Track** and the app counts your kills until you get one, shown over the game. The map lights the rooms where that enemy lives.

  ![A tap on Track, and the app counts the kills until the Skeleton soul drops](gifs/04-soul-hunting-tracker.gif)

- **Every soul explained:** all 120 by kind, what each does, how many you have, who gives it, where and how often.

  ![The soul list, and what a soul does and who gives it](gifs/05-all-120-souls-explained.gif)

- **Boss HP:** a bar over the game for the boss you're fighting.
- **Screen look:** an LCD grid, or an old television with curved or flat glass, on both screens and the menus. Off at first.

  ![The screen looks, LCD and CRT, on both screens](gifs/06-lcd-or-crt-on-both-screens.gif)

- **Four map borders:** Chain, with a soul of each kind in its corners, Scrolls, Bats and Pewter, all drawn for this project.

  ![The four map borders, one after another](gifs/07-map-borders.gif)

- **Save states:** four slots, each with a picture, plus a quick save and **Continue**.
- **Rewind:** hold L3 and X to go back.
- **No slowdown:** extra speed in the busy rooms where the GBA slowed down.
- **Fast-forward:** press L3, or L3 + R1; again for normal speed.
- **Your own buttons:** every function on any button, plus combos with one combo key.
- **Saves in and out:** bring in a save from another emulator or a GameShark file, or take yours out.
- **End card:** at the ending, the Link screen shows your time, mode, level, map, souls and items. Sign it with your finger and it's kept under **Signed cards**.
- **Menu music:** the launcher plays the game's own title theme, which the app records from your game file.
- **Tours:** the launcher and the Link screen each show a short tour the first time.
- **RetroAchievements (softcore):** log in with your RetroAchievements.org account and earn the game's achievements as you play. **Achievements** lists the whole set, with what you have and how far along the counted ones are. Off at first.

## What you need
- **Android 6.0 or newer**, 64-bit (arm64-v8a).
- **Two screens or one.** Two show the full layout. On one, the Link screen slides in over the game (see Screens). Played on the Retroid Pocket Duo.
- **Your own *Castlevania: Aria of Sorrow* (USA) game file:** a plain `.gba` file, not zipped, 8 MB. CRC32 `35536183`, SHA-1 `abd71fe01ebb201bcc133074db1dd8c5253776c7`. The app checks the file when you pick it and takes only this one: other regions and changed ROMs (hacks, randomizers) are refused.
- **For RetroAchievements:** an internet connection and a RetroAchievements.org account.
- Nothing else. The first time, the app reads the title screen from your game file and records the title theme in the background. Your save isn't touched.

## Install
1. Download `Aria.of.Sorrow.Dual.0.27.apk` from the newest release:
   <https://github.com/Nihilspire/Aria-of-Sorrow-Dual/releases/latest>
2. Open it on the device. The first time, Android asks you to allow installs from the app you opened it with (your browser
   or file manager).
3. Start **Aria of Sorrow Dual** and choose **Pick ROM**, then pick your game file. The app keeps its own copy, so the
   file can stay where it is.
4. Choose **Start game**.

**Updating:** install the new APK over the old one. Your saves stay.

**Uninstalling deletes your saves, save states and signed cards.** Take your save out first with Settings > Gameplay >
Export save, from the launcher.

## Screens
Settings > Picture > Screen layout. Auto is the default, and picks by the screens it finds.

| Screen layout | Main screen | Second screen |
|---|---|---|
| **Auto** | The game | The Link screen. With no second screen, the same as Single screen |
| **Second screen** | The game | The Link screen |
| **Single screen** | The game fills it; the Link screen slides in over it (the arrow at the edge, R3, or the pause menu's Link panel) | Not used |

With Auto or Second screen, **Two-screen options** on the same page has the rest:
- **Split** (Auto, Off, Side by side, Top + bottom) and **Hinge gap** divide one tall or spanned screen in two.
- **Swap screens** puts the game on the other screen.
- **Link side panel** puts the Link screen beside the game on one wide screen.
- **Second display** (on at first) puts the Link screen on a second display when one is connected.

**To play without the Link screen,** turn **Link panel** off in Settings > Link panel.

## Controls
Face buttons are named by position, as on a Nintendo-style pad: B is the bottom one, A the right, Y the left, X the top.

| Button | Does |
|---|---|
| D-pad | D-pad |
| B / A | B / A |
| Y / X | Turbo B / turbo A |
| L1 / R1 | L / R |
| Select, Start | Select, Start |
| L2 / R2 | Quick save / quick load |
| L3 | Fast-forward on or off, and the combo key while held |
| L3 + L1 / L3 + L2 | Save slot 1 / load slot 1 |
| L3 + X (hold) | Rewind |
| L3 + R1 | Fast-forward on or off |
| R3 | Link map: the Link screen in or out on one screen, the Link panel in or out on two |
| Mode, Back, or Select + Start | Pause menu. Back closes what's open over the game first |

**Link panel** is a button of its own that goes straight to the panel. It has no pad button until you give it one.

Change any of them in Settings > Controller buttons: pick a row, then press its new button within 3 seconds. A button
already in use swaps with it. Press nothing and the row is left empty; Back leaves it as it was. Back itself can't be
changed. **Back to defaults** puts the table above back.

**Touch:** without a controller, on-screen buttons appear (Settings > Touch pad: Auto, On or Off, and Pad opacity).

**Keyboard:** Z / X are B / A, A / S are L / R, Enter is Start, right Shift is Select, Esc the pause menu, Tab fast-forward,
F5 / F7 quick save / load, F4 Link map, F6 Link panel.

## The Link screen
- **The map:** the area and how much of the castle you've seen are at the top, Next at the bottom.
- **Drops:** the enemies of the area you're in: one on a large card, the rest in rows with their pictures and chances. Tap a row to put that enemy on the card. A boss is listed once you've met it. **Filter** keeps only those whose soul you still need.
- **Quest:** bosses and the souls that open the way, in the game's order and ticked off as you go, with the two extra souls the true ending needs. Items found by area are there too.
- **Souls:** every soul by its kind. Tap one to read what it does and who gives it.
- **Status:** HP, MP, EXP to the next level, stats, what you wear, the souls you have set, and how much you've found.

Outside play, the Link screen shows the game's logo, dimmed.

## Default settings
- **Picture:** Screen layout (Auto), Wide picture (On), Picture shape (Square, or Fill), Integer scale (Off), Borders (On).
- **Picture > Graphics:** Screen look (Off; LCD grid, CRT curved, CRT flat), GBA LCD colors (Off), Frame blend (Off; hidden while an effect or Screen look is on). The other rows are unfinished experiments, all off: Light and mood, Layered depth, Souls and hits, Water and shine, and 3D view (experimental).
- **Picture > Over the game:** Boss HP (On), Tracked drop (On), Show FPS (Off).
- **Gameplay:** No slowdown (On), Rewind (On), Game sound (On), Menu music (Title theme), Skip launcher (Off). From the launcher also App tour, Import save, Export save and Capture title again; in a game, Reset game.
- **Link panel:** Link panel (On), Tab size (Normal; Large, Larger), Map border (Chain; Scrolls, Bats, Pewter), Guide (On: where to go next), Map marks (On), All rooms (Off: shows the whole map, unseen too), Map zoom (X1). In a game also Link tour.
- **Touch pad:** Touch pad (Auto), Pad opacity (70%).
- **Controller buttons:** see Controls.
- **RetroAchievements** (Off): On or Off, Log in or Log out, and Achievements once the set is loaded.
- **Signed cards** (once you've signed one; in a game it's in the pause menu): your end cards. **Delete** removes one.

A line under the buttons says what the one under the cursor does.

## Saves
- **The game's own save** is kept in the app, and written as it changes and when you pause, quit or leave the app.
- **Continue** starts where you left off: the app keeps your place when you leave the game. **Start game** then asks first,
  since that place is left behind; your game's own saves stay.
- **Save states** (the launcher and the pause menu): four slots, each with a picture. Loading one doesn't change the game's
  own save.
- **Quick save and load** (L2 / R2) use a separate slot. L3 + L1 and L3 + L2 save and load slot 1.
- **Import save** (Settings > Gameplay, from the launcher) takes a `.sav` or `.srm` from another emulator, or a GameShark `.sps` or `.xps`, and refuses a file that isn't a save of this game. It replaces the save in the app: export yours first if you want to keep it.
- **Export save** (the same page): your save as a `.sav` for other emulators.
- **Pause menu:** Resume, Link panel (when the Link screen isn't on a screen of its own), Save states, Achievements (while a
  set is loaded), Signed cards (once there's one), Settings, Quit to title.

## RetroAchievements and your data
- **Softcore only.** Save states, rewind and fast-forward all stay usable; hardcore isn't offered.
- **Your password** is typed into the app's own box and sent once, over HTTPS, to retroachievements.org. The app keeps only
  the login token it gets back. Log out forgets it.
- **What's sent to retroachievements.org:** your user name and token, the game's fingerprint (a hash of the ROM, not the
  ROM), each achievement you unlock, and every couple of minutes while you play, what you're doing in the game (rich
  presence). Nothing is sent while RetroAchievements is off.
- **Pictures:** the first time the set loads, each badge and the game's icon are downloaded from
  media.retroachievements.org and kept on the device.
- An unlock made offline still shows, and is sent when the connection comes back.

## Known issues
- **Checked on a computer only so far:** RetroAchievements (against a stand-in server, never the real one), the end card at a real ending, menu music, the Link panel button, the Drops page as it is in this version, import and export, Screen look as it is in this version, and what is new since 0.20: the map borders, the arrow to Next, where the boss's bar and the health bar stand, and the wide picture's edges at doors and in the save rooms.
- **Speed with Screen look or an experimental graphics option on** hasn't been measured on a handheld. If play feels slow, or the picture looks wrong, turn them off in Settings > Picture > Graphics.
- **Wide picture:** the game decides by its own screen when enemies appear or start to move, so one may pop in at the sides.
- **Boss HP** was seen in six boss fights in the tests. The bars of the other bosses come from the same table but haven't been checked.
- **Boss Rush and Julius mode** haven't been checked in play yet.
- **The Chaotic Realm's map** holds only the rooms you visited while playing in this app.
- **RetroAchievements:** unlocks made offline wait in memory; if the app is closed before the connection comes back, they aren't sent.

Found a problem? Message on discord or put a note on the github. If the app closed by itself, its next start shows why. The whole report is `last-crash.txt` in `Android/data/com.jack.aosdual/files`: please send that with it.

## New 3DS version (alpha)
The game drawn wide on the top screen, the castle map and the Link panel on the bottom one, by touch. For the New 3DS and New 2DS only: the older ones are too slow for it. Most of the Android version is there. The 3D view isn't; the 3D slider gives the picture depth instead. It isn't part of the releases yet. What it has, its buttons, how it runs on a console and how to build it: [native/ctr/README.md](native/ctr/README.md).

## Source and licence
Aria of Sorrow Dual is free software under the GNU General Public License, version 3 or later (`LICENSE`). This repository is the source of version 0.27, and of the New 3DS version in `native/ctr`. `DEVELOPMENT.md` says how it works and how to build it.

It's built on mGBA, which stays under the Mozilla Public License 2.0. This project's changes to mGBA are in `native/mgba-dual.patch`. `CREDITS.md` lists every third-party part and its licence; the licence texts are in `app/assets/licenses`, and in the APK. Each release has its own source zip beside the APK.

## Credits
- **Emulation:** mGBA by Vicki Pfau (endrift) and contributors, libretro port (MPL-2.0, <https://github.com/libretro/mgba>), with this project's patch for No slowdown.
- **Wide picture, Link screen, graphics options and map borders:** this project's own work, from the game's ROM and RAM.
- **Data formats and addresses:** the enemy table's layout and other formats were first read about in LagoLunatic's DSVEdit (MIT, <https://github.com/LagoLunatic/DSVEdit>), many RAM addresses in RetroAchievements' code notes, then all checked against the game.
- **RetroAchievements:** rcheevos by the RetroAchievements team (MIT, <https://github.com/RetroAchievements/rcheevos>); joined to the app with code that began in SeedlessDS by SapphireRhodonite (GPL-3.0-or-later, <https://github.com/SapphireRhodonite/SeedlessDS>); the achievement set and its pictures come from retroachievements.org. This app isn't affiliated with RetroAchievements.org.

*Castlevania* is a trademark of Konami. This project isn't affiliated with or endorsed by Konami or Nintendo.
