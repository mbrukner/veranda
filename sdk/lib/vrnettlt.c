/* vrnet: why a TLS connection failed, in words (vrnet.h's net_tlstext;
   DECISIONS V890): the error NET_ETLS - code that Veranda Zimodem 1.1's
   "TLS ERROR <code> <text>" line gives a socket. Linked only by a program
   that calls it; the SDK's src/vrnettlt.c can be compiled into an overlay
   of one's own (its texts with it: --rodata-name), as the apps do where
   they word their errors.
   MIT licence (see LICENSE). */
#include "vrnet.h"

/* (the firmware's own words, its TLS.md's table; 6 with the likely cause) */
static const char *const tlstext[] = {
    "a TLS error", "no connection", "TLS handshake failed", "certificate not trusted",
    "certificate is for another name", "certificate expired",
    "certificate not valid yet (the clock?)", "TLS handshake timed out",
    "not enough memory for TLS", "no plain connection to secure", "connection closed"
};

const char *__fastcall__ net_tlstext(signed char err)
{
    unsigned char c = NET_ETLS - err;
    return tlstext[c <= 10 ? c : 0];
}
