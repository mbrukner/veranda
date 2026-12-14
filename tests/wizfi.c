/* Exercise the 65C02 vrnet implementation with a scripted UART.
   sim65 has no bank switching. Reserve $A000-$BFFF for the socket bank
   and keep the two Veranda vectors and the bank register out of code/ZP.
   MIT licence (see LICENSE). */
#include <stdio.h>
#include <assert.h>
#undef EOF
#include <veranda.h>
#include <vr.h>
#include "vrser.h"
#undef intFirstVector
#undef asideVector
static unsigned int intFirstVector, asideVector;
static unsigned char bank;
#define RAMBANK bank
#define WIZFI360
#include "../sdk/lib/vrnet.c"

volatile unsigned char ser_rxbank, ser_fast;
volatile unsigned int ser_oe, ser_lost;
unsigned char ser_asleep;
#include "../apps/term/net.h"
unsigned char tcp, tcp_ev, tcp_raw, tcp_quit, tn_seen;
unsigned char tcp_tx[TCP_TXSZ], tcp_txh, tcp_txt, crow[81], rxbuf[256];
char target[48];
static unsigned char invalid;
void message(const char *a, const char *b) { (void)a; (void)b; ++invalid; }
void status(void) {}
void tn_reset(unsigned char on) { (void)on; }
#include "../apps/term/wiztcp.inc"

static unsigned int now, out_len, in_len;
static unsigned char out[512], buf[1100];
static const unsigned char *in;

unsigned char __fastcall__ BankAlloc(unsigned char n) { assert(n == 2); return 5; }
void __fastcall__ BankFree(unsigned char b) { assert(b == 5); }
void SerIrq(void) {}
void ser_aside(void) {}
unsigned char ser_wake(void) { return 0; }
unsigned int ser_now(void) { return now; }
unsigned char __fastcall__ ser_at(unsigned char lo) { return lo == 0xe0; }
unsigned char __fastcall__ ser_open(unsigned char lo, unsigned int d, unsigned char ier)
{
    assert(lo == 0xe0 && d == 8 && !ier);
    return 0;
}
void ser_stop(void) {}
unsigned char ser_sent(void) { return 1; }
unsigned char ser_txroom(void) { return 255; }
void __fastcall__ ser_byte(unsigned char c) { assert(out_len < sizeof out); out[out_len++] = c; }
unsigned int __fastcall__ ser_get(unsigned char *p, unsigned int n)
{
    if (n > in_len) n = in_len;
    if (n) {
        memcpy(p, in, n);
        in += n;
        in_len -= n;
    }
    return n;
}

static void feed(const char *s)
{
    in = (const unsigned char *)s;
    in_len = strlen(s);
    net_poll();
    assert(!in_len && bank == 9);
}

static void expect(const char *s)
{
    assert(out_len == strlen(s) && !memcmp(out, s, out_len));
    out_len = 0;
}

static void setup(void)
{
    assert(net_start(0, 576) == 0);
    feed("");
    expect("ATE0\r\n");
    feed("ATE0\r\r\nOK\r\n");
    expect("AT+CIPMODE=0\r\n");
    feed("OK\r\n");
    expect("AT+CIPMUX=1\r\n");
    feed("OK\r\n");
    expect("AT+CIPDINFO=0\r\n");
    feed("OK\r\n");
    expect("AT+CIPCLOSE=5\r\n");
    feed("ERROR\r\n");
    assert(net_state() == NET_READY);
}

static unsigned char term_feed(const char *s)
{
    in = (const unsigned char *)s;
    in_len = strlen(s);
    return o_tcp_poll();
}

static void term_test(void)
{
    unsigned char i;
    strcpy(target, "example:65536");
    o_tcp_start(0);
    assert(invalid && !tcp);
    strcpy(target, "example:23");
    o_tcp_start(0);
    term_feed("");
    for (i = 0; i <= W_LAST; ++i) {
        assert(!memcmp(out, wiz_setup[i], strlen(wiz_setup[i])));
        out_len = 0;
        term_feed("OK\r\n");
    }
    expect("AT+CIPSTART=0,\"TCP\",\"example\",23\r\n");
    term_feed("0,CONNECT\r\nOK\r\n");
    assert(tcp == TCP_OPEN && tcp_ev == TEV_OPEN);
    tcp_tx[tcp_txh++] = 'x';
    term_feed("+IPD,0,4:>");
    assert(rxbuf[0] == '>');
    assert(term_feed("abc") == 3 && !memcmp(rxbuf, "abc", 3));
    expect("AT+CIPSEND=0,1\r\n");
    term_feed("OK\r\n>");
    expect("x");
    tcp_quit = 1;
    term_feed("SEND OK\r\n");
    expect("AT+CIPCLOSE=0\r\n");
    term_feed("0,CLOSED\r\nOK\r\n");
    assert(!tcp && tcp_ev == TEV_ENDED);
}

int main(void)
{
    unsigned int i;
    bank = 9;
    assert(net_start(0xa0, 576) == NET_ENOCARD);
    setup();
    assert(net_open("a\rAT", 1) == NET_EBADARG);
    assert(net_open("example.org", 70) == 0);
    net_tls = 1;
    assert(net_open("test.net", 443) == 1);
    net_tls = 0;
    feed("");
    expect("AT+CIPSTART=0,\"TCP\",\"example.org\",70\r\n");
    feed("0,CONNECT\r\nOK\r\n");
    expect("AT+CIPSTART=1,\"SSL\",\"test.net\",443\r\n");
    feed("1,CONNECT\r\nOK\r\n");
    assert(net_sock(0) == NET_OPEN && net_sock(1) == NET_OPEN);
    assert(net_write(0, "a\0b", 3) == 3);
    feed("");
    expect("AT+CIPSEND=0,3\r\n");
    feed("OK\r\n+IP");
    feed("D,1,6:>\r\nabc");
    expect("");
    feed("> ");
    assert(out_len == 3 && !memcmp(out, "a\0b", 3));
    out_len = 0;
    feed("SEND OK\r\n1,CLOSED\r\n");
    assert(net_read(1, buf, 10) == 6 && !memcmp(buf, ">\r\nabc", 6));
    assert(net_read(1, buf, 1) == NET_ECLOSED);
    net_close(1);
    feed("+IPD,0,1100:");
    for (i = 0; i < sizeof buf; ++i) buf[i] = i;
    in = buf;
    in_len = sizeof buf;
    net_poll();
    net_poll();
    assert(net_avail(0) == 1023);
    assert(net_read(0, buf, 512) == 512);
    net_poll();
    assert(net_read(0, buf + 512, 600) == 588);
    for (i = 0; i < sizeof buf; ++i) assert(buf[i] == (unsigned char)i);
    net_close(0);
    feed("");
    expect("AT+CIPCLOSE=0\r\n");
    feed("0,CLOSED\r\nOK\r\n");
    assert(net_sock(0) == NET_FREE);
    assert(net_open("test", 23) == 0);
    feed("");
    expect("AT+CIPSTART=0,\"TCP\",\"test\",23\r\n");
    now += 901;
    feed("");
    assert(net_error() == NET_ETIMEOUT && net_sock(0) == NET_FAILED);
    net_stop();
    setup();
    ++ser_lost;
    feed("");
    assert(net_state() == NET_FAULT && net_error() == NET_EIO);
    net_stop();
    setup();
    feed("+IPD,0,65536:");
    assert(net_state() == NET_FAULT);
    net_stop();
    term_test();
    puts("WizFi360 socket and Term tests passed");
    return 0;
}
