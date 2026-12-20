/*
 * hq.c -- Veranda Radio's better sound (DECISIONS V1090-V1099), overlay 7
 * with hqlink.s: an internet station at VERA's rate 42 (16,021.7 Hz,
 * 8,170 bytes a second) where vrnet's packets at 57,600 baud carry rate 21
 * (8,010.9 Hz). Veranda Zimodem's VMP3 1.1 has a session for it
 * (AT+VMP3=<rate>; its MP3.md): the serial line at 460,800 or 230,400 baud
 * and Veranda File Share's kind of frames: the X16 asks, the modem answers
 * with one frame, the next bytes of the station's reply (inet.c's parser
 * takes them as it takes vrnet's). Nothing is sent by the modem on its
 * own, so the X16 reads only while it waits for an answer.
 *
 * vrnet is at rest meanwhile: no connection open, the session begun by
 * hand ("AT+VMP3?", once; "AT+VMP3=460800") with vrser's rings, then the
 * UART is hqlink.s's (ser_on 0) until the goodbye, after which vrnet finds
 * the modem as it left it. hq_on says so: 1 the line is ours, 2 it is ours
 * still because the modem did not answer the goodbye: it goes back to
 * commands by itself 5 s after the last frame it took (VL_IDLE_MS), and
 * nothing is asked of it before.
 *
 * An exchange: 1,024 bytes (V1102; 256 at 230,400), 23 ms with the
 * interrupts off, asked for when the ring has room for its four blocks;
 * an answer that does not come is waited for a few ms a pass of the main
 * loop, the question sent again after 0.1, 0.2, 0.4 and 0.8 s (the same
 * number: the modem gives the same answer again); 3.2 s without one: the
 * link is lost. Then the station is asked again: the first time at the
 * same rate, then at the next one down, last over vrnet at 8 kHz; also one
 * down when most questions have to be asked again (poor), or the ring runs
 * dry twice in a minute though the modem had bytes ready. The ring (5.5 s)
 * plays on meanwhile. RADIO.CFG in the system's data folder keeps the rate
 * that worked, as SHARE.CFG does (V1041): "RD", its number, the stations
 * played well with it; after three the next faster one is tried.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include <vrser.h>
#include "../sysui/sysui.h"
#include "net.h"
#include <vrnetp.h>                     /* (op, sk, pst ... are vrnet's from here on, not net.h's) */

#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVERLAY7")
#pragma bss-name ("OVL7BSS")
#pragma data-name ("OVL7DATA")

/* hqlink.s */
extern unsigned char lk_tx[], lk_rx[];
void __fastcall__ lk_init(unsigned char lo);
void __fastcall__ lk_div(unsigned int d);
void __fastcall__ lk_seal(unsigned char n);
void lk_send(void);
unsigned char __fastcall__ lk_recv(unsigned char slices);
void lk_quiet(void);

extern char url[164];
extern unsigned int net_xtal;

/* the fast link's line rates; number RATES: vrnet at 8 kHz. (V1103) 921,600
   only for the rates above 16 kHz, tried once a run (no9 after it fails) */
#define RATES 3
static const unsigned int baud100[RATES] = { 9216, 4608, 2304 };
static const unsigned int pay[RATES] = { 1024, 1024, 256 };       /* (V1102: 1024, half the turns) */
static unsigned char no9;
#define CFGN 3

#define P_OFF   0
#define P_NET   1                       /* vrnet to come to rest */
#define P_ID    2                       /* AT+VMP3? */
#define P_RATE  3                       /* AT+VMP3=<rate> */
#define P_BUSY  4                       /* ERROR to it: asked again soon */
#define P_SW    5                       /* OK: the new rate in a moment */
#define P_HI    6                       /* the hello and the station's address */
#define P_ON    7
#define P_GONE  8                       /* left on purpose (Alt+Tab, a box): asked again */

static unsigned char ph, cap, ri, cfgr, cfgn, cfg_in, again, dried;
static unsigned char poor;              /* one more for each question asked again, one less for each answered at once */
#define POOR 24
static unsigned char seq, pend, tries, busy, quiet, more;
static unsigned char ll;                /* the modem's line so far, in buf */
static unsigned int t0, sent, first, seen, gapt, good, dt;
#ifdef RD_TEST
static unsigned int resent, worst;      /* (gate radio's: questions asked again; the longest wait) */
#endif
static unsigned int rp, rn;             /* lk_rx's bytes not given yet */


/*---------------------------------------------------------------
  RADIO.CFG
 ---------------------------------------------------------------*/
static unsigned char cfg_open(unsigned char mode)
{
    strcpy((char *)buf, VR_DATAPATH "RADIO.CFG");   /* (in main RAM: the kernel reads it) */
    return FOpen(buf, mode);
}

/* (V1100) "RD", the line's rate, the stations played with it, the sound's
   rate chosen (VERA's: a file without it, 16 kHz) */
void hq_save(void)
{
    unsigned char h = cfg_open('w');
    if (h >= 2 && h <= 4) {
        buf[0] = 'R';
        buf[1] = 'E';                   /* (V1103: "RD" counted from 460,800) */
        buf[2] = cfgr;
        buf[3] = cfgn;
        buf[4] = hq_rate;
        buf[5] = hq_fmt;                /* (V1105) */
        FWrite(h, buf, 6);
        FClose(h);
    }
}

static void cfg_put(unsigned char n)
{
    cfgn = n;
    cfgr = ri;
    hq_save();
}

static void cfg_get(void)
{
    unsigned char h = cfg_open('r'), n, i;
    cfg_in = 1;
    if (h < 2 || h > 4)
        return;
    n = FRead(h, buf, 6);
    if (n >= 4 && buf[0] == 'R' && buf[1] == 'D' && buf[2] < RATES)
        ++buf[2];
    if (n >= 4 && buf[0] == 'R' && (buf[1] == 'D' || buf[1] == 'E') && buf[2] <= RATES) {
        ri = cfgr = buf[2];
        cfgn = buf[3];
        for (i = 0; n >= 5 && i < HQ_PICKS; ++i)
            if (hq_rates[i] == buf[4])
                hq_rate = buf[4];
        if (n == 6 && buf[5] >= 1 && buf[5] <= 3)
            hq_fmt = buf[5];
    }
    FClose(h);
    if (ri && cfgn >= CFGN) {           /* (the next faster one, once) */
        cfg_put(0);
        --ri;
    }
}

void hq_cfg(void)
{
    if (!cfg_in)
        cfg_get();
}

/* the sound's rate asked for over the link */
static unsigned char vrate(void)
{
    return hq_down ? HQ_VRATE : hq_rate;
}

/* (V1105) and its format: 1 IMA4, 2 PCM8, 3 PCM16; plain: 16 kHz IMA4 */
static unsigned char vfmt(void)
{
    return hq_down ? 1 : hq_fmt;
}

static unsigned char plain(void)
{
    return vrate() == HQ_VRATE && vfmt() == 1;
}

/*---------------------------------------------------------------
  the line
 ---------------------------------------------------------------*/
/* the line vrnet's again: 57,600 baud, what came thrown away */
static void line_back(void)
{
    asm("sei");
    lk_div(ser_div(net_xtal, 576));
    ser_rxtail = ser_rxhead;
    ser_txtail = ser_txhead;
    ser_on = 1;
    asm("cli");
    hq_on = 0;
}

static void wait_f(unsigned char n)
{
    unsigned int t = ser_now();
    while ((unsigned int)(ser_now() - t) < n)
        ;
}

static void puts_ser(const char *s)
{
    while (*s)
        ser_byte(*s++);
}

/* a command to the modem (the rate's number after it), its answer from here on */
static void cmd(unsigned char p, const char *s)
{
    char n[12];
    ser_rxtail = ser_rxhead;
    ll = 0;
    puts_ser(s);
    if (p == P_RATE) {
        *ui_num(n, baud100[ri]) = 0;
        puts_ser(n);
        puts_ser("00");
    }
    ser_byte(13);
    ph = p;
    t0 = ser_now();
}

/* is s in what came? */
static unsigned char has(const char *s)
{
    unsigned char i, k;
    for (i = 0; i < ll; ++i) {
        for (k = 0; s[k] && buf[i + k] == s[k]; ++k)
            ;
        if (!s[k])
            return 1;
    }
    return 0;
}

/* 0 no answer yet, 1 OK, 2 ERROR, 3 none in n frames */
static unsigned char answer(unsigned int n)
{
    ll += ser_get(buf + ll, 200 - ll);
    buf[ll] = 0;
    if (has("OK\r"))
        return 1;
    if (has("ERROR\r"))
        return 2;
    return (unsigned int)(ser_now() - t0) > n ? 3 : 0;
}

static const unsigned char wt[4] = { 6, 12, 24, 48 };

/* the frame in lk_tx (type c, n bytes of payload) to go */
static void ask(unsigned char c, unsigned char n)
{
    lk_tx[1] = c;
    lk_tx[2] = ++seq;
    lk_seal(n);
    pend = 1;
    tries = 0;
    lk_send();
    sent = first = ser_now();
}

/* the answer to it: 0 not yet, 1 in lk_rx, 2 lost (3.2 s; or poor: most
   questions asked again) */
static unsigned char got(void)
{
    unsigned char r, n;
    for (n = 0; n < 5; ++n) {
        r = lk_recv(tries ? 1 : 3);
        if (r == 1) {
            if (lk_rx[2] == seq) {      /* (an older one, sent again: the next may be ours) */
                pend = 0;
                if (!tries && poor)
                    --poor;
#ifdef RD_TEST
                if ((unsigned int)(ser_now() - first) > worst)
                    worst = ser_now() - first;
#endif
                return 1;
            }
            continue;
        }
        if (r)
            lk_quiet();                 /* (damaged: asked again at once) */
        else if ((unsigned int)(ser_now() - sent) < wt[tries > 3 ? 3 : tries])
            return 0;
        if (++poor >= POOR || (tries >= 3 && (unsigned int)(ser_now() - first) > 190)) {
            pend = 0;
            return 2;
        }
        if (tries < 255)
            ++tries;
#ifdef RD_TEST
        ++resent;
#endif
        lk_send();
        sent = ser_now();
    }
    return 0;
}

/* goodbye: the modem back to commands, or hq_on 2 */
static void bye(void)
{
    unsigned char n;
    poor = 0;
    ask('B', 0);
    for (n = 0; n < 24; ++n) {          /* (0.4 s at most) */
        if (got() == 1) {
            if (lk_rx[1] != 'b')
                break;
            wait_f(4);                  /* (the modem changes the rate 20 ms after it) */
            line_back();
#ifdef RD_TEST
            t_saynum("RD HQ FRAMES ", good);
            t_saynum("RD HQ RESENT ", resent);
            t_saynum("RD HQ WORST ", worst);
#endif
            LOG("RD HQ BYE", 0);
            return;
        }
    }
    pend = 0;
    hq_on = 2;
    LOG("RD HQ NO BYE", 0);
}

/* (hq_on 2) the modem has gone back by itself? */
void hq_left(void)
{
    if ((unsigned int)(ser_now() - sent) > 330)
        line_back();
}

static void step(void);

/* the session ended (the station stopped, another one, a search): the
   line vrnet's again, or nearly (hq_on 2) */
void hq_out(void)
{
    unsigned int t = ser_now();
    if (hq_on == 1) {
        /* (the modem in the middle of a command, or just about to change
           its rate: that first) */
        while (hq_on == 1 && (ph == P_ID || ph == P_RATE || ph == P_SW) && (unsigned int)(ser_now() - t) < 150)
            step();
        if (hq_on == 1) {
            if (ph == P_BUSY)
                hq_on = 0;
            else
                bye();
        }
    }
    if (ph == P_ON || ri == RATES) {    /* (a minute or so played well: counted) */
        if (st_ticks > (ri == RATES ? 950 : 1900)) {
            if (ri != cfgr)
                cfg_put(0);             /* (the faster one tried again: it holds) */
            else if (ri && cfgn < CFGN)
                cfg_put(cfgn + 1);
        }
    }
    ph = P_OFF;
}

/* left whole before Alt+Tab, a box or the end (the interrupt stops next):
   5.5 s at most, when the modem does not answer */
void hq_end(void)
{
    unsigned char p = ph;
    hq_out();
    while (hq_on)
        hq_left();
    if (p)
        ph = P_GONE;
}

/* the link lost: the station asked again, at the next rate down when
   down is set */
static void lost(unsigned char down)
{
    const char *m = "The link to the modem broke: asking again";
    if (hq_on == 1 && ph >= P_SW)
        bye();
    else if (hq_on == 1) {              /* (no answer to AT+VMP3=: the modem may be waiting for our hello) */
        ser_on = 0;
        lk_init(ser_lo);
        sent = ser_now();
        hq_on = 2;
    }
    if (down && !ri) {                  /* (V1103: 921,600 first to go, the sound's rate kept) */
        ri = no9 = 1;
        again = dried = 0;
        cfg_put(0);
        m = "The line to the modem is unsteady: a slower one";
    } else if (down && !plain()) {      /* (V1100: 16 kHz 4-bit next, the line's rate as it was) */
        hq_down = 1;
        again = dried = 0;
        m = "The X16 or the line did not keep up: 16 kHz 4-bit sound";
    } else if (down) {
        ++ri;
        again = dried = 0;
        cfg_put(0);
        m = ri == RATES ? "The line to the modem is unsteady: 8 kHz sound" : "The line to the modem is unsteady: a slower one";
    } else if (!quiet)
        again = 1;
    if (!quiet) {
        LOG("RD HQ LOST", m);
        strcpy(msg, m);
    }
    ph = P_OFF;
    hq_n = quiet ? HQ_QUIET : HQ_LOST;
}

/*---------------------------------------------------------------
  a station over the fast link
 ---------------------------------------------------------------*/
/* url asked for (inet.c's ask); hq_n HQ_NONE at once when the link is not
   to be used */
void hq_ask(void)
{
    if (!cfg_in)
        cfg_get();
    if (plain()) {                      /* (V1103: 921,600 for the higher rates and formats alone) */
        if (!ri)
            ri = 1;
    } else if (ri == 1 && !no9)
        ri = 0;
    hq_n = cap == 2 || ri == RATES ? HQ_NONE : 0;
    if (hq_n)
        return;
    ph = P_NET;
    t0 = seen = ser_now();
    gapt = t0 - 1000;
    pend = quiet = busy = more = poor = 0;
    good = 0;
#ifdef RD_TEST
    resent = worst = 0;
#endif
    rp = rn = 0;
}

/* vrnet at rest: no connection, no command under way */
static unsigned char at_rest(void)
{
    unsigned char i;
#ifdef WIZFI360
    return 0;                           /* (AT+VMP3 is Veranda Zimodem's) */
#endif
    if (hq_on || net_state() != NET_READY || op || pst || orphan || !ser_sent())
        return 0;
    for (i = 0; i < NET_SOCKS; ++i)
        if (sk[i].st != NET_FREE)
            return 0;
    return 1;
}

static void none(void)
{
    hq_on = 0;
    ph = P_OFF;
    hq_n = HQ_NONE;
}

static void step(void)
{
    unsigned char r, n;
    unsigned int t = ser_now();
    switch (ph) {
    case P_NET:
        if (at_rest()) {
            hq_on = 1;
            if (cap)
                cmd(P_RATE, "AT+VMP3=");
            else
                cmd(P_ID, "AT+VMP3?");
        } else if ((unsigned int)(t - t0) > 900)
            none();
        break;
    case P_ID:                          /* "VMP3 1.1 ... LINK 921600" */
        r = answer(120);
        if (!r)
            break;
        if (r == 3 && !busy) {
            busy = 1;
            cmd(P_ID, "AT+VMP3?");
            break;
        }
        busy = 0;
        if (r == 1 && has("LINK ")) {
            cap = 1;
            cmd(P_RATE, "AT+VMP3=");
        } else {
            if (r != 3)
                cap = 2;
            LOG("RD HQ NONE", 0);
            none();
        }
        break;
    case P_RATE:
        r = answer(150);
        if (r == 1) {
            ph = P_SW;
            t0 = ser_now();
        } else if (r == 2) {            /* (the station before not ended yet, or no Wi-Fi) */
            ph = P_BUSY;
            t0 = ser_now();
        } else if (r)
            lost(0);
        break;
    case P_BUSY:
        if ((unsigned int)(t - t0) < (busy < 4 ? 15 : 60))
            break;
        if (++busy > 14) {
            hq_on = 0;
            ph = P_OFF;
            hq_n = HQ_BUSY;
        } else
            cmd(P_RATE, "AT+VMP3=");
        break;
    case P_SW:
        if ((unsigned int)(t - t0) < 4)
            break;
        ser_on = 0;
        lk_init(ser_lo);
        lk_div(ser_div(net_xtal, baud100[ri]));
        ph = P_HI;
        lk_tx[5] = 1;                   /* the protocol's version */
        lk_tx[6] = (unsigned char)pay[ri];
        lk_tx[7] = (unsigned char)(pay[ri] >> 8);
        lk_tx[8] = vrate();
        lk_tx[9] = vfmt();              /* 1 IMA ADPCM (V1105: 2 PCM8, 3 PCM16) */
        n = strlen(url);
        memcpy(lk_tx + 10, url, n);
        ask('H', 5 + n);
        break;
    case P_HI:
        r = got();
        if (r == 2)
            lost(1);                    /* (it took the rate and is not heard at it) */
        else if (r) {
            if (lk_rx[6] && !plain()) {
                /* (V1100: the rate chosen not taken: 16 kHz, said so) */
                hq_down = 1;
                hq_out();
                strcpy(msg, "The modem did not take that sound setting: 16 kHz 4-bit");
                LOG("RD HQ RATE", msg);
                hq_n = HQ_LOST;
                break;
            }
            if (lk_rx[6]) {             /* (not begun: vrnet's way says why) */
                hq_out();
                hq_n = HQ_NONE;
                break;
            }
            LOG("RD HQ LINK", !ri ? "921600" : ri == 1 ? "460800" : "230400");
            ph = P_ON;
        }
        break;
    case P_GONE:
        quiet = 1;
        lost(0);
        break;
    }
}

/* (inet.c, when it can take bytes) hq_n: the reply's next bytes, put into
   buf, or 0, or a HQ_* */
void hq_read(void)
{
    unsigned char r;
    unsigned int t = ser_now(), k;
    hq_n = 0;
    if ((unsigned int)(t - seen) > 60)
        gapt = t;                       /* (the main loop was held: what went wrong is not the line's) */
    seen = t;
    if (ph != P_ON) {
        step();
        return;
    }
    for (r = 0; r < 2 && rp >= rn; ++r) {
        if (!pend) {
            if (pay[ri] <= 256) {       /* (230,400: as before V1102; the gate's hqdown fell behind with the rules below) */
                if (!more && (unsigned int)(t - dt) < 2)
                    return;             /* (nothing was ready: a moment's rest) */
            } else {
                if (more < 8 && (unsigned int)(t - dt) < 6)
                    return;             /* (V1102: less than an answer was ready: 0.1 s for it to gather, not many small answers) */
                if (!paused && (unsigned char)(pcm_pages - (unsigned char)(pcm_head - pcm_tail)) < 4)
                    return;             /* (V1102: asked when a whole answer's 4 blocks fit: fewer turns) */
                if (pcm_on && !pcm_full && (unsigned char)(pcm_head - pcm_tail) >= 4 && (unsigned int)(ser_now() - dt) < 6)
                    return;             /* (V1104: VERA's FIFO full again before the interrupts are off 23 ms for the next answer) */
            }
            *(unsigned int *)(lk_tx + 5) = pay[ri];
            ask('G', 2);
        }
        switch (got()) {
        case 0:
            return;
        case 2:
            quiet = poor < POOR && (unsigned int)(ser_now() - gapt) < 400;
            lost(poor >= POOR || (again && !quiet));
            return;
        }
        if (++good == 900)
            again = dried = 0;          /* (a minute well since the last time) */
        more = lk_rx[5];
        dt = ser_now();
        pcm_full = 0;
        if (lk_rx[1] == 'e') {
            hq_n = HQ_END;
            return;
        }
        if (lk_rx[1] != 'd') {
            more = 0;
            return;
        }
        rp = 6;
        rn = 5 + *(unsigned int *)(lk_rx + 3);
    }
    k = rn - rp;
    if (k > 256)
        k = 256;
    memcpy(buf, lk_rx + rp, k);
    rp += k;
    hq_n = k;
}

/* the ring ran dry while the station played: the line's fault when the
   modem had bytes ready or an answer was awaited (not the station's, not
   a main loop that was held): the second time within a minute the next
   rate down (once may be the modem held for a second) */
void hq_dry(void)
{
    hq_n = 0;
    if (ph == P_ON && (more || pend) && (unsigned int)(ser_now() - gapt) > 400) {
        LOG("RD HQ SLOW", 0);
        if (dried)
            lost(1);
        else {
            dried = 1;
            good = 0;
        }
    }
}

/*---------------------------------------------------------------
  a station's status, in words (inet.c's; here since V1097)
 ---------------------------------------------------------------*/
extern unsigned char hdr[32];

static const char *const vmstat[] = { "", "", "The modem could not reach the station", "",
    "", "The stream is damaged", "The modem is short of memory", "", "The modem did not take the request",
    "", "The station did not answer" };

void vm_why(void)
{
    const char *m = "The modem could not play the station";
    unsigned char st = hdr[3], detail = hdr[26];
    if (st == 1) {
        strcpy(msg, "The station answered ");
        ui_num(msg + 21, hdr[24] | hdr[25] << 8);
        return;
    }
    if (st == 4)
        m = detail == 1 ? "An AAC station: only MP3 stations play" :
            detail == 2 ? "An Ogg station: only MP3 stations play" :
            detail == 3 ? "An HLS station: only MP3 streams play" :
            detail == 5 ? "The playlist names no station" : "No MP3 in the station's stream";
    else if (st == 13)
        m = "Stopped";
    else if (st >= 2 && st <= 11 && vmstat[st - 1][0])
        m = vmstat[st - 1];
    strcpy(msg, m);
}
