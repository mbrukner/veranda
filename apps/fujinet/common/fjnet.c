/* The FujiNet Game System on Veranda: the settings, the join file and the
   requests (fj.h; DECISIONS V1000-V1019). One HTTP GET at a time through
   the SDK's vrhttp.c on vrnet, the connection kept between requests to
   the same server (hkeep: one TLS handshake, not one a poll). Polite
   polling: a game polls every 1.5 s (FujiNet's own clients about once a
   second), the lobby on Refresh and every 30 s; after a failure the wait
   doubles, 8 s at most.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <vrnet.h>
#include <vrser.h>
#include <vrhttp.h>

void http_get_o(void);
unsigned char http_poll_o(void);
void http_cancel_o(void);
#include "fj.h"

struct fjcfg fjc;
unsigned char fj_buf[FJ_BUF];
unsigned int fj_len;
unsigned char fj_over, fj_kind, fj_busy, fj_fails;
char fj_base[72];
char fj_table[24];
char hurl[URLMAX];
unsigned char net_on;
unsigned char fj_nocard;
const char http_ua[] = "VerandaGames/1.0";
static unsigned int next_at;

#define CFG VR_DATAPATH "GAMES.CFG"
#define JOIN VR_DATAPATH "GAMES.JN"

static char line[96];
/*---------------------------------------------------------------- overlay 1 */
void fj_bank(void)
{
    LoadOverlay(1, 0);
    appBank = r1L;
    *(volatile unsigned char *)0x00 = r1L;
}


/*---------------------------------------------------------------- vrhttp in overlay 2
   The SDK's vrhttp.c is compiled into overlay 2 (the Makefile: its
   http_get, http_poll and http_cancel renamed *_o); these wrappers map its
   bank and map overlay 1 (appBank) again. What vrhttp calls back (the
   sink, net_restart) and the kernel's aside call are here, in main RAM. */
static unsigned char bank_http;
static unsigned int net_aside;

static void to_http(void)
{
    if (!bank_http) {
        LoadOverlay(2, 0);
        bank_http = r1L;
    }
    *(volatile unsigned char *)0x00 = bank_http;
}

void http_get(void)
{
    to_http();
    http_get_o();
    *(volatile unsigned char *)0x00 = appBank;
}

unsigned char http_poll(void)
{
    unsigned char r;
    to_http();
    r = http_poll_o();
    *(volatile unsigned char *)0x00 = appBank;
    return r;
}

void http_cancel(void)
{
    to_http();
    http_cancel_o();
    *(volatile unsigned char *)0x00 = appBank;
}

static unsigned char __fastcall__ sink(const unsigned char *b, unsigned int n)
{
    if (fj_len + n > FJ_BUF) {
        fj_over = 1;
        n = FJ_BUF - fj_len;
    }
    memcpy(fj_buf + fj_len, b, n);
    fj_len += n;
    return 1;
}

static void aside(void)
{
    if (net_aside)
        ((void (*)(void))net_aside)();
}

void net_restart(void)
{
    signed char e;
    net_stop();
    e = net_start(0, 576);
    net_on = e == NET_OK;
    fj_nocard = e == NET_ENOCARD;
    net_aside = net_on ? asideVector : 0;
    asideVector = VR_FN(aside);
}

/* (V1204) the settings and the join file: overlay 2 (vrhttp's, 4 KB
   spare) through these wrappers, not overlay 1, where Fujitzee had 434
   bytes left and Fujirkle did not fit */
static void cfg_load_o(void);
static unsigned char cfg_save_o(void);
static unsigned char __fastcall__ name_ok_o(char *s);
static unsigned char __fastcall__ join_write_o(const char *url);
static unsigned char __fastcall__ join_read_o(char *url);

void fj_cfg_load(void)
{
    to_http();
    cfg_load_o();
    *(volatile unsigned char *)0x00 = appBank;
}

unsigned char fj_cfg_save(void)
{
    unsigned char r;
    to_http();
    r = cfg_save_o();
    *(volatile unsigned char *)0x00 = appBank;
    return r;
}

unsigned char __fastcall__ fj_name_ok(char *s)
{
    unsigned char r;
    to_http();
    r = name_ok_o(s);
    *(volatile unsigned char *)0x00 = appBank;
    return r;
}

unsigned char __fastcall__ fj_join_write(const char *url)
{
    unsigned char r;
    to_http();
    r = join_write_o(url);
    *(volatile unsigned char *)0x00 = appBank;
    return r;
}

unsigned char fj_join_read(char *url)
{
    unsigned char r;
    to_http();
    r = join_read_o(url);
    *(volatile unsigned char *)0x00 = appBank;
    return r;
}

#pragma code-name ("OVERLAY2")         /* (what calls nothing of overlay 1) */

/*---------------------------------------------------------------- settings */
static void __fastcall__ setv(char *d, unsigned char max, const char *v)
{
    strncpy(d, v, max);
    d[max] = 0;
}

static void cfg_load_o(void)
{
    unsigned char h, c;
    unsigned int n, i;
    unsigned char k = 0;
    memset(&fjc, 0, sizeof fjc);
    h = FOpen(CFG, 'r');
    if (h < 2 || h > 9)
        return;
    n = FRead(h, fj_buf, FJ_BUF - 1);
    FClose(h);
    if (n > FJ_BUF - 1)
        n = 0;
    fj_buf[n] = 10;
    for (i = 0; i <= n; ++i) {
        c = fj_buf[i];
        if (c == 10 || c == 13) {
            line[k] = 0;
            if (!memcmp(line, "name=", 5)) {
                setv(fjc.name, FJ_NAME_MAX, line + 5);
                if (!name_ok_o(fjc.name))
                    fjc.name[0] = 0;
            } else if (!memcmp(line, "lobby=", 6))
                setv(fjc.lobby, sizeof fjc.lobby - 1, line + 6);
            else if (!memcmp(line, "stud=", 5))
                setv(fjc.stud, sizeof fjc.stud - 1, line + 5);
            else if (!memcmp(line, "fujitzee=", 9))
                setv(fjc.tzee, sizeof fjc.tzee - 1, line + 9);
#ifdef FJ_CFGKEY
            else if (!memcmp(line, FJ_CFGKEY, sizeof FJ_CFGKEY - 1))
                setv(fjc.game, sizeof fjc.game - 1, line + sizeof FJ_CFGKEY - 1);
#endif
            k = 0;
        } else if (k < sizeof line - 1)
            line[k++] = c;
    }
}

/* (V1203) the name= line written, every other line of the file kept as
   it was (the servers' lines, the other programs' own: holdem=, ...) */
#define OLD (fj_buf + 600)
static unsigned char cfg_save_o(void)
{
    unsigned char h;
    unsigned int n = 0, i, k;
    char *p = (char *)fj_buf;
    h = FOpen(CFG, 'r');
    if (h >= 2 && h <= 9) {
        n = FRead(h, OLD, FJ_BUF - 600 - 1);
        FClose(h);
        if (n > FJ_BUF - 600 - 1)
            n = 0;
    }
    strcpy(p, "name=");
    strcat(p, fjc.name);
    strcat(p, "\r\n");
    p += strlen(p);
    for (i = 0; i < n; i += k) {
        for (k = 0; i + k < n && OLD[i + k] != 10; ++k)
            ;
        if (i + k < n)
            ++k;                        /* (the line with its end) */
        if (k > 2 && memcmp(OLD + i, "name=", 5)) {
            memmove(p, OLD + i, k);
            p += k;
        }
    }
    h = FOpen(CFG, 'w');
    if (h < 2 || h > 9)
        return 1;
    FWrite(h, fj_buf, p - (char *)fj_buf);
    FClose(h);
    return 0;
}

static unsigned char __fastcall__ name_ok_o(char *s)
{
    unsigned char n, c, i;
    while (*s == ' ')
        memmove(s, s + 1, strlen(s));
    n = strlen(s);
    while (n && s[n - 1] == ' ')
        s[--n] = 0;
    if (!n || n > FJ_NAME_MAX)
        return 0;
    for (i = 0; i < n; ++i) {
        c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' '))
            return 0;
    }
    return 1;
}

/*---------------------------------------------------------------- the join file */
static unsigned char __fastcall__ join_write_o(const char *url)
{
    unsigned char h = FOpen(JOIN, 'w');
    if (h < 2 || h > 9)
        return 1;
    FWrite(h, (void *)url, strlen(url));
    FClose(h);
    return 0;
}

static unsigned char __fastcall__ join_read_o(char *url)
{
    unsigned char h = FOpen(JOIN, 'r');
    unsigned int n;
    if (h < 2 || h > 9)
        return 0;
    n = FRead(h, url, 71);
    FClose(h);
    FDelete(JOIN);
    if (n > 71)
        n = 0;
    url[n] = 0;
    while (n && (unsigned char)url[n - 1] <= ' ')
        url[--n] = 0;
    return n > 8;
}

#pragma code-name ("OVERLAY1")         /* (the rest: overlay 1, as the program's code) */

/*---------------------------------------------------------------- addresses */
unsigned char __fastcall__ fj_split(const char *url)
{
    const char *q = strchr(url, '?'), *t;
    unsigned char n = q ? q - url : strlen(url), k = 0;
    if (n > sizeof fj_base - 2)
        n = sizeof fj_base - 2;
    memcpy(fj_base, url, n);
    fj_base[n] = 0;
    if (n && fj_base[n - 1] != '/' && n > 8 && strchr(fj_base + 8, '/') == 0)
        strcat(fj_base, "/");          /* ("https://host" -> "https://host/") */
    fj_table[0] = 0;
    if (!q)
        return 0;
    t = strstr(q, "table=");
    if (!t)
        return 0;
    for (t += 6; *t && *t != '&' && k < sizeof fj_table - 1; ++t)
        fj_table[k++] = *t;
    fj_table[k] = 0;
    return k > 0;
}

void __fastcall__ fj_arg(const char *k, const char *v)
{
    unsigned char c;
    char *p = hurl + strlen(hurl);
    *p++ = strchr(hurl, '?') ? '&' : '?';
    strcpy(p, k);
    p += strlen(p);
    *p++ = '=';
    while ((c = *v++) != 0 && p < hurl + URLMAX - 4) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_')
            *p++ = c;
        else if (c == ' ')
            *p++ = '+';                 /* (as FujiNet's clients send a name with a space) */
        else {
            *p++ = '%';
            *p++ = "0123456789ABCDEF"[c >> 4];
            *p++ = "0123456789ABCDEF"[c & 15];
        }
    }
    *p = 0;
}

void __fastcall__ fj_url(const char *base, const char *path, unsigned char table, unsigned char player)
{
    strcpy(hurl, base);
    strcat(hurl, path);
    if (table)
        fj_arg("table", fj_table);
    if (player)
        fj_arg("player", fjc.name);
    fj_arg("bin", "1");
}

/*---------------------------------------------------------------- the requests */

void __fastcall__ fj_get(unsigned char kind)
{
    fj_kind = kind;
    fj_len = 0;
    fj_over = 0;
    hsink = sink;
    hkeep = 1;
    fj_busy = 1;
#ifdef FJ_TEST
    t_saynum("FJ AT ", fj_now());       /* (the frame: tests/check_fujinet.py checks the polls' spacing) */
#endif
    FJLOG("FJ GET ", hurl);
    http_get();
}

void fj_tick(void)
{
    unsigned char r;
    if (!fj_busy) {
        if (net_on)
            net_poll();
        return;
    }
    r = http_poll();
    if (r == H_RUN)
        return;
    fj_busy = 0;
    if (r == H_OK && !fj_over)
        fj_fails = 0;
    else if (fj_fails < 200)
        ++fj_fails;
#ifdef FJ_TEST
    {
        static char t[24];
        char *p = fj_num(t, r);
        *p++ = ' ';
        fj_num(p, fj_len);
        t_say2("FJ RES ", t);
    }
#endif
    fj_done(fj_kind, r == H_OK && fj_over ? H_ELOCAL : r);
}

const char *__fastcall__ fj_err(unsigned char res)
{
    switch (res) {
    case H_ENOCARD: return "No Wi-Fi modem card was found: the games need the network.";
    case H_EMODEM:  return "The Wi-Fi modem did not answer.";
    case H_ECONN:   return "Could not connect to the server: is the Wi-Fi on?";
    case H_EDROP:   return "The connection was lost.";
    case H_ETIMEOUT: return "The server did not answer in time.";
    case H_E404:    return "The server does not have that page (404).";
    case H_ESTATUS: return "The server answered with an error.";
    case H_EURL:    return "The server's address is not one this program can use.";
    }
    return "The server's answer could not be read.";
}

unsigned int fj_now(void)
{
    return ser_now();
}

void __fastcall__ fj_wait(unsigned int frames)
{
    if (fj_fails) {
        frames = 120;
        if (fj_fails > 1)
            frames = 240;
        if (fj_fails > 2)
            frames = 480;
    }
    next_at = fj_now() + frames;
}

unsigned char fj_due(void)
{
    return !fj_busy && net_on && (int)(fj_now() - next_at) >= 0;
}

/*---------------------------------------------------------------- the modem */



void fj_net_start(void)
{
    net_restart();
    next_at = fj_now();
}

void __fastcall__ fj_quit(unsigned char leave)
{
    unsigned int t0;
    if (fj_busy)
        http_cancel();
    fj_busy = 0;
    if (leave && net_on && fj_base[0] && fj_table[0] && fjc.name[0]) {
        fj_url(fj_base, "leave", 1, 1);
        FJLOG("FJ LEAVE ", hurl);
        hsink = sink;
        fj_len = 0;
        http_get();
        t0 = fj_now();
        while (http_poll() == H_RUN && fj_now() - t0 < 180)
            ;
    }
    http_cancel();
    net_stop();
#ifdef FJ_TEST
    t_end("FJ");
#endif
    EnterDeskTop();
}

/*---------------------------------------------------------------- records */
void __fastcall__ fj_str(char *d, const unsigned char *s, unsigned char n)
{
    unsigned char c;
    while (n-- && (c = *s++) != 0)
        *d++ = c < ' ' || c > '~' ? '?' : c;
    *d = 0;
}

void __fastcall__ fj_cap(char *s, unsigned char each)
{
    unsigned char first = 1, n;
    char *w, *b;
    for (;;) {
        while (*s == ' ')
            ++s;
        if (!*s)
            return;
        for (w = s; *w && *w != ' ' && *w != '\''; ++w)
            ;
        b = s + (*s >= '0' && *s <= '9');
        n = w - b;
        if ((n == 2 && b[0] == 'a' && b[1] == 'i') || (n == 3 && !memcmp(b, "bot", 3))) {
            for (; b < w; ++b)
                *b -= 32;
        } else if ((first || each) && *s >= 'a' && *s <= 'z')
            *s -= 32;
        first = 0;
        while (*s && *s != ' ')
            ++s;
    }
}

unsigned int __fastcall__ fj_u16(const unsigned char *p)
{
    return p[0] | (unsigned int)p[1] << 8;
}
