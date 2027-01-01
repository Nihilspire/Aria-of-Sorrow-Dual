/* keys3ds.c - which button does what (app/src/com/jack/aosdual/Keymap.java's rules): a button already in use swaps with the one it replaces, a row can be left with none, and one COMBO KEY
 * with a button for each combo pressed while it is held. The buttons are stored the other way round here, each with what it does. */
#include <stdio.h>
#include <string.h>
#include "dual3ds.h"
const char *const KEY3_NAME[KEY3_N] = { "D-pad up", "D-pad down", "D-pad left", "D-pad right", "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "SELECT", "C-stick up", "C-stick down", "C-stick left", "C-stick right" };
static const char *const ROW[KEYS_ROWS] = { "Up", "Down", "Left", "Right", "B", "A", "SELECT", "START", "Turbo B", "Turbo A", "Pause menu", "Fast-forward", "Quick save", "Quick load", "L", "R", "Rewind", "Link panel",
                                            "Combo key", "Save slot 1", "Load slot 1", "Rewind", "Fast forward" };
/* As Android's by position. Its COMBO KEY and FAST are L3; here ZL is both: held with another button a combo, tapped alone fast-forward. The C-stick has nothing at first: a nudge must never load a state. */
void keys_defaults(void) {
    static const int8_t K[KEY3_N] = { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_A, ACT_B, ACT_TURBO_A, ACT_TURBO_B, ACT_L, ACT_R, ACT_FAST, ACT_MENU, ACT_START, ACT_SELECT, -1, -1, -1, -1 };
    memcpy(pf.key, K, sizeof K); memset(pf.combo, -1, sizeof pf.combo);
    pf.comboKey = KEY3_ZL; pf.combo[KEY3_L] = COMBO_SAVE1; pf.combo[KEY3_R] = COMBO_LOAD1; pf.combo[KEY3_X] = COMBO_REWIND; pf.combo[KEY3_Y] = COMBO_FAST;
}
/* button k gets v in table t; what had v gets what k did, or nothing */
static void give(int8_t *t, int k, int v) {
    int prev = t[k], first = -1; if (prev == v) return;
    for (int i = 0; i < KEY3_N; i++) if (t[i] == v) { if (first < 0) first = i; if (prev < 0) t[i] = -1; }
    if (prev >= 0 && first >= 0) t[first] = (int8_t)prev;
    t[k] = (int8_t)v;
}
int keys_assign(int k, int row) {
    if (k < 0 || k >= KEY3_N || row < 0 || row >= KEYS_ROWS) return 0;
    if (row < ACT_N) { give(pf.key, k, row); return 1; }
    if (row == ACT_N) {
        if (k == pf.comboKey) return 1;
        int was = pf.combo[k]; pf.combo[k] = -1; if (was >= 0 && pf.comboKey >= 0) pf.combo[pf.comboKey] = (int8_t)was;       /* the old COMBO KEY makes that combo instead */
        pf.comboKey = (int8_t)k; return 1;
    }
    if (k == pf.comboKey) return 0;
    give(pf.combo, k, row - ACT_N - 1); return 1;
}
void keys_clear(int row) {
    if (row == ACT_N) { pf.comboKey = -1; return; }
    int8_t *t = row < ACT_N ? pf.key : pf.combo; int v = row < ACT_N ? row : row - ACT_N - 1;
    for (int i = 0; i < KEY3_N; i++) if (t[i] == v) t[i] = -1;
}
const char *keys_row(int row) { return row >= 0 && row < KEYS_ROWS ? ROW[row] : ""; }
const char *keys_of(int row) {
    static char s[96]; s[0] = 0;
    if (row == ACT_N) { if (pf.comboKey >= 0) snprintf(s, sizeof s, "%s", KEY3_NAME[(int)pf.comboKey]); return s; }
    int combo = row > ACT_N; if (combo && pf.comboKey < 0) return s;
    for (int i = 0; i < KEY3_N; i++) if ((combo ? pf.combo[i] : pf.key[i]) == (combo ? row - ACT_N - 1 : row)) {
        size_t n = strlen(s); snprintf(s + n, sizeof s - n, "%s%s%s%s", n ? " / " : "", combo ? KEY3_NAME[(int)pf.comboKey] : "", combo ? " & " : "", KEY3_NAME[i]);
    }
    return s;
}
