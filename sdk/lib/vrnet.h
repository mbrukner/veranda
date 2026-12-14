/* vrnet: TCP sockets through a Zimodem Wi-Fi modem (TexElec's "Serial &
   ESP32 Network Card"), for Veranda applications (lib/veranda.lib;
   DECISIONS V98; docs/NET.md).

   The modem's command mode, as Packet16 (Marcin Spoczynski's X16 FTP
   client, whose Zimodem client this is rewritten from, under the MIT
   licence with his permission) drives it on the real card: up to
   NET_SOCKS connections at once (ATC"host:port", ATT<n>, ATH<id>), each
   packet pulled with an XON (ATF3) and checked with its CRC-8. Nothing
   here waits: net_poll(), called from appMain on every pass of the main
   loop, does the work a step at a time, with deadlines counted in frames,
   so menus, dialog boxes and the switcher (Alt+Tab) go on as usual.

   It uses vrser.h's driver (SerIrq is the program's intFirstVector while
   vrnet runs, ser_aside's work its asideVector) and two RAM banks (the
   receive ring; the sockets' buffers). Buffers passed to net_read and
   net_write must be below $A000. */
#ifndef VRNET_H
#define VRNET_H

#define NET_SOCKS 4             /* sockets at once (FTP: control and data) */

/* errors (negative) */
#define NET_OK          0
#define NET_ERR       (-1)      /* the modem said ERROR (refused, no such host) */
#define NET_ETIMEOUT  (-2)      /* nothing answered in time */
#define NET_ENOSOCK   (-3)      /* no free socket, or not a socket */
#define NET_ECLOSED   (-4)      /* the other side closed (after its data) */
#define NET_EBADCRC   (-5)      /* a packet failed its checksum (data lost) */
#define NET_ENOMODEM  (-6)      /* no modem answers at any rate */
#define NET_ENOCARD   (-7)      /* no UART at the port */
#define NET_ENOBANKS  (-8)      /* no RAM banks */
#define NET_EBADARG   (-9)      /* a bad host name or port */
#define NET_ESTATE    (-10)     /* not started, or failed */
#define NET_EIO       (-11)     /* the modem's reply made no sense */
/* (V890) a TLS connection refused by Veranda Zimodem 1.1 (and later),
   whose "TLS ERROR <code> <text>" line came before its NO ANSWER or ERROR:
   NET_ETLS - code, -21 .. -30 (NET_ISTLS; net_tlstext says it in words).
   The codes: 1 no connection, 2 handshake failed, 3 certificate not
   trusted, 4 for another name, 5 expired, 6 not valid yet, 7 handshake
   timed out, 8 not enough memory, 9 no plain connection to secure
   (STARTTLS), 10 connection closed */
#define NET_ETLS      (-20)
#define NET_ISTLS(e)  ((signed char)(e) < NET_ETLS && (signed char)(e) >= NET_ETLS - 10)

/* net_state() */
#define NET_OFF     0
#define NET_SYNC    1           /* the modem's rate looked for (vrser.h's ser_sync) */
#define NET_SETUP   2           /* its profile sent */
#define NET_READY   3
#define NET_FAULT   4           /* net_error() says why; net_stop, then net_start again */

/* net_sock() */
#define NET_FREE    0
#define NET_OPENING 1           /* asked for, the ATC not sent yet */
#define NET_DIAL    2           /* the modem is connecting */
#define NET_OPEN    3
#define NET_CLOSING 4           /* net_close'd: its ATH not answered yet */
#define NET_EOF     5           /* the other side closed: read what is left */
#define NET_FAILED  6           /* net_sockerr() says why; net_close it */
/* (V890: net_starttls's socket is NET_DIAL until the TLS is made) */

/* The optional WizFi360 SDK uses the K2 UART ($9FE0 when port is 0)
   at a fixed 115200 baud. It ignores net_xtal and baud100. See docs/NET.md
   for setup, flow control and firmware-specific limitations. */

/* before net_start: the UART's crystal, Hz / 1600 (vrser.h: SER_X14, the
   TexElec card's 14.7456 MHz, the default) */
extern unsigned int net_xtal;

/* start: the UART at $9F00 + port (0: vrser.h's ser_probe, the address
   chosen, else $9FE0, else the first UART found; from a first UART found,
   V711, the next ones while the modem does not answer, and the one that
   answers saved as the address chosen), its banks, its interrupt; then (in net_poll) the modem's
   rate found and moved to baud / 100 (576: 57600, the default when 0;
   Packet16's rate on the real card), the profile sent. Returns NET_OK or
   NET_ENOCARD, NET_ENOBANKS; then watch net_state(). */
signed char __fastcall__ net_start(unsigned char port, unsigned int baud100);
/* every socket hung up (best effort, a few frames), the UART off, the
   banks freed, intFirstVector and asideVector cleared */
void net_stop(void);
/* one step: call it on every pass of the main loop */
void net_poll(void);
unsigned char net_state(void);
signed char net_error(void);    /* why NET_FAULT */

/* a connection to host (letters, digits, '.' and '-', at most 61; V114: 63 before) and
   port: the socket (0 .. NET_SOCKS - 1) at once, NET_OPENING; NET_OPEN
   when the modem has connected, NET_FAILED if it could not. Data written
   before it is open waits. Or an error (< 0). */
signed char __fastcall__ net_open(const char *host, unsigned int port);
/* (V114) net_open while this is 1: the connection is TLS, made by the
   modem (ATCS"host:port"); the program speaks plain bytes over it. 0
   (the default): plain TCP. Whether the modem checks the server's
   certificate depends on its firmware: stock Zimodem and Veranda Zimodem
   1.0 do not (WiFiClientSecure accepts any); Veranda Zimodem 1.1 and
   later do, and a connection whose certificate is not right fails with
   NET_ETLS - code (V890: NET_ISTLS; net_tlstext says why) */
extern unsigned char net_tls;
/* (V890; vrnettls.s, about 190 bytes, linked only by a program that
   calls it) from now on every TLS connection is made without the
   certificate check: AT+VTLS=NEXT0 just before each ATCS (that one alone
   not checked; Gemini's self-signed capsules). If the socket is closed
   before it dials, AT+VTLS=NEXT1 takes the exemption back: it is never
   left for another program's connection. If the modem answers ERROR
   (stock Zimodem, Veranda Zimodem 1.0: they check no certificate anyway)
   nothing more is sent; that ERROR is never taken for the dial's. Call it
   after net_resend_on (vrnettls.s's work goes through the same vector, in
   front of it) */
void net_nocheck_on(void);
/* (V890; vrnetstl.s, linked only by a program that calls it) make plain
   connection s TLS in place (STARTTLS, for mail on ports 587 and 143:
   Veranda Zimodem 1.1's AT+VTLS=STARTTLS,<id>). Call it only once the server's "ready" reply (SMTP 220, IMAP's OK) has
   been read, everything written sent: else NET_ESTATE. Then the socket is
   NET_DIAL (what is written waits) until NET_OPEN, TLS from then on, or
   NET_FAILED: NET_ISTLS (the certificate, net_tlstext), NET_ERR
   (firmware without STARTTLS, or no such connection), NET_ETIMEOUT.
   NET_OK, or NET_ENOSOCK. As net_nocheck_on: after net_resend_on */
signed char __fastcall__ net_starttls(signed char s);
/* (V890; vrnettlt.c, linked only by a program that calls it; its source
   in the SDK's src/ to compile into an overlay) a NET_ISTLS error in words,
   the firmware's: "certificate not trusted", "certificate expired" ... */
const char *__fastcall__ net_tlstext(signed char err);
/* (V210) from now on, when a packet's header comes in, the next XON is
   sent at once, so that the next packet follows on the line with no gap
   (one XON ahead, while nothing else waits and every open socket has
   room for two packets): a download comes at the line's rate. Without
   it, an XON after each packet, as before (vrahead.c, about 150 bytes,
   is linked only by a program that calls this). (V1051) It links
   vrresend.s too: call net_resend_on as well, and no XON goes ahead while
   a damaged packet is being asked again */
void net_ahead_on(void);
/* (V677) from now on a packet that comes damaged (its CRC) or cut short
   (bytes lost on the line) is asked for again (Zimodem's ATL<id>, up to 3
   times) instead of failing its connection, and the packets carry their
   numbers (ATS45=4) so that one lost or repeated is seen (NET_EIO).
   Call it before net_start (the profile's ATS45). vrresend.s, about 340
   bytes, is linked only by a program that calls this */
void net_resend_on(void);
/* (V410; vrnetcmd.c, linked only by a program that calls it) a
   connection inside the modem: the command AT <at>:<n>" in place of
   ATC"host:port" (at: "+..." with its opening quote, 62 characters at
   most), answered CONNECT <id> as ATC is (NET_OPEN), or ERROR
   (NET_FAILED, NET_ERR). Veranda Web's AT+VPIC"368,0,912,15,T4,FFF,R:57"
   then writes the 57 bytes of a URL, and reads the modem's reply until
   NET_ECLOSED (the optional Veranda Zimodem firmware; Zimodem itself says
   ERROR). The socket, its reads and writes, net_close: as any other */
signed char __fastcall__ net_opencmd(const char *at, unsigned int n);
unsigned char __fastcall__ net_sock(signed char s);
signed char __fastcall__ net_sockerr(signed char s);
/* up to n received bytes into buf: the count (0: none yet), or
   NET_ECLOSED when the other side has closed and everything was read,
   or the socket's error */
int __fastcall__ net_read(signed char s, void *buf, unsigned int n);
/* up to n bytes queued to send: the count taken (0: the socket's buffer
   is full, try again after net_poll), or an error */
int __fastcall__ net_write(signed char s, const void *buf, unsigned int n);
/* bytes waiting to be read; room to write */
unsigned int __fastcall__ net_avail(signed char s);
unsigned int __fastcall__ net_room(signed char s);
/* hang up (after what was written is sent) and free the socket */
void __fastcall__ net_close(signed char s);

/* counters (gates, a diagnostics page) */
struct net_stats {
    unsigned int pulls, packets, empties, xon_retries, badcrc, sends, orphans;
    unsigned int resends;       /* (V677) damaged or cut packets asked again (ATL) */
};
extern struct net_stats net_stats;

#endif
