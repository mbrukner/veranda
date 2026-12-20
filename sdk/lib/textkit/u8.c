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

   (V900-V905) A UTF-8 document that is mostly Cyrillic, or one typed
   with a Cyrillic layout, has ISO-8859-5 as its upper half (tk_cyr: the
   ROM's CHARCYR glyphs at $A0-$FF), so every Russian letter is one byte
   of the document's and the 31 slots stay for the rest; a document of
   the set that runs out of slots for Cyrillic letters is made so
   (tocyr, u8key.c's tk_recode). A character typed (u8key.c's layouts
   and composing) becomes the document's byte here (u8_put).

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
unsigned char tk_cyr = 0;               /* (V900) the upper half ISO-8859-5's */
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
/* (V900) the ROM has ISO-8859-5's glyphs (u8key.c's u8_rom) */
static unsigned char g_cyr;
/* the copy: its slots, what each '?' was, its length and checksum; a paste's */
static unsigned char shtab[3 * NS], sh_ok, sh_any, sh_ns, sa, sb, pa, pb, pm;
static unsigned int sh_n, sh_len, pl_n, p_i;
static unsigned char sh[TK_U8_SH];
/* (V900-V905) a load's choice of set (dec), its second reading (flip: 2
   + the set; 1 read twice), no conversion (nocv), the glyphs at $A0-$FF
   (shown); the keyboard: its layout, the compose state, Find's field
   (dlg); a copy's Cyrillic letters (cyb, sh_ncy); the table before a
   conversion (otab, ons) */
static unsigned char dec, flip, nocv, shown, dlg, sh_ncy, ons;
static unsigned char cyb[12], otab[3 * NS];
static unsigned int na, nb;
static unsigned char *r;
static char msg[48];

/* slot i: (cpl, chi, clo), its glyph into the font (V835: the ROM's,
   u8key.c's u8_glyph) */
static void set(void)
{
    SPL[i] = u8_cp[0] = cpl;
    SHI[i] = u8_cp[1] = chi;
    SLO[i] = u8_cp[2] = clo;
    u8_cp[3] = S0 + i;
    if (cpl)
        big = 1;
    TK_KB(u8_glyph);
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
                if (!flip && g_cyr) {   /* (V901) read again in the other set */
                    flip = 2 | !tk_cyr;
                    u8_bad = 2;
                    return 0;
                }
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

/*---------------------------------------------------------------
  (V900) the document's set: ISO-8859-16 or, tk_cyr, ISO-8859-5
 ---------------------------------------------------------------*/
/* (cpl, chi, clo) as ISO-8859-5's byte; 0: none */
static unsigned char cyrb(void)
{
    if (cpl)
        return 0;
    if (!chi)
        return clo == 0xA0 || clo == 0xAD ? clo : clo == 0xA7 ? 0xFD : 0;
    if (chi == 4)
        return clo && clo < 0x60 && clo != 0x0D && clo != 0x50 && clo != 0x5D ? clo + 0xA0 : 0;
    return chi == 0x21 && clo == 0x16 ? 0xF0 : 0;
}

/* ISO-8859-5's byte c (past $9F): (cpl, chi, clo) */
static void cyru(void)
{
    cpl = 0;
    chi = 4;
    clo = c - 0xA0;
    if (c == 0xA0 || c == 0xAD)
        chi = 0, clo = c;
    else if (c == 0xF0)
        chi = 0x21, clo = 0x16;
    else if (c == 0xFD)
        chi = 0, clo = 0xA7;
}

/* the set's byte c: (cpl, chi, clo) */
static void l10u(void)
{
    unsigned int u = cs_uni(c);
    cpl = 0;
    chi = u >> 8;
    clo = u;
}

/* the document's byte c (past $7F): (cpl, chi, clo) */
static void uni(void)
{
    if (c >= S0 && c < S0 + ns) {
        cpl = SPL[c - S0];
        chi = SHI[c - S0];
        clo = SLO[c - S0];
    } else if (tk_cyr && c >= 0xA0)
        cyru();
    else
        l10u();                         /* ($80-$9F not in the table: C1 controls) */
}

/* (cpl, chi, clo) as the document's byte: its set's, else a slot
   (slot(load)); 0: none */
static unsigned char cbyte(unsigned char load)
{
    unsigned char b;
    if (!cpl && !chi && clo < 0x80)
        return clo;
    b = tk_cyr ? cyrb() : cpl ? 0 : cs_byte(chi << 8 | clo);
    return b ? b : slot(load);
}

static const char *ename(void)
{
    return tk_enc ? "UTF-8" : tk_cyr ? "ISO-8859-5" : "ISO-8859-16";
}

/* the glyphs at $A0-$FF: the set's (the ROM's ISO-8859-16 or ISO-8859-5) */
static void upper(void)
{
    if (shown != tk_cyr) {
        shown = tk_cyr;
        TK_KB(u8_upper);
        bars_dirty |= B_STATUS;
    }
}

/* every slot's glyph again, the set's */
static void glyphs(void)
{
    for (i = 0; i < ns; ++i) {
        cpl = SPL[i];
        chi = SHI[i];
        clo = SLO[i];
        set();
    }
    upper();
}

static unsigned char tocyr(void);

unsigned int u8_init(void)
{
    sh_ok = sh_any = shown = 0;
    return 0;
}

/* a new text: u8_n 1 a file read byte by byte (the table locked); the
   set the keyboard's (V900: a Cyrillic layout, ISO-8859-5) until the
   text says otherwise (u8_in), or the other one read again (flip) */
unsigned int u8_start(void)
{
    raw = lock = u8_n;
    tk_enc = !raw;
    pend = u8_bad = ns = bom = lost = big = nocv = 0;
    first = dec = 1;
    memset(hint, 0xFF, sizeof hint);
    g_cyr = TK_KB(u8_rom);              /* the ROM's glyphs back at $81-$9F */
    if (flip & 2) {
        tk_cyr = flip & 1;
        dec = 0;
        flip = 1;
    } else {
        flip = 0;
        tk_cyr = tk_kbd && g_cyr;
    }
    upper();
    return 0;
}

/* (V900, V902) the first piece past ASCII: Cyrillic if most of its
   characters are (UTF-8: lead bytes $D0 $D1 against the others; a file
   read byte by byte: bytes $B0-$EF, ISO-8859-5's letters, against ASCII
   letters); from p (UTF-8: the first byte past $7F, after a byte-order
   mark) */
static void choose(void)
{
    na = nb = 0;
    for (r = p; r < e; ++r) {
        c = *r;
        if (raw) {
            if (c >= 0xB0 && c < 0xF0)
                ++na;
            else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'z')
                ++nb;
        } else if (c >= 0xC2) {
            if (c == 0xD0 || c == 0xD1)
                ++na;
            else
                ++nb;
        }
    }
    if (na | nb) {
        dec = 0;
        tk_cyr = na > nb && g_cyr;
    }
}

/* iobuf[0 .. u8_n) decoded in place: the bytes left */
unsigned int u8_in(void)
{
    p = o = iobuf;
    e = iobuf + u8_n;
    if (raw) {
        if (dec && iobuf + u8_scan(u8_n) < e)
            choose();
        return u8_n;
    }
    if (first) {                        /* a byte-order mark */
        first = 0;
        if (u8_n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) {
            bom = 1;
            p += 3;
        }
    }
    if (p == iobuf && !pend)
        p = o = iobuf + u8_scan(u8_n);
    if (dec && p < e)
        choose();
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
        *o++ = cbyte(1);
        if (u8_bad)
            return 0;                   /* (V901: the other set) */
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
    upper();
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
    uni();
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
    if (q) {
        strcpy(msg, "Saved; '?' for what ");
        strcat(msg, ename());
        strcat(msg, " lacks");
        view_status_msg(msg);
    } else
        view_status_msg("Saved");
    return 0;
}

/* (File > Encoding: tk_enc changed) */
unsigned int u8_encmsg(void)
{
    strcpy(msg, "Saved as ");
    strcat(msg, ename());
    if (!tk_enc && ns)
        strcat(msg, "; '?' for what it lacks");
    view_status_msg(msg);
    return 0;
}

/*---------------------------------------------------------------
  the Text Scrap (V836)
 ---------------------------------------------------------------*/
/* a copy starts (its pieces follow: u8_cput) */
unsigned int u8_cbeg(void)
{
    sh_ok = ns || tk_cyr;
    sh_any = sa = sb = sh_ncy = 0;
    memset(cyb, 0, sizeof cyb);
    sh_n = sh_len = 0;
    sh_ns = ns;
    memcpy(shtab, tab, sizeof tab);
    return 0;
}

/* a piece of the copy, iobuf[0 .. u8_n): a character of the set as
   the set's byte (V904: ISO-8859-5's too), any other '?' */
unsigned int u8_cput(void)
{
    unsigned char b;
    if (!sh_ok)
        return 0;
    for (p = iobuf, e = iobuf + u8_n; p < e; ++p) {
        c = *p;
        if (c < 32 && c != 9 && c != 10)
            continue;                   /* (not in the scrap) */
        if ((c >= S0 && c < S0 + sh_ns) || (tk_cyr && c >= 0xA0)) {
            b = c;
            uni();
            if ((c = cpl ? 0 : cs_byte(chi << 8 | clo)) == 0) {
                if (b >= 0xA0) {        /* (a Cyrillic letter: its kinds counted) */
                    i = 1 << (b & 7);
                    if (!(cyb[(b - 0xA0) >> 3] & i)) {
                        cyb[(b - 0xA0) >> 3] |= i;
                        ++sh_ncy;
                    }
                } else
                    b -= S0 - 1;
                if (sh_n < TK_U8_SH)
                    sh[sh_n++] = b;     /* (1-31 a slot, $A0-$FF ISO-8859-5's) */
                c = '?';
                sh_any = 1;
            }
            *p = c;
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
    if (pm && sh_ncy && ns + sh_ncy > NS)
        tocyr();                        /* (V901: its Cyrillic letters would not fit) */
    return pm;
}

/* a piece of the paste, iobuf[0 .. u8_n) */
unsigned int u8_pin(void)
{
    for (p = iobuf, e = iobuf + u8_n; p < e; ++p) {
        c = *p;
        if (pm && c == '?') {
            if (p_i < sh_n && (c = sh[p_i++]) != 0) {
                if (c >= 0xA0)
                    cyru();
                else {
                    --c;
                    cpl = shtab[c];
                    chi = shtab[NS + c];
                    clo = shtab[2 * NS + c];
                }
                if ((c = cbyte(0)) != 0)
                    *p = c;
            }
        } else if (c >= 0x80) {
            if (c < 0xA0) {
                if (!lock)
                    *p = '?';
            } else if (tk_cyr) {        /* (V904) the set's byte as ISO-8859-5's, a slot */
                l10u();
                c = cbyte(0);
                *p = c ? c : '?';
            }
        }
    }
    return 0;
}

/*---------------------------------------------------------------
  (V901) a document of the set made ISO-8859-5's
 ---------------------------------------------------------------*/
/* 1: done (the text's bytes, Find's strings and the table the new set's:
   tk_recode, which calls u8_map; undo forgets); 0 not (a text read byte
   by byte, tried before, no Cyrillic in the ROM, its other characters
   more than the slots) */
static unsigned char tocyr(void)
{
    if (tk_cyr || lock || nocv || !g_cyr)
        return 0;
    memcpy(otab, tab, sizeof tab);
    ons = ns;
    tk_cyr = 1;
    ns = 0;
    memset(hint, 0xFF, sizeof hint);
    if (TK_KB(tk_recode)) {
        memcpy(tab, otab, sizeof tab);
        ns = ons;
        tk_cyr = 0;
        nocv = 1;
        memset(hint, 0xFF, sizeof hint);
    } else {
        undo_clear();
        ed_changed_all();
    }
    glyphs();
    return tk_cyr;
}

/* (tk_recode's) iobuf[0 .. u8_n & $7FFF) as the new set's bytes (bit 15:
   only looked at, the new slots given); 1: they do not fit */
unsigned int u8_map(void)
{
    unsigned char b;
    for (p = iobuf, e = iobuf + (u8_n & 0x7FFF); p < e; ++p) {
        if ((c = *p) < 0x80)
            continue;
        if (c >= S0 && c < S0 + ons) {
            cpl = otab[c - S0];
            chi = otab[NS + c - S0];
            clo = otab[2 * NS + c - S0];
        } else if (c >= 0xA0)
            l10u();
        else
            continue;
        if (!(b = cbyte(0)))
            return 1;
        if (!(u8_n & 0x8000))
            *p = b;
    }
    return 0;
}

/* (V902) the character u8key.c gives (u8_cp) typed: into the text
   (tk_type) or, u8_n 1, for Find's field ($100 + the byte); a Cyrillic
   letter the slots have no room for makes the text ISO-8859-5's (tocyr);
   0 none (a beep) */
unsigned int u8_put(void)
{
    unsigned char b, w0, w1, w2;
    dlg = u8_n;
    cpl = w0 = u8_cp[0];
    chi = w1 = u8_cp[1];
    clo = w2 = u8_cp[2];
    if (!(b = cbyte(0)) && !dlg && chi == 4 && clo < 0x60 && tocyr()) {
        cpl = w0;                       /* (tocyr's glyphs used u8_cp) */
        chi = w1;
        clo = w2;
        b = cbyte(0);
    }
    if (!b) {
        Beep();
        if (!dlg)
            view_status_msg(lock ? "Not in this file's character set" : "No room for another kind of character");
        return 0;
    }
    if (dlg)
        return 0x100 | b;
    tk_type(b);
    return 0;
}
