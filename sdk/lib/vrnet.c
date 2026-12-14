/* vrnet: TCP sockets through a Zimodem Wi-Fi modem in command mode
   (vrnet.h, docs/NET.md; DECISIONS V98).

   Derived from Packet16 (x16-ftp: zim.c, the packet parser, and
   net_zimodem.c, the AT session; Copyright (c) 2026 Marcin Spoczynski),
   used in Veranda under the MIT licence with its author's permission, and
   rewritten so that nothing waits: Packet16's zn_cmd, zn_pull, net_open
   and net_send spin up to 3 s on the clock; here each is an operation
   that net_poll() starts, feeds with what the modem sends, and ends
   (or times out) on a later pass of the main loop. Kept from Packet16
   as it was proven on the user's card (Zimodem 4.0.2, TexElec's Serial &
   ESP32 Network Card; its docs/ZIMODEM-FRAMING.md):
   - the profile, one command at a time, each OK awaited:
     ATE0V1X1Q0&M&D (V1X1: CONNECT and NO CARRIER carry the channel id;
     &M&D clear the global mask and delimiters, which would delete payload
     bytes), ATS40=254S45=0S0=0 (packets of 254 bytes at most: 255 is the
     firmware's ceiling; raw binary payload), ATF3 (one XON, one packet);
   - ATC"host:port" gives "CONNECT <id>" and leaves the new channel
     current; ATC<id> selects (cached); ATT<n> and n raw bytes, then OK
     (never ATT"...", which appends CR LF); ATH<id> best effort;
     (V114) ATCS"host:port" when the socket was opened with net_tls: the
     modem's TLS connection (unverified on the card: see vrnet.h);
   - an XON gets one packet "[ id size crc ]" CR LF + size raw bytes
     (Dallas/Maxim CRC-8), or "[ id 0 0 ]" (nothing on any channel: its id
     means nothing), or "NO CARRIER <id>" (a close, after that channel's
     data: it uses up the XON); the firmware may drop an XON when its
     buffer is full, so a pull times out and sends XON again;
   - a packet for a socket that has no room would be lost, so XON is
     sent only when every open socket has room for a whole packet;
   - the rate found first (vrsync.c, from Packet16's zn_sync).
   New here: the rate's sync and these steps are state machines with
   deadlines in frames (ser_frames: they stand still while the program is
   put aside); the sockets' buffers are in a RAM bank of their own (the
   receive ring in another, vrser's); a late CONNECT after a timeout is
   hung up; after a timeout the modem is asked "AT" until it answers OK
   (it may still be busy with the command that timed out); before the
   switcher puts the program aside (asideVector), a packet arriving is
   taken whole, so the 16-byte FIFO never has to hold one.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "vrser.h"
#include "vrnet.h"
#include "vrnetp.h"

#ifndef RAMBANK
#define RAMBANK (*(volatile unsigned char *)0)
#endif

/* the sockets' bank ($A000) */
#define CRCTAB  ((unsigned char *)0xA000)       /* 256: the CRC-8 table */
#define STAGE   ((unsigned char *)0xA100)       /* 256: a packet's payload */
#define RXBUF(s) ((unsigned char *)0xA200 + ((unsigned int)(s) << 10))
#define TXBUF(s) ((unsigned char *)0xB200 + ((unsigned int)(s) << 8))
/* (vrnetp.h: HOST at $B600, 256; V677: cmd $B700, line $B750) */

/* deadlines, in frames */
#define T_CMD     180           /* a command's OK: 3 s (Packet16's reply_timeout) */
#define T_CONNECT 900           /* ATC: 15 s */
#define T_PULL    30            /* an XON's packet: 0.5 s (Packet16's pull_timeout) */
#define T_RECOVER 1800          /* the modem answering again after a timeout: 30 s */
#define PULL_TRIES 4
#define T_SPULL   10            /* (V211) sends in a row with nothing coming: a pull at least every 1/6 s */
#define T_PKT     180           /* (V213) a pull whose packet has begun: 3 s (vrahead.c's too) */
#define T_FLUSH   30            /* (V631) a recovery's CR, then what the modem says ignored: 0.5 s */
#define T_CUT     120           /* (V632) after a packet cut short: 2 s for its rest, swallowed; then not
                                   waited for (bytes lost to an overrun never come: gate radio) */
#define T_FRESH   30            /* (V631) a send only within 0.5 s of a pull's answer */

struct sock sk[NET_SOCKS];      /* (vrnetp.h's struct; not static since V210: vrahead.c reads them) */

unsigned int net_xtal = SER_X14;
unsigned char net_tls;
void (*net__ahead)(void);       /* (V210: vrahead.c's, once net_ahead_on is called) */
struct net_stats net_stats;

static unsigned char rbank;
unsigned char nbank;            /* (vrnetp.h: vrnetcmd.c writes its command there) */
static unsigned char gst;
static signed char gerr;
#ifdef WIZFI360
#include "vrwizfi.inc"
#else
static unsigned int want;
static unsigned char setup_i;
static unsigned char hunt;              /* (V711) 1: the port is the probe's first UART; 2: moved on */

/* the operation under way: one at a time, as the modem takes them */
#define OP_NONE    0
#define OP_CMD     1
#define OP_CONNECT 2
#define OP_SEND    3
#define OP_PULL    4
#define K_SETUP    0
#define K_HANGUP   2
#define K_ORPHAN   3
/* (V890: K_SELECT 1 and K_NEXT 4 in vrnetp.h: vrnettls.s, vrnetstl.s send them) */
#define cur   net__cur          /* (V890: theirs too, vrnetp.h) */
#define tlsc  net__tlsc
#define osk   net__osk
#define reply net__reply
#define K_RECOVER  5
#define K_FLUSH    6            /* (V631) a CR, then the line quiet: what the modem says ignored */
unsigned char op;               /* (V677: not static: vrresend.s sets it) */
static unsigned char kind, tries;
unsigned char osk;                      /* (V890: vrnetstl.s sets it) */
unsigned char draining;
unsigned int ot;                /* its start (ser_frames) */
unsigned int olen;              /*   its deadline (V213: not static: vrahead.c sets it) */
unsigned int cur;                       /* the modem's current channel (0: none known; V890: vrnetstl.s reads it) */
unsigned char tlsc;                     /* (V890) a "TLS ERROR <code>" line's code, for the fail() that follows it */
unsigned int orphan;                    /* a late CONNECT's channel, to hang up */
static unsigned char sendn, sendp;      /* ATT's payload: its size, pushed so far */
static unsigned int pull_t;             /* (V631) a pull's last answer */
#define cmd ((char *)0xB700)     /* (V677: 80 bytes in the sockets' bank, not main RAM: only step and
                                   net_stop, which map it, touch it) */
static unsigned char cmdl, cmdp;        /* the command line: its length, pushed so far */
static unsigned char lastempty, flip;
unsigned char nxt;                      /* (V210) an XON sent ahead: its answer comes after this one's */
static unsigned int idle_t;
unsigned char reply;                    /* the sync: 1 OK, 2 ERROR seen (V890: vrnettls.s, its NEXT0's) */
unsigned char hold;                     /* no new pull yet: just back */
static unsigned int hold_t;
#define HOLD 10

/* the parser (Packet16's zim.c, its payload into STAGE) */
unsigned char pst;                      /* 0 a line, 1 a payload, 2 (V632) the rest of one cut short: swallowed */
#define line ((char *)0xB750)    /* (V677: 80, the sockets' bank, as cmd) */
#define LINESZ 80
unsigned char llen, trunc;              /* (V1051: vrresend.s clears them before an ATL) */
unsigned int pch;                       /* (V630) its channel (V677: vrresend.s reads it) */
static unsigned char hascrc, crcw;
static unsigned int pwant, plen;
static unsigned char raw[64];

/* (V633) ATH, not Packet16's ATH0, and first: Zimodem's ATH0 hangs up
   only the current channel, ATH with no number every one (zcommand.ino's
   doHangupCommand); after a recovery (V631) the profile from its second
   line again */
const char *profile[] = {             /* (V677: vrresend.s's ATS45=4 in place of its third; V1070: "ATF3S45=4" its fourth) */
    "ATH", "ATE0V1X1Q0&M&D", "ATS40=254S45=0S0=0", "ATF3"
};
#define NPROF 4

/*---------------------------------------------------------------
  the CRC-8 (Dallas/Maxim: polynomial $8C reflected, init 0): a table in
  the sockets' bank, made at start
 ---------------------------------------------------------------*/
#pragma static-locals(push, on)       /* (V630: smaller) */
static void crc_table(void)
{
    unsigned char i = 0, c, k;
    do {
        c = i;
        for (k = 8; k; --k)
            c = (c & 1) ? (c >> 1) ^ 0x8C : c >> 1;
        CRCTAB[i] = c;
    } while (++i);
}
#pragma static-locals(pop)

/* over STAGE's first n bytes (n <= 255; the firmware's byte length):
   vrnetcrc.s's loop (V210: some 17 cycles a byte, the C one's 60) */
unsigned char __fastcall__ net_crc8(unsigned char n);

/*---------------------------------------------------------------
  helpers
 ---------------------------------------------------------------*/
#pragma static-locals(push, on)       /* (V630: smaller) */
static char *put_num(char *p, unsigned int v)
{
    char t[5];
    unsigned char n = 0;
    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    return p;
}
#pragma static-locals(pop)

/* (V630: an int, for ids past 255) the number at lp, spaces before it
   skipped; lp after it (V890: vrnetcrc.s's, 45 bytes fewer than the C) */
#define lp  net__lp
#define num net__num
const char *lp;
unsigned int num(void);

/* (V1070) by the id's low byte: Zimodem's packetOut(uint8_t id, ...) puts
   only that in a packet's header (CONNECT, NO CARRIER and the empty
   answer have the whole id), so past id 255 every packet was dropped as
   for no socket (two open sockets 256 connections apart would be taken
   for each other) */
static struct sock *by_id(unsigned int id)
{
    struct sock *s;
    for (s = sk; s != sk + NET_SOCKS; ++s)
        if (s->st >= NET_OPEN && s->st <= NET_EOF && (unsigned char)s->id == (unsigned char)id)
            return s;
    return 0;
}

void fail(struct sock *s, signed char e)
{
    if (net__rshook(e))         /* (V677: a damaged or cut packet, pch's, asked again instead: vrresend.s) */
        return;
    if (s->st == NET_CLOSING) {
        /* (V634) the program has let it go: nobody would net_close it.
           Closed while it was being made: free; else it stays closing,
           its ATH next, as after NO CARRIER (V138) */
        if (!s->id)
            s->st = NET_FREE;
        s->txt = s->txh;
        return;
    }
    s->st = NET_FAILED;
    if (tlsc && e == NET_ERR) {
        e = NET_ETLS - tlsc;    /* (V890: "TLS ERROR <code>" came first) */
        tlsc = 0;
    }
    s->err = e;
}

/* the operation's socket */
static struct sock *osock(void)
{
    return &sk[osk];
}

static void fault(signed char e)
{
    gst = NET_FAULT;
    gerr = e;
    op = OP_NONE;
}

static unsigned int rx_used(const struct sock *s)
{
    return (s->rxh - s->rxt) & (RXSZ - 1);
}

/* a command line: built in cmd, pushed by push() */
static void start(unsigned char o, unsigned char k, unsigned int t)
{
    cmd[cmdl++] = 13;
    cmdp = 0;
    op = o;
    kind = k;
    ot = ser_now();
    olen = t;
}

static void command(const char *s, unsigned char k)
{
    strcpy(cmd, s);
    cmdl = strlen(s);
    start(OP_CMD, k, T_CMD);
}

void cmd_id(const char *at, unsigned int id, unsigned char k)
{
    cmdl = put_num(cmd + strlen(strcpy(cmd, at)), id) - cmd;   /* (V677: "ATL0" too) */
    start(OP_CMD, k, T_CMD);
}

/* after a timeout, or (V631) an ERROR to ATT: a CR, what the modem says
   ignored for T_FLUSH frames, then AT until it answers OK, then the
   profile again (not its ATH). Zimodem answers ATT ERROR at once when the
   channel has gone and reads the payload's bytes as command lines
   (zcommand.ino's doTransmitCommand, doSerialCommand: "at" anywhere in a
   line): the CR ends the last of them, the wait lets their answers go
   by, the profile undoes an ATZ or AT&F among them. (V632) A packet cut
   short: its data lost, its rest swallowed when it comes (pst 2), not
   read as the modem's lines */
static void recover(void)
{
    struct sock *s;
    command("", K_FLUSH);
    olen = T_FLUSH;
    cur = 0;
    llen = 0;
    if (pst == 1) {
        pst = 2;
        olen = T_CUT;
        s = by_id(pch);
        if (s)
            fail(s, NET_EIO);   /* (V677: vrresend.s asks for it again, pst 2) */
    }
}

/*---------------------------------------------------------------
  the operations' ends
 ---------------------------------------------------------------*/
static void done(void)
{
    op = OP_NONE;
}

/* (V210) a pull's answer has come: the pull ends, or, with an XON sent
   ahead, goes on for that one's answer (it follows on the line) */
static void answered(void)
{
    tries = 0;
    pull_t = ser_now();
    if (nxt) {
        nxt = 0;
        ot = ser_now();
    } else
        done();
}

static void op_ok(void)
{
    struct sock *s = osock();
    if (op == OP_SEND) {
        if (cmdp < cmdl || sendp < sendn)
            return;             /* (not ours: the payload is not all out) */
        ++net_stats.sends;      /* (V211: its bytes left the ring as they were pushed) */
    } else if (op != OP_CMD || kind == K_FLUSH)
        return;
    else if (kind == K_SETUP) {
        if (++setup_i == NPROF)
            gst = NET_READY;
    } else if (kind == K_RECOVER)
        setup_i = 1;            /* (V631: the profile again, from ATE0) */
    else if (kind == K_SELECT)
        cur = s->id;
    else if (kind == K_HANGUP) {
        if (cur == s->id)
            cur = 0;
        s->st = NET_FREE;
    } else if (kind == K_ORPHAN)
        orphan = 0;
    done();
}

static void op_err(void)
{
    struct sock *s = osock();
    if (op == OP_CONNECT || op == OP_SEND) {
        fail(s, NET_ERR);
        if (op == OP_SEND && sendp) {
            recover();          /* (V631: its payload run as commands) */
            return;
        }
    } else if (op != OP_CMD)
        return;
    else if (kind >= K_RECOVER)
        return;                 /* (a late answer to what timed out; V631: a flush's) */
    else if (kind == K_SETUP) {
        if (setup_i) {
            fault(NET_ERR);
            return;
        }
        setup_i = 1;            /* (ATH: best effort) */
    } else if (kind == K_SELECT)
        fail(s, NET_ERR);
    else if (kind == K_HANGUP)
        s->st = NET_FREE;
    else if (kind == K_ORPHAN)
        orphan = 0;
    done();
}

static void timeout(void)
{
    struct sock *s = osock();
    unsigned char k = kind, o = op;
    done();
    nxt = 0;                    /* (an answer to the one sent ahead may still come: as one late) */
    if (o == OP_PULL) {
        if (pst) {              /* a packet cut short (V632: its rest swallowed when it comes; then AT) */
            recover();
            return;
        }
        llen = 0;
        if (++tries < PULL_TRIES) {
            ++net_stats.xon_retries;
            return;             /* (the next pass: XON again) */
        }
        recover();
        return;
    }
    if (o == OP_CMD) {
        if (k == K_FLUSH) {
            if (pst == 2)
                pst = 0;        /* (V632: the rest not come: lost, not late; else the AT's OK is swallowed) */
            command("AT", K_RECOVER);
            olen = T_RECOVER;
            return;
        }
        if (k == K_SETUP || k == K_RECOVER) {
            fault(gst == NET_SETUP && setup_i == 0 ? NET_ENOMODEM : NET_ETIMEOUT);
            return;
        }
        if (k == K_HANGUP)
            s->st = NET_FREE;
        if (k == K_SELECT)
            fail(s, NET_ETIMEOUT);
        if (k == K_ORPHAN)
            orphan = 0;
    } else
        fail(s, NET_ETIMEOUT);  /* (the connect, or the send) */
    recover();
}

/*---------------------------------------------------------------
  what the modem sends
 ---------------------------------------------------------------*/
static void on_line(void)
{
    struct sock *s;
    unsigned int i;             /* (V630: an id) */
    if (!strcmp(line, "OK")) {
        reply = 1;
        if (op == OP_CMD || op == OP_SEND)
            op_ok();
    } else if (!strcmp(line, "ERROR")
               || (op == OP_CONNECT && (*line == 'B' || (*line == 'N' && line[3] == 'A')))) {
        /* (BUSY, NO ANSWER: the real firmware's answer to an ATC refused
           or a host that is not there, where the emulator says ERROR:
           refused at once, not after the 15 s timeout, V113) */
        reply = 2;
        if (op == OP_CMD || op == OP_SEND || op == OP_CONNECT)
            op_err();
    } else if (!memcmp(line, "CONNECT", 7)) {
        lp = line + 7;
        i = num();
        if (op == OP_CONNECT && i) {
            s = osock();
            if (s->st == NET_DIAL)
                s->st = NET_OPEN;       /* (else closed meanwhile: hung up next) */
            s->id = i;
            cur = i;            /* (ATC leaves the new channel current) */
            pull_t = ser_now() - (T_FRESH + 1);     /* (V631: a pull before its first send: a server that
                                                       closed at once says NO CARRIER, not ERROR to ATT) */
            done();
        } else if (i) {
            orphan = i;         /* (after its timeout: hung up) */
            ++net_stats.orphans;
        }
    } else if (!memcmp(line, "NO CARRIER", 10)) {
        lp = line + 10;
        i = num();
        if (i) {
            s = by_id(i);
            if (s && s->st == NET_CLOSING)
                s->txt = s->txh;        /* (V138: it stays closing, its ATH next: that frees the modem's node) */
            else if (s && s->st != NET_FAILED)
                s->st = NET_EOF;
            if (cur == i)
                cur = 0;
        } else {
            /* no id: which one cannot be told, so all (Packet16) */
            for (s = sk; s != sk + NET_SOCKS; ++s)
                if (s->st == NET_OPEN)
                    fail(s, NET_ECLOSED);
        }
        if (op == OP_PULL)
            answered();         /* (it used up the XON) */
    } else if (*line == 'T') {
        /* (V890) "TLS ERROR <code> <text>": Veranda Zimodem 1.1's reason,
           before its NO ANSWER (ATCS) or ERROR (AT+VTLS=STARTTLS): fail()
           makes that NET_ERR NET_ETLS - code */
        lp = line + 9;
        tlsc = num();
    }
}

unsigned int hv[4];             /* (V677) the last header's numbers, how many: vrresend.s reads them */
unsigned char hn;

/* "[ a b ]", "[ a b c ]", "[ a b c d ]": ch sz | ch sz crc | ch num sz crc
   (ATS45 0, 3 or 4, told apart by the count, as Packet16 does) */
#pragma static-locals(push, on)       /* (V630: smaller) */
static unsigned char header(void)
{
    unsigned char n;
    lp = line + 1;
    for (n = 0;; ++n) {
        while (*lp == ' ')
            ++lp;
        if (*lp == ']')
            break;
        if (n == 4 || *lp < '0' || *lp > '9')
            return 0;
        hv[n] = num();
    }
    if (n < 2)
        return 0;
    hn = n;                     /* (V677: 4, the packet's number in hv[1]: vrresend.s's) */
    pch = hv[0];
    hascrc = n > 2;
    pwant = n == 4 ? hv[2] : hv[1];
    crcw = hv[n - 1];
    plen = 0;
    if (!pwant) {
        ++net_stats.empties;
        net__rshook(RS_TAKE);   /* (V1070: vrresend.s: with a number, a packet, as Zimodem counts them) */
        if (op == OP_PULL) {
            lastempty = 1;
            idle_t = ser_now();
            answered();
        }
        return 1;
    }
    if (pwant > 256) {          /* (corruption, not a big packet; V632: how much follows is
                                   not known: the pull ends, AT, and its OK after it) */
        pwant = 0;
        if (op == OP_PULL) {
            nxt = 0;
            recover();
        }
        return 1;
    }
    pst = 1;
    if (op == OP_PULL)
        olen = T_PKT;           /* (V213: the modem never leaves a packet half way, but
                                   its loop can be held while one is in its serial buffer
                                   (TLS, the Wi-Fi: tests/zimreal.py's --stall); the line
                                   stops, and 0.5 s cut the packet short: NET_EIO) */
    if (net__ahead && op == OP_PULL && !nxt)
        net__ahead();           /* (V210: vrahead.c, the next XON at once) */
    return 1;
}
#pragma static-locals(pop)

static void packet(void)
{
    struct sock *s = by_id(pch);
    unsigned int i, h;
    unsigned char *r;
    pst = 0;
    llen = 0;
    if (op == OP_PULL) {
        lastempty = 0;
        answered();
    }
    if (hascrc && (plen > 255 ? 0 : net_crc8(plen)) != crcw) {    /* (256: the firmware's CRC covers nothing) */
        ++net_stats.badcrc;
        if (s)
            fail(s, NET_EBADCRC);       /* (V677: vrresend.s asks for it again) */
        return;
    }
    ++net_stats.packets;
    if (!s || s->st == NET_FAILED)
        return;                 /* (for a socket closed meanwhile) */
    if (net__rshook(RS_TAKE))
        return;                 /* (V677: vrresend.s: not the one that should come, by its number; pch's) */
    if (RXSZ - 1 - rx_used(s) < plen) {
        fail(s, NET_EIO);       /* (cannot happen: XON only with room) */
        return;
    }
    r = RXBUF(s - sk);
    h = s->rxh;
    i = RXSZ - h;               /* (up to the ring's end, then from its start) */
    if (i > plen)
        i = plen;
    memcpy(r + h, STAGE, i);
    memcpy(r, STAGE + i, plen - i);
    s->rxh = (h + plen) & (RXSZ - 1);
}

static void feed(unsigned char n)
{
    unsigned char *p = raw, c;
    unsigned int t;
    while (n) {
        if (pst) {
            t = pwant < n ? pwant : n;
            if (pst == 1) {
                memcpy(STAGE + plen, p, t);
                plen += t;
            }
            pwant -= t;
            p += t;
            n -= t;
            if (!pwant) {
                if (pst == 1)
                    packet();
                pst = 0;        /* (V632: a cut packet's rest swallowed) */
            }
            continue;
        }
        c = *p++;
        --n;
        if (c == 10) {
            if (trunc) {
                trunc = llen = 0;
                continue;
            }
            if (!llen)
                continue;
            line[llen] = 0;
            llen = 0;
            if (line[0] == '[' && gst == NET_READY && header())
                continue;
            on_line();
        } else if (c == 13) {
        } else if (llen < LINESZ - 1)
            line[llen++] = c;
        else
            trunc = 1;
    }
}

/*---------------------------------------------------------------
  what is sent: the command line, then ATT's payload
 ---------------------------------------------------------------*/
static void push(void)
{
    unsigned char *t;
    struct sock *s;
    while (cmdp < cmdl && ser_txroom())
        ser_byte(cmd[cmdp++]);
    if (op != OP_SEND || cmdp < cmdl)
        return;
    s = osock();
    t = TXBUF(osk);
    while (sendp < sendn && ser_txroom()) {
        ser_byte(t[s->txt]);    /* (V211: its place free at once, so that the */
        ++sendp;                /* next packet is in the ring when this one's OK comes) */
        if (s->txt != s->txh)   /* (V213: unless the ring was emptied under it, by */
            ++s->txt;           /* net_close or NO CARRIER: the rest of the n bytes still
                                   go, the tail stays at the head; it ran past it, and
                                   the ring's old bytes were the next ATT) */
    }
}

/*---------------------------------------------------------------
  what to do next (nothing under way)
 ---------------------------------------------------------------*/
static void schedule(void)
{
    unsigned char i, pull = 0, room = 1;
    signed char snd = -1;
    struct sock *s;
    char *p;
    if (orphan) {
        cmd_id("ATH", orphan, K_ORPHAN);
        return;
    }
    if (net__rshook(RS_SEND))
        return;                 /* (V677: a damaged packet asked again: ATL) */
    for (i = 0; i < NET_SOCKS; ++i) {
        s = &sk[i];
        osk = i;
        if (s->st == NET_CLOSING && s->txh == s->txt) {
            cmd_id("ATH", s->id, K_HANGUP);
            return;
        }
        if (s->st == NET_OPENING) {
            p = strcpy(cmd, "ATC") + 3;
            strcpy(p, HOST(i));         /* (its '"', after V114's S if TLS) */
            if (cmd[3] == '+')
                cmd[2] = ' ';           /* (V415, vrnetcmd.c's: "AT +...": Zimodem skips the space) */
            p += strlen(p);
            *p++ = ':';
            p = put_num(p, s->port);
            *p++ = '"';
            cmdl = p - cmd;
            s->st = NET_DIAL;
            tlsc = 0;           /* (V890: one late, after its dial's timeout, not this one's) */
            start(OP_CONNECT, 0, T_CONNECT);
            return;
        }
        if (s->st == NET_OPEN || s->st == NET_CLOSING) {
            pull = 1;
            if (s->txh != s->txt && snd < 0)
                snd = i;
            if (s->st == NET_OPEN && RXSZ - 1 - rx_used(s) < PKT)
                room = 0;
        }
    }
    /* a send, or a pull (they take turns); (V211) while the pulls bring
       nothing, sends follow one another, a pull every T_SPULL frames */
    /* (V631) and a send only soon after a pull's answer: a channel the
       server has closed gets ERROR to its ATT, and its payload is run as
       AT commands; the pull brings its NO CARRIER first */
    if (snd >= 0 && (ser_now() - pull_t <= T_FRESH || !room || pst)
        && (flip || !room || (lastempty && ser_now() - idle_t < T_SPULL))) {
        flip = 0;
        osk = snd;
        s = osock();
        if (cur != s->id) {
            cmd_id("ATC", s->id, K_SELECT);
            return;
        }
        sendn = s->txh - s->txt;
        if (sendn > PKT)
            sendn = PKT;
        sendp = 0;
        cmd_id("ATT", sendn, 0);
        op = OP_SEND;
        return;
    }
    if (pull && room && !hold && !pst && (!lastempty || ser_now() != idle_t)) {
        flip = 1;
        cmdl = 0;
        start(OP_PULL, 0, T_PULL);
        cmd[0] = XON;           /* (in place of start's CR) */
        ++net_stats.pulls;
    }
}

/* the UART at $9F00 + port at the rate wanted, the modem's rate looked for */
static void __fastcall__ uart_on(unsigned char port)
{
    ser_open(port, ser_div(net_xtal, want), 0);
    ser_sync(net_xtal, want);
}

#pragma static-locals(push, on)       /* (V630: smaller) */
static void step(void)
{
    unsigned char b = RAMBANK, i, n;
    RAMBANK = nbank;
    for (i = 0; i < 8; ++i) {
        n = ser_get(raw, sizeof raw);
        if (!n)
            break;
        feed(n);
    }
    if (gst == NET_SYNC) {
        n = ser_sync_tick(reply);
        reply = 0;
        if (ser_sync_new) {
            ser_sync_new = 0;
            llen = 0;
        }
        if (n == 1) {
            if (hunt == 2)
                ser_save(ser_lo);       /* (V711) the next program goes there at once */
            gst = NET_SETUP;
            setup_i = 0;
        } else if (n == 2) {
            /* (V711) the probe's first UART may be a MIDI card's: the
               next one (never at 31250 baud: vrsync's rates) */
            if (hunt && (n = ser_next(ser_lo)) != 0) {
                hunt = 2;
                uart_on(n);
            } else
                fault(NET_ENOMODEM);
        }
    }
    /* (V211) a deadline only when the ring has been read to its end:
       bytes still waiting there are the answer. After a long pass of the
       program (0.5 s and more: Gemini's picture) with an XON ahead, two
       packets wait, more than these 8 reads take: the second was cut
       short by its deadline (NET_EIO) before its rest was read */
    if (op != OP_NONE && ser_now() - ot > olen && i < 8)
        timeout();
    if (op == OP_NONE && !draining && (gst == NET_SETUP || gst == NET_READY)) {
        if (setup_i < NPROF)
            command(profile[setup_i], K_SETUP);
        else
            schedule();
    }
    push();
    RAMBANK = b;
}
#pragma static-locals(pop)

/* asideVector: the switcher is about to put the program aside. SerIrq
   stops being called next, and a packet that is arriving would overrun
   the FIFO: what is under way that brings more than the FIFO holds (an
   XON's packet, the rest of a payload to send) is finished first, at
   most 0.75 s; nothing new is started. */
static void net_aside(void)
{
    unsigned int t = ser_now();
    draining = 1;
    while ((op == OP_PULL || (op == OP_SEND && sendp < sendn) || cmdp < cmdl) && ser_now() - t < 45)
        step();
    draining = 0;
    ser_aside();
}

/*---------------------------------------------------------------
  the API
 ---------------------------------------------------------------*/
#pragma static-locals(push, on)       /* (V630: smaller) */
signed char __fastcall__ net_start(unsigned char port, unsigned int baud100)
{
    unsigned char b;
    if (gst != NET_OFF)
        net_stop();
    hunt = 0;
    if (!port) {
        port = ser_probe();
        hunt = ser_how == SER_SCAN;
    }
    if (!port || !ser_at(port))
        return NET_ENOCARD;
    rbank = BankAlloc(2);
    if (!rbank)
        return NET_ENOBANKS;
    nbank = rbank + 1;
    ser_rxbank = rbank;
    b = RAMBANK;
    RAMBANK = nbank;
    crc_table();
    RAMBANK = b;
    memset(sk, 0, sizeof sk);
    memset(&net_stats, 0, sizeof net_stats);
    op = OP_NONE;
    cur = orphan = 0;
    pst = llen = trunc = cmdl = cmdp = lastempty = draining = nxt = 0;
    gerr = 0;
    want = baud100 ? baud100 : 576;
    ser_fast = 1;
    intFirstVector = VR_FN(SerIrq);
    asideVector = VR_FN(net_aside);
    uart_on(port);
    gst = NET_SYNC;
    return NET_OK;
}
#pragma static-locals(pop)

#pragma static-locals(push, on)       /* (V630: smaller) */
void net_stop(void)
{
    unsigned int t;
    if (gst == NET_OFF)
        return;
    t = ser_now();
    if (ser_on == 1 && gst != NET_SYNC) {
        /* the payload under way first (else ATH would be part of it) */
        if (gst == NET_READY) {
            while ((cmdp < cmdl || (op == OP_SEND && sendp < sendn)) && ser_now() - t < 30) {
                unsigned char b = RAMBANK;
                RAMBANK = nbank;
                push();
                RAMBANK = b;
            }
        }
        ser_byte('A');          /* (V633: ATH, every channel; ATH0 is the current one only) */
        ser_byte('T');
        ser_byte('H');
        ser_byte(13);
        while (!ser_sent() && ser_now() - t < 30)
            ;
    }
    ser_stop();
    asm("sei");
    intFirstVector = 0;
    asideVector = 0;
    asm("cli");
    ser_asleep = 0;
    BankFree(rbank);
    memset(sk, 0, sizeof sk);
    op = OP_NONE;
    gst = NET_OFF;
}
#pragma static-locals(pop)

void net_poll(void)
{
    if (gst == NET_OFF || gst == NET_FAULT)
        return;
    if (ser_wake()) {           /* (back from the switcher: V91) */
        hold = 1;
        hold_t = ser_now();
    }
    if (hold && ser_now() - hold_t > HOLD)
        hold = 0;
    step();
}

#endif

unsigned char net_state(void)
{
    return gst;
}

signed char net_error(void)
{
    return gerr;
}

signed char __fastcall__ net_open(const char *host, unsigned int port)
{
    unsigned char i, n, c, b;
    char *p;
    struct sock *k;
    if (gst == NET_OFF || gst == NET_FAULT)
        return NET_ESTATE;
    for (n = 0; (c = host[n]); ++n)
        if (n >= 61 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return NET_EBADARG; /* (x16net's rule: no AT command can be smuggled in) */
    if (!n || !port)
        return NET_EBADARG;
    for (i = 0, k = sk; i < NET_SOCKS && k->st != NET_FREE; ++i, ++k)
        ;
    if (i == NET_SOCKS)
        return NET_ENOSOCK;
    memset(k, 0, sizeof *k);
    k->port = port;
    b = RAMBANK;
    RAMBANK = nbank;
    p = HOST(i);                /* (what follows ATC: V114's S for TLS, '"', the host) */
    if (net_tls)
        *p++ = 'S';
    *p++ = '"';
    strcpy(p, host);
    RAMBANK = b;
    k->st = NET_OPENING;
    return i;
}

unsigned char __fastcall__ net_sock(signed char s)
{
    return (unsigned char)s < NET_SOCKS ? sk[s].st : NET_FREE;
}

signed char __fastcall__ net_sockerr(signed char s)
{
    return (unsigned char)s < NET_SOCKS ? sk[s].err : NET_ENOSOCK;
}

unsigned int __fastcall__ net_avail(signed char s)
{
    return (unsigned char)s < NET_SOCKS ? rx_used(&sk[s]) : 0;
}

unsigned int __fastcall__ net_room(signed char s)
{
    return (unsigned char)s < NET_SOCKS ? (unsigned char)(sk[s].txt - sk[s].txh - 1) : 0;
}

int __fastcall__ net_read(signed char s, void *buf, unsigned int n)
{
    struct sock *k;
    unsigned int a, i, t;
    unsigned char *r, *d = buf, b;
    if ((unsigned char)s >= NET_SOCKS || sk[s].st == NET_FREE)
        return NET_ENOSOCK;
    k = &sk[s];
    a = rx_used(k);
    if (!a) {
        if (k->st == NET_FAILED)
            return k->err;
        return k->st == NET_EOF ? NET_ECLOSED : 0;
    }
    if (n > a)
        n = a;
    r = RXBUF(s);
    t = k->rxt;
    i = RXSZ - t;
    if (i > n)
        i = n;
    b = RAMBANK;
    RAMBANK = nbank;
    memcpy(d, r + t, i);
    memcpy(d + i, r, n - i);
    RAMBANK = b;
    k->rxt = (t + n) & (RXSZ - 1);
    return n;
}

int __fastcall__ net_write(signed char s, const void *buf, unsigned int n)
{
    struct sock *k;
    unsigned int i, room;
    unsigned char *w;
    const unsigned char *p = buf;
    unsigned char b;
    if ((unsigned char)s >= NET_SOCKS || sk[s].st == NET_FREE)
        return NET_ENOSOCK;
    k = &sk[s];
    if (k->st == NET_FAILED)
        return k->err;
    if (k->st > NET_OPEN)
        return NET_ECLOSED;
    room = (unsigned char)(k->txt - k->txh - 1);
    if (n > room)
        n = room;
    w = TXBUF(s);
    b = RAMBANK;
    RAMBANK = nbank;
    for (i = 0; i < n; ++i)
        w[k->txh++] = p[i];
    RAMBANK = b;
    return n;
}

void __fastcall__ net_close(signed char s)
{
    struct sock *k;
    if ((unsigned char)s >= NET_SOCKS)
        return;
    k = &sk[s];
    if (k->st == NET_OPEN || k->st == NET_DIAL)
        k->st = NET_CLOSING;    /* (its data out first, or its CONNECT; then ATH) */
    else if ((k->st == NET_FAILED || k->st == NET_EOF) && k->id) {
        /* (the channel may still be there: ATH. After NO CARRIER too
           (V138): Zimodem keeps a client's node, with its
           WiFiClientSecure, until ATH<id> deletes it (zcommand.ino's
           doHangupCommand; sendNextPacket deletes only a server's
           clients), so every connection the far end closed stayed on the
           ESP32's heap. The emulator has freed it: ERROR, also FREE) */
        k->txt = k->txh;
        k->st = NET_CLOSING;
    } else if (k->st != NET_CLOSING)
        k->st = NET_FREE;       /* (opening: never sent) */
}
