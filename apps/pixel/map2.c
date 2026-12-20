/* Pixel Editor (DECISIONS V801-V806): the tile map's memory, the fill,
   the copied block and the metatiles, overlay 12 (map.c's other half:
   overlay 8 was full). MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#include "ui.h"
#pragma rodata-name ("OVL12RO")

#define CLIP    0xB000          /* the copied block in cbank: cells, then $B800 its attributes */
#define CLIPA   0xB800
#define MAXB    32              /* a block's cells each way at most */
#define META    0xA200          /* the metatiles in sbank: 8 bytes each, 32 at most */
#define ANAMES  0xA100          /* the attributes' names in sbank: 12 bytes each */
#define SEEDS   1200

extern unsigned char nmeta, sel, sx0, sy0, sx1, sy1, cbw, cbh, batt, cmeta;
unsigned char __fastcall__ nearest(unsigned int c);
void edit_out(void);
void __fastcall__ select_tool(unsigned char t);
void status(void);

#pragma bss-name (push, "OVL12BSS")
static unsigned char fx[SEEDS], fy[SEEDS];
#pragma bss-name (pop)

/* the attributes' colours: 1 solid red, 2 ladder orange, 3 hurt magenta, 4 water blue, ... */
static const unsigned int acolrgb[16] = { 0x000, 0xF00, 0xF90, 0xF0F, 0x07F, 0x0F0, 0x0FF, 0xFF0,
                                          0xFFF, 0x888, 0xF88, 0x8F8, 0x88F, 0xA50, 0x5A0, 0x05A };
static const char defnames[] = "empty\0      solid\0      ladder\0     hurt\0       water\0      ";

static unsigned char *__fastcall__ getcell(unsigned char x, unsigned char y)
{
    mxfer(0, y, x * 2, mbuf + 92, 2, 0);
    mxfer(1, y, x, mbuf + 94, 1, 0);
    return mbuf + 92;
}

/*---------------------------------------------------------------
  the map's memory
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ banks(unsigned char sh)
{
    return sh > 13 ? 1 << (sh - 13) : 1;
}

/* the banks of a map 1 << wl by 1 << hl: map n0, attributes n1 */
static unsigned char n0, n1;
static void __fastcall__ counts(unsigned char wl, unsigned char hl)
{
    n0 = banks(wl + hl + 1);
    n1 = banks(wl + hl);
}

unsigned char m_new(void)
{
    unsigned char i;
    counts(mwl, mhl);
    for (i = 0; i < n0; ++i)
        bclear(mbk[i], 1);
    for (i = 0; i < n1; ++i)
        bclear(mbk[16 + i], 1);
    mox = moy = bflip = brw = brh = sel = cbw = nmeta = 0;
    BankCopy((void *)defnames, (void *)ANAMES, sizeof defnames, ov12, sbank);   /* (from this bank) */
    memset(mbuf, 0, 96);
    BankCopy(mbuf, (void *)(ANAMES + 60), 96, 0, sbank);
    BankCopy(mbuf, (void *)(ANAMES + 156), 36, 0, sbank);
    return 0;
}

#pragma bss-name (push, "OVL12BSS")
static unsigned char ob[24], nb[24];
#pragma bss-name (pop)

/* nb's banks a .. b - 1 taken (one at a time, cleared): 0 if not all */
static unsigned char __fastcall__ take(unsigned char a, unsigned char b)
{
    for (; a < b; ++a) {
        if (!(nb[a] = BankAlloc(1)))
            return 0;
        bclear(nb[a], 1);
    }
    return 1;
}

/* the banks in t (map o0, attributes o1) given back but those still in mbk */
static void __fastcall__ give(unsigned char *t, unsigned char o0, unsigned char o1)
{
    unsigned char i, j, k;
    for (i = 0; i < 24; ++i) {
        if (i < 16 ? i >= o0 : i - 16 >= o1)
            continue;
        k = t[i];
        for (j = 0; j < 24; ++j)
            if (mbk[j] == k)
                k = 0;
        if (k)
            BankFree(k);
    }
}

/* the map to 1 << ga by 1 << gb cells, what fits kept: 1 if no room. The
   height alone: the rows stay where they are, banks added or given back;
   the width: the rows copied into new banks */
unsigned char m_size(void)
{
    unsigned char wl = ga, hl = gb, o0, o1, y, ow, oh, keep;
    unsigned int n, h, r;
    if (wl == mwl && hl == mhl)
        return 0;
    fr_store(cur);
    ow = mwl;
    oh = mhl;
    counts(ow, oh);
    o0 = n0;
    o1 = n1;
    memcpy(ob, mbk, 24);
    memset(nb, 0, 24);
    counts(wl, hl);
    keep = wl == ow;
    if (keep) {                                 /* (the banks there kept) */
        memcpy(nb, mbk, 24);
        memset(nb + (o0 < n0 ? o0 : n0), 0, 16 - (o0 < n0 ? o0 : n0));
        memset(nb + 16 + (o1 < n1 ? o1 : n1), 0, 8 - (o1 < n1 ? o1 : n1));
    }
    if (!take(keep ? o0 : 0, n0) || !take(16 + (keep ? o1 : 0), 16 + n1)) {
        for (y = keep ? o0 : 0; y < n0; ++y)   /* (those taken: BankFree(0) does nothing) */
            BankFree(nb[y]);
        for (y = 16 + (keep ? o1 : 0); y < 16 + n1; ++y)
            BankFree(nb[y]);
        fr_load(cur);
        omsg("There is not enough memory", "for a map of that size.");
        return 1;
    }
    n = wl < ow ? 1u << wl : 1u << ow;
    h = hl < oh ? 1u << hl : 1u << oh;
    if (keep) {
        memcpy(mbk, nb, 24);
        memset(pix, 0, 768);                    /* the rows added: empty */
        for (r = h; r < (1u << hl); ++r) {
            mxfer(0, r, 0, pix, 2u << wl, 1);
            mxfer(1, r, 0, pix, 1u << wl, 1);
        }
    } else
        for (r = 0; r < h; ++r) {
            memcpy(mbk, ob, 24);
            mwl = ow;
            mxfer(0, r, 0, pix, n * 2, 0);
            mxfer(1, r, 0, pix + 512, n, 0);
            memcpy(mbk, nb, 24);
            mwl = wl;
            mxfer(0, r, 0, pix, n * 2, 1);
            mxfer(1, r, 0, pix + 512, n, 1);
        }
    memcpy(mbk, nb, 24);
    mwl = wl;
    mhl = hl;
    give(ob, o0, o1);                           /* the old banks not in the new map */
    fr_load(cur);
    sel = 0;
    return 0;
}

/* the fill: the cells like the one at x, y joined to it (4 ways) take the
   brush's tile (or attribute); rows read into pix (the tile kept first) */
#define ES2 (apaint ? 1 : 2)
static unsigned char o0, o1, n0, n1;

static unsigned char __fastcall__ same(const unsigned char *p, unsigned char i)
{
    if (apaint)
        return p[i] == o0;
    return p[2 * i] == o0 && p[2 * i + 1] == o1;
}

unsigned char m2_fill(void)
{
    unsigned char x = ga, y = gb;
    unsigned int n = 0;
    unsigned char l, r, up, i, ny, k, *p = pix, *q = pix + 1024, wmax = MW - 1;
    if (apaint) {
        o0 = getcell(x, y)[2];
        n0 = aval;
        if (o0 == n0)
            return 0;
    } else {
        getcell(x, y);
        o0 = mbuf[92];
        o1 = mbuf[93];
        n0 = cur;
        n1 = (prow << 4) | bflip;
        if (o0 == n0 && o1 == n1)
            return 0;
    }
    fr_store(cur);
    fx[n] = x;
    fy[n++] = y;
    while (n) {
        --n;
        x = fx[n];
        y = fy[n];
        mxfer(apaint, y, 0, p, MW * ES2, 0);
        if (!same(p, x))
            continue;
        l = r = x;
        while (l && same(p, l - 1))
            --l;
        while (r < wmax && same(p, r + 1))
            ++r;
        for (i = l; ; ++i) {
            if (apaint)
                p[i] = n0;
            else {
                p[2 * i] = n0;
                p[2 * i + 1] = n1;
            }
            if (i == r)
                break;
        }
        mxfer(apaint, y, 0, p, MW * ES2, 1);
        for (k = 0; k < 2; ++k) {
            if (k ? y == MH - 1 : y == 0)
                continue;
            ny = k ? y + 1 : y - 1;
            mxfer(apaint, ny, 0, q, MW * ES2, 0);
            up = 0;
            for (i = l; ; ++i) {
                if (same(q, i)) {
                    if (!up && n < SEEDS) {
                        fx[n] = i;
                        fy[n++] = ny;
                    }
                    up = 1;
                } else
                    up = 0;
                if (i == r)
                    break;
            }
        }
    }
    fr_load(cur);
    edit_out();
    return 0;
}

static void copy_block(void)
{
    unsigned char w, h, r;
    if (!sel) {
        omsg("Select a block first: the", "rectangle tool, then Copy.");
        return;
    }
    w = sx1 - sx0 + 1;
    h = sy1 - sy0 + 1;
    if (w > MAXB) w = MAXB;
    if (h > MAXB) h = MAXB;
    for (r = 0; r < h; ++r) {
        mxfer(0, sy0 + r, sx0 * 2, pix, w * 2, 0);
        mxfer(1, sy0 + r, sx0, pix + 64, w, 0);
        BankCopy(pix, (void *)(CLIP + r * w * 2), w * 2, 0, cbank);
        BankCopy(pix + 64, (void *)(CLIPA + r * w), w, 0, cbank);
    }
    cbw = w;
    cbh = h;
    batt = 1;
    fr_load(cur);
    olog("PIXEL BLOCK COPIED");
}

unsigned char m2_cmd(void)
{
    unsigned char i;
    switch (ga) {
    case MC_ACOL:
        for (i = 0; i < 16; ++i)
            acol[i] = nearest(acolrgb[i]);
        break;
    case MC_COPY:
        fr_store(cur);
        copy_block();
        break;
    case MC_PASTE:
        if (!cbw) {
            omsg("There is no block to paste:", "select one, then Copy.");
            break;
        }
        brw = cbw;
        brh = cbh;
        select_tool(T_PENCIL);
        status();
        olog("PIXEL BLOCK BRUSH");
        break;
    case MC_KEEP:
        if (cbw != 2 || cbh != 2) {
            omsg("A metatile is a block of 2 x 2:", "select one and Copy it first.");
            break;
        }
        if (nmeta == 32) {
            omsg("There are 32 metatiles,", "the most a map keeps.");
            break;
        }
        BankCopy((void *)CLIP, mbuf + 80, 8, cbank, 0);
        BankCopy(mbuf + 80, (void *)(META + nmeta * 8), 8, 0, sbank);
        cmeta = nmeta++;
        changed();
        olog("PIXEL METATILE KEPT");
        break;
    case MC_META:
        if (!nmeta) {
            omsg("There are no metatiles: copy a", "2 x 2 block, then K keeps it.");
            break;
        }
        if (++cmeta >= nmeta)
            cmeta = 0;
        BankCopy((void *)(META + cmeta * 8), mbuf + 92, 4, sbank, 0);
        BankCopy(mbuf + 92, (void *)CLIP, 4, 0, cbank);
        BankCopy((void *)(META + cmeta * 8 + 4), mbuf + 92, 4, sbank, 0);
        BankCopy(mbuf + 92, (void *)(CLIP + 4), 4, 0, cbank);
        cbw = cbh = brw = brh = 2;
        batt = 0;
        select_tool(T_PENCIL);
        status();
        olog("PIXEL METATILE BRUSH");
        break;
    }
    return 0;
}

/* (V841) the preview's tile set and the map's corner: moved here from
   map.c (overlay 8), whose room the map view's faster rows took */
void __fastcall__ vxy(unsigned int x, unsigned char y);
void __fastcall__ go_frame(unsigned char k);
void preview_out(void);
void screen_out(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
void status(void);

/*---------------------------------------------------------------
  the preview: the map's corner (the tiles edited), the tile set (the map)
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ per_page(void)
{
    return (64 / fw) * (64 / fh);
}

#pragma static-locals (push, on)
#pragma bss-name (push, "OVL12BSS")
unsigned char t_pvrow(void)
{
    unsigned char py, k, ty, n, c, t, t0, e1, i, pr, *o;
    unsigned int u;
    py = hy;
    k = py / fh;
    ty = py - k * fh;
    n = 64 / fw;
    if (k >= 64 / fh)
        return 0;
    if (mview) {
        t0 = per_page();
        t0 = cur / t0 * t0 + k * n;            /* (the page's row) */
        e1 = 0;
        pr = dbase;
    } else {
        mxfer(0, k, 0, mbuf + 72, n * 2, 0);
        pr = 0;
    }
    for (c = 0, o = pv; c < n; ++c, o += fw) {
        if (mview)
            t = t0 + c;
        else {
            t = mbuf[72 + 2 * c];
            e1 = mbuf[73 + 2 * c];
            if (e1 & 3)
                continue;
        }
        if (t >= nfr)
            continue;
        i = e1 & 8 ? fh - 1 - ty : ty;          /* (V841: vout.s kpx, the tile's row in its bank) */
        if (t == cur) {
            kq_src = (unsigned int)pix + i * fw;        /* (the tile edited: pix) */
        } else if (fsz < 256) {                 /* (main.c's slot()) */
            u = t * fsz;
            kq_bank = fbank + (unsigned char)(u >> 13);
            kq_src = 0xA000 + (u & 0x1FFF) + i * fw;
        } else {
            u = t * (fsz >> 8);
            kq_bank = fbank + (unsigned char)(u >> 5);
            kq_src = 0xA000 + ((u & 31) << 8) + i * fw;
        }
        kq_flip = e1 & 4 ? fw - 1 : 0;
        kq_pr = pr;
        kq_fw = fw;
        kq_z = 1;
        kq_bg = 1;
        kpx(o);
        if (mview && t == cur) {
            if (ty == 0 || ty == fh - 1)
                memset(o, C_INK, fw);
            o[0] = o[fw - 1] = C_INK;
        }
    }
    return 0;
}
#pragma bss-name (pop)
#pragma static-locals (pop)

unsigned char t_pvpix(void)
{
    unsigned char x = hx, y = hy, n = 64 / fw, r, c, v = pix[y * fw + x], *e = mbuf + 72;
    if (mview)
        return 0;
    for (r = 0; r < 64 / fh; ++r) {
        mxfer(0, r, 0, e, n * 2, 0);
        for (c = 0; c < n; ++c)
            if (e[2 * c] == cur && !(e[2 * c + 1] & 3)) {
                vxy(PVX + c * fw + (e[2 * c + 1] & 4 ? fw - 1 - x : x),
                    PVY + r * fh + (e[2 * c + 1] & 8 ? fh - 1 - y : y));
                *(volatile unsigned char *)0x9F23 = v ? disp[v] : C_BG;
            }
    }
    return 0;
}

unsigned char t_press(void)
{
    unsigned char c = (hx - PVX) / fw, r = (hy - PVY) / fh, t;
    if (mview) {
        t = cur / per_page() * per_page() + r * (64 / fw) + c;
        if (t >= nfr)
            return 0;
        brw = 0;
        if (t != cur)
            go_frame(t);                /* (the right panel drawn) */
        else
            preview_out();
        status();
        olog("PIXEL TILE CHOSEN");
        return 0;
    }
    mbuf[92] = cur;
    mbuf[93] = prow << 4;
    mxfer(0, r, c * 2, mbuf + 92, 2, 1);
    changed();
    c = PVX + c * fw;                   /* (V787) that cell's rows only: the whole */
    r = PVY + r * fh;                   /* preview took long enough that the next */
    screen_out(c, r, c + fw - 1, r + fh - 1);  /* quick click was lost */
    olog("PIXEL MAP SET");
    return 0;
}
