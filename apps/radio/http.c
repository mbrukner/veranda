/*
 * http.c -- Veranda Radio's overlay 3: HTTP/1.0 through vrnet (a ZSM or
 * MIDI file, a station's list; https by the modem's ATCS) and the
 * firmware's question (AT+VCHIP"?:0"). Called from overlay 2 (net.c)
 * through main.c's far2(); what it calls there goes through far2() too.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include "../sysui/sysui.h"
#include "net.h"

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVERLAY3")

/* net.c's (main RAM) */
extern signed char sock;
extern unsigned char sub, sink, hops, hdrn, hdr[32], redir, rs;
extern unsigned int ot, reqp, pathp;
extern unsigned long got, clen;
extern char url[164], slash[2];

static unsigned char lower(unsigned char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static void failed(const char *why)
{
    strncpy(msg, why, sizeof msg - 1);
    far2(net_bank, failed_msg);
}
static void song_started(void) { far2(net_bank, song_started_g); }
static void list_ready(void) { far2(net_bank, list_ready_g); }
static void sock_close(void)
{
    if (sock >= 0) {
        net_close(sock);
        sock = -1;
    }
}

/*---------------------------------------------------------------
  HTTP/1.0 (a ZSM or MIDI file, a station's list)
 ---------------------------------------------------------------*/
extern char host[64];               /* (net.c's: vrnet reads it in main RAM) */
static unsigned int port;

/* url into host, port, the path into req's request; 0 ok */
static unsigned char http_ask(void)
{
    const char *p = url, *h;
    unsigned char i;
    net_tls = 0;
    port = 80;
    if (!strncmp(p, "https://", 8)) {
        p += 8;
        net_tls = 1;
        port = 443;
    } else if (!strncmp(p, "http://", 7))
        p += 7;
    else
        return 1;
    h = p;
    for (i = 0; *p && *p != '/' && *p != ':' && i < sizeof host - 1; ++p)
        host[i++] = *p;
    host[i] = 0;
    if (*p == ':') {
        port = 0;
        for (++p; *p >= '0' && *p <= '9'; ++p)
            port = port * 10 + (*p - '0');
    }
    if (!host[0] || p == h)
        return 1;
    pathp = *p == '/' ? (unsigned int)(p - url) : 0xFFFF;
    strcpy((char *)buf, "GET ");
    rs = 0;
    reqp = 0;
    sock = net_open(host, port);
    return sock < 0;
}

#pragma bss-name ("OVL3BSS")
static unsigned char lline;             /* the head's line so far */
static char hl[100];
static unsigned int hstatus;

void http_start_g(void)
{
    op = OP_HTTP;
    sub = 0;
    got = 0;
    clen = 0;
    lline = 0;
    hstatus = 0;
    redir = 0;
    hdrn = 0;
    ot = eng_ticks;
    if (http_ask())
        failed("Cannot connect to the site");
}


/* the body's bytes */
static void body(const unsigned char *p, unsigned int n)
{
    unsigned char k;
    if (sink == SK_MIDI) {
        if (got + n > (unsigned long)mbanks << 13) {
            failed("The MIDI file is too large");
            return;
        }
        bput(mbank, got, p, n);
    } else if (sink == SK_LIST) {
        if (got + n > 0x1DFE)
            n = got >= 0x1DFE ? 0 : (unsigned int)(0x1DFE - got);
        bput(list_bank, got, p, n);
    } else {
        while (hdrn < 16 && n) {            /* a ZSM's header, then its commands */
            hdr[hdrn++] = *p++;
            --n;
            if (hdrn == 16) {
                if (hdr[0] != 'z' || hdr[1] != 'm') {
                    failed("Not a ZSM file");
                    return;
                }
                zrate = hdr[12] ? hdr[12] : 60;
                k = zrate;
                eng_reset();
                st_step = (unsigned int)(((unsigned long)k * 25600UL) / RATE);
            }
        }
        if (n)
            ring_put(p, n);
    }
    got += n;
}

/* the response's head: a line at a time */
static void head_line(void)
{
    unsigned char i;
    if (!hstatus) {
        for (i = 0; hl[i] && hl[i] != ' '; ++i)
            ;
        while (hl[i] == ' ')
            ++i;
        while (hl[i] >= '0' && hl[i] <= '9')
            hstatus = hstatus * 10 + (hl[i++] - '0');
        if (!hstatus)
            hstatus = 1;
        return;
    }
    for (i = 0; hl[i] && hl[i] != ':'; ++i)
        hl[i] = lower(hl[i]);
    if (!hl[i])
        return;
    hl[i++] = 0;
    while (hl[i] == ' ')
        ++i;
    if (!strcmp(hl, "content-length")) {
        clen = 0;
        for (; hl[i] >= '0' && hl[i] <= '9'; ++i)
            clen = clen * 10 + (hl[i] - '0');
    } else if (!strcmp(hl, "location") && hstatus >= 300 && hstatus < 400) {
        redir = 1;                      /* (the request is sent: url is free) */
        if (hl[i] == '/') {
            strcpy(url, net_tls ? "https://" : "http://");
            strcat(url, host);
            if (port != (net_tls ? 443 : 80)) {
                char *q = url + strlen(url);
                *q++ = ':';
                *ui_num(q, port) = 0;
            }
            strncat(url, hl + i, sizeof url - 1 - strlen(url));
        } else
            strncpy(url, hl + i, sizeof url - 1);
    }
}


/* the head read: the body's place made ready (0), or not (1) */
static unsigned char head_done(void)
{
    unsigned char n;
    if (hstatus >= 300 && hstatus < 400 && redir && hops < 4) {
        ++hops;
        sock_close();
        http_start_g();
        return 1;
    }
    if (hstatus != 200) {
        strcpy(msg, "The site answered ");
        ui_num(msg + 18, hstatus);
        failed(msg);
        return 1;
    }
    if (sink == SK_MIDI) {
        n = clen ? (unsigned char)((clen + 8191) >> 13) : 8;
        if (clen > 32UL * 8192) {
            failed("The MIDI file is too large");
            return 1;
        }
        mid_free();
        mbank = BankAlloc(n);
        mbanks = n;
        if (!mbank) {
            failed("Not enough memory for the MIDI file");
            return 1;
        }
    }
    return 0;
}

void http_poll(void)
{
    unsigned char st = net_sock(sock);
    int n;
    unsigned int i, room;
    if (st == NET_FAILED) {
        failed(net_tls ? "Cannot connect to the site (https)" : "Cannot connect to the site");
        return;
    }
    if (st != NET_OPEN && st != NET_EOF)
        return;
    if (rs < 3) {                       /* the request: "GET ", the path, the rest */
        const char *p = rs == 1 ? (pathp == 0xFFFF ? slash : url + pathp) : (const char *)buf;
        unsigned int l = strlen(p);
        n = net_write(sock, p + reqp, l - reqp);
        if (n > 0)
            reqp += n;
        if (reqp >= l) {
            reqp = 0;
            if (++rs == 2) {
                strcpy((char *)buf, " HTTP/1.0\r\nHost: ");
                strcat((char *)buf, host);
                strcat((char *)buf, "\r\nUser-Agent: VerandaRadio/1.1 (Commander X16)\r\nConnection: close\r\n\r\n");
            }
        }
        return;
    }
    room = sizeof buf;
    if (sub == 1 && sink == SK_ZSM) {
        room = ring_room();
        if (room > sizeof buf)
            room = sizeof buf;
        if (room < 64)
            return;
    }
    n = net_read(sock, buf, room);
    if (n == NET_ECLOSED) {
        sock_close();
        op = OP_NONE;
        if (sub == 0) {
            failed("The site sent nothing");
            return;
        }
        if (sink == SK_MIDI) {
            if (midi_go()) {
                failed("Not a MIDI file it can play");
                return;
            }
            song_started();
        } else if (sink == SK_LIST)
            list_ready();
        else
            rb_eof = 1;
        return;
    }
    if (n < 0) {
        failed("The connection broke");
        return;
    }
    for (i = 0; sub == 0 && i < (unsigned int)n; ++i) {
        unsigned char c = buf[i];
        if (c == '\n') {
            hl[lline] = 0;
            if (!lline) {
                if (head_done())
                    return;
                sub = 1;
            } else
                head_line();
            lline = 0;
        } else if (c != '\r' && lline < sizeof hl - 1)
            hl[lline++] = c;
    }
    if (sub == 1 && i < (unsigned int)n) {
        body(buf + i, n - i);
        if (sink == SK_ZSM && op == OP_HTTP && rstate == R_TUNING && hdrn == 16)
            song_started();
    }
}

/*---------------------------------------------------------------
  the firmware: AT+VCHIP (veranda-zimodem's VCHIP.md)
 ---------------------------------------------------------------*/
void fw_ask(void)
{
    strcpy((char *)buf, "+VCHIP\"?");      /* (in main RAM: vrnet copies it from there) */
    sock = net_opencmd((char *)buf, 0);
    op = OP_FWQ;
    sub = 0;
    ot = eng_ticks;
    if (sock < 0) {
        fw = FW_NONE;
        op = OP_NONE;
    }
}

void fw_poll(void)
{
    unsigned char st = net_sock(sock);
    int n;
    if (st == NET_FAILED || (unsigned int)(eng_ticks - ot) > 1200) {
        sock_close();
        fw = FW_NONE;
        op = OP_NONE;
        LOG("RD FIRMWARE NONE", 0);
        return;
    }
    n = net_read(sock, buf, sizeof buf - 1);
    if (n > 0 && sub + n < sizeof fw_line) {
        memcpy(fw_line + sub, buf, n);
        sub += n;
        fw_line[sub] = 0;
    }
    if (n == NET_ECLOSED) {
        sock_close();
        op = OP_NONE;
        while (sub && (fw_line[sub - 1] == '\n' || fw_line[sub - 1] == '\r'))
            fw_line[--sub] = 0;
        fw = !strncmp(fw_line, "VCHIP ", 6) ? FW_VCHIP : FW_NONE;
        LOG("RD FIRMWARE", fw == FW_VCHIP ? fw_line : "none");
    }
}

