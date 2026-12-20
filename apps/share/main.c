/* Veranda File Share (DECISIONS V940-V959): the card shared with a PC on
   the network, through the Wi-Fi card's optional firmware (Veranda
   Zimodem 1.2, AT+VFILE: its FILES.md). The modem runs a small web
   server; this program does the card's part of every request: listings,
   files read and written, folders, names, deletions.

   1. the modem found (vrser: probe, its rate at 57600: ser_sync), its
      firmware asked (AT+VFILE?);
   2. a fast link asked for (AT+VFILE=460800, then 230400, 115200, 57600:
      the first whose hello comes back; the modem goes back to its old
      rate 3 s after a hello that did not come); the start at the rate
      that worked last time (SHARE.CFG, V1041);
   3. the session: a poll every few frames, each request done a step per
      pass of the main loop (a frame and a block of the card), so the
      window, the close box and Esc keep working;
   4. Stop: goodbye, the modem's old rate, the desktop.
   A session whose link is lost at a rate (16 tries of a frame) falls back
   to the next slower one (V1040): goodbye (or the modem's 10 s), its
   rate found again as at the start, AT+VFILE= the next rate.

   The card's safety: an upload goes to ~SHARE.TMP in its folder and takes
   the name only when all of it came and its CRC-32 matches (the modem's,
   and the PC's when it sent one): vr_commit, so the old file goes only
   once the new one has its name; a cut transfer leaves no file behind.
   The task files of programs put aside (/VERANDA/.SYSTEM/TASKS) and those
   programs' own files are not changed. Names come in the card's bytes
   (the firmware turns UTF-8 into Veranda's set, ISO-8859-16, the
   bytes Veranda's Save boxes give a name and CMDR-DOS keeps as they are) and are checked
   again here.

   MIT licence (see LICENSE). */
#include <string.h>
#include <stdlib.h>
#include <veranda.h>
#include <vr.h>
#include <theme.h>
#include <vrwin.h>
#include <vrser.h>
#include <vrsave.h>
#include <vralert.h>

#define APP "Veranda File Share"
extern const unsigned char vr_icon[128];

/*---------------------------------------------------------------- link.s */
extern unsigned char lk_tx[], lk_rx[];
extern unsigned long lk_c;
extern unsigned char lk_t0[256], lk_t1[256], lk_t2[256], lk_t3[256];
void __fastcall__ lk_init(unsigned char lo);
void __fastcall__ lk_setdiv(unsigned int d);
void __fastcall__ lk_send(unsigned int n);
unsigned int lk_recv(void);
void lk_drain(void);
void __fastcall__ lk_crc(const void *p, unsigned int n);

#define TP (lk_tx + 5)                  /* a frame's payload, to send */
#define RP (lk_rx + 5)                  /* the answer's */

/* the X16's results (the firmware's vfile.h) */
enum { S_OK, S_NOTFOUND, S_EXISTS, S_BADPATH, S_PROTECTED, S_CARD, S_CRC, S_ABORTED,
       S_NOTEMPTY, S_FULL, S_TOOLONG, S_BUSY, S_NOTDIR, S_ISDIR };

#define TEMP "~SHARE.TMP"
#define TRIES 16                        /* a frame sent again, then the link is lost */

/*---------------------------------------------------------------- state */
enum { ST_START, ST_SYNC, ST_E0, ST_ASK, ST_RATE, ST_RUN, ST_FAIL, ST_DROP };
static unsigned char state, rbank, lo, ri;
static unsigned int maxpay, t0, lastx, lastdraw;
static unsigned long maxbaud;
static unsigned char seq, again_recent, linkdown, waitw;
static unsigned char tries = TRIES;    /* (the hello: fewer, inside the modem's 3 s) */
static unsigned int rlen;
static unsigned long again, up, down;
static char pin[8], ip[48], line[96], msg[100], path[212], tmp2[212];
static unsigned char ll;
static const unsigned long rates[4] = { 460800UL, 230400UL, 115200UL, 57600UL };
static unsigned long rate;
/* (V1041) SHARE.CFG: "SH", the rates[] index that worked, the clean
   sessions at it since (CFGN of them below the top: one start a step up) */
#define CFGN 3
static unsigned char cfg[4] = { 'S', 'H', 0, 0 };
static unsigned char ri0, resync, okops;
static unsigned int lastdata;

/* the operation under way */
static unsigned char op, opid, opfl, oph, opphase;
static unsigned long opsize, opdone, opcrc, opoff, theircrc;
static char *opname;
#define buf lk_rx                       /* (SUM's reads, 1 KB: done before its W frame) */
static unsigned char de[128];           /* a listing's line (DirNext) */
static unsigned char task[TASK_REC];
static char prot[TASK_MAX][TASK_NOTE_LEN + 4];
static unsigned char nprot;

/*---------------------------------------------------------------- the window */
static struct vrwin win = { 8, 5, 64, 46, 0, 2, VW_CLOSE | VW_FRAME | VW_SHADOW };
static unsigned int left, right, top, bottom;
#define LOGN 8
static char logl[LOGN][72];
static unsigned char logn;
static unsigned int stopx0, stopx1, stopy0, stopy1;

#ifdef SH_TEST
static char tl[140];
static void t_say(const char *a, const char *b)
{
    strcpy(tl, "SH ");
    strncat(tl, a, 60);
    if (b)
        strncat(tl, b, 70);
    LogText(tl);
}

/* the screen into the card's top folder (tests/ftp_shot.py makes a PNG):
   480 rows of 80 bytes, 60 rows of 80 card colours, 16 palette entries */
static unsigned char row[80];
static void snap(const char *name)
{
    unsigned char h, keep = dispBufferOn, x, y, i, b;
    unsigned int r;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    h = FOpen(tl, 'w');
    if (h < 2)
        return;
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        b = *(volatile unsigned char *)0;
        ReadRow(row, 0, 80, r);
        *(volatile unsigned char *)0 = b;
        FWrite(h, row, 80);
    }
    for (y = 0; y < 60; ++y) {
        for (x = 0; x < 80; ++x) {
            b = *(volatile unsigned char *)0;
            row[x] = GetCardColor(x, y);
            *(volatile unsigned char *)0 = b;
        }
        FWrite(h, row, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 32; ++i)
        row[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, row, 32);
    FClose(h);
    dispBufferOn = keep;
}
static unsigned char failquit;
#else
#define t_say(a, b)
#endif

static void num(char *o, unsigned long v)
{
    ultoa(v, o, 10);
}

static void clear(unsigned int y0, unsigned int y1)
{
    SetPattern(0);
    WRectangle(left + 2, y0, right - 2, y1);
}

static void text(const char *s, unsigned int y, unsigned char bold)
{
    UseFont(FONT_UI);
    currentMode = bold ? SET_BOLD : 0;
    WPutString((void *)s, left + 14, y);
    currentMode = 0;
    UseSystemFont();
}

/* the body's lines */
#define Y_A    (top + 18)
#define Y_URL  (top + 40)
#define Y_PIN  (top + 62)
#define Y_TOOL (top + 84)
#define Y_STAT (top + 116)
#define Y_BAR  (top + 124)
#define Y_LOG  (top + 158)

static void draw_log(void)
{
    unsigned char i;
    clear(Y_LOG - 12, Y_LOG + LOGN * 14);
    for (i = 0; i < logn; ++i)
        text(logl[i], Y_LOG + i * 14, 0);
}

/* a line at the log's end (the others moved up: ScrollRect, not drawn
   again: the UI font's text is some 60 ms a line) */
static void say(const char *a, const char *b)
{
    if (logn == LOGN) {
        memmove(logl[0], logl[1], sizeof logl[0] * (LOGN - 1));
        --logn;
        ScrollRect(win.x + 1, win.w - 2, Y_LOG - 11, Y_LOG + (LOGN - 1) * 14 + 3, -14, 0);
    }
    strncpy(logl[logn], a, 71);
    if (b)
        strncat(logl[logn], b, 71 - strlen(logl[logn]));
    clear(Y_LOG + logn * 14 - 11, Y_LOG + logn * 14 + 3);
    text(logl[logn], Y_LOG + logn * 14, 0);
    ++logn;
    t_say("LOG ", logl[logn - 1]);
}

static void status(const char *s)
{
    clear(Y_STAT - 12, Y_STAT + 3);
    text(s, Y_STAT, 0);
}

static void bar(unsigned long a, unsigned long b)
{
    unsigned int w = right - left - 30, f;
    WFrameRectangle(0xFF, left + 14, Y_BAR, left + 14 + w, Y_BAR + 10);
    f = b ? (unsigned int)((a >> 4) * (w - 2) / ((b >> 4) + 1)) : 0;
    SetPattern(1);
    if (f)
        WRectangle(left + 15, Y_BAR + 1, left + 15 + f, Y_BAR + 9);
    SetPattern(0);
    WRectangle(left + 16 + f, Y_BAR + 1, left + 13 + w, Y_BAR + 9);
}

static void draw_stop(void)
{
    stopx0 = right - 130;
    stopx1 = right - 16;
    stopy0 = bottom - 30;
    stopy1 = bottom - 10;
    SetPattern(0);
    WRectangle(stopx0, stopy0, stopx1, stopy1);
    WFrameRectangle(0xFF, stopx0, stopy0, stopx1, stopy1);
    UseFont(FONT_UI);
    WPutString(state == ST_FAIL ? "Close" : "Stop sharing", stopx0 + 16, stopy1 - 6);
    UseSystemFont();
}

static void draw_counts(void)
{
    static char l[40], r[48];
    strcpy(l, "Link ");
    num(l + 5, rate);
    strcat(l, " baud");
    strcpy(r, "To the X16 ");
    num(r + strlen(r), up >> 10);
    strcat(r, " KB, from it ");
    num(r + strlen(r), down >> 10);
    strcat(r, " KB");
    vr_win_status(&win, state == ST_RUN ? l : "", r);
}

static void draw_head(void)
{
    clear(Y_A - 12, Y_TOOL + 4);
    if (state != ST_RUN)
        return;
    text("Open this address in a web browser on a PC on the same network:", Y_A, 0);
    strcpy(msg, "http://");
    strcat(msg, ip);
    if (strcmp(msg + strlen(msg) - 3, ":80") == 0)
        msg[strlen(msg) - 3] = 0;
    strcat(msg, "/");
    text(msg, Y_URL, 1);
    strcpy(msg, "PIN  ");
    strcat(msg, pin);
    text(msg, Y_PIN, 1);
    text("Or x16share.py on the PC (in the card's PC folder): ls, get, put, backup, push.", Y_TOOL, 0);
}

static void draw_all(void)
{
    SetPattern(0);
    WRectangle(0, 0, 639, 479);
    theme_rect(0, 80, 2, 58, theme.desk);
    vr_win(&win, APP);
    left = win.x * 8 + 1;
    right = (win.x + win.w) * 8 - 2;
    top = vr_win_top(&win);
    bottom = vr_win_bottom(&win);
    draw_head();
    draw_log();
    draw_stop();
    draw_counts();
}

/*---------------------------------------------------------------- frames */
static void crc_init(void)
{
    unsigned int i;
    unsigned char k;
    unsigned long c;
    for (i = 0; i < 256; ++i) {
        c = i;
        for (k = 0; k < 8; ++k)
            c = (c & 1) ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        lk_t0[i] = (unsigned char)c;
        lk_t1[i] = (unsigned char)(c >> 8);
        lk_t2[i] = (unsigned char)(c >> 16);
        lk_t3[i] = (unsigned char)(c >> 24);
    }
}

static unsigned long crc_of(const unsigned char *p, unsigned int n)
{
    lk_c = 0xFFFFFFFFUL;
    lk_crc(p, n);
    return ~lk_c;
}

static void put32(unsigned char *p, unsigned long v)
{
    memcpy(p, &v, 4);                   /* (the 6502: low byte first) */
}

static unsigned long get32(const unsigned char *p)
{
    unsigned long v;
    memcpy(&v, p, 4);
    return v;
}

/* (V1061) why the last exchange failed, for the log: its type, length,
   tries, ticks; the tries that got nothing, a cut frame, an old seq, a bad
   CRC; the first bytes of the first wrong answer and their count */
static unsigned char xty, xtr, xs[4], xb[4], xsaid;
static unsigned int xn, xt, xbn;

/* one exchange: n bytes of payload at TP; the answer's type (its payload
   at RP, rlen bytes), or 0: none came whole after TRIES */
static unsigned char xchg(unsigned char type, unsigned int n)
{
    unsigned char t, k;
    unsigned int r, len;
    unsigned long c;
    unsigned int ts = ser_now();
    ++seq;
    lk_tx[0] = 'V';
    lk_tx[1] = type;
    lk_tx[2] = seq;
    lk_tx[3] = (unsigned char)n;
    lk_tx[4] = n >> 8;
    put32(lk_tx + 5 + n, crc_of(lk_tx + 1, n + 4));
    xty = type;
    xn = n;
    xbn = 0;
    memset(xs, 0, 4);
    for (t = 0; t < tries; ++t) {
        lk_drain();
        lk_send(n + 9);
        r = lk_recv();
        k = 0;                          /* (nothing came) */
        if (r) {
            k = 1;                      /* (cut short, or not a frame) */
            len = lk_rx[3] | (lk_rx[4] << 8);
            if (r == len + 9) {
                k = 2;                  /* (an old seq) */
                if (lk_rx[2] == seq) {
                    c = crc_of(lk_rx + 1, len + 4);
                    if (memcmp(&c, lk_rx + 5 + len, 4) == 0) {
                        rlen = len;
                        lastx = ser_now();
                        xtr = 0;
                        return lk_rx[1];
                    }
                    k = 3;              /* (its CRC wrong) */
                }
            }
            if (!xbn) {
                xbn = r;
                memcpy(xb, lk_rx, 4);
            }
        }
        ++xs[k];
        ++again;
        again_recent = 8;
        if (ser_now() - ts > 480)
            break;                      /* (8 s at most: the modem's own limit is 10) */
    }
    xtr = t < tries ? t + 1 : t;        /* (V1061) */
    xt = ser_now() - ts;
    linkdown = 1;
    return 0;
}

/* (V1061) msg's end: a text, a number */
static void adds(const char *t)
{
    strcat(msg, t);
}

static void addn(unsigned int v)
{
    utoa(v, msg + strlen(msg), 10);
}

/* (V1061) the log's lines for an exchange that went wrong: got, the
   answer's type when one came whole (else 0: xchg's counts) */
static void xwhy(unsigned char got)
{
    unsigned char i;
    static const char *const kn[4] = { ": none ", ", cut ", ", old ", ", CRC " };
    if (xsaid)
        return;
    xsaid = 1;
    strcpy(msg, "  X ");
    msg[2] = xty;
    addn(xn);
    adds(" bytes, ");
    if (got) {
        adds("the card answered ?");
        msg[strlen(msg) - 1] = got;
    } else {
        addn(xtr);
        adds(" tries in ");
        addn(xt / 60);
        adds(".");
        addn(xt % 60 / 6);
        adds(" s");
        for (i = 0; i < 4; ++i) {
            adds(kn[i]);
            addn(xs[i]);
        }
        if (xbn) {
            say(msg, 0);
            strcpy(msg, "  the first wrong answer: ");
            addn(xbn);
            adds(" bytes");
            for (i = 0; i < 4 && i < xbn; ++i) {
                adds(" ");
                utoa(xb[i], msg + strlen(msg), 16);
            }
        }
    }
    say(msg, 0);
}

/*---------------------------------------------------------------- the AT commands (vrser's ring) */
static void at(const char *s)
{
    while (*s)
        ser_byte(*s++);
    ser_byte(13);
}

/* 1 when a line has come into line[] (the echo of a command skipped) */
static unsigned char getln(void)
{
    unsigned char c;
    while (ser_get(&c, 1)) {
        if (c == 13 || c == 10) {
            if (!ll)
                continue;
            line[ll] = 0;
            ll = 0;
            if ((line[0] == 'A' || line[0] == 'a') && (line[1] == 'T' || line[1] == 't'))
                continue;
            return 1;
        }
        if (ll < sizeof line - 1)
            line[ll++] = c;
    }
    return 0;
}

static void fail(const char *a, const char *b)
{
    state = ST_FAIL;
    draw_stop();
    status(a);
    if (b)
        say(b, 0);
    t_say("FAIL ", a);
#ifdef SH_TEST
    failquit = 1;
#endif
}

static unsigned int divof(unsigned long r)
{
    return (unsigned int)(921600UL / r);
}

/* (V1041) the rate that worked: SHARE.CFG in the system's folder */
static void cfg_put(unsigned char g, unsigned char n)
{
    unsigned char h;
    if (cfg[2] == g && cfg[3] == n)
        return;
    cfg[2] = g;
    cfg[3] = n;
    strcpy(tmp2, VR_DATAPATH "SHARE.CFG");
    h = FOpen(tmp2, 'w');
    if (h >= 2) {
        FWrite(h, cfg, 4);
        FClose(h);
    }
}

static void cfg_get(void)
{
    unsigned char h = FOpen(VR_DATAPATH "SHARE.CFG", 'r');
    if (h < 2)
        return;
    if (FRead(h, tmp2, 4) == 4 && tmp2[0] == 'S' && tmp2[1] == 'H' && tmp2[2] < 4 && tmp2[3] <= CFGN)
        memcpy(cfg, tmp2, 4);
    FClose(h);
}

/* the UART at 57600 and vrser's ring again; 1 when the modem answers
   AT there (ser_sync left it at 57600: the rate the mode goes back to) */
static unsigned char back_at(void)
{
    unsigned char t;
    asm("sei");
    ser_setdiv(divof(57600UL));
    ser_rxtail = ser_rxhead;
    ser_on = 1;
    asm("cli");
    for (t = 0; t < 3; ++t) {
        unsigned int w = ser_now();
        ll = 0;
        at("AT");
        while (ser_now() - w < 40)
            if (getln() && strcmp(line, "OK") == 0)
                return 1;
    }
    return 0;
}

/* the session over: goodbye (when on), the modem's old rate and commands */
static void link_end(unsigned char bye)
{
    unsigned int t;
    if (bye)
        xchg('B', 0);
    t = ser_now();
    while (ser_now() - t < 3)
        ;
    /* the modem answers at 57600 again (some 20 ms after its last frame) */
    t_say(back_at() ? "BACK AT 57600" : "BACK NO ANSWER", 0);
}

static void quit(void)
{
    if (state == ST_RUN) {
        if (oph >= 2)
            FClose(oph);
        if (op == 'p')
            FDelete(TEMP);
        link_end(1);
        /* (V1041) a session that moved files at this rate: the rate that
           works; CFGN of them below the top, and the next start tries a
           step up once */
        if (okops) {
            if (ri != cfg[2])
                cfg_put(ri, 0);
            else if (ri && cfg[3] < CFGN)
                cfg_put(ri, cfg[3] + 1);
        }
    } else if (state == ST_RATE)
        link_end(0);
    if (rbank) {
        ser_stop();
        asm("sei");
        intFirstVector = 0;
        asideVector = 0;
        asm("cli");
        BankFree(rbank);
        rbank = 0;
    }
#ifdef SH_TEST
    snap(state == ST_FAIL ? "FAIL.RAW" : "SHARE.RAW");
    t_say("END", 0);
    *(volatile unsigned char *)0x9FB4 = 1;     /* EMU_SAVE_ON_EXIT */
    asm("jmp $FFFF");
#endif
    EnterDeskTop();
}

/*---------------------------------------------------------------- the rate */
static void try_rate(void)
{
    while (ri < 4 && rates[ri] > maxbaud)
        ++ri;
    if (ri >= 4) {
        fail("The Wi-Fi card did not answer at any speed.", "Turn the X16 off and on, then start again.");
        return;
    }
    rate = rates[ri];
    num(msg, rate);
    status("Asking the Wi-Fi card for a fast link: ");
    say("Trying ", msg);
    strcpy(line, "AT+VFILE=");
    strcat(line, msg);
    ll = 0;
    at(line);
    t0 = ser_now();
    state = ST_RATE;
    opphase = 0;
}

/* (ST_RATE) the OK, then the new rate, the hello */
static void rate_step(void)
{
    unsigned char t;
    unsigned int k;
    if (opphase == 0) {
        if (getln()) {
            if (strcmp(line, "ERROR") == 0) {
                fail("The Wi-Fi card is not connected to a network.",
                     "Set up its Wi-Fi first (Veranda's manual: Network setup).");
                return;
            }
            if (strcmp(line, "OK") == 0) {
                while (!ser_sent())
                    ;
                asm("sei");
                ser_on = 0;             /* (SerIrq leaves the UART alone now) */
                asm("cli");
                lk_init(lo);
                lk_setdiv(divof(rate));
                t0 = ser_now();
                opphase = 1;
            }
        } else if (ser_now() - t0 > 180)
            fail("The Wi-Fi card does not answer.", 0);
        return;
    }
    if (ser_now() - t0 < 4)
        return;                         /* (the modem changes its rate 20 ms after its OK) */
    /* (V1042) 512 at 460800: half the bytes a damaged frame costs where a
       frame is shortest on the line; 1024 at 230400 */
    maxpay = rate == 230400UL ? 1024 : rate >= 115200UL ? 512 : 256;
    TP[0] = 1;
    TP[1] = (unsigned char)maxpay;
    TP[2] = maxpay >> 8;
    k = strlen(pin);
    memcpy(TP + 3, pin, k);
    tries = 6;                          /* (some 2 s: the modem waits 3 s for it) */
    t = xchg('H', 3 + k);
    tries = TRIES;
    linkdown = 0;                       /* (a hello that failed is not a link lost) */
    if (t == 'h') {
        maxpay = RP[1] | (RP[2] << 8);
        k = rlen - 5 < sizeof ip - 8 ? rlen - 5 : sizeof ip - 8;
        memcpy(ip, RP + 5, k);
        ip[k] = 0;
        if ((RP[3] | (RP[4] << 8)) != 80) {
            strcat(ip, ":");
            utoa(RP[3] | (RP[4] << 8), ip + strlen(ip), 10);
        }
        state = ST_RUN;
        op = 0;
        draw_head();
        draw_counts();
        status("Waiting for the PC.");
        say("Sharing the card at ", ip);
        t_say("READY ", ip);
        {
            static char r[16];
            num(r, rate);
            t_say("RATE ", r);
        }
        return;
    }
    /* no hello: the modem goes back to its old rate 3 s after its OK */
    say("No answer at that speed.", 0);
    xwhy(0);
    xsaid = 0;
    t_say("FALLBACK", 0);
    if (ri < 3)
        cfg_put(ri + 1, 0);
    while (ser_now() - t0 < 215)
        ;
    if (back_at()) {
        ++ri;
        try_rate();
        return;
    }
    fail("The Wi-Fi card stopped answering.", "Turn the X16 off and on, then start again.");
}

/*---------------------------------------------------------------- the card */
static unsigned char upc(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* a <= b's start, case not counted (FAT's names) */
static unsigned char prefix(const char *a, const char *b)
{
    while (*a) {
        if (upc(*a) != upc(*b))
            return 0;
        ++a;
        ++b;
    }
    return 1;
}

static unsigned char same(const char *a, const char *b)
{
    return prefix(a, b) && strlen(a) == strlen(b);
}

/* not to be changed: the task files, the programs put aside */
static unsigned char protected(const char *p)
{
    unsigned char i;
    if (prefix("/VERANDA/.SYSTEM/TASKS", p) && (p[22] == 0 || p[22] == '/'))
        return 1;
    for (i = 0; i < nprot; ++i)
        if (same(prot[i], p))
            return 1;
    return 0;
}

static void find_tasks(void)
{
    unsigned char i, k;
    nprot = 0;
    for (i = 0; i < TASK_MAX; ++i)
        if (TaskCtl(TASK_INFO, i, task) == 0 && task[TR_STATE] && task[TR_NOTE] == '/') {
            k = strlen((char *)task + TR_NOTE);
            if (k > TASK_NOTE_LEN - 1)
                continue;
            strcpy(prot[nprot], (char *)task + TR_NOTE);
            strcat(prot[nprot], ".cvt");
            ++nprot;
        }
}

/* the path's bytes as the card takes them (the firmware checked them too) */
static unsigned char okpath(const char *p)
{
    unsigned char c;
    if (*p != '/')
        return 0;
    while ((c = *p++) != 0)
        if (c < 32 || (c >= 0x7F && c < 0xA0) || c == ',' || c == ':' || c == '*' || c == '?' || c == '=' || c == '"')
            return 0;
    return 1;
}

/* into the path's folder; opname: its last name ("" for "/") */
static unsigned char cd_parent(void)
{
    unsigned char c;
    char *s = strrchr(path, '/');
    opname = s + 1;
    if (s == path)
        return ChDir("/");
    *s = 0;
    c = ChDir(path);
    *s = '/';
    return c;
}

static unsigned char status_of(unsigned char dflt)
{
    switch (dosStatus) {
    case 62: case 39: return S_NOTFOUND;
    case 63: return S_EXISTS;
    case 72: return S_FULL;
    }
    return dflt;
}

/* a file (not a folder) of that name in the current folder */
static unsigned char exists(const char *n)
{
    unsigned char h = FOpen((void *)n, 'r'), e;
    if (h < 2)
        return 0;
    e = dosStatus < 20;
    FClose(h);
    return e;
}

static unsigned char isdir(const char *n)
{
    unsigned char e = ChDir((void *)n) == 0;
    return e;
}

/* the operation's end: R */
static void result(unsigned char st, unsigned char extra)
{
    unsigned int n = 3;
    TP[0] = opid;
    TP[1] = st;
    TP[2] = dosStatus;
    if (extra) {
        put32(TP + 3, opdone);
        put32(TP + 7, ~opcrc);
        n = 11;
    }
    if (oph >= 2)
        FClose(oph);
    oph = 0;
    xchg('R', n);
    t_say(st == S_OK ? "RESULT OK " : "RESULT ERR ", path);
    if (st == S_OK && op != 'm' && op != 'r' && op != 'n')
        ++okops;
    if (st != S_OK) {
        static const char *const why[] = { "", "not found", "already there", "a name the card cannot take",
            "in use by Veranda", "the card refused", "came damaged", "stopped", "folder not empty",
            "the card is full", "name too long", "busy", "not a folder", "a folder" };
        strcpy(msg, "  - ");
        strcat(msg, st < 14 ? why[st] : "error");
        say(msg, 0);
    }
#ifdef SH_TEST
    if (op == 'p' && st == S_OK && same("/SHARE.END", path))
        opphase = 99;                   /* (the gate's end) */
#endif
    if (opphase != 99)
        op = 0;
    status("Waiting for the PC.");
    draw_counts();
}

static void progress(const char *what)
{
    static char s[90];
    if (ser_now() - lastdraw < 60)
        return;
    lastdraw = ser_now();
    strcpy(s, what);
    strncat(s, opname, 40);
    strcat(s, ": ");
    num(s + strlen(s), opdone >> 10);
    strcat(s, " KB of ");
    num(s + strlen(s), opsize >> 10);
    strcat(s, " KB");
    status(s);
    bar(opdone, opsize);
    draw_counts();
}

/* a new operation from the modem's 'q' */
static void op_start(void)
{
    unsigned char *a = RP + 2;
    unsigned char k;
    opid = RP[0];
    op = RP[1];
    oph = 0;
    opphase = 0;
    opdone = 0;
    opcrc = 0xFFFFFFFFUL;
    lastdraw = 0;
    lastdata = ser_now();
    opsize = 0;
    xsaid = 0;
    if (op == 'g') {
        opoff = get32(a);
        a += 4;
    } else if (op == 'p') {
        opsize = get32(a);
        theircrc = get32(a + 4);
        opfl = a[8];
        a += 9;
    }
    strncpy(path, (char *)a, sizeof path - 1);
    path[sizeof path - 1] = 0;
    t_say("OP ", path);
    {
        static const char ops[] = "lgpsmrn";
        static const char *const verb[] = { "Listing ", "Sending ", "Receiving ", "Checking ",
                                            "New folder ", "Deleting ", "Renaming " };
        const char *q = strchr(ops, op);
        if (q)
            say(verb[q - ops], path);
    }
    if (!okpath(path)) {
        result(S_BADPATH, 0);
        return;
    }
    k = op;
    switch (k) {
    case 'l':
        if (ChDir(path) || DirOpen("=L")) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        oph = 0;
        break;
    case 'g':
        if (cd_parent()) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (isdir(opname)) {
            result(S_ISDIR, 0);
            return;
        }
        cd_parent();
        oph = FOpen(opname, 'r');
        if (oph < 2 || dosStatus >= 20) {
            if (oph >= 2)
                FClose(oph);
            oph = 0;
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        FSize(oph);
        opsize = r0 | ((unsigned long)r1 << 16);
        if (opoff > opsize)
            opoff = opsize;
        if (opoff)
            FSeek(oph, (unsigned int)opoff, (unsigned int)(opoff >> 16));
        TP[0] = opid;
        put32(TP + 1, opsize);
        put32(TP + 5, opoff);
        if ((k = xchg('S', 9)) != 'k') {
            xwhy(k);
            result(S_ABORTED, 0);
            return;
        }
        opdone = opoff;
        break;
    case 'p':
        if (protected(path)) {
            result(S_PROTECTED, 0);
            return;
        }
        if (cd_parent()) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (!*opname || isdir(opname)) {
            result(S_ISDIR, 0);
            return;
        }
        cd_parent();
        if (!(opfl & 1) && exists(opname)) {
            result(S_EXISTS, 0);
            return;
        }
        FDelete(TEMP);
        oph = FOpen(TEMP, 'w');
        if (oph < 2 || dosStatus >= 20) {
            if (oph >= 2)
                FClose(oph);
            oph = 0;
            result(status_of(S_CARD), 0);
            return;
        }
        break;
    case 's':
        if (cd_parent() || !*opname) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (isdir(opname)) {
            result(S_ISDIR, 0);
            return;
        }
        cd_parent();
        oph = FOpen(opname, 'r');
        if (oph < 2 || dosStatus >= 20) {
            if (oph >= 2)
                FClose(oph);
            oph = 0;
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        FSize(oph);
        opsize = r0 | ((unsigned long)r1 << 16);
        break;
    case 'm':
        if (cd_parent()) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (isdir(opname)) {
            result(S_EXISTS, 0);
            return;
        }
        cd_parent();
        if (exists(opname)) {
            result(S_EXISTS, 0);
            return;
        }
        result(MkDir(opname) ? status_of(S_CARD) : S_OK, 0);
        return;
    case 'r':
        if (protected(path)) {
            result(S_PROTECTED, 0);
            return;
        }
        if (cd_parent() || !*opname) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (isdir(opname)) {
            cd_parent();
            result(RmDir(opname) ? S_NOTEMPTY : S_OK, 0);
            return;
        }
        cd_parent();
        if (!exists(opname)) {
            result(S_NOTFOUND, 0);
            return;
        }
        FDelete(opname);
        result(exists(opname) ? status_of(S_CARD) : S_OK, 0);
        return;
    case 'n': {
        char *to = (char *)a + strlen((char *)a) + 1;
        strcpy(tmp2, path);
        *strrchr(tmp2, '/') = 0;
        strcat(tmp2, "/");
        strncat(tmp2, to, sizeof tmp2 - strlen(tmp2) - 1);
        if (protected(path) || protected(tmp2)) {
            result(S_PROTECTED, 0);
            return;
        }
        if (!okpath(tmp2) || strchr(to, '/') || !*to) {
            result(S_BADPATH, 0);
            return;
        }
        if (cd_parent() || !*opname) {
            result(status_of(S_NOTFOUND), 0);
            return;
        }
        if (isdir(to) || (cd_parent(), exists(to))) {
            result(S_EXISTS, 0);
            return;
        }
        cd_parent();
        if (!exists(opname) && !isdir(opname)) {
            result(S_NOTFOUND, 0);
            return;
        }
        cd_parent();
        result(FRename(opname, to) ? status_of(S_CARD) : S_OK, 0);
        return;
    }
    default:
        result(S_BADPATH, 0);
        return;
    }
}

/* a step of the operation under way */
static void op_step(void)
{
    unsigned char t;
    unsigned int n, room;
    switch (op) {
    case 'l': {
        /* the listing's lines, as many as a frame holds: [length, blocks
           (2), text]; a line that did not fit waits in de for the next;
           255 bytes after a frame sent again (V1042, as g and p) */
        unsigned char l, end = 0, lines = 0;
        unsigned int at = 1;
        room = again_recent ? 255 : maxpay;
        if (again_recent)
            --again_recent;
        TP[0] = opid;
        if (opphase == 1) {
            l = strlen((char *)de + 3);
            TP[1] = l;
            TP[2] = de[1];
            TP[3] = de[2];
            memcpy(TP + 4, de + 3, l);
            at = 4 + l;
            opphase = 0;
            lines = 1;
        }
        for (;;) {
            if (DirNext(de)) {
                end = 1;
                break;
            }
            de[125] = 0;
            l = strlen((char *)de + 3);
            if (at + 3 + l > room) {
                opphase = 1;
                break;
            }
            TP[at] = l;
            TP[at + 1] = de[1];
            TP[at + 2] = de[2];
            memcpy(TP + at + 3, de + 3, l);
            at += 3 + l;
            ++lines;
        }
        if (at > 1) {
            ++opsize;                   /* (V1061: frames, lines, bytes, for the log) */
            if ((t = xchg('D', at)) != 'k') {
                xwhy(t);
                strcpy(msg, "  frame ");
                addn(opsize);
                adds(", lines before it ");
                addn(opdone);
                adds(", DOS ");
                addn(dosStatus);
                say(msg, 0);
                while (!end && DirNext(de) == 0)
                    ;                   /* (the listing read to its end: closed) */
                result(S_ABORTED, 0);
                return;
            }
            opdone += lines;
        }
        if (end)
            result(S_OK, 0);
        return;
    }
    case 'g':
        TP[0] = opid;
        room = again_recent ? 255 : maxpay - 1;
        n = FRead(oph, TP + 1, room);
        if (n == 0) {
            result(opdone == opsize ? S_OK : S_CARD, 0);
            return;
        }
        if (again_recent)
            --again_recent;
        t = xchg('D', n + 1);
        if (t != 'k') {
            xwhy(t);
            result(S_ABORTED, 0);
            return;
        }
        opdone += n;
        down += n;
        progress("Sending ");
        return;
    case 'p':
        TP[0] = opid;
        room = again_recent ? 254 : maxpay - 2;
        if (again_recent)
            --again_recent;
        TP[1] = (unsigned char)room;
        TP[2] = room >> 8;
        t = xchg('G', 3);
        if (t != 'd') {
            xwhy(t);
            FClose(oph);
            oph = 0;
            FDelete(TEMP);
            result(S_ABORTED, 0);
            return;
        }
        waitw = RP[1] == 'W';
        if (waitw) {
            if (ser_now() - lastdata < 3600)
                return;                 /* (nothing yet from the PC) */
            FClose(oph);                /* (a minute without a byte: the PC has */
            oph = 0;                    /* stopped; V1043) */
            FDelete(TEMP);
            waitw = 0;
            result(S_ABORTED, 0);
            return;
        }
        if (RP[1] == 'D') {
            lastdata = ser_now();
            n = rlen - 2;
            if (FWrite(oph, RP + 2, n)) {
                FClose(oph);
                oph = 0;
                FDelete(TEMP);
                result(status_of(S_CARD), 0);
                return;
            }
            lk_c = opcrc;
            lk_crc(RP + 2, n);
            opcrc = lk_c;
            opdone += n;
            up += n;
            progress("Receiving ");
            return;
        }
        /* 'E': all came; the modem's CRC and count */
        FClose(oph);
        oph = 0;
        if (opdone != opsize || get32(RP + 6) != opdone || get32(RP + 2) != ~opcrc
            || ((opfl & 2) && theircrc != ~opcrc)) {
            FDelete(TEMP);
            result(S_CRC, 1);
            return;
        }
        t = vr_commit(TEMP, opname);
        if (t != VC_OK) {
            FDelete(TEMP);
            result(S_CARD, 1);
            return;
        }
        bar(1, 1);
        result(S_OK, 1);
        return;
    case 's': {
        unsigned char i;
        for (i = 0; i < 4; ++i) {
            n = FRead(oph, buf, 1024);
            if (!n)
                break;
            lk_c = opcrc;
            lk_crc(buf, n);
            opcrc = lk_c;
            opdone += n;
        }
        if (!n) {
            result(opdone == opsize ? S_OK : S_CARD, 1);
            return;
        }
        TP[0] = opid;
        if ((t = xchg('W', 1)) != 'k') {
            xwhy(t);
            result(S_ABORTED, 0);
            return;
        }
        progress("Checking ");
        return;
    }
    }
}

/*---------------------------------------------------------------- the main loop */
static void lost(void)
{
    if (xtr)
        xwhy(0);                        /* (V1061: unless said for this operation) */
    xsaid = 0;
    if (oph >= 2)
        FClose(oph);
    oph = 0;
    if (op == 'p')
        FDelete(TEMP);
    op = 0;
    linkdown = 0;
    if (ri < 3) {
        /* (V1040) the next slower rate: goodbye (small, it may get
           through), else the modem's 10 s without a frame; then its rate
           found again as at the start (ST_SYNC) and AT+VFILE= the next */
        unsigned char t;
        strcpy(msg, "The link at ");
        num(msg + strlen(msg), rate);
        strcat(msg, " was not reliable; trying ");
        num(msg + strlen(msg), rates[ri + 1]);
        strcat(msg, ".");
        say(msg, 0);
        status("Changing to a slower link (this can take 10 seconds).");
        t_say("LOST AT ", msg + 12);
        cfg_put(ri + 1, 0);
        tries = 3;
        t = xchg('B', 0);
        tries = TRIES;
        linkdown = 0;
        opphase = t == 'b';
        t_say(opphase ? "DROP BYE" : "DROP WAIT", 0);
        t0 = ser_now();
        state = ST_DROP;
        draw_counts();
        return;
    }
    link_end(0);
    fail("The link to the Wi-Fi card was lost.", "Nothing was left half written. Start again to share.");
}

static void tick(void)
{
    unsigned char t, n;
#ifdef SH_TEST
    if (failquit && ++failquit > 60)
        quit();
#endif
    switch (state) {
    case ST_SYNC:
        n = 0;
        if (getln())
            n = strcmp(line, "OK") == 0 ? 1 : strcmp(line, "ERROR") == 0 ? 2 : 0;
        n = ser_sync_tick(n);
        if (ser_sync_new) {
            ser_sync_new = 0;
            ll = 0;
        }
        if (n == 1) {
            if (ser_how == SER_SCAN)
                ser_save(ser_lo);
            lo = ser_lo;
            at("ATE0V1");
            t0 = ser_now();
            state = ST_E0;
        } else if (n == 2) {
            if (ser_how == SER_SCAN && (n = ser_next(ser_lo)) != 0) {
                ser_open(n, ser_div(SER_X14, 576), 0);
                ser_sync(SER_X14, 576);
                return;
            }
            fail("The Wi-Fi card does not answer.", "Is it in the X16, and on?");
        }
        return;
    case ST_E0:
        if (getln() && (strcmp(line, "OK") == 0 || strcmp(line, "ERROR") == 0)) {
            ll = 0;
            at("AT+VFILE?");
            maxbaud = 0;
            t0 = ser_now();
            state = ST_ASK;
        } else if (ser_now() - t0 > 120)
            fail("The Wi-Fi card does not answer.", 0);
        return;
    case ST_ASK:
        if (getln()) {
            if (strncmp(line, "VFILE ", 6) == 0) {
                char *s = strchr(line + 6, ' ');
                maxbaud = s ? strtoul(s + 1, 0, 10) : 115200UL;
                if (!resync)
                    say("Wi-Fi card: ", line);
            } else if (strcmp(line, "ERROR") == 0) {
                fail("File sharing needs the Wi-Fi card's Veranda Zimodem 1.2 or later.",
                     "Veranda's manual: Flashing the modem.");
            } else if (strcmp(line, "OK") == 0 && maxbaud) {
                ri = ri0;
                try_rate();
            }
        } else if (ser_now() - t0 > 120)
            fail("The Wi-Fi card does not answer.", 0);
        return;
    case ST_RATE:
        rate_step();
        return;
    case ST_DROP:
        /* the modem out of the mode: its goodbye (its old rate 20 ms on),
           else 10 s after the last frame it took */
        if (ser_now() - t0 < (opphase ? 6 : 640))
            return;
        resync = 1;
        ri0 = ri + 1;
        ll = 0;
        ser_open(lo, ser_div(SER_X14, 576), 0);
        ser_sync(SER_X14, 576);
        state = ST_SYNC;
        return;
    case ST_RUN:
        if (op) {
#ifdef SH_TEST
            if (opphase == 99) {
                op = 0;
                quit();
            }
#endif
            if (waitw && ser_now() == lastx)
                return;                 /* (the PC's bytes not there yet: a frame later) */
            op_step();
            if (linkdown)
                lost();
            return;
        }
        if (ser_now() - lastx < 3)
            return;
        t = xchg('P', 0);
        if (t == 'n') {
            if (rlen) {
                memcpy(msg, RP, rlen < 90 ? rlen : 90);
                msg[rlen < 90 ? rlen : 90] = 0;
                say(msg, 0);
            }
        } else if (t == 'q') {
            waitw = 0;
            op_start();
        }
        if (linkdown)
            lost();
        return;
    }
}

static void stop(void)
{
    if (state >= ST_RATE || vr_alert(VA_YESNO, "Stop " APP "?", "") == YES)
        quit();
}

static void press(void)
{
    unsigned int x = mouseXPos, y = mouseYPosW;
    if (mouseData & 0x80)
        return;
    if (vr_win_hit(&win, x, y) == VW_XCLOSE || (x >= stopx0 && x <= stopx1 && y >= stopy0 && y <= stopy1))
        stop();
}

static void key(void)
{
    if (keyData == KEY_ESC || ((keyDataMods & 2) && (keyData & 0x1F) == ('Q' & 0x1F)))
        stop();
}

int main(void)
{
    unsigned int s;
    vr_alert_icon = vr_icon;
    theme_load();
    theme_palette();
    crc_init();
    /* the PIN: the frame count, VERA's line, the VIA's timer */
    s = ser_now() ^ (*(volatile unsigned char *)0x9F28 << 8) ^ *(volatile unsigned char *)0x9F04
        ^ (*(volatile unsigned char *)0x9F05 << 4) ^ mouseXPos;
    srand(s);
    num(pin, 100000UL + ((unsigned long)rand() * 7919UL + rand()) % 900000UL);
#ifdef SH_TEST
    strcpy(pin, "123456");
#endif
    find_tasks();
    cfg_get();
    ri0 = cfg[2];
    if (ri0 && cfg[3] >= CFGN) {
        --ri0;                          /* (once: a step up after CFGN clean sessions) */
        cfg_put(cfg[2], 0);
    }
    state = ST_START;
    draw_all();
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    if (nprot) {
        static char n[8];
        num(n, nprot);
        say("Programs put aside (their files are kept as they are): ", n);
    }
    if (ri0 < cfg[2])
        say("Trying one speed faster than last time.", 0);
    else if (ri0)
        say("Starting at the speed that worked last time.", 0);
    status("Looking for the Wi-Fi card...");
    lo = ser_probe();
    if (!lo || !ser_at(lo)) {
        fail("No Wi-Fi card found.", "File sharing needs TexElec's Serial & ESP32 Network Card.");
    } else if ((rbank = BankAlloc(1)) == 0) {
        fail("Not enough memory.", 0);
    } else {
        ser_rxbank = rbank;
        ser_fast = 1;
        intFirstVector = VR_FN(SerIrq);
        asideVector = 0;
        ser_open(lo, ser_div(SER_X14, 576), 0);
        ser_sync(SER_X14, 576);
        state = ST_SYNC;
    }
    appMain = VR_FN(tick);
    LogText("SH RUNNING");
    return 0;
}
