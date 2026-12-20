/* gate edit (DECISIONS V833-V836): textkit's u8.c on the host, through
   cc65's sim65 (65C02): a file from stdin read as Veranda Edit reads it
   (pieces of 1,023 bytes through u8_in; not UTF-8: again byte by byte),
   then saved as UTF-8 and in the set (pieces as u8_gbn asks; a text read
   byte by byte too, as after File > Encoding), then copied
   whole (u8_cput: the Text Scrap's text) and pasted into a new document
   (u8_pin), which is saved as UTF-8. Lines for tests/check_u8.py, which
   checks them against its model: "ENC e", "DOC <hex>", "UTF8 <hex>",
   "ISO <hex>", "SCRAP <hex>", "PASTE <hex>", "PUTF8 <hex>", and any
   "MSG" and "STATUS". The ROM is not there: every glyph is the box, but
   ISO-8859-5's is found (a signature put at $F010), so a text may be
   Cyrillic (V900); "CYR c" says so. (V902-V905) Input starting with
   "\xff\xfeKEYS": a byte, the layout (tk_kbd); two, the length of a file
   read first (as above); then keys, two bytes each (the code, the
   modifiers: 2 Ctrl, 1 Shift, $80 for Find's field), through u8key.c's
   u8_key and u8.c's u8_put as tk_key passes them, typed at the end of the
   text: "CYR", "DOC", "UTF8" and "FIELD <hex>" (the field's bytes).
   MIT licence (see LICENSE). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

unsigned char iobuf[1024];
unsigned char font[2048];
const unsigned char *font_iso = font;
unsigned long gb_a, gb_n, gb_len;
unsigned char rombank, t_key, t_mods, bars_dirty, gb_ftab[256];
char tk_what[41], tk_with[41];

void Beep(void)
{
}

void __fastcall__ font_l10(unsigned char *dst)
{
    (void)dst;
}

void message(const char *a, const char *b)
{
    printf("MSG %s %s\n", a, b);
}

void view_status_msg(const char *s)
{
    printf("STATUS %s\n", s);
}

#include "../../sdk/lib/textkit/u8.c"

static unsigned char file[10000], doc[10000], scrap[10000], paste[10000], field[64];
static unsigned int flen, dlen, slen, plen, fl;
/* the text tk_recode works on (doc, or paste while pasting) */
static unsigned char *text = doc;
static unsigned int *tlen = &dlen;

/* (V902) a character typed (at the end) */
void __fastcall__ tk_type(unsigned char c)
{
    text[(*tlen)++] = c;
    gb_len = *tlen;
}

/* (u8key.c's tk_recode: the text's pieces, each replaced by as many bytes) */
unsigned char ed_text(unsigned long pos, unsigned int n, char *out)
{
    memcpy(out, text + pos, n);
    return 1;
}

void tx_delete(unsigned long pos, unsigned long n)
{
    (void)pos;
    (void)n;
}

unsigned char tx_insert(unsigned long pos, const void *p, unsigned int n)
{
    memcpy(text + pos, p, n);
    return 0;
}

void undo_clear(void)
{
    printf("UNDO CLEARED\n");
}

void ed_changed_all(void)
{
}

static void hex(const char *what, const unsigned char *p, unsigned int n)
{
    unsigned int i;
    printf("%s ", what);
    for (i = 0; i < n; ++i)
        printf("%02X", p[i]);
    printf("\n");
}

/* the document read: 0 as UTF-8 (u8_bad 2: again, V901) */
static unsigned char load(unsigned char r)
{
    unsigned int at, n;
again:
    at = 0;
    u8_n = r;
    u8_start();
    dlen = 0;
    while (at < flen) {
        n = flen - at > 1023 ? 1023 : flen - at;
        memcpy(iobuf, file + at, n);
        at += n;
        u8_n = n;
        n = u8_in();
        if (u8_bad == 2)
            goto again;
        if (u8_bad)
            return 1;
        memcpy(doc + dlen, iobuf, n);
        dlen += n;
    }
    return !u8_end() && !r;
}

static void save(const unsigned char *t, unsigned int len, const char *what)
{
    unsigned int n;
    printf("%s ", what);
    gb_a = 0;
    for (;;) {
        u8_gbn();
        n = len - gb_a > gb_n ? gb_n : len - gb_a;
        if (!n)
            break;
        memcpy(iobuf, t + gb_a, n);
        gb_a += n;
        u8_n = n;
        n = u8_out();
        for (u8_n = 0; u8_n < n; ++u8_n)
            printf("%02X", iobuf[u8_n]);
    }
    printf("\n");
}

/* (as scrap.c: the bytes kept in a scrap, the pieces through u8_cput) */
static void copy(void)
{
    unsigned int at = 0, n, i;
    unsigned char c;
    u8_cbeg();
    slen = 0;
    while (at < dlen) {
        n = dlen - at > 1024 ? 1024 : dlen - at;
        memcpy(iobuf, doc + at, n);
        at += n;
        u8_n = n;
        u8_cput();
        for (i = 0; i < n; ++i)
            if ((c = iobuf[i]) >= 32 || c == 9 || c == 10)
                scrap[slen++] = c;
    }
}

static void pastes(void (*f)(void))
{
    unsigned int at = 0, n;
    while (at < slen) {
        n = slen - at > 1024 ? 1024 : slen - at;
        memcpy(iobuf, scrap + at, n);
        at += n;
        u8_n = n;
        f();
    }
}

static void pin(void)
{
    u8_pin();
    memcpy(paste + plen, iobuf, u8_n);
    plen += u8_n;
}

static void psum(void)
{
    u8_psum();
}

/* (V902-V905) the keys after the file */
static void keys(const unsigned char *k, unsigned int n)
{
    unsigned int r;
    unsigned char dlg;
    gb_len = dlen;
    for (; n >= 2; n -= 2, k += 2) {
        t_key = k[0];
        t_mods = k[1] & 0x7F;
        dlg = k[1] >> 7;
        u8_n = dlg;                     /* (as ops.c's tk_key) */
        if ((r = u8_key()) == 0x200) {
            u8_n = dlg;
            r = u8_put();
        }
        if (!r)
            continue;
        if (r > 0xFF || (dlg && ((r >= 32 && r < 127) || r >= 160)))
            field[fl++] = r;
        else if (!dlg && r == 13)
            tk_type(10);
        else if (!dlg && ((r >= 32 && r < 127) || r >= 160))
            tk_type(r);
    }
    printf("CYR %u\n", tk_cyr);
    hex("DOC", doc, dlen);
    save(doc, dlen, "UTF8");
    hex("FIELD", field, fl);
}

int main(void)
{
    static const unsigned char sig[8] = { 0x7E, 0x30, 0x30, 0x3E, 0x33, 0x33, 0x33, 0x06 };
    int r;
    unsigned int n;
    memcpy((void *)0xF010, sig, 8);     /* (ISO-8859-5's Ђ: the "ROM" has the set) */
    u8_init();
    while ((r = read(0, file + flen, sizeof file - flen)) > 0)
        flen += r;
    if (flen >= 9 && !memcmp(file, "\xff\xfeKEYS", 6)) {
        tk_kbd = file[6];
        n = file[7] | file[8] << 8;
        memmove(file, file + 9, flen - 9);
        flen -= 9;
        r = flen - n;                   /* (the keys after the file) */
        memmove(paste, file + n, r);
        flen = n;
        if (load(0))
            load(1);
        printf("ENC %u\n", tk_enc);
        keys(paste, r);
        return 0;
    }
    if (load(0))
        load(1);
    u8_loaded();
    printf("ENC %u\n", tk_enc);
    printf("CYR %u\n", tk_cyr);
    hex("DOC", doc, dlen);
    r = tk_enc;
    tk_enc = 1;                         /* (a text read byte by byte too: Ctrl+E) */
    save(doc, dlen, "UTF8");
    tk_enc = 0;
    save(doc, dlen, "ISO");
    tk_enc = r;
    copy();
    hex("SCRAP", scrap, slen);
    u8_n = 0;
    u8_start();                         /* a new document */
    if (u8_pbeg())
        pastes(psum);
    text = paste;                       /* (V901: a conversion's text, empty) */
    tlen = &plen;
    plen = 0;
    gb_len = 0;
    u8_pgo();
    plen = 0;
    pastes(pin);
    hex("PASTE", paste, plen);
    save(paste, plen, "PUTF8");
    return 0;
}
