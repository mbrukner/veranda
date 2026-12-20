/* gate fujinet (DECISIONS V1200-V1219): the test builds of Texas Hold'em,
   Blackjack and Fujirkle (apps/fujinet, make test: FJ_TEST; FJ_APP_HOLDEM,
   FJ_APP_BJ or FJ_APP_FK says which), as tests/fujinet_play.c is Five
   Card Stud's and Fujitzee's. Each reads its session file in the top
   folder, HOLDEM.TST, BJ.TST or FK.TST: one line, "run" and its options
   (word:value):

   all    table:N   started alone (no join file): the N-th table of the
                    server's list clicked (0 the first)
          err:1     an error said: ERR.RAW, then quit
          save:1    GAMES.CFG saved first (fj_cfg_save: name= written, the
                    other lines kept)
   holdem hands:N   N hands seen to their end (round 5), then Leave the
                    table, the tables' list, Quit; never a fold: a bet
                    (Bet) every other turn, else check or call (all-in
                    when nothing else)
   bj     hands:N   N hands to their end (round 5), then leave: Bet 10
                    each betting round, then hit below 17, else stand
                    (Double on 10 or 11 when offered)
   fk     games:N   N games to their end (round 99), then leave: ready
                    before a game; each turn every die that scores
                    picked (a click on each), then the rest thrown while
                    the turn has less than 300 and 3 dice or more are
                    left (all six set aside: thrown again), else banked
          rounds:N  leave after N of our turns, before the game's end

   Every action is a click (the program's own click handler, at the
   button's, die's or row's place). Screens: HOLDEM1.RAW (our first turn),
   HOLDEM2.RAW (a hand's end), HOLDEMT.RAW (the tables after leaving);
   BJ1.RAW, BJ2.RAW, BJT.RAW the same; FK0.RAW (ready), FK1.RAW (our first
   dice picked), FKF.RAW (a Fujirkle seen), FK2.RAW (the game's end),
   FKT.RAW. Console lines: "HOLDEM STATE ...", "HOLDEM HAND <the result>",
   "BJ STATE ...", "BJ HAND <the result>", "FK STATE ...", "FK OVER <the
   prompt>"; "FJ STUCK" when nothing has moved for 3 minutes (emulated).
   MIT licence (see LICENSE). */
#include <string.h>
#include "../apps/fujinet/common/fj.h"
#include "../apps/sysui/sysui.h"

extern char t_session[16];
extern char t_arg[48];
void __fastcall__ t_read(const char *name);
extern unsigned char *t_st, *t_mode, *t_ntab;

static unsigned char started, leaving, picked_table;
static unsigned int last_move;          /* (the frame of the last progress) */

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

static void __fastcall__ start(const char *file)
{
    if (started)
        return;
    started = 1;
    t_read(file);
    t_say2("FJ TEST ", t_arg);
    last_move = fj_now();
    if (opt("save", 0))                 /* (V1203: the name saved, the other lines kept) */
        t_saynum("FJ SAVE ", fj_cfg_save());
}

static void progress(void)
{
    last_move = fj_now();
}

/* the common steps of a tick: 1 if the tick is done with */
static unsigned char __fastcall__ common(const char *file, const char *pfx, const char *tables_shot,
                                         void (*click)(unsigned int, unsigned int))
{
    start(file);
    if (fj_busy)
        return 1;
    if (opt("err", 0) && fj_fails >= 2) {
        snap("ERR.RAW");
        fj_quit(0);
        return 1;
    }
    if (fj_now() - last_move > 60u * 180u) {
        t_say("FJ STUCK");
        t_end(pfx);
        return 1;
    }
    if (*t_mode == 0) {                 /* the tables' list */
        if (leaving && fj_len) {
            snap(tables_shot);
            fj_quit(0);
        } else if (!leaving && !picked_table && *t_ntab) {
            picked_table = 1;           /* (started alone: a table clicked) */
            progress();
            t_saynum("FJ PICK TABLE ", opt("table", 0));
            click(40, 80 + 16 * opt("table", 0) + 4);
        }
        return 1;
    }
    return leaving;
}

static void __fastcall__ leave(const char *what, void (*click)(unsigned int, unsigned int))
{
    leaving = 1;
    t_say(what);
    click(8 * 8, 36);                   /* the toolbar's Leave the table */
}

#ifdef FJ_APP_HOLDEM
/*================================================================ Texas Hold'em */
void __fastcall__ stud_click(unsigned int x, unsigned int y);
extern unsigned char *t_nbtn;
extern unsigned int *t_bx, *t_bxr, *t_by;
static unsigned char hands, last_round = 0xFF, snapped1, snapped2, turns;
#define H_MOVES 99

void t_holdem_state(void)
{
    static char t[72];
    char *p;
    unsigned char r = t_st[81];
    p = strcpy(t, "HOLDEM STATE r=") + 15;
    p = fj_num(p, r);
    p = fj_num(strcpy(p, " a=") + 3, t_st[84] == 0xFF ? 99 : t_st[84]);
    p = fj_num(strcpy(p, " n=") + 3, t_st[164]);
    p = fj_num(strcpy(p, " pot=") + 5, t_st[82] | t_st[83] << 8);
    p = fj_num(strcpy(p, " moves=") + 7, *t_nbtn);
    p = strcpy(p, " c=") + 3;
    fj_str(p, t_st + 87, 10);
    t_say(t);
    if (r != last_round)
        progress();
    if (r == 5 && last_round != 5) {
        ++hands;
        fj_str(t, t_st, 70);
        t_say2("HOLDEM HAND ", t);
        if (!snapped2) {
            snapped2 = 1;
            snap("HOLDEM2.RAW");
        }
    }
    last_round = r;
}

void t_holdem_tick(void)
{
    unsigned char i, pick, c0, c1;
    if (common("HOLDEM.TST", "HOLDEM", "HOLDEMT.RAW", stud_click))
        return;
    if (hands >= opt("hands", 1)) {
        leave("HOLDEM LEAVE", stud_click);
        return;
    }
    if (!*t_nbtn)
        return;
    /* our turn: never fold; a bet every other turn, else check or call */
    pick = 0;
    for (i = 0; i < *t_nbtn; ++i) {
        c0 = t_st[H_MOVES + 13 * i] | 0x20;
        c1 = t_st[H_MOVES + 13 * i + 1] | 0x20;
        if (c0 == 'f' || (c0 == 'a' && pick))
            continue;
        if (!pick || (c0 == 'c' && !(turns & 1)) || (c0 == 'b' && c1 == 'l' && (turns & 1)))
            pick = i + 1;
    }
    if (!pick)
        pick = 1;
    --pick;
    if (!snapped1) {
        snapped1 = 1;
        snap("HOLDEM1.RAW");
    }
    ++turns;
    progress();
    stud_click((t_bx[pick] + t_bxr[pick]) >> 1, *t_by + 7);
}
#endif

#ifdef FJ_APP_BJ
/*================================================================ Blackjack */
void __fastcall__ bj_click(unsigned int x, unsigned int y);
extern unsigned char *t_nbtn;
extern unsigned int *t_bx, *t_bxr, *t_by;
static unsigned char hands, last_round = 0xFF, snapped1, snapped2;

void t_bj_state(void)
{
    static char t[72];
    char *p;
    unsigned char r = t_st[41];
    p = strcpy(t, "BJ STATE r=") + 11;
    p = fj_num(p, r);
    p = fj_num(strcpy(p, " a=") + 3, t_st[42] == 0xFF ? 99 : t_st[42]);
    p = fj_num(strcpy(p, " h=") + 3, t_st[43]);
    p = fj_num(strcpy(p, " n=") + 3, t_st[135]);
    p = fj_num(strcpy(p, " moves=") + 7, *t_nbtn);
    p = strcpy(p, " d=") + 3;
    fj_str(p, t_st + 46, 20);
    p += strlen(p);
    p = strcpy(p, " me=") + 4;
    fj_str(p, t_st + 136 + 21 + 5, 16);
    t_say(t);
    if (r != last_round)
        progress();
    if (r == 5 && last_round != 5) {
        ++hands;
        fj_str(t, t_st, 40);
        p = t + strlen(t);
        p = fj_num(strcpy(p, "; us ") + 5, t_st[136 + 21 + 2]);
        p = fj_num(strcpy(p, " result ") + 8, t_st[136 + 21 + 4]);
        p = fj_num(strcpy(p, " chips ") + 7, t_st[136 + 10] | t_st[136 + 11] << 8);
        t_say2("BJ HAND ", t);
        if (!snapped2) {
            snapped2 = 1;
            snap("BJ2.RAW");
        }
    }
    last_round = r;
}

static unsigned char __fastcall__ btn(char c0, char c1)
{
    unsigned char i;
    for (i = 0; i < *t_nbtn; ++i)
        if ((t_st[70 + 13 * i] | 0x20) == c0 && (t_st[71 + 13 * i] | 0x20) == c1)
            return i;
    return 0xFF;
}

void t_bj_tick(void)
{
    unsigned char pick, total, h;
    if (common("BJ.TST", "BJ", "BJT.RAW", bj_click))
        return;
    if (hands >= opt("hands", 1) && t_st[41] != 1 && t_st[41] != 2) {
        leave("BJ LEAVE", bj_click);
        return;
    }
    if (!*t_nbtn)
        return;
    if (t_st[41] == 1) {                /* the bets: 10 */
        pick = btn('b', '1');
    } else {
        h = t_st[43] > 1 ? 0 : t_st[43];
        total = t_st[136 + 21 + 22 * h + 2];
        pick = 0xFF;
        if (total == 10 || total == 11)
            pick = btn('d', 'd');
        if (pick == 0xFF)
            pick = btn(total < 17 ? 'h' : 's', total < 17 ? 'i' : 't');
        if (!snapped1) {
            snapped1 = 1;
            snap("BJ1.RAW");
        }
    }
    if (pick == 0xFF)
        pick = 0;
    progress();
    bj_click((t_bx[pick] + t_bxr[pick]) >> 1, *t_by + 7);
}
#endif

#ifdef FJ_APP_FK
/*================================================================ Fujirkle */
void __fastcall__ fk_click(unsigned int x, unsigned int y);
extern unsigned char *t_pick, *t_bkind;
extern unsigned int *t_rb[5];
static unsigned char games, last_round = 0xFF, phase, snapped0, snapped1, snappedf, readied, turns;

void t_fk_state(void)
{
    static char t[72];
    char *p;
    unsigned char r = t_st[63];
    p = strcpy(t, "FK STATE r=") + 11;
    p = fj_num(p, r);
    p = fj_num(strcpy(p, " a=") + 3, t_st[64] == 0xFF ? 99 : t_st[64]);
    p = fj_num(strcpy(p, " c=") + 3, t_st[67]);
    p = fj_num(strcpy(p, " s=") + 3, t_st[68]);
    p = fj_num(strcpy(p, " t=") + 3, t_st[69] | t_st[70] << 8);
    p = strcpy(p, " d=") + 3;
    fj_str(p, t_st + 71, 6);
    p += strlen(p);
    p = strcpy(p, " x=") + 3;
    fj_str(p, t_st + 85, 6);
    p += strlen(p);
    p = fj_num(strcpy(p, " n=") + 3, t_st[0]);
    p = fj_num(strcpy(p, " me=") + 4, t_st[99 + 11] | t_st[99 + 12] << 8);
    t_say(t);
    if (r != last_round)
        progress();
    if ((t_st[68] & 1) && !snappedf) {
        snappedf = 1;
        snap("FKF.RAW");
    }
    if (r == 99 && last_round != 99) {
        ++games;
        fj_str(t, t_st + 22, 40);
        t_say2("FK OVER ", t);
        snap("FK2.RAW");
    }
    if (r == 0)
        readied = t_st[99 + 10] == 1;
    phase = 0;
    last_round = r;
}

void t_fk_tick(void)
{
    unsigned char i, n, c;
    unsigned int t;
    if (common("FK.TST", "FK", "FKT.RAW", fk_click))
        return;
    if (games >= opt("games", 1) || (opt("rounds", 0) && turns >= opt("rounds", 0) && !t_st[67])) {
        if (games == 0)
            snap("FK2.RAW");
        leave("FK LEAVE", fk_click);
        return;
    }
    /* before a game: ready */
    if (t_st[63] == 0 && *t_bkind == 2 && !readied) {
        if (!snapped0) {
            snapped0 = 1;
            snap("FK0.RAW");
        }
        readied = 1;
        progress();
        fk_click((*t_rb[0] + *t_rb[1]) >> 1, *t_rb[4] + 7);
        return;
    }
    if (*t_bkind != 1 || !t_st[67] || phase > 1)
        return;
    n = strlen((const char *)t_st + 71);
    if (phase == 0) {                   /* every die that scores picked */
        for (i = 0; i < n; ++i)
            if (t_st[85 + i] == '1' && !t_pick[i])
                fk_click((2 + 7 * i) * 8 + 16, 14 * 8 + 16);
        phase = 1;
        return;
    }
    /* thrown again, or banked */
    for (c = i = 0; i < n; ++i)
        c += t_pick[i];
    if (!c)
        return;
    if (!snapped1) {
        snapped1 = 1;
        snap("FK1.RAW");
    }
    t = t_st[69] | t_st[70] << 8;
    phase = 2;
    ++turns;
    progress();
    if (c == n || (t < 300 && n - c >= 3)) {
        t_say("FK ROLL");
        fk_click((*t_rb[0] + *t_rb[1]) >> 1, *t_rb[4] + 7);
    } else {
        t_say("FK BANK");
        fk_click((*t_rb[2] + *t_rb[3]) >> 1, *t_rb[4] + 7);
    }
}
#endif
