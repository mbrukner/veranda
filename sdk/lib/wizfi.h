/* WizFi360 AT, multiplexed normal mode. Included by vrnet and Term's
   overlay. Call wiz_feed for every byte, including binary +IPD data.
   MIT licence (see LICENSE). */
#ifndef WIZFI_H
#define WIZFI_H
#include <stdlib.h>

enum { W_MORE, W_OK, W_ERROR, W_PROMPT, W_SENT, W_CLOSED, W_DATA, W_BAD };
static const char *const wiz_setup[] = {
    /* vrser drives RTS low when the ring fills. Enable the module's
       CTS input for this session only, leaving its flash untouched. */
    "ATE0", "AT+UART_CUR=115200,8,1,0,1",
    "AT+CIPMODE=0", "AT+CIPMUX=1", "AT+CIPDINFO=0", "AT+CIPCLOSE=5"
};
#define W_LAST (sizeof wiz_setup / sizeof wiz_setup[0] - 1)
static unsigned char wiz_id, wiz_link, wiz_len;
static unsigned int wiz_left;
static char wiz_line[64];

static void wiz_reset(void)
{
    wiz_len = wiz_left = 0;
}

/* Return W_BAD if length framing has been lost. Never interpret an
   arbitrary suffix of a truncated line as a reply. */
static unsigned char wiz_feed(unsigned char c)
{
    char *p = wiz_line;
    if (wiz_left) {
        --wiz_left;
        return W_DATA;
    }
    if (c == '\r' || (!wiz_len && c == ' '))
        return W_MORE;
    if (c == '>' && !wiz_len)
        return W_PROMPT;
    p[wiz_len] = 0;
    if (c == ':' && !strncmp(p, "+IPD,", 5)) {
        if (wiz_len < 8 || p[5] < '0' || p[5] > '4' || p[6] != ',')
            return W_BAD;
        wiz_id = p[5] - '0';
        for (p += 7; *p; ++p) {
            if (*p < '0' || *p > '9' || wiz_left > 6553 ||
                (wiz_left == 6553 && *p > '5'))
                return W_BAD;
            wiz_left = wiz_left * 10 + (*p - '0');
        }
        wiz_len = 0;
        return W_MORE;
    }
    if (c != '\n') {
        if (wiz_len < sizeof wiz_line - 1)
            p[wiz_len++] = c;
        return W_MORE;
    }
    wiz_len = 0;
    if (!strcmp(p, "OK")) return W_OK;
    if (!strcmp(p, "SEND OK")) return W_SENT;
    if (!strcmp(p, "ERROR") || !strcmp(p, "FAIL") || !strcmp(p, "SEND FAIL"))
        return W_ERROR;
    if (!strcmp(p, "ready") || !strcmp(p, "WIFI DISCONNECT"))
        return W_BAD;
    if (*p >= '0' && *p <= '4' && !strcmp(p+1, ",CLOSED")) {
        wiz_link = *p - '0';
        return W_CLOSED;
    }
    return W_MORE;
}

/* Largest line: CIPSTART with a 61-character host and 5-digit port.
   Submit a whole line (or nothing) to vrser's 255-byte transmit ring. */
static unsigned char wiz_cmd(const char *s)
{
    if (ser_txroom() < strlen(s) + 2)
        return 0;
    while (*s)
        ser_byte(*s++);
    ser_byte(13);
    ser_byte(10);
    return 1;
}

static unsigned char wiz_request(unsigned char id, const char *host,
                                 unsigned int port, unsigned char ssl)
{
    char s[96], *p;
    strcpy(s, host ? "AT+CIPSTART=" : port ? "AT+CIPSEND=" : "AT+CIPCLOSE=");
    p = s + strlen(s);
    *p++ = '0' + id;
    if (host) {
        strcpy(p, ssl ? ",\"SSL\",\"" : ",\"TCP\",\"");
        p += strlen(p);
        strcpy(p, host);
        p += strlen(host);
        *p++ = '"';
    }
    if (port) {
        *p++ = ',';
        utoa(port, p, 10);
    } else
        *p = 0;
    return wiz_cmd(s);
}
#endif
