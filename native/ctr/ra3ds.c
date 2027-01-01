/* ra3ds.c - Ra.java in C: RetroAchievements, softcore only and off at first (Dual Playbook 13). ../ra.c owns rcheevos' client; this drives it: the network (each request it makes, sent over HTTPS
 * with libcurl and mbed TLS by a thread of its own and answered), the login, the set at each game, the cards, and RA's pictures, fetched on the player's console and kept on the card.
 * The 3DS's own HTTP service isn't used: its TLS and its certificates are from 2016. The certificates here (cacert.inc) are the roots RA's host may use, and are always checked.
 * The password goes to rc_client once and is wiped; the token RA gives back is kept in ra.cfg, on the SD card like everything else of the app. */
#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "app3ds.h"
#include "ra3ds.h"
#include "cacert.inc"
#ifdef TEST_RA_ROOT_H                                  /* tests/ctr/ra.sh tls: the root made there, and only it */
#include "test_root.h"
static const char TESTROOT[] = TEST_RA_ROOT;
#define CACERT TESTROOT
#endif

#ifndef TEST_RA_HOST                                   /* tests/ctr/ra.sh: its own server on this computer, never RA's */
#define RA_IMAGES "https://media.retroachievements.org"
#define RA_PROTO "https"
#else
#define RA_IMAGES TEST_RA_HOST
#define RA_PROTO "http,https"
#endif
#define PICS BASE_DIR "/ra"
enum { RC_INVALID_STATE_ = -25, RC_LOGIN_REQUIRED_ = -28, RC_NO_GAME_LOADED_ = -29, RC_ACCESS_DENIED_ = -33, RC_INVALID_CREDENTIALS_ = -34, RC_EXPIRED_TOKEN_ = -35 };
enum { U_NONE = RA_OUT, U_BUSY = RA_LOGGING_IN, U_IN = RA_IN, U_FAILED = RA_FAILED }; enum { G_NONE = RAG_NONE, G_LOADING = RAG_LOADING, G_IN = RAG_IN, G_NO_SET = RAG_NO_SET, G_FAILED = RAG_FAILED };
static struct { uint32_t magic, on; char user[64], token[128]; } keep;
#define KEEP_MAGIC 0x31525341u
static int ready, user, game, byPassword, playing; static char userErr[96], gameErr[96], noSetWhy[96], setTitle[96], icon[24], shownName[64]; static int points, unlocked, total;
static volatile int quit, wantLoad, wantPics, certBad, picsNew; static Thread net; static char agent[128]; static s32 mainPrio = 0x30; int ra_pics;

static void keepSave(void) { void *b = malloc(sizeof keep); if (!b) return; memcpy(b, &keep, sizeof keep); store_put(BASE_DIR "/ra.cfg", b, sizeof keep, NULL); }

/* ------------------------------------------------------------------ RA's words in the letters the game's font draws (Ra.plain) */
static void plain(char *o, size_t cap, const char *s) {
    static const char LATIN[65] = "AAAAAA?CEEEEIIIIDNOOOOOxOUUUUYTsaaaaaa?ceeeeiiiidnooooo-ouuuuyty"; size_t n = 0;
    #define PUT(c) do { if (n + 1 < cap) o[n++] = (char)(c); } while (0)
    #define PUTS(t) do { for (const char *t_ = (t); *t_; t_++) PUT(*t_); } while (0)
    while (*s) {
        unsigned c = (uint8_t)*s++; int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) { c &= 0x3F >> more; while (more-- && (*s & 0xC0) == 0x80) c = c << 6 | (*s++ & 0x3F); }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) { PUT(c); continue; }
        if (c < 128 && c >= 32 && strchr("-.:'%+?><,!=&/ ", (int)c)) { if (c == ' ' && (!n || o[n - 1] == ' ')) continue; if ((c == ',' || c == '.') && n && o[n - 1] == ' ') n--; PUT(c); continue; }
        switch (c) {
        case 0x2018: case 0x2019: case '`': case 0xB4: case '"': case 0x201C: case 0x201D: PUT('\''); break;
        case 0x2013: case 0x2014: case 0x2212: case '_': case '~': PUT('-'); break;
        case ';': PUT(','); break;
        case '(': case '[': case '{': if (n && o[n - 1] == ' ') { n--; if (n && o[n - 1] != ',') PUT(','); PUT(' '); } break;
        case '|': PUT('/'); break;
        case '@': PUTS(" at "); break;
        case 0x2026: PUTS("..."); break;
        case 0xE6: PUTS("ae"); break;
        case 0xC6: PUTS("Ae"); break;
        case 0xDF: PUTS("ss"); break;
        case 0x100: PUT('A'); break; case 0x101: PUT('a'); break; case 0x112: PUT('E'); break; case 0x113: PUT('e'); break; case 0x12A: PUT('I'); break; case 0x12B: PUT('i'); break;
        case 0x14C: PUT('O'); break; case 0x14D: PUT('o'); break; case 0x16A: PUT('U'); break; case 0x16B: PUT('u'); break;
        case '\t': case '\n': case '\r': if (n && o[n - 1] != ' ') PUT(' '); break;
        default: if (c >= 0xC0 && c <= 0xFF) PUT(LATIN[c - 0xC0]);
        }
    }
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
}
/* the next of a record's fields; the text is cut up in place */
static char *field(char **p, char sep) { char *s = *p, *e; if (!s) return ""; e = strchr(s, sep); if (e) { *e = 0; *p = e + 1; } else *p = NULL; return s; }

/* ------------------------------------------------------------------ cards */
static void say(const char *m) { if (!ra_in_play()) menu_say(m); }          /* in play a card says it */
static RaCard cards[8]; static int cardN;
static void card(const char *head, const char *title, const char *desc, const char *pic, int isIcon) {
    if (cardN == 8 || !playing) return;
    RaCard *c = &cards[cardN++]; plain(c->head, sizeof c->head, head); plain(c->title, sizeof c->title, title); plain(c->desc, sizeof c->desc, desc); snprintf(c->pic, sizeof c->pic, "%s", pic); c->icon = isIcon;
}
int ra_card(RaCard *out) { if (!cardN) return 0; *out = cards[0]; memmove(cards, cards + 1, (size_t)--cardN * sizeof cards[0]); return 1; }

/* ------------------------------------------------------------------ the network's thread */
typedef struct { char *p; size_t n; } Body;
static size_t onData(char *d, size_t a, size_t b, void *u) {
    Body *o = u; size_t n = a * b; if (o->n + n > 8u << 20) return 0;
    char *p = realloc(o->p, o->n + n + 1); if (!p) return 0;
    memcpy(p + o->n, d, n); o->p = p; o->n += n; p[o->n] = 0; return n;
}
static int onProgress(void *u, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) { (void)u; (void)a; (void)b; (void)c; (void)d; return quit; }
/* the HTTP status, or -2 when nothing came back, which rc_client tries again where it should. The body is never logged: a login's has the password */
static int send_(CURL *c, const char *url, const char *post, const char *type, Body *o) {
    char ct[96]; struct curl_slist *h = NULL; struct curl_blob ca = { (void *)CACERT, sizeof CACERT, CURL_BLOB_NOCOPY }; long st = 0;
    curl_easy_reset(c); o->p = NULL; o->n = 0;
    curl_easy_setopt(c, CURLOPT_URL, url); curl_easy_setopt(c, CURLOPT_USERAGENT, agent); curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca); curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L); curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, RA_PROTO); curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, RA_PROTO); curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L); curl_easy_setopt(c, CURLOPT_MAXREDIRS, 3L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L); curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L); curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData); curl_easy_setopt(c, CURLOPT_WRITEDATA, o); curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L); curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, onProgress);
    if (post) { snprintf(ct, sizeof ct, "Content-Type: %.70s", type ? type : "application/x-www-form-urlencoded"); h = curl_slist_append(NULL, ct); curl_easy_setopt(c, CURLOPT_HTTPHEADER, h); curl_easy_setopt(c, CURLOPT_POSTFIELDS, post); }
    CURLcode r = curl_easy_perform(c); certBad = r == CURLE_PEER_FAILED_VERIFICATION;
    if (r == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &st); else { st = -2; if (!quit) logp("ra: the network: %s", curl_easy_strerror(r)); free(o->p); o->p = NULL; o->n = 0; }
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, NULL); curl_slist_free_all(h);
    return (int)st;
}
static int plainName(const char *s) { size_t n = strlen(s); return n && n < 20 && strspn(s, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") == n; }
static void picPath(char *p, size_t n, int isIcon, const char *name) { snprintf(p, n, PICS "/%c_%s.png", isIcon ? 'g' : 'b', name); }
/* one picture not kept yet: 1 here, 0 it wouldn't come. Only RA's own host is asked, by a URL made here, and only a PNG is kept */
static int fetchPic(CURL *c, int isIcon, const char *name) {
    char p[96], t[100], url[128]; struct stat st; Body b; int ok = 0; if (!plainName(name)) return 1;
    picPath(p, sizeof p, isIcon, name); if (!stat(p, &st)) return 1;
    snprintf(url, sizeof url, RA_IMAGES "/%s/%s.png", isIcon ? "Images" : "Badge", name); snprintf(t, sizeof t, "%s.tmp", p);
    if (send_(c, url, NULL, NULL, &b) == 200 && b.n >= 33 && b.n <= 1u << 20 && !memcmp(b.p, "\x89PNG\r\n\x1a\n", 8)) {
        FILE *f = fopen(t, "wb"); if (f) { ok = fwrite(b.p, 1, b.n, f) == b.n; ok = !fclose(f) && ok && !rename(t, p); if (!ok) remove(t); }
    }
    free(b.p); if (ok) picsNew = 1;
    return ok;
}
static void answer(CURL *c, const aos_ra_request_t *r) {
    Body b; int st = send_(c, r->url, r->post, r->content_type, &b); s32 pr = 0x3F;
    /* the client is held while it takes the answer in, and the game waits for it at its next frame: over everything else meanwhile */
    svcGetThreadPriority(&pr, CUR_THREAD_HANDLE); svcSetThreadPriority(CUR_THREAD_HANDLE, mainPrio < 0x19 ? 0x18 : mainPrio - 1); aos_ra_reply(r->id, st, b.p, b.n); svcSetThreadPriority(CUR_THREAD_HANDLE, pr);
    free(b.p);
}
static void run(void *a) {
    (void)a; u32 *soc = memalign(0x1000, 0x100000); Result rs = soc ? socInit(soc, 0x100000) : -1; sslcInit(0);
    CURL *c = curl_global_init(CURL_GLOBAL_DEFAULT) ? NULL : curl_easy_init(); if (R_FAILED(rs) || !c) logp("ra: no network: %08lX", (unsigned long)rs);
    char *list = NULL, *at = NULL; int bad = 0;
    while (!quit) {
        aos_ra_request_t r;
        if (wantLoad) { wantLoad = 0; aos_ra_load_game(romPath); }       /* hashing reads the ROM */
        if (aos_ra_next_request(&r, at ? 0 : 100)) { if (c) answer(c, &r); else aos_ra_reply(r.id, -2, NULL, 0); continue; }
        if (wantPics) { wantPics = 0; size_t n; free(list); at = list = aos_ra_list(&n); bad = 0; mkdir(PICS, 0777); if (at) { char *h = field(&at, '\x1e'), *ic = strrchr(h, '\x1f'); if (c && ic) fetchPic(c, 1, ic + 1); } }
        if (at) { char *e = field(&at, '\x1e'), *bn = strrchr(e, '\x1f'); if (c && bn && !fetchPic(c, 0, bn + 1) && ++bad >= 3) at = NULL; }
    }
    free(list); if (c) { curl_easy_cleanup(c); curl_global_cleanup(); }
    sslcExit(); if (R_SUCCEEDED(rs)) socExit();
    free(soc);
}
static void startNet(void) {
    if (net) return;
    char v[48]; aos_ra_user_agent_clause(v, sizeof v); snprintf(agent, sizeof agent, "AosDual/" VERSION_3DS " (Nintendo 3DS) %s", v);
    /* on the third core, in the time the drawing leaves there: a secure connection's sums take a second or two, and the game's own core has less to spare */
    svcGetThreadPriority(&mainPrio, CUR_THREAD_HANDLE); int p = mainPrio + 8 > 0x3E ? 0x3E : mainPrio + 8; quit = 0; net = threadCreate(run, NULL, 0x18000, p, 2, false); if (!net) net = threadCreate(run, NULL, 0x18000, p, 0, false);
    if (!net) logp("ra: its thread would not start");
}

/* ------------------------------------------------------------------ the player's side */
static void loginToken(void) { if (user == U_BUSY || !keep.token[0] || !keep.user[0]) return; startNet(); user = U_BUSY; userErr[0] = 0; byPassword = 0; aos_ra_login(keep.user, keep.token, 1); }
static void ensure(int starting) {
    if (user == U_NONE || user == U_FAILED) {
        if (!keep.token[0]) { if (starting) card("RetroAchievements", "Not logged in", "Log in from Settings > RetroAchievements to earn achievements.", "", 0); return; }
        loginToken();
    }
    if (game == G_LOADING || game == G_IN || game == G_NO_SET) return;
    if (game != G_NONE) aos_ra_unload_game();
    game = G_LOADING; gameErr[0] = noSetWhy[0] = 0; startNet(); wantLoad = 1;
}
static void putAway(void) { aos_ra_unload_game(); game = G_NONE; noSetWhy[0] = 0; cardN = 0; }
void ra_start(void) {
    if (store_get(BASE_DIR "/ra.cfg", &keep, sizeof keep) != (int)sizeof keep || keep.magic != KEEP_MAGIC) { memset(&keep, 0, sizeof keep); keep.magic = KEEP_MAGIC; }
    keep.user[sizeof keep.user - 1] = keep.token[sizeof keep.token - 1] = 0;
    ready = aos_ra_init(); if (!ready) { logp("ra: no client"); return; }
#ifdef TEST_RA_HOST
    aos_ra_set_host(TEST_RA_HOST);
#endif
    if (keep.on) loginToken();
}
void ra_stop(void) { quit = 1; if (net) { threadJoin(net, U64_MAX); threadFree(net); net = NULL; } }
void app_ra_on(int on) {
    if (!ready) return;
    keep.on = (uint32_t)on; keepSave();
    if (on) { if (user == U_NONE || user == U_FAILED) loginToken(); if (playing) ensure(0); } else putAway();
}
void ra_login(const char *name, char *secret) {
    if (ready && user != U_BUSY && name[0] && secret[0]) { startNet(); user = U_BUSY; userErr[0] = 0; byPassword = 1; snprintf(shownName, sizeof shownName, "%s", name); aos_ra_login(name, secret, 0); }
    volatile char *w = secret; while (*w) *w++ = 0;
}
void app_ra_logout(void) { aos_ra_logout(); keep.user[0] = 0; memset(keep.token, 0, sizeof keep.token); keepSave(); user = U_NONE; userErr[0] = 0; putAway(); say("Logged out"); }
void ra_game_start(int fresh) { if (!ready) return; playing = 1; aos_ra_live(1); if (!keep.on) return; if (fresh && game == G_IN) aos_ra_reset(); ensure(1); }
void ra_resumed(void) { if (playing && keep.on && game == G_FAILED) ensure(0); }
void ra_game_over(void) { playing = 0; cardN = 0; if (ready) aos_ra_live(0); }
int ra_active(void) { return ready && keep.on && (game == G_IN || game == G_LOADING); }
void ra_idle(void) { if (ready && user != U_NONE) aos_ra_idle(); }

/* the name, then the password, on the 3DS's own keyboard: the player types them on their console, and nothing here keeps the password */
void app_ra_login(void) {
    static SwkbdState kb; char name[64], secret[128] = ""; SwkbdButton b; if (!ready || user == U_BUSY) return;
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, sizeof name - 1); swkbdSetHintText(&kb, "Your RetroAchievements name"); swkbdSetInitialText(&kb, keep.user); swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0); swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "Next", true);
    b = swkbdInputText(&kb, name, sizeof name); if (b != SWKBD_BUTTON_RIGHT) { menu_refresh(); return; }
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, sizeof secret - 1); swkbdSetHintText(&kb, "Your password. It goes to RetroAchievements only"); swkbdSetPasswordMode(&kb, SWKBD_PASSWORD_HIDE_DELAY); swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0); swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "Log in", true);
    b = swkbdInputText(&kb, secret, sizeof secret); if (b == SWKBD_BUTTON_RIGHT) ra_login(name, secret);
    for (volatile char *w = secret; w < secret + sizeof secret; w++) *w = 0;
    menu_refresh();
}

/* ------------------------------------------------------------------ what comes back (Ra.event, loginDone, loadDone) */
static void noSet(int kind) {
    game = G_NO_SET; strcpy(noSetWhy, kind == 0 ? "RetroAchievements lists this ROM as not working with its set." : kind == 1 ? "RetroAchievements hasn't tested its set with this ROM." : kind == 2 ? "RetroAchievements' set needs this ROM patched." : "RetroAchievements has no set for this ROM.");
    card("RetroAchievements", "No achievements for this ROM", noSetWhy, "", 0);
}
static void trim(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == '.' || s[n - 1] == ' ')) s[--n] = 0; }
static void loginDone(int rc, const char *t) {
    if (rc == RC_INVALID_STATE_) return;
    if (!rc) {
        char u[256], *p = u; user = U_IN; aos_ra_user(u, sizeof u); char *nm = field(&p, '\x1f'), *tk = field(&p, '\x1f'); points = atoi(field(&p, '\x1f'));
        if (nm[0] && tk[0] && strlen(nm) < sizeof keep.user && strlen(tk) < sizeof keep.token && (strcmp(nm, keep.user) || strcmp(tk, keep.token))) { strcpy(keep.user, nm); strcpy(keep.token, tk); keepSave(); }
        plain(shownName, sizeof shownName, t); if (byPassword) { char m[96]; snprintf(m, sizeof m, "Logged in as %s", shownName); say(m); }
        byPassword = 0; if (playing && keep.on) ensure(0);
        return;
    }
    int refused = rc == RC_INVALID_CREDENTIALS_ || rc == RC_EXPIRED_TOKEN_ || rc == RC_ACCESS_DENIED_; char m[128];
    user = U_FAILED; if (certBad) strcpy(userErr, "the secure connection was refused. Check the 3DS's date"); else plain(userErr, sizeof userErr, t);
    trim(userErr);
    if (refused && !byPassword) { memset(keep.token, 0, sizeof keep.token); keepSave(); user = U_NONE; }
    snprintf(m, sizeof m, "%s: %s", byPassword ? "Login failed" : refused ? "Log in again" : "Could not log in", userErr); say(m);
    if (playing && keep.on) card("RetroAchievements", refused ? "Not logged in" : "Could not log in", userErr, "", 0);
    byPassword = 0; if (game == G_LOADING) { game = G_FAILED; strcpy(gameErr, userErr); }
}
static void loadDone(int rc, const char *t, const char *d, const char *ic) {
    if (game != G_LOADING) return;                      /* put away meanwhile */
    if (!rc) {
        char w[64]; game = G_IN; snprintf(icon, sizeof icon, "%s", ic); plain(setTitle, sizeof setTitle, t); if (sscanf(d, "%d/%d", &unlocked, &total) != 2) unlocked = total = 0;
        snprintf(w, sizeof w, "%d of %d achievements unlocked.", unlocked, total); card("RetroAchievements: softcore", t, w, icon, 1); wantPics = 1; logp("ra: set loaded, %d of %d", unlocked, total);
    } else if (rc == RC_NO_GAME_LOADED_) noSet(-1);
    else { char w[160]; game = G_FAILED; plain(gameErr, sizeof gameErr, t); trim(gameErr); if (rc != RC_LOGIN_REQUIRED_) { snprintf(w, sizeof w, "%s. Tried again when you come back from the menu.", gameErr); card("RetroAchievements", "Could not load the achievements", w, "", 0); } }
}
void ra_pump(void) {
    static char e[512]; if (!ready) return;
    if (picsNew) { picsNew = 0; ra_pics++; menu_refresh(); }
    for (int i = 0; i < 16 && aos_ra_poll_event(e, sizeof e); i++) {
        char *p = e; int type = atoi(field(&p, '\x1f')); unsigned id = strtoul(field(&p, '\x1f'), NULL, 10); int pts = atoi(field(&p, '\x1f')); char *t = field(&p, '\x1f'), *d = field(&p, '\x1f'), w[200]; field(&p, '\x1f'); char *b = field(&p, '\x1f');
        switch (type) {
        case 1: snprintf(w, sizeof w, "Achievement unlocked: %d %s", pts, pts == 1 ? "point" : "points"); card(w, t, d, b, 0); unlocked++; points += pts; break;
        case 15: card("RetroAchievements", "Set complete", "Every achievement in the set is unlocked.", icon, 1); break;
        case 16: snprintf(w, sizeof w, "%.60s%s%.120s", t, t[0] ? ": " : "", d); card("RetroAchievements", "Server error", w, "", 0); break;
        case 17: card("RetroAchievements", "Offline", "Unlocks are kept and sent when the connection is back.", "", 0); break;
        case 18: card("RetroAchievements", "Back online", "The unlocks waiting have been sent.", "", 0); break;
        case 19: card("RetroAchievements", "Bonus set complete", "Every achievement in a bonus set is unlocked.", icon, 1); break;
        case AOS_RA_EV_LOGIN: loginDone(-(int)id, t); break;
        case AOS_RA_EV_LOAD: loadDone(-(int)id, t, d, b); break;
        case AOS_RA_EV_UNSUPPORTED: if (game == G_LOADING) { aos_ra_unload_game(); noSet((int)id); } break;
        default: continue;                              /* challenge and progress indicators: not shown, as on Android */
        }
        menu_refresh();
    }
}

/* ------------------------------------------------------------------ for the menus */
const RaInfo *ra_info(void) {
    static RaInfo r; r.there = (uint8_t)ready; r.on = (uint8_t)keep.on; r.user = (uint8_t)user; r.game = (uint8_t)game; r.name = shownName[0] ? shownName : keep.user; r.err = userErr; r.points = points;
    r.title = setTitle; r.unlocked = unlocked; r.total = total; r.noSet = noSetWhy; r.gameErr = gameErr; return &r;
}
RaSet *ra_set(void) {
    size_t n; char *b = game == G_IN ? aos_ra_list(&n) : NULL, *p = b; if (!b) return NULL;
    int many = 0; for (char *q = b; *q; q++) many += *q == '\x1e';
    RaSet *s = calloc(1, sizeof *s + (size_t)many * sizeof(RaAch)); if (!s) { free(b); return NULL; }
    char *h = field(&p, '\x1e'); plain(s->title, sizeof s->title, field(&h, '\x1f')); s->unlocked = atoi(field(&h, '\x1f')); s->total = atoi(field(&h, '\x1f')); s->points = atoi(field(&h, '\x1f')); s->pointsTotal = atoi(field(&h, '\x1f')); field(&h, '\x1f'); snprintf(s->icon, sizeof s->icon, "%s", field(&h, '\x1f'));
    for (; p && s->n < many; s->n++) {
        char *r = field(&p, '\x1e'); RaAch *a = &s->list[s->n];
        a->b = (uint8_t)atoi(field(&r, '\x1f')); field(&r, '\x1f'); a->pts = atoi(field(&r, '\x1f')); plain(a->title, sizeof a->title, field(&r, '\x1f')); plain(a->desc, sizeof a->desc, field(&r, '\x1f')); snprintf(a->prog, sizeof a->prog, "%s", field(&r, '\x1f'));
        a->pct = strtof(field(&r, '\x1f'), NULL); a->time = strtoul(field(&r, '\x1f'), NULL, 10); a->type = (uint8_t)atoi(field(&r, '\x1f')); a->rarity = strtof(field(&r, '\x1f'), NULL); snprintf(a->badge, sizeof a->badge, "%s", field(&r, '\x1f'));
    }
    free(b); unlocked = s->unlocked; total = s->total; return s;
}
/* a kept picture at size x size, greyed while its achievement is locked. NULL: not here yet (or a few too many asked for in this draw: *more says to draw again) */
const Img *ra_pic(int isIcon, const char *name, int size, int grey, int *more) {
    static struct { char name[24]; uint8_t icon, size, grey; Img *im; uint32_t used; } c[96]; static uint32_t clock_; int old = 0; char p[96]; if (!plainName(name)) return NULL;
    for (int i = 0; i < 96; i++) { if (c[i].im && c[i].icon == isIcon && c[i].size == size && c[i].grey == grey && !strcmp(c[i].name, name)) { c[i].used = ++clock_; return c[i].im; } if (c[i].used < c[old].used) old = i; }
    if (more && *more >= 2) { *more = 3; return NULL; }
    picPath(p, sizeof p, isIcon, name); FILE *f = fopen(p, "rb"); if (!f) return NULL;
    static uint8_t file[65536]; size_t n = fread(file, 1, sizeof file, f); fclose(f); if (more) ++*more;
    png_image pi; memset(&pi, 0, sizeof pi); pi.version = PNG_IMAGE_VERSION; if (!png_image_begin_read_from_memory(&pi, file, n)) return NULL;
    pi.format = PNG_FORMAT_RGB; int w = (int)pi.width, h = (int)pi.height; uint8_t *px = w > 0 && h > 0 && w <= 512 && h <= 512 ? malloc(PNG_IMAGE_SIZE(pi)) : NULL; png_color bg = { 8, 8, 16 };
    if (!px || !png_image_finish_read(&pi, &bg, px, 0, NULL)) { png_image_free(&pi); free(px); return NULL; }
    Img *im = img_new(size, size, 0); if (!im) { free(px); return NULL; }
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        int x0 = x * w / size, x1 = (x + 1) * w / size, y0 = y * h / size, y1 = (y + 1) * h / size; unsigned s[3] = { 0, 0, 0 }, k = 0; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, k++) for (int q = 0; q < 3; q++) s[q] += px[(j * w + i) * 3 + q];
        unsigned r = s[0] / k, g = s[1] / k, b = s[2] / k; if (grey) r = g = b = (r * 54 + g * 183 + b * 19) * 141 >> 16;
        im->px[y * size + x] = rgb565(r << 16 | g << 8 | b);
    }
    free(px); img_free(c[old].im); snprintf(c[old].name, sizeof c[old].name, "%s", name); c[old].icon = (uint8_t)isIcon; c[old].size = (uint8_t)size; c[old].grey = (uint8_t)grey; c[old].im = im; c[old].used = ++clock_;
    return im;
}

/* ------------------------------------------------------------------ progress beside the states, through the card's own thread (../ra.c) */
int ra_write_whole(const char *f, const uint8_t *b, size_t n) { void *d = malloc(n); if (!d) return 0; memcpy(d, b, n); store_put(f, d, n, NULL); return 1; }
static void gone(void *a) { char t[128], *f = a; snprintf(t, sizeof t, "%s.tmp", f); remove(f); remove(t); free(f); }
int ra_remove(const char *f) { char *c = strdup(f); if (c) store_job(gone, c); return 0; }
uint8_t *ra_read_whole(const char *f, long *n) {
    enum { MOST = 1 << 20 }; uint8_t *b; *n = 0; store_wait(); b = malloc(MOST); if (!b) return NULL;
    *n = store_get(f, b, MOST); if (*n <= 0 || *n == MOST) { free(b); *n = 0; return NULL; }
    uint8_t *s = realloc(b, (size_t)*n); return s ? s : b;
}
