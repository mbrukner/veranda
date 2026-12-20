/* Veranda Web: HTTP/1.1 on vrnet (main RAM; DECISIONS V340).

   Veranda Update's http.c (V130, V210: a state machine stepped from the
   main loop, redirects, chunked, Content-Length, a connection kept, the
   30 s idle), made general for pages; Update keeps its own, unchanged:
     - hurl is up to 1 KB (URLMAX - 1 bytes; FrogNews' addresses are up
       to 695), its path sent with the bytes a request line cannot carry
       percent-encoded (space, control characters, $7F and up: an
       address as a page wrote it) and its fragment ("#...") left out;
     - the request: GET, Host, User-Agent "VerandaWeb/1.0 (Commander
       X16)", Accept (pages, text, GIF, JPEG, PNG), Accept-Encoding: gzip,
       Connection: keep-alive (always: one connection kept a host, made
       again at once if the server closed it meanwhile);
     - the headers a page needs: the status, Content-Length, Transfer-
       Encoding: chunked, Content-Encoding: gzip (hgzip), Content-Type
       (text/html, text/plain or another: hctype; its charset: hcset),
       Connection: close, Location (into rel: url.c resolves it against
       the address asked, so a relative one works, "read" from
       "read.php" too);
     - 301, 302, 303, 307 and 308 with a Location followed, 6 at most, a
       scheme's change from http to https silently, from https to http
       noted (hdown); any other status is the page (a 404's page too);
     - a chunked answer's trailer read to its empty line, so the
       connection is kept after it as after a Content-Length's;
     - hhead is called when a page's headers have ended (main.c sets the
       page up from them), hsink with each piece of its body.
   https is the modem's TLS (vrnet's net_tls, Zimodem's ATCS; the
   certificate checked by Veranda Zimodem 1.1 and later, not by stock
   Zimodem or Veranda Zimodem 1.0: V890), as the other programs do.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include "web.h"

unsigned int hstatus;
unsigned long hlen, hrx;
unsigned char hredir, hchunked, hgzip, htls, hdown, hctype, hreused;
char hcset[24];
signed char hnet;
unsigned char __fastcall__ (*hsink)(const unsigned char *b, unsigned int n);
unsigned char (*hhead)(void);
char host[HOSTMAX];

#define T_IDLE 1800             /* frames with nothing coming (30 s) */
#define REDIR_MAX 6

enum { HS_IDLE, HS_WAIT, HS_SEND, HS_HEAD, HS_BODY, HS_CSIZE, HS_CDATA, HS_CEND, HS_CTRAIL, HS_DONE };
static unsigned char hs, hres;
static signed char sk = -1;
static unsigned int tlast;
unsigned int hport;
static char portstr[7];
static unsigned int pathat;     /* the path's start in hurl */
static signed char ksk = -1;    /* the connection kept */
static unsigned char same;      /*   (V636) this request's host, port and TLS are its */
static unsigned char hclose;

static const char *pp;
static unsigned char pi;
static unsigned char wn, wp;        /* (wb's bytes, those written) */
static const char r_get[] = "GET ";
static const char r_ver[] = " HTTP/1.1\r\nHost: ";
static const char r_tail[] = "\r\nUser-Agent: VerandaWeb/1.0 (Commander X16)\r\n"
                             "Accept: text/html, text/plain, image/gif, image/jpeg, image/png\r\n"
                             "Accept-Encoding: ";
static const char r_end[] = "\r\nConnection: keep-alive\r\n\r\n";

static char hl[64];             /* a header line, lower case (what does not fit is dropped) */
#define wb hl                           /* (the request bytes: hl is not read while it goes) */
static unsigned char hln, firstline, loc, locsp;
static unsigned int locn;
static unsigned char hasloc;
static unsigned long left;
static unsigned char cdig;
static unsigned char rb[256];

static void __fastcall__ fin(unsigned char e)
{
    if (sk >= 0) {
        if (e == H_OK && !hclose && (hchunked || hlen != 0xFFFFFFFFUL)) {
            ksk = sk;           /* (kept for the next request) */
        } else
            net_close(sk);
    }
    sk = -1;
    hs = HS_DONE;
    hres = e;
}

static unsigned char __fastcall__ lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* hurl's scheme, host and port (hport): 0 if bad. (V636) same: they are
   those host, hport and htls had (the kept connection's, if there is
   one: the host compared as it is written over, not a 16-bit hash, where
   en.m. and pl.m.wikipedia.org were one) */
static unsigned char parse(void)
{
    char *p = hurl, *h;
    unsigned char n, c;
    unsigned int v, o = hport;
    unsigned char was = htls;
    same = 1;
    if (!memcmp(p, "https://", 8)) {
        htls = 1;
        hport = 443;
        p += 8;
    } else if (!memcmp(p, "http://", 7)) {
        htls = 0;
        hport = 80;
        p += 7;
    } else
        goto bad;
    if (hredir && was && !htls)
        hdown = 1;
    h = host;
    for (n = 0; *p && *p != '/' && *p != ':' && *p != '?' && *p != '#'; ++p) {
        if (n == 61)
            goto bad;
        c = lower(*p);
        if (*h != c)
            same = 0;
        *h++ = c;
        ++n;
    }
    if (*h)
        same = 0;
    *h = 0;
    if (!n)
        goto bad;
    if (*p == ':') {
        for (v = 0, ++p; *p >= '0' && *p <= '9'; ++p)
            v = v * 10 + (*p - '0');
        if (!v)
            goto bad;
        hport = v;
    }
    pathat = p - hurl;
    if (hport != o || htls != was)
        same = 0;
    portstr[0] = 0;
    if (hport != (htls ? 443 : 80)) {
        portstr[0] = ':';
        unum(portstr + 1, hport);
    }
    return 1;
bad:
    same = 0;                   /* (host may be half written over: not the kept one's) */
    return 0;
}

static void open_(void)
{
    hs = HS_WAIT;
    hstatus = 0;
    hlen = 0xFFFFFFFFUL;
    hchunked = hgzip = 0;
    hctype = HT_OTHER;
    hcset[0] = 0;
    hln = 0;
    firstline = 1;
    loc = hasloc = hclose = hreused = 0;
    tlast = ser_now();
    if (!net_on || net_state() == NET_FAULT)
        net_restart();
    if (!net_on)
        fin(H_ENOCARD);
}

/* this request's connection: the kept one if it is to the same host and
   has nothing more to read, else a new one */
static void go(void)
{
    open_();
    if (ksk >= 0) {
        if (same && hs == HS_WAIT && net_sock(ksk) == NET_OPEN && !net_avail(ksk)) {
            sk = ksk;
            hreused = 1;
            hs = HS_SEND;
            pi = wn = wp = 0;
            pp = "";
        } else
            net_close(ksk);
        ksk = -1;
    }
}

void http_get(void)
{
    hredir = hdown = 0;
    hnet = 0;
    hrx = 0;
    if (!parse()) {
        hs = HS_DONE;
        hres = H_EURL;
        return;
    }
    go();
}

void http_cancel(void)
{
    if (hs != HS_IDLE && hs != HS_DONE)
        fin(H_ECANCEL);
    hs = HS_IDLE;
    if (ksk >= 0)
        net_close(ksk);
    ksk = -1;
}

/* the next part of the request; 0 at its end */
static const char *part(void)
{
    switch (pi++) {
    case 0: return r_get;
    case 1: return hurl[pathat] == '/' ? hurl + pathat : "/";
    case 2: return hurl[pathat] == '/' || !hurl[pathat] ? "" : hurl + pathat;   /* ("?q" or "#f" after the host) */
    case 3: return r_ver;
    case 4: return host;
    case 5: return portstr;
    case 6: return r_tail;
    case 7: return fdl || fpic ? "identity" : "gzip";   /* (a download as it is, V377; a picture, V390) */
    case 8: return r_end;
    }
    return 0;
}

static const char hexd[] = "0123456789ABCDEF";

/* the request written as vrnet takes it, through wb; the path's bytes
   that a request line cannot carry percent-encoded, its fragment left out */
static void push(void)
{
    int k;
    unsigned char c, path;
    while (hs == HS_SEND) {
        if (wp < wn) {
            k = net_write(sk, wb + wp, wn - wp);
            if (k <= 0)
                return;
            wp += k;
            continue;
        }
        wn = wp = 0;
        if (!*pp) {
            pp = part();
            if (!pp) {
                hs = HS_HEAD;
                return;
            }
            continue;
        }
        path = pi == 2 || pi == 3;
        while (*pp && wn < sizeof wb - 3) {
            c = *pp;
            if (path && c == '#') {
                pp = "";                /* (the fragment: not sent) */
                break;
            }
            ++pp;
            if (path && (c <= ' ' || c >= 0x7F)) {
                wb[wn++] = '%';
                wb[wn++] = hexd[c >> 4];
                wb[wn++] = hexd[c & 15];
            } else
                wb[wn++] = c;
        }
    }
}

/* a header line has ended (in hl, lower case) */
static void header(void)
{
    char *p, *e;
    hl[hln] = 0;
    if (firstline) {
        firstline = 0;
        if (memcmp(hl, "http/1.", 7) || hln < 12) {
            fin(H_EHDR);
            return;
        }
        hstatus = (hl[9] - '0') * 100 + (hl[10] - '0') * 10 + (hl[11] - '0');
        return;
    }
    if (!memcmp(hl, "content-length:", 15)) {
        for (p = hl + 15; *p == ' '; ++p)
            ;
        for (hlen = 0; *p >= '0' && *p <= '9'; ++p)
            hlen = hlen * 10 + (*p - '0');
    } else if (!memcmp(hl, "transfer-encoding:", 18) && strstr(hl + 18, "chunked"))
        hchunked = 1;
    else if (!memcmp(hl, "content-encoding:", 17) && strstr(hl + 17, "gzip"))
        hgzip = 1;
    else if (!memcmp(hl, "connection:", 11) && strstr(hl + 11, "close"))
        hclose = 1;
    else if (!memcmp(hl, "content-type:", 13)) {
        for (p = hl + 13; *p == ' '; ++p)
            ;
        hctype = !memcmp(p, "text/html", 9) || !memcmp(p, "application/xhtml", 17) ? HT_HTML
            : !memcmp(p, "text/plain", 10) ? HT_TEXT : HT_OTHER;
        p = strstr(p, "charset=");
        if (p) {
            for (p += 8; *p == ' ' || *p == '"'; ++p)
                ;
            for (e = hcset; *p && *p != ';' && *p != ' ' && *p != '"' && e < hcset + sizeof hcset - 1; )
                *e++ = *p++;
            *e = 0;
        }
    }
}

/* the headers have ended */
static void headers_end(void)
{
    if ((hstatus == 301 || hstatus == 302 || hstatus == 303 || hstatus == 307 || hstatus == 308) && hasloc) {
        if (sk >= 0)
            net_close(sk);
        sk = -1;
        if (++hredir > REDIR_MAX) {
            fin(H_EREDIR);
            return;
        }
        u_redirect();           /* (rel against hurl, into hurl) */
        if (u_ret != U_HTTP || !parse()) {
            fin(H_EURL);
            return;
        }
        go();
        return;
    }
    if (hhead && !hhead()) {
        fin(H_ETYPE);           /* (not a page: main.c says so) */
        return;
    }
    if (hchunked) {
        hs = HS_CSIZE;
        left = 0;
        cdig = 0;
        return;
    }
    hs = HS_BODY;
    left = hlen;
    if (!left)
        fin(H_OK);
}

static unsigned char __fastcall__ give(const unsigned char *b, unsigned int n)
{
    if (!n)
        return 1;
    hrx += n;
    if (!hsink(b, n)) {
        fin(H_ELOCAL);
        return 0;
    }
    return 1;
}

static unsigned char __fastcall__ hexv(unsigned char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c = lower(c);
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return 0xFF;
}

/* n received bytes in rb */
static void feed(unsigned int n)
{
    unsigned int i = 0, k;
    unsigned char c, v;
    while (i < n && hs != HS_DONE && hs != HS_WAIT) {
        switch (hs) {
        case HS_HEAD:
            c = rb[i++];
            if (c == '\n') {
                if (loc) {
                    while (locn && rel[locn - 1] == ' ')
                        --locn;
                    rel[locn] = 0;
                    loc = 0;
                    hasloc = locn > 0;
                    hln = 0;
                    if (hasloc && hstatus >= 300 && hstatus < 400)
                        headers_end();  /* (the redirect at once: V210) */
                    break;
                }
                if (!hln) {
                    headers_end();
                    break;
                }
                header();
                hln = 0;
                break;
            }
            if (c == '\r')
                break;
            if (loc) {
                if (locsp && c == ' ')
                    break;
                locsp = 0;
                if (locn >= URLMAX - 1) {
                    fin(H_EURL);
                    break;
                }
                rel[locn++] = c;
                break;
            }
            if (hln < sizeof hl - 1)
                hl[hln++] = lower(c);
            if (hln == 9 && !firstline && !memcmp(hl, "location:", 9)) {
                loc = locsp = 1;
                locn = 0;
            }
            break;
        case HS_BODY:
            k = n - i;
            if (hlen != 0xFFFFFFFFUL && k > left)
                k = (unsigned int)left;
            if (!give(rb + i, k))
                return;
            i += k;
            if (hlen != 0xFFFFFFFFUL) {
                left -= k;
                if (!left)
                    fin(H_OK);
            }
            break;
        case HS_CSIZE:
            c = rb[i++];
            if (c == '\n') {
                if (!cdig)
                    break;              /* (a blank line: tolerated) */
                if (!left) {
                    hs = HS_CTRAIL;     /* the last chunk: its trailer to the empty line */
                    hln = 0;
                    break;
                }
                hs = HS_CDATA;
                break;
            }
            if (cdig == 0xFF || c == '\r')
                break;
            v = hexv(c);
            if (v == 0xFF) {
                if (cdig)
                    cdig = 0xFF;        /* (";extension") */
                else if (c != ' ') {
                    fin(H_EHDR);
                    return;
                }
                break;
            }
            if (left >= 0x08000000UL) {
                fin(H_EHDR);
                return;
            }
            left = left << 4 | v;
            ++cdig;
            break;
        case HS_CDATA:
            k = n - i;
            if (k > left)
                k = (unsigned int)left;
            if (!give(rb + i, k))
                return;
            i += k;
            left -= k;
            if (!left) {
                hs = HS_CEND;
                cdig = 0;
            }
            break;
        case HS_CEND:
            c = rb[i++];
            if (c == '\n') {
                hs = HS_CSIZE;
                left = 0;
                cdig = 0;
            }
            break;
        case HS_CTRAIL:
            c = rb[i++];
            if (c == '\n') {
                if (!hln)
                    fin(H_OK);
                hln = 0;
            } else if (c != '\r')
                hln = 1;
            break;
        }
    }
}

unsigned char http_poll(void)
{
    unsigned char d;
    int n;
    net_poll();
    switch (hs) {
    case HS_IDLE:
        return H_RUN;
    case HS_DONE:
        hs = HS_IDLE;
        return hres;
    case HS_WAIT:
        d = net_state();
        if (d == NET_FAULT)
            fin(H_EMODEM);
        else if (d == NET_READY) {
            net_tls = htls;
            sk = net_open(host, hport);
            net_tls = 0;
            if (sk < 0) {
                hnet = sk;
                sk = -1;
                fin(H_ECONN);
            } else {
                hs = HS_SEND;
                pi = wn = wp = 0;
                pp = "";
                tlast = ser_now();
            }
        } else if (ser_now() - tlast > T_IDLE)
            fin(H_EMODEM);
        return H_RUN;
    }
    d = net_sock(sk);
    if (hreused && firstline && (d >= NET_CLOSING || d == NET_FREE) && !net_avail(sk)) {
        net_close(sk);          /* (the kept connection closed meanwhile: a new one) */
        sk = -1;
        open_();
        return H_RUN;
    }
    if (d == NET_FAILED || d == NET_FREE) {
        hnet = net_sockerr(sk);
        fin(hs == HS_SEND || (hs == HS_HEAD && firstline && !hln) ? H_ECONN : H_EDROP);  /* (V466: nothing came: no connection) */
        return H_RUN;
    }
    if (hs == HS_SEND)
        push();
    if (d == NET_OPENING || d == NET_DIAL) {
        tlast = ser_now();
        return H_RUN;
    }
    if (hs == HS_SEND) {
        if (d >= NET_CLOSING) {
            hnet = NET_ECLOSED; /* (V637: closed before the request was out: at once, not after 30 s) */
            fin(H_ECONN);
        } else if (ser_now() - tlast > T_IDLE)
            fin(H_ETIMEOUT);
        return H_RUN;
    }
    n = net_read(sk, rb, sizeof rb);
    if (n > 0) {
        tlast = ser_now();
        feed(n);
    } else if (n == NET_ECLOSED) {
        if (hs == HS_BODY && hlen == 0xFFFFFFFFUL)
            fin(H_OK);                  /* (no length: the close ends it) */
        else
            fin(hs == HS_HEAD && firstline ? H_ECONN : H_EDROP);
    } else if (n < 0) {
        hnet = n;
        fin(H_EDROP);
    } else if (ser_now() - tlast > T_IDLE)
        fin(H_ETIMEOUT);
    return H_RUN;
}
