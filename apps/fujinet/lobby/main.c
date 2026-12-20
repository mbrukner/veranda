/* Veranda Games Lobby (DECISIONS V1000-V1019): the FujiNet Game Lobby's
   games and tables, and a seat at one, for the X16.

   The lobby (lobby.fujinet.online, the FujiNet community's) lists the
   game servers that people on Atari, Apple II, CoCo, Adam, MS-DOS and
   other machines play on. Its /games answers give the games with the
   players online, /games/<appkey> the tables (servers) of one, and
   /games/<appkey>/<id> the address to play at (docs/FUJINET.md). The
   lobby filters by platform: it lists a server for a platform the server
   has a client for. No game server lists "x16" today, so the lobby is
   asked for "x16" first and, when it has nothing for it, for "atari"
   (every game server there has an Atari client; the tables are the same
   for every machine: only the client's download differs, which Veranda
   does not use).

   Join: the table's address is written to /VERANDA/.SYSTEM/GAMES.JN (as
   FujiNet's lobby writes an AppKey) and the game's program started: Five
   Card Stud (appkey 1), Fujitzee (appkey 3), Sea Battle (5, V1220),
   Texas Hold'em (8), Fujirkle (9), Syn-Ack Wire (11) or Blackjack
   (12), in the Games folder (progs[]). The other games are listed,
   marked as having no Veranda client yet.

   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrpath.h>
#include <vrnet.h>
#include <vrhttp.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */

#define APP "Veranda Games Lobby"
enum { K_GAMES = 1, K_TABLES, K_INST };

#define NGAME 16                        /* (V1016: 15 on the public lobby, 2026-12-13) */
#define NTAB 12
struct game { unsigned char key, players; char name[17]; };
struct tab { unsigned char id, max, cur; char name[33]; };
static struct game games[NGAME];
static struct tab tabs[NTAB];
static unsigned char ngame, ntab, gsel = 0xFF, tsel = 0xFF, gshown = 0xFF;
static char plat[8] = "x16";
static unsigned char loaded;            /* the games came once */
static char lobby[64];
static char msg[80];
static unsigned char joining;
static unsigned int jl, jt, jr;         /* the Join button (0: none) */

#define ROW0 80                         /* the lists' first row (pixels) */
#define ROWH 16
#define TX 328                          /* the tables' column */

static const struct btn tools[2] = { { 1, 11, "Refresh" }, { 13, 13, "Your name..." } };

#define FJ_KEY_BARRAGE 19               /* (V1240) FujiBarrage: its own program, raw TCP */
#define FJ_KEY_SYNACK 11                /* (V1265) Syn-Ack Wire: raw TCP, "TCP://host:port/" */

/* the games the Lobby starts: the lobby's appkey, the program's file in
   the Games folder (V1205: a table, one line a game; listed first in
   this order) */
struct prog { unsigned char key; const char *file; };
static const struct prog progs[] = {
    { FJ_KEY_STUD, "Five Card Stud" },
    { FJ_KEY_TZEE, "Fujitzee" },
    { FJ_KEY_SEA, "Sea Battle" },       /* (V1220) */
    { FJ_KEY_HOLDEM, "Texas Holdem" },  /* (V1200-V1219) */
    { FJ_KEY_BJ, "Blackjack" },
    { FJ_KEY_FK, "Fujirkle" },
    { FJ_KEY_SYNACK, "Syn-Ack Wire" },  /* (V1260-V1279) */
    { FJ_KEY_BARRAGE, "FujiBarrage" },  /* (V1240) */
};
#define NPROG (sizeof progs / sizeof progs[0])

/* the program of appkey key, 0 if Veranda has none */
static const char *__fastcall__ prog_of(unsigned char key)
{
    unsigned char i;
    for (i = 0; i < NPROG; ++i)
        if (progs[i].key == key)
            return progs[i].file;
    return 0;
}

#define playable(key) (prog_of(key) != 0)

/*---------------------------------------------------------------- drawing */
static void draw_games(void)
{
    unsigned char i;
    unsigned int y;
    char *p;
    fj_area(0, ROW0 >> 3, 40, NGAME * 2, 0);
    for (i = 0; i < ngame; ++i) {
        y = ROW0 + i * ROWH;
        if (i == gsel)
            theme_rect(1, 38, y >> 3, 2, theme.hilite ? theme.hilite : SELECT);
        fj_text(16, y, games[i].name, playable(games[i].key));
        if (!playable(games[i].key))
            strcpy(msg, "not on the X16 yet");
        else if (!games[i].players)
            strcpy(msg, "no one playing");
        else {
            p = fj_num(msg, games[i].players);
            strcpy(p, " playing");
        }
        fj_text(184, y, msg, 0);
    }
    if (!ngame)
        fj_text(16, ROW0, loaded ? "The lobby lists no games." : "Asking the lobby...", 0);
}

static void draw_tables(void)
{
    unsigned char i;
    unsigned int y;
    char *p;
    fj_area(40, (ROW0 >> 3) - 3, 40, NTAB * 2 + 3 + 6, 0);
    if (gshown < ngame) {
        strcpy(msg, "Tables of ");
        strcat(msg, games[gshown].name);
        fj_text(TX, ROW0 - 22, msg, 1);
    }
    for (i = 0; i < ntab; ++i) {
        y = ROW0 + i * ROWH;
        if (i == tsel)
            theme_rect(41, 38, y >> 3, 2, theme.hilite ? theme.hilite : SELECT);
        fj_text(TX + 8, y, tabs[i].name, 0);
        p = fj_num(msg, tabs[i].cur);
        strcpy(p, " / ");
        p = fj_num(p + 3, tabs[i].max);
        strcpy(p, tabs[i].max == 1 ? " player" : " players");
        fj_text(TX + 208, y, msg, 0);
    }
    if (gshown < ngame && !ntab)
        fj_text(TX + 8, ROW0, "No tables.", 0);
    jr = 0;
    if (ntab && gshown < ngame && playable(games[gshown].key)) {
        jt = ROW0 + ntab * ROWH + 12;
        jl = TX + 8;
        jr = ui_button(jl, jt, tsel < ntab ? "Join this table" : "Pick a table, then Join", 1);
    }
}

static void draw_names(void)
{
    char *p;
    fj_area(0, 47, 80, 2, 0);
    strcpy(msg, "Your name at the tables: ");
    p = msg + strlen(msg);
    strcpy(p, fjc.name[0] ? fjc.name : "(none yet: Your name...)");
    fj_text(16, 376, msg, 1);
}

static void draw_body(void)
{
    ui_clear(FJ_BODY_TOP, FJ_BODY_BOT);
    theme_rect(0, 80, FJ_BODY_TOP >> 3, (FJ_BODY_BOT + 1 - FJ_BODY_TOP) >> 3, 0);
    fj_text(16, ROW0 - 22, "FujiNet games", 1);
    draw_games();
    draw_tables();
    fj_area(0, 49, 80, 9, 0);
    fj_text(16, 400, "The tables are the FujiNet Game System's (fujinet.online): the FujiNet", 0);
    fj_text(16, 414, "community's servers, where people on the Atari 8-bit, Apple II, Commodore 64,", 0);
    fj_text(16, 428, "CoCo, Adam and more play together. Be kind: the other players are real people.", 0);
    draw_names();
}

/*---------------------------------------------------------------- requests */
static void ask_games(void)
{
    fj_url(lobby, "games", 0, 0);
    fj_arg("platform", plat);
    fj_get(K_GAMES);
    fj_status("Asking the FujiNet lobby for its games...", "");
}

static void ask_tables(void)
{
    char k[4];
    fj_num(k, games[gshown].key);
    strcpy(msg, "games/");
    strcat(msg, k);
    fj_url(lobby, msg, 0, 0);
    fj_arg("platform", plat);
    fj_get(K_TABLES);
}

static void ask_join(void)
{
    char *p;
    p = fj_num(msg, games[gshown].key);
    *p++ = '/';
    fj_num(p, tabs[tsel].id);
    strcpy(hurl, lobby);
    strcat(hurl, "games/");
    strcat(hurl, msg);
    fj_arg("platform", plat);
    fj_arg("bin", "1");
    fj_get(K_INST);
    fj_status("Asking the lobby for the table's address...", "");
}

static void refresh(void)
{
    if (fj_busy || joining)
        return;
    ask_games();
}

static void show_count(void)
{
    unsigned char i, n = 0;
    char *p;
    for (i = 0; i < ngame; ++i)
        n += games[i].players;
    p = fj_num(msg, ngame);
    strcpy(p, ngame == 1 ? " game, " : " games, ");
    p = fj_num(p + strlen(p), n);
    strcpy(p, n == 1 ? " person playing" : " people playing");
    fj_status(msg, plat[0] == 'x' ? "FujiNet lobby" : "FujiNet lobby (the tables every machine sees)");
}

static void start_client(const char *url)
{
    const char *prog = prog_of(games[gshown].key);
    FJLOG("LOBBY JOIN ", url);
    if (fj_join_write(url)) {
        ui_message("The table could not be written for the game.", "Is the card full or locked?");
        return;
    }
    joining = 1;
    http_cancel();
    net_stop();
    net_on = 0;
    if (!vr_app(prog))
        vr_cd(VR_APPS);
    if (FindFile((void *)prog) == 0) {
        FJLOG("LOBBY START ", prog);
        mouseSource = 0;
        GetFile((void *)prog, 0, 0, 0, 0);
    }
    vr_cdback();
    joining = 0;
    strcpy(msg, prog);
    strcat(msg, " is not in the Games folder.");
    ui_message(msg, "Install it with Veranda Shop, or copy it into /VERANDA/APPS/Games.");
    fj_net_start();
}

void __fastcall__ fj_done(unsigned char kind, unsigned char res)
{
    unsigned char i, n, k;
    const unsigned char *b;
    if (res != H_OK) {
        if (kind == K_GAMES && res == H_E404 && plat[0] == 'x') {
            strcpy(plat, "atari");      /* (no server lists the X16: the tables every machine sees) */
            FJLOG("LOBBY PLATFORM ", plat);
            ask_games();
            return;
        }
        if (res == H_E404 && kind == K_GAMES) {
            loaded = 1;
            ngame = 0;
            draw_body();
            fj_status("The lobby lists no games just now.", "");
        } else {
            strcpy(msg, fj_err(res));
            fj_status(msg, kind == K_GAMES ? "Refresh to try again" : "");
        }
        fj_wait(1800);
        return;
    }
    b = fj_buf;
    if (kind == K_GAMES) {
        /* (V1016) all of them read (the public lobby lists 15): the games
           with a Veranda client first wherever they are in the list (V1205:
           in progs[]'s order), then the others while there is room */
        n = fj_len >= 3 ? b[0] : 0;
        if (fj_len < 3 + (unsigned int)n * 19)
            n = (fj_len - 3) / 19;
        ngame = 0;
        for (k = 0; k < NPROG; ++k)
            for (i = 0, b = fj_buf + 3; i < n; ++i, b += 19)
                if (b[0] == progs[k].key && ngame < NGAME) {
                    games[ngame].key = b[0];
                    fj_str(games[ngame].name, b + 1, 16);
                    games[ngame++].players = b[18];
                }
        b = fj_buf + 3;
        for (i = 0; i < n && ngame < NGAME; ++i, b += 19)
            if (!playable(b[0])) {
                games[ngame].key = b[0];
                fj_str(games[ngame].name, b + 1, 16);
                games[ngame++].players = b[18];
            }
        for (i = 0; i < ngame; ++i)
            if (games[i].key == FJ_KEY_SEA)
                strcpy(games[i].name, "Sea Battle");    /* (V1220: our name for appkey 5) */
        loaded = 1;
        if (gsel >= ngame)
            gsel = 0;
        gshown = gsel;
        draw_games();
        show_count();
        if (ngame)
            ask_tables();
        fj_wait(1800);                  /* (the lobby again in 30 s) */
        return;
    }
    if (kind == K_TABLES) {
        n = fj_len >= 3 ? b[0] : 0;
        if (n > NTAB)
            n = NTAB;
        if (fj_len < 3 + (unsigned int)n * 36)
            n = (fj_len - 3) / 36;
        b += 3;
        for (i = 0; i < n; ++i, b += 36) {
            tabs[i].id = b[0];
            fj_str(tabs[i].name, b + 1, 32);
            tabs[i].max = b[34];
            tabs[i].cur = b[35];
        }
        ntab = n;
        if (tsel >= ntab)
            tsel = 0xFF;
        draw_tables();
#ifdef FJ_TEST
        {
            void t_lobby_tables(void);
            t_saynum("LOBBY TABLES ", ntab);
            t_lobby_tables();
        }
#endif
        return;
    }
    if (kind == K_INST) {
        if (fj_len < 65) {
            fj_status("The lobby's answer for that table could not be read.", "");
            return;
        }
        fj_str(msg, b, 64);
        start_client(msg);
    }
}

/*---------------------------------------------------------------- the user */
static void pick_game(unsigned char i)
{
    if (i >= ngame || fj_busy)
        return;
    gsel = gshown = i;
    tsel = 0xFF;
    ntab = 0;
    draw_games();
    draw_tables();
    ask_tables();
}

static void pick_table(unsigned char i)
{
    if (i >= ntab)
        return;
    tsel = i;
    draw_tables();
}

static void join(void)
{
    if (fj_busy || joining || gshown >= ngame || tsel >= ntab)
        return;
    if (!playable(games[gshown].key)) {
        strcpy(msg, "Veranda has no client for ");
        strcat(msg, games[gshown].name);
        strcat(msg, " yet.");
        ui_message(msg, "The games in bold are the ones it plays.");
        return;
    }
    if (!fjc.name[0] && !fj_ask_name())
        return;
    draw_names();
    ask_join();
}

static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence): the FujiNet Game System's lobby.",
               "Games and servers by the FujiNet community (fujinet.online); thanks to the FujiNet project.");
}

static void m_name(void)
{
    GotoFirstMenu();
    if (fj_ask_name())
        draw_names();
}

static void m_quit(void)
{
    GotoFirstMenu();
    fj_quit(0);
}

#ifdef FJ_TEST
void t_lobby_tick(void);
void __fastcall__ t_click(unsigned int x, unsigned int y);
#endif

void __fastcall__ lobby_click(unsigned int x, unsigned int y)
{
    unsigned char r;
    if (y >= TOOL_TOP && y < BODY_TOP) {
        r = ui_tool_at(tools, 2, x);
        if (r == 0)
            refresh();
        else if (r == 1)
            m_name();
        return;
    }
    if (jr && x >= jl && x <= jr && y >= jt && y <= jt + 14) {
        join();
        return;
    }
    if (y >= ROW0 && y < ROW0 + NGAME * ROWH) {
        r = (y - ROW0) / ROWH;
        if (x < 312)
            pick_game(r);
        else
            pick_table(r);
    }
}

static void press(void)
{
    if (mouseData & 0x80)
        return;
    lobby_click(mouseXPos, mouseYPosW);
}

static void key(void)
{
    unsigned char k = keyData;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2)
        m_quit();
    else if (k == KEY_F5 || k == 'r' || k == 'R')
        refresh();
    else if (k == 'n' || k == 'N')
        m_name();
    else if (k == 13 || k == 'j' || k == 'J')
        join();
    else if (k == KEY_DOWN && (keyDataMods & KEYM_ARROW))
        pick_table(tsel >= ntab ? 0 : tsel + 1);
    else if (k == KEY_UP && (keyDataMods & KEYM_ARROW) && tsel && tsel < ntab)
        pick_table(tsel - 1);
}

static void tick(void)
{
    fj_tick();
    if (fj_due() && !joining)
        ask_games();
#ifdef FJ_TEST
    t_lobby_tick();
#endif
}

#pragma code-name (pop)

int main(void)
{
    fj_bank();
    fj_cfg_load();
    strcpy(lobby, fjc.lobby[0] ? fjc.lobby : FJ_LOBBY_URL);
    if (lobby[strlen(lobby) - 1] != '/')
        strcat(lobby, "/");
    fj_window(APP);
    fj_menus(APP, m_about, m_name, m_quit);
    ui_toolbar(tools, 2, 0xFF);
    draw_body();
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    appMain = VR_FN(tick);
    fj_net_start();
    if (fj_nocard) {
        fj_status(fj_err(H_ENOCARD), "");
        return 0;
    }
    ask_games();
    return 0;
}

#ifdef FJ_TEST
unsigned int *t_join[3] = { &jl, &jt, &jr };
#endif

#ifdef FJ_TEST
/* (V1220) the place in the list of the game with appkey key (0xFF none) */
unsigned char __fastcall__ t_game_of(unsigned char key)
{
    unsigned char i;
    for (i = 0; i < ngame; ++i)
        if (games[i].key == key)
            return i;
    return 0xFF;
}
#endif
