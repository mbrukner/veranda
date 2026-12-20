/* Sea Battle (DECISIONS V1220-V1239): a Veranda client for the FujiNet
   Game System's naval battle server (battleship.carr-designs.com), at the
   same tables as the Atari, Apple II, CoCo, C64 and MS-DOS clients. Up to
   four players, each with five ships hidden on a 10 x 10 sea; the AI
   tables fill the seats with bots.

   The server (docs/FUJINET.md "Sea Battle"): GET <server>/tables lists
   the tables; /state?table=&player= seats the player at a first call (a
   watcher when a game is on) and gives the table, this player first;
   /ready/1 and /ready/0 before a game (when every person is ready, a
   countdown, then the game); /place/A,B,C,D,E the five ships (sizes 5 4
   3 3 2; the top left cell 0-99, 100 more for down); /attack/P a shot at
   cell P, which falls on every rival still afloat; /leave gives the seat
   up. Every answer in bin=1's records, v=2 (the winner and the winner's
   ships at the game's end). A turn not taken in time is skipped by the
   server; a player silent for 5 minutes is dropped. The table is polled
   every 1.5 s.

   Started by Veranda Games Lobby (its GAMES.JN), or alone: the server's
   tables (FujiNet's public one, or GAMES.CFG's seabattle=) to pick from.
   The seas, ships and shots are drawn for Veranda (sea/art.txt,
   sea/draw.c). MIT licence (see LICENSE). */
#include <string.h>
#include <stdlib.h>
#include <vr.h>
#include <theme.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"
#include "sea.h"

#define SEA_URL "https://battleship.carr-designs.com/"

/* (main RAM: draw.c reads them) */
struct seast st, old;
unsigned char view;
unsigned char pcode[5], psel, pdir, hover = 0xFF, pok;
unsigned char aim = 0xFF;
char slog[NLOG][32];
char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
unsigned char ntab;

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */

#define APP "Sea Battle"
enum { K_TABLES = 1, K_STATE, K_ACT, K_LEAVE };
enum { M_TABLES, M_PLAY };

static unsigned char have, mode;
static char line[80];
static char server[72];
static unsigned int t_at;
static unsigned char t_left, t_shown, logged, mcell = 0xFE;
static unsigned char held;              /* (V1283) the left button's press was taken by press() */


/* the screen's and the placing's work, in overlay 3 (draw.c) */
static void __fastcall__ psd(unsigned char op, unsigned char a)
{
    da = a;
    sd(op);
}
static unsigned char __fastcall__ cell_of(unsigned char s, unsigned int x, unsigned int y)
{
    da = s;
    qx = x;
    qy = y;
    return sd(Q_CELL);
}
static unsigned char __fastcall__ button(unsigned int x, unsigned int y)
{
    qx = x;
    qy = y;
    return sd(Q_BUTTON);
}
static unsigned char __fastcall__ arrow(unsigned char k, unsigned char c)
{
    da = k;
    db = c;
    return sd(Q_ARROW);
}
#define draw_tables() sd(D_TABLES)
#define set_hover(c) psd(P_HOVER, c)
#define place_at(c) psd(P_PLACE, c)
#define pick(i) psd(P_PICK, i)
#define turn() sd(P_TURN)
#define random_fleet() sd(P_RANDOM)
#define clear_fleet() sd(P_CLEAR)
#define set_aim(c) psd(P_AIM, c)

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };

/*---------------------------------------------------------------- settings */
/* GAMES.CFG's seabattle= (another server, for testing): read here, as
   common/fjnet.c reads the others' keys */
static void cfg_server(void)
{
    unsigned char h;
    unsigned int n, i;
    char *p;
    server[0] = 0;
    h = FOpen(VR_DATAPATH "GAMES.CFG", 'r');
    if (h < 2 || h > 9)
        return;
    n = FRead(h, fj_buf, FJ_BUF - 1);
    FClose(h);
    if (n > FJ_BUF - 1)
        return;
    fj_buf[n] = 0;
    p = strstr((char *)fj_buf, "seabattle=");
    if (!p || (p > (char *)fj_buf && p[-1] != '\n'))
        return;
    p += 10;
    for (i = 0; i < sizeof server - 1 && (unsigned char)p[i] > ' '; ++i)
        server[i] = p[i];
    server[i] = 0;
}

/*---------------------------------------------------------------- the state */
static unsigned char our_turn(void)
{
    return st.active == 0 && st.pstat == PS_PLAYING && st.status >= ST_GAME && st.status < ST_OVER;
}

/* cell pos may be shot at: a rival afloat has no shot there yet */
static unsigned char __fastcall__ open_at(unsigned char pos)
{
    unsigned char k;
    for (k = 1; k < st.n; ++k)
        if (st.pl[k].has && st.pl[k].st == PS_PLAYING && !st.pl[k].field[pos])
            return 1;
    return 0;
}

static unsigned char parse(void)
{
    const unsigned char *b = fj_buf, *p;
    unsigned char n, i, per;
    unsigned int base;
    static char keep[21];
    if (fj_len < 38)
        return 0;
    strcpy(keep, st.tname);
    memset(&st, 0, sizeof st);
    strcpy(st.tname, keep);
    n = b[0];
    st.status = b[34];
    st.pstat = b[35];
    st.active = (signed char)b[36];
    st.mtime = b[37];
    fj_str(st.prompt, b + 1, 32);
    fj_cap(st.prompt, 0);
    per = 10;
    if (st.status == ST_LOBBY) {
        if (fj_len < 59)
            return 0;
        fj_str(st.tname, b + 38, 20);
        fj_cap(st.tname, 1);
        base = 59;
    } else {
        if (fj_len < 49)
            return 0;
        st.last = b[38];
        memcpy(st.ships, b + 39, 10);
        base = 49;
        if (n && fj_len >= base + n * 115u)
            per = 115;                  /* (the grids come once the game is on) */
    }
    if (n > NPL)
        n = NPL;
    if (fj_len < base + (unsigned int)n * per)
        n = (fj_len - base) / per;
    for (i = 0; i < n; ++i) {
        p = b + base + i * per;
        fj_str(st.pl[i].name, p, 8);
        fj_cap(st.pl[i].name, 1);
        st.pl[i].st = p[9];
        if (per == 115) {
            st.pl[i].has = 1;
            memcpy(st.pl[i].field, p + 10, 100);
            memcpy(st.pl[i].left, p + 110, 5);
        }
    }
    st.n = n;
    return 1;
}

static unsigned char view_of(void)
{
    if (st.status == ST_LOBBY)
        return V_LOBBY;
    if (st.status == ST_PLACE && st.pstat == PS_PLACE)
        return V_PLACE;
    return V_GAME;
}

static unsigned char __fastcall__ shots(const struct seast *s)
{
    unsigned char k, i, c = 0;
    for (k = 0; k < s->n; ++k)
        if (s->pl[k].has)
            for (i = 0; i < 100; ++i)
                c += s->pl[k].field[i] != 0;
    return c;
}

/* a new shot in the log: who fired (the player before the one whose turn
   it is now, or the winner), where, and what it did */
static void log_shot(void)
{
    unsigned char k = st.active, n = st.n, pos = st.last;
    char *q;
    if (st.status != ST_OVER) {
        if (st.active < 0 || !n)
            return;
        do
            k = (k + n - 1) % n;
        while (k != (unsigned char)st.active && st.pl[k].st != PS_PLAYING);
    } else if (st.active < 0)
        return;
    logged = 1;
    memmove(slog[1], slog[0], (NLOG - 1) * sizeof slog[0]);
    q = strcpy(slog[0], k == 0 && st.pstat != PS_VIEWING ? "You" : st.pl[k].name);
    q += strlen(q);
    *q++ = ':';
    *q++ = ' ';
    *q++ = 'A' + pos / 10;
    q = fj_num(q, pos % 10 + 1);
    strcpy(q, st.status == ST_MISS ? " miss" : st.status == ST_HIT ? " hit" : st.status == ST_OVER ? " sank the last ship"
                                                                                     : " sank a ship");
}

void __fastcall__ sea_click(unsigned int x, unsigned int y);

/* (V1283) a click made while a whole view was drawn (the placing screen
   takes a few seconds): the interrupt saw both the press and the release
   meanwhile, so the main loop would pass on the release alone, which
   press() ignores, and the next click would put down the ship meant for
   this one. Taken here as a click where the button was let go; not when
   press() took the press itself (a release that only ends an older
   click) */
static void late_click(void)
{
    if (held || !(pressFlag & SET_MOUSE) || !(mouseData & 0x80))
        return;
    __asm__("php");
    __asm__("sei");
    __asm__("lda #%b", (unsigned char)SET_MOUSE);
    __asm__("trb $39");                 /* (pressFlag; trb: the interrupt sets its other bits) */
    __asm__("plp");
    sea_click(mouseXPos, mouseYPosW);
}

static void show(void)
{
    unsigned char v = view_of(), k, i, full, a;
    full = v != view || st.n != old.n || st.pstat != old.pstat;
    for (k = 0; k < st.n && !full; ++k)
        full = strcmp(st.pl[k].name, old.pl[k].name) || st.pl[k].has != old.pl[k].has;
    if (v == V_PLACE && view != V_PLACE) {
        memset(pcode, NOSHIP, 5);
        psel = pdir = 0;
        hover = 0xFF;
    }
    if (v == V_GAME && shots(&st) > shots(&old) && st.status > ST_GAME)
        log_shot();
    view = v;
    if (aim > 99 || !open_at(aim)) {
        for (k = 0, i = 44; k < 100 && !open_at(i); ++k)
            i = i == 99 ? 0 : i + 1;    /* (the first open cell from the middle) */
        aim = k < 100 ? i : 0xFF;
    }
    if (full) {
#ifdef FJ_TEST
        {
            void t_sea_drawing(void);
            if (v == V_PLACE)
                t_sea_drawing();
        }
#endif
        sd(D_BODY);
        late_click();
    } else if (v == V_LOBBY) {
        if (memcmp(&st, &old, sizeof st))
            sd(D_LOBBY);
    } else if (v == V_GAME) {
        a = st.active != old.active || st.status != old.status;
        for (k = 0; k < st.n; ++k) {
            da = k;
            if (a || st.pl[k].st != old.pl[k].st || memcmp(st.pl[k].left, old.pl[k].left, 5))
                sd(D_PLATE);
            if ((st.status == ST_OVER) != (old.status == ST_OVER) && (k == (unsigned char)st.active ||
                                                                       k == (unsigned char)old.active)) {
                sd(D_GRID);             /* (the winner's ships shown, or gone) */
                continue;
            }
            for (i = 0; i < 100; ++i)
                if (st.pl[k].field[i] != old.pl[k].field[i] || ((i == st.last || i == old.last) && st.last != old.last)
                    || (k && i == aim && a)) {
                    db = i;
                    sd(D_CELL);
                }
        }
        if (strcmp(st.prompt, old.prompt) || a)
            sd(D_INFO);
        if (logged)
            sd(D_LOG);
    } else if (strcmp(st.prompt, old.prompt))
        sd(D_INFO);
    logged = 0;
    memcpy(&old, &st, sizeof st);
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
    fj_arg("v", "2");
    fj_get(K_STATE);
}

static void play(void)
{
    mode = M_PLAY;
    have = 0;
    view = V_NONE;
    memset(&old, 0, sizeof old);
    memset(slog, 0, sizeof slog);
    aim = 0xFF;
    fj_area(0, 6, 80, 52, 0);
    strcpy(line, "Joining the table ");
    strcat(line, fj_table);
    strcat(line, "...");
    fj_status(line, APP);
    line[0] = 0;
    FJLOG("SEA TABLE ", fj_table);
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
    FJLOG("SEA ACT ", path);
    fj_url(fj_base, path, 1, 1);
    fj_arg("v", "2");
    fj_get(K_ACT);
}

/* a ship still in hand: said, nothing sent or moved */
static void in_hand(void)
{
    strcpy(line, "Place all five ships first: the ");
    strcat(line, names[psel]);
    strcat(line, " is still in hand.");
    fj_status(line, APP);
    line[0] = 0;
}

static void send_fleet(void)
{
    unsigned char i;
    char *q;
    if (view != V_PLACE || fj_busy)
        return;
    if (psel != NOSHIP) {
        in_hand();
        return;
    }
    q = strcpy(line, "place/") + 6;
    for (i = 0; i < 5; ++i) {
        q = fj_num(q, pcode[i]);
        *q++ = i < 4 ? ',' : 0;
    }
    act(line);
    line[0] = 0;
}

static void __fastcall__ fire(unsigned char c)
{
    char *q;
    if (!our_turn() || fj_busy)
        return;
    if (!open_at(c)) {
        fj_status("That place has been shot at on every rival's sea.", APP);
        return;
    }
    q = fj_num(strcpy(line, "attack/") + 7, c);
    *q = 0;
    act(line);
    line[0] = 0;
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
        fj_status(fj_err(res), fj_fails > 2 ? "Trying again..." : APP);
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
            fj_cap(tname[i], 1);
            fj_str(tcount[i], b + 30, 5);
        }
        ntab = n;
        draw_tables();
        fj_status(ntab ? "Click a table to sit down." : "The server has no tables.", APP);
        return;
    }
    if (!parse()) {
        fj_status("The server's answer could not be read.", APP);
        fj_wait(90);
        return;
    }
    t_left = st.mtime;
    t_at = fj_now();
    if (!have) {
        strcpy(line, "At table ");
        strcat(line, fj_table);
        strcat(line, " as ");
        strcat(line, fjc.name);
        fj_status(line, APP);
        line[0] = 0;
    }
    have = 1;
    if (kind == K_ACT && view == V_PLACE && view_of() == V_PLACE)
        fj_status("The server did not take the fleet: place it again.", APP);
    show();
#ifdef FJ_TEST
    {
        void t_sea_state(void);
        t_sea_state();
    }
#endif
    fj_wait(90);
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence), for the FujiNet Game System.",
               "The naval battle server is the FujiNet community's (fujinet.online); thanks to the FujiNet project.");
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

void __fastcall__ sea_click(unsigned int x, unsigned int y)
{
    unsigned char r, k;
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
    r = button(x, y);
    switch (r) {
    case B_READY:
        if (view == V_LOBBY && st.n > 1)
            act(st.pl[0].st == PS_READY ? "ready/0" : "ready/1");
        return;
    case B_TURN: turn(); return;
    case B_RANDOM: random_fleet(); return;
    case B_CLEAR: clear_fleet(); return;
    case B_SEND: send_fleet(); return;
    }
    if (view == V_PLACE) {
        if ((r = cell_of(0, x, y)) != 0xFF)
            place_at(r);
        else if (x >= 232 && x < 432 && y >= 72 && y < 72 + 5 * 32)
            pick((y - 72) >> 5);        /* (a ship of the list) */
        return;
    }
    if (view == V_GAME)
        for (k = 1; k < st.n; ++k)
            if ((r = cell_of(k, x, y)) != 0xFF) {
                fire(r);
                return;
            }
}

static void press(void)
{
    held = !(mouseData & 0x80);
    if (!held)
        return;
    sea_click(mouseXPos, mouseYPosW);
}

/* (V1282) Return with a ship in hand: put it down at the cell pointed at
   (the pointer or the arrow keys) if it fits there, else say why. Never
   picks a placed ship up (a click does that) and never guesses a cell:
   Return used to put the ship at A1, or pick up the ship there, when no
   cell was pointed at (as after each ship put down) */
static void key_place(void)
{
    if (hover < 100 && pok) {
        place_at(hover);
        return;
    }
    if (hover < 100) {
        fj_status("The ship does not fit there: it must be on the sea and touch no other.", APP);
        return;
    }
    in_hand();
}

void __fastcall__ sea_key(unsigned char k)
{
    unsigned char c;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2) {
        m_quit();
        return;
    }
    if (k == 'n' || k == 'N') {
        m_name();
        return;
    }
    if (view == V_LOBBY && k == 13) {
        sea_click(bl[B_READY] + 2, bt[B_READY] + 2);
        return;
    }
    if (view == V_PLACE) {
        if ((c = arrow(k, hover)) != 0xFF)
            set_hover(c);
        else if (k == 'r' || k == 'R' || k == ' ')
            turn();
        else if (k == 'a' || k == 'A')
            random_fleet();
        else if (k == 13) {
            if (psel == NOSHIP)
                send_fleet();
            else
                key_place();
        }
        return;
    }
    if (view == V_GAME && our_turn()) {
        if ((c = arrow(k, aim)) != 0xFF)
            set_aim(c);
        else if (k == 13 || k == ' ')
            fire(aim);
    }
}

static void key(void)
{
    sea_key(keyData);
}

static void tick(void)
{
    unsigned int el;
    unsigned char c, k;
    fj_tick();
    if (mode == M_PLAY && have) {
        if (our_turn() && st.mtime) {
            el = (fj_now() - t_at) / 60;
            t_left = el >= st.mtime ? 0 : st.mtime - el;
            if (t_left != t_shown) {
                t_shown = da = t_left;
                sd(D_TIMER);
            }
        }
        /* the pointer: the preview follows it on our sea, the aim on the rivals' */
        /* (only when the pointer moves to another cell: the keys move them too) */
        if (view == V_PLACE) {
            c = cell_of(0, mouseXPos, mouseYPosW);
            if (c != mcell)
                set_hover(mcell = c);
        } else if (view == V_GAME && our_turn()) {
            for (k = 1, c = 0xFF; k < st.n && c == 0xFF; ++k)
                c = cell_of(k, mouseXPos, mouseYPosW);
            if (c != mcell && (mcell = c) != 0xFF && open_at(c))
                set_aim(c);
        }
    }
    if (mode == M_TABLES && !ntab && fj_fails && fj_due())
        ask_tables();                   /* (the list failed: again, slower each time) */
    else if (mode == M_PLAY && fj_due())
        ask_state();
#ifdef FJ_TEST
    {
        void t_sea_tick(void);
        t_sea_tick();
    }
#endif
}

#pragma code-name (pop)

int main(void)
{
    fj_bank();
    fj_cfg_load();
    cfg_server();
    srand(fj_now());
    fj_window(APP);
    fj_menus(APP, m_about, m_name, m_quit);
    ui_toolbar(tools, 2, 0xFF);
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    appMain = VR_FN(tick);
    fj_net_start();
    if (fj_join_read(line))
        fj_split(line);
    else {
        fj_split(server[0] ? server : SEA_URL);
        fj_table[0] = 0;
    }
    line[0] = 0;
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
struct seast *t_st = &st;
unsigned char *t_mode = &mode;
unsigned char *t_view = &view;
#endif
