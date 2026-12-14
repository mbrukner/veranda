/* vrnet: a connection whose other end is inside the modem (vrnet.h's
   net_opencmd; DECISIONS V410): an AT+ command in place of ATC, which the
   modem answers CONNECT <id> as it does ATC, or ERROR. Veranda Web asks
   the optional Veranda Zimodem firmware for a picture with it
   (AT+VPIC"...:n": n bytes then written are its URL; the connection's data
   is the picture's reply). Linked only by a program that calls it; the
   SDK's src/vrnetcmd.c can be compiled into an overlay of one's own (the
   command reaches the sockets' bank by BankCopy, so it may run in any bank;
   at must be below $A000).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "vrser.h"
#include "vrnet.h"
#include "vrnetp.h"

signed char __fastcall__ net_opencmd(const char *at, unsigned int n)
{
#ifdef WIZFI360
    (void)at;
    (void)n;
    return NET_ESTATE;          /* AT+VPIC requires Veranda Zimodem */
#else
    unsigned char i;
    struct sock *k;
    if (net_state() != NET_READY)
        return NET_ESTATE;
    if (at[0] != '+' || strlen(at) > 62 || strchr(at, 13))
        return NET_EBADARG;
    for (i = 0, k = sk; i < NET_SOCKS && k->st != NET_FREE; ++i, ++k)
        ;
    if (i == NET_SOCKS)
        return NET_ENOSOCK;
    memset(k, 0, sizeof *k);
    k->port = n;                /* (what the command line ends with: ":<n>\"") */
    BankCopy((void *)at, HOST(i), strlen(at) + 1, 0, nbank);   /* (not RAMBANK: this may run in an overlay's bank) */
    k->st = NET_OPENING;
    return i;
#endif
}
