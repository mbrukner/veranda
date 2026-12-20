/* Fujitzee (DECISIONS V1000-V1019): a Veranda client for the FujiNet Game
   System's Fujitzee server (five dice, thirteen rounds, a score card), at
   the same tables as the Atari, Apple II, CoCo, Adam and MS-DOS clients.

   The server (docs/FUJINET.md): GET <server>/tables lists the tables;
   /state?table=&player= seats the player at a first call (a watcher when
   a game is on) and gives the table, this player's column first; /ready
   says this player is ready (before a game: when everyone is, it starts);
   /roll/<five 0s and 1s> throws again the dice marked 1 (the first throw
   of a turn is the server's); /score/<n> takes the score card's row n
   (the server's valid scores: -1 not open); /leave gives the seat up.
   Every answer in bin=1's fixed records. A turn not played in time is
   played by the server (the first open row); a player silent for 5
   minutes is dropped. The table is polled every 1.5 s.

   Started by Veranda Games Lobby (its GAMES.JN), or alone: the server's
   tables (FujiNet's public one, or GAMES.CFG's fujitzee=) to pick from.
   The dice are drawn for Veranda (common/art.txt). MIT licence (see
   LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */
#include "../common/fjart.h"

#define APP "Fujitzee"
enum { K_TABLES = 1, K_STATE, K_ACT, K_LEAVE };
enum { M_TABLES, M_PLAY };

/* the state's record (bin=1) */
#define S_NPL 0
#define S_NAME 1                /* 20 + NUL */
#define S_PROMPT 22             /* 40 + NUL */
#define S_ROUND 63
#define S_ROLLS 64
#define S_ACTIVE 65
#define S_TIME 66
#define S_VIEW 67
#define S_DICE 68               /* 5 + NUL */
#define S_KEEP 74               /* 5 + NUL */
#define S_VALID 80              /* 15 signed bytes */
#define S_PL 95                 /* each 42: name 8 + NUL, alias, 16 scores (2 bytes each, signed) */
#define PL_SIZE 42
#define MAXPL 8
#define S_SIZE (S_PL + MAXPL * PL_SIZE)
#define NCOL 6

static unsigned char st[S_SIZE], old[S_SIZE];
static unsigned char have, mode, keep[5], keep_for = 0xFF;
static char line[96];
static char server[72];
#define FELT (theme_none() ? 0 : SAGE)

#define NTAB 12
static char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
static unsigned char ntab;

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };
static const char *const rows[16] = {
    "Ones", "Twos", "Threes", "Fours", "Fives", "Sixes", "Upper total", "Bonus (63 up)",
    "3 of a kind", "4 of a kind", "Full house", "Small straight", "Large straight", "Chance", "Fujitzee", "Total" };

/* the score card: the labels' column, then the players' (4 cards each) */
#define CX 38
#define CW 14
#define COLX(i) (CX + CW + 4 * (i))
#define CY 9                    /* the first row's card row (2 a row) */

static int __fastcall__ score(unsigned char p, unsigned char r)
{
    return (int)fj_u16(st + S_PL + p * PL_SIZE + 10 + 2 * r);
}

#define cap(s) fj_cap(s, 1)

static unsigned char mine_now(void)
{
    return (signed char)st[S_ACTIVE] == 0 && !st[S_VIEW] && st[S_ROUND] && st[S_ROUND] != 99;
}

static unsigned char nplayers(void)
{
    unsigned char n = st[S_NPL], i, k = 0;
    if (n > MAXPL)
        n = MAXPL;
    for (i = 0; i < n && k < NCOL; ++i, ++k)
        if (st[S_ROUND] && score(i, 0) == -2)
            break;                      /* (the watchers come last) */
    return k;
}

/*---------------------------------------------------------------- drawing */
static void draw_labels(void)
{
    unsigned char i;
    fj_area(CX, 7, 42, 36, 0);
    fj_text(CX * 8 + 4, 56, "Score card", 1);
    for (i = 0; i < 16; ++i) {
        if (i == 6 || i == 15)
            WHorizontalLine(0xFF, CX * 8, 639 - 8, (CY + 2 * i) * 8);
        fj_text(CX * 8 + 4, (CY + 2 * i) * 8, rows[i], i == 15 || i == 6);
    }
}

static void __fastcall__ draw_col(unsigned char p)
{
    unsigned char r, x = COLX(p), c, ours = p == 0 && !st[S_VIEW];
    int v, t = 0;
    unsigned char act = (signed char)st[S_ACTIVE] == (signed char)p;
    const unsigned char *pl = st + S_PL + p * PL_SIZE;
    fj_area(x, 7, 4, 34, 0);
    if (p >= nplayers())
        return;
    theme_rect(x, 4, 7, 2, theme_none() ? 0 : act ? YELLOW : ours ? SELECT : CHROME);
    fj_str(line, pl, 8);
    if (line[0] >= '1' && line[0] <= '9' && !memcmp(line + 1, "ai ", 3))
        memmove(line, line + 4, 6);     /* (V1017: a bot, "1ai clyd": its name; the prompt says "AI Clyd") */
    cap(line);
    line[5] = 0;
    for (r = 5; r && (line[r - 1] == ' ' || ui_width(line, act) > 28); )
        line[--r] = 0;                  /* (V1017: in the column's 32 pixels with a gap: "Vera " bold went past them) */
    fj_text(x * 8 + 2, 56, line, act);
    if (!st[S_ROUND]) {                 /* before a game: ready or not */
        fj_text(x * 8 + 2, CY * 8, score(p, 0) == 1 ? "ready" : "...", 0);
        return;
    }
    for (r = 0; r < 16; ++r) {
        v = score(p, r);
        c = 0;
        if (r < 15 && ours && mine_now() && (signed char)st[S_VALID + r] >= 0 && r != 6 && r != 7) {
            v = (signed char)st[S_VALID + r];
            c = GREEN;
        }
        if (r == 15 && st[S_ROUND] != 99) {
            v = (score(p, 6) > 0 ? score(p, 6) : 0) + (score(p, 7) > 0 ? score(p, 7) : 0);
            for (t = 8; t < 15; ++t)
                if (score(p, t) > 0)
                    v += score(p, t);
        }
        if (c)
            theme_rect(x, 4, CY + 2 * r, 2, theme_none() ? 0 : c);
        if (v >= 0) {
            fj_num(line, v);
            fj_text(x * 8 + 6, (CY + 2 * r) * 8, line, r == 15 || c);
        }
    }
}

static unsigned int rbx, rbr, rby;      /* the Roll or Ready button */
static unsigned char rkind;             /* 0 none, 1 roll, 2 ready */
static unsigned int t_at;
static unsigned char t_left, t_shown;

static void draw_dice(void)
{
    unsigned char i, v, c;
    for (i = 0; i < 5; ++i) {
        v = st[S_DICE + i];
        v = v >= '1' && v <= '6' ? v - '0' : 0;
        if (mine_now())
            c = keep[i] ? YELLOW : PAPER;
        else
            c = st[S_KEEP + i] == '0' && v ? YELLOW : PAPER;
        if (!v)
            fj_area(2 + 6 * i, 12, 4, 4, FELT);
        else
            art_die(2 + 6 * i, 12, v, c);
    }
    fj_area(1, 16, 36, 2, FELT);
    if (mine_now() && st[S_ROLLS])
        for (i = 0; i < 5; ++i)
            fj_text((2 + 6 * i) * 8 + 2, 128, keep[i] ? "kept" : "", 0);
}

static void draw_button(void)
{
    char *q;
    fj_area(1, 19, 36, 3, FELT);
    rkind = 0;
    rby = 19 * 8 + 2;
    rbx = 16;
    if (st[S_VIEW])
        return;
    if (!st[S_ROUND] && st[S_NPL] > 1) {
        rkind = 2;
        rbr = ui_button(rbx, rby, score(0, 0) == 1 ? "Not ready yet" : "I'm ready", 2);
    } else if (mine_now() && st[S_ROLLS]) {
        rkind = 1;
        q = fj_num(strcpy(line, "Roll again (") + 12, st[S_ROLLS]);
        strcpy(q, " left)");
        rbr = ui_button(rbx, rby, line, 1);
    }
}

static void draw_timer(void)
{
    char *q;
    fj_area(1, 22, 36, 2, FELT);
    t_shown = t_left;
    if (!mine_now() || !t_left)
        return;
    q = fj_num(line, t_left);
    strcpy(q, t_left == 1 ? " second left" : " seconds left");
    fj_text(16, 176, line, 0);
}

static void draw_head(void)
{
    fj_area(1, 7, 36, 4, FELT);
    fj_str(line, st + S_NAME, 20);
    cap(line);
    fj_text(16, 56, line, 0);
    fj_str(line, st + S_PROMPT, 40);
    fj_cap(line, 0);
    fj_text(16, 72, line, 1);
}

static void draw_watchers(void)
{
    unsigned char i, n = st[S_NPL];
    fj_area(CX, 43, 42, 2, 0);
    if (n > MAXPL)
        n = MAXPL;
    line[0] = 0;
    for (i = nplayers(); i < n; ++i) {
        strcat(line, line[0] ? ", " : "Watching: ");
        fj_str(line + strlen(line), st + S_PL + i * PL_SIZE, 8);
    }
    fj_text(CX * 8 + 4, 344, line, 0);
}

static void draw_play(void)
{
    unsigned char i, turn;
    /* a new turn of ours: no die kept */
    turn = mine_now() ? st[S_ROUND] : 0xFF;
    if (turn != keep_for) {
        memset(keep, 0, 5);
        keep_for = turn;
    }
    if (memcmp(st + S_NAME, old + S_NAME, S_ROUND - S_NAME))
        draw_head();
    if (memcmp(st + S_ROUND, old + S_ROUND, 3) || memcmp(st + S_DICE, old + S_DICE, 12) || st[S_VIEW] != old[S_VIEW])
        draw_dice();
    if (memcmp(st + S_ROUND, old + S_ROUND, 3) || st[S_VIEW] != old[S_VIEW] || memcmp(st + S_PL + 10, old + S_PL + 10, 2)
        || st[S_NPL] != old[S_NPL])
        draw_button();
    for (i = 0; i < NCOL; ++i)
        if (memcmp(st + S_PL + i * PL_SIZE, old + S_PL + i * PL_SIZE, PL_SIZE) || st[S_ACTIVE] != old[S_ACTIVE] ||
            st[S_ROUND] != old[S_ROUND] || st[S_NPL] != old[S_NPL] || (i == 0 && memcmp(st + S_VALID, old + S_VALID, 15)))
            draw_col(i);
    if (st[S_NPL] != old[S_NPL])
        draw_watchers();
    draw_timer();
    memcpy(old, st, sizeof st);
}

/*---------------------------------------------------------------- the tables */
static void draw_tables(void)
{
    unsigned char i;
    fj_area(0, 6, 80, 52, 0);
    fj_text(16, 56, "Fujitzee: pick a table", 1);
    for (i = 0; i < ntab; ++i) {
        fj_text(24, 80 + i * 16, tname[i], 0);
        fj_text(248, 80 + i * 16, tcount[i], 0);
        fj_text(296, 80 + i * 16, "players", 0);
    }
    if (!ntab)
        fj_text(24, 80, "Asking the server for its tables...", 0);
    fj_text(16, 400, "The FujiNet Game System's Fujitzee server: the FujiNet community's, where", 0);
    fj_text(16, 414, "people on other 8-bit computers play too. Five dice, three throws, thirteen rounds.", 0);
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
    fj_area(0, 6, CX, 52, FELT);
    draw_labels();
    strcpy(line, "Joining the table ");
    strcat(line, fj_table);
    strcat(line, "...");
    fj_status(line, APP);
    FJLOG("TZEE TABLE ", fj_table);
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
    FJLOG("TZEE ACT ", path);
    fj_url(fj_base, path, 1, 1);
    fj_get(K_ACT);
}

static void roll(void)
{
    unsigned char i;
    if (!mine_now() || !st[S_ROLLS] || fj_busy)
        return;
    strcpy(line, "roll/");
    for (i = 0; i < 5; ++i)
        line[5 + i] = keep[i] ? '0' : '1';
    line[10] = 0;
    act(line);
}

static void ready(void)
{
    if (st[S_ROUND] || st[S_VIEW] || fj_busy)
        return;
    act("ready");
}

static void __fastcall__ take(unsigned char r)
{
    char *q;
    if (!mine_now() || r > 14 || r == 6 || r == 7 || (signed char)st[S_VALID + r] < 0 || fj_busy)
        return;
    q = fj_num(strcpy(line, "score/") + 6, r);
    *q = 0;
    act(line);
}

static void __fastcall__ toggle(unsigned char i)
{
    if (!mine_now() || !st[S_ROLLS] || i > 4)
        return;
    keep[i] ^= 1;
    draw_dice();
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
        void t_tzee_state(void);
        t_tzee_state();
    }
#endif
    fj_wait(90);
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The Fujitzee server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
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

void __fastcall__ tzee_click(unsigned int x, unsigned int y)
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
    if (rkind && x >= rbx && x <= rbr && y >= rby && y <= rby + 14) {
        if (rkind == 1)
            roll();
        else
            ready();
        return;
    }
    if (y >= 96 && y < 128 && x < 256) { /* a die (the score card is to the right) */
        r = (x >> 3) - 2;
        if (r < 30 && r % 6 < 4)
            toggle(r / 6);
        return;
    }
    if (x >= COLX(0) * 8 && x < COLX(1) * 8 && y >= CY * 8 && y < (CY + 30) * 8)
        take((y - CY * 8) >> 4);
}

static void press(void)
{
    if (mouseData & 0x80)
        return;
    tzee_click(mouseXPos, mouseYPosW);
}

static void key(void)
{
    unsigned char k = keyData;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2) {
        m_quit();
        return;
    }
    if (k >= '1' && k <= '5')
        toggle(k - '1');
    else if (k == 'r' || k == 'R' || k == ' ')
        roll();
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
        void t_tzee_tick(void);
        t_tzee_tick();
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
        fj_split(fjc.tzee[0] ? fjc.tzee : FJ_TZEE_URL);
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
unsigned char *t_keep = keep;
unsigned char *t_mode = &mode;
unsigned char *t_rkind = &rkind;
unsigned int *t_rb[3] = { &rbx, &rbr, &rby };
#endif
