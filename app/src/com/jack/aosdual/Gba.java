package com.jack.aosdual;

/** GBA constants: libretro joypad bits, and Castlevania: Aria of Sorrow (USA, A2CE) RAM and ROM addresses. See RAM-MAP.md. */
final class Gba {
    private Gba() {}
    /** GBA BGR555 -> ARGB */
    static int color(int c) {
        int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        return 0xFF000000 | ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (b << 3 | b >> 2);
    }

    // RETRO_DEVICE_ID_JOYPAD_* bits
    static final int B = 1, Y = 1 << 1, SELECT = 1 << 2, START = 1 << 3, UP = 1 << 4, DOWN = 1 << 5,
            LEFT = 1 << 6, RIGHT = 1 << 7, A = 1 << 8, X = 1 << 9, L = 1 << 10, R = 1 << 11;
    /** Bindable functions, by Keymap's index (stored, so new ones go at the end). */
    static final String[] BUTTON_NAMES = { "Up", "Down", "Left", "Right", "B", "A", "SELECT", "START", "Turbo B", "Turbo A",
            "Pause menu", "Fast-forward", "Quick save", "Quick load", "L", "R", "Link map", "Rewind", "Link panel" };
    static final int[] BUTTON_BITS = { UP, DOWN, LEFT, RIGHT, B, A, SELECT, START, 0, 0, 0, 0, 0, 0, L, R, 0, 0, 0 };
    static int bit(int btn) { return btn >= 0 && btn < BUTTON_BITS.length ? BUTTON_BITS[btn] : 0; }
    /** The turbo buttons' bits in specialBits (held). */
    static int special(int btn) { return btn == 8 || btn == 9 ? 1 << (btn - 8) : 0; }

    /** WIDE: 16:9 at the game's own pixel size. */
    static final int WIDE_W = 284;

    // ---- EWRAM
    static final int STATE = 0x02000010;          // 1 title, 2 file screen, 4 in play, 5 game over, 6 credits, 7 story, 8 boss rush
    static final int AREA = 0x0200009E, ROOM = 0x0200009F;
    static final int TIMER = 0x020000AC;          // u32, frames
    static final int HP = 0x0201327A, MP = 0x0201327C, HP_MAX = 0x0201327E, MP_MAX = 0x02013280, LEVEL = 0x02013279;
    static final int GOLD = 0x02013290;           // u32
    static final int USED = 0x02013294;           // u8[32]: what's eaten, drunk and read; 25 on: the key, the three books, the three maps
    /** Souls, a half byte each, the low one first: where each kind's counts start, and how many there are to have (red 56 is nobody's). */
    static final int[] SOULS = { 0x0201331C, 0x02013354, 0x0201336E, 0x02013392 }, SOUL_N = { 55, 24, 35, 6 };

    // ---- ROM (file offsets)
    static final long ROM_CRC = 0x35536183L;      // the whole 8 MB file, game code A2CE
    static final int ROM_STRINGS = 0x506B38;
    static final int STR_ITEMS = 0x5A, STR_ENEMIES = 0x25D, STR_AREAS = 0x3B7;
    static final int[] STR_SOULS = { 0xE3, 0x11B, 0x133, 0x156 };

    static final double FPS = 59.7275;

    static int u16(int a) { return Native.peek(a) | Native.peek(a + 1) << 8; }
    static int s16(int a) { return (short) u16(a); }
    static int u32(int a) { return u16(a) | u16(a + 2) << 16; }

    /** True while a game is on (its own menus included), not at the title. */
    static boolean inGame() { int s = Native.peek(STATE); return (s == 4 || s == 8) && u16(HP_MAX) > 0; }
}
