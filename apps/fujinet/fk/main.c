/* Fujirkle (DECISIONS V1200-V1219): a Veranda client for the FujiNet Game
   System's Fujirkle server, a Farkle-style game of six dice to 10,000
   points, at the same tables as the Atari, Apple II, CoCo and MS-DOS
   clients.

   The server (docs/FUJINET.md): GET <server>/tables lists the tables;
   /state?table=&player= seats the player at a first call (a watcher when
   a game is on) and gives the table, this player first; /ready says this
   player is ready (or not again) before a game; on this player's turn
   /roll/<mask> sets the dice marked 1 aside and throws the rest (all six
   again when none is left: hot dice), /bank/<mask> sets them aside and
   banks the turn's score; every die set aside must score (the server
   refuses the rest, the state unchanged); a throw with nothing that
   scores is a Fujirkle: the turn's score lost. /leave gives the seat
   up. Every answer in bin=1's fixed record. The server plays a turn not
   played in time (the best dice, banked); a player silent for 5 minutes
   is dropped. The table is polled every 1.5 s.

   Started by Veranda Games Lobby (its GAMES.JN), or alone: the server's
   tables (FujiNet's public one, or GAMES.CFG's fujirkle=) to pick from.
   The dice are Fujitzee's (common/art.txt). MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */
#include "../common/fjart.h"

#define APP "Fujirkle"
enum { K_TABLES = 1, K_STATE, K_ACT, K_LEAVE };
enum { M_TABLES, M_PLAY };

/* the state's record (bin=1) */
#define S_NPL 0
#define S_NAME 1                /* 20 + NUL */
#define S_PROMPT 22             /* 40 + NUL */
#define S_ROUND 63              /* 0 before a game, 1 on, 99 the game's end */
#define S_ACTIVE 64
#define S_TIME 65
#define S_VIEW 66
#define S_MOVES 67              /* 1 roll, 2 bank: 0 not our move */
#define S_STATUS 68             /* 1: this throw is a Fujirkle */
#define S_TURN 69               /* the turn's score so far (2) */
#define S_DICE 71               /* the dice to throw or set aside, 6 + NUL */
#define S_KEPT 78               /* set aside this turn, 6 + NUL */
#define S_SEL 85                /* which of S_DICE can score, 6 + NUL */
#define S_MASK 92               /* the last mask sent, 6 + NUL */
#define S_PL 99                 /* each 13: name 8 + NUL, alias, ready (-2 watching), score (2) */
#define PL_SIZE 13
#define MAXPL 8
#define S_SIZE (S_PL + MAXPL * PL_SIZE)
#define TARGET 10000

static unsigned char st[S_SIZE], old[S_SIZE];
static unsigned char have, mode, pick[6];
static char line[96];
static char server[72];
#define FELT (theme_none() ? 0 : SAGE)

#define NTAB 12
static char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
static unsigned char ntab;

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };

/* the places (cards of the screen): the dice at the left, the players at
   the right */
#define DICE_Y 14
#define KEPT_Y 23
#define BTN_Y 29
#define TIMER_Y 32
#define PX 46

#define cap(s) fj_cap(s, 1)

static unsigned char mine_now(void)
{
    return st[S_MOVES] && !st[S_VIEW] && (signed char)st[S_ACTIVE] == 0;
}

static unsigned char ndice(void)
{
    return strlen((const char *)st + S_DICE);
}

/* the score of the dice picked, every one of them in a scoring set: each
   1 100, each 5 50, three of a kind the face x 100 (three 1s 1000), four
   x 2, five x 4, six x 8, a straight 1-6 or three pairs 1500 (with six
   dice); -1 if one of them does not score, 0 none picked */
static int score_pick(void)
{
    unsigned char c[7], i, n = 0, pairs = 0, v;
    int s = 0, b;
    memset(c, 0, 7);
    for (i = 0; i < ndice(); ++i)
        if (pick[i]) {
            v = st[S_DICE + i] - '0';
            if (v < 1 || v > 6)
                return -1;
            ++c[v];
            ++n;
        }
    if (!n)
        return 0;
    if (n == 6) {
        for (i = 1; i <= 6; ++i)
            if (c[i] == 2)
                ++pairs;
        if (pairs == 3)
            return 1500;
        for (i = 1; i <= 6 && c[i] == 1; ++i)
            ;
        if (i == 7)
            return 1500;
    }
    for (i = 1; i <= 6; ++i) {
        v = c[i];
        if (v >= 3) {
            b = i == 1 ? 1000 : i * 100;
            for (; v > 3; --v)
                b <<= 1;
            s += b;
        } else if (i == 1)
            s += 100 * v;
        else if (i == 5)
            s += 50 * v;
        else if (v)
            return -1;
    }
    return s;
}

/*---------------------------------------------------------------- drawing */
static void draw_head(void)
{
    fj_area(1, 7, 43, 4, FELT);
    fj_str(line, st + S_NAME, 20);
    cap(line);
    fj_text(16, 56, line, 0);
    fj_str(line, st + S_PROMPT, 40);
    fj_cap(line, 0);
    fj_text(16, 72, line, 1);
}

static void draw_dice(void)
{
    unsigned char i, v, c, n = ndice(), mine = mine_now(), fk = st[S_STATUS] & 1;
    char *q;
    fj_area(1, DICE_Y - 2, 43, 2, FELT);
    q = fj_num(strcpy(line, "This turn: ") + 11, fj_u16(st + S_TURN));
    if (mine) {
        int s = score_pick();
        if (s > 0) {
            q = fj_num(strcpy(q, ", the dice picked: ") + 19, s);
        } else if (s < 0)
            q = strcpy(q, ", the dice picked do not all score") + 34;
    }
    *q = 0;
    fj_text(16, (DICE_Y - 2) << 3, st[S_ROUND] && st[S_ROUND] != 99 ? line : "", 0);
    for (i = 0; i < 6; ++i) {
        v = i < n ? st[S_DICE + i] - '0' : 0;
        if (v < 1 || v > 6)
            fj_area(2 + 7 * i, DICE_Y, 4, 4, FELT);
        else {
            c = PAPER;
            if (fk)
                c = RED;
            else if (mine && pick[i])
                c = YELLOW;
            else if (mine && st[S_SEL + i] != '1')
                c = CHROME;
            art_die(2 + 7 * i, DICE_Y, v, c);
        }
    }
    fj_area(1, DICE_Y + 4, 43, 2, FELT);
    if (mine)
        for (i = 0; i < n; ++i)
            fj_text((2 + 7 * i) * 8 + 2, (DICE_Y + 4) << 3, pick[i] ? "picked" : "", 0);
}

static void draw_kept(void)
{
    unsigned char i, v, n = strlen((const char *)st + S_KEPT);
    fj_area(1, KEPT_Y - 2, 43, 6, FELT);
    if (!n)
        return;
    fj_text(16, (KEPT_Y - 2) << 3, "Set aside this turn:", 0);
    for (i = 0; i < n && i < 6; ++i) {
        v = st[S_KEPT + i] - '0';
        if (v >= 1 && v <= 6)
            art_die(2 + 7 * i, KEPT_Y, v, CHROME);
    }
}

static unsigned int rbx, rbr, bbx, bbr, by_;     /* the Roll (or Ready) and Bank buttons */
static unsigned char bkind;                     /* 0 none, 1 roll and bank, 2 ready */
static unsigned int t_at;
static unsigned char t_left, t_shown;

static void draw_buttons(void)
{
    char *q;
    int s;
    fj_area(1, BTN_Y, 43, 3, FELT);
    bkind = 0;
    by_ = BTN_Y * 8 + 2;
    rbx = 16;
    if (st[S_VIEW])
        return;
    if (!st[S_ROUND] && st[S_NPL] > 1) {
        bkind = 2;
        rbr = ui_button(rbx, by_, st[S_PL + 10] == 1 ? "Not ready yet" : "I'm ready", 2);
    } else if (mine_now()) {
        bkind = 1;
        rbr = ui_button(rbx, by_, "Roll the rest", 1);
        s = score_pick();
        q = strcpy(line, "Bank ") + 5;
        fj_num(q, fj_u16(st + S_TURN) + (s > 0 ? s : 0));
        bbx = rbr + 8;
        bbr = ui_button(bbx, by_, line, 3);
    }
}

static void draw_timer(void)
{
    char *q;
    fj_area(1, TIMER_Y, 43, 2, FELT);
    t_shown = t_left;
    if (!mine_now() || !t_left)
        return;
    q = fj_num(line, t_left);
    strcpy(q, t_left == 1 ? " second left" : " seconds left");
    fj_text(16, TIMER_Y << 3, line, 0);
}

/* (under the table, the whole width) */
static void draw_rules(void)
{
    fj_text(16, 384, "Click the dice that score to set them aside (keys 1-6; A: all that score), then roll the", 0);
    fj_text(16, 398, "rest or bank. Each 1 is 100, each 5 is 50; three of a kind the face x 100 (three 1s 1000),", 0);
    fj_text(16, 412, "four x 2, five x 4, six x 8; a straight 1-6 or three pairs 1500. Set all six aside: throw", 0);
    fj_text(16, 426, "six again. A throw with nothing that scores is a Fujirkle: the turn's points are lost.", 0);
    fj_text(16, 440, "The first to 10,000 ends the game; the others have one more turn.", 0);
}

static void draw_players(void)
{
    unsigned char i, n = st[S_NPL], y, act;
    signed char rd;
    const unsigned char *p;
    fj_area(PX - 1, 7, 80 - PX + 1, 38, 0);
    fj_text(PX * 8, 56, "Players", 1);
    fj_text(PX * 8 + 160, 56, "Score", 1);
    if (n > MAXPL)
        n = MAXPL;
    for (i = 0; i < n; ++i) {
        p = st + S_PL + i * PL_SIZE;
        y = 10 + 2 * i;
        rd = p[10];
        act = (signed char)st[S_ACTIVE] == (signed char)i && st[S_ROUND] && st[S_ROUND] != 99;
        if (act)
            theme_rect(PX - 1, 34, y, 2, theme_none() ? 0 : YELLOW);
        fj_str(line, p, 8);
        if (line[0] >= '1' && line[0] <= '9' && !memcmp(line + 1, "ai ", 3))
            memmove(line, line + 4, 6);     /* (a bot, "1ai clyd": its name, as Fujitzee) */
        cap(line);
        if (!i && !st[S_VIEW])
            strcat(line, " (you)");
        fj_text(PX * 8, y << 3, line, act);
        if (rd == -2)
            strcpy(line, "watching");
        else if (!st[S_ROUND])
            strcpy(line, rd == 1 ? "ready" : "...");
        else
            fj_num(line, fj_u16(p + 11));
        fj_text(PX * 8 + 160, y << 3, line, 0);
    }
}

static void draw_play(void)
{
    if (memcmp(st + S_NAME, old + S_NAME, S_ROUND - S_NAME))
        draw_head();
    if (memcmp(st + S_ROUND, old + S_ROUND, 2) || memcmp(st + S_VIEW, old + S_VIEW, S_DICE - S_VIEW) ||
        memcmp(st + S_DICE, old + S_DICE, 14))
        draw_dice();
    if (memcmp(st + S_KEPT, old + S_KEPT, 7))
        draw_kept();
    if (st[S_ROUND] != old[S_ROUND] || st[S_VIEW] != old[S_VIEW] || st[S_MOVES] != old[S_MOVES] ||
        st[S_ACTIVE] != old[S_ACTIVE] || st[S_NPL] != old[S_NPL] || st[S_PL + 10] != old[S_PL + 10] ||
        memcmp(st + S_DICE, old + S_DICE, 7) || memcmp(st + S_TURN, old + S_TURN, 2))
        draw_buttons();
    if (st[S_NPL] != old[S_NPL] || st[S_ROUND] != old[S_ROUND] || st[S_ACTIVE] != old[S_ACTIVE] ||
        st[S_VIEW] != old[S_VIEW] || memcmp(st + S_PL, old + S_PL, MAXPL * PL_SIZE))
        draw_players();
    draw_timer();
    memcpy(old, st, sizeof st);
}

/*---------------------------------------------------------------- the tables */
static void draw_tables(void)
{
    unsigned char i;
    fj_area(0, 6, 80, 52, 0);
    fj_text(16, 56, "Fujirkle: pick a table", 1);
    for (i = 0; i < ntab; ++i) {
        fj_text(24, 80 + i * 16, tname[i], 0);
        fj_text(248, 80 + i * 16, tcount[i], 0);
        fj_text(296, 80 + i * 16, "players", 0);
    }
    if (!ntab)
        fj_text(24, 80, "Asking the server for its tables...", 0);
    fj_text(16, 400, "The FujiNet Game System's Fujirkle server: the FujiNet community's, where", 0);
    fj_text(16, 414, "people on other 8-bit computers play too. Six dice, the first to 10,000.", 0);
}

static void ask_tables(void)
{
    mode = M_TABLES;
    ntab = 0;
    draw_tables();
    fj_url(fj_base, "tables", 0, 0);
    fj_get(K_TABLES);
    fj_status("Asking the server for its tables...", APP);
}

static void ask_state(void)
{
    fj_url(fj_base, "state", 1, 1);
    fj_get(K_STATE);
}

static void play(void)
{
    mode = M_PLAY;
    have = 0;
    memset(old, 0xFF, sizeof old);
    memset(pick, 0, 6);
    fj_area(0, 6, PX - 1, 40, FELT);
    fj_area(PX - 1, 6, 80 - PX + 1, 40, 0);
    fj_area(0, 46, 80, 12, 0);
    draw_rules();
    strcpy(line, "Joining the table ");
    strcat(line, fj_table);
    strcat(line, "...");
    fj_status(line, APP);
    FJLOG("FK TABLE ", fj_table);
    ask_state();
}

static void leave(void)
{
    if (mode != M_PLAY)
        return;
    if (fj_busy)
        http_cancel();
    fj_busy = 0;
    fj_url(fj_base, "leave", 1, 1);
    fj_get(K_LEAVE);
}

static void __fastcall__ act(const char *path)
{
    if (fj_busy)
        return;
    FJLOG("FK ACT ", path);
    fj_url(fj_base, path, 1, 1);
    fj_get(K_ACT);
}

/* roll (1) or bank (2) with the dice picked */
static void __fastcall__ go(unsigned char what)
{
    unsigned char i, n = ndice();
    int s;
    if (!mine_now() || fj_busy)
        return;
    s = score_pick();
    if (s <= 0) {
        fj_status(s ? "Every die set aside must score: a 1, a 5, or part of a set." :
                      "Pick the dice to set aside first: at least one that scores.", APP);
        return;
    }
    strcpy(line, what == 1 ? "roll/" : "bank/");
    for (i = 0; i < n; ++i)
        line[5 + i] = pick[i] ? '1' : '0';
    line[5 + n] = 0;
    act(line);
}

static void ready(void)
{
    if (st[S_ROUND] || st[S_VIEW] || fj_busy)
        return;
    act("ready");
}

static void __fastcall__ toggle(unsigned char i)
{
    if (!mine_now() || i >= ndice() || st[S_SEL + i] != '1')
        return;
    pick[i] ^= 1;
    draw_dice();
    draw_buttons();
}

/* all the dice that score picked (the server's mask: a legal set) */
static void all(void)
{
    unsigned char i;
    if (!mine_now())
        return;
    for (i = 0; i < 6; ++i)
        pick[i] = st[S_SEL + i] == '1';
    draw_dice();
    draw_buttons();
}

void __fastcall__ fj_done(unsigned char kind, unsigned char res)
{
    unsigned char i, n;
    const unsigned char *b = fj_buf;
    if (kind == K_LEAVE) {
        ask_tables();
        return;
    }
    if (res != H_OK) {
        strcpy(line, fj_err(res));
        fj_status(line, fj_fails > 2 ? "Trying again..." : APP);
        fj_wait(90);
        return;
    }
    if (kind == K_TABLES) {
        n = fj_len ? b[0] : 0;
        if (n > NTAB)
            n = NTAB;
        if (fj_len < 1 + (unsigned int)n * 36)
            n = (fj_len - 1) / 36;
        for (i = 0, ++b; i < n; ++i, b += 36) {
            fj_str(tid[i], b, 8);
            fj_str(tname[i], b + 9, 20);
            cap(tname[i]);
            fj_str(tcount[i], b + 30, 5);
        }
        ntab = n;
        draw_tables();
        fj_status(ntab ? "Click a table to sit down." : "The server has no tables.", APP);
        return;
    }
    if (fj_len < S_PL) {
        fj_status("The server's answer could not be read.", APP);
        fj_wait(90);
        return;
    }
    memset(st, 0, sizeof st);
    memcpy(st, fj_buf, fj_len < S_SIZE ? fj_len : S_SIZE);
    /* new dice to throw, or not our move: nothing picked */
    if (!mine_now() || memcmp(st + S_DICE, old + S_DICE, 7) || st[S_ACTIVE] != old[S_ACTIVE])
        memset(pick, 0, 6);
    t_left = st[S_TIME];
    t_at = fj_now();
    if (!have) {
        strcpy(line, "At table ");
        strcat(line, fj_table);
        strcat(line, " as ");
        strcat(line, fjc.name);
        fj_status(line, APP);
    }
    have = 1;
    draw_play();
#ifdef FJ_TEST
    {
        void t_fk_state(void);
        t_fk_state();
    }
#endif
    fj_wait(90);
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The Fujirkle server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
}

static void m_name(void)
{
    GotoFirstMenu();
    if (mode == M_PLAY) {
        ui_message("Leave the table first.", "Your name is your seat: a new name takes a new one.");
        return;
    }
    fj_ask_name();
}

static void m_quit(void)
{
    GotoFirstMenu();
    fj_quit(mode == M_PLAY);
}

void __fastcall__ fk_click(unsigned int x, unsigned int y)
{
    unsigned char r;
    if (y >= TOOL_TOP && y < BODY_TOP) {
        r = ui_tool_at(tools, 2, x);
        if (r == 0)
            leave();
        else if (r == 1)
            m_name();
        return;
    }
    if (mode == M_TABLES) {
        if (y >= 80 && y < 80 + ntab * 16 && !fj_busy) {
            r = (y - 80) >> 4;
            strcpy(fj_table, tid[r]);
            if (!fjc.name[0] && !fj_ask_name())
                return;
            play();
        }
        return;
    }
    if (bkind && y >= by_ && y <= by_ + 14) {
        if (bkind == 2 && x >= rbx && x <= rbr)
            ready();
        else if (bkind == 1 && x >= rbx && x <= rbr)
            go(1);
        else if (bkind == 1 && x >= bbx && x <= bbr)
            go(2);
        return;
    }
    if (y >= DICE_Y * 8 && y < (DICE_Y + 4) * 8 && x >= 16 && x < (2 + 7 * 6) * 8) {
        r = (x >> 3) - 2;
        if (r % 7 < 4)
            toggle(r / 7);
    }
}

static void press(void)
{
    if (mouseData & 0x80)
        return;
    fk_click(mouseXPos, mouseYPosW);
}

static void key(void)
{
    unsigned char k = keyData;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2) {
        m_quit();
        return;
    }
    if (k >= '1' && k <= '6')
        toggle(k - '1');
    else if (k == 'a' || k == 'A')
        all();
    else if (k == 'r' || k == 'R' || k == ' ')
        go(1);
    else if (k == 'b' || k == 'B')
        go(2);
    else if (k == 13)
        ready();
    else if (k == 'n' || k == 'N')
        m_name();
}

static void tick(void)
{
    unsigned int el;
    fj_tick();
    if (mode == M_PLAY && have && st[S_TIME] && mine_now()) {
        el = (fj_now() - t_at) / 60;
        t_left = el >= st[S_TIME] ? 0 : st[S_TIME] - el;
        if (t_left != t_shown)
            draw_timer();
    }
    if (mode == M_TABLES && !ntab && fj_fails && fj_due())
        ask_tables();                   /* (the list failed: again, slower each time) */
    else if (mode == M_PLAY && fj_due())
        ask_state();
#ifdef FJ_TEST
    {
        void t_fk_tick(void);
        t_fk_tick();
    }
#endif
}

#pragma code-name (pop)

int main(void)
{
    fj_bank();
    fj_cfg_load();
    fj_window(APP);
    fj_menus(APP, m_about, m_name, m_quit);
    ui_toolbar(tools, 2, 0xFF);
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    appMain = VR_FN(tick);
    fj_net_start();
    if (fj_join_read(server))
        fj_split(server);
    else {
        fj_split(fjc.game[0] ? fjc.game : FJ_FK_URL);
        fj_table[0] = 0;
    }
    if (fj_nocard) {
        draw_tables();
        fj_status(fj_err(H_ENOCARD), APP);
        return 0;
    }
    if (fj_table[0] && (fjc.name[0] || fj_ask_name()))
        play();
    else
        ask_tables();
    return 0;
}

#ifdef FJ_TEST
unsigned char *t_st = st;
unsigned char *t_pick = pick;
unsigned char *t_mode = &mode;
unsigned char *t_ntab = &ntab;
unsigned char *t_bkind = &bkind;
unsigned int *t_rb[5] = { &rbx, &rbr, &bbx, &bbr, &by_ };
#endif
