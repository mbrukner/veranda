/* gate fujinet, session synack (DECISIONS V1260-V1279): the test build of
   Syn-Ack Wire (apps/fujinet/synack, make test: FJ_TEST, FJ_APP_SYNACK).
   It reads SYNACK.TST in the top folder: one line, "run" and its options
   (word:value):

   seats:N    as the host, start the game with N seats (bots in the rest)
   games:N    N games played to their end (the server's e), then Leave
              the table (Q), the regions' list, Quit
   end:N      call the null-route when the server allows it, from our
              N-th turn on
   turns:N    leave after our N-th buy answered (or N + 2 exploits run),
              before the game's end (a short sitting at a real table)
   Started alone (no GAMES.JN from the Lobby), the regions' first row is
   clicked (GAMES.CFG's synack= server).
   err:1      (no server) the error said and a retry seen: ERR.RAW, quit

   Every answer is a click (the program's own click handler, at the
   button's or the node's place): P the first runnable node of the kit,
   clicked on the Grid; F and K the first button; D one cashed out (+),
   one swap of 2 (+) when the Darkpool has the absorber's crypto, Done;
   B the first syndicate we can afford once, the null-route (end:N), Buy
   or Pass; S the seats. Screens: SW1.RAW (the host's start), SW2.RAW (our
   first turn, the shot clock running), SW3.RAW (a hivejack's D), SW4.RAW
   (a buy), SW5.RAW (the game's end), SWT.RAW (the regions after leaving).
   Console lines: "SW SEND <frame>", "SW LOG <line>", "SW PROMPT <kind>",
   "SW OVER"; "FJ STUCK" when nothing has moved for 3 minutes (emulated).
   MIT licence (see LICENSE). */
#include <string.h>
#include "../apps/fujinet/common/fj.h"
#include "../apps/fujinet/synack/sw.h"
#include "../apps/sysui/sysui.h"

extern char t_session[16];
extern char t_arg[48];
void __fastcall__ t_read(const char *name);
void __fastcall__ sw_click(unsigned int x, unsigned int y);
extern unsigned char *t_mode;

static unsigned char started, games, turns, leaving, step, snapped, fails, wait, lastlink, picked, nb;
static unsigned int last_move, due;

static unsigned int __fastcall__ opt(const char *k, unsigned int dflt)
{
    const char *p = t_arg;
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

static void __fastcall__ shot(unsigned char bit, const char *name)
{
    if (!(snapped & bit)) {
        snapped |= bit;
        snap(name);
    }
}

/* the button of id: a click at its middle; 0 if there is none */
static unsigned char __fastcall__ press(unsigned char id)
{
    unsigned char i;
    for (i = 0; i < npb; ++i)
        if (pb[i].id == id) {
            sw_click((pb[i].l + pb[i].r) >> 1, pb[i].y + 7);
            return 1;
        }
    return 0;
}

void t_sw_prompt(void)
{
    static char t[24];
    char *q;
    t[0] = pkind;
    t[1] = ' ';
    q = fj_num(t + 2, ptime);
    *q++ = ' ';
    fj_num(q, pn);
    t_say2("SW PROMPT ", t);
    last_move = fj_now();
    step = 0;
    due = fj_now() + 20;                /* (answered once the screen shows it) */
}

void t_sw_over(void)
{
    ++games;
    last_move = fj_now();
    due = fj_now() + 30;
}

void t_sw_tick(void)
{
    unsigned char i, k, best;
    unsigned int c;
    if (!started) {
        started = 1;
        t_read("SYNACK.TST");
        t_say2("FJ TEST ", t_arg);
        last_move = fj_now();
    }
    if (fj_now() - last_move > 60u * 180u) {
        t_say("FJ STUCK");
        t_end("FJ");
    }
    if (*t_mode == 0) {                 /* the regions */
        if (leaving && fj_now() - due > 30) {
            shot(0x40, "SWT.RAW");
            fj_quit(0);
        } else if (!leaving && !picked) {
            picked = 1;                 /* (started alone: the first region clicked) */
            t_say("SW REGION 0");
            sw_click(40, 84);
        }
        return;
    }
    if (opt("err", 0)) {                /* (two failures: the first, and its retry's) */
        if (link == L_DOWN && lastlink != L_DOWN)
            ++fails;
        lastlink = link;
        if (fails >= 2) {
            snap("ERR.RAW");
            fj_quit(0);
        }
        return;
    }
    if ((int)(fj_now() - due) < 0)
        return;
    if ((games >= opt("games", 1) || (opt("turns", 0) && (nb >= opt("turns", 0) || turns > opt("turns", 0) + 1) && !pkind)) && !leaving) {
        shot(0x10, "SW5.RAW");
        leaving = 1;
        due = fj_now();
        t_say("SW LEAVE");
        sw_click(8 * 8, 36);            /* the toolbar's Leave the table */
        return;
    }
    if (!pkind || leaving)
        return;
    last_move = fj_now();
    switch (pkind) {
    case 'S':
        shot(1, "SW1.RAW");
        press(30 + opt("seats", 3));
        break;
    case 'P':
        if (!wait) {                    /* (the first turn: the clock seen running) */
            wait = 1;
            due = fj_now() + 150;
            return;
        }
        shot(2, "SW2.RAW");
        ++turns;
        for (i = 0; i < KIT; ++i)
            if (kit[i] != 0xFF && !(kit[i] & 0x80)) {
                k = kit[i];
                sw_click(GX + (k % COLS) * CELL + 12, GY + (k / COLS) * CELL + 12);
                break;
            }
        break;
    case 'F':
    case 'K':
        press(npb ? pb[0].id : 0);
        break;
    case 'D':
        if (step == 0) {
            step = 1;
            press(21);                  /* one cashed out */
            press(23);                  /* two swapped for one */
            due = fj_now() + 20;
            return;
        }
        shot(4, "SW3.RAW");
        press(24);
        break;
    case 'B':
        if (step == 0) {
            step = 1;
            best = 0xFF;
            for (i = 0; i < NSYN; ++i)
                if (par[3 + i] && par[10 + i] && par[3 + i] <= fj_u16(par) &&
                    (best == 0xFF || par[3 + i] < par[3 + best]))
                    best = i;
            if (best != 0xFF && !(par[2] & 2))
                press(10 + best);
            if ((par[2] & 1) && turns >= opt("end", 3))
                press(27);
            due = fj_now() + 20;
            return;
        }
        shot(8, "SW4.RAW");
        press(26);
        ++nb;
        break;
    }
    (void)c;
}
