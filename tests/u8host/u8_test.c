/* gate edit (DECISIONS V833-V836): textkit's u8.c on the host, through
   cc65's sim65 (65C02): a file from stdin read as Veranda Edit reads it
   (pieces of 1,023 bytes through u8_in; not UTF-8: again byte by byte),
   then saved as UTF-8 and in the set (pieces as u8_gbn asks; a text read
   byte by byte too, as after File > Encoding), then copied
   whole (u8_cput: the Text Scrap's text) and pasted into a new document
   (u8_pin), which is saved as UTF-8. Lines for tests/check_u8.py, which
   checks them against its model: "ENC e", "DOC <hex>", "UTF8 <hex>",
   "ISO <hex>", "SCRAP <hex>", "PASTE <hex>", "PUTF8 <hex>", and any
   "MSG" and "STATUS". The ROM is not there: every glyph is the box.
   MIT licence (see LICENSE). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

unsigned char iobuf[1024];
unsigned char font[2048];
const unsigned char *font_iso = font;
unsigned long gb_a, gb_n;
unsigned char rombank;

void message(const char *a, const char *b)
{
    printf("MSG %s %s\n", a, b);
}

void view_status_msg(const char *s)
{
    printf("STATUS %s\n", s);
}

#define TK_ROMBANK rombank
#include "../../sdk/lib/textkit/u8.c"

static unsigned char file[12000], doc[12000], scrap[12000], paste[12000];
static unsigned int flen, dlen, slen, plen;

static void hex(const char *what, const unsigned char *p, unsigned int n)
{
    unsigned int i;
    printf("%s ", what);
    for (i = 0; i < n; ++i)
        printf("%02X", p[i]);
    printf("\n");
}

/* the document read: 0 as UTF-8 */
static unsigned char load(unsigned char r)
{
    unsigned int at = 0, n;
    u8_n = r;
    u8_start();
    dlen = 0;
    while (at < flen) {
        n = flen - at > 1023 ? 1023 : flen - at;
        memcpy(iobuf, file + at, n);
        at += n;
        u8_n = n;
        n = u8_in();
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

int main(void)
{
    int r;
    u8_init();
    while ((r = read(0, file + flen, sizeof file - flen)) > 0)
        flen += r;
    if (load(0))
        load(1);
    u8_loaded();
    printf("ENC %u\n", tk_enc);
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
    u8_pgo();
    plen = 0;
    pastes(pin);
    hex("PASTE", paste, plen);
    save(paste, plen, "PUTF8");
    return 0;
}
