/* textkit (Veranda Edit): UTF-8 files (DECISIONS V143, V833-V836), for
   a program that defines TK_UTF8. The text in the buffer is Veranda's
   set, ISO-8859-16 (V140); bytes $81-$9F, which are no characters of the
   set, are the document's own (V834): each stands for one character the
   set lacks (Å ø, Cyrillic, an emoji ...), kept in a table of 31, so a
   UTF-8 file of any characters opens as UTF-8 and is saved as the same
   bytes. Its glyph (font[], V835) is the X16 ROM's where one of its
   charsets has the character, else a box.

   doc_load (file.c) reads a file as UTF-8 first: each piece read is
   decoded in place (it only shrinks); only a byte sequence that is not
   UTF-8 (a stray or missing continuation byte, an overlong form, a
   surrogate, past U+10FFFF) makes u8_bad, and doc_load reads the file
   again byte by byte (tk_enc 0; the table locked: its bytes $80-$9F are
   the file's own). A 32nd character the set lacks takes the last slot,
   which becomes U+FFFD (shown as a reversed '?'; the 31st character
   there and every one after it are saved as U+FFFD; u8_loaded says so
   once). A byte-order mark is kept aside and written back (not before
   a text left empty: doc_save then calls no u8_out). doc_save asks
   gb_export for at most a third of iobuf (a quarter when a character
   past U+FFFF is in the table) and u8_out encodes it in place from the
   end; saved in the set, a slot's character is written as '?' (u8_saved
   says so).

   The Text Scrap is the set's (V140), so a copy writes '?' for a slot's
   character (V836) and keeps here, in order, what each '?' of the copy
   was, with the copy's length and checksum; a paste whose text has the
   same length and checksum gets the characters back (a slot of this
   document's, the glyph found again); any other $80-$9F pasted becomes
   '?'.

   The entry points take u8_n and return a count: a program that keeps
   this file in a bank of its own calls them through TK_U8 (Veranda Edit:
   overlay 4, misc.c's call_u8); u8_init once before the first u8_start.

   MIT licence (see LICENSE). */
#include <string.h>
#include <vrcs.h>
#include "tkapp.h"

#ifndef TK_U8_SH
#define TK_U8_SH 1024           /* the copy's '?' remembered */
#endif

#define NS   31                 /* the slots: bytes $81-$9F */
#define S0   0x81

/* (main RAM: the program's other banks read them; initialised, since
   cc65 puts a tentative definition in the file's last BSS segment) */
#pragma data-name (push, "DATA")
unsigned char tk_enc = 1;
unsigned char u8_bad = 0;
unsigned int u8_n = 0;
#pragma data-name (pop)

/* the slots' code points: planes, high bytes, low bytes */
static unsigned char tab[3 * NS], ns, hint[32];
#define SPL tab
#define SHI (tab + NS)
#define SLO (tab + 2 * NS)
static unsigned char raw, lock, bom, lost, big, first, q;
/* a code point (cpl, chi, clo), the decoder's */
static unsigned char cpl, chi, clo, pend, k, s0;
static unsigned char i, c, *p, *o, *e;
/* the ROM's charsets (found once: g_done) */
static unsigned char g_done;
static const unsigned char *g_cyr, *g_ansi, *g_kat;
/* the copy: its slots, what each '?' was, its length and checksum; a paste's */
static unsigned char shtab[3 * NS], sh_ok, sh_any, sh_ns, sa, sb, pa, pb, pm;
static unsigned int sh_n, sh_len, pl_n, p_i;
static unsigned char sh[TK_U8_SH];

/* a character with no glyph in the ROM */
static const unsigned char box[8] = { 0x00, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x00 };
/* how the ROM's sets are found (bank 6): ISO-8859-5's upper half by its
   $A2 (Ђ), JIS X 0201's by its $B1 (katakana A), CP437 by its smiley */
static const unsigned char sig_cyr[8] = { 0x7E, 0x30, 0x30, 0x3E, 0x33, 0x33, 0x33, 0x06 };
static const unsigned char sig_kat[8] = { 0x7F, 0x01, 0x12, 0x14, 0x10, 0x20, 0x40, 0x00 };
static const unsigned char sig_ansi[8] = { 0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E };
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
    g_cyr = g_ansi = g_kat = 0;
    do {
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

/* slot i: (cpl, chi, clo), its glyph into the font */
static void set(void)
{
    unsigned char *d = TK_FONT + (S0 + i) * 8, j;
    SPL[i] = cpl;
    SHI[i] = chi;
    SLO[i] = clo;
    if (cpl)
        big = 1;
    if (!cpl && chi == 0xFF && clo == 0xFD) {
        for (j = 0; j < 8; ++j)         /* U+FFFD: a reversed '?' */
            d[j] = ~TK_FONT['?' * 8 + j];
        return;
    }
    rom_on();
    if (!g_done)
        rom_find();
    memcpy(d, glyph(), 8);
    rom_off();
}

/* i: the slot of (cpl, chi, clo), ns if none */
static void look(void)
{
    for (i = 0; i < ns; ++i)
        if (SLO[i] == clo && SHI[i] == chi && SPL[i] == cpl)
            return;
}

/* the slot's byte of (cpl, chi, clo), a character the set lacks; 0: none
   (the table locked or, unless loading, full) */
static unsigned char slot(unsigned char load)
{
    i = hint[clo & 31];
    if (i >= ns || SLO[i] != clo || SHI[i] != chi || SPL[i] != cpl) {
        look();
        if (i == ns) {
            if (lock)
                return 0;
            if (ns == NS) {
                if (!load)
                    return 0;
                lost = 1;               /* (V834) U+FFFD in the last slot */
                cpl = 0;
                chi = 0xFF;
                clo = 0xFD;
                look();
                if (i == ns) {
                    i = NS - 1;
                    set();
                }
            } else {
                ++ns;
                set();
            }
        }
        hint[clo & 31] = i;
    }
    return S0 + i;
}

unsigned int u8_init(void)
{
    sh_ok = sh_any = g_done = 0;
    return 0;
}

/* a new text: u8_n 1 a file read byte by byte (the table locked) */
unsigned int u8_start(void)
{
    raw = lock = u8_n;
    tk_enc = !raw;
    pend = u8_bad = ns = bom = lost = big = 0;
    first = 1;
    memset(hint, 0xFF, sizeof hint);
    rom_on();                           /* the ROM's glyphs back */
    memcpy(TK_FONT + S0 * 8, font_iso + S0 * 8, NS * 8);
    rom_off();
    return 0;
}

/* iobuf[0 .. u8_n) decoded in place: the bytes left */
unsigned int u8_in(void)
{
    if (raw)
        return u8_n;
    p = o = iobuf;
    e = iobuf + u8_n;
    if (first) {                        /* a byte-order mark */
        first = 0;
        if (u8_n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) {
            bom = 1;
            p += 3;
        }
    }
    if (p == iobuf && !pend)
        p = o = iobuf + u8_scan(u8_n);
    while (p < e) {
        c = *p++;
        if (!pend) {
            if (c < 0x80) {
                *o++ = c;
                continue;
            }
            if (c < 0xC2 || c > 0xF4)
                goto bad;
            s0 = c;
            k = 0;
            cpl = chi = 0;
            if (c < 0xE0) {
                pend = 1;
                clo = c & 0x1F;
            } else if (c < 0xF0) {
                pend = 2;
                clo = c & 0x0F;
            } else {
                pend = 3;
                clo = c & 0x07;
            }
            continue;
        }
        if ((c & 0xC0) != 0x80)
            goto bad;
        if (!k++ && ((s0 == 0xE0 && c < 0xA0) || (s0 == 0xED && c >= 0xA0) ||
                     (s0 == 0xF0 && c < 0x90) || (s0 == 0xF4 && c >= 0x90)))
            goto bad;                   /* overlong, a surrogate, past U+10FFFF */
        cpl = (cpl << 6) | (chi >> 2);
        chi = (chi << 6) | (clo >> 2);
        clo = (clo << 6) | (c & 0x3F);
        if (--pend)
            continue;
        c = cpl ? 0 : cs_byte(chi << 8 | clo);
        *o++ = c ? c : slot(1);
    }
    return o - iobuf;
bad:
    u8_bad = 1;
    return 0;
}

/* the file ended: 1 decoded whole (tk_enc set) */
unsigned int u8_end(void)
{
    if (pend)
        u8_bad = 1;
    tk_enc = !raw && !u8_bad;
    return tk_enc;
}

/* (after a load) more characters than the slots: said once */
unsigned int u8_loaded(void)
{
    if (lost)
        message("Over 30 kinds of characters are not in", "Veranda's set: some will save as U+FFFD.");
    return 0;
}

/* gb_n: gb_export's room for u8_out (gb_a 0: a save starts) */
unsigned int u8_gbn(void)
{
    if (!gb_a)
        first = 1, q = 0;
    gb_n = !tk_enc ? TK_IOBUF : big ? (TK_IOBUF - 3) / 4 : (TK_IOBUF - 3) / 3;
    return 0;
}

static unsigned char t[4];

/* byte c (past $7F) as UTF-8 at t: its length */
static unsigned char enc(void)
{
    unsigned int u;
    if (c >= S0 && c < S0 + ns) {
        cpl = SPL[c - S0];
        chi = SHI[c - S0];
        clo = SLO[c - S0];
    } else {
        u = cs_uni(c);                  /* ($80-$9F not in the table: C1 controls) */
        cpl = 0;
        chi = u >> 8;
        clo = u;
    }
    t[3] = t[2] = 0x80;
    t[1] = 0x80 | (clo & 0x3F);
    if (cpl) {
        t[0] = 0xF0 | (cpl >> 2);
        t[1] = 0x80 | ((cpl & 3) << 4) | (chi >> 4);
        t[2] |= ((chi & 15) << 2) | (clo >> 6);
        t[3] |= clo & 0x3F;
        return 4;
    }
    if (chi >= 8) {
        t[0] = 0xE0 | (chi >> 4);
        t[2] = t[1];
        t[1] = 0x80 | ((chi & 15) << 2) | (clo >> 6);
        return 3;
    }
    t[0] = 0xC0 | (chi << 2) | (clo >> 6);
    return 2;
}

/* iobuf[0 .. u8_n) encoded in place: its length */
unsigned int u8_out(void)
{
    unsigned int m;
    unsigned char b = first && bom;
    first = 0;
    e = iobuf + u8_n;
    if (!tk_enc) {                      /* the set: a slot's character '?' */
        if (ns)
            for (p = iobuf; p < e; ++p)
                if (*p >= S0 && *p < S0 + ns) {
                    *p = '?';
                    q = 1;
                }
        return u8_n;
    }
    p = iobuf + u8_scan(u8_n);
    if (p == e && !b)
        return u8_n;
    m = b ? u8_n + 3 : u8_n;
    for (; p < e; ++p)
        if ((c = *p) >= 0x80)
            m += enc() - 1;
    o = iobuf + m;
    while (p > iobuf)
        if ((c = *--p) < 0x80)
            *--o = c;
        else {
            o -= (i = enc());
            memcpy(o, t, i);
        }
    if (b)
        memcpy(iobuf, "\xEF\xBB\xBF", 3);
    return m;
}

unsigned int u8_saved(void)
{
    view_status_msg(q ? "Saved; '?' for what ISO-8859-16 lacks" : "Saved");
    return 0;
}

/* (File > Encoding) */
unsigned int u8_encmsg(void)
{
    view_status_msg(tk_enc ? "Saved as UTF-8" : ns ? "Saved as ISO-8859-16; '?' for what it lacks"
                                                   : "Saved as ISO-8859-16");
    return 0;
}

/*---------------------------------------------------------------
  the Text Scrap (V836)
 ---------------------------------------------------------------*/
/* a copy starts (its pieces follow: u8_cput) */
unsigned int u8_cbeg(void)
{
    sh_ok = ns != 0;
    sh_any = sa = sb = 0;
    sh_n = sh_len = 0;
    sh_ns = ns;
    memcpy(shtab, tab, sizeof tab);
    return 0;
}

/* a piece of the copy, iobuf[0 .. u8_n): a slot's character '?' */
unsigned int u8_cput(void)
{
    if (!sh_ok)
        return 0;
    for (p = iobuf, e = iobuf + u8_n; p < e; ++p) {
        c = *p;
        if (c < 32 && c != 9 && c != 10)
            continue;                   /* (not in the scrap) */
        if (c >= S0 && c < S0 + sh_ns) {
            if (sh_n < TK_U8_SH)
                sh[sh_n++] = c - S0 + 1;
            *p = c = '?';
            sh_any = 1;
        } else if (c == '?' && sh_n < TK_U8_SH)
            sh[sh_n++] = 0;
        sb += (sa += c);
        ++sh_len;
    }
    return 0;
}

/* a paste starts: 1 its text is to be checked first (u8_psum) */
unsigned int u8_pbeg(void)
{
    pa = pb = 0;
    pl_n = 0;
    return sh_ok && sh_any;
}

unsigned int u8_psum(void)
{
    for (p = iobuf, e = iobuf + u8_n; p < e; ++p)
        pb += (pa += *p);
    pl_n += u8_n;
    return 0;
}

/* the paste's text follows (u8_pin): the copy's if it is the same */
unsigned int u8_pgo(void)
{
    pm = sh_ok && sh_any && pa == sa && pb == sb && pl_n == sh_len;
    p_i = 0;
    return pm;
}

/* a piece of the paste, iobuf[0 .. u8_n) */
unsigned int u8_pin(void)
{
    for (p = iobuf, e = iobuf + u8_n; p < e; ++p) {
        c = *p;
        if (pm && c == '?') {
            if (p_i < sh_n && (c = sh[p_i++]) != 0) {
                --c;
                cpl = shtab[c];
                chi = shtab[NS + c];
                clo = shtab[2 * NS + c];
                if ((c = slot(0)) != 0)
                    *p = c;
            }
        } else if (c >= 0x80 && c < 0xA0 && !lock)
            *p = '?';
    }
    return 0;
}
