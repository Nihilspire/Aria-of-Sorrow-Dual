/* extract.c - first-start capture for Aria of Sorrow Dual. Boots the player's ROM with an empty, throwaway save folder,
 * lets the logos and the eclipse run (START would skip on into the menu) and snapshots video memory once the title has held still. The launcher and the
 * quiet screen cut the game's logo from it (menu/aoskit.js); everything else is read from the ROM directly (link/aosgfx.js).
 * The real game.sav is never opened.
 * File: "AOSK" u32 version, then IO 0x60 | PAL 0x400 | VRAM 0x18000 | OAM 0x400. */
#include <stdio.h>
#include <string.h>
#include "gbacore.h"
#include "titlemusic.h"

#define SHOT_IO 0x60
#define SHOT (SHOT_IO + 0x400 + 0x18000 + 0x400)
#define MAXF 3600

static void snap(uint8_t *o) {
  gba_read(0x04000000, o, SHOT_IO); o += SHOT_IO;
  gba_read(0x05000000, o, 0x400); o += 0x400;
  gba_read(0x06000000, o, 0x18000); o += 0x18000;
  gba_read(0x07000000, o, 0x400);
}

size_t aos_extract_size(void) { return 8 + SHOT; }

/* The game's state byte: 1 from the eclipse on. The logo has burnt in about 900 frames later, before the story starts by itself. */
static int on_title(void) { return gba_peek(0x02000010) == 1; }

/* ROM must be loaded (fresh, empty save). Returns bytes written, or <0: -1 buffer, -2 timeout. */
int aos_extract(uint8_t *out, size_t cap) {
  static int16_t snd[16384];
  if (cap < aos_extract_size()) return -1;
  memcpy(out, "AOSK", 4); out[4] = 1; out[5] = out[6] = out[7] = 0;
  int title = 0;
  for (int f = 0; f < MAXF; f++) {
    if (on_title()) {
      if (++title == 1100) {
        snap(out + 8);
        gba_set_pad(0);
        return (int)aos_extract_size();
      }
    } else title = 0;
    gba_set_pad(0);
    gba_run();
    while (gba_audio(snd, 16384) > 0) {}
  }
  gba_set_pad(0);
  return -2;
}

/* The menu music (titlemusic.c): plays once, from 8 frames after the title comes; the story's music follows 1.5 s after it. */
const TitleMusic title_music = { on_title, NULL, 0, 0, .25 };
