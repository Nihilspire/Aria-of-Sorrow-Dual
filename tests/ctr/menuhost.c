/* menuhost.c - the 3DS's launcher, pause menu and settings (aosmenu.c, aosscene.c, aoskit.c) on the desktop, with a stand-in app. Built and run by menu_parity.py.
 *   menuhost pages KIT OUT     every page as a picture, OUT/name.ppm, and a line of JSON for each on stdout: what's on it, for the Android page to be set to the same
 *   menuhost ways KIT          what the pad, the stylus and the clock do; exit code 1 on a failure
 * The pictures hold the game's logo: they stay in ~/aos-work. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
typedef struct { char s[96]; int x, y, w; } Said;
static Said said[400]; static int nSaid;
static void sayText(const char *s, int x, int y, int w) { if (nSaid < 400) { snprintf(said[nSaid].s, 96, "%s", s); said[nSaid].x = x; said[nSaid].y = y; said[nSaid++].w = w; } }
#define TEXT_LOG(s, x, y, w) sayText(s, x, y, w)
#include "aosmenu.c"

/* ------------------------------------------------------------------ the stand-in app */
Prefs pf;
const char *const KEY3_NAME[KEY3_N] = { "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "SELECT", "C-stick up", "C-stick down", "C-stick left", "C-stick right" };
static double ms = 1000; static uint32_t nowT = 1766930700;            /* Dec 28 2025, 14:05 */
static char calls[4096]; static int running, autoState = 1, kitState = 2, musicState = 2, saveThere = 1; static const char *importName = "import.sav"; static int startOk = 1;
static void call(const char *s, int a) { size_t n = strlen(calls); if (n < sizeof calls - 40) snprintf(calls + n, sizeof calls - n, "%s:%d ", s, a); }
static int called(const char *s) { int r = strstr(calls, s) != NULL; calls[0] = 0; return r; }
void prefs_defaults(void) { memset(&pf, 0, sizeof pf); pf.overclock = pf.rewind = pf.audio = pf.music = pf.bossBars = pf.trackPin = pf.guide = pf.marks = pf.zoom = pf.menuTour = 1; pf.wide = WIDE_FILL; keys_defaults(); }
void keys_defaults(void) {
    static const int8_t K[KEY3_N] = { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_A, ACT_B, ACT_TURBO_A, ACT_TURBO_B, ACT_L, ACT_R, ACT_PANEL, ACT_MENU, ACT_START, ACT_SELECT, -1, ACT_FAST, ACT_SAVE, ACT_LOAD };
    memcpy(pf.key, K, sizeof K); memset(pf.combo, -1, sizeof pf.combo); pf.comboKey = KEY3_ZL; pf.combo[KEY3_L] = COMBO_SAVE1; pf.combo[KEY3_R] = COMBO_LOAD1; pf.combo[KEY3_X] = COMBO_REWIND;
}
const char *keys_row(int r) {
    static const char *const N[KEYS_ROWS] = { "Up", "Down", "Left", "Right", "B", "A", "SELECT", "START", "Turbo B", "Turbo A", "Pause menu", "Fast-forward", "Quick save", "Quick load", "L", "R", "Rewind", "Link panel", "Combo key", "Save slot 1", "Load slot 1", "Rewind", "Fast forward" };
    return N[r];
}
const char *keys_of(int r) {
    static char b[80]; b[0] = 0;
    for (int k = 0; k < KEY3_N; k++) if (r < ACT_N ? pf.key[k] == r : r == ACT_N ? pf.comboKey == k : pf.combo[k] == r - ACT_N - 1) {
        size_t n = strlen(b); snprintf(b + n, sizeof b - n, "%s%s%s", n ? " / " : "", r > ACT_N ? "ZL & " : "", KEY3_NAME[k]);
    }
    return b;
}
static Card cards[CARDS_MAX]; static int nCards;
int cards_n(void) { return nCards; }
const Card *card_at(int i) { return i >= 0 && i < nCards ? &cards[i] : NULL; }
int card_delete(uint32_t t) { for (int i = 0; i < nCards; i++) if (cards[i].t == t) { memmove(cards + i, cards + i + 1, (size_t)(--nCards - i) * sizeof *cards); return 1; } return 0; }
static AppSlot slots[4]; static uint16_t thumb[3][THUMB_W * THUMB_H];
const AppSlot *app_slot(int n) { return &slots[n - 1]; }
static int saveOk = 1, loadOk = 1;
int app_save_slot(int n) { call("save", n); if (saveOk) slots[n - 1].time = nowT; return saveOk; }
int app_load_slot(int n) { call("load", n); return loadOk; }
int app_running(void) { return running; } int app_have_auto(void) { return autoState; } int app_start(int c) { call("start", c); return startOk; }
void app_resume(void) { call("resume", 0); } void app_reset(void) { call("reset", 0); } void app_quit(void) { call("quit", 0); } void app_exit(void) { call("exit", 0); }
static int changed, linkChanged; void app_settings_changed(void) { changed++; } void link_opts_changed(void) { linkChanged++; } void link_tour(void) { call("linktour", 0); }
const char *app_dev(const char *w) { call(w, 0); return "Refilled"; } int app_dev_used(void) { return 0; }
int app_have_save(void) { return saveThere; } int app_import(void) { call("import", 0); return 1; }
int app_import_name(char *o, size_t n) { if (!importName) return 0; snprintf(o, n, "%s", importName); return 1; }
static uint8_t kitBuf[100456];
const uint8_t *app_kit(void) { return kitState >= 2 ? kitBuf : NULL; } int app_kit_state(void) { return kitState; } int app_music_state(void) { return musicState; } void app_rebuild_kit(void) { call("rebuild", 0); kitState = 1; }
void app_rebind(int r) { call("rebind", r); } double app_ms(void) { return ms; } uint32_t app_time(void) { return nowT; }

/* RetroAchievements: made up, with the longest words and the oddest numbers of a real set's kind. No pictures here: the page's lie over its canvas, not in it */
static RaInfo ra = { 1, 0, RA_OUT, RAG_NONE, "", "", "", "", "", 0, 0, 0 }; static int achMany = 14;
const RaInfo *ra_info(void) { return &ra; }
const Img *ra_pic(int i, const char *n, int s, int g, int *m) { (void)i; (void)n; (void)s; (void)g; (void)m; return NULL; }
void app_ra_on(int on) { call("raon", on); ra.on = (uint8_t)on; } void app_ra_login(void) { call("ralogin", 0); } void app_ra_logout(void) { call("ralogout", 0); ra.user = RA_OUT; ra.game = RAG_NONE; }
static const RaAch A[14] = {
    { 6, 0, 10, 0, 0, 0, "No candles", "Beat the Headhunter without breaking a candle", "", "1" }, { 5, 2, 5, 0, 81.4f, 1766900000u, "The way in", "Reach the Castle Corridor", "", "2" },
    { 5, 0, 1, 0, 9.96f, 1766800000u, "One point", "One", "", "3" }, { 7, 0, 25, 93.5f, 0, 0, "Collector of souls and of very long titles that go on to a second line and past it, too", "Have 110 souls of the 120", "103/110", "4" },
    { 8, 0, 5, 0, 0, 1766930000u, "On its way", "Won with no network", "", "5" }, { 1, 1, 50, 0, 0, 0, "Chaotic Realm in a hurry", "Beat the last boss in Hard mode at level 1, with no equipment, no souls of the red kind, no items used, no damage taken, and no saves on the way, in one sitting, please, and then some words more than fit in here", "", "6" },
    { 1, 3, 100, 0, 0, 0, "The end", "See the best ending", "", "7" }, { 1, 0, 5, 0, 0, 0, "Averyveryverylongwordthatdoesnotfitonasinglelineofthislistatallandisbroken", "x", "", "8" }, { 1, 2, 3, 0.4f, 0, 0, "Steps", "Walk 60000 steps", "240/60000", "9" },
    { 3, 0, 5, 0, 0, 0, "Can't be checked", "It reads past the save", "", "10" }, { 2, 0, 5, 0, 55.5f, 1700000000u, "Won before", "Some time ago", "", "11" }, { 2, 1, 10, 0, 10, 1690000000u, "Won, missable", "And ten in a hundred have it", "", "12" },
    { 2, 3, 10, 0, 0.32f, 1680000000u, "Won, and rare", "", "", "13" }, { 2, 0, 0, 0, 100, 1670000000u, "", "No title and no points", "", "14" } };
static const char *achTitle = "Castlevania: Aria of Sorrow";
RaSet *ra_set(void) {
    if (ra.game != RAG_IN) return NULL;
    RaSet *s = calloc(1, sizeof *s + sizeof A); snprintf(s->title, sizeof s->title, "%s", achTitle); strcpy(s->icon, "icon"); s->unlocked = 7; s->total = achMany; s->points = 36; s->pointsTotal = 234; s->n = achMany; memcpy(s->list, A, (size_t)achMany * sizeof *A); return s;
}

static uint16_t fb[LINK_W * LINK_H];
static void draw(void) { nSaid = 0; menu_draw(fb); }
static void pads(const char *s) { for (; *s; s++) { const char *q = strchr("UDLRAB", *s); if (q) { menu_pad((int)(q - "UDLRAB")); draw(); } } }
static void ppm(const char *dir, const char *name, const uint16_t *b, int w, int h) {
    char p[500]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) { unsigned c = b[i]; uint8_t o[3] = { (uint8_t)(c >> 11 << 3 | c >> 13), (uint8_t)((c >> 5 & 63) << 2 | (c >> 9 & 3)), (uint8_t)((c & 31) << 3 | (c >> 2 & 7)) }; fwrite(o, 1, 3, f); }
    fclose(f);
}
static void setCards(int n, int ink) {
    nCards = n; memset(cards, 0, sizeof cards);
    for (int i = 0; i < n; i++) {
        Card *c = &cards[i]; c->t = 1766000000u + (uint32_t)i; snprintf(c->date, sizeof c->date, "2026-12-%02d", i + 20); strcpy(c->clock, "20:15"); snprintf(c->time, sizeof c->time, "%d:12:44", i + 9); strcpy(c->mode, "Soma, Hard");
        c->level = 57; c->map10 = 984; c->souls = 101; c->soulsAll = 120; c->items = 88; c->itemsAll = 103; c->dev = i & 1;
        if (ink) for (int k = 0; k < 640; k++) { int x = 4 + k * 311 / 640, y = 78 + (int)(70 * sin(k / 40.0 + i) * cos(k / 97.0)); for (int q = 0; q < 9; q++) { int o = (y + q / 3) * SIG_W + x + q % 3; c->sig[o >> 3] |= (uint8_t)(1 << (o & 7)); } }
    }
}
static void setSlots(void) {
    /* today with a picture, yesterday with another, a day in November with none, and an empty one */
    for (int k = 0; k < 2; k++) for (int y = 0; y < THUMB_H; y++) for (int x = 0; x < THUMB_W; x++) thumb[k][y * THUMB_W + x] = (uint16_t)(k ? (x * 7 + y * 131) * 97 : (x >> 2) << 11 | (y * 63 / 79) << 5 | ((x + y) & 31));
    slots[0] = (AppSlot){ nowT - 300, thumb[0] }; slots[1] = (AppSlot){ nowT - 86400 + 3600 * 5, thumb[1] }; slots[2] = (AppSlot){ 1762180380, NULL }; slots[3] = (AppSlot){ 0, NULL };
}
static void show(int run) { running = run; tick = 0; toastT = 0; menu_show(); draw(); }

/* ------------------------------------------------------------------ pages */
static const char *const PAGE[P_N] = { "main", "states", "cards", "settings", "picture", "looks", "over", "gameplay", "dev", "panel", "buttons", "ra", "ach" };
static const char *outDir; static int nShots;
static void js(const char *s) { putchar('"'); for (; s && *s; s++) { if (*s == '"' || *s == '\\') putchar('\\'); putchar(*s); } putchar('"'); }
static void shot(const char *name) {
    draw(); ppm(outDir, name, fb, W, H); nShots++;
    int wr = -1; for (int i = 0; i < nRows; i++) if (waiting >= 0 && rows[i].act == A_KEY && rows[i].arg == waiting) wr = i;
    const Box *b = &layout()->box;
    printf("{\"name\":\"%s\",\"page\":\"%s\",\"mode\":\"%s\",\"kit\":%d,\"sel\":%d,\"tick\":%d,\"waiting\":%d,\"tour\":%d,\"box\":[%d,%d,%d,%d],\"toast\":", name, PAGE[page], isPause ? "pause" : "launcher", kitState, sel, tick, wr, tourOn() ? tourStep : -1, b->x, b->y, b->w, b->h);
    js(toastT > tick ? toastMsg : ""); printf(",\"armed\":"); js(armed.label ? armed.label : ""); printf(",\"line\":"); js(armed.label ? armed.line : "");
    printf(",\"st\":{\"sel\":%d,\"n\":%d,\"act\":\"%s\",\"msg\":", st.sel, stArmed() ? st.armN : 0, st.armAct ? "load" : "save"); js(st.msgT > tick ? st.msg : "");
    printf("},\"waitLine\":"); js(waiting >= 0 ? waitLine : ""); printf(",\"cd\":{\"at\":%d,\"del\":%d,\"arm\":%d},\"slots\":[%u,%u,%u,%u],\"rows\":[", cd.at, cd.del, cd.armOn, slots[0].time, slots[1].time, slots[2].time, slots[3].time);
    for (int i = 0; i < nRows; i++) { printf("%s{\"label\":", i ? "," : ""); js(rows[i].label); printf(",\"value\":"); js(rows[i].value); printf(",\"help\":"); js(rows[i].help); printf(",\"ask\":"); js(rows[i].ask); printf(",\"dim\":%d,\"head\":%d}", rows[i].dim, rows[i].head); }
    printf("],\"cards\":[");
    for (int i = 0; i < nCards; i++) { const Card *c = &cards[i]; printf("%s{\"t\":%u,\"date\":\"%s\",\"clock\":\"%s\",\"time\":\"%s\",\"mode\":\"%s\",\"level\":%d,\"map\":%.1f,\"souls\":\"%d/%d\",\"items\":\"%d/%d\",\"dev\":%s}", i ? "," : "", c->t, c->date, c->clock, c->time, c->mode, c->level, c->map10 / 10.0, c->souls, c->soulsAll, c->items, c->itemsAll, c->dev ? "true" : "false"); }
    printf("],\"steps\":[");
    if (tourOn()) { Step s[STEPS_MAX]; int n = tourSteps(s); for (int i = 0; i < n; i++) { printf("%s{\"title\":", i ? "," : ""); js(s[i].title); printf(",\"words\":"); js(s[i].words); printf(",\"frame\":%d}", s[i].frame); } }
    static const char *const US[] = { "none", "busy", "in", "failed" };
    printf("],\"ra\":{\"on\":%s,\"state\":\"%s\",\"points\":\"%d\",\"loading\":%s,\"noSet\":%s,\"user\":", ra.on ? "true" : "false", US[ra.user], ra.points, ra.game == RAG_LOADING ? "true" : "false", ra.game == RAG_NO_SET ? "true" : "false"); js(ra.user == RA_IN ? ra.name : "");
    printf(",\"saved\":"); js(ra.name); printf(",\"err\":"); js(ra.err); printf(",\"noSetWhy\":"); js(ra.noSet); printf(",\"gameErr\":"); js(ra.gameErr); if (ra.game == RAG_IN) { printf(",\"unlocked\":%d,\"total\":%d,\"game\":", ra.unlocked, ra.total); js(ra.title); }
    printf("},\"achSel\":%d,\"achTop\":%d,\"ach\":", achSel, achTop);
    if (page == P_ACH && ach) {
        printf("{\"title\":"); js(ach->title); printf(",\"unlocked\":%d,\"total\":%d,\"points\":%d,\"pointsTotal\":%d,\"icon\":\"x\",\"list\":[", ach->unlocked, ach->total, ach->points, ach->pointsTotal);
        for (int i = 0; i < ach->n; i++) { const RaAch *a = &ach->list[i]; printf("%s{\"b\":%d,\"type\":%d,\"pts\":%d,\"pct\":%.1f,\"rarity\":%.2f,\"time\":%u,\"title\":", i ? "," : "", a->b, a->type, a->pts, a->pct, a->rarity, a->time); js(a->title); printf(",\"desc\":"); js(a->desc); printf(",\"prog\":"); js(a->prog); printf("}"); }
        printf("]}");
    } else printf("null");
    printf("}\n");
}
/* a page, each of its rows picked in turn, then the pages under it */
static void walk(const char *pre) {
    char n[120]; const int count = nRows;
    for (int k = 0; k < count; k++) { menu_tick(); menu_tick(); snprintf(n, sizeof n, "%s-%s-%02d", pre, PAGE[page], sel); if (k == 0 || sel) shot(n); menu_pad(MP_DOWN); draw(); }      /* round to the first again where one is a heading */
    for (int i = 0; i < count; i++) if (rows[i].act == A_GO && rows[i].arg != P_STATES) { sel = i; menu_pad(MP_OK); draw(); walk(pre); menu_pad(MP_BACK); draw(); }
}
static void toRow(const char *l) { int i = findRow(l); if (i < 0) { fprintf(stderr, "no row %s\n", l); exit(2); } sel = i; draw(); }
static void press(const char *l) { toRow(l); ms += 1000; menu_pad(MP_OK); draw(); }
static void pages(void) {
    static uint16_t top[400 * 240];
    const Img *lg = kit_logo(), *hf = kit_half(); uint16_t *m = malloc((size_t)lg->w * lg->h * 2);
    ppm(outDir, "logo", lg->px, lg->w, lg->h); for (int i = 0; i < lg->w * lg->h; i++) m[i] = lg->a[i] ? 0xFFFF : 0;
    ppm(outDir, "logo_mask", m, lg->w, lg->h); free(m); ppm(outDir, "half", hf->px, hf->w, hf->h); ppm(outDir, "title", kit_pic()->px, 240, 160);
    ppm(outDir, "thumb1", thumb[0], THUMB_W, THUMB_H); ppm(outDir, "thumb2", thumb[1], THUMB_W, THUMB_H);
    show(0);
    static const int T[] = { 0, 100, 500, 252, 640 }; uint16_t lut[SCENE_COLORS]; scene_lut(lut, 0, 0); const Box tb = { 4, 4, 392, 232 };
    for (int i = 0; i < 5; i++) {
        static Scene a, b; char n[40];
        snprintf(n, sizeof n, "scene320_%d", T[i]); scene_draw(&a, W, H, &layout()->box, fb, T[i], lut); ppm(outDir, n, fb, W, H);
        snprintf(n, sizeof n, "scene400_%d", T[i]); scene_draw(&b, 400, 240, &tb, top, T[i], lut); ppm(outDir, n, top, 400, 240);
        snprintf(n, sizeof n, "top_%d", T[i]); menu_top(top, T[i]); ppm(outDir, n, top, 400, 240);
    }
    kitState = 0; menu_top(top, 100); ppm(outDir, "top_nokit", top, 400, 240); show(0); shot("nokit-launcher"); show(1); shot("nokit-pause");
    show(0); kitState = 1; tick = 24; shot("working-launcher"); musicState = 1; press("Settings"); press("Gameplay"); toRow("Menu music"); shot("working-gameplay"); kitState = 3; toRow("Menu music"); shot("music-gameplay"); musicState = 2; kitState = 4;
    setCards(3, 0); pf.devUnlock = 1; importName = "import.sav";
    show(0); walk("launcher"); show(1); walk("pause");
    pf.screen = 2; show(1); press("Settings"); press("Picture"); press("Graphics"); shot("effects-looks"); pf.screen = 0;
    /* RETROACHIEVEMENTS, each thing it can say; ACHIEVEMENTS, each row picked, a group at a time, dragged between rows, and an empty one */
    static const RaInfo SAY[] = { { 1, 1, RA_OUT, RAG_NONE, "", "", "", "", "", 0, 0, 0 }, { 1, 1, RA_LOGGING_IN, RAG_LOADING, "TestUser", "", "", "", "", 0, 0, 0 }, { 1, 1, RA_IN, RAG_LOADING, "TestUser", "", "", "", "", 12045, 0, 0 },
        { 1, 1, RA_FAILED, RAG_FAILED, "TestUser", "the secure connection was refused. Check the 3DS's date", "", "", "the secure connection was refused. Check the 3DS's date", 0, 0, 0 }, { 1, 0, RA_OUT, RAG_NONE, "TestUser", "The access token has expired. Please log in again", "", "", "", 0, 0, 0 },
        { 1, 1, RA_OUT, RAG_NONE, "TestUser", "Invalid user or password", "", "", "", 0, 0, 0 }, { 1, 1, RA_IN, RAG_NO_SET, "AVeryLongNameOfAPlayerIndeed", "", "", "RetroAchievements hasn't tested its set with this ROM.", "", 1, 0, 0 },
        { 1, 1, RA_IN, RAG_IN, "TestUser", "", "Castlevania: Aria of Sorrow", "", "", 412, 7, 14 }, { 1, 0, RA_IN, RAG_NONE, "TestUser", "", "", "", "", 412, 0, 0 } };
    for (int run = 0; run < 2; run++) for (size_t i = 0; i < sizeof SAY / sizeof SAY[0]; i++) { char n[40]; ra = SAY[i]; show(run); press("Settings"); press("RetroAchievements"); snprintf(n, sizeof n, "ra%d-%d", run, (int)i); shot(n); }
    ra = SAY[7]; show(1); shot("ra-pause-main"); press("Achievements");
    for (int i = 0; i <= achMany; i++) { char n[40]; snprintf(n, sizeof n, "ach-down-%02d", i); shot(n); pads("D"); }
    for (int i = 0; i < 7; i++) { char n[40]; snprintf(n, sizeof n, "ach-right-%d", i); shot(n); pads("R"); }
    for (int i = 0; i < 7; i++) { char n[40]; snprintf(n, sizeof n, "ach-left-%d", i); shot(n); pads("L"); }
    for (int i = 0; i < 9; i++) { char n[40]; achTop = i * 37 + 5; snprintf(n, sizeof n, "ach-drag-%d", i); shot(n); }
    achTitle = "A set with a name that is far too long to go on one line with its counts"; pads("B"); press("Achievements"); shot("ach-long"); achTitle = ""; pads("B"); press("Achievements"); shot("ach-untitled");
    achTitle = "Castlevania: Aria of Sorrow"; pads("B"); press("Achievements"); ra.game = RAG_NONE; menu_refresh(); shot("ach-empty"); ra = SAY[0]; ra.on = 0;
    /* asked first */
    show(0); press("Start game"); shot("armed-start"); show(1); press("Settings"); press("Gameplay"); press("Reset game"); shot("armed-reset"); autoState = 0; show(0); shot("launcher-noauto"); autoState = 1;
    show(0); menu_toast("Playtest codes unlocked"); shot("toast");
    /* a row waiting for its button; two moments of the blink */
    show(0); press("Settings"); press("Controller buttons"); press("Rewind"); toastT = 0; tick = 8; shot("waiting-1"); tick = 16; shot("waiting-2"); waiting = -1;
    /* SAVE STATES */
    for (int run = 0; run < 2; run++) {
        char n[40]; const char *pre = run ? "pause" : "launcher";
        show(run); press("Save states"); for (int i = 0; i < 9; i++) { if (i < 8 && i & 1 && !slots[i >> 1].time) continue; st.sel = i; snprintf(n, sizeof n, "%s-states-%d", pre, i); shot(n); }
        st.sel = 1; stPress(1); snprintf(n, sizeof n, "%s-states-load", pre); shot(n); st.armN = 0;
        if (run) { st.sel = 2; stPress(2); shot("pause-states-over"); stPress(2); shot("pause-states-saved"); setSlots(); saveOk = 0; st.sel = 6; stPress(6); shot("pause-states-failed"); saveOk = 1; }
    }
    /* SIGNED CARDS */
    show(1); press("Signed cards"); shot("cards-0"); pads("U"); shot("cards-0-del"); ms += 1000; pads("A"); shot("cards-0-ask"); pads("BR"); shot("cards-1"); pads("R"); shot("cards-2"); setCards(1, 0); shot("cards-one"); setCards(0, 0); shot("cards-none");
    /* a signature that fills its field: where it lies; then one that's written */
    setCards(1, 0); memset(cards[0].sig, 255, sizeof cards[0].sig); show(1); press("Signed cards");
    { int x0 = W, y0 = H, x1 = 0, y1 = 0; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (fb[y * W + x] == 0xFFFF && y > 60 && x < 256) { x0 = imin(x0, x); y0 = imin(y0, y); x1 = imax(x1, x + 1); y1 = imax(y1, y + 1); }
      char p[500]; snprintf(p, sizeof p, "%s/ink.json", outDir); FILE *f = fopen(p, "w"); fprintf(f, "[%d,%d,%d,%d]\n", x0, y0, x1 - x0, y1 - y0); fclose(f); }
    setCards(3, 1); show(1); press("Signed cards"); draw(); ppm(outDir, "ink-cards", fb, W, H);
    /* the tour */
    for (int a = 0; a < 2; a++) {
        autoState = a; show(0); tourAsked = 1; tourStep = 0; draw();
        for (int i = 0; tourOn(); i++) { char n[40]; snprintf(n, sizeof n, "tour%d-%02d", a, i); shot(n); menu_pad(MP_OK); draw(); }
    }
    autoState = 1;
    fprintf(stderr, "%d pages\n", nShots);
}

/* ------------------------------------------------------------------ ways */
static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); putchar('\n'); } } while (0)
static void ticks(int n) { while (n--) { ms += 50; if (menu_tick()) draw(); } }
static void tapXY(int x, int y) { menu_touch(1, x, y); ticks(1); menu_touch(1, x, y); menu_touch(0, 0, 0); draw(); }
static int tapRow(const char *l) { for (int i = 0; i < nHit; i++) if (hit[i].kind == H_ROW && !strcmp(rows[hit[i].arg].label, l)) { tapXY(hit[i].x + hit[i].w / 2, hit[i].y + hit[i].h / 2); return 1; } return 0; }
static int tapHit(int kind, int arg) { for (int i = 0; i < nHit; i++) if (hit[i].kind == kind && hit[i].arg == arg) { tapXY(hit[i].x + hit[i].w / 2, hit[i].y + hit[i].h / 2); return 1; } return 0; }
static int drawn(const char *s) { for (int i = 0; i < nSaid; i++) if (!strcmp(said[i].s, s)) return 1; return 0; }
/* the page as drawn: every line on the screen, the picked row's words whole, its help on one line, no button on another or on the foot */
static void look(const char *where) {
    draw();
    for (int i = 0; i < nSaid && page != P_ACH; i++) CK(said[i].x >= 2 && said[i].x + said[i].w <= W - 2 && said[i].y >= 0 && said[i].y + 9 <= H, "%s: \"%s\" off the screen at %d,%d (%d wide)", where, said[i].s, said[i].x, said[i].y, said[i].w);
    if (page != P_STATES && page != P_CARDS && page != P_ACH) {
        const Row *r = &rows[sel];
        if (!(armed.label && !strcmp(armed.label, r->label))) { CK(drawn(r->label), "%s: %s isn't drawn whole", where, r->label); if (r->value[0]) CK(drawn(r->value), "%s: %s's value %s isn't drawn whole", where, r->label, r->value); }
        if (page != P_MAIN && page != P_BUTTONS) CK(!r->help[0] || drawn(r->help) || armed.label, "%s: %s's help isn't on one line: %s (%d)", where, r->label, r->help, ag_width(r->help));
        if (r->ask) CK(ag_width(r->ask) <= W - 12, "%s: %s", where, r->ask);
        CK(P.lineY + P.lines * LH <= P.footY + 1, "%s: the lines run into the foot (%d lines at %d, foot %d)", where, P.lines, P.lineY, P.footY);
        CK(!P.scroll || page == P_BUTTONS, "%s scrolls", where);
    }
    for (int i = 0; i < nHit; i++) {
        const Hit *a = &hit[i]; if (a->w == W && a->h == H) continue;
        CK(a->x >= 0 && a->y >= 0 && a->x + a->w <= W && a->y + a->h <= H, "%s: a button off the screen", where);
        for (int j = i + 1; j < nHit; j++) { const Hit *b = &hit[j]; if ((b->w == W && b->h == H) || b->kind == H_TOUR || a->kind == H_TOUR) continue; CK(a->x + a->w <= b->x || b->x + b->w <= a->x || a->y + a->h <= b->y || b->y + b->h <= a->y, "%s: buttons %d and %d overlap", where, i, j); }
    }
}
/* every page under this one, by the pad and again by touch: each row picked and looked at, and Back on the row that opened it */
static int seen[P_N];
static void every(int touch) {
    char w[80]; int pg = page; seen[pg] = 1;
    for (int i = 0, n = nRows; i < n; i++) { snprintf(w, sizeof w, "%s %s row %d", isPause ? "pause" : "launcher", PAGE[page], sel); look(w); pads("D"); }
    for (int i = 0; i < nRows; i++) {
        if ((rows[i].act != A_GO && rows[i].act != A_CARDS && rows[i].act != A_ACH) || rows[i].dim) continue;
        const char *l = rows[i].label;
        ms += 1000;
        if (touch) CK(tapRow(l), "no button for %s", l); else { sel = i; pads("A"); }
        CK(page != pg, "%s doesn't open", l);
        if (page == pg) continue;
        if (page == P_STATES || page == P_CARDS || page == P_ACH) { snprintf(w, sizeof w, "%s", PAGE[page]); look(w); seen[page] = 1; } else every(touch);
        if (touch && page == P_STATES) tapHit(H_ST, 8); else if (touch && page == P_CARDS) tapHit(H_CARD, CB_BACK); else if (touch && page == P_ACH) tapHit(H_ACH, -1); else if (touch && !P.scroll) tapRow("Back"); else pads("B");
        CK(page == pg && !strcmp(rows[sel].label, l), "back from %s: on %s, %s", l, PAGE[page], rows[sel].label);
        i = findRow(l);
    }
}
static void ways(void) {
    setCards(3, 1); pf.devUnlock = 1;
    ra.on = 1; ra.user = RA_IN; ra.game = RAG_IN; ra.name = "TestUser"; ra.title = "Castlevania: Aria of Sorrow"; ra.points = 12; ra.unlocked = 7; ra.total = 14;
    for (int run = 0; run < 2; run++) for (int touch = 0; touch < 2; touch++) { show(run); every(touch); CK(page == P_MAIN && !nStack, "back at the first page"); }
    for (int i = 0; i < P_N; i++) CK(seen[i], "no way to %s", PAGE[i]);
    /* every value of every setting, by the pad and round again; each tells the app, the Link page's own the Link page too */
    for (int p = P_PICTURE; p <= P_PANEL; p++) {
        show(1); page = p; sel = 0; draw();
        for (int i = 0; i < nRows; i++) {
            if (rows[i].act != A_SET) continue;
            uint8_t *v = rows[i].v, was = *v; int n = rows[i].n, distinct = 0; const char *l = rows[i].label; uint8_t got[8] = { 0 };
            for (int k = 0; k < n; k++) { sel = i; int c = changed, lc = linkChanged; pads(k & 1 ? "R" : "A"); CK(changed == c + 1 && linkChanged == lc + (p == P_PANEL), "%s: the app isn't told", l); if (!got[*v & 7]++) distinct++; sel = i; look(l); }
            CK(*v == was && distinct == n, "%s goes round its %d values", l, n);
            sel = i; pads("L"); pads("R"); CK(*v == was, "%s: left, then right", l);
        }
    }
    /* RETROACHIEVEMENTS: each button tells the app, the rows follow; the list by the pad and by the stylus */
    show(1); press("Settings"); press("RetroAchievements"); calls[0] = 0; press("RetroAchievements"); CK(called("raon:0"), "off"); CK(findRow("Achievements") < 0, "no list while it's off"); toRow("RetroAchievements"); pads("R"); CK(called("raon:1"), "on, by the pad's right");
    press("Log out"); CK(called("ralogout"), "log out"); CK(findRow("Log in") >= 0 && findRow("Achievements") < 0, "logged out"); press("Log in"); CK(called("ralogin"), "log in"); ra.user = RA_LOGGING_IN; menu_refresh(); draw(); toRow("Logging in..."); pads("A"); CK(!called("ralogin"), "not twice");
    ra.user = RA_IN; ra.game = RAG_IN; menu_refresh(); draw(); CK(findRow("Achievements") >= 0, "the list is back"); press("Achievements"); CK(page == P_ACH && achSel == 0, "the list opens at its first");
    pads("U"); CK(achSel == achMany, "up from the first: Back"); pads("D"); CK(achSel == 0, "and round"); pads("R"); CK(achSel == 1, "right: the next group (%d)", achSel); pads("R"); CK(achSel == 3, "and the next (%d)", achSel); pads("L"); CK(achSel == 1, "left: the one before (%d)", achSel); pads("A"); CK(page == P_ACH, "A on one does nothing");
    pads("U"); { int t0 = achTop; menu_touch(1, 100, 150); menu_touch(1, 100, 130); menu_touch(1, 100, 100); draw(); CK(achTop == t0 + 50, "a drag scrolls by the pixel (%d to %d)", t0, achTop); menu_touch(0, 0, 0); draw(); CK(page == P_ACH && achTop == t0 + 50, "and picks nothing"); }
    for (int i = 0; i < nHit; i++) if (hit[i].kind == H_ACH && hit[i].arg == 4) { tapXY(hit[i].x + 9, hit[i].y + hit[i].h / 2); CK(achSel == 4, "a tap picks (%d)", achSel); break; }
    menu_refresh(); draw(); CK(ach && ach->n == achMany && page == P_ACH, "read again while it's open"); tapHit(H_ACH, -1); CK(page == P_RA && !strcmp(rows[sel].label, "Achievements"), "Back, to the row that opened it");
    menu_say("Login failed: Invalid user or password"); CK(toastT <= tick, "no toast over the page that says it"); pads("B"); menu_say("Login failed: Invalid user or password, and a good deal more than fits here"); CK(toastT > tick && !strcmp(toastMsg, "Login failed"), "said short elsewhere: %s", toastMsg);
    ra.on = 0; ra.user = RA_OUT; ra.game = RAG_NONE;
    /* asking first */
    show(0); calls[0] = 0; toRow("Start game"); pads("A"); CK(isArmed() && !called("start"), "Start game asks"); look("asking"); CK(drawn("Sure?") && drawn("Press again. Your saves stay"), "the question");
    ms += 100; pads("A"); CK(isArmed() && !called("start"), "a double tap is no answer"); ms += 300; pads("A"); CK(called("start:0"), "then it starts");
    toRow("Start game"); pads("A"); ms += 5001; draw(); CK(!armed.label, "5 s and it lets go"); pads("A"); CK(isArmed() && !called("start"), "and asks again"); pads("B"); CK(!isArmed() && page == P_MAIN, "Back only lets go"); pads("A"); pads("U"); CK(!isArmed(), "a move lets go");
    ms += 1000; tapRow("Start game"); CK(isArmed(), "asks a tap too"); ms += 1000; tapRow("Exit"); CK(!isArmed() && called("exit"), "another button lets go and acts"); tapRow("Start game"); ms += 400; tapRow("Start game"); CK(called("start:0"), "two taps start it");
    autoState = 0; show(0); toRow("Start game"); pads("A"); CK(called("start:0"), "nothing to lose: no question"); autoState = 1; show(0); toRow("Continue"); pads("A"); CK(called("start:1"), "Continue"); startOk = 0; pads("A"); CK(!strcmp(toastMsg, "Load failed"), "a state that can't be read"); startOk = 1;
    show(1); press("Resume"); CK(called("resume"), "Resume"); press("Quit to title"); CK(called("quit"), "Quit"); pads("B"); CK(called("resume"), "Back resumes"); press("Settings"); press("Gameplay"); press("Reset game"); CK(!called("reset"), "Reset asks"); press("Reset game"); CK(called("reset"), "Reset"); pads("BB"); press("Settings"); press("Link panel"); press("Link tour"); CK(strstr(calls, "linktour") && called("resume"), "Link tour");
    show(0); press("Settings"); press("Gameplay"); press("Import save"); CK(!called("import"), "Import asks over a save"); press("Import save"); CK(called("import"), "Import"); saveThere = 0; pads("B"); press("Gameplay"); press("Import save"); CK(called("import"), "Import, no save there"); saveThere = 1; importName = NULL; pads("B"); press("Gameplay"); CK(findRow("Import save") < 0, "no file, no row"); importName = "import.sav";
    press("Capture title again"); CK(!called("rebuild"), "Capture asks"); press("Capture title again"); CK(called("rebuild"), "Capture"); ticks(2); CK(findRow("Capturing the title...") >= 0 && !strcmp(rows[sel].label, "Capturing the title..."), "the row says so, and the cursor stays"); press("Capturing the title..."); press("Capturing the title..."); CK(!called("rebuild"), "not twice"); kitState = 5; ticks(2);
    /* the playtest codes */
    pf.devUnlock = 0; show(0); pads("UUDDLRLRBA"); CK(pf.devUnlock && !strcmp(toastMsg, "Playtest codes unlocked") && !calls[0], "the codes unlock and nothing starts: %s", calls); pads("UUUDDLRLRBA"); CK(!pf.devUnlock, "one up too many still counts"); pads("UUDDLRLRBB"); CK(!pf.devUnlock, "a wrong one doesn't"); show(1); pads("UUDDLRLR"); CK(!pf.devUnlock, "not in play"); calls[0] = 0;
    pf.devUnlock = 1; show(1); press("Settings"); press("Gameplay"); press("Playtest codes"); press("All souls"); CK(called("souls"), "a code"); press("Refill"); CK(called("refill"), "Refill"); press("Nine of each item"); CK(called("potions"), "potions"); press("More gold"); CK(called("gold"), "gold");
    /* CONTROLLER BUTTONS */
    show(0); press("Settings"); press("Controller buttons"); toRow("Turbo B"); pads("A"); CK(waiting == ACT_TURBO_B && called("rebind:8"), "a row waits"); CK(drawn("Press a button 3") && drawn("Press it, or wait to clear it. Tap to keep the old one"), "it says so"); ticks(21); CK(drawn("Press a button 2"), "2"); ticks(20); CK(drawn("Press a button 1"), "1"); look("waiting"); menu_rebound(-3); draw(); CK(waiting < 0 && !strcmp(toastMsg, "Cleared: no button"), "cleared");
    pads("A"); calls[0] = 0; tapRow("Turbo B"); CK(waiting < 0 && called("rebind:-1") && page == P_BUTTONS, "a touch leaves it as it is"); pads("A"); calls[0] = 0; tapXY(4, 120); CK(waiting < 0 && called("rebind:-1") && page == P_BUTTONS, "and a touch beside the buttons"); pads("A"); calls[0] = 0; tapRow("A"); CK(waiting == ACT_A && called("rebind:5"), "another row waits in its place"); sel = nRows - 1; menu_rebound(0); CK(waiting < 0, "changed"); menu_rebound(-2); CK(ag_width(toastMsg) < W - 24, "refused");
    pf.comboKey = -1; toRow("Save slot 1"); pads("A"); CK(waiting < 0 && !strcmp(toastMsg, "Set the combo key first"), "no combo key"); pf.comboKey = KEY3_ZL; toRow("Save slot 1"); pads("A"); CK(waiting == ACT_N + 1 && drawn("Button to use with ZL. Tap to keep the old one"), "a combo"); menu_rebound(0); for (int k = 0; k < KEY3_N; k++) { char w[80]; pf.comboKey = (int8_t)k; pads("A"); snprintf(w, sizeof w, "Button to use with %s. Tap to keep the old one", KEY3_NAME[k]); CK(drawn(w), "cut: %s", w); menu_rebound(0); } pf.comboKey = KEY3_ZL; pads("A"); menu_rebound(0); pf.key[0] = -1; press("Back to defaults"); CK(pf.key[0] == ACT_UP, "defaults");
    /* a drag: scrolls where a page scrolls, and presses nothing */
    { int y0 = P.y0 + 40, x0 = P.x0 + 20, before = scroll; calls[0] = 0; menu_touch(1, x0, y0); for (int k = 1; k <= 30; k++) { menu_touch(1, x0, y0 - 2 * k); ticks(1); } menu_touch(0, 0, 0); draw(); CK(waiting < 0 && !calls[0], "a drag presses nothing"); if (P.scroll) CK(scroll > before && sel >= scroll && sel < scroll + P.visible, "a drag scrolls: %d to %d, on %d", before, scroll, sel); else printf("(no page scrolls at this size)\n"); }
    show(0); { Hit b = hit[3]; int x = b.x + 60, y = b.y + 8; menu_touch(1, x, y); menu_touch(1, x + 6, y + 3); menu_touch(0, 0, 0); CK(page == P_SETTINGS, "a tap that shakes a little"); show(0); menu_touch(1, x, y); menu_touch(1, x + 8, y + 5); menu_touch(1, x, y); menu_touch(0, 0, 0); CK(page == P_MAIN, "a tap that moved away and back"); menu_touch(1, 1, 1); menu_touch(1, x, y); menu_touch(0, 0, 0); CK(page == P_MAIN, "a press that slid onto a button"); }
    /* SAVE STATES */
    setSlots(); show(1); calls[0] = 0; press("Save states"); CK(st.sel == 0, "on the first Save"); pads("A"); CK(stArmed() && !called("save") && drawn("Sure?") && drawn("Tap again to save over slot 1."), "Save over asks"); pads("A"); CK(called("save:1") && drawn("Saved to slot 1"), "Save over"); pads("A"); ticks(59); CK(stArmed(), "2.9 s"); ticks(1); CK(!stArmed(), "3 s and it lets go");
    pads("A"); tapHit(H_ST, 1); CK(stArmed() && st.armAct == 1 && !called("save"), "another button is a first tap"); tapHit(H_ST, 1); CK(called("load:1"), "Load"); tapHit(H_ST, 6); CK(called("save:4"), "an empty slot saves at once"); setSlots(); tapHit(H_ST, 7); CK(!stArmed() && !called("load"), "nothing to load"); st.sel = 0; pads("AB"); CK(!stArmed() && page == P_STATES, "Back lets go first"); pads("B"); CK(page == P_MAIN, "then goes back");
    pads("A"); st.sel = 0; draw(); pads("R"); CK(st.sel == 1, "right"); pads("R"); CK(st.sel == 2, "to the next card"); pads("D"); CK(st.sel == 6, "down: %d", st.sel); pads("D"); CK(st.sel == 8, "to Back: %d", st.sel); pads("U"); CK(st.sel == 7 || st.sel == 6, "up"); saveOk = 0; tapHit(H_ST, 6); CK(drawn("Save failed"), "a save that fails"); saveOk = 1; loadOk = 0; tapHit(H_ST, 1); tapHit(H_ST, 1); CK(drawn("Load failed"), "a load that fails"); loadOk = 1;
    show(0); press("Save states"); CK(st.sel == 1, "the launcher: on the first Load"); calls[0] = 0; tapHit(H_ST, 0); tapHit(H_ST, 0); CK(!called("save"), "Save is dim"); st.sel = 1; pads("AA"); CK(called("load:1"), "a load from the launcher"); memset(slots, 0, sizeof slots); show(0); press("Save states"); CK(st.sel == 8, "nothing saved: on Back"); setSlots();
    /* SIGNED CARDS */
    setCards(3, 1); show(1); press("Signed cards"); CK(cd.at == 0 && !cd.del && drawn("Signed card 1 of 3") && drawn("2026-12-22"), "the newest first"); pads("RR"); CK(cd.at == 2 && drawn("2026-12-20"), "the oldest"); pads("R"); CK(cd.at == 2, "no further"); pads("LUA"); CK(cardArmed() && drawn("Press again to delete for good"), "Delete asks"); pads("A"); CK(nCards == 3, "a double tap is no answer"); ms += 400; pads("A"); CK(nCards == 2 && cards[0].t == 1766000000u && cards[1].t == 1766000002u && drawn("Card deleted") && !cd.del, "the right one goes");
    pads("UA"); ms += 5001; draw(); CK(!cardArmed(), "5 s"); pads("AB"); CK(page == P_CARDS, "Back lets go first"); tapHit(H_CARD, CB_DELETE); ms += 400; tapHit(H_CARD, CB_DELETE); CK(nCards == 1, "by touch"); ms += 400; tapHit(H_CARD, CB_DELETE); ms += 400; tapHit(H_CARD, CB_DELETE); CK(nCards == 0 && drawn("Card deleted"), "the last"); { static uint16_t f1[W * H]; setCards(1, 0); show(1); press("Signed cards"); memcpy(f1, fb, sizeof f1); setCards(1, 1); show(1); press("Signed cards"); CK(memcmp(f1, fb, sizeof f1), "a card signed again shows its new signature"); setCards(0, 0); draw(); }
    pads("B"); CK(page == P_MAIN && findRow("Signed cards") < 0 && sel < nRows, "its row is gone: on %s", rows[sel].label);
    /* the tour: by itself the first time, not while the title is being made; every card whole and on the screen; by the pad and by touch */
    pf.menuTour = 0; tourAsked = 0; tourStep = -1; kitState = 1; show(1); CK(tourStep < 0, "not in play"); show(0); CK(!tourOn(), "not while the title is made"); kitState = 6; ticks(2); CK(tourOn(), "the tour starts by itself");
    for (int a = 0; a < 2; a++) {
        autoState = a; show(0); tourStep = 0; draw(); Step s[STEPS_MAX]; int n = tourSteps(s);
        for (int i = 0; i < n; i++) {
            char w[40], L[12][AG_LINE]; snprintf(w, sizeof w, "tour %s", s[i].title); look(w); CK(tourStep == i && drawn(s[i].title), "%s", w);
            const Hit *b = &hit[nHit - 1]; int cw = 0, nl = ag_wrap(s[i].words, 220, 12, L), len = 0; for (int k = 0; k < nl; k++) { len += (int)strlen(L[k]) + 1; cw += drawn(L[k]); }
            CK(len == (int)strlen(s[i].words) + 1, "%s: words lost", w); CK(cw == nl || s[i].frame != T_NONE, "%s: not all drawn", w); CK(b->kind == H_TOUR && b->y + b->h + 6 < H, "%s: its buttons", w);
            if (s[i].frame >= 0) CK(!strcmp(rows[sel].label, s[i].title), "%s: the cursor on its row", w);
            tapXY(rowBox[0].x + 4, rowBox[0].y + 4); CK(tourStep == i && page == P_MAIN, "%s: taps go through", w);
            if (a) pads("A"); else tapHit(H_TOUR, 1);
        }
        CK(!tourOn() && pf.menuTour, "the tour ends, and is marked seen");
    }
    show(0); draw(); CK(!tourOn(), "once only"); press("Settings"); press("Gameplay"); press("App tour"); CK(tourOn() && page == P_MAIN && tourStep == 0, "App tour"); pads("AAL"); CK(tourStep == 1, "left goes back"); pads("BB"); CK(!tourOn(), "out of it at its first step");
    /* anything at all: 60,000 presses and touches with every page drawn now and then (the sanitizers look on) */
    srand(7); setCards(20, 1); int seenP = 0;
    for (int i = 0; i < 60000; i++) {
        int r = rand();
        if (r % 7 < 4) menu_pad(rand() % 6); else if (r % 7 < 6) { static int d; d = rand() % 3; menu_touch(d > 0, rand() % 320, rand() % 240); } else ms += rand() % 900;
        if (r % 97 == 0) { waiting >= 0 ? menu_rebound(-(rand() % 4)) : (void)0; kitState = rand() % 4; autoState = rand() % 2; musicState = rand() % 4; pf.devUnlock = rand() % 4 > 0; ra.on = rand() % 4 > 0; ra.user = (uint8_t)(rand() % 4); ra.game = rand() % 2 ? RAG_IN : (uint8_t)(rand() % 5); menu_refresh(); if (!nCards) setCards(3, 1); }
        if (r % 211 == 0) { running = rand() % 2; menu_show(); }
        if (menu_tick() && r % 5 == 0) { draw(); seenP |= 1 << page; }
        CK(sel >= 0 && sel < nRows && !rows[sel].head, "the cursor is lost: %d of %d on %s", sel, nRows, PAGE[page]);
        if (fails > 20) break;
    }
    CK(seenP == (1 << P_N) - 1, "the pages seen: %x", seenP);
    printf("menuhost ways: %d checks, %s\n", checks, fails ? "FAILED" : "PASS");
}
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "menuhost pages KIT OUT | ways KIT\n"); return 2; }
    FILE *f = fopen(argv[2], "rb"); if (!f || fread(kitBuf, 1, sizeof kitBuf, f) != sizeof kitBuf) { perror(argv[2]); return 2; }
    fclose(f); prefs_defaults(); setSlots();
    if (!strcmp(argv[1], "pages") && argc > 3) { outDir = argv[3]; pages(); return 0; }
    ways();
    return fails != 0;
}
