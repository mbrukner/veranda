/* FujiBarrage on Veranda: the main RAM part (bar.h): the start, the
   interrupt's frame count, the modem, the overlay calls and the RAM
   banks' helpers (the script buffer and the catalog in the data bank, the
   field's columns in the terrain bank: code in an overlay cannot map
   another bank at $A000, so these run here).
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <vrcanvas.h>
#include <vrnet.h>
#include <vrser.h>
#include "bar.h"
#include "../common/fjtcp.h"

unsigned char st[STATE_SIZE];
unsigned char stb[STATE_SIZE];
unsigned char have_state;
volatile unsigned int frames;
unsigned char bank1, bank2, bank3, bank4;
unsigned char dbank, tbank;
struct tank tk[SEATS];
unsigned char tanks_on;
unsigned char tcol[25];
unsigned char ebuf[32];
unsigned int seg_len;
unsigned char seg_sid, seg_no, seg_flags;
unsigned char play_on, play_ended, field_shown, hud_dirty;
unsigned char talk_seat = NO_SEAT;
char talk[44];
unsigned int talk_at;
int wind_now;
unsigned char fx_busy;
unsigned char sound_on = 1;
unsigned char net_ok, no_card;
unsigned char flash_left;
unsigned int it_off[N_ITEMS];           /* the CATALOG's items (scr.c) */
unsigned char it_kind[N_ITEMS], it_arms[N_ITEMS], it_bundle[N_ITEMS];
unsigned long it_price[N_ITEMS];
unsigned char cat_n;
char p_name[NAME_LEN + 1], p_room[ROOM_LEN + 1], p_host[64];
unsigned int p_port = 9913;
unsigned char screen, nstate;
char iname[20];
char msgline[64];
unsigned char act_args[6];
unsigned char act_seq, act_pend, act_tries;
unsigned int act_at;
static unsigned char act_buf[8], act_len;

/*---------------------------------------------------------------- the banks */
unsigned char __fastcall__ sb_byte(unsigned int off)
{
    unsigned char b = RAMBANK, v;
    RAMBANK = dbank;
    v = *(unsigned char *)(0xA000 + (off & 0x1FFF));
    RAMBANK = b;
    return v;
}

void __fastcall__ sb_put(unsigned int off, const unsigned char *src, unsigned char n)
{
    unsigned char b = RAMBANK;
    unsigned char *d;
    off &= 0x1FFF;
    if (off + n > 0x2000)
        n = 0x2000 - off;
    d = (unsigned char *)(0xA000 + off);
    RAMBANK = dbank;
    memcpy(d, src, n);
    RAMBANK = b;
}

void __fastcall__ ter_get(unsigned int x)
{
    unsigned char b = RAMBANK;
    RAMBANK = tbank;
    memcpy(tcol, (unsigned char *)0xA000 + x * 25, 25);
    RAMBANK = b;
}

void __fastcall__ ter_put(unsigned int x)
{
    unsigned char b = RAMBANK;
    RAMBANK = tbank;
    memcpy((unsigned char *)0xA000 + x * 25, tcol, 25);
    RAMBANK = b;
}

void ter_clear(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = tbank;
    memset((unsigned char *)0xA000, 0, 8000);
    RAMBANK = b;
}

/*---------------------------------------------------------------- text (the kernel reads main RAM) */
static char kbuf[64];

void __fastcall__ txt(unsigned int x, unsigned char y, const char *s)
{
    strncpy(kbuf, s, sizeof kbuf - 1);
    kbuf[sizeof kbuf - 1] = 0;
    PutString(kbuf, x, y + 7);
}

void __fastcall__ clr(unsigned int x0, unsigned char y0, unsigned int x1, unsigned char y1)
{
    SetPattern(0);
    WRectangle(x0, y0, x1, y1);
}

char *__fastcall__ num(char *p, unsigned long v)
{
    char t[11];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

void __fastcall__ say(const char *s)
{
#ifdef BAR_TEST
    strncpy(kbuf, s, sizeof kbuf - 1);
    kbuf[sizeof kbuf - 1] = 0;
    LogText(kbuf);
#else
    (void)s;
#endif
}

/*---------------------------------------------------------------- the files (names and buffers in main RAM) */
static const char cfgname[] = VR_DATAPATH "GAMES.CFG";
static const char joinname[] = VR_DATAPATH "GAMES.JN";

unsigned char __fastcall__ readf(unsigned char which, char *buf, unsigned int max)
{
    unsigned char h = FOpen((void *)(which ? joinname : cfgname), 'r');
    unsigned int n;
    if (h < 2 || h > 9)
        return 0;
    n = FRead(h, buf, max - 1);
    FClose(h);
    if (n > max - 1)
        n = 0;
    buf[n] = 0;
    return n > 0;
}

void fdel_join(void)
{
    FDelete((void *)joinname);
}

/*---------------------------------------------------------------- what we send */
/* an action: seq (never 0), act, n arguments from act_args; it is sent
   again after 3 s while its commit has not come (the server applies a
   seq once) */
void __fastcall__ act(unsigned char code, unsigned char n)
{
    if (!++act_seq)
        act_seq = 1;
    act_buf[0] = act_seq;
    act_buf[1] = code;
    memcpy(act_buf + 2, act_args, n);
    act_len = n + 2;
    act_pend = act_seq;
    act_tries = 0;
    act_at = frames;
#ifdef BAR_TEST
    {
        char t[24], *p;
        strcpy(t, "BAR ACT ");
        p = num(t + 8, act_buf[1]);
        *p++ = ' ';
        num(p, fjt_send(SC_ACT, act_buf, act_len));
        LogText(t);
    }
#else
    fjt_send(SC_ACT, act_buf, act_len);
#endif
}

void act_again(void)
{
    if (!act_pend || frames - act_at < 180)
        return;
    if (++act_tries > 3) {
        act_pend = 0;
        return;
    }
    act_at = frames;
#ifdef BAR_TEST
    {
        char t[24], *p;
        strcpy(t, "BAR ACT ");
        p = num(t + 8, act_buf[1]);
        *p++ = ' ';
        num(p, fjt_send(SC_ACT, act_buf, act_len));
        LogText(t);
    }
#else
    fjt_send(SC_ACT, act_buf, act_len);
#endif
}

/* HELLO: sit down in p_room as p_name (docs/FUJINET.md: our values) */
void hello(void)
{
    static unsigned char h[HELLO_LEN];
    unsigned char i;
    char c;
    memset(h, 0, sizeof h);
    h[0] = PROTO_VERSION;
    for (i = 0; i < ROOM_LEN && (c = p_room[i]) != 0; ++i)
        h[2 + i] = c;
    for (i = 0; i < NAME_LEN && (c = p_name[i]) != 0; ++i)
        h[10 + i] = c >= 'a' && c <= 'z' ? c - 32 : c;
    h[18] = (unsigned char)FIELD_W;
    h[19] = FIELD_W >> 8;
    h[20] = FIELD_H;
    h[21] = FIELD_PAR;
    h[22] = FIELD_HZ;
    h[23] = 12;                 /* (our tank's body: 12 x 6 of its 16 x 16) */
    h[24] = 6;
    h[25] = (unsigned char)SCRIPT_BUF;
    h[26] = SCRIPT_BUF >> 8;
    h[27] = 0;                  /* (any number of colours a line) */
    h[28] = 0;                  /* (no CAP_HOLD: the link stays up while a segment plays) */
    h[29] = PLAT_X16;
    fjt_send(SC_HELLO, h, HELLO_LEN);
}

/*---------------------------------------------------------------- overlay calls */
unsigned char __fastcall__ call2(void *f, unsigned int a)
{
    unsigned char b = RAMBANK, r;
    RAMBANK = bank2;
    r = ((unsigned char __fastcall__ (*)(unsigned int))f)(a);
    RAMBANK = b;
    return r;
}

unsigned char __fastcall__ call4(void *f, unsigned int a)
{
    unsigned char b = RAMBANK, r;
    RAMBANK = bank4;
    r = ((unsigned char __fastcall__ (*)(unsigned int))f)(a);
    RAMBANK = b;
    return r;
}

unsigned char __fastcall__ call3(void *f, unsigned int a)
{
    unsigned char b = RAMBANK, r;
    RAMBANK = bank3;
    r = ((unsigned char __fastcall__ (*)(unsigned int))f)(a);
    RAMBANK = b;
    return r;
}

/*---------------------------------------------------------------- the interrupt, the modem */
static void tick(void)
{
    ++frames;
}

static unsigned int net_aside, canvas_aside;

static void aside(void)
{
    if (net_aside)
        ((void (*)(void))net_aside)();
    if (canvas_aside)
        ((void (*)(void))canvas_aside)();
}

void net_restart(void)
{
    signed char e;
    net_stop();
    e = net_start(0, 576);
    net_ok = e == NET_OK;
    no_card = e == NET_ENOCARD;
    net_aside = net_ok ? asideVector : 0;
    asideVector = VR_FN(aside);
}

static void repaint(void)
{
    field_shown = 0;            /* (a box's cards were zeroed: drawn again from the main loop) */
    hud_dirty = 1;
}

/* the sprites off, the canvas off, the modem stopped, the desktop */
void quit_now(void)
{
    fx_tanks(0);
    fjt_close();
    net_stop();
    vr_set_irq(0);
    vr_canvas_off();
    MouseUp();
    EnterDeskTop();
}

/*---------------------------------------------------------------- the name */
static struct {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2, max;
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
} askbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0E,
    DBGETSTRING, TXT_LN_X, TXT_LN_3_Y, 0x0C, NAME_LEN,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
static char ask_prompt[] = "Your name at the table (1-8 letters):";
static char ask_buf[NAME_LEN + 2];

unsigned char ask_name(void)
{
    unsigned char r;
    for (;;) {
        strcpy(ask_buf, p_name);
        r5 = (unsigned int)ask_buf;
        r6 = (unsigned int)ask_prompt;
        fx_tanks(0);
        r = DoDlgBox((void *)&askbox);
        field_shown = 0;
        hud_dirty = 1;
        if (r != OK && r != DBGETSTRING)
            return 0;
        if (call3(name_ok, (unsigned int)ask_buf))
            break;
    }
    strcpy(p_name, ask_buf);
    return 1;
}

void bar_start(void);

int main(void)
{
    LoadOverlay(1, 0);
    bank1 = r1L;
    LoadOverlay(2, 0);
    bank2 = r1L;
    LoadOverlay(3, 0);
    bank3 = r1L;
    LoadOverlay(4, 0);
    bank4 = r1L;
    appBank = bank1;
    RAMBANK = bank1;
    dbank = BankAlloc(2);
    tbank = dbank + 1;
    dispBufferOn = ST_WR_FORE;          /* (the back screen is the canvas's room) */
    if (!dbank || vr_canvas_on(repaint)) {
        r5 = (unsigned int)"FujiBarrage needs 2 free RAM banks";
        r6 = (unsigned int)"and the 320 x 240 screen.";
        EnterDeskTop();
    }
    canvas_aside = asideVector;
    /* (V1280) the pointer: the arrow (the loader's busy one was showing),
       in the middle of the 320 x 240 screen (it came from the Lobby's
       640 x 480 one, held at the right edge); hidden on the field
       (main.c's show), shown on the lists, where it clicks */
    SetPointer(PTR_ARROW);
    WStartMouseMode(1, 160, 120);
    vr_set_irq(tick);
    net_resend_on();
    net_ahead_on();
    net_restart();
    bar_start();                        /* (overlay 1: the rest) */
    return 0;
}
