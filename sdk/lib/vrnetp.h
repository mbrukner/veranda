/* vrnet's insides that vrahead.c shares (DECISIONS V210; vrnet.c is
   the rest). Not for applications: vrnet.h is theirs. MIT licence (see
   LICENSE). */
#ifndef VRNETP_H
#define VRNETP_H

#define XON     0x11
#define PKT     254             /* ATS40 */
#define RXSZ    1024            /* a socket's receive ring */

struct sock {
    unsigned char st;
    signed char err;
    unsigned int id;            /* (V630: the modem's ids pass 255: Zimodem counts its connections from power-on) */
    unsigned int port;
    unsigned int rxh, rxt;      /* the receive ring (RXSZ) */
    unsigned char txh, txt;     /* the send ring (256) */
    unsigned char pn;           /* (V677, vrresend.s) the number of the last packet taken (ATS45=4; 0: none known) */
    unsigned char nv;           /* (V890, vrnetstl.s) STARTTLS: 1 asked, 2 sent */
    unsigned char pad[2];       /* (V630: 16 bytes, so that &sk[i] is a shift) */
};

/* (their names in the library, not to clash with a program's) */
#define sk       net__sk
#define orphan   net__orphan
#define hold     net__hold
#define llen     net__llen
#define trunc    net__trunc
#define draining net__draining
#define nxt      net__nxt
#define ot       net__ot
#define olen     net__olen
#define nbank    net__nbank
#define op       net__op
#define pst      net__pst
#define profile  net__profile
#define fail     net__fail
#define cmd_id   net__cmd_id
#define hv       net__hv
#define hn       net__hn
#define pch      net__pch
extern struct sock sk[NET_SOCKS];
extern unsigned int orphan;     /* a late CONNECT's channel, to hang up */
extern unsigned char hold, draining, nxt;
extern unsigned char net__rsk;  /* (V1051, vrresend.s) the socket whose packet is asked again ($FF none): vrahead.c sends no XON ahead meanwhile */
extern unsigned int ot;         /* the operation's start (ser_frames): its deadline counts from it */
extern unsigned int olen;       /* (V213) its deadline, in frames */
extern void (*net__ahead)(void);
extern unsigned char nbank;     /* the sockets' bank */
/* (V677: vrresend.s's) */
#define OP_PULL  4
extern unsigned char op, pst, hn;
extern unsigned int pch;
extern unsigned int hv[4];
extern const char *profile[];
void fail(struct sock *s, signed char e);
void cmd_id(const char *at, unsigned int id, unsigned char k);
/* vrresend.s's one entry (net__rshook, through vrnetcrc.s's vector):
   ev RS_TAKE (a good packet for channel pch, its socket open: 1 drop
   it), RS_SEND (nothing under way: 1, its ATL sent), or a fail()'s
   error: NET_EBADCRC, or NET_EIO with pst 2 (a packet cut short): 1,
   pch's packet asked again instead of the failure. (V1070) RS_TAKE also
   for an empty answer with a number ("[ id num 0 0 ]": Zimodem numbers
   those too) */
#define RS_TAKE  1
#define RS_SEND  2
unsigned char __fastcall__ net__rshook(signed char ev);    /* (vrnetcrc.s: through net__rs; 0 without it) */
extern void *net__rs;
/* (V890) what vrnettls.s and vrnetstl.s use (vrnet.c's cur, tlsc, osk,
   reply; their names here in full: short ones would clash). The kinds
   they send: K_NEXT (AT+VTLS=NEXT0, NEXT1), whose OK and ERROR end the
   operation, nothing more; K_SELECT (ATC<id>, and AT+VTLS=STARTTLS,<id>
   after it, net__osk its socket): OK, net__cur the socket's id; ERROR,
   the socket NET_FAILED (NET_ETLS - code after a "TLS ERROR <code>"
   line); its timeout NET_ETIMEOUT */
#define K_SELECT 1
#define K_NEXT   4
extern unsigned int net__cur;   /* the modem's current channel */
extern unsigned char net__tlsc; /* a TLS ERROR line's code, for the fail() after it */
extern unsigned char net__osk;  /* the operation's socket */
extern unsigned char net__reply;        /* the last answer: 1 OK, 2 ERROR */
#define HOST(s)  ((char *)0xB600 + ((unsigned int)(s) << 6))   /* (a socket's: what follows ATC; vrnetcmd.c's +...) */

#endif
