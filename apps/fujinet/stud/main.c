/* Five Card Stud (DECISIONS V1000-V1019): a Veranda client for the
   FujiNet Game System's 5 Card Stud server, at the same tables as the
   Atari, Apple II, CoCo, Adam and MS-DOS clients.

   The server (docs/FUJINET.md): GET <server>/tables lists the tables;
   /state?table=&player= seats the player at a first call and then gives
   the table as this player sees it (the player first, the others in the
   order everyone sees, their first card hidden); /move/<code> plays a
   move when it is this player's turn; /leave gives the seat up. Every
   answer in bin=1's fixed records. A move not made in time is made by
   the server (check, else fold); a player silent for 5 minutes is
   dropped. The table is polled every 1.5 s.

   Started by Veranda Games Lobby (its GAMES.JN: the table's address), or
   alone: the server's tables (FujiNet's public one, or GAMES.CFG's
   stud=) to pick from.

   The cards are drawn for Veranda (common/art.txt); hearts and diamonds
   on the red paper.

   (V1201) Built with FJ_HOLDEM (the Makefile's holdem.bin) the same source
   is Texas Hold'em, for the FujiNet Game System's Texas Hold'em server
   (th.carr-designs.com, made from the 5 Card Stud server): the same
   requests and the same record with the five community cards after
   "viewing" (so the moves and players 11 bytes on), two hole cards a
   player, blinds of 5 and 10 and the moves FO, CH, CA, BL, BH, RL, RH and
   AI. MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */
#include "../common/fjart.h"

#ifdef FJ_HOLDEM
#define APP "Texas Hold'em"
#define NCARD 2                 /* (the hole cards) */
#define S_COMM 87               /* the community cards, 10 + NUL */
#define S_EXTRA 11
#define GAME_URL FJ_HOLDEM_URL
#define T_STATE t_holdem_state
#define T_TICK t_holdem_tick
#define MOVES_W 57              /* (the buttons' row: five to "All-in") */
#else
#define MOVES_W 40
#define APP "Five Card Stud"
#define NCARD 5
#define S_EXTRA 0
#define GAME_URL FJ_STUD_URL
#define T_STATE t_stud_state
#define T_TICK t_stud_tick
#endif
enum { K_TABLES = 1, K_STATE, K_MOVE, K_LEAVE };
enum { M_TABLES, M_PLAY };

/* the state's record (bin=1) */
#define S_RESULT 0              /* 80 + NUL */
#define S_ROUND 81
#define S_POT 82
#define S_ACTIVE 84
#define S_TIME 85
#define S_VIEW 86
#define S_NMOVES (87 + S_EXTRA)
#define S_MOVES (88 + S_EXTRA)  /* 5 x (code 2 + NUL, name 9 + NUL) */
#define S_NPL (153 + S_EXTRA)
#define S_PL (154 + S_EXTRA)    /* each 33: name 8 + NUL, status, bet (2), move 7 + NUL, purse (2), hand 10 + NUL */
#define PL_SIZE 33
#define S_SIZE (S_PL + 8 * PL_SIZE)

static unsigned char st[S_SIZE], old[S_SIZE];
static unsigned char have, mode;
static unsigned char seatof[8];         /* player -> place */
static unsigned char drawn_n = 0xFF;    /* the player count the places were laid out for */
static char line[96];
static char server[72];

/* the tables: id, name, "p / m" */
#define NTAB 12
static char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
static unsigned char ntab;

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };

/*---------------------------------------------------------------- the places */
static const unsigned char px[8] = { 30, 1, 1, 1, 30, 59, 59, 59 };
static const unsigned char py[8] = { 33, 27, 17, 7, 7, 7, 17, 27 };
static const unsigned char lay[9] = { 0, 0x01, 0x11, 0x45, 0x55, 0xAB, 0xBB, 0xEF, 0xFF };
#define FELT (theme_none() ? 0 : SAGE)

static void layout(unsigned char n)
{
    unsigned char i, k = 0, m = lay[n > 8 ? 8 : n];
    for (i = 0; i < 8; ++i)
        if (m & (1 << i))
            seatof[k++] = i;
}

#define cap(s) fj_cap(s, 1)

static void __fastcall__ upper(char *s)
{
    for (; *s; ++s)
        if (*s >= 'a' && *s <= 'z')
            *s -= 32;
}

static void __fastcall__ draw_seat(unsigned char i)
{
    const unsigned char *p = st + S_PL + i * PL_SIZE;
    unsigned char x = px[seatof[i]], y = py[seatof[i]], k, n, s = p[9];
    char c[3], *q;
    unsigned char act = (signed char)st[S_ACTIVE] == (signed char)i;
    fj_area(x, y, 20, 4, FELT);
    theme_rect(x, 20, y, 2, theme_none() ? 0 : act ? YELLOW : PAPER);
    fj_str(line, p, 8);
    cap(line);
    if (!i)
        strcat(line, " (you)");
    fj_text((x << 3) + 4, y << 3, line, 1);
    q = fj_num(line, fj_u16(p + 20));
    strcpy(q, " chips");
    fj_text((x << 3) + 104, y << 3, line, 0);
    line[0] = 0;
    if (s == 0)
        strcpy(line, "Waits for the next hand");
    else if (s == 2)
        strcpy(line, "Folded");
    else if (s == 3)
        strcpy(line, "Left the table");
    else {
        if (fj_u16(p + 10)) {
            q = fj_num(strcpy(line, "Bet ") + 4, fj_u16(p + 10));
            *q = 0;
        }
        if (p[12]) {
            if (line[0])
                strcat(line, ", ");
            fj_str(line + strlen(line), p + 12, 7);
        }
        upper(line);
        cap(line);
    }
    fj_text((x << 3) + 4, (y << 3) + 16, line, 0);
    /* the cards */
    n = strlen((const char *)p + 22) >> 1;
    for (k = 0; k < NCARD; ++k) {
        if (k < n) {
            c[0] = p[22 + 2 * k];
            c[1] = p[23 + 2 * k];
            c[2] = 0;
            upper(c);
            art_card(x + 4 * k, y + 4, c);
        } else
            art_nocard(x + 4 * k, y + 4, FELT);
    }
}

static unsigned int bx[5], bxr[5], by_;
static unsigned char nbtn;
static unsigned int t_shown, t_at;
static unsigned char t_left;

static void draw_moves(void)
{
    unsigned char i, n = st[S_NMOVES];
    unsigned int x = 240;
    fj_area(22, 42, MOVES_W, 3, FELT);
    nbtn = 0;
    if ((signed char)st[S_ACTIVE] != 0 || st[S_VIEW])
        return;
    if (n > 5)
        n = 5;
    by_ = 42 * 8 + 2;
    for (i = 0; i < n; ++i) {
        fj_str(line, st + S_MOVES + 13 * i + 3, 9);
        cap(line);
        bx[i] = x;
        bxr[i] = ui_button(x, by_, line, 10 + i);
        x = bxr[i] + 8;
    }
    nbtn = n;
}

static void draw_timer(void)
{
    char *q;
    signed char a = st[S_ACTIVE];
    fj_area(22, 45, 40, 2, FELT);
    line[0] = 0;
    if (st[S_VIEW])
        strcpy(line, "You are watching: every seat is taken.");
    else if (a == 0) {
        q = fj_num(strcpy(line, "Your turn: ") + 11, t_left);
        strcpy(q, t_left == 1 ? " second" : " seconds");
    } else if (a > 0 && a < st[S_NPL]) {
        strcpy(line, "Waiting for ");
        fj_str(line + 12, st + S_PL + a * PL_SIZE, 8);
        cap(line + 12);
    }
    fj_text(240, 360, line, 0);
    t_shown = t_left;
}

/* s centred in the table's middle (x 168-471) at y; a line too wide is
   broken at a space (two lines at most) */
static void __fastcall__ centre(unsigned int y, char *s, unsigned char bold)
{
    char *b = 0, *p;
    if (ui_width(s, bold) > 300)
        for (p = s; *p; ++p)
            if (*p == ' ') {
                *p = 0;
                if (ui_width(s, bold) <= 300)
                    b = p;
                *p = ' ';
            }
    if (b)
        *b = 0;
    fj_text(320 - (ui_width(s, bold) >> 1), y, s, bold);
    if (b) {
        p = b + 1;
        while (*p && ui_width(p, bold) > 300)
            p[strlen(p) - 1] = 0;
        fj_text(320 - (ui_width(p, bold) >> 1), y + 12, p, bold);
    }
}

static void draw_centre(void)
{
    char *q;
    unsigned char r = st[S_ROUND];
    fj_area(21, 17, 38, 8, FELT);
    q = fj_num(strcpy(line, "Pot ") + 4, fj_u16(st + S_POT));
    *q = 0;
    centre(140, line, 1);
    if (r == 0)
        strcpy(line, "Waiting for more players");
    else if (r == 5)
        strcpy(line, "The hand is over; the next starts soon");
    else {
#ifdef FJ_HOLDEM
        static const char *const street[4] = { "Before the flop", "The flop", "The turn", "The river" };
        strcpy(line, street[r - 1]);
        (void)q;
#else
        q = fj_num(strcpy(line, "Card ") + 5, r + 1);
        strcpy(q, " of 5");
#endif
    }
    centre(156, line, 0);
    fj_str(line, st + S_RESULT, 80);
    fj_cap(line, 0);
    centre(174, line, r == 5);
}

#ifdef FJ_HOLDEM
/* the five community cards, under the middle's words */
static void draw_board(void)
{
    unsigned char k, n = strlen((const char *)st + S_COMM) >> 1;
    char c[3];
    c[2] = 0;
    for (k = 0; k < 5; ++k)
        if (k < n) {
            c[0] = st[S_COMM + 2 * k];
            c[1] = st[S_COMM + 2 * k + 1];
            upper(c);
            art_card(30 + 4 * k, 26, c);
        } else
            art_nocard(30 + 4 * k, 26, FELT);
}
#endif

static void draw_play(void)
{
    unsigned char i, n = st[S_NPL];
    if (n > 8)
        n = 8;
    if (n != drawn_n) {
        layout(n);
        drawn_n = n;
        fj_area(0, 6, 80, 52, FELT);
        memset(old, 0xFF, sizeof old);
    }
    for (i = 0; i < n; ++i)
        if (memcmp(st + S_PL + i * PL_SIZE, old + S_PL + i * PL_SIZE, PL_SIZE) ||
            (st[S_ACTIVE] == i) != (old[S_ACTIVE] == i))
            draw_seat(i);
    if (memcmp(st, old, S_ACTIVE))
        draw_centre();
#ifdef FJ_HOLDEM
    if (memcmp(st + S_COMM, old + S_COMM, 11))
        draw_board();
#endif
    if (memcmp(st + S_ACTIVE, old + S_ACTIVE, S_NPL - S_ACTIVE) || st[S_NPL] != old[S_NPL]) {
        draw_moves();
        draw_timer();
    }
    memcpy(old, st, sizeof st);
}

/*---------------------------------------------------------------- the tables */
static void draw_tables(void)
{
    unsigned char i;
    fj_area(0, 6, 80, 52, 0);
    fj_text(16, 56, APP ": pick a table", 1);
    for (i = 0; i < ntab; ++i) {
        fj_text(24, 80 + i * 16, tname[i], 0);
        fj_text(248, 80 + i * 16, tcount[i], 0);
        fj_text(296, 80 + i * 16, "players", 0);
    }
    if (!ntab)
        fj_text(24, 80, "Asking the server for its tables...", 0);
#ifdef FJ_HOLDEM
    fj_text(16, 400, "The FujiNet Game System's Texas Hold'em server: the FujiNet community's,", 0);
    fj_text(16, 414, "where people on other 8-bit computers play too. Blinds of 5 and 10, 1000 chips.", 0);
#else
    fj_text(16, 400, "The FujiNet Game System's 5 Card Stud server: the FujiNet community's,", 0);
    fj_text(16, 414, "where people on other 8-bit computers play too. Ante 1, bets of 2, 5 and 10.", 0);
#endif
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
    drawn_n = 0xFF;
    fj_area(0, 6, 80, 52, FELT);
    strcpy(line, "Joining the table ");
    strcat(line, fj_table);
    strcat(line, "...");
    fj_status(line, APP);
    FJLOG("STUD TABLE ", fj_table);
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

static void __fastcall__ move(unsigned char i)
{
    static char code[4];
    if (mode != M_PLAY || i >= nbtn || fj_busy)
        return;
    fj_str(code, st + S_MOVES + 13 * i, 2);
    upper(code);
    FJLOG("STUD MOVE ", code);
    strcpy(line, "move/");
    strcat(line, code);
    old[S_ACTIVE] = 0xFE;               /* (the buttons drawn again) */
    fj_url(fj_base, line, 1, 1);
    fj_get(K_MOVE);
    nbtn = 0;
    fj_area(22, 42, MOVES_W, 3, FELT);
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
    /* a state */
    if (fj_len < S_PL) {
        fj_status("The server's answer could not be read.", APP);
        fj_wait(90);
        return;
    }
    memcpy(st, fj_buf, fj_len < S_SIZE ? fj_len : S_SIZE);
    if (st[S_NPL] > 8)
        st[S_NPL] = 8;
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
        void T_STATE(void);
        T_STATE();
    }
#endif
    fj_wait(90);
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
#ifdef FJ_HOLDEM
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The Texas Hold'em server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
#else
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The 5 Card Stud server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
#endif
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

void __fastcall__ stud_click(unsigned int x, unsigned int y)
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
    for (r = 0; r < nbtn; ++r)
        if (x >= bx[r] && x <= bxr[r] && y >= by_ && y <= by_ + 14)
            move(r);
}

static void press(void)
{
    if (mouseData & 0x80)
        return;
    stud_click(mouseXPos, mouseYPosW);
}

/* F fold, C check or call, P post, B bet, R raise; 1-5 the buttons
   (Texas Hold'em: B the low bet, H the high, R the smaller raise, A all-in) */
static void key(void)
{
    unsigned char k = keyData, i, c0, c1;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2) {
        m_quit();
        return;
    }
    if (k >= '1' && k <= '5') {
        move(k - '1');
        return;
    }
    if (k >= 'a' && k <= 'z')
        k -= 32;
    if (k == 'N') {
        m_name();
        return;
    }
    for (i = 0; i < nbtn; ++i) {
        c0 = st[S_MOVES + 13 * i] | 0x20;
        c1 = st[S_MOVES + 13 * i + 1] | 0x20;
#ifdef FJ_HOLDEM
        if ((k == 'F' && c0 == 'f') || (k == 'C' && c0 == 'c') || (k == 'B' && c0 == 'b' && c1 == 'l') ||
            (k == 'H' && c0 == 'b' && c1 == 'h') || (k == 'R' && c0 == 'r' && c1 == 'l') || (k == 'A' && c0 == 'a')) {
#else
        if ((k == 'F' && c0 == 'f') || (k == 'C' && c0 == 'c') || (k == 'P' && c0 == 'b' && c1 == 'b') ||
            (k == 'B' && c0 == 'b' && c1 != 'b') || (k == 'R' && c0 == 'r')) {
#endif
            move(i);
            return;
        }
    }
}

static void tick(void)
{
    unsigned int el;
    fj_tick();
    if (mode == M_PLAY && have && st[S_TIME] && (signed char)st[S_ACTIVE] == 0) {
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
        void T_TICK(void);
        T_TICK();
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
#ifdef FJ_HOLDEM
        fj_split(fjc.game[0] ? fjc.game : GAME_URL);
#else
        fj_split(fjc.stud[0] ? fjc.stud : FJ_STUD_URL);
#endif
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
/* the test's view of the table (tests/fujinet_play.c) */
unsigned char *t_st = st;
unsigned char *t_nbtn = &nbtn;
unsigned int *t_bx = bx, *t_bxr = bxr, *t_by = &by_;
unsigned char *t_mode = &mode;
unsigned char *t_ntab = &ntab;
#endif
