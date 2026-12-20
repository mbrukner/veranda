/* Syn-Ack Wire (DECISIONS V1260-V1279): a Veranda client for Syn-Ack
   Wire, Michael Sternberg's cyberpunk network game, at the same tables as
   its Atari, Apple II, CoCo, MS-DOS and other clients. Each netrunner runs
   exploits on the nodes of a Grid; lone spikes that touch become the hive
   of a syndicate, whose crypto costs more as the hive grows; when hives
   meet the larger takes the smaller over and pays its biggest holders;
   the game ends when the region is null-routed, and the most new yen
   wins. Bots take the empty seats.

   The server (TCP syn-ack-wire.fly.dev, a region on each of the ports
   6502-6505) runs the game and tells the client what to draw; the client
   answers its prompts (docs/FUJINET.md "Syn-Ack Wire"): run an exploit
   (P), broker a new hive (F), pick a syndicate (K), dispose of crypto
   after a hivejack (D), buy (B), start the game as the host (S). Each
   prompt has the server's shot clock: when it runs out the seat's bot
   answers it; the seconds left are counted down here.

   Started by Veranda Games Lobby (its GAMES.JN: "TCP://host:port/"), or
   alone: the four regions to pick from (GAMES.CFG's synack=host:port puts
   one server in their place).

   The screen: the Grid (12 x 9 nodes, A-L by 0-8), the syndicates (their
   hives' nodes, the crypto's price, what the Darkpool has left), the
   netrunners (new yen and crypto of each: holdings are public), the log
   (the server's lines), and the prompt with its buttons and clock.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrnet.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"
#include "sw.h"

#pragma code-name (push, "OVERLAY1")  /* (the program's code: overlay 1, appBank, mapped for good) */

enum { M_REGIONS, M_TABLE };
static unsigned char mode;
static unsigned char token[4];
static char line[96];
static char server[72];
static unsigned char leaving, nosignal, tries, played;
static unsigned int retry_at;

static const struct btn tools[2] = { { 1, 15, "Leave the table" }, { 17, 13, "Your name..." } };


/*---------------------------------------------------------------- answers */
static void __fastcall__ answer(unsigned char a, unsigned char b, unsigned char c)
{
    static unsigned char f[4];
    f[0] = pkind;
    f[1] = a;
    f[2] = b;
    f[3] = c;
    sw_send(f, pkind == 'B' ? 4 : pkind == 'D' ? 3 : 2);
    pkind = 0;
    dirty |= D_PROMPT;
}

static void __fastcall__ run_node(unsigned char n)
{
    unsigned char i;
    for (i = 0; i < KIT; ++i)
        if (kit[i] == n) {              /* (bit 7: can't run now) */
            answer(n, 0, 0);
            return;
        }
}

static void __fastcall__ act(unsigned char id)
{
    if (pkind == 'P' && id < KIT && kit[id] != 0xFF && !(kit[id] & 0x80))
        answer(kit[id], 0, 0);
    else if ((pkind == 'F' && id < NSYN && (par[0] & (1 << id))) || (pkind == 'K' && id < NSYN && (par[1] & (1 << id))))
        answer(id, 0, 0);
    else if (pkind == 'D') {
        if (id == 20 && sell)
            --sell;
        else if (id == 21 && sell + swap < par[2])
            ++sell;
        else if (id == 22 && swap)
            swap -= 2;
        else if (id == 23 && sell + swap + 2 <= par[2] && (swap >> 1) < par[3])
            swap += 2;
        else if (id == 24) {
            answer(sell, swap, 0);
            return;
        } else
            return;
        dirty |= D_PROMPT;
    } else if (pkind == 'B') {
        if (id >= 10 && id < 10 + NSYN) {
            id -= 10;
            if (nbuy < 3 && par[3 + id] && buy_cost() + par[3 + id] <= fj_u16(par)) {
                unsigned char i, k = 0;
                for (i = 0; i < nbuy; ++i)
                    k += buys[i] == id;
                if (k < par[10 + id])
                    buys[nbuy++] = id;
            }
        } else if (id == 25)
            nbuy = 0;
        else if (id == 26) {
            while (nbuy < 3)
                buys[nbuy++] = 7;
            answer(buys[0] | (callend ? 0x80 : 0), buys[1], buys[2]);
            return;
        } else if (id == 27 && (par[2] & 1))
            callend ^= 1;
        else
            return;
        dirty |= D_PROMPT;
    } else if (pkind == 'S' && id >= 32 && id <= 36)
        answer(id - 30, 0, 0);
}

/*---------------------------------------------------------------- the frames */
static void __fastcall__ add_log(const unsigned char *p, unsigned char n)
{
    char *d = logl[logh];
    unsigned char c;
    if (n > 38)
        n = 38;
    while (n--) {
        c = *p++;
        *d++ = c == '\\' ? 'Y' : c < ' ' || c > '_' ? '?' : c;
    }
    *d = 0;
    FJLOG("SW LOG ", logl[logh]);
    logh = (logh + 1) % LOGN;
    dirty |= D_LOG;
}

static void __fastcall__ kit_dirty(void)
{
    unsigned char i;
    for (i = 0; i < KIT; ++i)
        if (kit[i] != 0xFF)
            cell_dirty(kit[i] & 0x7F);
}

static void hello(void)
{
    static unsigned char h[15];
    unsigned char i, c;
    h[0] = 'H';
    h[1] = SW_VER;
    h[2] = 0;                           /* (table 0: one table a port) */
    memcpy(h + 3, token, 4);
    for (i = 0; i < 8; ++i) {
        c = fjc.name[i];
        if (!c)
            break;
        h[7 + i] = c >= 'a' && c <= 'z' ? c - 32 : c;
    }
    for (; i < 8; ++i)
        h[7 + i] = ' ';
    sw_send(h, 15);
}

void sw_up(void)
{
    fj_status("Connected: jacking in...", APP);
    hello();
}

static void __fastcall__ fault(unsigned char code)
{
    switch (code) {
    case 1:
        fj_status("The server speaks another version of the game.", APP);
        sw_close();
        break;
    case 2:
        fj_status("The table is full: no seat and no bot to take over. Leave, and try another region.", APP);
        break;
    case 3:
        memset(token, 0, 4);            /* (the seat is gone: as a new player, the same name) */
        hello();
        break;
    case 5:
        fj_status("That name is taken at this table: Your name... picks another.", APP);
        break;
    }
}

void __fastcall__ sw_frame(unsigned char t, const unsigned char *p, unsigned char n)
{
    unsigned char i, a, b;
    switch (t) {
    case 'w':
        me = p[0];
        memcpy(token, p + 1, 4);
        joined = 1;
        tries = 0;
        strcpy(line, "At the table as ");
        strcat(line, fjc.name);
        fj_status(line, APP);
        dirty |= D_SEATS | D_PROMPT;
        break;
    case 'n':
        if ((a = p[0]) < NSEAT) {
            kind[a] = p[1];
            fj_str(seatname[a], p + 2, 8);
            for (i = 8; i && seatname[a][i - 1] == ' '; --i)
                seatname[a][i - 1] = 0;
            dirty |= D_SEATS;
        }
        break;
    case 's':
        for (i = 0; i < NODES / 2; ++i) {     /* (two nodes a byte: 2i low, 2i + 1 high) */
            a = p[i];                   /* (not one ?: expression: cc65's optimiser */
            board[2 * i] = a & 15;      /* read the wrong byte for one of its arms) */
            board[2 * i + 1] = a >> 4;
        }
        memcpy(hsize, p + 54, NSYN);
        memcpy(cash, p + 61, 12);
        memcpy(coins, p + 73, 42);
        turn = p[115];
        all_dirty();
        dirty |= D_ALL;
        break;
    case 'h':
        kit_dirty();
        memcpy(kit, p, KIT);
        kit_dirty();
        if (pkind == 'P')
            dirty |= D_PROMPT;
        break;
    case 't':
        turn = p[0];
        played = 1;
        winners = 0;
        dirty |= D_SEATS | D_PROMPT;
        break;
    case 'x':
        for (i = 1; i < n; ++i)
            if (p[i] < NODES) {
                board[p[i]] = p[0];
                cell_dirty(p[i]);
            }
        break;
    case 'r':
        for (i = 0; i < NODES; ++i)
            if (board[i] == p[0]) {
                board[i] = p[1];
                cell_dirty(i);
            }
        break;
    case 'z':
        if (p[0] < NSYN)
            hsize[p[0]] = p[1];
        dirty |= D_SYN;
        break;
    case 'm':
        if (p[0] < NSEAT)
            cash[p[0]] = fj_u16(p + 1);
        dirty |= D_SEATS;
        break;
    case 'k':
        if (p[0] < NSEAT && p[1] < NSYN)
            coins[p[0]][p[1]] = p[2];
        dirty |= D_SEATS | D_SYN;
        break;
    case 'p':
        if (n < 2)
            break;
        pkind = p[0];
        ptime = p[1];
        pn = n - 2 > sizeof par ? sizeof par : n - 2;
        memcpy(par, p + 2, pn);
        pat = fj_now();
        sell = swap = nbuy = callend = 0;
        dirty |= D_PROMPT;
#ifdef FJ_TEST
        {
            void t_sw_prompt(void);
            t_sw_prompt();
        }
#endif
        break;
    case 'l':
        add_log(p, n);
        break;
    case 'a':
        fj_str(region, p, n < 13 ? n : 13);
        strcpy(line, APP " - ");
        strcat(line, region);
        fj_status(0, line);
        break;
    case 'i':
        if (!n)
            break;
        fj_str(line, p + 1, n - 1 < 40 ? n - 1 : 40);
        fj_status(line, APP);
        break;
    case 'e':
        if (!played)                    /* (the join's burst carries the last game's e: */
            break;                      /* someone else's game, not shown) */
        winners = p[0] ? p[0] : 0x80;
        pkind = 0;
        turn = 0xFF;
        dirty |= D_PROMPT | D_SEATS;
        FJLOG("SW OVER ", "");
#ifdef FJ_TEST
        {
            void t_sw_over(void);
            t_sw_over();
        }
#endif
        break;
    case 'f':
        fault(p[0]);
        break;
    }
    (void)b;
}

/*---------------------------------------------------------------- the screens */
static void table_screen(void)
{
    fj_area(0, 6, 80, 52, 0);
    draw_frame();
    all_dirty();
    dirty = D_ALL;
}

static void regions(void)
{
    mode = M_REGIONS;
    pkind = 0;
    draw_regions();
    fj_status("Click a region to sit down.", APP);
}

static void reset_table(void)
{
    memset(board, 0, sizeof board);
    memset(hsize, 0, sizeof hsize);
    memset(cash, 0, sizeof cash);
    memset(coins, 0, sizeof coins);
    memset(kind, 0, sizeof kind);
    memset(kit, 0xFF, sizeof kit);
    memset(logl, 0, sizeof logl);
    turn = me = 0xFF;
    pkind = winners = joined = nosignal = leaving = played = 0;
    region[0] = 0;
}

static void connect(void)
{
    char *q;
    strcpy(line, "Connecting to ");
    strcat(line, sw_host);
    q = fj_num(strcat(line, ":") + strlen(line), sw_port);
    strcpy(q, "...");
    fj_status(line, APP);
#ifdef FJ_TEST
    t_saynum("SW AT ", fj_now());       /* (the frame: tests/check_synack.py checks the retries' spacing) */
#endif
    FJLOG("SW CONNECT ", line + 14);
    sw_connect();
}

static void play(void)
{
    mode = M_TABLE;
    reset_table();
    memset(token, 0, sizeof token);
    tries = 0;
    table_screen();
    connect();
}

void sw_down(void)
{
    if (leaving || mode != M_TABLE)
        return;
    strcpy(line, sw_errtext(sw_why));
    strcat(line, " Trying again...");
    fj_status(line, APP);
    FJLOG("SW DOWN ", line);
    if (tries < 3)
        ++tries;
    retry_at = fj_now() + (60u << tries);       /* (2 s, 4 s, then 8 s) */
}

static void leave(void)
{
    unsigned int t0;
    static const unsigned char q = 'Q';
    if (mode != M_TABLE)
        return;
    leaving = 1;
    if (link == L_UP && joined) {
        FJLOG("SW LEAVE", "");
        sw_send(&q, 1);                 /* (leave for good: the seat's bot plays on) */
        t0 = fj_now();
        while (fj_now() - t0 < 60 && link == L_UP)
            sw_poll();
    }
    sw_close();
    regions();
}

/*---------------------------------------------------------------- the user */
static void m_about(void)
{
    GotoFirstMenu();
    ui_message(APP " 1.0 (MIT licence), a client for Syn-Ack Wire.",
               "Syn-Ack Wire, its rules, names and servers are Michael Sternberg's (github.com/michaelsternberg).");
}

static void m_name(void)
{
    GotoFirstMenu();
    if (mode == M_TABLE && joined) {
        ui_message("Leave the table first.", "Your name is your seat at the table.");
        return;
    }
    if (fj_ask_name() && mode == M_TABLE && link == L_UP)
        hello();                        /* (after "that name is taken": again) */
}

static void quit(void)
{
    GotoFirstMenu();
    leave();
    fj_quit(0);
}

static void __fastcall__ pick_region(unsigned char r)
{
    if (cfghost[0]) {
        if (r)
            return;
        strcpy(sw_host, cfghost);
        sw_port = cfgport;
    } else {
        if (r >= NREG)
            return;
        strcpy(sw_host, SW_HOST);
        sw_port = SW_PORT + r;
    }
    if (!fjc.name[0] && !fj_ask_name())
        return;
    play();
}

void __fastcall__ sw_click(unsigned int x, unsigned int y)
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
    if (mode == M_REGIONS) {
        if (y >= 80 && y < 80 + NREG * 16)
            pick_region((y - 80) >> 4);
        return;
    }
    if (pkind == 'P' && x >= GX && x < GX + COLS * CELL && y >= GY && y < GY + ROWS * CELL) {
        run_node((unsigned char)((y - GY) / CELL * COLS + (x - GX) / CELL));
        return;
    }
    for (r = 0; r < npb; ++r)
        if (x >= pb[r].l && x <= pb[r].r && y >= pb[r].y && y <= pb[r].y + 14) {
            act(pb[r].id);
            return;
        }
}

static void press(void)
{
    if (mouseData & 0x80)
        return;
    sw_click(mouseXPos, mouseYPosW);
}

/* P: 1-6; F, K, B: a syndicate's letter; D: + and - (cash out), Return
   done; B: Backspace clears, Return buys, N the null-route; S: 2-6 */
static void key(void)
{
    unsigned char k = keyData, i;
    const char *s;
    if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2) {
        quit();
        return;
    }
    if (k >= 'a' && k <= 'z')
        k -= 32;
    if (pkind == 'P' && k >= '1' && k <= '6')
        act(k - '1');
    else if (pkind == 'S' && k >= '2' && k <= '6')
        act(k - '0' + 30);
    else if ((pkind == 'F' || pkind == 'K' || pkind == 'B') && (s = strchr(synletter, k)) != 0 && k)
        act((unsigned char)(s - synletter) + (pkind == 'B' ? 10 : 0));
    else if (pkind == 'D' && (k == '+' || k == '-'))
        act(k == '+' ? 21 : 20);
    else if (k == 13 && (pkind == 'D' || pkind == 'B'))
        act(pkind == 'D' ? 24 : 26);
    else if (pkind == 'B' && k == 8)
        act(25);
    else if (pkind == 'B' && k == 'N')
        act(27);
    else if (k == 'N' && !pkind)
        m_name();
    (void)i;
}

static void tick(void)
{
    sw_poll();
    if (mode == M_TABLE) {
        if (link == L_DOWN && !leaving && (int)(fj_now() - retry_at) >= 0) {
            link = L_OFF;
            connect();
        } else if (link == L_UP) {
            /* (the server's keepalive comes every 10 s: silence is a dead link) */
            unsigned int quiet = fj_now() - sw_rx_at;
            if (quiet > 30u * 60) {
                sw_close();
                sw_why = NET_ETIMEOUT;
                nosignal = 0;
                sw_down();
                link = L_DOWN;
            } else if (quiet > 20u * 60 && !nosignal) {
                nosignal = 1;
                fj_status("NO SIGNAL: nothing from the server for 20 seconds.", APP);
            } else if (quiet < 60 && nosignal) {
                nosignal = 0;
                fj_status(0, 0);
            }
        }
        if (dirty & D_SYN)
            draw_syn();
        if (dirty & D_SEATS)
            draw_seats();
        if (dirty & D_LOG)
            draw_log();
        draw_cells();
        if (dirty & D_PROMPT)
            draw_prompt();
        else if (pkind && ptime && seconds_left() != t_shown)
            draw_clock();
        dirty = 0;
    }
#ifdef FJ_TEST
    {
        void t_sw_tick(void);
        t_sw_tick();
    }
#endif
}

/* "TCP://host:port/" (the lobby's address for the table) */
static unsigned char __fastcall__ parse_addr(char *s, char *host, unsigned int *port)
{
    char *c;
    unsigned int v = 0;
    if ((s[0] | 32) == 't' && (s[1] | 32) == 'c' && (s[2] | 32) == 'p' && s[3] == ':')
        s += 4;
    while (*s == '/')
        ++s;
    c = strchr(s, ':');
    if (!c || c == s || c - s > 63)
        return 0;
    *c++ = 0;
    while (*c >= '0' && *c <= '9')
        v = v * 10 + (*c++ - '0');
    if (!v)
        return 0;
    strcpy(host, s);
    *port = v;
    return 1;
}

/* GAMES.CFG's synack=host:port (a server of one's own, or the gate's) */
static void cfg_synack(void)
{
    unsigned char h;
    unsigned int n;
    char *p, *e;
    h = FOpen(VR_DATAPATH "GAMES.CFG", 'r');
    if (h < 2 || h > 9)
        return;
    n = FRead(h, fj_buf, FJ_BUF - 1);
    FClose(h);
    if (n > FJ_BUF - 1)
        return;
    fj_buf[n] = 0;
    p = strstr((char *)fj_buf, "synack=");
    if (!p)
        return;
    p += 7;
    for (e = p; *e && *e != 13 && *e != 10; ++e)
        ;
    *e = 0;
    if (e - p < 60 && parse_addr(p, cfghost, &cfgport))
        return;
    cfghost[0] = 0;
}

void __fastcall__ fj_done(unsigned char kind, unsigned char res)
{
    (void)kind;
    (void)res;
}

#pragma code-name (pop)

int main(void)
{
    fj_bank();
    fj_cfg_load();
    cfg_synack();
    fj_window(APP);
    fj_menus(APP, m_about, m_name, quit);
    ui_toolbar(tools, 2, 0xFF);
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    appMain = VR_FN(tick);
    fj_net_start();
    if (fj_nocard) {
        regions();
        fj_status(sw_errtext(NET_ENOCARD), APP);
        return 0;
    }
    if (fj_join_read(server) && parse_addr(server, sw_host, &sw_port) && (fjc.name[0] || fj_ask_name()))
        play();
    else
        regions();
    return 0;
}

#ifdef FJ_TEST
/* the test's view (tests/synack_play.c) */
unsigned char *t_mode = &mode;
#endif
