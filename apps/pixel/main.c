/* Pixel Editor: icons, sprites and tiles for developers (DECISIONS
   V740-V749). The resident part: the screen, the tools, the menus, the
   frames, undo. pixel.h says how it is laid out.

   The screen (320 x 240, the canvas): the menu bar at y 0-13; the tools
   down the left (x 0-22); the frame zoomed at x 24-215, y 16-207; on the
   right the preview (64 x 64, actual size; the tile map; the three icons),
   the palette and the colour's red, green and blue; two status lines at
   the bottom.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrcanvas.h>
#include <vrchoose.h>
#include <vrsave.h>
#include <vrpath.h>
#include <vrwin.h>
#include <theme.h>
#include "pixel.h"
#include "ui.h"
#include "glyphs.h"

unsigned char mode = M_ICON, bpp = 4, fw = 32, fh = 32, nfr = 3, cur, prow, col = 1;
unsigned int fsz = 1024;
unsigned int pal[256];
unsigned char pix[MAXPIX];
unsigned char fbank, cbank, sbank;
unsigned char hdr2;
unsigned char mbk[24];
unsigned char frbanks = FRBANKS, mwl = 5, mhl = 5, mview, mz = 1, mox, moy, bflip, apaint, ashow = 1, aval = 1;
unsigned char brw, brh, dbase;
unsigned char mbuf[96];
unsigned char acol[16];                 /* the attributes' colours (map.c: the nearest entries) */
struct anim anims[NANIM];
unsigned char nanim, canim, adir;
unsigned char hbx, hby, hbw, hbh, hbdraw, onion;
unsigned char hookb, hy;
ofn hookfn;
unsigned int hx, hl, hr;
unsigned char monoset;
unsigned char iobuf[256];
char docname[64], namebuf[64];
char line[96];

/* the icons' palette row (tools/mkicons3.py PAL) */
const unsigned int icopal[15] = { 0xFFF, 0xDDE, 0x99A, 0x556, 0x9DF, 0x48D, 0x237, 0xFE5, 0xFA3, 0xA52, 0xE44,
                                  0x9E6, 0x3A5, 0xC9F, 0x73C };
#define ICO_INK 0x223           /* the ink (Look 3's light paper's) */

/* the sprite's and the tiles' formats kept while the other mode is used */
unsigned char sp_w = 16, sp_h = 16, sp_b = 4, ti_w = 8, ti_h = 8, ti_b = 4;

unsigned char ovbank, ov2, ov3, ov4, ov5, ov7, ov8, ov9, ov10, ov11, ov12;
unsigned char nmeta;
unsigned char ga, gb, gc;
#define OV(b, call) do { unsigned char _b = RAMBANK; RAMBANK = (b); call; RAMBANK = _b; } while (0)

#ifdef PX_TEST
void px_test_start(void);
#endif


/* a routine of an overlay (its bank mapped while it runs) */
unsigned char __fastcall__ ovc(unsigned char bank, ofn f)
{
    unsigned char e, k = RAMBANK;
    RAMBANK = bank;
    e = f();
    RAMBANK = k;
    return e;
}

/* a menu's action (cmd.c, overlay 7) */
void __fastcall__ cmd(unsigned char k)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov7;
    c_run(k);
    RAMBANK = b;
}

void status(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov7;
    u_status();
    RAMBANK = b;
}

/*---------------------------------------------------------------
  VRAM
 ---------------------------------------------------------------*/
#define VADDR_L (*(volatile unsigned char *)0x9F20)
#define VADDR_M (*(volatile unsigned char *)0x9F21)
#define VADDR_H (*(volatile unsigned char *)0x9F22)
#define VDATA0  (*(volatile unsigned char *)0x9F23)
#define VCTRL   (*(volatile unsigned char *)0x9F25)

/* VERA's port 0 at the canvas pixel (x, y), increment 1 (vout.s) */
void __fastcall__ vxy(unsigned int x, unsigned char y);
/* the edit area's cells: n of src to out, each ccw bytes of its colour
   (see-through 0: the checker by cpar), then the grid's byte if cgon */
extern unsigned char ccw, cgon, cpar;
void __fastcall__ cells(unsigned char *out, const unsigned char *src, unsigned char n);
/* n values of src to out through disp (0: the paper) */
void __fastcall__ xlat(unsigned char *out, const unsigned char *src, unsigned char n);

extern unsigned int vn;
void __fastcall__ vput(const unsigned char *p);         /* vn bytes to VDATA0 (vout.s) */
void __fastcall__ vfill(unsigned char c);               /* vn bytes of c */

/*---------------------------------------------------------------
  the layout and the chrome's palette entries
 ---------------------------------------------------------------*/

unsigned char tool;

unsigned char disp[256];         /* a value's palette entry on the screen (0: see-through) */
unsigned char seethru = 1, grid = 1;
unsigned char z = 6, ox, oy;     /* the zoom, the view's first column and row */
unsigned char nvx, nvy;          /* the columns and rows shown */
unsigned int gx, gy, gx2, gy2;   /* the frame on the screen */
unsigned char pvf;               /* the frame the preview shows (animation) */
unsigned char playing, speed = 8;
unsigned char rowbuf[320];

/*---------------------------------------------------------------
  frames in their banks
 ---------------------------------------------------------------*/
unsigned char __fastcall__ part_w(unsigned char k)
{
    if (mode != M_ICON)
        return fw;
    return k == P_LARGE ? 32 : k == P_SMALL ? 16 : 24;
}

unsigned char __fastcall__ part_h(unsigned char k)
{
    if (mode != M_ICON)
        return fh;
    return k == P_LARGE ? 32 : k == P_SMALL ? 16 : 21;
}

/* n bytes at a (frame bank space) to or from p: a slot never crosses a
   bank (fsz is a power of two, 8192 at most) */
unsigned char *__fastcall__ slot(unsigned char k)
{
    unsigned int u;
    if (fsz < 256) {                    /* (k * fsz < 32 K) */
        u = k * fsz;
        RAMBANK = fbank + (unsigned char)(u >> 13);
        return (unsigned char *)0xA000 + (u & 0x1FFF);
    }
    u = k * (fsz >> 8);                 /* pages */
    RAMBANK = fbank + (unsigned char)(u >> 5);
    return (unsigned char *)0xA000 + ((u & 31) << 8);
}

void __fastcall__ bmove(unsigned char k, unsigned int off, unsigned char *p, unsigned int n, unsigned char to)
{
    unsigned char keep = RAMBANK;
    unsigned char *q = slot(k) + off;
    if (to)
        memcpy(q, p, n);
    else
        memcpy(p, q, n);
    RAMBANK = keep;
}

void __fastcall__ fr_get(unsigned char k, unsigned int off, unsigned char *to, unsigned int n)
{
    bmove(k, off, to, n, 0);
}

void __fastcall__ fr_put(unsigned char k, unsigned int off, const unsigned char *from, unsigned int n)
{
    bmove(k, off, (unsigned char *)from, n, 1);
}

void __fastcall__ fr_load(unsigned char k)
{
    fr_get(k, 0, pix, part_w(k) * part_h(k));
}

void __fastcall__ fr_store(unsigned char k)
{
    fr_put(k, 0, pix, part_w(k) * part_h(k));
}

void __fastcall__ fr_clear(unsigned char k)
{
    unsigned char keep = RAMBANK;
    memset(slot(k), 0, fsz);
    RAMBANK = keep;
}

/* the map's (att 0) or the attributes' row y: n bytes from off to p
   (to 0) or from p; a row never crosses a bank (512 bytes at most) */
void __fastcall__ mxfer(unsigned char att, unsigned char y, unsigned int off, unsigned char *p, unsigned int n, unsigned char to)
{
    unsigned char keep = RAMBANK, sh = mwl + 1 - att;
    unsigned char *q = (unsigned char *)0xA000 + (((unsigned int)y << sh) & 0x1FFF) + off;
    RAMBANK = mbk[(att ? 16 : 0) + (y >> (13 - sh))];
    if (to)
        memcpy(q, p, n);
    else
        memcpy(p, q, n);
    RAMBANK = keep;
}

void __fastcall__ bclear(unsigned char b, unsigned char n)
{
    unsigned char keep = RAMBANK;
    while (n--) {
        RAMBANK = b++;
        memset((void *)0xA000, 0, 8192);
    }
    RAMBANK = keep;
}

/* fw pixels of src as VERA's bytes (bpp bits a pixel, the left one high) */
void __fastcall__ pack_row(const unsigned char *src, unsigned char *out)
{
    unsigned char x, acc = 0, bits = 0, m = bpp == 8 ? 0xFF : (1 << bpp) - 1;
    for (x = 0; x < fw; ++x) {
        acc = (acc << bpp) | (src[x] & m);
        bits += bpp;
        if (bits == 8) {
            *out++ = acc;
            acc = bits = 0;
        }
    }
}

unsigned int maxframes(void)
{
    unsigned int n = (unsigned int)((frbanks * 8192UL) / fsz);
    return n > 255 ? 255 : n;
}

/*---------------------------------------------------------------
  undo and redo: whole frames, in banks of their own (UNDO_N levels at
  most, as many as 4 banks hold)
 ---------------------------------------------------------------*/
unsigned char ubank, rbank;
unsigned char ufr[UNDO_N], rfr[UNDO_N];
unsigned char uhead, ucount, rcount, ulevels;

void __fastcall__ umove(unsigned char bank, unsigned char i, unsigned char to)
{
    unsigned char keep = RAMBANK;
    unsigned long a = (unsigned long)i * fsz;
    unsigned char *q = (unsigned char *)0xA000 + ((unsigned int)a & 0x1FFF);
    unsigned int n = part_w(cur) * part_h(cur);
    RAMBANK = bank + (unsigned char)(a >> 13);
    if (to)
        memcpy(q, pix, n);
    else
        memcpy(pix, q, n);
    RAMBANK = keep;
}

void undo_clear(void)
{
    uhead = ucount = rcount = 0;
    ulevels = (unsigned char)((4 * 8192UL) / fsz);
    if (ulevels > UNDO_N)
        ulevels = UNDO_N;
}

void undo_push(void)
{
    umove(ubank, uhead, 1);
    ufr[uhead] = cur;
    if (++uhead == ulevels)
        uhead = 0;
    if (ucount < ulevels)
        ++ucount;
    rcount = 0;
}

void show_all(void);



/*---------------------------------------------------------------
  the palette on the screen
 ---------------------------------------------------------------*/
unsigned int __fastcall__ dist(unsigned int a, unsigned int b)
{
    signed char r = (signed char)((a >> 8) & 15) - (signed char)((b >> 8) & 15);
    signed char g = (signed char)((a >> 4) & 15) - (signed char)((b >> 4) & 15);
    signed char l = (signed char)(a & 15) - (signed char)(b & 15);
    return r * r + g * g + l * l;
}

/* the entry nearest colour c among those the screen shows exactly (8 bpp) */
unsigned char __fastcall__ nearest(unsigned int c)
{
    unsigned int d, best = 0xFFFF;
    unsigned char i = 2, k = 2;
    do {
        if (i < 17 || i > 20) {
            d = dist(c, pal[i]);
            if (d < best) {
                best = d;
                k = i;
            }
        }
    } while (++i);
    return k;
}

void palette_out(void)
{
    static unsigned int row[17];
    unsigned char i;
    unsigned char full = mode != M_ICON && (bpp == 8 || mview);
    dbase = mview && bpp < 8 ? prow << 4 : 0;
    if (!full)
        theme_palette();                /* (entries 2-15 back after 8 bpp) */
    if (mode == M_ICON) {
        memcpy(row, icopal, sizeof icopal);
        row[15] = ICO_INK;
        vr_canvas_palette(row, 33, 16);
        disp[0] = 32;
        for (i = 1; i <= IKC; ++i)
            disp[i] = 32 + i;
        row[0] = theme_colour(0, theme.dark);
        vr_canvas_palette(row, 32, 1);
    } else if (!full) {
        vr_canvas_palette(pal + prow * 16, 32, 16);
        for (i = 0; i < 16; ++i)
            disp[i] = 32 + i;
    } else {
        vr_canvas_palette(pal + 2, 2, 254);
        i = 0;
        do
            disp[i] = i;
        while (++i);
        disp[0] = nearest(pal[0]);
        disp[1] = nearest(pal[1]);
        for (i = 17; i <= 20; ++i)
            disp[i] = nearest(pal[i]);
    }
    if (mview) {
        i = ga;
        ga = MC_ACOL;
        ovc(ov12, m2_cmd);              /* (the attributes' colours) */
        ga = i;
    }
}

/* a value's screen entry in the frame (0: see-through, the checker) */
#define SHOWN(v) ((v) == 0 && seethru ? 0 : disp[v])

/*---------------------------------------------------------------
  the screen's rows: the tools, the frame, the right panel
 ---------------------------------------------------------------*/
unsigned char colours(void)
{
    return apaint && mview ? 16 : mode == M_ICON ? IKC + 1 : bpp == 8 ? 0 : 1 << bpp;     /* (0: 256) */
}

void tool_row(unsigned int y)
{
    unsigned char t, k, b0, b1, fg, bg, *o = rowbuf;
    memset(rowbuf, C_BG, EX);
    if (y >= TY && y < TY + TOOLS * TH) {
        k = y - TY;                     /* (V841: 8 bits, no division) */
        for (t = 0; k >= TH; k -= TH)
            ++t;
        if (k >= TH - 1)
            return;
        fg = t == tool ? C_WHITE : C_DARK;
        bg = t == tool ? C_DARK : C_LIGHT;
        memset(o + 1, bg, 21);
        if (k == 0 || k == TH - 2) {
            o[1] = o[21] = C_BG;
            return;
        }
        if (k > 0 && k <= 16) {
            b0 = glyphs[t * 32 + (k - 1) * 2];
            b1 = glyphs[t * 32 + (k - 1) * 2 + 1];
            o += 4;
            for (k = 0x80; k; k >>= 1, ++o) {
                if (b0 & k)
                    *o = fg;
                if (b1 & k)
                    o[8] = fg;
            }
        }
        return;
    }
    if (y >= WELLY && y < WELLY + 20) {
        k = y - WELLY;
        if (k == 0 || k == 19) {
            memset(o + 2, C_DARK, 20);
            return;
        }
        o[2] = o[21] = C_DARK;
        t = apaint && mview ? acol[aval] : SHOWN((unsigned char)(dbase + col));
        if (t)
            memset(o + 3, t, 18);
        else
            for (b0 = 3; b0 < 21; ++b0)
                o[b0] = ((b0 >> 2) ^ (k >> 2)) & 1 ? C_CK1 : C_CK2;
    }
}

/* the frame's row y (screen), x l .. r inside the edit area (erow: the
   frame row whose bytes rowbuf holds there, from the screen row before;
   screen_out starts with none) */
unsigned char erow = 0xFF;

void edit_row(unsigned int y, unsigned int l, unsigned int r)
{
    unsigned char iy;
    unsigned int d;
    (void)l;
    (void)r;
    if (y < gy || y >= gy2) {
        if (erow != 0xFE)
            memset(rowbuf + EX, C_BG, ES);
        erow = 0xFE;
        return;
    }
    cgon = grid && z >= 4;
    d = y - gy;
    iy = d / z + oy;
    if (cgon && d % z == z - 1) {
        if (erow != 0xFD) {
            memset(rowbuf + EX, C_BG, ES);
            memset(rowbuf + gx, C_GRID, gx2 - gx);
        }
        erow = 0xFD;
        return;
    }
    if (iy == erow)
        return;
    erow = iy;
    memset(rowbuf + EX, C_BG, ES);
    ccw = z - cgon;
    cpar = (ox ^ iy) & 1;
    cells(rowbuf + gx, pix + iy * fw + ox, nvx);
}

/* the preview's row py (0-63) into pv[64] */
unsigned char pv[64], ptmp[64];

void __fastcall__ part_row(unsigned char k, unsigned char y, unsigned char *to)
{
    if (k == cur)
        memcpy(to, pix + y * part_w(k), part_w(k));
    else
        fr_get(k, y * part_w(k), to, part_w(k));
}

void __fastcall__ pv_put(unsigned char x, const unsigned char *src, unsigned char n)
{
    xlat(pv + x, src, n);
}

void __fastcall__ preview_row(unsigned char py)
{
    unsigned char x0, y0;
    memset(pv, C_BG, 64);
    if (mode == M_ICON) {
        if (py < 32) {
            part_row(P_LARGE, py, ptmp);
            pv_put(0, ptmp, 32);
        }
        if (py < 16) {
            part_row(P_SMALL, py, ptmp);
            pv_put(40, ptmp, 16);
        } else if (py >= 20 && py < 41) {
            part_row(P_MONO, py - 20, ptmp);
            pv_put(38, ptmp, 24);
        }
        return;
    }
    if (mode == M_SPRITE) {
        x0 = (64 - fw) / 2;
        y0 = (64 - fh) / 2;
        if (py < y0 || py >= y0 + fh)
            return;
        part_row(pvf, py - y0, ptmp);
        pv_put(x0, ptmp, fw);
        return;
    }
    hy = py;                            /* the tiles: the map or the tile set */
    ovc(ov12, t_pvrow);
}

/* the palette's cells: where entry e is and its size */
unsigned char cw, ch, cpr;       /* a cell's width, height (gaps in), cells a row */

void pal_geom(void)
{
    unsigned char n = colours();
    if (!n) {
        cw = 6; ch = 5; cpr = 16;
    } else if (mode == M_ICON) {
        cw = 10; ch = 12; cpr = 9;
    } else {
        cpr = n > 8 ? 8 : n;
        cw = 96 / cpr;
        ch = 12;
    }
}

/* a swatch's n bytes at o: entry e's colour, or the checker (x: its
   place in the palette) */
void __fastcall__ swatch(unsigned char *o, unsigned char n, unsigned char e, unsigned char x, unsigned char y)
{
    unsigned char v = apaint && mview ? acol[e] : mode == M_ICON && e == 0 ? 0 : disp[(unsigned char)(dbase + e)];
    if (v) {
        memset(o, v, n);
        return;
    }
    for (y >>= 2; n--; ++x)
        *o++ = ((x >> 2) ^ y) & 1 ? C_CK1 : C_CK2;
}

void right_row(unsigned int y, unsigned int l, unsigned int r)
{
    unsigned char *o = rowbuf + RX, e, rx, ry, k, n, v, c;
    unsigned char x;
    memset(o, C_BG, 320 - RX);
    if (y >= PVY && y < PVY + 64) {
        preview_row(y - PVY);
        memcpy(rowbuf + PVX, pv, 64);
    } else if (y == PVY - 1 || y == PVY + 64)
        memset(rowbuf + PVX - 1, C_GRID, 66);
    if (y >= PVY && y < PVY + 64)
        rowbuf[PVX - 1] = rowbuf[PVX + 64] = C_GRID;
    n = colours();
    if (y >= PALY && y < PALY + 16 * 12) {      /* (V841: 8 bits, no division) */
        ry = y - PALY;
        for (k = 0; ry >= ch; ry -= ch)
            ++k;
        if (!n)
            e = 16;
        else if (mode == M_ICON)
            e = 2;
        else
            for (e = 0, v = 0; v < n; v += cpr)
                ++e;
        if (k >= e)
            goto rgb;
        e = k * cpr;
        for (x = 0, c = 0; c < cpr; ++c, ++e, x += cw) {
            if (n && e >= n)
                break;
            o = rowbuf + PALX + x;
            if (e == (apaint && mview ? aval : col)) {
                if (ry == 0 || ry >= ch - 1) {
                    memset(o, C_INK, cw);
                    continue;
                }
                o[0] = o[cw - 1] = C_INK;
                swatch(o + 1, cw - 2, e, x + 1, y);
            } else if (ry != ch - 1)
                swatch(o, cw - 1, e, x, y);
        }
    }
rgb:
    if (mode != M_ICON && y >= RGBY && y < RGBY + 24 && ((unsigned char)(y - RGBY) & 7) < 6) {
        k = (unsigned char)(y - RGBY) >> 3;
        v = (pal[PIDX] >> (8 - 4 * k)) & 15;
        o = rowbuf + RGBX;
        memset(o, C_GRID, v * 5);
        memset(o + v * 5, C_INK, 5);
        memset(o + v * 5 + 5, C_LIGHT, 75 - v * 5);
        for (x = 4; x < 80; x += 5)
            o[x] = C_BG;
    }
    (void)l;
    (void)r;
}

/* the screen box l..r, t..b drawn again from what it shows */
void screen_out(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    unsigned int y, a, e;
    erow = 0xFF;
    for (y = t; y <= b; ++y) {
        if (y < 14) {
            memset(rowbuf + l, 0, r - l + 1);
            erow = 0xFF;
        } else {
            if (l < EX)
                tool_row(y);
            a = l < EX ? EX : l;
            e = r > EX + ES - 1 ? EX + ES - 1 : r;
            if (a <= e && !mview)
                edit_row(y, a, e);
            if (r >= PALX - 2)
                right_row(y, l, r);
            else if (r >= RX)                   /* (V841: the map's scroll bar alone, */
                memset(rowbuf + RX, C_BG, r - RX + 1);  /* not the whole right panel) */
            if (hookb) {
                hy = y;
                hl = l;
                hr = r;
                ovc(hookb, hookfn);
            }
        }
        vxy(l, y);
        vn = r - l + 1;
        vput(rowbuf + l);
    }
}

/* the kernel's covers: their cards drawn again (no kernel calls here).
   (V788) Only noted here, drawn by poll a card row at a time: drawn in
   the kernel's uncover, the cards of a closed menu took about a third of
   a second while its text stayed on the screen and the next menu waited */
static unsigned char dl = 0xFF, dr, dt, db;     /* the cards to draw (dl $FF: none) */
void repaint(void)
{
    unsigned char x = vr_canvas_area[0], y = vr_canvas_area[2], r = x + vr_canvas_area[1] - 1;
    if (dl == 0xFF) {
        dl = x;
        dr = r;
        dt = db = y;
        return;
    }
    if (x < dl) dl = x;
    if (r > dr) dr = r;
    if (y < dt) dt = y;
    if (y > db) db = y;
}

/* card row dt of them, its cards not covered now (a menu or box opened
   since keeps its own) */
static void repaint_row(void)
{
    unsigned char x, a = 0xFF;
    for (x = dl; x <= dr + 1; ++x)
        if (x <= dr && !vr_canvas_covered(x, dt)) {
            if (a == 0xFF)
                a = x;
        } else if (a != 0xFF) {
            screen_out(a * 8, dt * 8, x * 8 - 1, dt * 8 + 7);
            a = 0xFF;
        }
    if (dt++ == db)
        dl = 0xFF;
}

void preview_out(void)
{
    screen_out(PVX, PVY, PVX + 63, PVY + 63);
}

void palette_area(void)
{
    screen_out(PALX - 2, PALY, 319, RGBY + 24);
}

/*---------------------------------------------------------------
  the view: the zoom and the frame's place
 ---------------------------------------------------------------*/
void layout(void)
{
    unsigned char w = part_w(cur), h = part_h(cur);
    if (z < 1)
        z = 1;
    nvx = ES / z;
    if (nvx > w)
        nvx = w;
    nvy = ES / z;
    if (nvy > h)
        nvy = h;
    if (ox > w - nvx)
        ox = w - nvx;
    if (oy > h - nvy)
        oy = h - nvy;
    gx = EX + (ES - nvx * z) / 2;
    gy = EY + (ES - nvy * z) / 2;
    gx2 = gx + nvx * z;
    gy2 = gy + nvy * z;
}

void fit(void)
{
    unsigned char w = part_w(cur), h = part_h(cur);
    z = ES / (w > h ? w : h);
    if (z > 24)
        z = 24;
    ox = oy = 0;
    layout();
}

#ifdef PX_TEST
void px_clock(const char *what);
#define CLOCK(w) px_clock(w)
#else
#define CLOCK(w)
#endif

void edit_out(void)
{
    if (mview) {
        CLOCK(0);
        screen_out(EX, EY, RX + 3, STY - 1);    /* (the scroll bars) */
        CLOCK("MAPEDIT");                       /* (V841: gate pixel reports it) */
    } else
        screen_out(EX, EY, EX + ES - 1, EY + ES - 1);
}

/* one cell of the frame drawn again (and its pixel in the preview) */
void __fastcall__ cell_out(unsigned char ix, unsigned char iy)
{
    unsigned int sx, sy;
    if (ix >= ox && ix < ox + nvx && iy >= oy && iy < oy + nvy) {
        sx = gx + (ix - ox) * z;
        sy = gy + (iy - oy) * z;
        screen_out(sx, sy, sx + z - 1, sy + z - 1);
    }
}

void pv_cell(unsigned char ix, unsigned char iy);


void show_all(void)
{
    layout();
    CLOCK(0);
    screen_out(0, 14, 319, 239);
    CLOCK("SCREEN");
    status();
}

void redraw(void)
{
    pal_geom();
    palette_out();
    show_all();
}

/* (V807) the map view: the right panel only (the palette row, the tile
   chosen: the map stays as it is; drawn whole it takes over a second) */
static void side(void)
{
    screen_out(RX, 14, 319, STY - 1);
    status();
}

void redraw_side(void)
{
    if (!mview) {
        redraw();
        return;
    }
    pal_geom();
    palette_out();
    side();
}

/*---------------------------------------------------------------
  the status lines (the 1 bpp screen) and the palette's texts
 ---------------------------------------------------------------*/
int sx_ = -1, sy_ = -1;          /* the pointer's pixel (status) */

/*---------------------------------------------------------------
  modes and frames
 ---------------------------------------------------------------*/
void set_mode(unsigned char m)
{
    mode = m;
    if (m == M_ICON) {
        fsz = 1024;
        fw = part_w(cur);
        fh = part_h(cur);
        return;
    }
    fsz = fw * fh;
}

void __fastcall__ go_frame(unsigned char k)
{
    if (k >= nfr || k == cur)
        return;
    fr_store(cur);
    cur = k;
    fr_load(cur);
    if (!playing)
        pvf = cur;
    if (mode == M_ICON) {
        fw = part_w(cur);
        fh = part_h(cur);
        fit();
        if (cur == P_MONO && col != 0 && col != IKC)
            col = IKC;
    }
    if (mview)
        side();
    else
        show_all();
}

void changed(void)
{
    if (!(dirty & 0x80)) {
        dirty = 0x80;
        status();
    }
    if (mode == M_ICON && cur == P_MONO)
        monoset = 1;
}

/*---------------------------------------------------------------
  dialog boxes
 ---------------------------------------------------------------*/
struct msgdlg {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char ok, okx, oky;
    unsigned char end;
};
const struct msgdlg msgbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0C,
    DBVARSTR, TXT_LN_X, TXT_LN_3_Y, 0x0E,
    OK, DBI_X_0, DBI_Y_2,
    0
};

void msg(const char *a, const char *b)
{
    r5 = (unsigned int)a;
    r6 = (unsigned int)b;
    DoDlgBox((void *)&msgbox);
}

char tmpname[] = "~PIXEL.TMP";

void __fastcall__ omsg(const char *a, const char *b)
{
    strcpy(line, a);
    strcpy(line + 48, b);
    msg(line, line + 48);
}

static char lbuf[28];
void __fastcall__ olog(const char *s)
{
    strcpy(lbuf, s);
    LogText(lbuf);
}

char errtext[] = "Error 00";

void err(unsigned char e)
{
    if (e == FE_SHOWN)
        return;
    errtext[6] = '0' + e / 10;
    errtext[7] = '0' + e % 10;
    LogText(errtext);
    msg(errtext, namebuf[0] ? namebuf : docname);
}

/* the temporary file TMPNAME, written and closed, becomes name */
unsigned char __fastcall__ commit(const char *name)
{
    unsigned char e = vr_commit(TMPNAME, name);
    if (e == VC_LONG)
        FDelete(TMPNAME);
    if (e) {
        msg("The file was not saved:", vr_commit_text(e));
        return FE_SHOWN;
    }
    return 0;
}

/*---------------------------------------------------------------
  drawing
 ---------------------------------------------------------------*/
void __fastcall__ pv_pixel(unsigned char x, unsigned char y)
{
    unsigned char v = pix[y * fw + x], c;
    c = v ? disp[v] : C_BG;
    if (mode == M_SPRITE) {
        if (pvf != cur)
            return;
        vxy(PVX + (64 - fw) / 2 + x, PVY + (64 - fh) / 2 + y);
        VDATA0 = c;
    } else if (mode == M_ICON) {
        vxy(PVX + (cur == P_LARGE ? x : cur == P_SMALL ? 40 + x : 38 + x),
                  PVY + (cur == P_MONO ? 20 + y : y));
        VDATA0 = c;
    } else {
        hx = x;
        hy = y;
        ovc(ov12, t_pvpix);
    }
}

void __fastcall__ pset(int x, int y)
{
    unsigned char c = tool == T_ERASER ? 0 : col;
    if (x < 0 || y < 0 || x >= fw || y >= fh)
        return;
    if (pix[y * fw + x] == c)
        return;
    pix[y * fw + x] = c;
    cell_out(x, y);
    pv_pixel(x, y);
}

void __fastcall__ line_to(int x0, int y0, int x1, int y1)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    signed char sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int e = dx + dy, e2;
    for (;;) {
        pset(x0, y0);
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

/* the cells l..r, t..b drawn again (one pass over their screen rows), and the preview */
void __fastcall__ cells_out(int l, int t, int r, int b)
{
    if (l < ox) l = ox;
    if (t < oy) t = oy;
    if (r >= ox + nvx) r = ox + nvx - 1;
    if (b >= oy + nvy) b = oy + nvy - 1;
    if (l <= r && t <= b)
        screen_out(gx + (l - ox) * z, gy + (t - oy) * z, gx + (r - ox + 1) * z - 1, gy + (b - oy + 1) * z - 1);
    preview_out();
}

void __fastcall__ rect(int l, int t, int r, int b, unsigned char filled)
{
    int x, y;
    unsigned char c = col;
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (r >= fw) r = fw - 1;
    if (b >= fh) b = fh - 1;
    for (y = t; y <= b; ++y)
        for (x = l; x <= r; ++x)
            if (filled || y == t || y == b || x == l || x == r)
                pix[y * fw + x] = c;
    cells_out(l, t, r, b);
}

/* a screen point to the frame's pixel: 0 if outside */
unsigned char __fastcall__ at(unsigned int mx, unsigned int my, int *x, int *y)
{
    if (mx < gx || mx >= gx2 || my < gy || my >= gy2)
        return 0;
    *x = (mx - gx) / z + ox;
    *y = (my - gy) / z + oy;
    return 1;
}

int px0, py0, plx, ply;
unsigned char dragging, band_on;

void __fastcall__ band_draw(unsigned char ink)
{
    int ax = gx + (px0 - ox) * z, ay = gy + (py0 - oy) * z, bx = gx + (plx - ox) * z, by = gy + (ply - oy) * z, t;
    dispBufferOn = ST_WR_FORE;
    if (tool == T_LINE) {
        WDrawLine(ink ? DRAW_INK : DRAW_ERASE, ax + z / 2, ay + z / 2, bx + z / 2, by + z / 2);
        return;
    }
    if (ax > bx) { t = ax; ax = bx; bx = t; }
    if (ay > by) { t = ay; ay = by; by = t; }
    WFrameRectangle(ink ? 0xFF : 0x00, ax, ay, bx + z - 1, by + z - 1);
}

void __fastcall__ band(unsigned char on)
{
    if (on != band_on) {
        band_draw(on);
        band_on = on;
    }
}

void preview_frame(void);

void start(int x, int y)
{
    px0 = plx = x;
    py0 = ply = y;
    switch (tool) {
    case T_PICK:
        col = pix[y * fw + x];
        palette_area();
        screen_out(0, WELLY, EX - 1, WELLY + 19);
        status();
        LogText("PIXEL PICKED");
        return;
    case T_FILL:
        undo_push();
        OV(ov5, o_fill(x, y));
        changed();
        edit_out();
        preview_out();
        LogText("PIXEL FILLED");
        return;
    case T_PENCIL:
    case T_ERASER:
        undo_push();
        pset(x, y);
        changed();
        break;
    default:
        band(1);
        break;
    }
    dragging = 1;
}

void finish(void)
{
    int l = px0, t = py0, r = plx, b = ply, k;
    dragging = 0;
    band(0);
    if (l > r) { k = l; l = r; r = k; }
    if (t > b) { k = t; t = b; b = k; }
    switch (tool) {
    case T_LINE:
        undo_push();
        line_to(px0, py0, plx, ply);
        break;
    case T_RECT:
        if (hbdraw) {
            ovc(ov10, a_hitbox);
            return;
        }
    case T_BOX:
        undo_push();
        rect(l, t, r, b, tool == T_BOX);
        break;
    default:
        LogText("PIXEL STROKE");
        return;
    }
    changed();
    LogText("PIXEL DRAWN");
}

/*---------------------------------------------------------------
  the menus
 ---------------------------------------------------------------*/

/* the menus' actions: one routine a menu (the kernel gives the item in
   a), cmd.c's c_run finds the action (0x80 + 16 x the menu + the item) */
void __fastcall__ mn0(unsigned char i) { cmd(0x80 | i); }
void __fastcall__ mn1(unsigned char i) { cmd(0x90 | i); }
void __fastcall__ mn2(unsigned char i) { cmd(0xA0 | i); }
void __fastcall__ mn3(unsigned char i) { cmd(0xB0 | i); }
void __fastcall__ mn4(unsigned char i) { cmd(0xC0 | i); }
void __fastcall__ mn5(unsigned char i) { cmd(0xD0 | i); }
#define A0 MENU_ACTION, mn0
#define A1 MENU_ACTION, mn1
#define A2 MENU_ACTION, mn2
#define A3 MENU_ACTION, mn3
#define A4 MENU_ACTION, mn4
#define A5 MENU_ACTION, mn5

MENU(2) mapp = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { "About Pixel Editor", A0 }, { "Desk accessory...", A0 } } };
MENU(12) mfile = { 14, 14 + 12 * IH, 0, 0, VERTICAL | 12, {
    { "New icon", A1 }, { "New sprite", A1 },
    { "New tiles", A1 }, { "Open...\tCtrl O", A1 },
    { "Save\tCtrl S", A1 }, { "Save as...", A1 },
    { "Save palette...", A1 }, { "Export as C...", A1 },
    { "Export as BASIC...", A1 }, { "Icons to a program...", A1 },
    { "Icons from a program...", A1 }, { "Quit\tCtrl Q", A1 } } };
MENU(14) medit = { 14, 14 + 14 * IH, 0, 0, VERTICAL | 14, {
    { "Undo\tCtrl Z", A2 }, { "Redo\tCtrl Y", A2 },
    { "Copy frame\tCtrl C", A2 }, { "Paste frame\tCtrl V", A2 },
    { "Clear frame", A2 }, { "Flip across\tH", A2 },
    { "Flip down\tV", A2 }, { "Rotate right\tT", A2 },
    { "Shift left", A2 }, { "Shift right", A2 },
    { "Shift up", A2 }, { "Shift down", A2 },
    { "Small icon from large", A2 }, { "Delete animation", A2 } } };
MENU(14) mimage = { 14, 14 + 14 * IH, 0, 0, VERTICAL | 14, {
    { "Width 8", A3 }, { "Width 16", A3 },
    { "Width 32", A3 }, { "Width 64", A3 },
    { "Height 8", A3 }, { "Height 16", A3 },
    { "Height 32", A3 }, { "Height 64", A3 },
    { "2 colours (1 bpp)", A3 }, { "4 colours (2 bpp)", A3 },
    { "16 colours (4 bpp)", A3 }, { "256 colours (8 bpp)", A3 },
    { "Draw the hitbox", A3 }, { "No hitbox", A3 } } };
char tonion[24] = "Onion skin: off\tO", tanim[28] = "Animation: all frames\tN", thow[20] = "Play it: loop";
MENU(14) mframe = { 14, 14 + 14 * IH, 0, 0, VERTICAL | 14, {
    { "Next\tPgDn", A4 }, { "Previous\tPgUp", A4 },
    { "Insert new", A4 }, { "Duplicate", A4 },
    { "Delete", A4 }, { "Play or stop\tSpace", A4 },
    { "Faster", A4 }, { "Slower", A4 },
    { tonion, A4 }, { tanim, A4 }, { "New animation...", A4 },
    { "Animation starts here", A4 }, { "Animation ends here", A4 }, { thow, A4 } } };
char tgrid[] = "Grid: on\tG", tsee[] = "Colour 0 see-through: on", thdr[] = "2-byte file header: off";
char tmapv[18] = "Edit the map\tM", tmw[16] = "Map width 32", tmh[16] = "Map height 32";
char tapaint[24] = "Paint attributes: off\tA", tashow[22] = "Show attributes: on";
MENU(14) mviewm = { 14, 14 + 14 * IH, 0, 0, VERTICAL | 14, {
    { "Zoom in\t+", A5 }, { "Zoom out\t-", A5 },
    { tgrid, A5 }, { tsee, A5 },
    { "Palette row up", A5 }, { "Palette row down", A5 },
    { thdr, A5 }, { tmapv, A5 }, { tmw, A5 }, { tmh, A5 },
    { tapaint, A5 }, { tashow, A5 }, { "Name this value...", A5 }, { "Try it\tF5", A5 } } };
MENU(NBAR) mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | NBAR, {
    { "Pixel Editor", SUB_MENU, &mapp }, { "File", SUB_MENU, &mfile }, { "Edit", SUB_MENU, &medit },
    { "Image", SUB_MENU, &mimage }, { "Frame", SUB_MENU, &mframe }, { "View", SUB_MENU, &mviewm } } };
const char *const barnames[NBAR] = { "Pixel Editor", "File", "Edit", "Image", "Frame", "View" };
const unsigned char nitems[NBAR] = { 2, 12, 14, 14, 14, 14 };
void *const menus[NBAR] = { &mapp, &mfile, &medit, &mimage, &mframe, &mviewm };
void *const mbarp = &mbar;

void tick(void)
{
    if (!playing || vr_canvas_covers)
        return;
    ovc(ov10, a_step);
    preview_out();
}

const char *ftypes;
struct proc procs[1] = { { tick, 8 } };

unsigned char __fastcall__ file_dlg(unsigned char m, const char *ttl)
{
    unsigned char r, b = RAMBANK;
    vr_file_types = ftypes;
    RAMBANK = ovbank;
    r = vr_file(m, ttl, namebuf);
    RAMBANK = b;
    /* (the box leaves dots of itself on the 1 bpp screen in the canvas
       mode at 320 x 240: that screen holds nothing of ours between the
       bar and the status lines, so it is cleared there) */
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, 15, 319, STY - 1);
    return r && namebuf[0];
}

/*---------------------------------------------------------------
  the pointer and the keys
 ---------------------------------------------------------------*/
void __fastcall__ set_col(unsigned char c)
{
    if (apaint && mview)
        aval = c;
    else
        col = c;
    palette_area();
    screen_out(0, WELLY, EX - 1, WELLY + 19);
    status();
}

void __fastcall__ select_tool(unsigned char t)
{
    tool = t;
    screen_out(0, TY, EX - 1, TY + TOOLS * TH);
}

void poll(void)
{
    unsigned int mx, my;
    int x, y;
    do {
        mx = mouseXPos;
        my = mouseYPosW;
    } while (mx != mouseXPos || my != mouseYPosW);
    if (vr_canvas_back()) {
        palette_out();
        show_all();
    }
    if (dl != 0xFF)
        repaint_row();
    if (vr_canvas_covers)
        return;
    if (mview) {
        hx = mx;
        hy = my;
        ovc(ov8, m_poll);
        return;
    }
    SetPointer(mx >= gx && mx < gx2 && my >= gy && my < gy2 ? PTR_CROSS : PTR_ARROW);
    if (!at(mx, my, &x, &y)) {
        if (sx_ >= 0 && !dragging) {
            sx_ = -1;
            status();
        }
        return;
    }
    if (!dragging) {
        if (x != sx_ || y != sy_) {
            sx_ = x;
            sy_ = y;
            status();
        }
        return;
    }
    if (x == plx && y == ply)
        return;
    if (tool == T_PENCIL || tool == T_ERASER) {
        line_to(plx, ply, x, y);
        plx = x;
        ply = y;
        return;
    }
    band(0);
    plx = x;
    ply = y;
    band(1);
}

void press(void)
{
    unsigned int mx = mouseXPos, my = mouseYPosW;
    int x, y;
    unsigned char k;
    if (mview && (dragging || (!(mouseData & 0x80) && mx >= EX && mx < RX + 4 && my >= EY && my < STY))) {
        hx = mx;
        hy = my;
        ga = mouseData;
        ovc(ov8, m_press);
        return;
    }
    if (mouseData & 0x80) {
        if (dragging) {
            poll();
            finish();
        }
        return;
    }
    if (at(mx, my, &x, &y)) {
        start(x, y);
        return;
    }
    if (mx < EX - 1 && my >= TY && my < TY + TOOLS * TH) {
        select_tool((my - TY) / TH);
        return;
    }
    k = RAMBANK;
    RAMBANK = ov7;
    c_press(mx, my);
    RAMBANK = k;
}

void __fastcall__ scroll(signed char dx, signed char dy)
{
    int nx = (int)ox + dx * (nvx / 2 ? nvx / 2 : 1), ny = (int)oy + dy * (nvy / 2 ? nvy / 2 : 1);
    if (nx < 0) nx = 0;
    if (ny < 0) ny = 0;
    ox = nx;
    oy = ny;
    layout();
    edit_out();
}

void keys(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov7;
    c_keys();
    RAMBANK = b;
}

int main(void)
{
    unsigned char opts = r0L;
    longNames = LONG_NAMES;
    LoadOverlay(1, 0);
    ovbank = r1L;
    LoadOverlay(2, 0);
    ov2 = r1L;
    LoadOverlay(3, 0);
    ov3 = r1L;
    LoadOverlay(4, 0);
    ov4 = r1L;
    LoadOverlay(5, 0);
    ov5 = r1L;
    LoadOverlay(7, 0);
    ov7 = r1L;
    LoadOverlay(8, 0);
    ov8 = r1L;
    LoadOverlay(9, 0);
    ov9 = r1L;
    LoadOverlay(10, 0);
    ov10 = r1L;
    LoadOverlay(11, 0);
    ov11 = r1L;
    LoadOverlay(12, 0);
    ov12 = r1L;
    fbank = BankAlloc(FRBANKS);
    ubank = BankAlloc(4);
    rbank = BankAlloc(4);
    cbank = BankAlloc(1);
    sbank = BankAlloc(1);
    mbk[0] = BankAlloc(1);              /* (a map of 32 x 32: map2.c m_size for more) */
    mbk[16] = BankAlloc(1);
    /* (V807) RAM short (512 KB): the frames get 64 KB, the map 8 banks more */
    if (!fbank || !(r1L = BankAlloc(8))) {
        BankFree(fbank);
        fbank = BankAlloc(frbanks = 8);
    } else
        BankFree(r1L);
    if (!fbank || !ubank || !rbank || !cbank || !sbank || !mbk[0] || !mbk[16]) {
        msg("Pixel Editor needs 20 free", "RAM banks.");
        EnterDeskTop();
    }
    vr_home(opts);
    theme_load();
    theme_palette();
    OV(ov2, f_defpal());
    dispBufferOn = ST_WR_FORE;
    if (vr_canvas_on(repaint)) {
        msg("Pixel Editor runs in the", "320 x 240 mode only.");
        EnterDeskTop();
    }
    InitProcesses(procs, 1);
    cmd(K_LAYOUT);
    uiLook = LOOK_BAR;
    DoMenu((void *)&mbar, 0);
    otherPressVec = VR_FN(press);
    appMain = VR_FN(poll);
    keyVector = VR_FN(keys);
    cmd(K_FRESH);
    LogText("PIXEL RUNNING");
    if ((opts & ST_LD_DATA) && dataLongName[0])
        cmd(K_OPENDOC);
#ifdef PX_TEST
    px_test_start();
#endif
    return 0;
}
