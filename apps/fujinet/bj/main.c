/* Blackjack (DECISIONS V1200-V1219): a Veranda client for the FujiNet Game
   System's Blackjack server, at the same tables as the Atari, Apple II,
   Adam and MS-DOS clients: up to 5 players, each against the dealer.

   The server (docs/FUJINET.md): GET <server>/tables lists the tables;
   /state?table=&player= seats the player at a first call (at a full
   table: a watcher, seated at the next hand in a bot's place) and gives
   the table as this player sees it, this player first; /move/<code>
   plays: a bet in the betting round (RB the same as last time, B1-B4 10,
   20, 50 or 100), then HI hit, ST stand, DD double, SP split, SU
   surrender; /leave gives the seat up. Every answer in bin=1's fixed
   record. A bet not made in time sits the hand out, a move not made in
   time stands; a player silent for 5 minutes is dropped. The table is
   polled every 1.5 s.

   Started by Veranda Games Lobby (its GAMES.JN: the table's address), or
   alone: the server's tables (FujiNet's public one, or GAMES.CFG's
   blackjack=) to pick from. The cards are Five Card Stud's
   (common/art.txt). MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */
#include "../common/fjart.h"

#define APP "Blackjack"
enum { K_TABLES = 1, K_STATE, K_MOVE, K_LEAVE };
enum { M_TABLES, M_PLAY };

/* the state's record (bin=1) */
#define S_RESULT 0              /* 40 + NUL */
#define S_ROUND 41              /* 0 waiting, 1 bets, 2 the players, 3 the dealer, 5 the hand's end */
#define S_ACTIVE 42             /* relative to us (0 us; -1 none) */
#define S_AHAND 43              /* the active player's hand (0, 1 after a split) */
#define S_TIME 44
#define S_VIEW 45
#define S_DEALER 46             /* 20 + NUL: "KS??" while the hole card is down */
#define S_DTOTAL 67
#define S_DFLAGS 68
#define S_NMOVES 69
#define S_MOVES 70              /* 5 x (code 2 + NUL, name 9 + NUL) */
#define S_NPL 135
#define S_PL 136                /* each 65: name 8 + NUL, status, purse (2), move 7 + NUL, hands n, 2 hands */
#define PL_SIZE 65
#define P_STATUS 9
#define P_PURSE 10
#define P_MOVE 12
#define P_NH 20
#define P_HAND 21               /* each 22: bet (2), total, flags, result, cards 16 + NUL */
#define H_SIZE 22
#define MAXPL 5
#define S_SIZE (S_PL + MAXPL * PL_SIZE)

#define F_SOFT 1
#define F_BJ 2
#define F_BUST 4
#define F_DOUBLED 8
#define F_SURR 16

static unsigned char st[S_SIZE], old[S_SIZE];
static unsigned char have, mode;
static char line[96];
static char server[72];
#define FELT (theme_none() ? 0 : SAGE)

#define NTAB 12
static char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
static unsigned char ntab;

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };

/* the places (cards of the screen): the dealer's band, then a band of 6
   rows a player from the top, us first (the server lists from us) */
#define DY 7
#define BAND(i) (13 + 6 * (i))
#define HX 18                   /* the first hand's cards */
#define HX2 46                  /* the second's (after a split) */
#define MOVES_Y 44
#define TIMER_Y 47

#define cap(s) fj_cap(s, 1)

static void __fastcall__ upper(char *s)
{
    for (; *s; ++s)
        if (*s >= 'a' && *s <= 'z')
            *s -= 32;
}

static unsigned char mine_now(void)
{
    return (signed char)st[S_ACTIVE] == 0 && !st[S_VIEW] && (st[S_ROUND] == 1 || st[S_ROUND] == 2);
}

/* cards "KSAH..." at x, y: 3 cards of the screen apart, 2 (overlapping)
   from the 7th; n the most drawn (the rest of the row cleared) */
static void __fastcall__ cards(unsigned char x, unsigned char y, const unsigned char *s, unsigned char room)
{
    unsigned char k, n = strlen((const char *)s) >> 1, step = n > 6 ? 2 : 3;
    char c[3];
    c[2] = 0;
    fj_area(x, y, room, 4, FELT);
    for (k = 0; k < n; ++k) {
        c[0] = s[2 * k];
        c[1] = s[2 * k + 1];
        upper(c);
        art_card(x + step * k, y, c);
    }
}

/* a hand's words: its total, what happened, the bet */
static char *__fastcall__ hand_words(char *p, const unsigned char *h)
{
    unsigned char t = h[2], f = h[3], r = h[4];
    if (f & F_BJ)
        p = strcpy(p, "Blackjack") + 9;
    else if (f & F_SURR)
        p = strcpy(p, "Surrendered") + 11;
    else if (f & F_BUST)
        p = fj_num(strcpy(p, "Bust, ") + 6, t);
    else {
        if ((f & F_SOFT) && t < 21)
            p = strcpy(p, "Soft ") + 5;
        p = fj_num(p, t);
    }
    p = fj_num(strcpy(p, ", bet ") + 6, fj_u16(h));
    if (f & F_DOUBLED)
        p = strcpy(p, " doubled") + 8;
    if (r == 1)
        strcpy(p, ": won");
    else if (r == 2)
        strcpy(p, ": lost");
    else if (r == 3)
        strcpy(p, ": push");
    else if (r == 4)
        strcpy(p, ": paid 3 to 2");
    else
        *p = 0;
    return p;
}

static void __fastcall__ draw_player(unsigned char i)
{
    const unsigned char *p = st + S_PL + i * PL_SIZE, *h;
    unsigned char y = BAND(i), s = p[P_STATUS], n = p[P_NH], k, x;
    unsigned char act = (signed char)st[S_ACTIVE] == (signed char)i;
    char *q;
    fj_area(1, y, 79, 6, FELT);
    if (i >= st[S_NPL])
        return;
    theme_rect(1, 16, y, 2, theme_none() ? 0 : act ? YELLOW : PAPER);
    fj_str(line, p, 8);
    cap(line);
    if (!i && !st[S_VIEW])
        strcat(line, " (you)");
    fj_text(12, y << 3, line, 1);
    q = fj_num(line, fj_u16(p + P_PURSE));
    strcpy(q, " chips");
    fj_text(12, (y << 3) + 16, line, 0);
    if (s == 3)
        strcpy(line, "Left the table");
    else if (s == 0 && !n)
        strcpy(line, p[P_MOVE] ? "" : "Waits for the next hand");
    else
        line[0] = 0;
    if (!line[0] && p[P_MOVE]) {
        fj_str(line, p + P_MOVE, 7);
        cap(line);
    }
    fj_text(12, (y << 3) + 32, line, 0);
    if (n > 2)
        n = 2;
    for (k = 0; k < n; ++k) {
        h = p + P_HAND + k * H_SIZE;
        x = k ? HX2 : HX;
        cards(x, y, h + 5, 26);
        if (act && st[S_ROUND] == 2 && st[S_AHAND] == k)
            theme_rect(x, 26, y + 4, 2, theme_none() ? 0 : YELLOW);
        hand_words(line, h);
        fj_text((x << 3) + 2, (y + 4) << 3, line, 0);
    }
}

static void draw_dealer(void)
{
    unsigned char f = st[S_DFLAGS], t = st[S_DTOTAL];
    char *q;
    fj_area(1, DY, 48, 6, FELT);
    theme_rect(1, 16, DY, 2, theme_none() ? 0 : st[S_ROUND] == 3 ? YELLOW : PAPER);
    fj_text(12, DY << 3, "Dealer", 1);
    fj_text(12, (DY << 3) + 16, "Stands on soft 17", 0);
    cards(HX, DY, st + S_DEALER, 30);
    line[0] = 0;
    if (st[S_DEALER]) {
        q = line;
        if (strchr((const char *)st + S_DEALER, '?'))
            q = strcpy(q, "Shows ") + 6;
        if (f & F_BJ)
            strcpy(q, "Blackjack");
        else if (f & F_BUST)
            fj_num(strcpy(q, "Bust, ") + 6, t);
        else {
            if ((f & F_SOFT) && t < 21)
                q = strcpy(q, "Soft ") + 5;
            fj_num(q, t);
        }
    }
    fj_text((HX << 3) + 2, (DY + 4) << 3, line, 0);
}

static void draw_centre(void)
{
    static const char *const rname[6] = { "Waiting for players", "Bets", "The players' turns", "The dealer's turn",
                                          "", "The hand is over; the next starts soon" };
    unsigned char r = st[S_ROUND];
    fj_area(50, DY, 30, 6, FELT);
    fj_str(line, st + S_RESULT, 40);
    fj_cap(line, 0);
    fj_text(404, DY << 3, line, 1);
    fj_text(404, (DY << 3) + 16, r < 6 ? rname[r] : "", 0);
    fj_text(404, (DY << 3) + 32, "Blackjack pays 3 to 2", 0);
}

static unsigned int bx[5], bxr[5], by_;
static unsigned char nbtn;
static unsigned int t_at;
static unsigned char t_left, t_shown;

static void draw_moves(void)
{
    unsigned char i, n = st[S_NMOVES];
    unsigned int x = 16;
    fj_area(1, MOVES_Y, 79, 3, FELT);
    nbtn = 0;
    if (!mine_now())
        return;
    if (n > 5)
        n = 5;
    by_ = MOVES_Y * 8 + 2;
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
    fj_area(1, TIMER_Y, 79, 2, FELT);
    line[0] = 0;
    if (st[S_VIEW])
        strcpy(line, "You are watching: the table is full. You sit down at the next hand.");
    else if (mine_now()) {
        q = strcpy(line, st[S_ROUND] == 1 ? "Your bet: " : "Your turn: ");
        q = fj_num(q + strlen(q), t_left);
        strcpy(q, t_left == 1 ? " second" : " seconds");
    } else if (a > 0 && a < st[S_NPL]) {
        strcpy(line, "Waiting for ");
        fj_str(line + 12, st + S_PL + a * PL_SIZE, 8);
        cap(line + 12);
    }
    fj_text(16, TIMER_Y << 3, line, 0);
    t_shown = t_left;
}

static void draw_play(void)
{
    unsigned char i;
    if (memcmp(st + S_DEALER, old + S_DEALER, 23) || st[S_ROUND] != old[S_ROUND])
        draw_dealer();
    if (memcmp(st, old, S_ACTIVE))
        draw_centre();
    for (i = 0; i < MAXPL; ++i)
        if (memcmp(st + S_PL + i * PL_SIZE, old + S_PL + i * PL_SIZE, PL_SIZE) || st[S_NPL] != old[S_NPL] ||
            st[S_ROUND] != old[S_ROUND] || st[S_AHAND] != old[S_AHAND] ||
            (st[S_ACTIVE] == i) != (old[S_ACTIVE] == i))
            draw_player(i);
    if (st[S_ACTIVE] != old[S_ACTIVE] || st[S_AHAND] != old[S_AHAND] || st[S_VIEW] != old[S_VIEW] ||
        st[S_ROUND] != old[S_ROUND] || memcmp(st + S_NMOVES, old + S_NMOVES, S_NPL - S_NMOVES)) {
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
    fj_text(16, 56, "Blackjack: pick a table", 1);
    for (i = 0; i < ntab; ++i) {
        fj_text(24, 80 + i * 16, tname[i], 0);
        fj_text(248, 80 + i * 16, tcount[i], 0);
        fj_text(296, 80 + i * 16, "players", 0);
    }
    if (!ntab)
        fj_text(24, 80, "Asking the server for its tables...", 0);
    fj_text(16, 400, "The FujiNet Game System's Blackjack server: the FujiNet community's, where", 0);
    fj_text(16, 414, "people on other 8-bit computers play too. Bets of 10 to 100, 1000 chips.", 0);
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
    fj_area(0, 6, 80, 52, FELT);
    strcpy(line, "Joining the table ");
    strcat(line, fj_table);
    strcat(line, "...");
    fj_status(line, APP);
    FJLOG("BJ TABLE ", fj_table);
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
    FJLOG("BJ MOVE ", code);
    strcpy(line, "move/");
    strcat(line, code);
    old[S_ACTIVE] = 0xFE;               /* (the buttons drawn again) */
    fj_url(fj_base, line, 1, 1);
    fj_get(K_MOVE);
    nbtn = 0;
    fj_area(1, MOVES_Y, 79, 3, FELT);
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
    if (st[S_NPL] > MAXPL)
        st[S_NPL] = MAXPL;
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
        void t_bj_state(void);
        t_bj_state();
    }
#endif
    fj_wait(90);
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The Blackjack server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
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

void __fastcall__ bj_click(unsigned int x, unsigned int y)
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
    bj_click(mouseXPos, mouseYPosW);
}

/* H hit, S stand, D double, P split, U surrender, B the same bet again;
   1-5 the buttons */
static void key(void)
{
    static const char keys[] = "HSDPUB";
    static const char codes[] = "hsdssr";
    static const char codes1[] = "itdpub";
    unsigned char k = keyData, i, j;
    const char *p;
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
    p = strchr(keys, k);
    if (!p || !k)
        return;
    j = p - keys;
    for (i = 0; i < nbtn; ++i)
        if ((st[S_MOVES + 13 * i] | 0x20) == codes[j] && (st[S_MOVES + 13 * i + 1] | 0x20) == codes1[j]) {
            move(i);
            return;
        }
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
        void t_bj_tick(void);
        t_bj_tick();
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
        fj_split(fjc.game[0] ? fjc.game : FJ_BJ_URL);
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
/* the test's view of the table (tests/fujinet_play_x.c) */
unsigned char *t_st = st;
unsigned char *t_nbtn = &nbtn;
unsigned int *t_bx = bx, *t_bxr = bxr, *t_by = &by_;
unsigned char *t_mode = &mode;
unsigned char *t_ntab = &ntab;
#endif
