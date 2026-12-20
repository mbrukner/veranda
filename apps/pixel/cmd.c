/* Pixel Editor: what main.c (resident) and cmd.c (overlay 7: the menus'
   actions, the status lines) share. MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrcanvas.h>
#include <vrchoose.h>
#include <vrsave.h>
#include <vrpath.h>
#include <theme.h>
#include <vrwin.h>
#include "pixel.h"

#include "ui.h"

static void c_newicon(void), c_newsprite(void), c_newtiles(void), c_saveas(void), c_save(void), c_open(void), c_fromcvt(void), c_apply(void), c_savepal(void), c_expc(void), c_expbas(void), c_about(void), c_desk(void), c_quit(void), c_undo(void), c_redo(void), c_copy(void), c_paste(void), c_clear(void), c_fliph(void), c_flipv(void), c_rot(void), c_shl(void), c_shr(void), c_shu(void), c_shd(void), c_small(void), c_w8(void), c_w16(void), c_w32(void), c_w64(void), c_h8(void), c_h16(void), c_h32(void), c_h64(void), c_b1(void), c_b2(void), c_b4(void), c_b8(void), c_next(void), c_prev(void), c_ins(void), c_dup(void), c_del(void), c_play(void), c_faster(void), c_slower(void), c_zin(void), c_zout(void), c_grid(void), c_seethru(void), c_rowup(void), c_rowdn(void), c_hdr(void), c_layout(void), c_fresh(void), c_opendoc(void);

static void __fastcall__ undo_step(unsigned char redo)
{
    unsigned char i, f;
    if (redo ? !rcount : !ucount)
        return;
    if (redo) {
        f = rfr[rcount - 1];
    } else {
        i = uhead ? uhead - 1 : ulevels - 1;
        f = ufr[i];
    }
    if (f != cur)
        go_frame(f);
    if (redo) {
        /* this frame to undo's ring, redo's top to the frame */
        umove(ubank, uhead, 1);
        ufr[uhead] = cur;
        if (++uhead == ulevels)
            uhead = 0;
        if (ucount < ulevels)
            ++ucount;
        --rcount;
        umove(rbank, rcount, 0);
    } else {
        umove(rbank, rcount, 1);
        rfr[rcount++] = cur;
        uhead = i;
        --ucount;
        umove(ubank, i, 0);
    }
    changed();
    edit_out();
    preview_out();
    status();
    LogText(redo ? "PIXEL REDONE" : "PIXEL UNDONE");
}

static char *__fastcall__ num(char *s, unsigned int n)
{
    char b[6];
    unsigned char i = 0;
    do {
        b[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i)
        *s++ = b[--i];
    *s = 0;
    return s;
}

static char *__fastcall__ cat(char *s, const char *t)
{
    while ((*s = *t++) != 0)
        ++s;
    return s;
}

#pragma rodata-name (push, "OVL7RO")
static const char hexd[] = "0123456789ABCDEF";
#pragma rodata-name (pop)

void u_status(void)
{
    char *s = line;
    const char *n;
    unsigned char c;
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, STY, 319, 239);
    WRectangle(PALX - 2, ROWY - 2, 319, ROWY + 9);
    WRectangle(RGBX - 12, RGBY, RGBX - 1, RGBY + 24);
    UseSystemFont();
    n = docname[0] ? docname : "Untitled";
    s = cat(s, n);
    if (dirty)
        s = cat(s, " *");
    s = cat(s, "   ");
    if (mode == M_ICON) {
        s = cat(s, cur == P_LARGE ? "Colour icon 32 x 32" : cur == P_SMALL ? "Small icon 16 x 16" : "GEOS icon 24 x 21");
    } else if (mview) {
        s = cat(s, "Map ");
        s = num(s, MW);
        s = cat(s, " x ");
        s = num(s, MH);
        s = cat(s, ", tile ");
        if (brw) {
            s = cat(s, "block ");
            s = num(s, brw);
            *s++ = 'x';
            s = num(s, brh);
        } else {
            s = num(s, cur);
            s = cat(s, " row ");
            s = num(s, prow);
            if (bflip & 4)
                s = cat(s, " H");
            if (bflip & 8)
                s = cat(s, " V");
        }
    } else {
        s = cat(s, mode == M_SPRITE ? "Sprite " : "Tile ");
        s = num(s, fw);
        s = cat(s, " x ");
        s = num(s, fh);
        s = cat(s, ", ");
        s = num(s, bpp);
        s = cat(s, " bpp, ");
        s = cat(s, mode == M_SPRITE ? "frame " : "tile ");
        s = num(s, cur + 1);
        s = cat(s, " of ");
        s = num(s, nfr);
    }
    WPutString(line, 2, STY + 9);
    s = line;
    if (sx_ >= 0) {
        s = cat(s, "x ");
        s = num(s, sx_);
        s = cat(s, " y ");
        s = num(s, sy_);
        s = cat(s, "   ");
    }
    if (mview && apaint) {
        s = cat(s, "attribute ");
        s = num(s, aval);
        *s++ = ' ';
        BankCopy((void *)(0xA100 + aval * 12), mbuf + 80, 12, sbank, 0);
        s = cat(s, (char *)mbuf + 80);
    } else if (mview) {
        s = cat(s, "M: tiles, A: attributes");
    } else {
    s = cat(s, "colour ");
    if (mode == M_ICON) {
        *s++ = col == 0 ? '.' : col == IKC ? 'K' : 'a' + col - 1;
        *s = 0;
    } else {
        s = num(s, col);
        s = cat(s, " $");
        c = PIDX;
        *s++ = hexd[(pal[c] >> 8) & 15];
        *s++ = hexd[(pal[c] >> 4) & 15];
        *s++ = hexd[pal[c] & 15];
        *s = 0;
    }
    }
    s = cat(s, "  zoom ");
    s = num(s, mview ? mz : z);
    if (mode == M_SPRITE && nanim) {
        s = cat(s, "  ");
        s = cat(s, anims[canim].name);
        *s++ = ' ';
        s = num(s, anims[canim].first);
        *s++ = '-';
        s = num(s, anims[canim].last);
        *s++ = ' ';
        s = num(s, anims[canim].fps);
        s = cat(s, " fps");
    }
    if (playing)
        s = cat(s, "  playing");
    WPutString(line, 2, STY + 21);
    if (mode != M_ICON && bpp < 8) {
        s = cat(line, "Row ");
        s = num(s, prow);
        WPutString(line, PALX, ROWY + 7);
        WFrameRectangle(0xFF, 280, ROWY - 1, 292, ROWY + 8);
        WFrameRectangle(0xFF, 298, ROWY - 1, 310, ROWY + 8);
        WPutString("-", 284, ROWY + 7);
        WPutString("+", 302, ROWY + 7);
    }
    if (mode != M_ICON) {
        for (c = 0; c < 3; ++c) {
            line[0] = "RGB"[c];
            line[1] = 0;
            WPutString(line, RGBX - 10, RGBY + 6 + 8 * c);
        }
    }
}


static unsigned int __fastcall__ itemw(const char *s)
{
    unsigned int w = 0;
    for (; *s; ++s)
        if (*s == '\t')
            w += 16;
        else if (*s >= 32)
            w += GetCharWidth(*s);
    return w;
}

/* the menus' places and widths (the UI font) */
static void menu_layout(void)
{
    unsigned int b = 0, w, m;
    unsigned char i, j;
    struct item *it;
    unsigned int *lr;
    UseFont(FONT_UI);
    for (i = 0; i < NBAR; ++i) {
        lr = (unsigned int *)((unsigned char *)menus[i] + 2);
        it = (struct item *)((unsigned char *)menus[i] + 7);
        for (m = 0, j = 0; j < nitems[i]; ++j)
            if ((w = itemw(it[j].text)) > m)
                m = w;
        w = b + m + 24;
        lr[0] = b;
        if (w > 319) {
            lr[0] -= w - 319;
            w = 319;
        }
        lr[1] = w;
        b += itemw(barnames[i]) + 8;
    }
    UseSystemFont();
    ((unsigned int *)mbarp)[2] = vr_bar_end(barnames, NBAR);
}

/* the menus closed (the rows the Veranda look leaves under a closed menu
   in the 320 mode cleared, as Colour Paint does) */
static void menus_off(void)
{
    unsigned char i;
    GotoFirstMenu();
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    for (i = 0; i < NBAR; ++i)
        WRectangle(EX, 16 + nitems[i] * IH, 319, 16 + nitems[i] * IH);
    u_status();
}

/*---------------------------------------------------------------
  documents
 ---------------------------------------------------------------*/


static unsigned char go_on(void)
{
    unsigned char r;
    if (!(dirty & 0x80))
        return 1;
    LogText("PIXEL ASK SAVE");
    r = vr_ask_save(docname);
    if (r == NO)
        return 1;
    if (r != YES)
        return 0;
    c_save();
    return !(dirty & 0x80);
}

static void fresh_doc(unsigned char m)
{
    unsigned char k;
    playing = 0;
    BlockProcess(0);
    cur = 0;
    pvf = 0;
    if (m == M_ICON) {
        mode = M_ICON;
        nfr = 3;
        bpp = 4;
        col = 1;
        monoset = 0;
    } else if (m == M_SPRITE) {
        fw = sp_w; fh = sp_h; bpp = sp_b;
        nfr = 1;
        col = 1;
    } else {
        fw = ti_w; fh = ti_h; bpp = ti_b;
        nfr = 4;
        col = 1;
    }
    set_mode(m);
    for (k = 0; k < nfr; ++k)
        fr_clear(k);
    memset(pix, 0, MAXPIX);
    mview = apaint = 0;
    nanim = canim = hbw = hbdraw = onion = 0;
    if (m == M_TILE) {
        ga = gb = 5;
        ovc(ov12, m_size);
        ovc(ov12, m_new);
    }
    ovc(ov10, x_hooks);
    docname[0] = 0;
    dirty = 0;
    undo_clear();
    fit();
    redraw();
}

static void c_newicon(void)
{
    menus_off();
    if (!go_on())
        return;
    fresh_doc(M_ICON);
    LogText("PIXEL NEW ICON");
}

static void c_newsprite(void)
{
    menus_off();
    if (!go_on())
        return;
    fresh_doc(M_SPRITE);
    LogText("PIXEL NEW SPRITE");
}

static void c_newtiles(void)
{
    menus_off();
    if (!go_on())
        return;
    fresh_doc(M_TILE);
    LogText("PIXEL NEW TILES");
}

static void saved(unsigned char e)
{
    if (e) {
        err(e);
        LogText("PIXEL SAVE FAILED");
        return;
    }
    dirty = 0;
    LogText("PIXEL SAVED");
    LogText(docname);
}

static void do_save(void)
{
    unsigned char e;
    namebuf[0] = 0;
    e = ovc(ov2, f_save);
    saved(e);
    show_all();
}

static const char t_all[] = "Pixel files:TXT PBM SPR TIL PAL MAP BIN CVT";

static void c_saveas(void)
{
    unsigned char r;
    menus_off();
    strcpy(namebuf, docname);
    if (!namebuf[0])
        strcpy(namebuf, mode == M_ICON ? "icon.txt" : mode == M_SPRITE ? "sprite.spr" : "tiles.til");
    ftypes = t_all;
    for (;;) {
        if (!file_dlg(VRF_SAVE, "Save"))
            return;
        if (FindFile(namebuf))
            break;
        LogText("PIXEL REPLACE?");
        r = vr_ask_replace(namebuf);
        if (r == YES)
            break;
    }
    strcpy(docname, namebuf);
    do_save();
}

static void c_save(void)
{
    menus_off();
    if (!docname[0]) {
        c_saveas();
        return;
    }
    do_save();
}

static void opened(unsigned char e)
{
    if (e) {
        err(e);
        LogText("PIXEL OPEN FAILED");
    } else {
        LogText("PIXEL OPENED");
        LogText(namebuf);
    }
    ovc(ov10, x_hooks);
    undo_clear();
    fit();
    redraw();
}

static void c_open(void)
{
    unsigned char e;
    menus_off();
    if (!go_on())
        return;
    namebuf[0] = 0;
    ftypes = t_all;
    if (!file_dlg(VRF_OPEN, "Open"))
        return;
    e = ovc(ov2, f_open);
    opened(e);
}

static void c_fromcvt(void)
{
    unsigned char e;
    static const char t_cvt[] = "Programs:CVT";
    menus_off();
    if (!go_on())
        return;
    namebuf[0] = 0;
    ftypes = t_cvt;
    if (!file_dlg(VRF_OPEN, "Icons from a program"))
        return;
    e = ovc(ov3, i_fromcvt);
    opened(e);
}

static void c_apply(void)
{
    unsigned char e;
    static const char t_cvt[] = "Programs:CVT";
    menus_off();
    if (mode != M_ICON) {
        msg("Icons to a program works on icons:", "File > New icon, or open icon.txt.");
        return;
    }
    namebuf[0] = 0;
    ftypes = t_cvt;
    if (!file_dlg(VRF_OPEN, "Give icons to a program"))
        return;
    e = ovc(ov3, i_apply);
    if (e)
        err(e);
    else {
        LogText("PIXEL APPLIED");
        LogText(namebuf);
        msg("The program has its new icons:", namebuf);
    }
    show_all();
}

static void c_savepal(void)
{
    unsigned char e;
    static const char t_pal[] = "Palettes:PAL";
    menus_off();
    strcpy(namebuf, "palette.pal");
    ftypes = t_pal;
    if (!file_dlg(VRF_SAVE, "Save the palette"))
        return;
    e = ovc(ov2, f_savepal_nb);
    if (e)
        err(e);
    else
        LogText("PIXEL PALETTE SAVED");
}

static void __fastcall__ do_export(unsigned char basic)
{
    unsigned char e;
    static const char t_txt[] = "Text:C H BAS TXT";
    menus_off();
    if (mode == M_ICON) {
        msg("Export works on sprites and tiles;", "icons are saved as icon.txt.");
        return;
    }
    ga = basic;
    ovc(ov4, x_name);                   /* (V832) hero.spr: hero.c */
    ftypes = t_txt;
    if (!file_dlg(VRF_SAVE, basic ? "Export as BASIC DATA lines" : "Export as a C array"))
        return;
    ga = basic;
    e = ovc(ov4, x_export);
    if (e)
        err(e);
    else {
        LogText("PIXEL EXPORTED");
        LogText(namebuf);
    }
    show_all();
}

static void c_expc(void)
{
    do_export(0);
}

static void c_expbas(void)
{
    do_export(1);
}

static void c_about(void)
{
    menus_off();
    msg("Pixel Editor 1.0: icons, sprites", "and tiles for the X16. MIT licence.");
}

struct filedlg {
    unsigned char pos;
    unsigned char f, fx, fy;
    unsigned char op, opx, opy;
    unsigned char cn, cnx, cny;
    unsigned char end;
};
static const struct filedlg deskbox = {
    DEF_DB_POS | 1,
    DBGETFILES, 4, 4,
    OPEN, DBI_X_2, DBI_Y_0,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};

static void c_desk(void)
{
    unsigned char r;
    menus_off();
    namebuf[0] = 0;
    r5 = (unsigned int)namebuf;
    r7L = DESK_ACC;
    r10 = 0;
    vr_desk();
    r = DoDlgBox((void *)&deskbox);
    vr_cdback();
    if (r != OPEN || !namebuf[0])
        return;
    fr_store(cur);
    vr_desk();
    r = GetFile(namebuf, 0, 0, 0, 0);
    vr_cdback();
    if (r)
        err(r);
}

static void c_quit(void)
{
    menus_off();
    if (!go_on())
        return;
    vr_canvas_off();
    LogText("PIXEL QUIT");
    EnterDeskTop();
}

/*---------------------------------------------------------------
  Edit
 ---------------------------------------------------------------*/
static unsigned char clw, clh;          /* the clipboard's frame (0: none) */

static void c_undo(void)
{
    menus_off();
    undo_step(0);
}

static void c_redo(void)
{
    menus_off();
    undo_step(1);
}

static void c_copy(void)
{
    unsigned char keep = RAMBANK;
    menus_off();
    if (mview) {
        ga = MC_COPY;
        ovc(ov8, m_cmd);
        return;
    }
    clw = fw;
    clh = fh;
    RAMBANK = cbank;
    memcpy((void *)0xA000, pix, fw * fh);
    RAMBANK = keep;
    LogText("PIXEL COPIED");
}

static void c_paste(void)
{
    unsigned char keep = RAMBANK, y, w;
    menus_off();
    if (mview) {
        ga = MC_PASTE;
        ovc(ov8, m_cmd);
        return;
    }
    if (!clw) {
        msg("There is no frame to paste:", "Copy frame first.");
        return;
    }
    undo_push();
    w = clw < fw ? clw : fw;
    RAMBANK = cbank;
    for (y = 0; y < clh && y < fh; ++y)
        memcpy(pix + y * fw, (unsigned char *)0xA000 + y * clw, w);
    RAMBANK = keep;
    for (y = 0; y < fh; ++y)            /* (values the format has) */
        for (w = 0; w < fw; ++w)
            if (mode == M_ICON ? cur == P_MONO && pix[y * fw + w] && pix[y * fw + w] != IKC
                               : bpp < 8 && pix[y * fw + w] >= (1 << bpp))
                pix[y * fw + w] = mode == M_ICON ? IKC : pix[y * fw + w] & ((1 << bpp) - 1);
    changed();
    edit_out();
    preview_out();
    LogText("PIXEL PASTED");
}

static void c_clear(void)
{
    menus_off();
    undo_push();
    memset(pix, 0, fw * fh);
    changed();
    edit_out();
    preview_out();
}

static void after_op(void)
{
    changed();
    edit_out();
    preview_out();
}

static unsigned char __fastcall__ mflip(unsigned char b)
{
    if (!mview)
        return 0;
    gb = b;
    ga = MC_FLIP;
    ovc(ov8, m_cmd);
    return 1;
}

static void c_fliph(void)
{
    menus_off();
    if (mflip(4))
        return;
    undo_push();
    ga = 0;
    ovc(ov5, o_flip);
    after_op();
}

static void c_flipv(void)
{
    menus_off();
    if (mflip(8))
        return;
    undo_push();
    ga = 1;
    ovc(ov5, o_flip);
    after_op();
}

static void c_rot(void)
{
    menus_off();
    if (fw != fh) {
        msg("Rotate needs a square frame", "(as wide as it is high).");
        return;
    }
    undo_push();
    ovc(ov5, o_rotate);
    after_op();
}

static void __fastcall__ shift(signed char dx, signed char dy)
{
    menus_off();
    undo_push();
    ga = dx;
    gb = dy;
    ovc(ov5, o_shift);
    after_op();
}

static void c_shl(void) { shift(-1, 0); }
static void c_shr(void) { shift(1, 0); }
static void c_shu(void) { shift(0, -1); }
static void c_shd(void) { shift(0, 1); }

static void c_small(void)
{
    menus_off();
    if (mode != M_ICON) {
        msg("Small icon from large is for icons:", "File > New icon, or open icon.txt.");
        return;
    }
    go_frame(P_SMALL);
    undo_push();
    ovc(ov3, i_reduce);
    after_op();
    LogText("PIXEL REDUCED");
}

/*---------------------------------------------------------------
  Image: the format
 ---------------------------------------------------------------*/
static void __fastcall__ format(unsigned char w, unsigned char h, unsigned char b)
{
    unsigned char e;
    menus_off();
    if (mode == M_ICON) {
        msg("Icons have their own sizes:", "32 x 32, 16 x 16 and 24 x 21.");
        return;
    }
    if (mode == M_SPRITE && b < 4) {
        msg("VERA's sprites have 16 colours", "(4 bpp) or 256 (8 bpp).");
        return;
    }
    if (mode == M_TILE && (w > 16 || h > 16)) {
        msg("VERA's tiles are 8 or 16 pixels", "wide and high.");
        return;
    }
    ga = w;
    gb = h;
    gc = b;
    e = ovc(ov5, o_format);
    if (mode == M_SPRITE) {
        sp_w = fw; sp_h = fh; sp_b = bpp;
    } else {
        ti_w = fw; ti_h = fh; ti_b = bpp;
    }
    if (col >= (1 << bpp) && bpp < 8)
        col = 1;
    if (pvf >= nfr)
        pvf = cur;
    undo_clear();
    changed();
    fit();
    redraw();
    if (e)
        msg("Some frames did not fit and", "were left out.");
    LogText("PIXEL FORMAT");
}

static void c_w8(void) { format(8, fh, bpp); }
static void c_w16(void) { format(16, fh, bpp); }
static void c_w32(void) { format(32, fh, bpp); }
static void c_w64(void) { format(64, fh, bpp); }
static void c_h8(void) { format(fw, 8, bpp); }
static void c_h16(void) { format(fw, 16, bpp); }
static void c_h32(void) { format(fw, 32, bpp); }
static void c_h64(void) { format(fw, 64, bpp); }
static void c_b1(void) { format(fw, fh, 1); }
static void c_b2(void) { format(fw, fh, 2); }
static void c_b4(void) { format(fw, fh, 4); }
static void c_b8(void) { format(fw, fh, 8); }

/*---------------------------------------------------------------
  Frame
 ---------------------------------------------------------------*/
static void c_next(void)
{
    menus_off();
    go_frame(cur + 1 < nfr ? cur + 1 : 0);
}

static void c_prev(void)
{
    menus_off();
    go_frame(cur ? cur - 1 : nfr - 1);
}

static unsigned char room(void)
{
    if (mode == M_ICON) {
        msg("An icon has its three parts:", "Next and Previous go through them.");
        return 0;
    }
    if (nfr >= maxframes()) {
        msg("There is no room for", "another frame.");
        return 0;
    }
    return 1;
}

/* a frame after the current one: blank, or (copy) the current one */
static void __fastcall__ insert(unsigned char copy)
{
    unsigned char k;
    menus_off();
    if (!room())
        return;
    fr_store(cur);
    for (k = nfr; k > cur + 1; --k) {
        fr_load(k - 1);
        fr_store(k);
    }
    ++nfr;
    fr_load(cur);
    if (!copy)
        memset(pix, 0, fw * fh);
    ++cur;
    fr_store(cur);
    undo_clear();
    changed();
    pvf = cur;
    show_all();
    LogText("PIXEL FRAME ADDED");
}

static void c_ins(void) { insert(0); }
static void c_dup(void) { insert(1); }

static void c_del(void)
{
    unsigned char k;
    menus_off();
    if (mode == M_ICON || nfr < 2) {
        msg("This one cannot be deleted:", "there must be one at least.");
        return;
    }
    for (k = cur; k + 1 < nfr; ++k) {
        fr_load(k + 1);
        fr_store(k);
    }
    --nfr;
    if (cur >= nfr)
        cur = nfr - 1;
    fr_load(cur);
    pvf = cur;
    undo_clear();
    changed();
    show_all();
    LogText("PIXEL FRAME DELETED");
}

/* the animation: a process steps the preview's frame */


static void c_play(void)
{
    menus_off();
    if (mode != M_SPRITE) {
        msg("Play shows a sprite's frames", "one after another in the preview.");
        return;
    }
    playing = !playing;
    pvf = cur;
    adir = 0;
    if (playing) {
        procs[0].frames = speed;
        if (nanim) {
            pvf = anims[canim].first;
            procs[0].frames = 60 / anims[canim].fps;
        }
        InitProcesses(procs, 1);
        RestartProcess(0);
        LogText("PIXEL PLAYING");
    } else {
        BlockProcess(0);
        preview_out();
    }
    u_status();
}

static void c_faster(void)
{
    menus_off();
    if (nanim) {
        ga = 200;                     /* (anim.c: the animation faster) */
        ovc(ov10, n_cmd);
        return;
    }
    if (speed > 2)
        speed >>= 1;
    procs[0].frames = speed;
    if (playing) {
        InitProcesses(procs, 1);
        RestartProcess(0);
    }
}

static void c_slower(void)
{
    menus_off();
    if (nanim) {
        ga = 201;                     /* (slower) */
        ovc(ov10, n_cmd);
        return;
    }
    if (speed < 64)
        speed <<= 1;
    procs[0].frames = speed;
    if (playing) {
        InitProcesses(procs, 1);
        RestartProcess(0);
    }
}

/*---------------------------------------------------------------
  View
 ---------------------------------------------------------------*/
static void __fastcall__ zoom(signed char d)
{
    unsigned char nz = z + d;
    if (mview) {
        ga = MC_ZOOM;
        gb = d;
        ovc(ov8, m_cmd);
        return;
    }
    if (nz < 1 || nz > 24)
        return;
    z = nz;
    layout();
    edit_out();
    u_status();
}

static void c_zin(void) { menus_off(); zoom(1); }
static void c_zout(void) { menus_off(); zoom(-1); }

static void c_grid(void)
{
    menus_off();
    grid = !grid;
    strcpy(tgrid + 6, grid ? "on\tG" : "off\tG");
    edit_out();
}

static void c_seethru(void)
{
    menus_off();
    seethru = !seethru;
    strcpy(tsee + 21, seethru ? "on" : "off");
    edit_out();
}

static void __fastcall__ row(signed char d)
{
    if (mode == M_ICON || bpp == 8)
        return;
    prow = (prow + d) & 15;
    changed();
    redraw_side();
}

static void c_rowup(void) { menus_off(); row(1); }
static void c_rowdn(void) { menus_off(); row(-1); }

static void c_hdr(void)
{
    menus_off();
    hdr2 = !hdr2;
    strcpy(thdr + 20, hdr2 ? "on" : "off");
}


static void c_layout(void)
{
    menu_layout();
}

static void c_fresh(void)
{
    fresh_doc(M_ICON);
}

static void c_opendoc(void)
{
    unsigned char e;
    strcpy(namebuf, (char *)dataLongName);
    e = ovc(ov2, f_open);
    opened(e);
}

/* the actions by number (main.c's stubs, its keys) */
#pragma rodata-name (push, "OVL7RO")
static void (*const acts[])(void) = {
    c_newicon,
    c_newsprite,
    c_newtiles,
    c_saveas,
    c_save,
    c_open,
    c_fromcvt,
    c_apply,
    c_savepal,
    c_expc,
    c_expbas,
    c_about,
    c_desk,
    c_quit,
    c_undo,
    c_redo,
    c_copy,
    c_paste,
    c_clear,
    c_fliph,
    c_flipv,
    c_rot,
    c_shl,
    c_shr,
    c_shu,
    c_shd,
    c_small,
    c_w8,
    c_w16,
    c_w32,
    c_w64,
    c_h8,
    c_h16,
    c_h32,
    c_h64,
    c_b1,
    c_b2,
    c_b4,
    c_b8,
    c_next,
    c_prev,
    c_ins,
    c_dup,
    c_del,
    c_play,
    c_faster,
    c_slower,
    c_zin,
    c_zout,
    c_grid,
    c_seethru,
    c_rowup,
    c_rowdn,
    c_hdr,
    c_layout,
    c_fresh,
    c_opendoc
};
#pragma rodata-name (pop)

static void __fastcall__ arrow(signed char dx, signed char dy)
{
    if (!mview) {
        scroll(dx, dy);
        return;
    }
    ga = MC_SCROLL;
    gb = dx;
    gc = dy;
    ovc(ov8, m_cmd);
}

/* the keys, the right panel's clicks (main.c's keys and press) */
void c_keys(void)
{
    unsigned char k = keyData, c = apaint && mview ? aval : col;
    if (keyDataMods & KEYM_ARROW) {
        switch (k) {
        case KEY_RIGHT: arrow(1, 0); return;
        case KEY_LEFT: arrow(-1, 0); return;
        case KEY_UP: arrow(0, -1); return;
        case KEY_DOWN: arrow(0, 1); return;
        }
    }
    if (keyDataMods & 2) {
        switch (k & 0x1F) {
        case 'O' & 0x1F: c_run(K_OPEN); break;
        case 'S' & 0x1F: c_run(K_SAVE); break;
        case 'Q' & 0x1F: c_run(K_QUIT); break;
        case 'Z' & 0x1F: c_run(K_UNDO); break;
        case 'Y' & 0x1F: c_run(K_REDO); break;
        case 'C' & 0x1F: c_run(K_COPY); break;
        case 'V' & 0x1F: c_run(K_PASTE); break;
        }
        return;
    }
    switch (k) {
    case 'p': select_tool(T_PENCIL); break;
    case 'e': select_tool(T_ERASER); break;
    case 'l': select_tool(T_LINE); break;
    case 'r': select_tool(T_RECT); break;
    case 'b': select_tool(T_BOX); break;
    case 'f': select_tool(T_FILL); break;
    case 'i': select_tool(T_PICK); break;
    case 'g': c_run(K_GRID); break;
    case 'h': c_run(K_FLIPH); break;
    case 'v': c_run(K_FLIPV); break;
    case 't': c_run(K_ROT); break;
    case '+': case '=': cmd(K_ZIN); break;
    case '-': cmd(K_ZOUT); break;
    case ' ': c_run(K_PLAY); break;
    case KEY_PGDN: case '.': case KEY_TAB: c_run(K_NEXT); break;
    case KEY_PGUP: case ',': c_run(K_PREV); break;
    case '[': set_col(c ? c - 1 : (colours() ? colours() - 1 : 255)); break;
    case ']': set_col(c + 1 < colours() || !colours() ? c + 1 : 0); break;
    case 'o': c_run(K_ONION); break;
    case 'n': c_run(K_ANIMNEXT); break;
    case 'm': c_run(K_MAPVIEW); break;
    case 'a': c_run(K_APAINT); break;
    case 'k': c_run(K_METAKEEP); break;
    case 'u': c_run(K_METANEXT); break;
    case KEY_F5: c_run(K_TRY); break;
    }
}

void __fastcall__ c_press(unsigned int mx, unsigned int my)
{
    unsigned char k, n, v;
    n = colours();
    if (mx >= PALX && mx < PALX + cpr * cw && my >= PALY && my < PALY + (n ? (n + cpr - 1) / cpr : 16) * ch) {
        k = (my - PALY) / ch * cpr + (mx - PALX) / cw;
        if (!n || k < n)
            set_col(k);
        return;
    }
    if (mode != M_ICON && bpp < 8 && my >= ROWY - 1 && my <= ROWY + 8) {
        if (mx >= 280 && mx <= 292)
            cmd(K_ROWDN);
        else if (mx >= 298 && mx <= 310)
            cmd(K_ROWUP);
        return;
    }
    if (mode != M_ICON && !(apaint && mview) && mx >= RGBX && mx < RGBX + 80 && my >= RGBY && my < RGBY + 24) {
        k = (my - RGBY) / 8;
        n = (mx - RGBX) / 5;
        v = PIDX;
        pal[v] = (pal[v] & ~(0xF00 >> (4 * k))) | ((unsigned int)n << (8 - 4 * k));
        changed();
        palette_out();
        if (bpp == 8 || mview)
            show_all();
        else
            palette_area();
        status();
        LogText("PIXEL COLOUR SET");
        return;
    }
    if (mode == M_TILE && mx >= PVX && mx < PVX + 64 && my >= PVY && my < PVY + 64) {
        hx = mx;                        /* (map.c: a map cell set; in the map view a tile chosen) */
        hy = my;
        ovc(ov12, t_press);
    }
}

/* the menus' items (main.c's mn0-mn5: 0x80 + 16 x the menu + the item) */
#pragma rodata-name (push, "OVL7RO")
static const unsigned char mkeys[6][14] = {
    { K_ABOUT, K_DESK },
    { K_NEWICON, K_NEWSPRITE, K_NEWTILES, K_OPEN, K_SAVE, K_SAVEAS, K_SAVEPAL, K_EXPC, K_EXPBAS, K_APPLY,
      K_FROMCVT, K_QUIT },
    { K_UNDO, K_REDO, K_COPY, K_PASTE, K_CLEAR, K_FLIPH, K_FLIPV, K_ROT, K_SHL, K_SHR, K_SHU, K_SHD, K_SMALL,
      K_DELANIM },
    { K_W8, K_W16, K_W32, K_W64, K_H8, K_H16, K_H32, K_H64, K_B1, K_B2, K_B4, K_B8, K_HBDRAW, K_HBCLEAR },
    { K_NEXT, K_PREV, K_INS, K_DUP, K_DEL, K_PLAY, K_FASTER, K_SLOWER, K_ONION, K_ANIMNEXT, K_ANIMNEW,
      K_ANIMFROM, K_ANIMTO, K_ANIMHOW },
    { K_ZIN, K_ZOUT, K_GRID, K_SEETHRU, K_ROWUP, K_ROWDN, K_HDR, K_MAPVIEW, K_MAPW, K_MAPH, K_APAINT, K_ASHOW,
      K_ANAME, K_TRY }
};
#pragma rodata-name (pop)

void __fastcall__ c_run(unsigned char k)
{
    if (k & 0x80)
        k = mkeys[(k >> 4) & 7][k & 15];
    if (k >= K_DELANIM) {
        if (k != K_STATUS)
            menus_off();
        ga = k;
        ovc(ov10, n_cmd);
        return;
    }
    acts[k]();
}
