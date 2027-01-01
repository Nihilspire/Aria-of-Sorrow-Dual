/* aoswatch.h - what the Link page's DROPS and the bars over the game need to know, read from the game's memory after each
 * frame: enemies killed, the drop or soul being tracked, and bosses' HP. Reads only. */
#ifndef AOSWATCH_H
#define AOSWATCH_H
#include <stddef.h>
#include <stdint.h>
#define AW_IDS 113                         /* the enemy table's rows */
#define AW_SOUL 200                        /* a soul's number: 200 + 64 * its kind (0 red, 1 blue, 2 yellow, 3 ability) + its place from 1 */
#define AW_ITEMS (AW_SOUL + 256)           /* 1-32 used, 33-91 weapons, 92-136 worn, then souls */
void aw_begin(void);                       /* a game started: nothing in the room is known yet (the counts stay) */
void aw_loaded(void);                      /* a state loaded or a step back: nothing that changed across it counts */
void aw_frame(void);                       /* after every frame the game ran */
int  aw_json(char *out, size_t cap);       /* the Link page's poll */
void aw_target(int enemy, int item);       /* track an item or a soul from an enemy, from 0 kills; item 0 = nothing */
void aw_target_set(int enemy, int item, int kills, int held, int got);   /* as kept from the last run */
void aw_target_get(int out[5]);            /* enemy, item, kills, held at the start, kills when one came (or -1) */
int  aw_held(int item);
int  aw_plate(void);                       /* a soul's name plate is up, at the right of the HUD's rows (0.22) */
int  aw_bosses(int *out, int max);         /* id, hp, full hp, for each boss being fought */
void aw_last(int out[2]);                  /* the last enemy that fell and how many have, in this run: aw_json's "last" */
void aw_kills(uint32_t out[AW_IDS]);
size_t aw_image(uint8_t *out, size_t cap); /* what aw_save writes, for an app that writes it itself; clears aw_dirty */
int  aw_dirty(void);
int  aw_save(const char *path);            /* kills and the tracked drop; 0 = written */
int  aw_load(const char *path);
void aw_lock(void);                        /* around anything but aw_frame, from another thread than the game's */
void aw_unlock(void);
/* What the picture's effects show (0.6): since the last call, {kind, x, y in the room's own pixels from the screen's corner, how much or which}.
 * 1 an enemy hit, 2 an enemy down, 3 Soma hurt, 4 a soul taken in (0 red, 1 blue, 2 yellow, 3 ability), 5 MP spent */
int aw_events(int (*out)[4], int max);
void aw_soma(int *x, int *y);
#endif
