package com.jack.aosdual;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;

import java.io.File;
import java.io.FileInputStream;

/** What the Java side draws: the app's own small letters, 7 pixels tall and two more for a tail (tools/letters.py), and names from the player's own ROM
 *  (nothing from the game ships in the APK). The same as assets/link/aosgfx.js, which has the pages' side. */
final class RomGfx {
    static final int GH = 7, ROWS = 9;
    byte[] rom;
    private final Bitmap[] glyphs = new Bitmap[128];
    private final int[] widths = new int[128];
    private final Paint paint = new Paint();
    private final Rect src = new Rect(), dst = new Rect();
    RomGfx() {
        for (int i = 0; i < LETTERS.length; i += 2) {
            String[] r = LETTERS[i + 1].split("\\|");
            int w = r[0].length();
            char c = LETTERS[i].charAt(0);
            Bitmap bm = Bitmap.createBitmap(w, ROWS, Bitmap.Config.ARGB_8888);
            for (int y = 0; y < r.length; y++) for (int x = 0; x < w; x++) if (r[y].charAt(x) == '1') bm.setPixel(x, y, 0xFFFFFFFF);
            glyphs[c] = bm; widths[c] = w;
        }
        paint.setFilterBitmap(false);
    }

    boolean load(File f) {
        try {
            if (!f.exists()) return false;
            byte[] b = new byte[(int) f.length()];
            FileInputStream in = new FileInputStream(f);
            int n = 0; while (n < b.length) { int r = in.read(b, n, b.length - n); if (r < 0) break; n += r; }
            in.close();
            if (b.length != 0x800000) return false;
            rom = b;
            return true;
        } catch (Exception e) { rom = null; return false; }
    }
    boolean ready() { return rom != null; }

    private int u32(int o) { return (rom[o] & 255) | (rom[o + 1] & 255) << 8 | (rom[o + 2] & 255) << 16 | (rom[o + 3] & 255) << 24; }

    // LETTERS (written by tools/letters.py)
    static final String[] LETTERS = {
            "A", "01110|10001|10001|11111|10001|10001|10001", "B", "11110|10001|10001|11110|10001|10001|11110", "C", "01110|10001|10000|10000|10000|10001|01110", "D", "11110|10001|10001|10001|10001|10001|11110",
            "E", "1111|1000|1000|1110|1000|1000|1111", "F", "1111|1000|1000|1110|1000|1000|1000", "G", "01110|10001|10000|10011|10001|10001|01111", "H", "10001|10001|10001|11111|10001|10001|10001",
            "I", "111|010|010|010|010|010|111", "J", "0011|0001|0001|0001|0001|1001|0110", "K", "10001|10010|10100|11000|10100|10010|10001", "L", "1000|1000|1000|1000|1000|1000|1111",
            "M", "10001|11011|10101|10101|10001|10001|10001", "N", "10001|11001|10101|10101|10011|10001|10001", "O", "01110|10001|10001|10001|10001|10001|01110", "P", "11110|10001|10001|11110|10000|10000|10000",
            "Q", "01110|10001|10001|10001|10101|10010|01101", "R", "11110|10001|10001|11110|10100|10010|10001", "S", "01111|10000|10000|01110|00001|00001|11110", "T", "11111|00100|00100|00100|00100|00100|00100",
            "U", "10001|10001|10001|10001|10001|10001|01110", "V", "10001|10001|10001|10001|01010|01010|00100", "W", "10001|10001|10001|10101|10101|11011|10001", "X", "10001|10001|01010|00100|01010|10001|10001",
            "Y", "10001|10001|01010|00100|00100|00100|00100", "Z", "11111|00001|00010|00100|01000|10000|11111", "a", "0000|0000|0110|0001|0111|1001|0111", "b", "1000|1000|1110|1001|1001|1001|1110",
            "c", "000|000|011|100|100|100|011", "d", "0001|0001|0111|1001|1001|1001|0111", "e", "0000|0000|0110|1001|1111|1000|0111", "f", "011|010|111|010|010|010|010",
            "g", "0000|0000|0111|1001|1001|1001|0111|0001|0110", "h", "1000|1000|1110|1001|1001|1001|1001", "i", "1|0|1|1|1|1|1", "j", "01|00|01|01|01|01|01|01|10",
            "k", "1000|1000|1001|1010|1100|1010|1001", "l", "10|10|10|10|10|10|01", "m", "00000|00000|11010|10101|10101|10101|10101", "n", "0000|0000|1110|1001|1001|1001|1001",
            "o", "0000|0000|0110|1001|1001|1001|0110", "p", "0000|0000|1110|1001|1001|1001|1110|1000|1000", "q", "0000|0000|0111|1001|1001|1001|0111|0001|0001", "r", "000|000|101|110|100|100|100",
            "s", "0000|0000|0111|1000|0110|0001|1110", "t", "010|010|111|010|010|010|001", "u", "0000|0000|1001|1001|1001|1001|0111", "v", "00000|00000|10001|10001|01010|01010|00100",
            "w", "00000|00000|10001|10001|10101|10101|01010", "x", "0000|0000|1001|1001|0110|1001|1001", "y", "0000|0000|1001|1001|1001|1001|0111|0001|0110", "z", "0000|0000|1111|0010|0100|1000|1111",
            "0", "0110|1001|1001|1001|1001|1001|0110", "1", "010|110|010|010|010|010|111", "2", "0110|1001|0001|0010|0100|1000|1111", "3", "1110|0001|0001|0110|0001|0001|1110",
            "4", "0010|0110|1010|1010|1111|0010|0010", "5", "1111|1000|1110|0001|0001|1001|0110", "6", "0110|1000|1000|1110|1001|1001|0110", "7", "1111|0001|0010|0010|0100|0100|0100",
            "8", "0110|1001|1001|0110|1001|1001|0110", "9", "0110|1001|1001|0111|0001|0001|0110", "?", "0110|1001|0001|0010|0100|0000|0100", "!", "1|1|1|1|1|0|1",
            ".", "0|0|0|0|0|0|1", ",", "00|00|00|00|01|01|10", "'", "1|1|0|0|0|0|0", "\"", "101|101|000|000|000|000|000",
            ":", "0|1|0|0|0|1|0", ";", "00|01|00|00|01|01|10", "-", "000|000|000|111|000|000|000", "+", "00000|00100|00100|11111|00100|00100|00000",
            "=", "0000|0000|1111|0000|1111|0000|0000", "/", "001|001|010|010|010|100|100", "%", "11001|11010|00010|00100|01000|01011|10011", "(", "01|10|10|10|10|10|01",
            ")", "10|01|01|01|01|01|10", "[", "11|10|10|10|10|10|11", "]", "11|01|01|01|01|01|11", "&", "01100|10010|10100|01000|10101|10010|01101",
            "*", "00000|10101|01110|11111|01110|10101|00000", "#", "01010|11111|01010|01010|01010|11111|01010", "$", "00100|01111|10100|01110|00101|11110|00100", "|", "1|1|1|1|1|1|1",
            ">", "1000|1100|1110|1111|1110|1100|1000", "<", "0001|0011|0111|1111|0111|0011|0001", "^", "0000000|0001000|0011100|0111110|1111111|0000000|0000000", "_", "0000000|1111111|0111110|0011100|0001000|0000000|0000000",
    };
    // END LETTERS

    /** A line of the game's text (RAM-MAP.md): ASCII between 01 00 and 0A, 06 a new line, 0B on a button's picture. */
    String str(int n) {
        if (rom == null || n < 0) return "";
        int p = u32(Gba.ROM_STRINGS + n * 4) - 0x08000000;
        if (p < 0 || p + 2 > rom.length) return "";
        if (rom[p] == 1 && rom[p + 1] == 0) p += 2;
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < 240 && p + i < rom.length && rom[p + i] != 0x0A; i++) { int c = rom[p + i] & 255; s.append(c >= 32 && c < 127 ? (char) c : ' '); }
        return s.toString().replaceAll(" +", " ").trim();
    }
    /** 1-136 items; 200 + 64 * kind + place: a soul (native/aoswatch.h) */
    String item(int id) {
        if (id > 200 && id < 456) return str(Gba.STR_SOULS[(id - 200) >> 6] + ((id - 200) & 63) - 1) + " soul";
        return id < 1 || id > 136 ? "" : str(Gba.STR_ITEMS + id);
    }

    /** A boss's name (aoswatch.c gives its row in the enemy table). The game calls row 6E just "Belmont". */
    String bossName(int id) { return id == 0x6E ? "Julius Belmont" : str(Gba.STR_ENEMIES + id); }

    /** Width of a string in GBA pixels. */
    int width(String s) {
        int w = 0;
        for (int i = 0; i < s.length(); i++) { char ch = s.charAt(i); w += (ch < 128 && widths[ch] > 0 ? widths[ch] : 3) + 1; }
        return Math.max(0, w - 1);
    }

    /** Draws text; px is the size of one GBA pixel on screen. */
    void text(Canvas c, String s, float x, float y, float px, int color) {
        if (!ready()) return;
        paint.setColorFilter(new android.graphics.PorterDuffColorFilter(color, android.graphics.PorterDuff.Mode.MULTIPLY));
        float bx = x;
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            if (ch >= 128 || glyphs[ch] == null) { bx += 4 * px; continue; }
            src.set(0, 0, widths[ch], ROWS);
            dst.set(Math.round(bx), Math.round(y), Math.round(bx + widths[ch] * px), Math.round(y + ROWS * px));
            c.drawBitmap(glyphs[ch], src, dst, paint);
            bx += (widths[ch] + 1) * px;
        }
        paint.setColorFilter(null);
    }
}
