/* A small TCP game layer for FujiNet games on Veranda (fjtcp.h; DECISIONS
   V1240-V1259): COBS frames with a Fletcher-16 sum over vrnet's raw TCP,
   and the receive credit. The code goes where the program's Makefile puts
   it (FujiBarrage: overlay 1, mapped for good); the line buffers stay in
   main RAM, since vrnet's net_read and net_write want their buffers below
   $A000.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include "fjtcp.h"

unsigned char fjt_state;
signed char fjt_err;
unsigned char fjt_frame[FJT_MAXFRAME];
unsigned char fjt_flen;
unsigned char fjt_taken, fjt_reported;
unsigned char fjt_credit_type = 'C';
unsigned char fjt_credit_every = 48;
unsigned int fjt_last_rx, fjt_last_tx;
unsigned long fjt_rx;
unsigned int fjt_frames, fjt_bad, fjt_credits;

static signed char sock = -1;
/* what came: read in chunks; a frame's encoded bytes gathered up to its 0 */
#define CHUNK 64
static unsigned char chunk[CHUNK];
static unsigned char cpos, clen;
#define RAWMAX (2 * FJT_MAXFRAME)
static unsigned char raw[RAWMAX];
static unsigned int rlen;
static unsigned char toolong;
/* what goes: frames queued, a ring of 256 */
static unsigned char txq[256];
static unsigned char txh, txt;

unsigned int __fastcall__ fjt_sum(const unsigned char *p, unsigned int n)
{
    unsigned int s1 = 0, s2 = 0;
    while (n--) {
        s1 += *p++;
        if (s1 >= 255)
            s1 -= 255;
        s2 += s1;
        if (s2 >= 255)
            s2 -= 255;
    }
    return s1 | (s2 << 8);
}

signed char __fastcall__ fjt_open(const char *host, unsigned int port)
{
    signed char s;
    fjt_close();
    cpos = clen = 0;
    rlen = 0;
    toolong = 0;
    txh = txt = 0;
    fjt_taken = fjt_reported = 0;
    fjt_err = 0;
    net_tls = 0;
    s = net_open(host, port);
    if (s < 0) {
        fjt_err = s;
        fjt_state = FJT_ENDED;
        return s;
    }
    sock = s;
    fjt_state = FJT_DIAL;
    fjt_last_rx = fjt_last_tx = ser_now();
    return 0;
}

void fjt_close(void)
{
    if (sock >= 0)
        net_close(sock);
    sock = -1;
    fjt_state = FJT_OFF;
}

static void flush(void)
{
    int n;
    unsigned char k;
    while (txh != txt) {
        k = txh > txt ? txh - txt : 256 - txt;      /* (up to the ring's end) */
        n = net_write(sock, txq + txt, k);
        if (n <= 0)
            return;
        txt += (unsigned char)n;
    }
}

unsigned char __fastcall__ fjt_send(unsigned char type, const unsigned char *p, unsigned char n)
{
    static unsigned char f[FJT_MAXFRAME];
    unsigned int s;
    unsigned char i, code, ci, c, room;
    if (fjt_state != FJT_OPEN && fjt_state != FJT_DIAL)
        return 1;
    f[0] = type;
    memcpy(f + 1, p, n);
    s = fjt_sum(f, n + 1);
    f[n + 1] = (unsigned char)s;
    f[n + 2] = s >> 8;
    n += 3;
    room = txt - txh - 1;
    if (room < n + 2 + n / 254)
        return 1;
    /* COBS: a code byte before each run of non-zero bytes (at most 254) */
    ci = txh++;
    code = 1;
    for (i = 0; i < n; ++i) {
        c = f[i];
        if (c) {
            txq[txh++] = c;
            ++code;
        }
        if (!c || code == 0xFF) {
            txq[ci] = code;
            code = 1;
            ci = txh++;
        }
    }
    txq[ci] = code;
    txq[txh++] = 0;
    fjt_last_tx = ser_now();
    flush();
    return 0;
}

void fjt_credit_now(void)
{
    unsigned char t;
    if (!fjt_credit_type || fjt_taken == fjt_reported)
        return;
    t = fjt_taken;
    if (!fjt_send(fjt_credit_type, &t, 1)) {
        fjt_reported = t;
        ++fjt_credits;
    }
}

/* a frame's encoded bytes (raw, rlen) decoded and checked */
static unsigned char decode(void)
{
    unsigned int i = 0, n = 0;
    unsigned char code, k;
    while (i < rlen) {
        code = raw[i];
        if (!code || i + code > rlen)
            return FJT_BAD;
        for (k = 1; k < code; ++k) {
            if (n >= FJT_MAXFRAME)
                return FJT_BAD;
            fjt_frame[n++] = raw[i + k];
        }
        i += code;
        if (code < 0xFF && i < rlen) {
            if (n >= FJT_MAXFRAME)
                return FJT_BAD;
            fjt_frame[n++] = 0;
        }
    }
    if (n < 3)
        return FJT_BAD;
    n -= 2;
    if (fjt_sum(fjt_frame, n) != (fjt_frame[n] | (fjt_frame[n + 1] << 8)))
        return FJT_BAD;
    fjt_flen = n;
    ++fjt_frames;
    return FJT_FRAME;
}

unsigned char fjt_poll(void)
{
    unsigned char c, r;
    int n;
    unsigned char st;
    if (sock < 0)
        return FJT_NONE;
    st = net_sock(sock);
    if (fjt_state == FJT_DIAL) {
        if (st == NET_OPEN)
            fjt_state = FJT_OPEN;
        else if (st == NET_FAILED) {
            fjt_err = net_sockerr(sock);
            fjt_state = FJT_ENDED;
            return FJT_NONE;
        } else
            return FJT_NONE;
    }
    if (fjt_state != FJT_OPEN)
        return FJT_NONE;
    flush();
    for (;;) {
        if (cpos >= clen) {
            n = net_read(sock, chunk, CHUNK);
            if (n < 0) {
                fjt_err = n;
                fjt_state = FJT_ENDED;
                return FJT_NONE;
            }
            if (!n)
                break;
            clen = n;
            cpos = 0;
            fjt_rx += n;
            fjt_last_rx = ser_now();
        }
        c = chunk[cpos++];
        ++fjt_taken;            /* (every byte the line brings counts) */
        if ((unsigned char)(fjt_taken - fjt_reported) >= fjt_credit_every)
            fjt_credit_now();
        if (c) {
            if (rlen < RAWMAX)
                raw[rlen++] = c;
            else
                toolong = 1;
            continue;
        }
        if (!rlen && !toolong)
            continue;           /* (0s between frames) */
        r = toolong ? FJT_BAD : decode();
        rlen = 0;
        toolong = 0;
        if (r == FJT_BAD)
            ++fjt_bad;
        return r;
    }
    /* a quiet line: what is not reported yet goes after half a second */
    if (fjt_taken != fjt_reported && ser_now() - fjt_last_rx > 30)
        fjt_credit_now();
    return FJT_NONE;
}
