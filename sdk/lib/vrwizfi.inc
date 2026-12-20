/* WizFi360 backend, included by vrnet.c. MIT licence (see LICENSE).
   One command outstanding across all links. Never retry a timed-out
   send: the modem might still be reading its binary payload. */
#include "wizfi.h"

enum { IDLE, SETUP, DIAL, PROMPT, SEND, CLOSE };
static unsigned char action, step, channel, next_link, count;
static unsigned char raw[64], pos, used;
static unsigned int started, last_rx, errors, losses;

static unsigned int rx_used(const struct sock *s)
{
    return (s->rxh - s->rxt) & (RXSZ - 1);
}

static void fault(signed char e)
{
    unsigned char i;
    gst = NET_FAULT;
    gerr = e;
    for (i = 0; i < NET_SOCKS; ++i)
        if (sk[i].st != NET_FREE) {
            sk[i].st = NET_FAILED;
            sk[i].err = e;
            sk[i].id = 0;
        }
}

static void begin(unsigned char a)
{
    action = a;
    started = ser_now();
}

static void schedule(void)
{
    unsigned char i;
    struct sock *k;
    char *h;
    if (gst == NET_SETUP) {
        if (wiz_cmd(wiz_setup[step]))
            begin(SETUP);
        return;
    }
    /* vrhttp follows Location immediately. If the rest of the response
       is still arriving, a new socket may already be queued when we
       next schedule. Release the single SSL slot before opening it. */
    for (i = 0; i < NET_SOCKS; ++i) {
        k = &sk[i];
        if (k->st == NET_CLOSING && k->txh == k->txt) {
            channel = i;
            if (wiz_request(channel, NULL, 0, 0))
                begin(CLOSE);
            return;
        }
    }
    for (i = 0; i < NET_SOCKS; ++i) {
        channel = next_link;
        next_link = (next_link + 1) % NET_SOCKS;
        k = &sk[channel];
        if (k->st == NET_OPENING) {
            h = HOST(channel);
            if (wiz_request(channel, h + (*h == 'S' ? 2 : 1), k->port, *h == 'S')) {
                k->st = NET_DIAL;
                k->id = channel + 1;
                begin(DIAL);
            }
            return;
        }
        if (k->st != NET_OPEN && k->st != NET_CLOSING)
            continue;
        count = k->txh - k->txt;
        if (count) {
            if (wiz_request(channel, NULL, count, 0))
                begin(PROMPT);
            return;
        }
    }
}

static void reply(unsigned char ev)
{
    struct sock *k = &sk[channel];
    if (ev == W_BAD) {
        fault(NET_EIO);
        return;
    }
    if (ev == W_CLOSED) {
        if (wiz_link < NET_SOCKS) {
            k = &sk[wiz_link];
            if (k->st == NET_OPEN || k->st == NET_CLOSING || k->st == NET_DIAL) {
                /* Wait for the final command reply before reusing this
                   id. A peer can close immediately after its last byte. */
                if (action && channel == wiz_link && action != CLOSE &&
                    action != SEND && action != DIAL) {
                    fault(NET_EIO);
                    return;
                }
                k->id = 0;
                k->st = k->st == NET_CLOSING ? NET_FREE : NET_EOF;
            }
        }
        return;
    }
    if (ev == W_PROMPT && action == PROMPT) {
        /* The command has left the UART. All 255 slots are available. */
        if (ser_txroom() < count) {
            fault(NET_EIO);
            return;
        }
        while (count) {
            ser_byte(TXBUF(channel)[k->txt++]);
            --count;
        }
        begin(SEND);
        return;
    }
    if (!action || (ev != W_ERROR && ev != (action == SEND ? W_SENT : W_OK)))
        return;
    if (action == SEND && ev == W_SENT) ++net_stats.sends;
    if (action == SETUP) {
        /* Closing all links on a fresh module can return ERROR. */
        if (step == W_LAST)
            gst = NET_READY;
        else if (ev == W_ERROR)
            fault(NET_ENOMODEM);
        else
            ++step;
    } else if (k->st == NET_FREE || k->st == NET_OPENING || k->st == NET_EOF) {
        /* CLOSED already retired this link, possibly followed by net_open. */
    } else if (action == CLOSE) {
        k->id = 0;
        k->st = NET_FREE;
    } else if (ev == W_ERROR) {
        k->err = NET_ERR;
        if (k->st == NET_CLOSING)
            k->txt = k->txh;
        else
            k->st = NET_FAILED;
    } else if (action == DIAL) {
        if (k->st == NET_DIAL)
            k->st = NET_OPEN;
    } else if (action == PROMPT)
        return;                 /* OK before the '>' */
    action = IDLE;
}

signed char __fastcall__ net_start(unsigned char port, unsigned int baud100)
{
    (void)baud100;
    if (gst != NET_OFF)
        net_stop();
    if (!port) port = 0xe0;
    if (!ser_at(port))
        return NET_ENOCARD;
    rbank = BankAlloc(2);
    if (!rbank)
        return NET_ENOBANKS;
    nbank = rbank + 1;
    ser_rxbank = rbank;
    memset(sk, 0, sizeof sk);
    memset(&net_stats, 0, sizeof net_stats);
    wiz_reset();
    gerr = action = step = pos = used = channel = next_link = 0;
    errors = ser_oe;
    losses = ser_lost;
    last_rx = ser_now();
    ser_fast = 1;
    intFirstVector = VR_FN(SerIrq);
    asideVector = VR_FN(ser_aside);
    gst = NET_SETUP;
    if (ser_open(port, 8, 0)) {
        net_stop();
        return NET_ENOCARD;
    }
    return NET_OK;
}

void net_stop(void)
{
    unsigned int t;
    if (gst == NET_OFF) return;
    if (gst == NET_READY && !action && !ser_asleep &&
        wiz_cmd(wiz_setup[W_LAST])) {
        t = ser_now();
        while (!ser_sent() && ser_now() - t < 30)
            ;
    }
    ser_stop();
    asm("sei");
    intFirstVector = asideVector = 0;
    asm("cli");
    ser_asleep = 0;
    BankFree(rbank);
    memset(sk, 0, sizeof sk);
    gst = NET_OFF;
}

void net_poll(void)
{
    unsigned char b, i, c, ev;
    struct sock *k;
    if (gst == NET_OFF || gst == NET_FAULT) return;
    ser_wake();
    if (ser_oe != errors || ser_lost != losses) {
        fault(NET_EIO);
        return;
    }
    b = RAMBANK;
    RAMBANK = nbank;
    for (i = 0; i < 8; ++i) {
        if (pos == used) {
            pos = 0;
            used = ser_get(raw, sizeof raw);
            if (!used) break;
            last_rx = ser_now();
        }
        while (pos < used) {
            if (wiz_left) {
                /* A cc65 call per payload byte cannot keep up with a
                   continuous stream. Copy to the next ring boundary. */
                unsigned int n = used - pos;
                if (n > wiz_left) n = wiz_left;
                if (wiz_id < NET_SOCKS && (sk[wiz_id].st == NET_OPEN ||
                                          sk[wiz_id].st == NET_DIAL)) {
                    unsigned int room;
                    k = &sk[wiz_id];
                    room = RXSZ - 1 - rx_used(k);
                    if (!room)
                        goto done;  /* retain until net_read makes room */
                    if (n > room) n = room;
                    if (n > RXSZ - k->rxh) n = RXSZ - k->rxh;
                    memcpy(RXBUF(wiz_id) + k->rxh, raw + pos, n);
                    k->rxh = (k->rxh + n) & (RXSZ - 1);
                }
                pos += n;
                wiz_left -= n;
                if (!wiz_left) ++net_stats.packets;
                continue;
            }
            c = raw[pos++];
            ev = wiz_feed(c);
            if (ev != W_MORE) {
                reply(ev);
                if (gst == NET_FAULT) goto done;
            }
        }
    }
    if (i < 8) {
        if (((wiz_left || wiz_len) && ser_now() - last_rx > 180) ||
            (action && ser_now() - started > (action == DIAL ? 900 : 300)))
            fault(NET_ETIMEOUT);
        else if (!action && !wiz_left && !wiz_len)
            schedule();
    }
done:
    RAMBANK = b;
}

/* Zimodem-only optimisations. */
void net_ahead_on(void) {}
void net_resend_on(void) {}
/* (1.1.0) The module checks no certificate: nothing to turn off. */
void net_nocheck_on(void) {}
