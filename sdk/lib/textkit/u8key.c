/* textkit (Veranda Edit): the keyboard for text in other alphabets
   (DECISIONS V902-V905), for a program that defines TK_UTF8, with u8.c:
   the layouts (Ctrl+K: Latin, the X16's own; Russian and Ukrainian,
   ЙЦУКЕН on the US keys), composing (Ctrl+D: an accent and a letter in
   either order, two signs, or U+ and a code), the glyphs (the ROM's
   charsets: a slot's character, the upper half), Find's table of capitals
   and small letters (ISO-8859-16's or ISO-8859-5's), and the text made
   ISO-8859-5's (tk_recode, for u8.c's tocyr).

   A key goes through tk_key (ops.c): u8_key here, and for a character
   u8.c's u8_put (the document's byte: its set's, a slot, the document
   made Cyrillic when its slots run out). The entry points take u8_n and
   return a count, as u8.c's: a program that keeps this file in a bank
   of its own calls them through TK_KB (Veranda Edit: overlay 5,
   misc.c's call_kb); tk_recode maps no bank itself (it calls buf.s,
   text.c and, through TK_U8, u8_map).

   MIT licence (see LICENSE). */
#include <string.h>
#include <vrcs.h>
#include "tkapp.h"

/* (main RAM: the program's other banks read them; initialised, see u8.c) */
#pragma data-name (push, "DATA")
unsigned char tk_kbd = 0;               /* the layout: 0 Latin, 1 Russian, 2 Ukrainian */
unsigned char u8_cp[4] = { 0, 0, 0, 0 };    /* a character (plane, high, low byte; its glyph's place) */
#pragma data-name (pop)

static unsigned char cpl, chi, clo, cst, cn, c1, dlg, i, c;
static char cbuf[20];
/* the ROM's charsets (found once: g_done) */
static unsigned char g_done;
static const unsigned char *g_cyr, *g_ansi, *g_kat, *g_l10;

/*---------------------------------------------------------------
  (V835, V900) the glyphs, from the X16 ROM's charsets
 ---------------------------------------------------------------*/
/* a character with no glyph in the ROM */
static const unsigned char box[8] = { 0x00, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x00 };
/* how the ROM's sets are found (bank 6): ISO-8859-5's upper half by its
   $A2 (Ђ), JIS X 0201's by its $B1 (katakana A), CP437 by its smiley */
static const unsigned char sig_cyr[8] = { 0x7E, 0x30, 0x30, 0x3E, 0x33, 0x33, 0x33, 0x06 };
static const unsigned char sig_kat[8] = { 0x7F, 0x01, 0x12, 0x14, 0x10, 0x20, 0x40, 0x00 };
static const unsigned char sig_ansi[8] = { 0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E };
/* (V1290) ISO-8859-16's upper half by its $A1 (A ogonek), as font_l10 */
static const unsigned char sig_l10[8] = { 0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x0C, 0x06 };
/* Latin-1's characters that ISO-8859-15 has not (the ROM's ISO set) */
static const char iso15[] = "\xA4\xA6\xA8\xB4\xB8\xBC\xBD\xBE";
/* CP437's characters 1-31 and 127-255, then the X16's JIS X 0201 set's
   $E2-$FF (0: an emoji past U+FFFF) */
static const unsigned int cpx[190] = {
    0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C, 0x25BA,
    0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC, 0x2302,
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
    0x2639, 0x2665, 0x2666, 0x2663, 0x2660, 0, 0, 0, 0x5927, 0x4E2D, 0x5C0F, 0x767E, 0x5343, 0x4E07,
    0x266A, 0x571F, 0x91D1, 0x6728, 0x6C34, 0x706B, 0x6708, 0x65E5, 0x6642, 0x5206, 0x79D2, 0x5E74,
    0x5186, 0x4EBA, 0x751F, 0x3012
};

/* ROM bank 6 (the charsets) mapped at $C000, and back; it has no
   interrupt vectors */
#ifndef TK_ROMBANK
#define TK_ROMBANK (*(volatile unsigned char *)1)   /* (tests/u8_test.c: a variable) */
#endif
static unsigned char rb;

static void rom_on(void)
{
    asm("sei");
    rb = TK_ROMBANK;
    TK_ROMBANK = 6;
}

static void rom_off(void)
{
    TK_ROMBANK = rb;
    asm("cli");
}

/* (ROM bank 6 mapped) the sets */
static void rom_find(void)
{
    const unsigned char *a = (void *)0xC000;
    g_cyr = g_ansi = g_kat = g_l10 = 0;
    do {
        if (!g_l10 && *a == 0x18 && !memcmp(a, sig_l10, 8))
            g_l10 = a - 8;
        if (!memcmp(a, sig_cyr, 8))
            g_cyr = a - 0x10;
        if (!memcmp(a, sig_kat, 8))
            g_kat = a - 0x88;
        if (!((unsigned int)a & 0x7FF) && !memcmp(a + 8, sig_ansi, 8))
            g_ansi = a;
    } while ((a += 8) != 0);
    g_done = 1;
}

/* (ROM bank 6 mapped) the glyph of (cpl, chi, clo) */
static const unsigned char *glyph(void)
{
    unsigned int u = chi << 8 | clo;
    unsigned char j;
    if (cpl)
        return box;
    /* (V1290) a character Veranda's set has (a Polish letter in a Cyrillic
       document): its ISO-8859-16 glyph, as a document of that set shows it */
    if (g_l10 && (j = cs_byte(u)) >= 0xA0)
        return g_l10 + (j - 0xA0) * 8;
    if (!chi && clo >= 0xA0 && !strchr(iso15, clo))
        return font_iso + clo * 8;      /* Latin-1: the ROM's ISO-8859-15 set */
    if (g_cyr) {                        /* ISO-8859-5 */
        if (u == 0x2116)
            return g_cyr + 0x50 * 8;
        if (chi == 4 && clo && clo < 0x60 && clo != 0x0D && clo != 0x50 && clo != 0x5D)
            return g_cyr + clo * 8;
    }
    for (j = 0; j < 190 && cpx[j] != u; ++j)
        ;
    if (j < 160 && g_ansi)
        return g_ansi + (j < 31 ? j + 1 : j + 96) * 8;
    if (g_kat) {
        if (j >= 160 && j < 190)
            return g_kat + (j - 160 + 0x42) * 8;
        if (chi == 0xFF && clo >= 0x61 && clo < 0xA0)
            return g_kat + (clo - 0x60) * 8;
    }
    return box;
}

/* (u8.c's) the ROM's glyphs at $81-$9F again: 1 if it has ISO-8859-5's */
unsigned int u8_rom(void)
{
    rom_on();
    if (!g_done)
        rom_find();
    memcpy(TK_FONT + 0x81 * 8, font_iso + 0x81 * 8, 31 * 8);
    rom_off();
    return g_cyr != 0;
}

/* (u8.c's) the glyph of u8_cp[0-2] at u8_cp[3] (U+FFFD a reversed '?') */
unsigned int u8_glyph(void)
{
    unsigned char *d = TK_FONT + u8_cp[3] * 8;
    cpl = u8_cp[0];
    chi = u8_cp[1];
    clo = u8_cp[2];
    if (!cpl && chi == 0xFF && clo == 0xFD) {
        for (i = 0; i < 8; ++i)
            d[i] = ~TK_FONT['?' * 8 + i];
        return 0;
    }
    rom_on();
    memcpy(d, glyph(), 8);
    rom_off();
    return 0;
}

/* (u8.c's) the glyphs at $A0-$FF: the set's (the ROM's ISO-8859-16, or
   tk_cyr ISO-8859-5's) */
unsigned int u8_upper(void)
{
    unsigned char *d = TK_FONT + 0xA0 * 8;
    rom_on();
    if (tk_cyr)
        memcpy(d, g_cyr, 96 * 8);
    else {
        memcpy(d, font_iso + 0xA0 * 8, 96 * 8);
        font_l10(d);
    }
    rom_off();
    return 0;
}



/* (V905) Find's table (gb_ftab): u8_n 1 match case, else the capitals as
   small letters, the set's (ISO-8859-5's: А-Я, Ё-Џ) */
unsigned int u8_ftab(void)
{
    i = 0;
    do {
        c = i;
        if (!u8_n) {
            if (c >= 'A' && c <= 'Z')
                c += 32;
            else if (tk_cyr) {
                if (c >= 0xB0 && c < 0xD0)
                    c += 32;
                else if (c > 0xA0 && c < 0xB0 && c != 0xAD)
                    c += 0x50;
            } else if (c >= 0xC0 && c <= 0xDE && c != 0xD7)
                c += 32;
        }
        gb_ftab[i] = c;
    } while (++i);
    return 0;
}

/*---------------------------------------------------------------
  (V902, V903) the keyboard
 ---------------------------------------------------------------*/
/* the US keys a Cyrillic layout moves: the small letters' keys, then
   shifted keys that are not letters; their characters: $01-$5F, $90,
   $91 the code point's low byte (U+04xx), $80 No (U+2116), $A0 and up
   ASCII + $80 (ЙЦУКЕН, Russian) */
static const char kkeys[] = "qwertyuiop[]asdfghjkl;'zxcvbnm,.`\\/{}:\"<>~|?@#$^&";
static const unsigned char kru[49] = {
    0x39, 0x46, 0x43, 0x3A, 0x35, 0x3D, 0x33, 0x48, 0x49, 0x37, 0x45, 0x4A,
    0x44, 0x4B, 0x32, 0x30, 0x3F, 0x40, 0x3E, 0x3B, 0x34, 0x36, 0x4D,
    0x4F, 0x47, 0x41, 0x3C, 0x38, 0x42, 0x4C, 0x31, 0x4E, 0x51,
    0xDC, 0xAE, 0x25, 0x2A, 0x16, 0x2D, 0x11, 0x2E, 0x01, 0xAF, 0xAC,
    0xA2, 0x80, 0xBB, 0xBA, 0xBF
};
/* Ukrainian: the keys that differ (s і, ] ї, } Ї, ' є, " Є, \ ґ, | Ґ,
   ` and ~ the apostrophe and ~) */
static const unsigned char kua[18] = {
    13, 0x56, 11, 0x57, 36, 0x07, 22, 0x54, 38, 0x04, 33, 0x91, 42, 0x90, 32, 0xA7, 41, 0xFE
};

/* key k in the layout: 0 none */
static unsigned char kmap(unsigned char k)
{
    unsigned char up = 0, j, v;
    const char *s;
    if (k >= 'A' && k <= 'Z') {
        k += 32;
        up = 1;
    }
    if (!k || !(s = strchr(kkeys, k)))
        return 0;
    j = s - kkeys;
    v = kru[j];
    if (tk_kbd == 2)
        for (k = 0; k < sizeof kua; k += 2)
            if (kua[k] == j)
                v = kua[k + 1];
    if (up) {                           /* (a capital) */
        if (v >= 0x30 && v < 0x50)
            v -= 0x20;
        else if (v >= 0x50 && v < 0x60)
            v -= 0x50;
        else if (v == 0x91)
            v = 0x90;
    }
    return v;
}

/* (V903) compose: a letter and an accent, either first: 3 bytes each, the
   small letter, the accent (+$80: U+01xx, else U+00xx), the low byte; a
   capital is the small letter's code point - $20 (U+00xx) or - 1 */
static const unsigned char ctab[] = {
    'a', '`', 0xE0, 'a', '\'', 0xE1, 'a', '^', 0xE2, 'a', '~', 0xE3,
    'a', '"', 0xE4, 'a', '*', 0xE5, 'a', 'o', 0xE5, 'a', 'e', 0xE6,
    'c', ',', 0xE7, 'e', '`', 0xE8, 'e', '\'', 0xE9, 'e', '^', 0xEA,
    'e', '"', 0xEB, 'i', '`', 0xEC, 'i', '\'', 0xED, 'i', '^', 0xEE,
    'i', '"', 0xEF, 'd', 'h', 0xF0, 'n', '~', 0xF1, 'o', '`', 0xF2,
    'o', '\'', 0xF3, 'o', '^', 0xF4, 'o', '~', 0xF5, 'o', '"', 0xF6,
    'o', '/', 0xF8, 'u', '`', 0xF9, 'u', '\'', 0xFA, 'u', '^', 0xFB,
    'u', '"', 0xFC, 'y', '\'', 0xFD, 't', 'h', 0xFE, 'y', '"', 0xFF,
    's', 's', 0xDF, 'a', '-' | 0x80, 0x01, 'a', '(' | 0x80, 0x03, 'a', ';' | 0x80, 0x05,
    'c', '\'' | 0x80, 0x07, 'c', '^' | 0x80, 0x09, 'c', '.' | 0x80, 0x0B, 'c', '<' | 0x80, 0x0D,
    'd', '<' | 0x80, 0x0F, 'd', '-' | 0x80, 0x11, 'd', '/' | 0x80, 0x11, 'e', '-' | 0x80, 0x13,
    'e', '(' | 0x80, 0x15, 'e', '.' | 0x80, 0x17, 'e', ';' | 0x80, 0x19, 'e', '<' | 0x80, 0x1B,
    'g', '^' | 0x80, 0x1D, 'g', '(' | 0x80, 0x1F, 'g', '.' | 0x80, 0x21, 'g', ',' | 0x80, 0x23,
    'h', '^' | 0x80, 0x25, 'h', '-' | 0x80, 0x27, 'h', '/' | 0x80, 0x27, 'i', '~' | 0x80, 0x29,
    'i', '-' | 0x80, 0x2B, 'i', '(' | 0x80, 0x2D, 'i', ';' | 0x80, 0x2F, 'i', '.' | 0x80, 0x31,
    'j', '^' | 0x80, 0x35, 'k', ',' | 0x80, 0x37, 'l', '\'' | 0x80, 0x3A, 'l', ',' | 0x80, 0x3C,
    'l', '<' | 0x80, 0x3E, 'l', '/' | 0x80, 0x42, 'n', '\'' | 0x80, 0x44, 'n', ',' | 0x80, 0x46,
    'n', '<' | 0x80, 0x48, 'o', '-' | 0x80, 0x4D, 'o', '(' | 0x80, 0x4F, 'o', '=' | 0x80, 0x51,
    'o', 'e' | 0x80, 0x53, 'r', '\'' | 0x80, 0x55, 'r', ',' | 0x80, 0x57, 'r', '<' | 0x80, 0x59,
    's', '\'' | 0x80, 0x5B, 's', '^' | 0x80, 0x5D, 's', ',' | 0x80, 0x5F, 's', '<' | 0x80, 0x61,
    't', ',' | 0x80, 0x63, 't', '<' | 0x80, 0x65, 't', '-' | 0x80, 0x67, 't', '/' | 0x80, 0x67,
    'u', '~' | 0x80, 0x69, 'u', '-' | 0x80, 0x6B, 'u', '(' | 0x80, 0x6D, 'u', '*' | 0x80, 0x6F,
    'u', 'o' | 0x80, 0x6F, 'u', '=' | 0x80, 0x71, 'u', ';' | 0x80, 0x73, 'w', '^' | 0x80, 0x75,
    'y', '^' | 0x80, 0x77, 'z', '\'' | 0x80, 0x7A, 'z', '.' | 0x80, 0x7C, 'z', '<' | 0x80, 0x7E
};
/* two characters, either first: the code point (high, low byte) */
static const unsigned char cspec[] = {
    '<', '<', 0x00, 0xAB, '>', '>', 0x00, 0xBB, '-', '-', 0x20, 0x14, '?', '?', 0x00, 0xBF,
    '!', '!', 0x00, 0xA1, 'o', 'o', 0x00, 0xB0, 'e', '=', 0x20, 0xAC, ',', ',', 0x20, 0x1E,
    '`', '`', 0x20, 0x1C, '\'', '\'', 0x20, 0x1D, 'l', '-', 0x00, 0xA3, 'x', 'x', 0x00, 0xD7,
    'c', 'o', 0x00, 0xA9, 'r', 'o', 0x00, 0xAE, 's', 'o', 0x00, 0xA7, '1', '2', 0x00, 0xBD,
    '1', '4', 0x00, 0xBC, '3', '4', 0x00, 0xBE
};

static unsigned char lc(unsigned char x)
{
    return x >= 'A' && x <= 'Z' ? x + 32 : x;
}

/* x and y composed: (cpl, chi, clo); 0: no such character */
static unsigned char look2(unsigned char x, unsigned char y)
{
    const unsigned char *t;
    unsigned char a = lc(x), b = lc(y), up, m;
    for (t = ctab; t < ctab + sizeof ctab; t += 3) {
        m = t[1] & 0x7F;
        if (a == t[0] && b == m)
            up = x != a;
        else if (b == t[0] && a == m)
            up = y != b;
        else
            continue;
        cpl = 0;
        chi = t[1] >> 7;
        clo = t[2];
        if (up) {
            if (chi)
                --clo;
            else if (clo == 0xFF)
                chi = 1, clo = 0x78;    /* (Ÿ) */
            else if (clo != 0xDF)       /* (ß has none) */
                clo -= 0x20;
        }
        return 1;
    }
    for (t = cspec; t < cspec + sizeof cspec; t += 4)
        if ((a == t[0] && b == t[1]) || (a == t[1] && b == t[0])) {
            cpl = 0;
            chi = t[2];
            clo = t[3];
            return 1;
        }
    return 0;
}

static unsigned int say(const char *s)
{
    if (!dlg)
        view_status_msg(s);
    return 0;
}

/* (cpl, chi, clo) typed: for u8.c's u8_put (tk_key) */
static unsigned int put(void)
{
    u8_cp[0] = cpl;
    u8_cp[1] = chi;
    u8_cp[2] = clo;
    return 0x200;
}

/* a key while composing (cst: 1 the first character, 2 the second, 3 the
   code's digits) */
static unsigned int compose(unsigned char k)
{
    unsigned char s = cst;
    cst = 0;
    if (s == 3 && (k == ' ' || k == 13)) {
        if (cn > 11 && cpl <= 0x10 && (cpl || ((chi < 0xD8 || chi >= 0xE0) && (chi || clo >= 0x20))))
            return put();
        goto no;
    }
    if (k == KEY_ESC)
        return say("");
    if (k < 32 || k > 126)
        return k;                       /* (cancelled: the key's own work) */
    cbuf[cn++] = k;
    cbuf[cn] = 0;
    if (s == 1)
        c1 = k, cst = 2;
    else if (s == 2) {
        if ((c1 | 0x20) == 'u' && k == '+')
            cpl = chi = clo = 0, cst = 3;
        else if (look2(c1, k))
            return put();
        else
            goto no;
    } else {
        if (k >= '0' && k <= '9')
            k -= '0';
        else if ((k | 0x20) >= 'a' && (k | 0x20) <= 'f')
            k = (k | 0x20) - 'a' + 10;
        else
            goto no;
        if (cn > 17)
            goto no;
        cpl = cpl << 4 | chi >> 4;
        chi = chi << 4 | clo >> 4;
        clo = clo << 4 | k;
        cst = 3;
    }
    return say(cbuf);
no:
    Beep();
    return say("No such character");
}

/* keyData (keyDataMods) typed; u8_n 1: in Find's field. 0: done here
   (composing, the layout switched); $200: a character to type (u8_cp,
   for u8_put); else the key, for the program */
unsigned int u8_key(void)
{
    unsigned char k = keyData, m = keyDataMods, v;
    dlg = u8_n;
    if (m & 2) {                        /* Ctrl */
        if (k == 11) {                  /* Ctrl+K: the next layout */
            if (++tk_kbd == 3)
                tk_kbd = 0;
            cst = 0;
            bars_dirty |= B_STATUS;
            return 0;
        }
        if (k == 4) {                   /* Ctrl+D: compose */
            strcpy(cbuf, "Compose: ");
            cn = 9;
            cst = 1;
            return say(cbuf);
        }
    }
    if (cst)
        return compose(k);
    if (m & 6)
        return k;                       /* (Ctrl, Alt: shortcuts) */
    if (tk_kbd && (v = kmap(k)) != 0) {
        if (v >= 0xA0)
            return v - 0x80;            /* (ASCII) */
        cpl = 0;
        chi = 4;
        clo = v;
        if (v == 0x80)
            chi = 0x21, clo = 0x16;     /* (No) */
        return put();
    }
    if (tk_cyr && k > 0xA0) {           /* (the set's, as the X16's layout types it) */
        u8_n = cs_uni(k);
        cpl = 0;
        chi = u8_n >> 8;
        clo = u8_n;
        return put();
    }
    return k;
}

/*---------------------------------------------------------------
  (V901) the text made another set's (u8.c's tocyr)
 ---------------------------------------------------------------*/
static unsigned char w;

/* Find's string s through u8_map */
static unsigned char recode_s(char *s)
{
    unsigned char n = strlen(s);
    memcpy(iobuf, s, n);
    u8_n = w ? n : n | 0x8000;
    if (TK_U8(u8_map))
        return 1;
    memcpy(s, iobuf, n);
    return 0;
}

/* the text and Find's strings, a piece at a time through u8_map: first
   looked at (the new set's slots given), then rewritten; 1: they do not
   fit (nothing changed) */
unsigned int tk_recode(void)
{
    static unsigned long a;
    static unsigned int n;
    w = 0;
    do {
        for (a = 0; a < gb_len; a += n) {
            n = gb_len - a > TK_IOBUF ? TK_IOBUF : (unsigned int)(gb_len - a);
            ed_text(a, n, (char *)iobuf);
            u8_n = w ? n : n | 0x8000;
            if (TK_U8(u8_map))
                return 1;
            if (w) {
                tx_delete(a, n);
                tx_insert(a, iobuf, n);
            }
        }
        if (recode_s(tk_what) || recode_s(tk_with))
            return 1;
    } while (!w++);
    return 0;
}
