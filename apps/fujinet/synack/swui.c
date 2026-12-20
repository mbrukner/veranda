/* Syn-Ack Wire on Veranda: the prompt's panel, its buttons and the shot
   clock, and the regions' list (sw.h; DECISIONS V1260-V1279). In overlay
   3, called through the wrappers at the end (main RAM), which map its
   bank and map overlay 1 (appBank) again; it reads only main RAM (the
   table's state, the prompt, the buttons it lays out in pb) and its own
   overlay (the words), and calls only main RAM (sysui, common/fjui.c;
   not common/fjnet.c, which is in overlay 1).

   The prompts (the server's p, its kinds): P run an exploit from the kit
   (a button a node, or a click on the Grid); F broker a new hive; K pick
   one of the tied syndicates (which survives a hivejack, which hive is
   absorbed next); D what to do with crypto of a hivejacked syndicate:
   cash out, swap 2 for 1 of the absorber's (as far as the Darkpool has
   it), HODL the rest; B buy up to 3 crypto, and the null-route when it
   may be called; S the host's start, with 2-6 seats. The shot clock: the
   prompt's seconds counted down from when it came, on red from 10.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include <vrser.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"
#include "sw.h"

/* the prompt's buttons and choices, the regions (main RAM: sw.h) */
struct pbtn pb[NPB];
unsigned char npb, sell, swap, nbuy, buys[3], callend, joined, t_shown = 0xFF;
char cfghost[64];
unsigned int cfgport;
static char line[64];

unsigned char seconds_left(void)
{
    unsigned int el;
    if (!ptime)
        return 0;
    el = (ser_now() - pat) / 60;      /* (vrser's frames, as fj_now: fjnet.c's is in overlay 1) */
    return el >= ptime ? 0 : ptime - el;
}

unsigned int buy_cost(void)
{
    unsigned char i;
    unsigned int c = 0;
    for (i = 0; i < nbuy; ++i)
        c += par[3 + buys[i]];
    return c;
}

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")
#pragma local-strings (on)          /* (its words in its own overlay: ui_text copies them) */

static const char *const rname[NREG] = { "CHIBA-GRID-7", "NEO-KANSAI-1", "OSAKA-SPRAWL", "SEOUL-NODE-2" };
static const char *const rpace[NREG] = { "relaxed pace", "relaxed pace", "quicker pace", "fast pace" };

#define PX 336                          /* the prompt's panel: x 336-631, y 312-463 */
#define PY 312

static void __fastcall__ button(unsigned int x, unsigned int y, const char *t, unsigned char id)
{
    if (npb >= NPB)
        return;
    pb[npb].l = x;
    pb[npb].r = ui_button(x, y, t, id);
    pb[npb].y = y;
    pb[npb++].id = id;
}

static unsigned int __fastcall__ bx_next(void)
{
    return pb[npb - 1].r + 6;
}

/* the shot clock: the seconds left, on red when 10 or fewer */
static void clock_o(void)
{
    unsigned char s = seconds_left();
    char *q;
    t_shown = s;
    fj_area(72, 39, 7, 2, 0);
    if (!pkind || !ptime)
        return;
    q = fj_num(line, s);
    strcpy(q, " s");
    theme_rect(72, 7, 39, 2, theme_none() ? 0 : s <= 10 ? RED : SKY2);
    fj_text(580, PY, line, 1);
}

static const char *__fastcall__ who(unsigned char s)
{
    return s < NSEAT && kind[s] ? seatname[s] : "?";
}

/* a syndicate's button for each bit of mask (F, K), from y */
static void __fastcall__ syn_buttons(unsigned char mask, unsigned int y)
{
    unsigned char i;
    unsigned int x = PX;
    for (i = 0; i < NSYN; ++i)
        if (mask & (1 << i)) {
            line[0] = synletter[i];
            line[1] = ' ';
            strcpy(line + 2, synname[i]);
            if (x + ui_width(line, 1) + 20 > 632) {
                x = PX;
                y += 20;
            }
            button(x, y, line, i);
            x = bx_next();
        }
}

/* the last game's top netrunners (e), at y */
static void __fastcall__ top(unsigned int y)
{
    unsigned char i;
    strcpy(line, "Top netrunner:");
    for (i = 0; i < NSEAT; ++i)
        if (winners & (1 << i)) {
            strcat(line, " ");
            strcat(line, who(i));
        }
    fj_text(PX, y, line, 0);
    if (me < NSEAT && (winners & (1 << me)))
        fj_text(PX, y + 18, "That's you!", 1);
}

static void prompt_o(void)
{
    unsigned char i, a, b;
    unsigned int y = PY + 20;
    char *q;
    fj_area(42, 39, 38, 19, 0);
    npb = 0;
    t_shown = 0xFF;
    switch (pkind) {
    case 'P':
        fj_text(PX, PY, "Your turn: run an exploit", 1);
        fj_text(PX, y, "Click a lit node of the Grid, or press 1-6:", 0);
        y += 20;
        for (i = 0, a = PX; i < KIT; ++i) {
            if (kit[i] == 0xFF)
                continue;
            line[0] = '1' + i;
            line[1] = ' ';
            line[2] = 'A' + (kit[i] & 0x7F) % COLS;
            line[3] = '0' + (kit[i] & 0x7F) / COLS;
            line[4] = 0;
            if (kit[i] & 0x80) {
                fj_text(PX + 2 + 48 * (i % 3), y + 20 * (i / 3), line, 0);
                continue;
            }
            button(PX + 48 * (i % 3), y + 20 * (i / 3), line, i);
        }
        fj_text(PX, y + 44, "A dim node can't be run now.", 0);
        break;
    case 'F':
        fj_text(PX, PY, "Infiltration! Broker the hive to:", 1);
        syn_buttons(par[0], y);
        break;
    case 'K':
        fj_text(PX, PY, par[0] ? "Which tied hive is absorbed next?" : "Tied hivejack: which one survives?", 1);
        syn_buttons(par[1], y);
        break;
    case 'D':
        a = par[0];
        b = par[1];
        strcpy(line, "Hivejack: ");
        strcat(line, synname[b]);
        strcat(line, " seizes");
        fj_text(PX, PY, line, 1);
        strcpy(line, synname[a]);
        q = fj_num(strcat(line, ": you hold ") + strlen(line), par[2]);
        strcpy(q, ".");
        fj_text(PX, y, line, 0);
        y += 18;
        q = fj_num(strcpy(line, "Cash out ") + 9, sell);
        *q = 0;
        fj_text(PX, y, line, 0);
        button(PX + 104, y, "-", 20);
        button(bx_next(), y, "+", 21);
        y += 18;
        q = fj_num(strcpy(line, "Swap ") + 5, swap);
        q = fj_num(strcpy(q, " for ") + 5, swap >> 1);
        *q++ = ' ';
        *q++ = synletter[b];
        *q = 0;
        fj_text(PX, y, line, 0);
        button(PX + 104, y, "-", 22);
        button(bx_next(), y, "+", 23);
        q = fj_num(strcpy(line, "Pool: ") + 6, par[3]);
        fj_text(PX + 180, y, line, 0);
        y += 18;
        q = fj_num(strcpy(line, "HODL ") + 5, par[2] - sell - swap);
        *q = 0;
        fj_text(PX, y, line, 0);
        button(PX + 104, y, "Done", 24);
        break;
    case 'B':
        fj_text(PX, PY, "Buy crypto, up to 3", 1);
        if (par[2] & 2)
            fj_text(PX, y, "There is nothing you can afford.", 0);
        else
            for (i = 0, a = 0; i < NSYN; ++i) {
                if (!par[3 + i] || !par[10 + i])
                    continue;
                line[0] = synletter[i];
                line[1] = ' ';
                yen(line + 2, par[3 + i]);
                button(PX + 74 * (a & 3), y + 20 * (a >> 2), line, 10 + i);
                ++a;
            }
        y += 42;
        strcpy(line, "You have ");
        yen(line + 9, par[0] | par[1] << 8);
        strcat(line, "; buying");
        for (i = 0; i < nbuy; ++i) {
            q = line + strlen(line);
            *q++ = ' ';
            *q++ = synletter[buys[i]];
            *q = 0;
        }
        if (nbuy) {
            strcat(line, " (");
            yen(line + strlen(line), buy_cost());
            strcat(line, ")");
        } else
            strcat(line, " nothing");
        fj_text(PX, y, line, 0);
        y += 18;
        button(PX, y, nbuy ? "Buy" : "Pass", 26);
        if (nbuy)
            button(bx_next(), y, "Clear", 25);
        if (par[2] & 1)
            button(bx_next(), y, callend ? "Null-route: YES" : "Null-route: no", 27);
        break;
    case 'S':
        fj_text(PX, PY, "You host this table", 1);
        fj_text(PX, y, "Start the game with how many seats?", 0);
        fj_text(PX, y + 16, "Bots take the seats nobody sits in.", 0);
        for (i = 2; i <= 6; ++i) {
            line[0] = '0' + i;
            line[1] = 0;
            button(PX + 36 * (i - 2), y + 40, line, 30 + i);
        }
        if (winners)                    /* (after a game: who won it, still) */
            top(y + 72);
        break;
    default:
        if (winners) {
            fj_text(PX, PY, "The region is null-routed", 1);
            top(y);
            fj_text(PX, y + 40, "The host can start another game.", 0);
        } else if (!joined)
            fj_text(PX, PY, "Jacking in...", 1);
        else if (turn == 0xFF)
            fj_text(PX, PY, "Waiting for the host to start", 1);
        else if (turn == me)
            fj_text(PX, PY, "Waiting for the server", 1);
        else {
            strcpy(line, "Waiting for ");
            strcat(line, who(turn));
            fj_text(PX, PY, line, 1);
        }
    }
    clock_o();
}


static void regions_o(void)
{
    unsigned char i;
    char *q;
    fj_area(0, 6, 80, 52, 0);
    fj_text(16, 56, "Syn-Ack Wire: pick a region (each is one table)", 1);
    if (cfghost[0]) {
        strcpy(line, cfghost);
        q = fj_num(strcat(line, ":") + strlen(line), cfgport);
        strcpy(q, "  (GAMES.CFG)");
        fj_text(24, 80, line, 0);
    } else
        for (i = 0; i < NREG; ++i) {
            fj_text(24, 80 + i * 16, rname[i], 1);
            fj_text(160, 80 + i * 16, rpace[i], 0);
        }
    fj_text(16, 176, "Each turn you run an exploit on a node of the Grid. Spikes that touch become", 0);
    fj_text(16, 192, "a syndicate's hive, and its crypto is dearer the bigger the hive grows. When two", 0);
    fj_text(16, 208, "hives meet, the larger takes over: buy in early, cash out well. Most new yen wins.", 0);
    fj_text(16, 232, "The first to sit down hosts the table and starts the game; bots take the empty", 0);
    fj_text(16, 248, "seats, and play for you when your shot clock runs out.", 0);
    fj_text(16, 400, "Syn-Ack Wire is Michael Sternberg's game, played on its own servers, where", 0);
    fj_text(16, 414, "people on Atari, Apple II, CoCo, MS-DOS and other machines play too.", 0);
}

#pragma code-name ("CODE")
#pragma rodata-name ("RODATA")
#pragma local-strings (off)

static unsigned char bank3;

static void to3(void)
{
    if (!bank3) {
        LoadOverlay(3, 0);
        bank3 = r1L;
    }
    *(volatile unsigned char *)0x00 = bank3;
}

void draw_prompt(void)
{
    to3();
    prompt_o();
    *(volatile unsigned char *)0x00 = appBank;
}

void draw_clock(void)
{
    to3();
    clock_o();
    *(volatile unsigned char *)0x00 = appBank;
}

void draw_regions(void)
{
    to3();
    regions_o();
    *(volatile unsigned char *)0x00 = appBank;
}
