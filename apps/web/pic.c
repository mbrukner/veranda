/* Veranda Web: pictures in pages (overlay 12; stage W4 of
   veranda-dist/VERANDA_WEB_PLAN.md, DECISIONS V390-V397).

   A page's pictures come after its text, one at a time, nearest the part
   shown first (from a screen above it to two below; the rest when the page
   is scrolled to them): each into /VERANDA/.SYSTEM/WEB.PIC (main.c's
   sink: no gzip asked for, 32 KB at most), then decoded twice from the
   card by the SDK's shared decoders (src/pic: GIF here with gif.c and
   giflzw.s's tables in VRAM, pnear.s its scaler; JPEG jpghdr.c in overlay
   14 and jpegcore.s in 15; PNG png.c and pngcore.s in 16 with inflate in
   3): the first pass counts its colours (quant.c, qpx.s: overlay 13), the
   second gives each pixel one of its palette's 15 (diffused, or exactly
   its own when it has 15 or fewer) straight into its tiles (the kernel's
   tile mode: the tiles 16-479 and 544-991 the pictures', one palette row
   of 2-10 each; a picture's tiles one run, or two). A picture wider than
   the reader's column is made smaller to it (368 pixels); one of more
   than 912 tiles, or more than 32 KB, is not fetched: a placeholder says
   so and a click shows it in the full view (the page's area, 912 tiles:
   Esc back, S keeps it in /DOCUMENTS). Esc or Stop stops them; a click on
   one stopped fetches it again.

   In the page (lay.c, draw.c) a picture is a row of its own (RT_IMG: its
   height in card rows in m, its link + 1 in link) centred in the column,
   6 card rows until its size is known, then its own (the rows below
   moved: rows' y, the page's card rows), with its caption under it: its
   alternative text, or its kind and size ("JPEG, 210 x 60"). Until it is
   drawn, a placeholder: CHROME cards, a frame, a diagonal hatch, and over
   a band the picture symbol with two lines (what it is, what is
   happening). tests/web_look.py's pictures are the same rules.

   (V410-V414) With the modem's optional firmware (mpic.s, overlay 3: its
   AT+VPIC), a picture is fetched, decoded and given its colours by the
   ESP32; its tiles come straight into VRAM (MS_MODEM), and a failure
   gives it back to the decoders here (mpoff).

   (V470-V474) With its 1.1, a page's picture has up to 9 palette rows
   (mpic.s's p_rows: the free ones shared by the pictures near the page
   shown still waiting; prow .. prow + npal - 1, each tile's in VRAM's
   PTAB), and the full view
   is the canvas: 320 x 240 in 236 colours (pview's PV_CANV; mp_canv,
   ui.c's ui_again after it). Stock Zimodem and 1.0: as before.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrser.h>
#include <vrpath.h>
#include <vrnet.h>
#include <theme.h>
#include "web.h"
#include "pixsink.h"
#pragma code-name ("OVERLAY12")
#pragma rodata-name ("OVL12RO")
#pragma bss-name ("OVL12BSS")
#pragma data-name ("OVL12DATA")

#define VCTRL  (*(volatile unsigned char *)0x9F25)
#define VAL    (*(volatile unsigned char *)0x9F20)
#define VAM    (*(volatile unsigned char *)0x9F21)
#define VAH    (*(volatile unsigned char *)0x9F22)
#define VD0    (*(volatile unsigned char *)0x9F23)

extern unsigned char crcbank, bOv12, bOv13, bOv14, bOv15, bOv16;

/* quant.c, qpx.s (overlay 13) */
void __fastcall__ q_start(unsigned char pass);
unsigned char q_quant(void);
void __fastcall__ q_pal(unsigned char a);
extern unsigned int qw, trow[64];
/* the decoders */
unsigned char jpg_open(void);
void jpg_start(void);
void jinit(void);
unsigned char __fastcall__ jstep(unsigned char frames);
unsigned char png_open(void);
void png_start(void);
unsigned char __fastcall__ png_step(unsigned char frames);
unsigned char gif_open(void);
unsigned char gif_run(void);
unsigned char ps_start(void);
void __fastcall__ pic_save(unsigned int link);
/* mpic.s (overlay 3) */
unsigned char __fastcall__ mp_open(unsigned char view);
void mp_halt(void);
void __fastcall__ mp_tiles(unsigned char r);
unsigned int mp_step(void);
unsigned char __fastcall__ mp_canv(unsigned char a);
unsigned char __fastcall__ p_rows(unsigned char i);
#define mtrow ((unsigned int *)0xB440)  /* (its tile rows' table, in overlay 3's bank) */
extern unsigned char lnkeep[256];       /* (ln over a pass's slices, the decoders read the file through it: pkeep.s, overlay 14's) */
#define KEEP() BankCopy(ln, lnkeep, 256, 0, bOv14)
#define BACK() BankCopy(lnkeep, ln, 256, bOv14, 0)
extern unsigned char bOv3;
static void save(void);
static unsigned char __fastcall__ place(unsigned char sz);

#ifdef WEB_TEST
/* (V474: the test's log and times, tests/web_pics.c's wt_pic: overlay 12's room) */
static void __fastcall__ th(unsigned int k)
{
    CALL(bOvP, wt_pic, k);
}
#define TH(k) th(k)
#else
#define TH(k)
#endif

/*---------------------------------------------------------------- the pictures' table (crcbank's CB_PIC) */
static struct pic P;
#define np pnp                          /* the page's pictures in the table (main RAM: picdraw.c reads it) */
static unsigned char cp;                /* the one fetched or decoded, 0xFF none */
static unsigned char ms;                /* what happens: */
#define MS_IDLE  0
#define MS_FETCH 1
#define MS_P1    2                      /* the first pass */
#define MS_P2    3                      /* the second */
#define MS_MODEM 4                      /* (V411) the modem makes it */
static unsigned char mpoff;             /* (V411) the modem failed it: the decoders here */
static unsigned char vsave;             /* (V413) the view's S: its file fetched first */
static unsigned char stopped;           /* Esc: no more until a click or another page */
static unsigned int vfail;              /* (no room for one: tried again when the page moves) */
static unsigned char pfile;             /* WEB.PIC holds picture pfile whole (0xFF none) */
static unsigned char view;              /* the full view: 1 coming, 2 shown */
static char pmsg[96];                   /* the page's status before its pictures */
static unsigned char takemsg;           /* (pmsg: the status at the first pass after the page's end) */
static unsigned char ndone, nall;       /* (the status bar's count) */
static unsigned long nbytes;

static void __fastcall__ pget(unsigned char i)
{
    BankCopy((void *)(CB_PIC + i * sizeof P), &P, sizeof P, crcbank, bOv12);
}

static void __fastcall__ pput(unsigned char i)
{
    BankCopy(&P, (void *)(CB_PIC + i * sizeof P), sizeof P, bOv12, crcbank);
}

/* the picture's row: into RW; its top */
static unsigned int prow(void)
{
    row_get(P.row, &RW);
    return RW.y;
}

/* (the screen) its card rows y .. y + h intersect the page shown */
static unsigned char __fastcall__ shown(unsigned int y, unsigned char h)
{
    return y < v_top + SHOWN && y + h > v_top;
}

/*---------------------------------------------------------------- the tiles */
static unsigned char occ[124];          /* a bit a tile, 0-991 */

static struct pic Q;                    /* (P kept over a walk of the table) */

static void occupied(void)
{
    unsigned char i, k;
    unsigned int t, n;
    memcpy(&Q, &P, sizeof P);
    memset(occ, 0, sizeof occ);
    occ[0] = occ[1] = 0xFF;             /* (0-15: the solid tiles) */
    for (t = 480 >> 3; t < 544 >> 3; ++t)
        occ[t] = 0xFF;                  /* (480-543: sprite 0's, the pointer) */
    for (i = 0; i < np; ++i) {
        pget(i);
        if (!P.prow)
            continue;
        for (k = 0; k < 2; ++k) {
            t = k ? P.tb : P.ta;
            n = (k ? P.th - P.tk : P.tk) * P.tw;
            while (n--) {
                occ[t >> 3] |= 1 << (t & 7);
                ++t;
            }
        }
    }
    memcpy(&P, &Q, sizeof P);
}

/* the first free run of n tiles: its start, 0xFFFF none (marked used) */
static unsigned int __fastcall__ run(unsigned int n)
{
    unsigned int t, s = 0, c = 0, k;
    if (!n)
        return 0;
    for (t = 0; t < 992; ++t) {
        if (occ[t >> 3] & (1 << (t & 7))) {
            c = 0;
            continue;
        }
        if (!c)
            s = t;
        if (++c == n) {
            for (k = s; k <= t; ++k)
                occ[k >> 3] |= 1 << (k & 7);
            return s;
        }
    }
    return 0xFFFF;
}

/* the palette rows the table's pictures hold: a bit each */
static unsigned int rows_used(void)
{
    unsigned char i;
    unsigned int m = 0;
    memcpy(&Q, &P, sizeof P);
    for (i = 0; i < np; ++i) {
        pget(i);
        if (P.prow)
            m |= ((1 << (P.npal ? P.npal : 1)) - 1) << P.prow;     /* (V471: npal rows from prow) */
    }
    memcpy(&P, &Q, sizeof P);
    return m;
}

/* picture i's tiles and row given back (its map entries are not shown) */
static void __fastcall__ evict(unsigned char i)
{
    pget(i);
    P.prow = 0;
    if (P.st == PI_DONE)
        P.st = PI_WAIT;
    pput(i);
}

/* tiles and a palette row for P (picture i, tw x th): 1, else 0; the
   pictures not on the page shown give theirs back only when there is no
   room (all of them: evict_all, the full view) */
static unsigned char try_(void);
static unsigned char __fastcall__ alloc_(unsigned char i, unsigned char evict_all)
{
    struct pic q;
    unsigned char j;
    if (!evict_all && try_())
        return 1;
    memcpy(&q, &P, sizeof P);
    for (j = 0; j < np; ++j)            /* (no room: those not on the page shown given back) */
        if (j != i) {
            pget(j);
            if (P.prow && (evict_all || !shown(prow(), RW.m)))
                evict(j);
        }
    memcpy(&P, &q, sizeof P);
    return try_();
}

/* a palette row, and P's tiles in one run or two (1), else 0 */
static unsigned char try_(void)
{
    unsigned char r, k;
    unsigned int m, a, b, f = (1 << (P.npal ? P.npal : 1)) - 1;
    m = rows_used();
    for (r = 2; r + P.npal <= 11 && (m & (f << r)); ++r)     /* (V471: a run of npal rows) */
        ;
    if (r + P.npal > 11)
        return 0;
    occupied();
    a = run(P.tw * P.th);
    k = P.th;
    b = 0;
    if (a == 0xFFFF) {                  /* (in two runs) */
        for (k = P.th - 1; k; --k) {
            occupied();
            a = run(k * P.tw);
            if (a == 0xFFFF)
                continue;
            b = run((P.th - k) * P.tw);
            if (b != 0xFFFF)
                break;
        }
        if (!k)
            return 0;
    }
    P.ta = a;
    P.tb = b;
    P.tk = k;
    P.prow = r;
    return 1;
}

/* P's tiles cleared (pixel 0: the paper), its tile rows' first tiles to quant */
static unsigned int tw_;
#define tr ((unsigned int *)ln)         /* (V411: staged in ln, which a pass's start takes back from lnkeep) */
static void tiles_ready(void)
{
    unsigned char y;
    unsigned int t = P.ta, n;
    for (y = 0; y < P.th; ++y) {
        if (y == P.tk)
            t = P.tb;                   /* (the second run) */
        tr[y] = t;
        t += P.tw;
    }
    BankCopy(tr, trow, 128, 0, bOv13);         /* (quant.c's, in its bank: ovl-ok) */
    BankCopy(tr, mtrow, 128, 0, bOv3);         /* (mpic.s's: ovl-ok) */
    tw_ = pow_;
    BankCopy(&tw_, &qw, 2, bOv12, bOv13);     /* (ovl-ok) */
    for (y = 0; y < P.th; ++y) {
        t = 0x3000 + (tr[y] << 5);      /* (t < 992: $13000 + 32 t below $1AC00) */
        VCTRL &= 0xFE;
        VAL = (unsigned char)t;
        VAM = t >> 8;
        VAH = 0x11;
        n = P.tw << 3;
        while (n--) {
            VD0 = 0;
            VD0 = 0;
            VD0 = 0;
            VD0 = 0;
        }
    }
}

/*---------------------------------------------------------------- the page's rows */

/* P's row to h card rows: the rows below moved, the page shown kept where
   it was, what moved drawn again (1: drawn) */
static unsigned char __fastcall__ resize(unsigned char h)
{
    unsigned int r, y;
    signed char d;
    y = prow();
    d = (signed char)(h - RW.m);
    if (!d)
        return 0;
    RW.m = h;
    row_put(P.row, &RW);
    for (r = P.row + 1; r < doc_rows; ++r) {
        row_get(r, &RW);
        RW.y += d;
        row_put(r, &RW);
    }
    doc_tot += d;
    if (y < v_top)
        v_top += d;
    if (view)
        return 1;
    if (y < v_top + SHOWN)
        d_page(y > v_top ? y : v_top, v_top + SHOWN);
    c_scroll(0);
    return 1;
}

/* the pictures' table made from the page's rows */
static void table(void)
{
    unsigned int r;
    np = 0;
    for (r = 0; r < doc_rows && np < PMAX; ++r) {
        row_get(r, &RW);
        if ((RW.t & RT_KIND) != RT_IMG)
            continue;
        memset(&P, 0, sizeof P);
        P.row = r;
        doc_get(RW.off, ln, 3);
        P.link = ln[1] | (unsigned int)ln[2] << 8;
        pput(np++);
    }
}

static unsigned char __fastcall__ find_row(unsigned int r)
{
    unsigned char i;
    for (i = 0; i < np; ++i) {
        pget(i);
        if (P.row == r)
            return i;
    }
    return 0xFF;
}

/* "2.3": n bytes in KB to a tenth, after the text at p */
static void __fastcall__ kb(char *p, unsigned long n)
{
    n = (n * 10 + 512) >> 10;
    p = unum(p + strlen(p), n / 10);
    *p++ = '.';
    *p++ = '0' + (unsigned char)(n % 10);
    *p = 0;
}

/* picture i's rows on the screen drawn again */
static void __fastcall__ redraw(unsigned char i)
{
    unsigned int y, e;
    if (view)
        return;
    pget(i);
    y = prow();
    e = y + RW.m;
    if (y < v_top)
        y = v_top;
    if (e > v_top + SHOWN)
        e = v_top + SHOWN;
    if (y < e)
        d_page(y, e);
}

/*---------------------------------------------------------------- the file, the decoders */

/* WEB.PIC in the system's folder: its handle, 0 */
static unsigned char __fastcall__ popen(unsigned char mode)
{
    unsigned char h;
    vr_cd(VR_DATA);
    strcpy(line + 180, "WEB.PIC");
    h = FOpen(line + 180, mode);
    ChDir((char *)curDirName);
    return h < 2 || h > 4 ? 0 : h;
}

static void pclose(void)
{
    if (pic_fh)
        FClose(pic_fh);
    pic_fh = 0;
}


/* the file opened again, its header (pw, ph): 0, PE_* */
static unsigned char dopen(void)
{
    unsigned char r;
    pclose();
    pic_fh = popen('r');
    if (!pic_fh)
        return PE_DATA;
    if (P.kind == K_GIF)
        r = (unsigned char)CALL(bOv14, gif_open, 0);
    else if (P.kind == K_JPG)
        r = (unsigned char)CALL(bOv14, jpg_open, 0);
    else
        r = (unsigned char)CALL(bOv16, png_open, 0);
    KEEP();                             /* (the file's next bytes: ln is everyone's; ovl-ok) */
    return r;
}

/* (pow_, poh set) the decoder's start: 0, PE_* */
static unsigned char dstart(void)
{
    if (P.kind == K_GIF)
        return (unsigned char)CALL(bOv14, ps_start, 0);
    if (P.kind == K_JPG) {
        CALL(bOv14, jpg_start, 0);
        if (perr)
            return perr;
        CALL(bOv15, jinit, 0);
        return 0;
    }
    pmode = PM_COLOUR;
    CALL(bOv16, png_start, 0);
    return 0;
}

/* a slice: 0 more, 1 done, PE_* */
static unsigned char dstep(void)
{
    if (P.kind == K_GIF)
        return (unsigned char)CALL(bOv14, gif_run, 0);
    if (P.kind == K_JPG)
        return (unsigned char)CALL(bOv15, jstep, 4);
    return (unsigned char)CALL(bOv16, png_step, 4);
}

/* the size shown: at most mw x mh (the view: and 912 tiles) */
static void __fastcall__ fit(unsigned int mw, unsigned int mh)
{
    pow_ = pw;
    poh = ph;
    if (pow_ > mw) {
        poh = (unsigned int)((unsigned long)ph * mw / pw);
        pow_ = mw;
    }
    if (poh > mh) {
        pow_ = (unsigned int)((unsigned long)pw * mh / ph);
        poh = mh;
    }
    if (view)
        while ((unsigned long)((pow_ + 7) >> 3) * ((poh + 7) >> 3) > 912) {
            pow_ = (unsigned int)((unsigned long)pow_ * 15 / 16);
            poh = (unsigned int)((unsigned long)ph * pow_ / pw);
        }
    if (!pow_)
        pow_ = 1;
    if (!poh)
        poh = 1;
    P.tw = (pow_ + 7) >> 3;
    P.th = (poh + 7) >> 3;
}

/* the file's kind by its first bytes (0: not a picture) */
static unsigned char sniff(void)
{
    pclose();
    pic_fh = popen('r');
    ln[0] = 0;
    if (pic_fh)
        FRead(pic_fh, ln, 4);
    pclose();
    if (ln[0] == 'G' && ln[1] == 'I' && ln[2] == 'F')
        return K_GIF;
    if (ln[0] == 0xFF && ln[1] == 0xD8)
        return K_JPG;
    if (ln[0] == 0x89 && ln[1] == 'P' && ln[2] == 'N' && ln[3] == 'G')
        return K_PNG;
    return 0;
}

/*---------------------------------------------------------------- the work */
static void status(void)
{
    if (view)
        return;
    strcpy(msg, "Picture ");
    unum(msg + 8, ndone + 1);
    strcat(msg, " of ");
    unum(msg + strlen(msg), nall);
    strcat(msg, P.st == PI_LOAD ? ": loading" : ": drawing");
    strcpy(right, "Esc stops");
    c_status();
}

/* the pictures ended (all, or stopped): the page's status again */
static void ended(void)
{
    char *p;
    if (!pmsg[0] || view)
        return;
    strcpy(msg, pmsg);
    if (ndone) {
        p = msg + strlen(msg);
        if (p < msg + 60) {
            strcpy(p, ndone == 1 ? ", a picture " : ", ");
            if (ndone > 1) {
                unum(p + 2, ndone);
                strcat(p, " pictures ");
            }
            kb(msg, nbytes);
            strcat(msg, " KB");
        }
    }
    if (stopped)
        strcpy(msg, "Pictures stopped.");
    TH(WP_DONE | ndone << 8);
    pmsg[0] = 0;
    right[0] = 0;
    nv_k = net_state();
    cs(CS_WHERE);
    c_status();
    c_tool();
}

/* picture cp's end: its state written, drawn, the next */
static void __fastcall__ over(unsigned char st)
{
    pclose();
    P.st = st;
    if (st != PI_DONE)
        P.prow = 0;
    pput(cp);
    TH(WP_OVER | cp << 8);
    ms = MS_IDLE;
    if (view) {                         /* (the view's picture failed) */
        view = 2;
        pbusy = 0;
        strcpy(msg, "This picture can't be shown. Esc: the page.");
        c_status();
    }
    redraw(cp);
    cp = 0xFF;
}

/* picture i fetched into WEB.PIC (main.c's sink) */
static void __fastcall__ fetch(unsigned char i)
{
    unsigned char k;
    k = view ? 0x80 : (unsigned char)CALL(bOv3, p_rows, i);      /* (V471: its rows, 1.1's) */
    cp = i;
    pget(i);
    P.nq = k;
    link_get(P.link, rel);
    u_resolve();
    ms = MS_MODEM;
    if (u_ret != U_HTTP || mpoff || vsave || !CALL(bOv3, mp_open, k)) {
        ms = MS_FETCH;
        pic_fh = u_ret == U_HTTP ? popen('w') : 0;
        if (!pic_fh) {
            P.why = 3;
            over(PI_MISS);
            return;
        }
    }
    mpoff = 0;
    P.st = PI_LOAD;
    pput(i);
    pfile = 0xFF;
    pbusy = 1;
    TH(WP_FETCH);
    pnolim = view;
    if (ms == MS_FETCH)
        p_fetch();
    status();
    redraw(i);
}

/* the first pass begins (the header read, the size known) */
static void pass1(void)
{
    unsigned char r;
    tiles_ready();
    CALL(bOv13, q_start, 0);
    BACK();                         /* (BankCopy: ovl-ok) */
    r = dstart();
    if (r) {
        P.why = 2;
        over(PI_MISS);
        return;
    }
    KEEP();                         /* (BankCopy: ovl-ok) */
    ms = MS_P1;
}

/* the view's picture: in the page's area */
static struct pic vkeep;                /* (the picture as the page has it) */
static unsigned char vi;

static void vstatus(void)
{
    pput(vi);
    nv_a = vi;
    pdraw(PD_KS);                       /* (its kind and size: line) */
    strcpy(msg, line);
    strcat(msg, view == 2 ? ", shown at " : ": drawing...");
    if (view == 2) {
        unum(msg + strlen(msg), pow_);
        strcat(msg, " x ");
        unum(msg + strlen(msg), poh);
        strcat(msg, ". Esc: the page; S: save it.");
    }
    right[0] = 0;
    c_status();
}

static void vstart(void)
{
    unsigned char r;
    P.kind = sniff();
    r = P.kind ? dopen() : PE_NOTPNG;
    if (!r) {
        P.w = pw;
        P.h = ph;
        fit(624, 408);
        if (place(1))                   /* (its tiles in the page's given back first; else "can't be shown") */
            pass1();
        return;
    }
    pclose();
    view = 2;
    pbusy = 0;
    strcpy(msg, r == PE_PROG ? "Progressive JPEG pictures can't be shown yet."
           : r == PE_INTERLACE ? "Interlaced PNG pictures can't be shown yet." : "This picture can't be shown.");
    strcat(msg, " Esc: the page.");
    c_status();
}

/* P (picture cp, its tw x th known) given its tiles and palette row, its
   row made its size: 1; else 0 (over: waiting for room, or the view's
   "can't be shown"). sz: its footprint its own (1; 3: the modem's tiles) */
static unsigned char mnp;               /* (V471: the modem's reply's palettes) */
static unsigned char __fastcall__ place(unsigned char sz)
{
    P.sz = sz;
    P.npal = sz == 3 ? mnp : 1;
    if (view) {                         /* (V413: the modem's view; the decoders' is vstart's) */
        P.prow = 0;                     /* (its tiles in the page given back first) */
        pput(cp);
        if (!alloc_(cp, 1)) {
            over(PI_MISS);
            return 0;
        }
        P.st = PI_DEC;
        vstatus();
        return 1;
    }
    if (!alloc_(cp, 0)) {               /* (no room: when the page moves) */
        vfail = v_top;
        P.why = 9;
        P.st = PI_WAIT;
    } else
        P.st = PI_DEC;
    pput(cp);
    if (!resize(P.th))                  /* (its rows and those below, drawn again) */
        redraw(cp);
    pget(cp);
    if (P.st == PI_WAIT) {
        over(PI_WAIT);
        return 0;
    }
    return 1;
}

/* (main.c's door) the fetch ended */
static void fetched(void)
{
    unsigned char e = ferr, r;
    fpic = 0;
    pclose();
    if (cp == 0xFF)
        return;
    pget(cp);
    if (e == H_ECANCEL) {
        stopped = 1;
        over(PI_STOP);
        ended();
        return;
    }
    if (hstatus && hstatus != 200) {
        P.why = 0;
        P.w = hstatus;
        over(PI_MISS);
        return;
    }
    if (!view && (e == H_ETYPE || e == H_ELOCAL)) {
        P.n = e == H_ETYPE ? hlen : fout;
        over(PI_BIG);
        return;
    }
    if (e != H_OK) {
        P.why = 3;
        over(PI_MISS);
        return;
    }
    P.n = fout;
    pfile = cp;
    TH(WP_DEC);
    if (vsave) {                        /* (V413: the file for S, the view the modem's) */
        vsave = pbusy = 0;
        P.st = PI_DONE;
        pput(cp);
        cp = 0xFF;
        ms = MS_IDLE;
        save();
        return;
    }
    if (view) {
        vstart();
        return;
    }
    P.kind = sniff();
    if (!P.kind) {
        P.why = 1;
        over(PI_MISS);
        return;
    }
    r = dopen();
    if (!r) {
        P.w = pw;
        P.h = ph;
    }
    if (r == PE_PROG || r == PE_INTERLACE) {
        over(PI_PROG);
        return;
    }
    if (r == PE_BIG) {
        over(PI_BIG);
        return;
    }
    if (r) {
        P.kind = 0;
        P.why = 2;
        over(PI_MISS);
        return;
    }
    fit(368, 512);                      /* (V468: 64 tile rows at most, quant's trow: made smaller) */
    if ((unsigned int)P.tw * P.th > 912) {
        over(PI_BIG);
        return;
    }
    if (place(1)) {
        status();
        pass1();
    }
}

/* a slice of a pass */
static void step_end(void);
static void step(void)
{
    unsigned char r;
    pget(cp);
    BACK();                         /* (BankCopy: ovl-ok) */
    r = dstep();
    if (!r) {
        KEEP();                         /* (BankCopy: ovl-ok) */
        return;
    }
    if (r != 1) {
        P.why = 2;
        over(PI_MISS);
        return;
    }
    if (ms == MS_P1) {
        CALL(bOv13, q_quant, 0);
        CALL(bOv13, q_pal, P.prow);
        CALL(bOv13, q_start, 1);
        r = dopen();
        fit(view ? 624 : 368, view ? 408 : 512);
        if (!r)
            r = dstart();
        if (r) {
            P.why = 2;
            over(PI_MISS);
            return;
        }
        KEEP();                         /* (BankCopy: ovl-ok) */
        ms = MS_P2;
        return;
    }
    step_end();
}

/* a picture's last pass done: shown */
static void step_end(void)
{
    pclose();
    ms = MS_IDLE;
    if (view) {
        TH(WP_VIEW);
        view = 2;
        pbusy = 0;
        P.st = PI_DONE;
        pput(cp);
        cp = 0xFF;
        if (pview & PV_CANV)
            return;                     /* (V473: the canvas, nothing drawn) */
        d_page(0, 0);                   /* (main.c's door: the view's, pview) */
        vstatus();
        c_tool();                       /* (V925: Reload again, not the page's Stop) */
        return;
    }
    ++ndone;
    nbytes = nbytes + P.n;
    over(PI_DONE);
}

/* the next picture to fetch: the first waiting from a screen above the
   page shown to two below it */
static void next(void)
{
    unsigned char i;
    unsigned int y, t = v_top > SHOWN ? v_top - SHOWN : 0;
    for (i = 0; i < np; ++i) {
        pget(i);
        if (P.st != PI_WAIT || (P.why == 9 && vfail == v_top))
            continue;
        y = prow();
        if (y + RW.m > t && y < v_top + 3 * SHOWN) {
            P.why = 0;
            pput(i);
            fetch(i);
            return;
        }
    }
    pbusy = 0;
    ended();
}

/* work stopped (Esc; another page): what was fetched or decoded given back */
static void __fastcall__ halt(unsigned char st)
{
    if (ms == MS_FETCH) {
        f_cancel();                     /* (its end comes to fetched: cp none) */
        pget(cp);
        P.st = st;
        pput(cp);
        cp = 0xFF;
    } else if (ms != MS_IDLE) {
        if (ms == MS_MODEM)
            CALL(bOv3, mp_halt, 0);
        pget(cp);
        over(st);
    }
    pclose();
    ms = MS_IDLE;
}

/* (V473) the canvas left (if it is on): the 640 x 480 screen again, drawn (1) */
static unsigned char canv_back(void)
{
    if (!CALL(bOv3, mp_canv, 0))
        return 0;
    CALL(appBank, ui_again, 0);
    return 1;
}

/* the view left: the page again */
static void vleave(void)
{
    unsigned char j;
    halt(PI_WAIT);
    canv_back();
    for (j = 0; j < np; ++j)
        evict(j);
    memcpy(&P, &vkeep, sizeof P);
    P.prow = 0;
    if (P.st == PI_DONE)
        P.st = PI_WAIT;
    pput(vi);
    view = 0;
    pview = 0;
    c_sheet();
    d_page(v_top, v_top + SHOWN);
    c_scroll(1);
    strcpy(msg, pmsg[0] ? pmsg : "");
    c_status();
}

/* the view of picture i */
static void __fastcall__ vopen(unsigned char i)
{
    halt(PI_WAIT);
    if (!pmsg[0])
        strcpy(pmsg, msg);
    pget(i);
    memcpy(&vkeep, &P, sizeof P);
    P.st = PI_DEC;                      /* (nothing of it drawn in the view until it is) */
    pput(i);
    vi = i;
    view = 1;
    pview = i + 1;
    pbusy = 1;
    d_page(0, 0);
    TH(WP_FETCH);
    if (pfile == i) {
        cp = i;
        vstart();
    } else {
        strcpy(msg, "Loading the picture...");
        c_status();
        fetch(i);
    }
}

/* the view drawn (main.c's d_page while pview) */
static void vdraw(void)
{
    unsigned int t = tkp.ct, b = tkp.cb;
    tkp.ct = BODYY;
    tkp.cb = BODYY + SHOWN * 8;
    nv_a = 0xFFFF;
    pget(vi);
    if (P.st == PI_DONE && P.prow)
        nv_a = vi;
    pdraw(PD_VIEW);
    tkp.ct = t;
    tkp.cb = b;
}

/* the view's picture kept in /DOCUMENTS */
static void save(void)
{
    if (view == 2 && pfile != vi && ms == MS_IDLE) {
        vsave = 1;                      /* (V413: the modem made the view: the file itself first) */
        strcpy(msg, "Saving the picture...");
        c_status();
        fetch(vi);
        return;
    }
    if (pfile != vi || view != 2) {
        strcpy(msg, "Wait: the picture is not here yet.");
        c_status();
        return;
    }
    pget(vi);
    CALL(bOv14, pic_save, P.link);      /* (picgif.c's) */
}

/* (V411) a step of the modem's picture */
static void mstep(void)
{
    unsigned int r = CALL(bOv3, mp_step, 0);
    unsigned char k = (unsigned char)r;
    if (k == MP_RUN)
        return;
    if (k != MP_DONE && canv_back())
        d_page(0, 0);                   /* (V473: the canvas's picture failed: the view as before) */
    pget(cp);
    P.w = pw;
    P.h = ph;
    P.n = fout;
    if ((r >> 8) && k != MP_NOTPIC)
        P.kind = r >> 8;                /* (MP_HEAD's, MP_BIG's) */
    if (k == MP_HEAD) {
        mnp = r >> 12;                  /* (V471: its palettes, 1-9: x's high nibble, mpic.s's) */
        P.kind &= 7;
        P.tw = (pow_ + 7) >> 3;
        P.th = (poh + 7) >> 3;
        if (!place(3)) {                /* (bit 1 of sz: the modem's tiles) */
            CALL(bOv3, mp_halt, 0);
            return;
        }
        tiles_ready();
        CALL(bOv3, mp_tiles, P.prow);
        TH(WP_DEC);
        return;
    }
    if (k == MP_DONE) {                 /* (step()'s end: the picture shown) */
        pput(cp);
        step_end();
        return;
    }
    if (k == MP_MISS) {
        P.why = 0;
        P.w = (unsigned int)fout;
        over(PI_MISS);
    } else if (k == MP_NOTPIC) {        /* (V468: the modem's word: not a picture, damaged, its kind, its size) */
        P.why = r >> 8;
        over(PI_MISS);
    } else if (k == MP_BIG && !view)
        over(PI_BIG);
    else {
        ms = MS_IDLE;                   /* (the decoders here) */
        mpoff = 1;
        fetch(cp);
    }
}

/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ pdo_o(unsigned char op)
{
    unsigned char i, k;
    switch (op) {
    case PC_RESET:
        halt(PI_WAIT);
        np = 0;
        stopped = view = pview = pbusy = takemsg = 0;
        pfile = cp = 0xFF;
        pmsg[0] = 0;
        break;
    case PC_HALT:
        if (view) {
            halt(PI_WAIT);
            view = pview = 0;
        }
        halt(PI_WAIT);
        pbusy = 0;
        break;
    case PC_PAGE:
        table();
        cp = 0xFF;
        ndone = 0;
        nbytes = 0;
        nall = np;
        TH(WP_PAGE);
        if (np) {
            takemsg = 1;
            pbusy = 1;
            c_tool();                   /* (Stop on red) */
        }
        break;
    case PC_ASIDE:
        halt(PI_WAIT);
        CALL(bOv3, mp_canv, 2);         /* (V473: the canvas's picture zeroed: put aside small; left when back) */
        if (view == 1) {
            view = 2;
            pbusy = 0;
        }
        break;
    case PC_BACK:
        for (i = 0; i < np; ++i)
            evict(i);
        if (view)
            vleave();
        else
            d_page(v_top, v_top + SHOWN);
        break;
    case PC_TICK:
        if (takemsg) {
            strcpy(pmsg, msg);
            takemsg = 0;
        }
        if (ms == MS_P1 || ms == MS_P2)
            step();
        else if (ms == MS_MODEM)
            mstep();
        else if (ms == MS_IDLE && np && !stopped && !fbusy && !view)
            next();
        break;
    case PC_FETCHED:
        fetched();
        break;
    case PC_VDRAW:
        vdraw();
        break;
    case PC_STOP:
        if (view)
            return 0;
        stopped = 1;
        pbusy = 0;
        if (ms == MS_FETCH) {
            f_cancel();                 /* (fetched: stopped) */
            return 1;
        }
        halt(PI_STOP);
        ended();
        return 1;
    case PC_CLICK:
        i = find_row(nv_a);
        if (i == 0xFF)
            return 0;
        if (P.st == PI_DONE || P.st == PI_BIG) {
            row_get(nv_a, &RW);
            doc_get(RW.off, ln, 6);
            if (P.st == PI_DONE && ln[3] == C_LNK) {
                nv_a = 1 + (ln[4] | (unsigned int)ln[5] << 8);
                return 2;
            }
            vopen(i);
        } else if (P.st == PI_STOP || (P.st == PI_MISS && P.why == 3)) {
            P.st = PI_WAIT;
            P.why = 0;
            pput(i);
            stopped = 0;
            pbusy = 1;
            redraw(i);
        }
        return 1;
    case PC_KEY:                        /* (the view's) nv_k */
        if (!view)
            return 0;
        k = nv_k;
        if (k == 's' || k == 'S' || k == 19) {
            if (view != 2 && (pview & PV_CANV))
                return 1;
            if (canv_back())            /* (V473: saved from the view as before, the canvas left) */
                d_page(0, 0);
            save();
        }
        else if (k == KEY_ESC || k == 8 || k == KEY_LEFT)
            vleave();
        return 1;
    case PC_PRESS:                      /* (the view's) a click on the page: the page again */
        if (!view)
            return 0;
        k = pview & PV_CANV;
        vleave();
        return k ? 2 : 1;               /* (V473: from the canvas, nothing more) */
    }
    return 0;
}
