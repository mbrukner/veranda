/* Term overlay 2. WizFi360 command-mode connection on link 0.
   MIT licence (see LICENSE). */
#include <wizfi.h>

enum { CONFIGURE, OPEN_LINK, WRITE_LINK, FINISH };
static unsigned char request, waiting, index_at, pending;
static unsigned int since, errors, losses, remote_port, last_input;
static char remote_host[48];

static unsigned char address(void)
{
    char *p = target;
    unsigned int n = 0;
    while (*p && *p != ':') {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '.' || *p == '-'))
            return 0;
        ++p;
    }
    if (p == target || *p != ':') return 0;
    memcpy(remote_host, target, p - target);
    remote_host[p - target] = 0;
    while (*++p) {
        if (*p < '0' || *p > '9' || n > 6553 || (n == 6553 && *p > '5'))
            return 0;
        n = n * 10 + (*p - '0');
    }
    remote_port = n;
    return n != 0;
}

void o_tcp_start(unsigned char nocard)
{
    if (nocard || !address()) {
        message("WizFi360", nocard ? "No UART." : "Use host:port.");
        return;
    }
    wiz_reset();
    tcp_txh = tcp_txt = tcp_quit = tcp_ev = 0;
    request = CONFIGURE;
    waiting = index_at = pending = 0;
    last_input = ser_now();
    errors = ser_oe;
    losses = ser_lost;
    tcp = TCP_SETUP;
    tn_reset(!tcp_raw);
    tn_seen = 0;
    status();
}

static void finish(unsigned char ev)
{
    tcp = 0;
    tcp_ev = ev;
}

static void response(unsigned char ev)
{
    if (ev == W_BAD)
        finish(TEV_LOST);
    else if (ev == W_CLOSED && !wiz_link && tcp == TCP_OPEN)
        finish(TEV_CLOSED);
    else if (waiting) {
        if (ev == W_ERROR && request != FINISH &&
            !(request == CONFIGURE && index_at == W_LAST)) {
            finish(request == OPEN_LINK ? TEV_REFUSED : TEV_LOST);
        } else if (request == WRITE_LINK) {
            if (ev == W_PROMPT && pending) {
                if (ser_txroom() < pending) {
                    finish(TEV_LOST);
                    return;
                }
                while (pending) {
                    ser_byte(tcp_tx[tcp_txt]);
                    tcp_txt = (tcp_txt + 1) & (TCP_TXSZ - 1);
                    --pending;
                }
            } else if (ev == W_SENT && !pending)
                waiting = 0;
        } else if (ev == W_OK || ev == W_ERROR) {
            waiting = 0;
            if (request == CONFIGURE) {
                if (++index_at > W_LAST) {
                    request = OPEN_LINK;
                    tcp = TCP_DIAL;
                }
            } else if (request == OPEN_LINK) {
                tcp = TCP_OPEN;
                tcp_ev = TEV_OPEN;
                request = WRITE_LINK;
            } else
                finish(TEV_ENDED);
        }
    }
}

unsigned char o_tcp_poll(void)
{
    unsigned char i, n, ev, got = 0;
    if (!tcp) return 0;
    if (errors != ser_oe || losses != ser_lost) {
        finish(TEV_LOST);
        return 0;
    }
    n = ser_get(crow, 64);
    if (n)
        last_input = ser_now();
    else if ((wiz_left || wiz_len) && ser_now() - last_input > 180) {
        finish(TEV_LOST);
        return 0;
    }
    for (i = 0; i < n && tcp; ++i) {
        ev = wiz_feed(crow[i]);
        if (ev == W_DATA) {
            if (tcp == TCP_OPEN && !wiz_id)
                rxbuf[got++] = crow[i];
        } else if (ev != W_MORE)
            response(ev);
    }
    if (!tcp) return got;
    if (waiting) {
        if (ser_now() - since > (request == OPEN_LINK ? 900 : 300))
            finish(TEV_TIMEOUT);
    } else if (!wiz_left && !wiz_len) {
        if (tcp_quit) {
            request = FINISH;
            tcp = TCP_HANGUP;
        }
        if (request == CONFIGURE)
            waiting = wiz_cmd(wiz_setup[index_at]);
        else if (request == OPEN_LINK)
            waiting = wiz_request(0, remote_host, remote_port, 0);
        else if (request == FINISH)
            waiting = wiz_request(0, NULL, 0, 0);
        else if (tcp_txt != tcp_txh) {
            pending = (tcp_txh - tcp_txt) & (TCP_TXSZ - 1);
            waiting = wiz_request(0, NULL, pending, 0);
        }
        since = ser_now();
    }
    return got;
}
