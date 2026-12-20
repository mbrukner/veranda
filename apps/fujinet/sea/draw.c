/* Sea Battle's screen (DECISIONS V1220-V1239): the seas (10 x 10 grids of
   16 x 16 cells: 2 x 2 colour cards each), the ships, the hits and
   misses, the name plates, the placement's list, the prompt and the log.
   The pictures are sea/art.txt's (common/mkart.py all: sea.c), drawn for
   Veranda. The code runs in overlay 3; sd() below, in main RAM, maps its
   bank and maps overlay 1 (appBank) again. MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"
#include <stdlib.h>
#include "sea.h"

#define APP "Sea Battle"

extern const unsigned int sea_wave[15], sea_miss[15], sea_hit[15], sea_aim[15];
extern const unsigned int sea_bow[15], sea_mid[15], sea_stern[15], sea_vbow[15], sea_vmid[15], sea_vstern[15];

/* (main RAM: both overlays read them) */
const unsigned char sx[4] = { 3, 29, 55, 29 }, sy[4] = { 10, 10, 10, 35 };
const unsigned char sizes[5] = { 5, 4, 3, 3, 2 };
const char names[5][12] = { "Flagship", "Cruiser", "Frigate", "Corvette", "Patrol boat" };
unsigned int bl[NBTN], br[NBTN], bt[NBTN];
unsigned char bon;
unsigned char da, db;
unsigned int qx, qy;

unsigned char __fastcall__ part_at(unsigned char c, unsigned char n, unsigned char pos)
{
    unsigned char d, p, x, y, k;
    if (c >= 200)
        return 0;
    d = c >= 100;
    p = d ? c - 100 : c;
    x = p % 10;
    y = p / 10;
    for (k = 0; k < n; ++k) {
        if (d ? y + k > 9 : x + k > 9)
            return 0;
        if (p == pos)
            return 1 + 3 * d + (k == 0 ? 0 : k == n - 1 ? 2 : 1);
        p += d ? 10 : 1;
    }
    return 0;
}

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")

static const unsigned int *const parts[6] = { sea_bow, sea_mid, sea_stern, sea_vbow, sea_vmid, sea_vstern };
static unsigned char cb[32];
static char t[48];

#define WATER (theme_none() ? 0 : SKY2)

static void __fastcall__ orin(const unsigned int *g)
{
    unsigned char r;
    unsigned int w;
    for (r = 0; r < 15; ++r) {
        w = g[r] >> 1;
        cb[2 + 2 * r] |= w >> 8;
        cb[3 + 2 * r] |= w;
    }
}

static unsigned char our_turn(void)
{
    return st.active == 0 && st.pstat == PS_PLAYING && st.status >= ST_GAME && st.status < ST_OVER;
}

static void __fastcall__ cell_o(unsigned char s, unsigned char pos)
{
    const struct seapl *p = &st.pl[s];
    unsigned char v = 0, ship = 0, i, g, col, x, y;
    unsigned char inplay = view == V_GAME && s < st.n && p->has;
    if (inplay)
        v = p->field[pos];
    col = WATER;
    if (s == 0 && view == V_PLACE) {
        for (i = 0; i < 5; ++i)
            if (pcode[i] != NOSHIP && (g = part_at(pcode[i], sizes[i], pos)) != 0)
                ship = g;
        if (ship && !theme_none())
            col = CHROME;
        if (psel != NOSHIP && hover < 100 && (g = part_at(hover + 100 * pdir, sizes[psel], pos)) != 0) {
            ship = g;
            if (!theme_none())
                col = pok ? GREEN : RED;
        }
    } else if (view == V_GAME) {
        if (s == 0 && st.pstat != PS_VIEWING)
            for (i = 0; i < 5; ++i)
                if ((g = part_at(st.ships[i], sizes[i], pos)) != 0)
                    ship = g;
        if (st.status == ST_OVER && st.active == (signed char)s && s)
            for (i = 0; i < 5; ++i)     /* (the game's end, v=2: the winner's ships shown) */
                if ((g = part_at(st.ships[5 + i], sizes[i], pos)) != 0)
                    ship = g;
        if (ship && !theme_none())
            col = CHROME;
    }
    memset(cb, 0, sizeof cb);
    cb[0] = cb[1] = 0xFF;
    for (i = 1; i < 16; ++i)
        cb[2 * i] = 0x80;
    if (ship)
        orin(parts[ship - 1]);
    else if (!v && (pos % 10 * 3 + pos / 10 * 2) % 7 == 0)
        orin(sea_wave);
    if (v == 1) {
        orin(sea_hit);
        if (!theme_none())
            col = RED;
    } else if (v == 2) {
        orin(sea_miss);
        if (pos == st.last && st.status > ST_GAME && !theme_none())
            col = ORANGE;               /* (the last shot) */
    }
    if (s && pos == aim && our_turn() && inplay && p->st == PS_PLAYING && !v) {
        orin(sea_aim);
        if (!theme_none())
            col = YELLOW;
    }
    x = SLOT_X(s) + 2 * (pos % 10);
    y = SLOT_Y(s) + 2 * (pos / 10);
    theme_rect(x, 2, y, 2, col);
    WBitmapUp(cb, x, 2, (unsigned int)y << 3, 16 | 0x8000);
}

static void __fastcall__ grid_o(unsigned char s)
{
    unsigned char i;
    unsigned int x = SLOT_X(s) << 3, y = SLOT_Y(s) << 3;
    char l[3];
    for (i = 0; i < 100; ++i)
        cell_o(s, i);
    WVerticalLine(0xFF, x + 160, y, y + 160);
    WHorizontalLine(0xFF, x, x + 160, y + 160);
    l[1] = 0;
    for (i = 0; i < 10; ++i) {
        l[0] = 'A' + i;
        fj_text(x - 10, y + 16 * i + 1, l, 0);
        fj_num(l, i + 1);
        fj_text(x + 16 * i + (i == 9 ? 2 : 5), y - 15, l, 0);
    }
}

static void __fastcall__ plate_o(unsigned char s)
{
    const struct seapl *p = &st.pl[s];
    unsigned char gx = SLOT_X(s), gy = SLOT_Y(s) - 4, i, k, c;
    unsigned int x, y = (unsigned int)gy << 3;
    fj_area(gx - 2, gy, 22, 2, 0);
    if (s >= st.n)
        return;
    c = (signed char)s == st.active && st.status != ST_OVER && st.status != ST_PLACE ? YELLOW
        : p->st == PS_DEFEATED ? DUSK : s == 0 && st.pstat != PS_VIEWING ? SELECT : CHROME;
    theme_rect(gx, 20, gy, 2, theme_none() ? 0 : c);
    strcpy(t, p->name);
    if (s == 0 && st.pstat != PS_VIEWING)
        strcat(t, " (you)");
    if (p->st == PS_DEFEATED)
        strcat(t, ": sunk");
    else if (p->st == PS_PLACE)
        strcat(t, ": placing");
    fj_text((gx << 3) + 3, y, t, (signed char)s == st.active);
    if (!p->has)
        return;
    /* the ships afloat (filled) and sunk (a frame) */
    x = (gx << 3) + 96;
    for (i = 0; i < 5; ++i) {
        k = sizes[i] * 3;
        SetPattern(p->left[i] ? 1 : 0);
        WRectangle(x, y + 5, x + k - 1, y + 9);
        if (!p->left[i])
            WFrameRectangle(0xFF, x, y + 5, x + k - 1, y + 9);
        x += k + 3;
    }
}

static void __fastcall__ say(unsigned int x, unsigned int y, const char *s, unsigned char bold)
{
    fj_text(x, y, s, bold);
}

static void __fastcall__ btn(unsigned int x, unsigned int y, const char *s, unsigned char id)
{
    bl[id] = x;
    bt[id] = y;
    br[id] = ui_button(x, y, s, 1);
    bon |= 1 << id;
}

/* the prompt in the info area, broken in two when wide */
static void prompt_o(void)
{
    unsigned char k;
    fj_area(0, 31, 28, 5, 0);
    strcpy(t, st.prompt);
    k = 0;
    if (ui_width(t, 1) > 208)
        for (k = strlen(t); --k;)
            if (t[k] == ' ') {
                t[k] = 0;
                if (ui_width(t, 1) <= 208)
                    break;
                t[k] = ' ';
            }
    say(8, 248, t, 1);
    if (k)
        say(8, 262, t + k + 1, 1);
}

static void __fastcall__ timer_o(unsigned char secs)
{
    char *q;
    fj_area(0, 36, 28, 2, 0);
    if (view == V_LOBBY || view == V_TABLES)
        return;
    t[0] = 0;
    if (st.status == ST_OVER)
        strcpy(t, "The game is over.");
    else if (view == V_PLACE)
        strcpy(t, psel == NOSHIP ? "All five on the sea: send them." : "Place your ships.");
    else if (st.status == ST_PLACE)
        strcpy(t, "The others are placing.");
    else if (our_turn()) {
        q = strcpy(t, "Your turn: ") + 11;
        q = fj_num(q, secs);
        strcpy(q, " seconds");
    } else if (st.active >= 0 && st.active < (signed char)st.n) {
        strcpy(t, st.pl[st.active].name);
        strcat(t, "'s turn");
    }
    if (st.pstat == PS_VIEWING && view == V_GAME)
        strcat(t, " (you watch)");
    say(8, 288, t, our_turn());
}

static void log_o(void)
{
    unsigned char i;
    fj_area(51, 31, 29, 13, 0);
    say(408, 248, "Shots", 1);
    for (i = 0; i < NLOG; ++i)
        say(408, 264 + 14 * i, slog[i], 0);
}

static const char *const help_game[] = {
    "On your turn click a cell of a",
    "rival's sea (or aim with the",
    "arrow keys and press Return).",
    "The shot falls on every rival's",
    "sea at that place. Red: a hit;",
    "a ring: a miss.",
};
static const char *const help_place[] = {
    "Point at your sea: the ship in",
    "hand follows. Click to put it",
    "there; R (or Space) turns it.",
    "Click a ship on the sea to pick",
    "it up again. The arrow keys and",
    "Return work too.",
    "",
    "When all five are on the sea,",
    "Send the fleet.",
};

static void __fastcall__ lines(unsigned int x, unsigned int y, const char *const *l, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; ++i)
        say(x, y + 14 * i, l[i], 0);
}

static void fleet_o(void)
{
    unsigned char i, k, x, y, c;
    fj_area(27, 6, 28, 26, 0);          /* (V1281: to the help's column, x 440: no old text left beside a name) */
    say(232, 56, "Your fleet", 1);
    for (i = 0; i < 5; ++i) {
        y = 9 + 4 * i;
        c = theme_none() ? 0 : i == psel ? YELLOW : pcode[i] != NOSHIP ? CHROME : PAPER;
        for (k = 0; k < sizes[i]; ++k) {
            x = 29 + 2 * k;
            memset(cb, 0, sizeof cb);
            orin(parts[k == 0 ? 0 : k == sizes[i] - 1 ? 2 : 1]);
            theme_rect(x, 2, y, 2, c);
            WBitmapUp(cb, x, 2, (unsigned int)y << 3, 16 | 0x8000);
        }
        /* (V1281) the name, and under it where the ship is: two short
           lines, so no line reaches the help's column */
        say(232 + 88, (unsigned int)y * 8, names[i], i == psel);
        say(232 + 88, (unsigned int)y * 8 + 13, i == psel ? "in hand" : pcode[i] != NOSHIP ? "on the sea" : "not placed", 0);
    }
    bon &= ~((1 << B_TURN) | (1 << B_RANDOM) | (1 << B_CLEAR) | (1 << B_SEND));
    fj_area(0, 38, 28, 6, 0);
    btn(8, 308, "Turn (R)", B_TURN);
    btn(br[B_TURN] + 6, 308, "Random (A)", B_RANDOM);
    btn(br[B_RANDOM] + 6, 308, "Clear", B_CLEAR);
    btn(8, 330, "Send the fleet (Return)", B_SEND);
}

static void lobby_o(void)
{
    unsigned char i, me;
    char *q;
    fj_area(0, 6, 80, 52, 0);
    strcpy(t, "Sea Battle: ");
    strcat(t, st.tname);
    say(16, 56, t, 1);
    say(16, 80, "At the table:", 0);
    for (i = 0; i < st.n && i < NPL; ++i) {
        say(32, 98 + 16 * i, st.pl[i].name, i == 0 && st.pstat != PS_VIEWING);
        say(176, 98 + 16 * i, st.pl[i].st == PS_READY ? "ready" : "not ready yet", 0);
    }
    say(16, 176, st.prompt, 1);
    bon &= ~(1 << B_READY);
    me = st.n && st.pstat != PS_VIEWING;
    if (me && st.n > 1)
        btn(16, 200, st.pl[0].st == PS_READY ? "Not ready yet (Return)" : "I'm ready (Return)", B_READY);
    q = fj_num(t, st.n);
    strcpy(q, st.n == 1 ? " player of 4 seats." : " players of 4 seats.");
    say(16, 232, t, 0);
    say(16, 264, "Each player hides five ships on a 10 x 10 sea. In turn, each fires at a cell;", 0);
    say(16, 278, "the shot falls on every rival's sea at that place. A ship sinks when all its", 0);
    say(16, 292, "cells are hit; the last player with a ship afloat wins. Up to four players;", 0);
    say(16, 306, "the AI tables fill the empty seats with bots.", 0);
}

static void body_o(void)
{
    unsigned char s;
    bon = 0;
    fj_area(0, 6, 80, 52, 0);
    if (view == V_LOBBY) {
        lobby_o();
        return;
    }
    if (view == V_PLACE) {
        grid_o(0);
        plate_o(0);
        fleet_o();
        lines(440, 56, help_place, 9);
    } else {
        for (s = 0; s < 4; ++s)
            if (s < st.n) {
                grid_o(s);
                plate_o(s);
            }
        log_o();
        lines(8, 344, help_game, 6);
    }
    prompt_o();
    timer_o(st.mtime);
}

static void __fastcall__ ship_o(unsigned char n, unsigned char c)
{
    unsigned char k;
    for (k = 0; k < 100; ++k)
        if (part_at(c, n, k))
            cell_o(0, k);
}


/*---------------------------------------------------------------- the tables */
static void tables_o(void)
{
    unsigned char i;
    view = V_TABLES;
    fj_area(0, 6, 80, 52, 0);
    fj_text(16, 56, "Sea Battle: pick a table", 1);
    for (i = 0; i < ntab; ++i) {
        fj_text(24, 80 + i * 16, tname[i], 0);
        fj_text(248, 80 + i * 16, tcount[i], 0);
        fj_text(296, 80 + i * 16, "players", 0);
    }
    if (!ntab)
        fj_text(24, 80, "Asking the server for its tables...", 0);
    fj_text(16, 400, "The FujiNet Game System's naval battle server: the FujiNet community's, where", 0);
    fj_text(16, 414, "people on other 8-bit computers play too. Up to four players; AI tables have bots.", 0);
}


/*---------------------------------------------------------------- placing the ships */
/* ship i at code c fits the sea and touches no other ship */
static unsigned char __fastcall__ fits(unsigned char c, unsigned char i)
{
    unsigned char k, j, n = sizes[i], m = 0;
    for (k = 0; k < 100; ++k)
        if (part_at(c, n, k)) {
            ++m;
            for (j = 0; j < 5; ++j)
                if (j != i && pcode[j] != NOSHIP && part_at(pcode[j], sizes[j], k))
                    return 0;
        }
    return m == n;
}

static void preview(void)
{
    pok = psel != NOSHIP && hover < 100 && fits(hover + 100 * pdir, psel);
}


/* the preview at h (0xFF none): its old and new cells drawn again */
static void __fastcall__ set_hover(unsigned char h)
{
    unsigned char o = hover;
    if (h == o)
        return;
    hover = h;
    preview();
    if (psel == NOSHIP)
        return;
    da = sizes[psel];
    if (o < 100) {
        db = o + 100 * pdir;
        ship_o(da, db);
    }
    if (h < 100) {
        db = h + 100 * pdir;
        ship_o(da, db);
    }
}

static void next_ship(void)
{
    for (psel = 0; psel < 5 && pcode[psel] != NOSHIP; ++psel)
        ;
    if (psel == 5)
        psel = NOSHIP;
}

static void redraw_place(void)
{
    preview();
    da = 0;
    grid_o(da);
    fleet_o();
    prompt_o();
    timer_o(st.mtime);
}

static void turn(void)
{
    if (view != V_PLACE)
        return;
    pdir ^= 1;
    if (psel != NOSHIP && hover < 100) {
        da = sizes[psel];
        db = hover + 100 * (pdir ^ 1);
        preview();
        ship_o(da, db);                     /* (the old preview's cells) */
        db = hover + 100 * pdir;
        ship_o(da, db);
    }
}

static void random_fleet(void)
{
    unsigned char i, c;
    if (view != V_PLACE)
        return;
    memset(pcode, NOSHIP, 5);
    for (i = 0; i < 5; ++i) {
        do
            c = rand() % 200;
        while (!fits(c, i));
        pcode[i] = c;
    }
    psel = NOSHIP;
    redraw_place();
}

static void clear_fleet(void)
{
    memset(pcode, NOSHIP, 5);
    psel = pdir = 0;
    redraw_place();
}


/* pick ship i up (off the sea if it is there) */
static void __fastcall__ pick(unsigned char i)
{
    if (pcode[i] != NOSHIP)
        pdir = pcode[i] >= 100;
    pcode[i] = NOSHIP;
    psel = i;
    redraw_place();
}


/* a click (or Return) on our sea's cell c */
static void __fastcall__ place_at(unsigned char c)
{
    unsigned char i;
    if (hover != c)
        set_hover(c);
    if (psel != NOSHIP && pok) {
        pcode[psel] = c + 100 * pdir;
        da = sizes[psel];
        db = pcode[psel];
        next_ship();
        hover = 0xFF;                   /* (the next ship's preview when the pointer moves on) */
        preview();
        ship_o(da, db);
        fleet_o();
        prompt_o();
        timer_o(st.mtime);
        return;
    }
    for (i = 0; i < 5; ++i)
        if (pcode[i] != NOSHIP && part_at(pcode[i], sizes[i], c)) {
            pick(i);
            return;
        }
    if (psel != NOSHIP)
        fj_status("The ship does not fit there: it must be on the sea and touch no other.", APP);
}


/*---------------------------------------------------------------- shooting */
static void __fastcall__ set_aim(unsigned char a)
{
    unsigned char o = aim, k;
    aim = a;
    for (k = 1; k < st.n; ++k) {
        da = k;
        if (o < 100) {
            db = o;
            cell_o(da, db);
        }
        db = a;
        cell_o(da, db);
    }
}


/* the cell of slot s at pixel x, y, or 0xFF */
static unsigned char __fastcall__ cell_of(unsigned char s, unsigned int x, unsigned int y)
{
    unsigned int l = SLOT_X(s) << 3, t = SLOT_Y(s) << 3;
    if (x < l || y < t || x >= l + 160 || y >= t + 160)
        return 0xFF;
    return ((y - t) >> 4) * 10 + ((x - l) >> 4);
}

static unsigned char __fastcall__ button(unsigned int x, unsigned int y)
{
    unsigned char i;
    for (i = 0; i < NBTN; ++i)
        if ((bon & (1 << i)) && x >= bl[i] && x <= br[i] && y >= bt[i] && y <= bt[i] + 14)
            return i;
    return 0xFF;
}


/* an arrow moves c on the grid; 0xFF: not an arrow */
static unsigned char __fastcall__ arrow(unsigned char k, unsigned char c)
{
    if (!(keyDataMods & KEYM_ARROW))
        return 0xFF;
    if (c >= 100)
        return 0;
    if (k == KEY_LEFT && c % 10)
        return c - 1;
    if (k == KEY_RIGHT && c % 10 < 9)
        return c + 1;
    if (k == KEY_UP && c >= 10)
        return c - 10;
    if (k == KEY_DOWN && c < 90)
        return c + 10;
    return c;
}

/* the operations (sea.h's order); arguments in da, db, qx, qy; a result in dr
   (a table, not a switch: cc65 -O turned the switch's long jumps into
   65C02 branches out of range) */
static unsigned char dr;
static void o_cell(void) { cell_o(da, db); }
static void o_ship(void) { ship_o(da, db); }
static void o_plate(void) { plate_o(da); }
static void o_info(void) { prompt_o(); timer_o(st.mtime); }
static void o_timer(void) { timer_o(da); }
static void o_grid(void) { grid_o(da); }
static void o_hover(void) { set_hover(da); }
static void o_place(void) { place_at(da); }
static void o_pick(void) { pick(da); }
static void o_aim(void) { set_aim(da); }
static void o_qcell(void) { dr = cell_of(da, qx, qy); }
static void o_qbutton(void) { dr = button(qx, qy); }
static void o_qarrow(void) { dr = arrow(da, db); }
static void (*const ops[])(void) = {
    body_o, o_cell, o_ship, o_plate, o_info, o_timer, log_o, fleet_o, lobby_o, o_grid, tables_o,
    o_hover, o_place, o_pick, turn, random_fleet, clear_fleet, o_aim, o_qcell, o_qbutton, o_qarrow
};

static unsigned char __fastcall__ draw_o(unsigned char op)
{
    dr = 0;
    ops[op]();
    return dr;
}

#pragma code-name ("CODE")             /* (the string literals stay in OVL3RO: cc65 puts them out at the end) */

static unsigned char bank3;

unsigned char __fastcall__ sd(unsigned char op)
{
    unsigned char r;
    if (!bank3) {
        LoadOverlay(3, 0);
        bank3 = r1L;
    }
    RAMBANK = bank3;
    r = draw_o(op);
    RAMBANK = appBank;
    return r;
}
