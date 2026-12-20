/* Syn-Ack Wire on Veranda: the TCP link and the frames (sw.h; DECISIONS
   V1260-V1279). One raw TCP connection through vrnet (the modem's
   ATC"host:port", as Veranda Chat's and FTP's); no HTTP, so the SDK's
   vrhttp.c is not linked: common/fjnet.c (the settings, the name, the
   join file, the modem) refers to it only for the HTTP games, and the
   stubs below stand in for it.

   The frames (the game's protocol page, section 2): one ASCII letter,
   then a payload whose length the letter gives, or for a, i, l, p and x a
   length byte first. Every frame fits 128 bytes; what comes is gathered
   in acc and taken a whole frame at a time, a frame cut across two reads
   waiting for its rest. What we send (all fixed length, at most 15 bytes)
   waits in a small queue while vrnet's buffer is full.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <vrnet.h>
#include <vrser.h>
#include <vrhttp.h>
#include <theme.h>
#include "../common/fj.h"
#include "sw.h"

/*---------------------------------------------------------------- vrhttp left out (main RAM) */
unsigned char __fastcall__ (*hsink)(const unsigned char *b, unsigned int n);
unsigned char hkeep;
void http_get_o(void)
{
}
unsigned char http_poll_o(void)
{
    return H_EURL;
}
void http_cancel_o(void)
{
}

/*---------------------------------------------------------------- the syndicates (main RAM: both overlays read them)
   The names are the game's own (its theme), in the protocol's id order */
const char *const synname[NSYN] = {
    "Ghost//Modem", "Rat King Cartel", "Holy Daemon", "Iron Vector", "Bratva 404", "Lotus-12 Triad", "Obsidian Ledger"
};
const char synletter[NSYN + 1] = "GRHIBLO";
const unsigned char syncol[NSYN] = { CYAN, ORANGE, PURPLE, HILL, RED, GREEN, YELLOW };

/* a crypto's price for the panel (units of 100 new yen): the hive's size
   in the game's steps (2, 3, 4, 5, 6-10, 11-20, 21-30, 31-40, 41 and up)
   and the syndicate's tier (G and R low, H, I and B mid, L and O high).
   Shown only: what we may buy and for how much is the server's (the B
   prompt's prices) */
unsigned char __fastcall__ price_of(unsigned char syn)
{
    unsigned char s = hsize[syn], b;
    if (s < 2)
        return 0;
    b = s <= 5 ? s : s <= 10 ? 6 : s >= 41 ? 10 : 7 + (s - 11) / 10;
    return b + (syn < 2 ? 0 : syn < 5 ? 1 : 2);
}

/* "Y6,000" (the game's money is new yen; the font has no yen sign) */
char *__fastcall__ yen(char *p, unsigned int v)
{
    unsigned long y = (unsigned long)v * 100;
    unsigned int th = (unsigned int)(y / 1000);
    *p++ = 'Y';
    if (th) {
        p = fj_num(p, th);
        *p++ = ',';
        y %= 1000;
        *p++ = '0' + (unsigned char)(y / 100);
        *p++ = '0';
        *p++ = '0';
        *p = 0;
        return p;
    }
    return fj_num(p, y);
}

unsigned char link;
signed char sw_why;
char sw_host[64];
unsigned int sw_port;
unsigned int sw_rx_at;
static signed char sk = -1;
static unsigned char acc[256];          /* (below $A000: net_read) */
static unsigned int an;
static unsigned char txq[48];
static unsigned char txn;

/* the payload's length of each server type ('a'-'z'): 0xFF a length byte
   follows the letter, 0xFE not a server type */
static const unsigned char plen[26] = {
    0xFF, 0xFE, 0xFE, 0xFE, 1, 1, 0xFE, 6, 0xFF, 0xFE, 3, 0xFF, 3,      /* a-m: a e f h i k l m */
    10, 0xFE, 0xFF, 0xFE, 2, 116, 1, 0, 0xFE, 5, 0xFF, 0xFE, 2          /* n-z: n p r s t u w x z */
};

static void __fastcall__ fail(signed char e)
{
    if (sk >= 0)
        net_close(sk);
    sk = -1;
    sw_why = e;
    link = L_DOWN;
    txn = 0;
    sw_down();
}

void sw_connect(void)
{
    if (sk >= 0)
        net_close(sk);
    sk = -1;
    an = txn = 0;
    sw_why = 0;
    if (!net_on || net_state() == NET_FAULT)
        net_restart();
    link = L_MODEM;
    sw_rx_at = fj_now();
    if (!net_on)
        fail(fj_nocard ? NET_ENOCARD : NET_ENOMODEM);
}

void sw_close(void)
{
    if (sk >= 0)
        net_close(sk);
    sk = -1;
    link = L_OFF;
    txn = 0;
}

void __fastcall__ sw_send(const unsigned char *b, unsigned char n)
{
    if (link != L_UP || txn + n > sizeof txq)
        return;
    memcpy(txq + txn, b, n);
    txn += n;
#ifdef FJ_TEST
    {
        static char t[40];
        unsigned char i, *q = (unsigned char *)t;
        *q++ = b[0];
        for (i = 1; i < n && i < 16; ++i) {
            *q++ = ' ';
            *q++ = "0123456789ABCDEF"[b[i] >> 4];
            *q++ = "0123456789ABCDEF"[b[i] & 15];
        }
        *q = 0;
        t_say2("SW SEND ", t);
    }
#endif
}

static void pump(void)
{
    int k;
    if (!txn)
        return;
    k = net_write(sk, txq, txn);
    if (k <= 0)
        return;
    txn -= k;
    memmove(txq, txq + k, txn);
}

/* every whole frame in acc to the program */
static void frames(void)
{
    unsigned int at = 0, need;
    unsigned char t, l, h;
    while (an - at >= 1) {
        t = acc[at];
        l = t >= 'a' && t <= 'z' ? plen[t - 'a'] : 0xFE;
        if (l == 0xFE) {
            fail(NET_EIO);              /* (out of step: a new connection, as after a drop) */
            return;
        }
        h = 1;
        if (l == 0xFF) {
            if (an - at < 2)
                break;
            l = acc[at + 1];
            h = 2;
        }
        need = h + l;
        if (an - at < need)
            break;
        sw_rx_at = fj_now();
        sw_frame(t, acc + at + h, l);
        if (link != L_UP)
            return;
        at += need;
    }
    an -= at;
    memmove(acc, acc + at, an);
}

void sw_poll(void)
{
    unsigned char d;
    int n;
    if (net_on)
        net_poll();
    switch (link) {
    case L_MODEM:
        d = net_state();
        if (d == NET_FAULT)
            fail(net_error());
        else if (d == NET_READY) {
            sk = net_open(sw_host, sw_port);
            if (sk < 0)
                fail(sk);
            else
                link = L_DIAL;
        }
        return;
    case L_DIAL:
        d = net_sock(sk);
        if (d == NET_FAILED || d == NET_FREE)
            fail(net_sockerr(sk));
        else if (d == NET_OPEN) {
            link = L_UP;
            sw_rx_at = fj_now();
            sw_up();
        }
        return;
    case L_UP:
        pump();
        n = net_read(sk, acc + an, sizeof acc - an);
        if (n > 0) {
            an += n;
            frames();
        } else if (n < 0)
            fail(n);
        return;
    }
}

const char *__fastcall__ sw_errtext(signed char e)
{
    switch (e) {
    case NET_ENOCARD:  return "No Wi-Fi modem card was found: the game needs the network.";
    case NET_ENOMODEM: return "The Wi-Fi modem did not answer.";
    case NET_ERR:      return "Could not connect to the server: is the Wi-Fi on?";
    case NET_ETIMEOUT: return "The server did not answer in time.";
    case NET_ECLOSED:  return "The server closed the connection.";
    case NET_EIO:      return "The server's answer could not be read.";
    }
    return "The connection was lost.";
}
