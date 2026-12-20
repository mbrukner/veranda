/* Syn-Ack Wire on Veranda: the Grid, the syndicates, the netrunners and
   the log (sw.h; DECISIONS V1260-V1279). The drawing is in overlay 2,
   called through the wrappers at the end (main RAM), which map its bank
   and map overlay 1 (appBank) again; it reads only main RAM (the table's
   state, the names) and its own overlay (the art: art.txt by mkart.py).

   A node is 24 x 24 pixels (3 x 3 cards), its picture made in a buffer
   and put on the screen in one go (WBitmapUp's raw rows, as Five Card
   Stud's cards): a syndicate's mark on its colour, a spark for a lone
   spike, a dot for an empty node, the exploit's number (1-6) on the
   highlight for a node in our kit. Each node's right and bottom edges
   are its lines of the Grid.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include "../../sysui/sysui.h"
#include "../common/fj.h"
#include "sw.h"

/* the table's state, in main RAM (sw.h) */
unsigned char board[NODES], hsize[NSYN], coins[NSEAT][NSYN], turn = 0xFF, kit[KIT], kind[NSEAT], me = 0xFF, winners;
unsigned int cash[NSEAT];
char seatname[NSEAT][9];
char region[14];
unsigned char pkind, ptime, pn, par[20];
unsigned int pat;
char logl[LOGN][40];
unsigned char logh, dirty, cdirty[14];
static unsigned char cbuf[3 * 24];      /* a node's picture (below $A000: WBitmapUp) */
static char dl[48];

void __fastcall__ cell_dirty(unsigned char n)
{
    if (n < NODES)
        cdirty[n >> 3] |= 1 << (n & 7);
}

void all_dirty(void)
{
    memset(cdirty, 0xFF, sizeof cdirty);
}

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma local-strings (on)          /* (its words in its own overlay: ui_text copies them) */

extern const unsigned int art_mark[8][16];

static void __fastcall__ put16(unsigned char x, unsigned char y, const unsigned int *rows)
{
    unsigned char *p = cbuf + y * 3 + (x >> 3), sh = x & 7, h = 16;
    unsigned long v;
    while (h--) {
        v = (unsigned long)*rows++ << (8 - sh);
        p[0] |= (unsigned char)(v >> 16);
        p[1] |= (unsigned char)(v >> 8);
        if (x < 8)
            p[2] |= (unsigned char)v;
        p += 3;
    }
}

static void __fastcall__ cell_o(unsigned char n)
{
    unsigned char r = n / COLS, c = n % COLS, v = board[n], k, col = PAPER, y;
    unsigned int py = GY + r * CELL;
    memset(cbuf, 0, sizeof cbuf);
    for (y = 0; y < 24; ++y)
        cbuf[y * 3 + 2] |= 0x01;        /* (the right edge) */
    cbuf[23 * 3] = cbuf[23 * 3 + 1] = cbuf[23 * 3 + 2] = 0xFF;
    for (k = 0; k < KIT; ++k)
        if (kit[k] != 0xFF && (kit[k] & 0x7F) == n)
            break;
    if (v >= 2) {
        put16(4, 4, art_mark[v - 2]);
        col = syncol[v - 2];
    } else if (v == 1) {
        put16(4, 4, art_mark[7]);
        col = CHROME;
    } else if (k < KIT) {
        col = kit[k] & 0x80 ? DUSK : SELECT;
        cbuf[2 * 3] |= 0xC0;            /* (a corner mark: drawn in Classic too) */
        cbuf[3 * 3] |= 0x80;
    } else
        cbuf[11 * 3 + 1] |= 0x10;       /* (an empty node: a dot) */
    theme_rect(3 + c * 3, 3, (unsigned char)(py >> 3), 3, theme_none() ? 0 : col);
    WBitmapUp(cbuf, 3 + c * 3, 3, py, 24 | 0x8000);
    if (v == 0 && k < KIT) {
        dl[0] = '1' + k;
        dl[1] = 0;
        ui_text(GX + c * CELL + 8, py + 2, dl, !(kit[k] & 0x80));
    }
}

static void cells_o(void)
{
    unsigned char n;
    for (n = 0; n < NODES; ++n)
        if (cdirty[n >> 3] & (1 << (n & 7)))
            cell_o(n);
    memset(cdirty, 0, sizeof cdirty);
}

static void frame_o(void)
{
    unsigned char i;
    fj_area(1, 6, 39, 3, 0);
    fj_area(0, 6, 3, 30, 0);
    dl[1] = 0;
    for (i = 0; i < COLS; ++i) {
        dl[0] = 'A' + i;
        ui_text(GX + i * CELL + 9, GY - 18, dl, 1);
    }
    for (i = 0; i < ROWS; ++i) {
        dl[0] = '0' + i;
        ui_text(10, GY + i * CELL + 4, dl, 1);
    }
    WFrameRectangle(0xFF, GX - 1, GY - 1, GX + COLS * CELL - 1, GY + ROWS * CELL - 1);
}

static void syn_o(void)
{
    unsigned char i, s, pool, on;
    unsigned int y;
    char *q;
    fj_area(41, 6, 39, 17, 0);
    ui_text(336, 54, "Syndicate", 1);
    ui_text(480, 54, "Nodes", 1);
    ui_text(528, 54, "Price", 1);
    ui_text(584, 54, "Darkpool", 1);
    for (i = 0; i < NSYN; ++i) {
        y = 72 + i * 16;
        on = hsize[i] != 0;
        theme_rect(42, 2, (unsigned char)(y >> 3), 2, theme_none() ? 0 : syncol[i]);
        dl[0] = synletter[i];
        dl[1] = 0;
        ui_text(340, y, dl, 1);
        ui_text(360, y, synname[i], on);
        if (on) {
            fj_num(dl, hsize[i]);
            ui_text(488, y, dl, 0);
            yen(dl, price_of(i));
            ui_text(528, y, dl, 0);
        }
        for (pool = 25, s = 0; s < NSEAT; ++s)
            pool -= coins[s][i];
        q = fj_num(dl, pool);
        strcpy(q, " left");
        ui_text(584, y, dl, 0);
    }
}

static void seats_o(void)
{
    unsigned char i, j;
    unsigned int y;
    fj_area(41, 23, 39, 15, 0);
    ui_text(344, 186, "Netrunner", 1);
    ui_text(416, 186, "New yen", 1);
    dl[1] = 0;
    for (j = 0; j < NSYN; ++j) {
        theme_rect(60 + 2 * j, 2, 23, 2, theme_none() ? 0 : syncol[j]);
        dl[0] = synletter[j];
        ui_text(484 + 16 * j, 186, dl, 1);
    }
    for (i = 0; i < NSEAT; ++i) {
        y = 208 + i * 16;
        if (!kind[i])
            continue;
        if (i == turn)
            theme_rect(42, 38, (unsigned char)(y >> 3), 2, theme_none() ? 0 : YELLOW);
        if (i == turn)
            ui_text(336, y, ">", 1);
        ui_text(344, y, seatname[i], i == me);
        yen(dl, cash[i]);
        ui_text(416, y, dl, 0);
        for (j = 0; j < NSYN; ++j)
            if (coins[i][j]) {
                fj_num(dl, coins[i][j]);
                ui_text(482 + 16 * j, y, dl, i == me);
            }
        ui_text(598, y, i == me ? "you" : kind[i] == 3 ? "bot" : kind[i] == 2 ? "away" : "", 0);
    }
}

static void log_o(void)
{
    unsigned char i;
    fj_area(1, 39, 39, 19, 0);
    for (i = 0; i < LOGN; ++i) {
        strcpy(dl, logl[(logh + i) % LOGN]);
        while (dl[0] && ui_width(dl, 0) > 296)
            dl[strlen(dl) - 1] = 0;
        ui_text(12, 312 + i * 16, dl, 0);
    }
}

#pragma code-name ("CODE")
#pragma rodata-name ("RODATA")
#pragma local-strings (off)

static unsigned char bank2;

static void to2(void)
{
    if (!bank2) {
        LoadOverlay(2, 0);
        bank2 = r1L;
    }
    *(volatile unsigned char *)0x00 = bank2;
}

#define BACK() (*(volatile unsigned char *)0x00 = appBank)

void __fastcall__ draw_cell(unsigned char n)
{
    to2();
    cell_o(n);
    BACK();
}

void draw_cells(void)
{
    to2();
    cells_o();
    BACK();
}

void draw_frame(void)
{
    to2();
    frame_o();
    BACK();
}

void draw_syn(void)
{
    to2();
    syn_o();
    BACK();
}

void draw_seats(void)
{
    to2();
    seats_o();
    BACK();
}

void draw_log(void)
{
    to2();
    log_o();
    BACK();
}
