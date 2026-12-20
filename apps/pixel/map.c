/* Pixel Editor (DECISIONS V800-V806): the tile map, overlay 8.

   The map is VERA's tile map: 2 bytes a cell (byte 0 the tile's bits
   0-7; byte 1 bits 0-1 the tile's bits 8-9, bit 2 flipped across, bit 3
   flipped down, bits 4-7 the palette offset), row by row, 32, 64, 128 or
   256 cells each way, in RAM banks (mbk); the attributes (collision:
   0 empty, 1 solid, 2 ladder, 3 hurt, 4 water, up to 15) a byte a cell
   in theirs. Main RAM keeps only mbuf (a row's cells while drawing).

   The map view (View > Edit the map, M): the edit area shows the map at
   1x or 2x with scroll bars; the tools paint cells (pencil, eraser,
   line, rectangle = select, box = a filled block, fill, eyedropper);
   the preview is the tile set to choose from. Copy (Ctrl C) takes the
   selected block, Paste (Ctrl V) makes it the brush; K keeps a 2 x 2
   block as a metatile, U takes the next metatile as the brush.

   This overlay's code reads other banks only through main.c's routines
   (mxfer, fr_get, bclear) and the kernel's BankCopy, into main RAM.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#include "ui.h"
#pragma rodata-name ("OVL8RO")

#define SBX     216             /* the vertical scroll bar: x 216-219 */
#define HBY     209             /* the horizontal one: y 209-212 */
#define CLIP    0xB000          /* the copied block in cbank: cells, then $B800 its attributes */
#define CLIPA   0xB800
#define MAXB    32              /* a block's cells each way at most */
#define META    0xA200          /* the metatiles in sbank: 8 bytes each, 32 at most */
#define ANAMES  0xA100          /* the attributes' names in sbank: 12 bytes each */
#define SEEDS   1200

extern unsigned char nmeta;
void __fastcall__ part_row(unsigned char k, unsigned char y, unsigned char *to);
unsigned char __fastcall__ nearest(unsigned int c);
void __fastcall__ vxy(unsigned int x, unsigned char y);
void edit_out(void);
void __fastcall__ go_frame(unsigned char k);
void __fastcall__ select_tool(unsigned char t);
void preview_out(void);
void screen_out(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
void status(void);
extern int sx_, sy_;

#pragma bss-name (push, "OVL8BSS")
static unsigned char cwp, chp, ncx, ncy;        /* a cell on the screen; the cells shown */
static unsigned char kind;                      /* the drag: a tool, or PAN */
static unsigned char cx0, cy0, cx1, cy1;        /* the drag's first and last cell */
static unsigned int pmx, pmy;                   /* (the pan's pointer) */
static unsigned char band_on;
static unsigned char ta, tb;
/* (V841) a row of the map's cells kinds: mk0/mk1 each kind's bytes (nk of
   them), midx each cell's kind, mkoff a kind's pixels in mcpix (kind *
   cwp: a screen row of all ncx cells is ES = 192 bytes at most); mbuilt
   the screen row a kind's pixels in mcpix are for */
unsigned char mk0[24], mk1[24], midx[24], mkoff[24], mbuilt[24], mcpix[ES], nk;
unsigned char mkb[24];                  /* a kind's tile: its bank (0: not in the set), its address */
unsigned int mka[24];
unsigned char mc0, mc1, mcw;            /* (mrow_out: the cells c0..c1, cwp) */
unsigned char mgr, mtop, mat;           /* the grid on; this screen row its line; attributes in the row */
static unsigned char ly, lr, ldy, lc0, lc1;     /* (V841: the last row's, for map_row's divisions once) */
static unsigned int lhl, lhr;
#pragma bss-name (pop)
/* (main RAM: map2.c's too) the selection; the copied block, it has attributes; the metatile */
unsigned char sel, sx0, sy0, sx1, sy1, cbw, cbh, batt, cmeta;
#define PAN 0xFF

#pragma bss-name (push, "OVL8BSS")
static unsigned char gw, gh, gz;                /* (V841: geo's divisions once, not each row) */
static unsigned int tk[2][3];                   /* (thumb's inputs, its results) */
static unsigned char tt[2][2];
#pragma bss-name (pop)
static void geo(void)
{
    if (fw != gw || fh != gh || mz != gz) {
        gw = fw;
        gh = fh;
        gz = mz;
        cwp = fw * mz;
        chp = fh * mz;
        ncx = ES / cwp;
        ncy = ES / chp;
    }
    if (mox > MW - ncx)
        mox = MW - ncx;
    if (moy > MH - ncy)
        moy = MH - ncy;
}

/*---------------------------------------------------------------
  the map's memory
 ---------------------------------------------------------------*/
/*---------------------------------------------------------------
  cells
 ---------------------------------------------------------------*/
static unsigned char *__fastcall__ getcell(unsigned char x, unsigned char y)
{
    mxfer(0, y, x * 2, mbuf + 92, 2, 0);
    mxfer(1, y, x, mbuf + 94, 1, 0);
    return mbuf + 92;
}

/* the cells x0..x1, y0..y1 drawn again where they are shown */
static void __fastcall__ cells_shown(unsigned char x0, unsigned char y0, unsigned char x1, unsigned char y1)
{
    if (x1 < mox || y1 < moy || x0 >= mox + ncx || y0 >= moy + ncy)
        return;
    if (x0 < mox) x0 = mox;
    if (y0 < moy) y0 = moy;
    if (x1 >= mox + ncx) x1 = mox + ncx - 1;
    if (y1 >= moy + ncy) y1 = moy + ncy - 1;
    screen_out(EX + (x0 - mox) * cwp, EY + (y0 - moy) * chp, EX + (x1 - mox + 1) * cwp - 1,
               EY + (y1 - moy + 1) * chp - 1);
}

/* the brush (a tile, or the block) at cell x, y; erase: 0 */
static void __fastcall__ paint(unsigned char x, unsigned char y, unsigned char erase)
{
    unsigned char r, w, h;
    if (brw && !erase && kind == T_PENCIL) {
        w = brw;
        h = brh;
        if (x + w > MW)
            w = MW - x;
        if (y + h > MH)
            h = MH - y;
        for (r = 0; r < h; ++r) {
            if (!apaint) {
                BankCopy((void *)(CLIP + r * brw * 2), mbuf, w * 2, cbank, 0);
                mxfer(0, y + r, x * 2, mbuf, w * 2, 1);
            }
            if (batt || apaint) {
                BankCopy((void *)(CLIPA + r * brw), mbuf, w, cbank, 0);
                mxfer(1, y + r, x, mbuf, w, 1);
            }
        }
        cells_shown(x, y, x + w - 1, y + h - 1);
        return;
    }
    if (apaint) {
        mbuf[94] = erase ? 0 : aval;
        mxfer(1, y, x, mbuf + 94, 1, 1);
    } else {
        mbuf[92] = erase ? 0 : cur;
        mbuf[93] = erase ? 0 : (prow << 4) | bflip;
        mxfer(0, y, x * 2, mbuf + 92, 2, 1);
    }
    cells_shown(x, y, x, y);
}

/* cells along the line (main.c's line_to, on cells) */
static void __fastcall__ cell_line(int x0, int y0, int x1, int y1, unsigned char erase)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    signed char sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int e = dx + dy, e2;
    for (;;) {
        paint(x0, y0, erase);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * e;
        if (e2 >= dy) {
            e += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            e += dx;
            y0 += sy;
        }
    }
}

/* a filled block of the brush's tile (or attribute) */
static void __fastcall__ cell_box(unsigned char x0, unsigned char y0, unsigned char x1, unsigned char y1)
{
    unsigned char x, y, n = x1 - x0 + 1;
    fr_store(cur);                              /* (pix: the row; the tile given back after) */
    for (x = 0; x < n; ++x) {
        if (apaint)
            pix[x] = aval;
        else {
            pix[2 * x] = cur;
            pix[2 * x + 1] = (prow << 4) | bflip;
        }
    }
    for (y = y0; ; ++y) {
        if (apaint)
            mxfer(1, y, x0, pix, n, 1);
        else
            mxfer(0, y, x0 * 2, pix, n * 2, 1);
        if (y == y1)
            break;
    }
    fr_load(cur);
    cells_shown(x0, y0, x1, y1);
}

/*---------------------------------------------------------------
  the pointer
 ---------------------------------------------------------------*/
/* the cell at the pointer (hx, hy): 1 if on the map */
static unsigned char __fastcall__ at_cell(unsigned char *x, unsigned char *y)
{
    unsigned int c, r;
    if (hx < EX || hx >= EX + ncx * cwp || hy < EY || hy >= EY + ncy * chp)
        return 0;
    c = mox + (hx - EX) / cwp;
    r = moy + (hy - EY) / chp;
    if (c >= MW || r >= MH)
        return 0;
    *x = c;
    *y = r;
    return 1;
}

static void __fastcall__ band(unsigned char on)
{
    int ax, ay, bx, by, t;
    if (on == band_on)
        return;
    band_on = on;
    ax = EX + (cx0 - mox) * cwp;
    ay = EY + (cy0 - moy) * chp;
    bx = EX + (cx1 - mox) * cwp;
    by = EY + (cy1 - moy) * chp;
    dispBufferOn = ST_WR_FORE;
    if (kind == T_LINE) {
        WDrawLine(on ? DRAW_INK : DRAW_ERASE, ax + cwp / 2, ay + chp / 2, bx + cwp / 2, by + chp / 2);
        return;
    }
    if (ax > bx) { t = ax; ax = bx; bx = t; }
    if (ay > by) { t = ay; ay = by; by = t; }
    WFrameRectangle(on ? 0xFF : 0x00, ax, ay, bx + cwp - 1, by + chp - 1);
}

static void __fastcall__ scroll_to(int x, int y)
{
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > (int)(MW - ncx)) x = MW - ncx;
    if (y > (int)(MH - ncy)) y = MH - ncy;
    if (x == mox && y == moy)
        return;
    mox = x;
    moy = y;
    edit_out();
}

unsigned char m_poll(void)
{
    unsigned char x, y, in;
    int d, e;
    geo();
    in = at_cell(&x, &y);
    SetPointer(in ? PTR_CROSS : PTR_ARROW);
    if (in && (x != sx_ || y != sy_)) {
        sx_ = x;
        sy_ = y;
        status();
    }
    if (!dragging)
        return 0;
    if (kind == PAN) {
        d = ((int)pmx - (int)hx) / (int)cwp;
        e = ((int)pmy - (int)hy) / (int)chp;
        if (d || e) {
            scroll_to(mox + d, moy + e);
            pmx -= d * cwp;
            pmy -= e * chp;
        }
        return 0;
    }
    if (!in || (x == cx1 && y == cy1))
        return 0;
    if (kind == T_PENCIL || kind == T_ERASER) {
        if (brw && kind == T_PENCIL)
            paint(x, y, 0);
        else
            cell_line(cx1, cy1, x, y, kind == T_ERASER);
        cx1 = x;
        cy1 = y;
        return 0;
    }
    band(0);
    cx1 = x;
    cy1 = y;
    band(1);
    return 0;
}

static void finish(void)
{
    unsigned char l = cx0, t = cy0, r = cx1, b = cy1, k;
    dragging = 0;
    band(0);
    if (kind == PAN || kind == T_PENCIL || kind == T_ERASER) {
        olog("PIXEL MAP STROKE");
        return;
    }
    if (l > r) { k = l; l = r; r = k; }
    if (t > b) { k = t; t = b; b = k; }
    if (kind == T_LINE)
        cell_line(cx0, cy0, cx1, cy1, 0);
    else if (kind == T_BOX)
        cell_box(l, t, r, b);
    else {                                      /* the rectangle: a selection */
        if (sel)
            cells_shown(sx0, sy0, sx1, sy1);
        sel = 1;
        sx0 = l; sy0 = t; sx1 = r; sy1 = b;
        cells_shown(l, t, r, b);
        olog("PIXEL MAP SELECTED");
        return;
    }
    changed();
    olog("PIXEL MAP DRAWN");
}

unsigned char m_press(void)
{
    unsigned char x, y, *e;
    if (ga & 0x80) {
        if (dragging) {
            m_poll();
            finish();
        }
        return 0;
    }
    geo();
    if (hx >= SBX && hx < SBX + 4 && hy >= EY && hy < EY + ES) {
        scroll_to(mox, (int)((unsigned long)(hy - EY) * MH / ES) - ncy / 2);
        status();
        return 0;
    }
    if (hy >= HBY && hy < HBY + 5 && hx >= EX && hx < EX + ES) {
        scroll_to((int)((unsigned long)(hx - EX) * MW / ES) - ncx / 2, moy);
        status();
        return 0;
    }
    if (!at_cell(&x, &y))
        return 0;
    cx0 = cx1 = x;
    cy0 = cy1 = y;
    if (keyMods & 1) {                          /* Shift + drag: the view moves */
        kind = PAN;
        pmx = hx;
        pmy = hy;
        dragging = 1;
        return 0;
    }
    kind = tool;
    switch (tool) {
    case T_PICK:
        e = getcell(x, y);
        if (apaint)
            aval = e[2];
        else {
            brw = 0;
            bflip = e[1] & 12;
            if (prow != e[1] >> 4) {
                prow = e[1] >> 4;
                redraw_side();
            }
            if (e[0] < nfr && !(e[1] & 3))
                go_frame(e[0]);
        }
        palette_area();
        status();
        olog("PIXEL MAP PICKED");
        return 0;
    case T_FILL:
        ga = x;
        gb = y;
        ovc(ov12, m2_fill);
        changed();
        olog("PIXEL MAP FILLED");
        return 0;
    case T_PENCIL:
    case T_ERASER:
        paint(x, y, tool == T_ERASER);
        changed();
        break;
    default:
        band(1);
        break;
    }
    dragging = 1;
    return 0;
}

/*---------------------------------------------------------------
  the screen: the map's rows (the row hook), the scroll bars
 ---------------------------------------------------------------*/
/* a scroll bar's thumb: ta..tb of ES */
static void __fastcall__ thumb(unsigned char w, unsigned int first, unsigned char shown, unsigned int all)
{
    unsigned int *m = tk[w];
    if (m[0] != first || m[1] != shown || m[2] != all) {        /* (V841: once, not each row) */
        m[0] = first;
        m[1] = shown;
        m[2] = all;
        tt[w][0] = first * ES / all;           /* (all <= 256: 16 bits enough) */
        tt[w][1] = tt[w][0] + (shown * ES + all - 1) / all;
    }
    ta = tt[w][0];
    tb = tt[w][1];
}

void __fastcall__ mrow_out(unsigned char *o);  /* (mrow.s) */

/* (static locals in the overlay's BSS: cc65's stack locals made a row
   about 46000 cycles, the map view's screen 2 seconds) */
#pragma static-locals (push, on)
#pragma bss-name (push, "OVL8BSS")
/* (V841) kind k's pixels for tile row ty into mcpix (vout.s kpx reads
   the tile's row in its bank) */
static void __fastcall__ kind_px(unsigned char k, unsigned char ty, unsigned char y)
{
    unsigned char e1 = mk1[k], *q = mcpix + mkoff[k];
    mbuilt[k] = y;
    if (!mkb[k]) {
        memset(q, C_GRID, cwp);                 /* a tile the set has not */
        return;
    }
    kq_bank = mkb[k];
    kq_src = mka[k] + (e1 & 8 ? fh - 1 - ty : ty) * fw;
    kq_flip = e1 & 4 ? fw - 1 : 0;
    kq_pr = e1 & 0xF0;
    kq_fw = fw;
    kq_z = mz;
    kq_bg = 0;
    kpx(q);
    if (mgr) {                                  /* the grid: the cell's last column (row) */
        q[cwp - 1] = C_GRID;
        if (mtop)
            memset(q, C_GRID, cwp);
    }
}

/* (V841) a screen row of the map: each kind of cell in the row made once
   (the cells' kinds found when the row of cells is read), the cells copied
   from them in mrow.s; the attributes, the grid and the selection over
   them only when shown. Before: a 4-cell cache searched and memcpy for
   each cell, about 28,000 cycles a row, 10 M the map view's screen */
static void __fastcall__ map_row(unsigned char y)
{
    unsigned char d, r, ty, dy, c, c0, c1, i, e0, e1, v, *o, a, k, sx, gr, sr, sc, top;
    unsigned int cy, u;
    if (erow != 0xFF && y == ly + 1) {          /* (V841: the row after the last one) */
        r = lr;
        dy = ldy + 1;
        if (dy == chp) {
            dy = 0;
            ++r;
        }
    } else {
        d = y - EY;
        r = d / chp;
        dy = d - r * chp;
    }
    ly = y;
    lr = r;
    ldy = dy;
    ty = mz == 2 ? dy >> 1 : dy;
    cy = moy + r;
    if (erow == 0xFF || hl != lhl || hr != lhr) {
        lhl = hl;
        lhr = hr;
        lc0 = hl <= EX ? 0 : (hl - EX) / cwp;
        lc1 = hr >= EX + ES - 1 ? ncx - 1 : (hr - EX) / cwp;
        if (lc1 >= ncx)
            lc1 = ncx - 1;
    }
    c0 = lc0;
    c1 = lc1;
    gr = grid && mz == 2;
    top = gr && dy == chp - 1;
    if (gr != mgr || top != mtop) {             /* (the kinds made again with the grid) */
        mgr = gr;
        mtop = top;
        for (k = 0; k < nk; ++k)
            mbuilt[k] = 0xFF;
    }
    if (erow != r) {
        erow = r;
        mxfer(0, cy, mox * 2, mbuf, ncx * 2, 0);
        mxfer(1, cy, mox, mbuf + 48, ncx, 0);
        for (c = 0, mat = 0; c < ncx; ++c)      /* (any attribute in the row) */
            mat |= mbuf[48 + c];
        nk = 0;
        for (c = 0; c < ncx; ++c) {             /* the row's kinds of cells */
            e0 = mbuf[2 * c];
            e1 = mbuf[2 * c + 1];
            for (k = 0; k < nk; ++k)
                if (mk0[k] == e0 && mk1[k] == e1)
                    break;
            if (k == nk) {
                mk0[k] = e0;
                mk1[k] = e1;
                mkb[k] = 0;
                if (!(e1 & 3) && e0 < nfr) {    /* (main.c's slot(), without the bank mapped) */
                    if (fsz < 256) {
                        u = e0 * fsz;
                        mkb[k] = fbank + (unsigned char)(u >> 13);
                        mka[k] = 0xA000 + (u & 0x1FFF);
                    } else {
                        u = e0 * (fsz >> 8);
                        mkb[k] = fbank + (unsigned char)(u >> 5);
                        mka[k] = 0xA000 + ((u & 31) << 8);
                    }
                }
                ++nk;
            }
            midx[c] = k;
        }
        for (k = 0, v = 0; k < nk; ++k, v += cwp) {
            mbuilt[k] = 0xFF;
            mkoff[k] = v;
        }
    }
    if (c0 == 0 && c1 == ncx - 1) {             /* the kinds this row needs, made */
        for (k = 0; k < nk; ++k)
            kind_px(k, ty, y);
    } else
        for (c = c0; c <= c1; ++c) {
            k = midx[c];
            if (mbuilt[k] != y)
                kind_px(k, ty, y);
        }
    o = rowbuf + EX + c0 * cwp;
    mc0 = c0;
    mc1 = c1;
    mcw = cwp;
    mrow_out(o);
    sr = sel && cy >= sy0 && cy <= sy1;         /* the selection's row */
    if (!((ashow && mat) || sr))                /* (the grid is in the kinds' pixels) */
        return;
    sc = ((y >> 1) & 1) ? C_WHITE : C_DARK;
    sx = c0 * cwp;
    for (c = c0; c <= c1; ++c, o += cwp, sx += cwp) {
        a = mbuf[48 + c];
        if (ashow && a) {                       /* the attribute: every other pixel its colour */
            v = acol[a & 15];
            for (i = (y ^ sx) & 1; i < cwp; i += 2)
                o[i] = v;
            if (gr) {                           /* (the grid over it again) */
                o[cwp - 1] = C_GRID;
                if (top)
                    memset(o, C_GRID, cwp);
            }
        }
        if (sr && mox + c >= sx0 && mox + c <= sx1) {
            if (mox + c == sx0)
                o[0] = sc;
            if (mox + c == sx1)
                o[cwp - 1] = sc;
            if ((cy == sy0 && dy == 0) || (cy == sy1 && dy == chp - 1))
                for (i = 0; i < cwp; ++i)
                    o[i] = ((sx + i) >> 1) & 1 ? C_WHITE : C_DARK;
        }
    }
}
#pragma bss-name (pop)
#pragma static-locals (pop)

unsigned char m_hook(void)
{
    unsigned char y = hy;
    geo();
    if (y < EY || y >= EY + ES) {
        if (hl < EX + ES && hr >= EX) {
            memset(rowbuf + EX, C_BG, ES);
            if (y >= HBY && y < HBY + 4) {
                thumb(0, mox, ncx, MW);
                memset(rowbuf + EX, C_LIGHT, ES);
                memset(rowbuf + EX + ta, C_DARK, tb - ta);
            }
        }
        return 0;
    }
    if (hl < EX + ES && hr >= EX)
        map_row(y);
    if (hr >= SBX) {
        thumb(1, moy, ncy, MH);
        y -= EY;
        rowbuf[SBX] = rowbuf[SBX + 1] = rowbuf[SBX + 2] = rowbuf[SBX + 3] = y >= ta && y < tb ? C_DARK : C_LIGHT;
    }
    return 0;
}

/*---------------------------------------------------------------
  the map's commands (ga)
 ---------------------------------------------------------------*/
unsigned char m_cmd(void)
{
    switch (ga) {
    default:                            /* (map2.c's) */
        return ovc(ov12, m2_cmd);
    case MC_ENTER:
        erow = 0xFF;
        gw = 0;                                 /* (the overlay's BSS is not cleared) */
        memset(tk, 0xFF, sizeof tk);
        sel = 0;
        geo();
        break;
    case MC_SCROLL:
        geo();
        scroll_to(mox + (signed char)gb * (ncx / 2), moy + (signed char)gc * (ncy / 2));
        status();
        break;
    case MC_ZOOM:
        mz = (signed char)gb > 0 ? 2 : 1;
        geo();
        edit_out();
        status();
        break;
    case MC_FLIP:
        bflip ^= gb;
        brw = 0;
        status();
        olog("PIXEL BRUSH FLIPPED");
        break;
    }
    return 0;
}
