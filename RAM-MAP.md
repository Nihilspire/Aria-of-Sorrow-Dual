# Aria of Sorrow (USA): RAM and ROM map

ROM: `CASTLEVANIA2`, A2CE, 8 MB, CRC32 `35536183`, MD5 `e7470df4d241f73060d14437011b90ce`. Save: 32 KB SRAM beginning `CASTLEVANIA2-010`.

How each line was established:
- **RA**: from RetroAchievements' code notes. RA address to GBA: `0x0000-0x7FFF` is IWRAM `0x03000000+`; `0x8000` and up is `0x02000000 + (note - 0x8000)`.
- **code**: read in the ROM's own code or tables (`tools/aosdis.py`).
- **run**: seen to behave so in the emulator on this ROM (17 saves, warps, dumps, pokes).

## Game state
| Address | What | How |
|---|---|---|
| `02000008` | random state, u32: next = `(s >> 8) * 3243F6AD + 1B0CB175` (`08000A90`) | code, run |
| `02000010` | 0 logos, 1 title, 2 file screen, 4 in play, 5 game over, 6 credits, 7 opening story, 8 boss rush, 0A soul trade, 0B sound mode, 0D language | run |
| `02000064` | sub-state in play: 1 play, 3 loading a room, 4 map, 6 pause, 9 shop | run |
| `02000088` | the room's record (ROM pointer) | run |
| `0200008C` | the room's place on the map, u16: x bits 0-6, y bits 7-13 | code, run |
| `0200009E`, `0200009F` | area, room | RA, run |
| `020000A1` | `& F0`: Hard | code, run |
| `020000A6` | the game's RATE x 10, worked out when a menu opens | run |
| `020000AC` | play time, frames (u32) | RA, run |
| `020000B4` | explored map. A row is two words, y x 8; the right half (x 32-63) 0x140 on. Word 0: walked in (blue on the game's map). Word 1: revealed (grey). RATE = all of word 1's bits / 848, down to a tenth | run (15 saves, exact) |
| `0200033C` | walls opened, a bit each in the order of the list at `081183B0` | code, run |
| `02000346` | bit 4 no items, bit 5 no souls (handicaps) | code |
| `02000360` | pickups taken, a bit per flag | code, run |
| `0200037E` | bosses beaten: 0 Graham, 1 Death, 2 Julius, 4 Headhunter, 5 Legion, 6 Balore, 7 Chaos; `0200037F`: 2 Manticore, 3 Creaking Skull, 4 Big Golem, 7 Great Armor | code, run |
| `020003D4` | objects already made in this room, by their id | code |
| `020004CC` | 11 in the boss rush; `02001260` its timer | RA, run |
| `020004D0` | language | run |
| `0200A094 + (n-1) * 1C` | BG1-3 as scrolled: size record, x (+4) and y (+8) 16.16, limits +14, kind +18. A slower layer's limit can be less than its block map is wide (Chapel 1/6: 384 of 512); past it lie placeholder tiles, which WIDE must not reach (0.9). Kinds: 0 still, 1 with the room, 2 at half its pace, others ways of their own; 31, only 10/5's ship, is with the room too: its deck lies on that room's solid cells (0.19, the layers and the solidity drawn from the ROM's maps) | code, run |
| `0200A108` | the room's block table, 32 bytes a block | code, run |
| (ROM, a layer's +08) | the layer's solidity map: LZ77 data, 4 bytes of header, then 16 bytes a block (one per 8x8 cell, flipped with the block): 0 open, 1 one-way ledge, 3 solid. Bits: 1 stands, 2 has an underside, 4 (slopes) the high side is the right on floors, the left on ceilings, 8 water. Top bits are a slope's shape: 0x40 45 degrees in one cell; 0x80, 0xA0 the high and low half of one over two cells (ceilings: thin and thick); 0xC0-0xF0 the same over four. 0x04, 0x14, 0x27, 0x37 not known | unpacked for room 0/2 and compared with its picture (`tools/looks/scene.py`); the slope codes from which neighbours are solid and which code follows, over every room, then by eye in a few rooms |

## Soma (Julius)
The struct is at `02013260`.

| Address | What | How |
|---|---|---|
| `02013266` | 0 Soma, 1 Julius | run |
| `02013268` | weapon (item 33 + v), FF none | run (pause screen) |
| `02013269`-`6B` | worn red, blue, yellow soul, from 1; 0 none | run (pause screen) |
| `0201326C`, `6D` | body, accessory (item 92 + v), FF none. 27 Rare Ring, 28 Soul Eater Ring | run |
| `02013279` | level. EXP for level n: `n(n+1)(2n + L + 9)` where L = n - 1; top 99 | code, run |
| `0201327A`, `7C`, `7E`, `80` | HP, MP, max HP, max MP (u16) | RA, run |
| `02013282`-`88` | base STR, CON, INT, LCK | code, run |
| `0201328C`, `02013290` | EXP, gold (u32) | RA, run |
| `020131EE`-`F8` | ATT, DEF, STR, CON, INT, LCK in all; made anew from the base every frame | run |
| `02013294` | items held, a byte each: 32 used things (25-32: key, books, Hammer's three maps at `020132B1`-`B3`), then 59 weapons (`020132B4`), 45 worn (`020132EF`) | code, run |
| `0201331C`, `02013354`, `0201336E`, `02013392` | souls held, half bytes, low first: red 56, blue 24, yellow 35, ability 6. The game adds a second set at `02013338`, `02013361`, `02013380` | code, run |
| `020133A0`, `B0`, `C0` | by enemy: met, first item dropped, second item dropped | code, run |

## Objects
`020004E4`, 0x84 bytes each, 0xE0 slots; Soma is the first, enemies from slot 1B: +00 update code, +30 variable A, +34 HP, +36 enemy, +3E bit 1 "gave its drop", +40 / +44 x, y on the screen (16.16), +64 sprite, +65 frame. Some enemies change their update code (list in `native/aoswatch.c`); Death has two bodies; Legion's shells are apart. (code, run: `tests/watch.py kills`)

## ROM tables
| Address | What |
|---|---|
| `080E9644` | enemies, 113 x 0x24: +00 create, +04 update, +08 / +0A items, +0C HP, +0E MP, +10 EXP, +12 soul rarity, +13 attack, +14 defence, +15 / +16 item rarities, +17 soul kind, +18 its place (from 1), +1A weak to, +1C resists |
| `08506B38` | texts, pointers. `5B` items, `E3` red souls, `11B` blue, `133` yellow, `156` ability; what they do from `15C` (items) and `1E4`, `21C`, `234`, `257`; `25D` enemies, `2CE` about them; `3B7` areas. A text: `01 00`, ASCII, `06` new line, `0A` end |
| `08116650` | the castle map, 64 wide, u16: room bits 0-5, area 6-9, 14 warp, 15 save, FFFF nothing. 848 cells in rows 0-34; the Chaotic Realm's 84 in rows 36-44 |
| `08117DD0` | its lines; `081183B0` walls that open |
| `084F1054` | cells the bought maps leave out: (4,13) (12,13) (13,13) (15,22) (47,20). Map 1 = areas 0-1, 2 = area 3, 3 = area 5 |
| `08001990` | pointer to the 12 areas' room lists. Record: +08 layers, +0C tiles, +10 colours, +14 objects, +18 doors, +1C its place on the map |
| `082099FC`, `081C5E00` | item icons: colours, tiles |

**Objects in rooms** (12 bytes): x, y, id, type, subtype, .., variables A and B. Type 1 an enemy; 4 a pickup (A = its flag), 5 one only Hard has, 6 one for all souls (Chaos Ring). Subtype 1 money, 2 used, 3 weapon, 4 worn (B from 0), 5-8 souls (B from 1). 121 pickups, no flag twice.

Pictures of enemies and the castle in the eclipse: formats and tables in `app/assets/link/aosgfx.js` (`FG.enemy`, `FG.sky`).

## The drop, as an enemy dies (`080683BC`)
L = LCK >> 4.
1. Soul: `n / max(16, rarity * 8 + 32 - L)`; n = 6 (7 on Hard), 3 if one is owned, + 8 with the Soul Eater Ring. Rarity 0: none by chance (four bosses give theirs as they fall).
2. No soul: the second item is tried 64 times in 256 (96 with the Rare Ring), else the first: `4 / max(16, rarity * 4 + 16 - L)`, 8 with the Rare Ring.

Checked by 2,880 kills at six settings (`tests/watch.py odds`).

## For the 3DS version (0.1-alpha)
- **The sound mixer's inner loop** runs from work RAM at `03002B70`: 22 instructions the game copies there, which mix one voice into the sound buffer. Found on 2026-12-29 by counting which instructions the core spends its time on in play, then reading that code. The 3DS build does the loop's work itself (`native/ctr/armfast.c`), only while the 23 words from `03002B6C` add up to `F5F42181`, so other code there runs as it is. Checked by `tests/ctr/core_same.py`: memory, registers and picture are the same after every frame.

## For the effects (0.6)
- **Water** is bit 8 of an open cell's solidity byte (each layer's `coll` table, 16 a block). Laid over the drawn water it matched exactly in 7/1, 7/5, 7/17, 7/31, 7/49, 0/16, 0/42 and 4/14. Room 8/8 has the bit where no water is seen, so the app also asks that the pixel is really blended.
- **In rooms under water** the ground's own layer holds the water, see-through, and the stone is drawn in the layer behind it (7/17, 7/31, 7/49, 11/26). Found because the 3D view's layers didn't make the picture again there.
- **The sea in the sky** is BG3 from its row 169 (screen row 121 with the layer's camera at 48) in 0/0, 0/2, 0/8 and 0/25. Read off the far picture in 18 outdoor rooms; the Floating Garden's horizon is clouds.
- **A room's top and bottom 48 rows** are never shown: the camera's y runs from 48 to the room's height less 208. Often nothing is drawn there. A one-screen room is 256 tall.
- **Things to stand on that aren't blocks (0.19):** crates (6/1, 6/3, 6/17, 6/27, 6/32) and brackets (4/11, 4/14, 11/6, 3/5) are drawn whole in the ground's layer, but only one row of 8-pixel cells of each is solid. All of a thing's tiles use one colour row. Read off the layers drawn from the ROM's maps with the solidity over them.
- **Objects' places** (+42 x, +46 y) are the feet, in screen pixels. A soul is an object of its own that flies to Soma before the count goes up (seen in 0/3: 53 frames from the kill to the count).
- **The Bat's colours:** 16 at ROM `0820BD50` (its palette `0820BD4C`, after the 4-byte head; `FOES` in `aosgfx.js` has every enemy's). They stand in the ROM once, no other enemy has them, and in the 10 rooms with bats the bat's sprites use a colour row equal to them in every frame looked at, a door's fade included (110 frames a room). `DULL` in `native/aoswide.c` knows a bat by them.
- **Seven more enemies' colours (0.18):** 16 each at ROM `0820A540` Harpy, `0820BF34` Red Crow, `0820BF14` Blue Crow, `0820B7D4` Red Minotaur, `0820A760` Flesh Golem, `0820A740` Wooden Golem, `0820A48C` Merman; `0820B7B4` is the axe of both minotaurs. Each stands in the ROM once, but the Blue Crow's: a copy at `0820B4C0` belongs to a small bird (table at `080E1534`). In play every pixel of the enemy that would shine came from a colour row equal to them (`tests/looks_dull.py`). The axe's row was found in 8 of the 216 rooms with enemies: 7 have a Minotaur or a Red Minotaur, and 8/8 is next door to one. The Merman's fireballs use its colours, as 16x8 sprites; nothing else of it is that size.
- **Lamps on the wall (0.18):** entities of type 3 (94 rooms). Their object's update code is `08045EE1`; +30 what kind of holder (0-15), +42 / +46 x, y on the screen. Sprites: 16x16, colour row 7, at 8 left and 8 up; every other few frames a second one 14 up (the glow). Seen so in 64 rooms, every kind but 8. Candelabra that stand on the floor are another object (`08050CC1`, type 2, subtype 14). `LAMP` in `native/aoswide.c`. The save point is `0805474D` (`SAVE`): in all 20 save rooms its statue and fire are the sprites of colour rows 11 and 12 from 16 left to 16 right and 79 to 7 up from its place, over the same statue painted on the wall.
- **The save rooms' blinking stone:** background colours 33-48 and 57-63 (`05000042` on) go back and forth between two sets, 3 frames each, in 20 rooms (the list is `SAVES` in `native/aoswide.c`). Read from the palette every frame, 90 frames in all 343 rooms: only these rooms have all 23 doing it. The other 8 rooms with the same object (type 2, subtype 29 in the room's object list) don't. 59 more rooms flip other colours between two values (torches, water).
- **Soma's sprites** come before the room's in the sprite list (after the HUD's), and their priority says what Soma walks behind: 2 with the ground's layer at 1 in the save rooms' halls (3/23) and wherever there are railings, pillars or cages in front. Read from the list in all 343 rooms while walking and jumping: the same in every frame of most rooms. In some it changes partway (4/14, 7/1, 11/3); why wasn't looked into, so it is read again each frame.
- **The HP number** is 8x8 sprites at y 6, x 6, 11 and 16 (three in every frame looked at), tiles `80` to `89` for 0 to 9, colour row 7, priority 0. Mostly the first in the list, but what is thrown comes before it: in 4 of the 343 rooms (0/6, 0/10, 7/16, 7/55; 400 frames each) it began as late as the seventh sprite. `HP_DIGIT` in `native/aoswide.c` (0.22).
- **A soul's name plate** (when Soma has one of that kind already) is on BG0's map at VRAM `0600E000`: rows 1-3, from column 17 to 24 (by the name's length) to column 29, beside the HUD's columns 0-12. The first soul of a kind brings a box with its own plate over it instead. Read from dumps of 16 enemies' souls; `wide_plate` in `native/aoswide.h` (0.22), `tests/wide_plate.py`.
