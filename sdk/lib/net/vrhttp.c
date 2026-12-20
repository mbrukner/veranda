/* vrhttp: one HTTP/1.1 GET on vrnet, redirects followed (main RAM;
   DECISIONS V130). In the SDK since V481 (src/net/vrhttp.c, its header
   include/vrhttp.h): Veranda Update's http.c, now shared by Veranda
   Update and Veranda Shop, compiled into a program's main RAM. The
   program gives hurl (char[URLMAX], mapped while http_poll runs: their
   overlay 1's BSS), net_on and net_restart() (the modem started) and
   http_ua (its User-Agent's "Name/version").

   hurl is an absolute address, https:// (the modem's TLS: vrnet's net_tls,
   Zimodem's ATCS; the certificate checked by Veranda Zimodem 1.1 and
   later, not by stock Zimodem or Veranda Zimodem 1.0: V890) or http://, up
   to URLMAX - 1 bytes. A state machine stepped from the main loop
   (http_poll), so nothing waits:
     wait    the modem not ready yet
     send    the request, written as vrnet takes it:
               GET <path> HTTP/1.1, Host, User-Agent, Accept,
               Accept-Encoding: identity (no gzip), Connection: close
     head    the status line and the headers: Content-Length,
             Transfer-Encoding: chunked, Location (up to URLMAX - 1 bytes,
             read straight into hurl: the request has gone)
     body    to hsink: Content-Length's bytes (then done, without waiting
             for the close), chunks (their sizes in hex, the last 0), or
             everything until the server closes
   301, 302, 303, 307 and 308 with a Location: the connection closed and a
   new one opened to the new address, another host or the same (GitHub's
   release download answers 302 with a signed address on
   release-assets.githubusercontent.com or objects.githubusercontent.com),
   at most 6 times. A relative Location keeps the host. (V210) A
   redirect is followed as soon as its Location has come: GitHub's 302
   has 4.7 KB of headers after it (its Content-Security-Policy), which are
   not waited for. 200: the body; 404: H_E404 (a file the release does
   not have); anything else H_ESTATUS. (V210) With hrange, the request
   asks for bytes hr0 to hr1 (Range) and only 206 is the body. (V210)
   With hkeep, it asks for "Connection: keep-alive", and a connection
   whose answer ended with its Content-Length (and no "Connection:
   close") is kept for the next request to the same host, port and TLS
   (the pack's files, one after another: one TLS connection to the asset
   host, not one a file); a kept connection the server has closed
   meanwhile is made again, and the request sent again, at once. A connection that ends before its Content-Length or its
   last chunk: H_EDROP. Nothing for 30 s: H_ETIMEOUT.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include <vrhttp.h>

/* (hurl: the program's; Update's and Shop's overlay 1, mapped when http_poll runs) */
unsigned int hstatus;
unsigned long hlen;
unsigned char hredir, hchunked;
signed char hnet;
unsigned char __fastcall__ (*hsink)(const unsigned char *b, unsigned int n);
unsigned char hrange, hkeep;
unsigned long hr0, hr1;

#define T_IDLE 1800             /* frames with nothing coming (30 s) */
#define REDIR_MAX 6

enum { HS_IDLE, HS_WAIT, HS_SEND, HS_HEAD, HS_BODY, HS_CSIZE, HS_CDATA, HS_CEND, HS_DONE };
static unsigned char hs, hres;
static signed char sk = -1;
static unsigned int tlast;
static unsigned char tls;
static char host[64];
static unsigned int port;
static char portstr[7];
static unsigned int pathat;     /* the path's start in hurl */
static signed char ksk = -1;    /* (V210) the connection kept */
static unsigned char same;      /* (V636) this request's host, port and TLS are the kept one's */
static unsigned char reused, hclose;

/* the request's parts */
static const char *pp;
static unsigned char pi;
static const char r_get[] = "GET ";
static const char r_ver[] = " HTTP/1.1\r\nHost: ";
static const char r_ua[] = "\r\nUser-Agent: ";
static const char r_tail[] = " (Commander X16)\r\nAccept: */*\r\n"
                             "Accept-Encoding: identity\r\nConnection: ";

/* the reply */
static char hl[64];             /* a header line, lower case (what does not fit is dropped) */
static unsigned char hln, firstline, loc, locsp;
static unsigned int locn;
static unsigned char hasloc;
static unsigned long left;      /* a body's or a chunk's bytes still to come */
static unsigned char cdig;      /* a chunk size's digits; 0xFF: past them (an extension) */
static unsigned char rb[256];

/* v in decimal at p; its end. -DHTTP_NUM=f: the program's own f (Veranda
   Update's and Veranda Shop's sysui ui_num: the same code, not twice in
   main RAM) */
#ifdef HTTP_NUM
char *__fastcall__ HTTP_NUM(char *p, unsigned long v);
#define dec HTTP_NUM
#else
static char *__fastcall__ dec(char *p, unsigned long v)
{
    char t[10];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}
#endif

static void __fastcall__ fin(unsigned char e)
{
    if (sk >= 0) {
        if (e == H_OK && hkeep && !hclose && !hchunked && hlen != 0xFFFFFFFFUL) {
            ksk = sk;           /* (V210: kept for the next request) */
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

/* hurl's scheme, host and port (a relative one: those kept): 0 if bad.
   (V636) same: they are those host, port and TLS had (the kept
   connection's, if there is one: the host compared as it is written over,
   not a hash, where raw. and objects.githubusercontent.com were one) */
static unsigned char parse(void)
{
    char *p = hurl, *h;
    unsigned char n, c, t = tls;
    unsigned int v, o = port;
    same = 1;
    if (hurl[0] == '/') {
        pathat = 0;
        return 1;
    }
    if (!memcmp(p, "https://", 8)) {
        tls = 1;
        port = 443;
        p += 8;
    } else if (!memcmp(p, "http://", 7)) {
        tls = 0;
        port = 80;
        p += 7;
    } else
        goto bad;
    h = host;
    for (n = 0; (c = *p) && c != '/' && c != ':' && c != '?'; ++p) {
        if (n == 61)
            goto bad;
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
        port = v;
    }
    pathat = p - hurl;
    if (port != o || tls != t)
        same = 0;
    portstr[0] = 0;
    if (port != (tls ? 443 : 80)) {
        portstr[0] = ':';
        dec(portstr + 1, port);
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
    hchunked = 0;
    hln = 0;
    firstline = 1;
    loc = hasloc = hclose = reused = 0;
    tlast = ser_now();          /* (V286: ser_frames read whole, as vrnet does since V213) */
    if (!net_on || net_state() == NET_FAULT)
        net_restart();
    if (!net_on)
        fin(H_ENOCARD);
}

/* (V210) this request's connection: the kept one if it is to the same
   host and has nothing more to read, else a new one */
static void go(void)
{
    open_();
    if (ksk >= 0) {
        if (hkeep && same && hs == HS_WAIT && net_sock(ksk) == NET_OPEN && !net_avail(ksk)) {
            sk = ksk;
            reused = 1;
            hs = HS_SEND;
            pi = 0;
            pp = "";
        } else
            net_close(ksk);
        ksk = -1;
    }
}

void http_get(void)
{
    hredir = 0;
    hnet = 0;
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
        net_close(ksk);         /* (V210: the kept one too) */
    ksk = -1;
}

/* the next part of the request; 0 at its end */
#pragma static-locals(push, on)       /* (V636: smaller) */
static const char *part(void)
{
    char *p;
    switch (pi++) {
    case 0: return r_get;
    case 1: return hurl[pathat] ? hurl + pathat : "/";
    case 2: return r_ver;
    case 3: return host;
    case 4: return portstr;
    case 5:                     /* (V210; in rb, not read while the request goes) */
        if (!hrange)
            return "";
        p = dec(strcpy((char *)rb, "\r\nRange: bytes=") + 15, hr0);
        *p++ = '-';
        dec(p, hr1);
        return (char *)rb;
    case 6: return r_ua;
    case 7: return http_ua;
    case 8: return r_tail;
    case 9: return hkeep ? "keep-alive\r\n\r\n" : "close\r\n\r\n";
    }
    return 0;
}
#pragma static-locals(pop)

/* the request written as vrnet takes it (through wb: vrnet maps its own
   bank at $A000 while it copies, and hurl is overlay 1's) */
static void push(void)
{
    static char wb[64];
    int k;
    unsigned int n;
    while (hs == HS_SEND) {
        if (!*pp) {
            pp = part();
            if (!pp) {
                hs = HS_HEAD;
                return;
            }
            continue;
        }
        n = strlen(pp);
        if (n > sizeof wb)
            n = sizeof wb;
        memcpy(wb, pp, n);
        k = net_write(sk, wb, n);
        if (k <= 0)
            return;
        pp += k;
    }
}

/* a header line has ended (in hl, lower case to its ':') */
static void header(void)
{
    char *p;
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
    else if (!memcmp(hl, "connection:", 11) && strstr(hl + 11, "close"))
        hclose = 1;             /* (V210: not kept) */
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
        if (!parse()) {
            fin(H_EURL);
            return;
        }
        go();
        return;
    }
    if (hstatus == 404) {
        fin(H_E404);
        return;
    }
    if (hstatus != (hrange ? 206 : 200)) {
        fin(H_ESTATUS);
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

/* body bytes to the sink */
static unsigned char __fastcall__ give(const unsigned char *b, unsigned int n)
{
    if (!n)
        return 1;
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
                    while (locn && hurl[locn - 1] == ' ')
                        --locn;
                    hurl[locn] = 0;
                    loc = 0;
                    hasloc = locn > 0;
                    hln = 0;
                    if (hasloc && hstatus >= 300 && hstatus < 400)
                        headers_end();  /* (V210: the redirect at once) */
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
                hurl[locn++] = c;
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
                    fin(H_OK);          /* the last chunk (its trailer not waited for) */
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
        case HS_CEND:                   /* the CR LF after a chunk's data */
            c = rb[i++];
            if (c == '\n') {
                hs = HS_CSIZE;
                left = 0;
                cdig = 0;
            }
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
            net_tls = tls;
            sk = net_open(host, port);
            net_tls = 0;
            if (sk < 0) {
                hnet = sk;
                sk = -1;
                fin(H_ECONN);
            } else {
                hs = HS_SEND;
                pi = 0;
                pp = "";
                tlast = ser_now();
            }
        } else if (ser_now() - tlast > T_IDLE)
            fin(H_EMODEM);
        return H_RUN;
    }
    d = net_sock(sk);
    if (reused && firstline && (d >= NET_CLOSING || d == NET_FREE) && !net_avail(sk)) {
        net_close(sk);          /* (V210: the kept connection closed meanwhile: a new one) */
        sk = -1;
        open_();
        return H_RUN;
    }
    if (d == NET_FAILED || d == NET_FREE) {
        hnet = net_sockerr(sk);
        fin(hs == HS_SEND ? H_ECONN : H_EDROP);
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
