/* ra3ds.h - RetroAchievements on the 3DS, softcore only, for main.c. What the menus ask of it is in dual3ds.h (ra_info, ra_set, ra_pic). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../ra.h"
typedef struct { char head[64], title[96], desc[192]; char pic[24]; int icon; } RaCard;      /* pic: a badge's name (icon 1: the game's), or "" */
void ra_start(void);                                    /* at the app's start: no network, unless it's on and there's a token */
void ra_stop(void);                                     /* a request under way is given up */
void ra_game_start(int fresh);                          /* fresh: no state to load */
void ra_resumed(void);
void ra_game_over(void);
void ra_pump(void);                                     /* on the main loop, a few times a second */
void ra_idle(void);                                     /* once a second while not in play */
int ra_active(void);                                    /* a set is loaded or loading: frames are looked at */
int ra_card(RaCard *out);                               /* the next card waiting, or 0 */
void ra_login(const char *name, char *secret);          /* secret is wiped */
extern int ra_pics;                                     /* goes up when another picture is here */
int ra_in_play(void);                                   /* main.c: the game is running, no menu up */
