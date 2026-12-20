/* gate fujinet (DECISIONS V1240-V1259): FujiBarrage's test build
   (apps/fujinet/barrage, make test: BAR_TEST). It reads BARRAGE.TST in the
   card's top folder, one line: "run" and its options (word:value):

     rounds:N   leave after the game's end once N rounds were seen (2)
     snap:1     the screens: SHOP.RAW (the shop after the first purchase),
                FIELD.RAW (our first turn, aimed), SHOT.RAW (a shot's
                script playing), OVER.RAW (the game's end), ERR.RAW (an
                error said, then the end)

   and plays as a person would, by the program's own key handler
   (bar_key): Return in the waiting room (we are the host), in each shop
   one purchase (round 1 a Missile bundle, then a Dirt Clump bundle) and
   Return; on our turn the arrows to aim at the nearest tank (45 or 135
   degrees, the power by the distance), W to the weapon bought, Space.
   A screen: the canvas (76,800 bytes), the palette (512), the 1 bpp
   screen (9,600), the tanks' sprites' attributes (160) and pictures
   (1,792). Console lines: "BAR STATE ph rd turn me", "BAR TEST",
   "BAR END", "BAR STUCK" (nothing moved for 3 emulated minutes).
   MIT licence (see LICENSE). */
#include <string.h>
#include <stdlib.h>
#include "../apps/fujinet/barrage/bar.h"

void term_dump(void);
void __fastcall__ bar_key(unsigned char k);
extern unsigned char *t_me, *t_ang, *t_weapon, *t_cat_ok, *t_played;
extern unsigned int *t_pow;
unsigned char t_can_aim(void);

static char tl[80];
static char arg[48];
static unsigned char buf[256];
static unsigned char lph = 0xFF, lrd, lturn, bought_rd = 0xFF, done_rd = 0xFF, rounds_seen, over, snapped;
static unsigned int moved_at, buy_at, over_at, aim_at, start_at, shot_at;
static unsigned char shot_snap;

static unsigned int __fastcall__ opt(const char *k, unsigned int dflt)
{
    const char *p = arg;
    unsigned char n = strlen(k);
    unsigned int v;
    while (*p) {
        if (!memcmp(p, k, n) && p[n] == ':') {
            for (v = 0, p += n + 1; *p >= '0' && *p <= '9'; ++p)
                v = v * 10 + (*p - '0');
            return v;
        }
        while (*p && *p != ' ')
            ++p;
        while (*p == ' ')
            ++p;
    }
    return dflt;
}

static void __fastcall__ vget(unsigned char h, unsigned long a, unsigned long n)
{
    unsigned int k, i;
    VCTRL = 0;
    VAL = (unsigned char)a;
    VAM = (unsigned char)(a >> 8);
    VAH = (unsigned char)(a >> 16) | INC1;
    while (n) {
        k = n > 256 ? 256 : n;
        for (i = 0; i < k; ++i)
            buf[i] = VD0;
        FWrite(h, buf, k);
        n -= k;
    }
}

static void __fastcall__ snap(const char *name)
{
    unsigned char h;
    if (!opt("snap", 0))
        return;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    h = FOpen(tl, 'w');
    if (h < 2 || h > 9) {
        say("SNAP FAILED");
        return;
    }
    vget(h, 0x02800UL, 76800UL);
    vget(h, 0x1FA00UL, 512);
    vget(h, 0, 9600);
    vget(h, 0x1FC80UL, 160);            /* (sprites 16-35: the tanks, their shields) */
    vget(h, 0x15600UL, 14 * 128);       /* (their pictures) */
    FClose(h);
    strcpy(tl, "SNAP ");
    strcat(tl, name);
    say(tl);
}

/* (V1280) the pointer (sprite 0) on a screen after half a second of
   main loop passes of under a quarter of a second each:
   "BAR POINTER screen z x y address" (z its depth bits, 0 hidden; the
   address its picture's, >> 5); check_barrage.py wants it hidden on the
   field and the arrow inside the screen on the lists */
static void pointer(void)
{
    static unsigned char last = 0xFF, done;
    static unsigned int at, lc;
    unsigned char a[8], i;
    char *p;
    if (screen != last || frames - lc > 15) {
        last = screen;          /* (a new screen, or a long pass: drawing; the kernel's busy pointer then is its own) */
        at = frames;
        done = 0;
    }
    lc = frames;
    if (at == frames)
        return;
    if (done || frames - at < 30)
        return;
    done = 1;
    __asm__("sei");
    VCTRL = 0;
    VAL = 0x00;
    VAM = 0xFC;
    VAH = 0x01 | INC1;
    for (i = 0; i < 8; ++i)
        a[i] = VD0;
    __asm__("cli");
    p = tl;
    strcpy(p, "BAR POINTER ");
    utoa(screen, p + strlen(p), 10);
    strcat(p, " ");
    utoa(a[6] & 0x0C, p + strlen(p), 10);
    strcat(p, " ");
    utoa(a[2] | (a[3] & 3) << 8, p + strlen(p), 10);
    strcat(p, " ");
    utoa(a[4] | (a[5] & 3) << 8, p + strlen(p), 10);
    strcat(p, " ");
    utoa(a[0] | (a[1] & 15) << 8, p + strlen(p), 10);
    say(tl);
}

void t_bar_start(void)
{
    unsigned char h, n, i;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, "BARRAGE.TST");
    h = FOpen(tl, 'r');
    arg[0] = 0;
    if (h >= 2 && h <= 9) {
        n = FRead(h, tl, 60);
        FClose(h);
        tl[n] = 0;
        for (i = 0; i < n && tl[i] > ' '; ++i)
            ;
        while (tl[i] == ' ')
            ++i;
        for (n = 0; tl[i] >= ' ' && n < sizeof arg - 1; ++i)
            arg[n++] = tl[i];
        arg[n] = 0;
    }
    strcpy(tl, "BAR TEST ");
    strcat(tl, arg);
    say(tl);
    moved_at = frames;
}

void t_bar_state(void)
{
    char *p;
    unsigned char ph = st[OFF_PHASE], rd = st[OFF_ROUND], tu = st[OFF_TURN];
    if (ph == lph && rd == lrd && tu == lturn)
        return;
    if (ph == PH_ROUNDEND && lph != PH_ROUNDEND)
        ++rounds_seen;
    lph = ph;
    lrd = rd;
    lturn = tu;
    moved_at = frames;
    p = strcpy(tl, "BAR STATE ph=") + 13;
    p = num(p, ph);
    p = num(strcpy(p, " rd=") + 4, rd);
    p = num(strcpy(p, " turn=") + 6, tu == NO_SEAT ? 99 : tu);
    p = num(strcpy(p, " me=") + 4, *t_me == NO_SEAT ? 99 : *t_me);
    p = num(strcpy(p, " tv=") + 4, st[OFF_TV]);
    num(strcpy(p, " sid=") + 5, st[OFF_SID]);
    say(tl);
}

void t_bar_end(void)
{
    say("BAR END");
    term_dump();
}

void t_bar_fail(void)
{
    snap("ERR.RAW");
    say("BAR FAIL");
    t_bar_end();
}

static void __fastcall__ key(unsigned char k, unsigned char arrow)
{
    keyDataMods = arrow ? KEYM_ARROW : 0;
    bar_key(k);
    keyDataMods = 0;
}

#define SEATP(s) (st + OFF_SEATS + (s) * SEAT_SIZE)

static void aim(void)
{
    unsigned char me = *t_me, s, best = NO_SEAT, want_a, w;
    int mx, d, bd = 0x7FFF;
    unsigned int want_p, maxp;
    mx = tk[me].x;
    for (s = 0; s < SEATS; ++s) {
        if (s == me || !tk[s].alive || !tk[s].kind)
            continue;
        d = tk[s].x - mx;
        if ((d < 0 ? -d : d) < bd) {
            bd = d < 0 ? -d : d;
            best = s;
        }
    }
    if (best == NO_SEAT)
        return;
    want_a = tk[best].x > mx ? 50 : 130;
    maxp = tk[me].energy * 10u;
    want_p = 200 + 2 * (unsigned int)bd;
    if (want_p > maxp)
        want_p = maxp;
    if (frames - aim_at < 2)
        return;
    aim_at = frames;
    if (*t_ang + 4 < want_a) {
        key(KEY_LEFT, 1);
        return;
    }
    if (*t_ang > want_a + 4) {
        key(KEY_RIGHT, 1);
        return;
    }
    if (*t_pow + 40 < want_p) {
        key(KEY_UP, 1);
        return;
    }
    if (*t_pow > want_p + 40) {
        key(KEY_DOWN, 1);
        return;
    }
    w = st[OFF_INV + 1] ? 1 : st[OFF_INV + 25] ? 25 : 0;
    if (*t_weapon != w) {
        key('w', 0);
        return;
    }
    if (!snapped) {
        snapped = 1;
        snap("FIELD.RAW");
    }
    key(' ', 0);
    aim_at = frames + 120;
}

void t_bar_tick(void)
{
    unsigned char ph, me, rd, i;
    pointer();
    if (frames - moved_at > 60u * 180u) {
        say("BAR STUCK");
        t_bar_end();
    }
    if (screen == SCR_ROOMS && !have_state && !start_at) {
        start_at = frames;
        say("BAR ROOMS");
        snap("ROOMS.RAW");
        key(CR, 0);             /* (the first room) */
    }
    if (!have_state)
        return;
    ph = st[OFF_PHASE];
    me = *t_me;
    rd = st[OFF_ROUND];
    if (play_on && !shot_snap) {
        if (!shot_at)
            shot_at = frames;
        else if (frames - shot_at > 25) {
            shot_snap = 1;
            snap("SHOT.RAW");
        }
    }
    if (act_pend)
        return;
    switch (ph) {
    case PH_WAIT:
        if (over) {
            snap("OVER.RAW");
            key(KEY_ESC, 0);
            return;
        }
        if (me < SEATS && st[OFF_HOST] == me && frames - start_at > 180) {
            start_at = frames;
            say("BAR START");
            key(CR, 0);
        }
        break;
    case PH_SHOP:
        if (screen != SCR_SHOP || !*t_cat_ok || me >= SEATS)
            break;
        if (bought_rd != rd) {
            bought_rd = rd;
            buy_at = frames;
            for (i = 0; i < 20; ++i)
                key(KEY_UP, 1);         /* (the page's first row) */
            if (!rd) {
                key(KEY_DOWN, 1);       /* (Missile: the second row) */
            } else {
                key(KEY_TAB, 0);        /* (the second page: 17-32) */
                for (i = 17; i < 25; ++i)
                    key(KEY_DOWN, 1);   /* (Dirt Clump: 25) */
            }
            key('b', 0);
            return;
        }
        if (done_rd != rd && frames - buy_at > 90) {
            done_rd = rd;
            if (!rd)
                snap("SHOP.RAW");
            key(CR, 0);
        }
        break;
    case PH_AIM:
        if (t_can_aim())
            aim();
        break;
    case PH_GAMEOVER:
        if (rounds_seen >= opt("rounds", 2) && !over) {
            over = 1;
            over_at = frames;
        }
        if (over && frames - over_at > 90 && screen == SCR_OVER) {
            snap("OVER.RAW");
            key(KEY_ESC, 0);
        }
        break;
    }
}
