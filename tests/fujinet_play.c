/* gate fujinet (DECISIONS V1000-V1019): the test builds of Veranda Games
   Lobby, Five Card Stud and Fujitzee (apps/fujinet, make test: FJ_TEST;
   FJ_APP_LOBBY, FJ_APP_STUD or FJ_APP_TZEE says which). Each reads its
   session file in the top folder, LOBBY.TST, STUD.TST or TZEE.TST: one
   line, "run" and its options (word:value):

   lobby  game:N    the N-th game of the list clicked (0 the first)
          key:K     (V1220) the game with appkey K clicked, wherever it is
          table:N   the N-th table clicked, then Join (the game's test
                    build is started: it plays its own session)
          snap:1    LOBBY.RAW once the tables are shown, TABLE.RAW once
                    one is picked
          quit:1    quit once the list is shown (no join)
          stay:N    (with quit:1) N seconds first: the lobby's own
                    refreshes (every 30 s) seen
   stud   hands:N   N hands seen to their end (round 5), then Leave the
                    table, the tables' list, Quit
          bet:1     a bet (Bet 5 or Bet 10) when there is one, else
                    check, call or post; never fold
   tzee   games:N   N games played to their end (round 99), then Leave,
                    the tables' list, Quit: ready clicked before a game;
                    each turn the dice of the most common value kept (a
                    click on each), one Roll, then the best score row
                    clicked
          rounds:N  (V1016) leave after N rows scored, before the game's
                    end (a few rounds at a real table)
   sea    (V1220, SEA.TST) games:N  N games played to their end (status
                    99), then Leave, the tables' list, Quit: ready clicked
                    before a game; the five ships placed, four by clicks on
                    our sea (the second turned with R first), the fifth by
                    the arrow keys and Return (SEA0.RAW: its preview),
                    Send the fleet clicked; each turn a
                    click on a rival's sea: next to an unsunk hit, else
                    a checkerboard cell
          table:N   started alone: the N-th table of the list clicked
          turns:N   leave after N shots of ours (a few turns at a table)

   Every action is a click (the program's own click handler, at the
   button's or row's place). Screens: STUD1.RAW (our first turn),
   STUD2.RAW (a hand's end), STUDT.RAW (the tables after leaving),
   TZEE0.RAW (ready), TZEE1.RAW (our first turn after the roll),
   TZEE2.RAW (the game's end), TZEET.RAW, SEA0.RAW (placing), SEA1.RAW
   (our first turn), SEA2.RAW (the game's end), SEA3.RAW (turns:N: when
   leaving), SEAT.RAW, ERR.RAW (an error said, with
   err:1: then quit). Console lines: "STUD STATE ...", "STUD HAND <the
   result>", "TZEE STATE ...", "TZEE OVER <the prompt>", "SEA STATE ...", "SEA OVER <the
   prompt>"; "FJ STUCK" when
   nothing has moved for 3 minutes (emulated). MIT licence (see LICENSE). */
#include <string.h>
#include "../apps/fujinet/common/fj.h"
#include "../apps/sysui/sysui.h"

extern char t_session[16];
extern char t_arg[48];
void __fastcall__ t_read(const char *name);

static unsigned char started;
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
}

static void __fastcall__ stuck(const char *pfx)
{
    if (fj_now() - last_move > 60u * 180u) {
        t_say("FJ STUCK");
        t_end(pfx);
    }
}

static void progress(void)
{
    last_move = fj_now();
}

/* an error said and err:1: the screen, then quit */
static unsigned char __fastcall__ err_end(void)
{
    if (opt("err", 0) && fj_fails >= 2) {
        snap("ERR.RAW");
        fj_quit(0);
        return 1;
    }
    return 0;
}

#ifdef FJ_APP_LOBBY
/*================================================================ the lobby */
void __fastcall__ lobby_click(unsigned int x, unsigned int y);
extern unsigned int *t_join[3];         /* the Join button: left, top, right */
unsigned char __fastcall__ t_game_of(unsigned char key);
static unsigned char lstep;
static unsigned int stay_at;

void t_lobby_tick(void)
{
    start("LOBBY.TST");
    if (fj_busy)
        return;
    if (err_end())
        return;
    stuck("LOBBY");
    switch (lstep) {
    case 1:                             /* the games and the first game's tables */
        if (opt("snap", 0))
            snap("LOBBY.RAW");
        if (opt("quit", 0)) {
            if (opt("stay", 0)) {
                lstep = 6;              /* (V1015: the lobby's own refreshes first) */
                stay_at = fj_now();
                return;
            }
            fj_quit(0);
            return;
        }
        lstep = 2;
        if (opt("key", 0)) {
            lobby_click(40, 80 + 16 * t_game_of(opt("key", 0)) + 4);
            lstep = 3;
        } else if (opt("game", 0)) {
            lobby_click(40, 80 + 16 * opt("game", 0) + 4);
            lstep = 3;                  /* (its tables come) */
        }
        return;
    case 2:
        lobby_click(340, 80 + 16 * opt("table", 0) + 4);
        lstep = 4;
        return;
    case 6:
        if (fj_now() - stay_at > 60u * opt("stay", 0))
            fj_quit(0);
        return;
    case 4:
        if (opt("snap", 0))
            snap("TABLE.RAW");
        lstep = 5;
        t_say("LOBBY CLICK JOIN");
        lobby_click((*t_join[0] + *t_join[2]) >> 1, *t_join[1] + 7);
        return;
    }
}

/* the lobby's tables have come */
void t_lobby_tables(void)
{
    progress();
    if (lstep == 0)
        lstep = 1;
    else if (lstep == 3)
        lstep = 2;
}
#endif

#ifdef FJ_APP_STUD
/*================================================================ Five Card Stud */
void __fastcall__ stud_click(unsigned int x, unsigned int y);
extern unsigned char *t_st, *t_nbtn, *t_mode;
extern unsigned int *t_bx, *t_bxr, *t_by;
static unsigned char hands, last_round = 0xFF, snapped1, snapped2, leaving, turns;

void t_stud_state(void)
{
    static char t[60];
    char *p;
    unsigned char r = t_st[81];
    p = strcpy(t, "STUD STATE r=") + 13;
    p = fj_num(p, r);
    p = fj_num(strcpy(p, " a=") + 3, t_st[84] == 0xFF ? 99 : t_st[84]);
    p = fj_num(strcpy(p, " n=") + 3, t_st[153]);
    p = fj_num(strcpy(p, " pot=") + 5, t_st[82] | t_st[83] << 8);
    p = fj_num(strcpy(p, " moves=") + 7, *t_nbtn);
    t_say(t);
    if (r != last_round)
        progress();
    if (r == 5 && last_round != 5) {
        ++hands;
        fj_str(t, t_st, 59);
        t_say2("STUD HAND ", t);
        if (!snapped2) {
            snapped2 = 1;
            snap("STUD2.RAW");
        }
    }
    last_round = r;
}

void t_stud_tick(void)
{
    unsigned char i, pick, c0, c1;
    start("STUD.TST");
    if (fj_busy)
        return;
    if (err_end())
        return;
    stuck("STUD");
    if (*t_mode == 0) {                 /* the tables' list */
        if (leaving && fj_len) {
            snap("STUDT.RAW");
            fj_quit(0);
        }
        return;
    }
    if (hands >= opt("hands", 1) && !leaving) {
        leaving = 1;
        t_say("STUD LEAVE");
        stud_click(8 * 8, 36);          /* the toolbar's Leave the table */
        return;
    }
    if (!*t_nbtn || leaving)
        return;
    /* our turn: never fold; a bet when asked, else check, call or post */
    pick = 0;
    for (i = 0; i < *t_nbtn; ++i) {
        c0 = t_st[88 + 13 * i] | 0x20;
        c1 = t_st[89 + 13 * i] | 0x20;
        if (c0 == 'f')
            continue;
        if (!pick || (opt("bet", 0) && c0 == 'b' && c1 != 'b' && (turns & 1)))
            pick = i + 1;
    }
    if (!pick)
        pick = 1;
    --pick;
    if (!snapped1) {
        snapped1 = 1;
        snap("STUD1.RAW");
    }
    ++turns;
    progress();
    stud_click((t_bx[pick] + t_bxr[pick]) >> 1, *t_by + 7);
}
#endif

#ifdef FJ_APP_TZEE
/*================================================================ Fujitzee */
void __fastcall__ tzee_click(unsigned int x, unsigned int y);
extern unsigned char *t_st, *t_keep, *t_mode, *t_rkind;
extern unsigned int *t_rb[3];
static unsigned char games, last_round = 0xFF, phase, leaving, snapped0, snapped1, readied, scored;

void t_tzee_state(void)
{
    static char t[60];
    char *p;
    unsigned char r = t_st[63];
    p = strcpy(t, "TZEE STATE r=") + 13;
    p = fj_num(p, r);
    p = fj_num(strcpy(p, " a=") + 3, t_st[65] == 0xFF ? 99 : t_st[65]);
    p = fj_num(strcpy(p, " l=") + 3, t_st[64]);
    p = strcpy(p, " d=") + 3;
    fj_str(p, t_st + 68, 5);
    p += strlen(p);
    p = fj_num(strcpy(p, " n=") + 3, t_st[0]);
    t_say(t);
    if (r != last_round)
        progress();
    if (r == 99 && last_round != 99) {
        ++games;
        fj_str(t, t_st + 22, 40);
        t_say2("TZEE OVER ", t);
        snap("TZEE2.RAW");
    }
    if (r == 0)
        readied = (t_st[95 + 10] == 1);
    last_round = r;
}

void t_tzee_tick(void)
{
    unsigned char i, v, best, cnt[7];
    signed char s, bs;
    start("TZEE.TST");
    if (fj_busy)
        return;
    if (err_end())
        return;
    stuck("TZEE");
    if (*t_mode == 0) {
        if (leaving && fj_len) {
            snap("TZEET.RAW");
            fj_quit(0);
        }
        return;
    }
    if ((games >= opt("games", 1) || (opt("rounds", 0) && scored >= opt("rounds", 0) && phase == 0)) && !leaving) {
        leaving = 1;
        if (games == 0)
            snap("TZEE2.RAW");
        t_say("TZEE LEAVE");
        tzee_click(8 * 8, 36);
        return;
    }
    if (leaving)
        return;
    /* before a game: ready */
    if (t_st[63] == 0 && *t_rkind == 2 && !readied) {
        if (!snapped0) {
            snapped0 = 1;
            snap("TZEE0.RAW");
        }
        readied = 1;
        progress();
        tzee_click((*t_rb[0] + *t_rb[1]) >> 1, *t_rb[2] + 7);
        return;
    }
    /* our turn (a game on, our column active, not watching) */
    if (!(t_st[65] == 0 && !t_st[67] && t_st[63] && t_st[63] != 99)) {
        phase = 0;
        return;
    }
    if (phase == 0 && t_st[64] == 2) {  /* the server's first throw: keep the most common value */
        memset(cnt, 0, sizeof cnt);
        for (i = 0; i < 5; ++i)
            ++cnt[t_st[68 + i] & 7];
        for (best = 1, v = 2; v <= 6; ++v)
            if (cnt[v] >= cnt[best])
                best = v;
        for (i = 0; i < 5; ++i)
            if ((t_st[68 + i] & 7) == best && !t_keep[i])
                tzee_click((2 + 6 * i) * 8 + 16, 110);
        phase = 1;
        return;
    }
    if (phase == 1) {                   /* one roll */
        if (*t_rkind == 1)
            tzee_click((*t_rb[0] + *t_rb[1]) >> 1, *t_rb[2] + 7);
        phase = 2;
        return;
    }
    if (phase == 2 && t_st[64] < 2) {   /* the best row */
        if (!snapped1) {
            snapped1 = 1;
            snap("TZEE1.RAW");
        }
        bs = -1;
        best = 0;
        for (i = 0; i < 15; ++i) {
            s = (signed char)t_st[80 + i];
            if (i != 6 && i != 7 && s > bs) {
                bs = s;
                best = i;
            }
        }
        progress();
        phase = 3;
        ++scored;
        tzee_click(52 * 8 + 16, 72 + 16 * best + 4);
    }
}
#endif

#ifdef FJ_APP_SEA
/*================================================================ Sea Battle (V1220) */
#include "../apps/fujinet/sea/sea.h"
void __fastcall__ sea_click(unsigned int x, unsigned int y);
void __fastcall__ sea_key(unsigned char k);
extern struct seast *t_st;
extern unsigned char *t_mode, *t_view;
static unsigned char sgames, last_status = 0xFF, sleaving, readied, placed, nshots, sent, picked, snapped1, waited;
/* where the test puts the fleet: the cells and whether turned (down) */
static const unsigned char at[5] = { 0, 19, 40, 66, 98 }, down[5] = { 0, 1, 0, 0, 0 };
static unsigned char early;
static unsigned int early_x, early_y;

/* (V1283) the placing screen about to be drawn: a click on the first
   ship's cell made while it draws, as the interrupt leaves one (the press
   and the release both seen, the main loop not run between): the button
   up, pressFlag's SET_MOUSE set, the pointer there. Sea Battle takes it
   after the drawing (late_click): the Flagship goes there */
void t_sea_drawing(void)
{
    if (early)
        return;
    early = 1;
    early_x = mouseXPos;
    early_y = mouseYPosW;
    __asm__("sei");
    mouseXPos = (sx[0] << 3) + 16 * (at[0] % 10) + 8;
    mouseYPosW = (sy[0] << 3) + 16 * (at[0] / 10) + 8;
    mouseData = 0x80;
    pressFlag |= SET_MOUSE;
    __asm__("cli");
}

void t_sea_state(void)
{
    static char t[60];
    char *p;
    unsigned char s = t_st->status;
    p = strcpy(t, "SEA STATE s=") + 12;
    p = fj_num(p, s);
    p = fj_num(strcpy(p, " p=") + 3, t_st->pstat);
    p = fj_num(strcpy(p, " a=") + 3, t_st->active < 0 ? 99 : t_st->active);
    p = fj_num(strcpy(p, " n=") + 3, t_st->n);
    p = fj_num(strcpy(p, " last=") + 6, t_st->last);
    t_say(t);
    if (s != last_status)
        progress();
    if (s == ST_OVER && last_status != ST_OVER) {
        ++sgames;
        t_say2("SEA OVER ", t_st->prompt);
        snap("SEA2.RAW");
    }
    if (s == ST_LOBBY)
        readied = t_st->n && t_st->pl[0].st == PS_READY;
    if (s != ST_PLACE)
        placed = sent = 0;
    last_status = s;
}

/* a cell to shoot at: next to a hit on a rival not all sunk, else a checkerboard cell, else any open one */
static unsigned char __fastcall__ open1(unsigned char c)
{
    unsigned char k;
    for (k = 1; k < t_st->n; ++k)
        if (t_st->pl[k].has && t_st->pl[k].st == PS_PLAYING && !t_st->pl[k].field[c])
            return 1;
    return 0;
}

static unsigned char target(void)
{
    unsigned char k, c, x, y;
    for (k = 1; k < t_st->n; ++k)
        if (t_st->pl[k].has && t_st->pl[k].st == PS_PLAYING)
            for (c = 0; c < 100; ++c)
                if (t_st->pl[k].field[c] == 1) {
                    x = c % 10;
                    y = c / 10;
                    if (x && !t_st->pl[k].field[c - 1])
                        return c - 1;
                    if (x < 9 && !t_st->pl[k].field[c + 1])
                        return c + 1;
                    if (y && !t_st->pl[k].field[c - 10])
                        return c - 10;
                    if (y < 9 && !t_st->pl[k].field[c + 10])
                        return c + 10;
                }
    for (c = 0; c < 100; ++c)
        if (((c + c / 10) & 1) == 0 && open1(c))
            return c;
    for (c = 0; c < 100 && !open1(c); ++c)
        ;
    return c;
}

void t_sea_tick(void)
{
    unsigned char c;
    start("SEA.TST");
    if (fj_busy)
        return;
    if (err_end())
        return;
    stuck("SEA");
    if (*t_mode == 0) {                 /* the tables' list */
        if (sleaving && fj_len) {
            snap("SEAT.RAW");
            fj_quit(0);
        } else if (!sleaving && ntab && !picked) {
            picked = 1;
            sea_click(40, 80 + 16 * opt("table", 0) + 4);
        }
        return;
    }
    if ((sgames >= opt("games", 1) || (opt("turns", 0) && nshots >= opt("turns", 0))) && !sleaving) {
        sleaving = 1;
        if (!sgames)
            snap("SEA3.RAW");           /* (turns:N: the seas after our shots) */
        t_say("SEA LEAVE");
        sea_click(8 * 8, 36);           /* the toolbar's Leave the table */
        return;
    }
    if (sleaving)
        return;
    if (*t_view == V_LOBBY && !readied && (bon & (1 << B_READY))) {
        readied = 1;
        progress();
        sea_click(bl[B_READY] + 8, bt[B_READY] + 7);
        return;
    }
    if (*t_view == V_PLACE && !sent) {
        if (early == 1) {
            early = 2;
            __asm__("sei");
            mouseXPos = early_x;        /* (the pointer back where it was) */
            mouseYPosW = early_y;
            __asm__("cli");
            if (pcode[0] == at[0] && psel == 1) {
                t_say("SEA EARLY CLICK PLACED");
                placed = 1;
            } else
                t_say("SEA EARLY CLICK LOST");
            return;
        }
        if (placed == 4 && psel == 4 && early == 2) {
            /* (V1282) Return with the last ship in hand: on a placed ship's
               cell, then with no cell pointed at: nothing is picked up or
               put anywhere, a word in the status line */
            early = 3;
            da = at[0];
            sd(P_HOVER);
            sea_key(13);
            da = 0xFF;
            sd(P_HOVER);
            sea_key(13);
            t_say(pcode[0] == at[0] && pcode[1] == at[1] + 100 && pcode[2] == at[2] && pcode[3] == at[3] &&
                  pcode[4] == NOSHIP && psel == 4 ? "SEA RETURN IN HAND KEPT" : "SEA RETURN IN HAND CHANGED THE FLEET");
            return;
        }
        if (placed < 5) {
            if (psel != placed)         /* (each ship in turn: the next is in hand) */
                return;
            if (down[placed] != pdir)
                sea_key('r');
            c = at[placed];
            if (placed == 4) {
                /* the last by the keys: the arrows move the preview from
                   the top left (green where it fits), Return puts it down */
                keyDataMods = KEYM_ARROW;
                for (c = 0; c < 18; ++c)
                    sea_key(c < 10 ? KEY_DOWN : KEY_RIGHT);
                keyDataMods = 0;
                snap("SEA0.RAW");
                sea_key(13);
            } else
                sea_click((sx[0] << 3) + 16 * (c % 10) + 8, (sy[0] << 3) + 16 * (c / 10) + 8);
            ++placed;
            progress();
            return;
        }
        sent = 1;
        sea_click(bl[B_SEND] + 8, bt[B_SEND] + 7);
        return;
    }
    if (*t_view != V_GAME || t_st->active != 0 || t_st->pstat != PS_PLAYING || t_st->status < ST_GAME ||
        t_st->status == ST_OVER)
        return;
    /* our turn: a click on the first rival's sea (the shot falls on every rival) */
    if (!snapped1) {
        if (!waited++)
            return;                     /* (a pass for the screen to settle) */
        snapped1 = 1;
        snap("SEA1.RAW");
    }
    c = target();
    for (waited = 1; waited < t_st->n && !(t_st->pl[waited].has && t_st->pl[waited].st == PS_PLAYING); ++waited)
        ;
    ++nshots;
    progress();
    sea_click((sx[waited] << 3) + 16 * (c % 10) + 8, (sy[waited] << 3) + 16 * (c / 10) + 8);
}
#endif
