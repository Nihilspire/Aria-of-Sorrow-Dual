/* aoswatch.c - see aoswatch.h. Addresses: RAM-MAP.md.
 * An enemy is a slot of the object pool that runs the update routine its row of the ROM's enemy table names (every row has its own),
 * with that row's number at +36 and its HP at +34. The game's drop routine (080683BC) runs once for each enemy that dies: it sets bit 1
 * of the slot's +3E and adds the row's EXP, 1.2 times with a Growth effect on. So an EXP rise counts the enemies whose bit just came up,
 * or that just ran out of HP or left their slot, and whose EXP adds up to it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "gbacore.h"
#include "aoswatch.h"
#include "aoswide.h"

#define POOL 0x020004E4u
#define SLOT 0x84u
#define SLOTS 0xE0
#define FIRST 0x1B                         /* slots before it are Soma's own and the screen's */
#define TABLE 0x080E9644u                  /* 0x24 bytes: create, update, item, item, u16 HP, MP, EXP, ... */
#define ROW 0x24u
#define STATE 0x02000010u                  /* 4 = in play */
#define SUB 0x02000064u                    /* 1 = playing, 3 = between rooms */
#define ROOM 0x0200009Eu                   /* area, room */
#define EXPA 0x0201328Cu
#define EXP_CAP 99999999u                  /* at it the game gives no more: the bit alone is then a kill */
#define KEEP 40                            /* frames a fallen enemy waits for its EXP */

typedef struct { int id, hp, gave, fell; } Foe;
static Foe foe[SLOTS];
static uint32_t exp0, upd[AW_IDS], xp[AW_IDS];
static int table_ok, exp_ok, skip, room0 = -1, last_id = -1, last_seq, dirty;
static uint32_t kills[AW_IDS];
static struct { int enemy, item, kills, held, got; } tg = { 0, 0, 0, 0, -1 };

/* the emulation thread runs aw_frame; the Link page asks from another */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
void aw_lock(void) { pthread_mutex_lock(&mu); }
void aw_unlock(void) { pthread_mutex_unlock(&mu); }

static unsigned r8(uint32_t a) { return (unsigned)gba_peek(a) & 255; }
static unsigned r16(uint32_t a) { uint8_t b[2]; gba_read(a, b, 2); return b[0] | b[1] << 8; }
static uint32_t r32(uint32_t a) { uint8_t b[4]; gba_read(a, b, 4); return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }

/* the bosses, and the bit of 0200037E that says each is beaten. The first four come back later as ordinary enemies */
static const uint8_t BOSS[][2] = { {0x21, 11}, {0x36, 10}, {0x3C, 15}, {0x45, 12}, {0x6A, 4}, {0x6B, 1}, {0x6C, 5}, {0x6D, 6}, {0x6E, 2}, {0x6F, 0}, {0x70, 7} };
static int boss_now(int id) {
  for (size_t i = 0; i < sizeof BOSS / 2; i++) if (BOSS[i][0] == id) return r8(0x020004CC) == 0x11 || !(r16(0x0200037E) >> BOSS[i][1] & 1);
  return 0;
}

static unsigned nibble(uint32_t a, int k) { return r8(a + (unsigned)(k >> 1)) >> (4 * (k & 1)) & 15; }
int aw_held(int item) {
  if (item >= 1 && item <= 32) return (int)r8(0x02013294u + item - 1);
  if (item <= 91 && item > 32) return (int)r8(0x020132B4u + item - 33);
  if (item <= 136 && item > 91) return (int)r8(0x020132EFu + item - 92);
  if (item > AW_SOUL && item < AW_ITEMS) {                                                 /* two counts each, as the game's own "owned" test adds them (080326B8) */
    static const uint32_t A[3][2] = { {0x0201331C, 0x02013338}, {0x02013354, 0x02013361}, {0x0201336E, 0x02013380} };
    int t = (item - AW_SOUL) >> 6, k = ((item - AW_SOUL) & 63) - 1;
    if (k < 0) return 0;
    if (t == 3) return nibble(0x02013392, k) ? 1 : 0;
    return (int)(nibble(A[t][0], k) + nibble(A[t][1], k));
  }
  return 0;
}

static int ev[24][4], nev, seen_hp, seen_mp, seen_souls[4], seen_ok;
static void event(int k, int x, int y, int v) { if (nev < 24) { ev[nev][0] = k; ev[nev][1] = x; ev[nev][2] = y; ev[nev][3] = v; nev++; } }
int aw_events(int (*out)[4], int max) { aw_lock(); int n = nev < max ? nev : max; memcpy(out, ev, n * sizeof *ev); nev = 0; aw_unlock(); return n; }
void aw_soma(int *x, int *y) { *x = (int16_t)r16(POOL + 0x42); *y = (int16_t)r16(POOL + 0x46); }
static void soma_events(void) {
  static const uint32_t A[4][3] = { {0x0201331C, 0x02013338, 28}, {0x02013354, 0x02013361, 12}, {0x0201336E, 0x02013380, 18}, {0x02013392, 0, 3} };
  uint8_t b[128]; gba_read(0x0201331C, b, sizeof b); int hp = (int)r16(0x0201327A), mp = (int)r16(0x0201327C), n[4], x, y; aw_soma(&x, &y);
  for (int t = 0; t < 4; t++) { n[t] = 0; for (int s = 0; s < 2; s++) if (A[t][s]) for (unsigned i = 0; i < A[t][2]; i++) { uint8_t v = b[A[t][s] - 0x0201331C + i]; n[t] += (v & 15) + (v >> 4); } }
  if (seen_ok) {
    if (hp < seen_hp) event(3, x, y, seen_hp - hp);
    if (mp + 4 < seen_mp) event(5, x, y, seen_mp - mp);
    for (int t = 0; t < 4; t++) if (n[t] == seen_souls[t] + 1) event(4, x, y, t);
  }
  seen_hp = hp; seen_mp = mp; memcpy(seen_souls, n, sizeof n); seen_ok = 1;
}

static void killed(int id) {
  kills[id]++; dirty = 1; last_id = id; last_seq++;
  if (tg.item && tg.enemy == id && tg.got < 0) tg.kills++;
}
static uint32_t worth(int id, int up) { return up ? xp[id] * 0x133u >> 8 : xp[id]; }

/* which of the fallen the EXP rise d is for: those whose bit came up if they add up to it, else the largest set that does */
static void explain(uint32_t d) {
  int c[12], n = 0, best = 0, bits = 0;
  for (int pass = 0; pass < 2; pass++) for (int i = FIRST; i < SLOTS && n < 12; i++) if (foe[i].fell && (foe[i].gave == 1) == !pass) c[n++] = i;
  for (int up = 0; up < 2 && !best; up++) for (int m = 1; m < 1 << n; m++) {
    uint32_t sum = 0; int k = 0;
    for (int i = 0; i < n; i++) if (m >> i & 1) { sum += worth(foe[c[i]].id, up); k += foe[c[i]].gave == 1 ? 16 : 1; }
    if (sum == d && k > bits) { best = m; bits = k; }
  }
  for (int i = 0; i < n; i++) if (best >> i & 1) { killed(foe[c[i]].id); foe[c[i]].fell = 0; foe[c[i]].hp = 0; foe[c[i]].gave = 2; }
}

void aw_begin(void) { memset(foe, 0, sizeof foe); exp_ok = table_ok = 0; skip = 2; room0 = -1; last_id = -1; seen_ok = nev = 0; }
void aw_loaded(void) { memset(foe, 0, sizeof foe); exp_ok = 0; skip = 1; seen_ok = nev = 0; }

static void frame_(void);
void aw_frame(void) { aw_lock(); frame_(); aw_unlock(); }
static void frame_(void) {
  if (skip > 0) { skip--; exp_ok = 0; return; }
  if (!table_ok) { for (int i = 0; i < AW_IDS; i++) { upd[i] = r32(TABLE + i * ROW + 4); xp[i] = r16(TABLE + i * ROW + 0x10); } table_ok = 1; }
  if (r8(STATE) != 4 && r8(STATE) != 8) { exp_ok = 0; memset(foe, 0, sizeof foe); seen_ok = 0; return; }
  soma_events();
  int room = (int)r16(ROOM), sub = (int)r8(SUB);
  if (room != room0 || sub == 3) { room0 = room; memset(foe, 0, sizeof foe); }
  uint32_t now = r32(EXPA);
  static uint8_t pool[SLOTS * SLOT];
  gba_read(POOL, pool, sizeof pool);
  for (int i = FIRST; i < SLOTS; i++) {
    Foe *f = &foe[i]; const uint8_t *o = pool + i * SLOT;
    uint32_t code = o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24; int id = o[0x36], hp = (int16_t)(o[0x34] | o[0x35] << 8), gave = o[0x3E] >> 1 & 1;
    int mine = code && id < AW_IDS && code == upd[id];
    if (f->fell && --f->fell == 0) { f->hp = 0; f->gave = 0; }
    if (f->hp > 0 && !f->fell) {
      int same = code && f->id == id;
      int fx = (int16_t)(o[0x42] | o[0x43] << 8), fy = (int16_t)(o[0x46] | o[0x47] << 8);
      if (same && hp < f->hp) event(1, fx, fy, f->hp - hp);
      if (same && (hp <= 0 || gave)) event(2, fx, fy, id);
      if (same && hp > 0 && !gave) { f->hp = hp; continue; }                                 /* still standing */
      f->fell = KEEP; f->gave = same && gave;
      if (f->gave && (now >= EXP_CAP || !xp[id])) { killed(id); f->hp = 0; f->fell = 0; f->gave = 2; }
      continue;
    }
    if (f->fell) { if (code && f->id == id && gave) f->gave = 1; continue; }
    if (mine && hp > 0 && !gave) { f->id = id; f->hp = hp; f->gave = 0; }
  }
  if (exp_ok && now > exp0) explain(now - exp0);
  exp0 = now; exp_ok = 1;
  if (tg.item && tg.got < 0) {
    int h = aw_held(tg.item);
    if (h > tg.held) tg.got = tg.kills; else if (h < tg.held) tg.held = h;
  } else if (tg.item && tg.got >= 0 && aw_held(tg.item) <= tg.held) tg.got = -1;         /* gone again: counting goes on */
}

/* Death's HP is shared between himself and his scythe; Legion's shells carry the whole of it again */
int aw_plate(void) {
  uint8_t m[5 * 64]; if (gba_peek(0x02000010) != 4 || !(gba_peek(0x04000001) & 1)) return 0;
  gba_read(0x0600E000, m, sizeof m); return wide_plate(m) != 0;
}
int aw_bosses(int *out, int max) {
  int n = 0;
  if (r8(STATE) != 4 && r8(STATE) != 8) return 0;
  for (int i = FIRST; i < SLOTS; i++) {
    uint32_t s = POOL + i * SLOT, code = r32(s); int id = (int)r8(s + 0x36), hp = (int16_t)r16(s + 0x34), k;
    if ((code >> 24) != 8 || id >= AW_IDS || hp <= 0) continue;
    int most = (int)r16(TABLE + id * ROW + 12);
    if (hp > most || !boss_now(id) || (code != upd[id] && foe[i].id != id && id < 0x6A)) continue;
    for (k = 0; k < n; k++) if (out[k * 3] == id) break;
    if (k == n) { if (n == max) continue; out[n * 3] = id; out[n * 3 + 1] = hp; out[n * 3 + 2] = most; n++; continue; }
    if (id == 0x6B) out[k * 3 + 1] = out[k * 3 + 1] + hp > most ? most : out[k * 3 + 1] + hp;
    else if (code == upd[id]) out[k * 3 + 1] = hp;
  }
  return n;
}

void aw_target(int enemy, int item) { aw_target_set(enemy, item, 0, aw_held(item), -1); }
void aw_target_set(int enemy, int item, int k, int held, int got) {
  if (enemy < 0 || enemy >= AW_IDS || item < 0 || item >= AW_ITEMS) item = 0;
  tg.enemy = item ? enemy : 0; tg.item = item; tg.kills = k; tg.held = held; tg.got = got; dirty = 1;
}
void aw_target_get(int o[5]) { o[0] = tg.enemy; o[1] = tg.item; o[2] = tg.kills; o[3] = tg.held; o[4] = tg.got; }

int aw_json(char *o, size_t cap) {
  int n = snprintf(o, cap, "{\"last\":[%d,%d],\"t\":[%d,%d,%d,%d,%d],\"held\":%d,\"boss\":[", last_id, last_seq, tg.enemy, tg.item, tg.kills, tg.held, tg.got, tg.item ? aw_held(tg.item) : 0);
  int b[12], nb = aw_bosses(b, 4);
  for (int i = 0; i < nb; i++) n += snprintf(o + n, cap - n, "%s[%d,%d,%d]", i ? "," : "", b[i * 3], b[i * 3 + 1], b[i * 3 + 2]);
  n += snprintf(o + n, cap - n, "],\"here\":[");
  int c = 0;
  for (int i = FIRST; i < SLOTS; i++) if (foe[i].hp > 0 && !foe[i].fell) n += snprintf(o + n, cap - n, "%s%d", c++ ? "," : "", foe[i].id);
  n += snprintf(o + n, cap - n, "],\"kills\":[");
  for (int i = 0; i < AW_IDS; i++) n += snprintf(o + n, cap - n, "%s%u", i ? "," : "", kills[i]);
  n += snprintf(o + n, cap - n, "]}");
  return n;
}

void aw_last(int o[2]) { o[0] = last_id; o[1] = last_seq; }
void aw_kills(uint32_t o[AW_IDS]) { memcpy(o, kills, sizeof kills); }
size_t aw_image(uint8_t *o, size_t cap) {
  size_t n = 4 + sizeof kills + sizeof tg; if (cap < n) return 0;
  memcpy(o, "AWS1", 4); memcpy(o + 4, kills, sizeof kills); memcpy(o + 4 + sizeof kills, &tg, sizeof tg); dirty = 0;
  return n;
}
int aw_dirty(void) { return dirty; }
int aw_save(const char *path) {
  char tmp[600]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "wb"); if (!f) return -1;
  int ok = fwrite("AWS1", 1, 4, f) == 4 && fwrite(kills, 4, AW_IDS, f) == AW_IDS && fwrite(&tg, 4, 5, f) == 5;
  if (fclose(f)) ok = 0;
  if (!ok || rename(tmp, path)) { remove(tmp); return -2; }
  dirty = 0; return 0;
}
int aw_load(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) return -1;
  char m[4]; uint32_t k[AW_IDS]; int t[5], r = -2;
  if (fread(m, 1, 4, f) == 4 && !memcmp(m, "AWS1", 4) && fread(k, 4, AW_IDS, f) == AW_IDS && fread(t, 4, 5, f) == 5) {
    aw_target_set(t[0], t[1], t[2], t[3], t[4]); memcpy(kills, k, sizeof kills); dirty = 0; r = 0;
  }
  fclose(f); return r;
}
