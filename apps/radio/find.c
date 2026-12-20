/*
 * find.c -- Veranda Radio's overlay 5 (DECISIONS V1080-V1089): the "Find
 * stations" window over the public station directory (finddata.c, overlay
 * 6, asks it): a name, a country, a genre, the order; the stations found
 * (name, country, kbps) in a list; played straight away, or added to the
 * user's list. While it is shown this overlay is appBank, its routines
 * the vectors; ui_back (ui.c) gives the radio's window back.
 *
 * The keys: what is typed goes into the field with the thick frame, Tab
 * goes on (the fields, the order, the list), Return in a field asks, in
 * the list plays; the arrows go into the list from anywhere.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrwin.h>
#include <vrnet.h>
#include "../sysui/sysui.h"
#include "ui.h"
#include "net.h"

#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVERLAY5")
#pragma data-name ("OVL5DATA")
#pragma bss-name ("OVL5BSS")

#define HEAD_Y   80
#define LIST_Y   96
#define ROW_H    16
#define ROWS     20
#define LIST_B   (LIST_Y + ROWS * ROW_H)        /* 416 */
#define LIST_W   77             /* cards */
#define BAR_X    618
#define COUNTRY_X 396
#define RATE_R   604
#define NOTE_Y   420            /* what plays, or the chosen station's address */
#define BTN_R    55             /* the keys' card row: 440-463 */

/* the fields, then the order's three keys, then the list */
#define FC_SORT  3
#define FC_LIST  4
struct fld { unsigned char x, w, y, max; unsigned int lx; const char *label; };
static const struct fld flds[3] = {
    { 8, 33, 4, 32, 12, "Name" }, { 51, 21, 4, 20, 344, "Country" }, { 8, 33, 7, 32, 12, "Genre" } };
struct key { unsigned char x, w, y; const char *t; };
#define NKEYS 9
static const struct key keys[NKEYS] = {
    { 51, 10, 7, "Popular" }, { 61, 8, 7, "Name" }, { 69, 10, 7, "Bitrate" },
    { 73, 6, 4, "Find" },
    { 1, 8, BTN_R, "Play" }, { 10, 8, BTN_R, "Stop" }, { 19, 22, BTN_R, "Add to my stations" },
    { 42, 15, BTN_R, "More stations" }, { 64, 15, BTN_R, "Back to Radio" } };
#define K_FIND 3
#define K_PLAY 4
#define K_STOP 5
#define K_ADD  6
#define K_MORE 7
#define K_BACK 8

static unsigned char focus, cur;        /* cur: the cursor's place in the field */
static unsigned char top, sel, drawn;   /* drawn: the results in the window so far */
static unsigned char want_back;
static unsigned char seen_st, seen_song, seen_said, seen_sel, seen_more, redo;
static char seen_msg[80];
static struct fstation st;

/*---------------------------------------------------------------
  the fields and the keys
 ---------------------------------------------------------------*/
static void field(unsigned char i)
{
    const struct fld *f = &flds[i];
    unsigned int l = (unsigned int)f->x << 3, r = l + ((unsigned int)f->w << 3) - 1, t = (unsigned int)f->y << 3;
    unsigned int x;
    char c;
    clear(l, t, r, t + 22);
    theme_rect(f->x, f->w, f->y, 3, PAPER);
    WFrameRectangle(0xFF, l, t + 1, r, t + 21);
    strcpy(sb, fq[i]);                  /* (main RAM) */
    ui_text(l + 6, t + 4, sb, 0);
    if (i == focus) {
        WFrameRectangle(0xFF, l + 1, t + 2, r - 1, t + 20);
        c = sb[cur];
        sb[cur] = 0;
        x = l + 5 + ui_width(sb, 0);
        sb[cur] = c;
        WVerticalLine(0xFF, x, t + 4, t + 18);
        UseSystemFont();
    }
}

static void keyb(unsigned char i)
{
    const struct key *k = &keys[i];
    unsigned char on = i == fsort || i == K_FIND;
    unsigned int l = (unsigned int)k->x << 3, t = (unsigned int)k->y << 3;
    keybox(k->x, k->w, k->y, on ? hilite : PAPER);
    ui_text(l + ((((unsigned int)k->w << 3) - ui_width(k->t, on)) >> 1), t + 3, k->t, on);
    if (i == fsort && focus == FC_SORT)
        WFrameRectangle(0xFF, l + 2, t + 3, l + ((unsigned int)k->w << 3) - 3, t + 18);
}

static void row(unsigned char r);

static void focus_to(unsigned char f)
{
    unsigned char old = focus;
    focus = f;
    if (f < FC_SORT)
        cur = strlen(fq[f]);
    if (old == f && f >= FC_SORT)
        return;
    if (old < FC_SORT)
        field(old);
    if (f < FC_SORT)
        field(f);
    if (old == FC_SORT || f == FC_SORT)
        keyb(fsort);
    if ((old == FC_LIST || f == FC_LIST) && sel >= top && sel < top + ROWS)
        row(sel - top);
}

static void sort_to(unsigned char s)
{
    unsigned char old = fsort;
    fsort = s;
    keyb(old);
    keyb(s);
}

/*---------------------------------------------------------------
  the stations found
 ---------------------------------------------------------------*/
static void get(unsigned char e)
{
    BankCopy((void *)(0xA000 + ((unsigned int)(e & 31) << 8)), &st, 256, res_bank + (e >> 5), find_bank);
    if (ui_fnt == FONT_UI) {            /* (no Gate Sans: the letters without their marks) */
        asc_p = strcpy(ln, st.name);
        far2(net_bank, ascii_g);
        strcpy(st.name, ln);
        asc_p = strcpy(ln, st.country);
        far2(net_bank, ascii_g);
        strcpy(st.country, ln);
    }
}

static void row(unsigned char r)
{
    unsigned char e = (unsigned char)(top + r), on = e == sel && e < fn_n;
    unsigned int y = LIST_Y + (unsigned int)r * ROW_H;
    char t[8];
    clear(0, y, LIST_W * 8 - 1, y + ROW_H - 1);
    theme_rect(0, LIST_W, (LIST_Y >> 3) + 2 * r, 2, on ? hilite : PAPER);
    if (e >= fn_n)
        return;
    get(e);
    WBitmapUp((void *)pic_radio, 1, 1, y + 4, 8);
    fit(st.name, COUNTRY_X - 32, on && focus == FC_LIST);
    ui_text(20, y, sb, on && focus == FC_LIST);
    fit(st.country, 150, 0);
    ui_text(COUNTRY_X, y, sb, 0);
    if (st.rate) {
        ui_num(t, st.rate);
        ui_text(RATE_R - ui_width(t, 0), y, t, 0);
    }
}

static void bar(void)
{
    sbar(BAR_X, LIST_Y, ROWS * ROW_H, fn_n, ROWS, top);
}

static void list(void)
{
    unsigned char r;
    for (r = 0; r < ROWS; ++r) {
        row(r);
        pump();
    }
    bar();
    drawn = fn_n;
}

static void select(int e)
{
    unsigned char old = sel, t = top;
    if (!fn_n)
        return;
    if (e >= (int)fn_n)
        e = fn_n - 1;
    if (e < 0)
        e = 0;
    sel = (unsigned char)e;
    if (rstate == R_OFF)
        said = SAY_NONE;                /* (why the last one failed: read; its address now) */
    if (focus != FC_LIST)
        focus_to(FC_LIST);
    if (sel < top)                      /* (half a list at a time: a list drawn again takes a while) */
        top = sel > ROWS / 2 ? sel - ROWS / 2 : 0;
    else if (sel >= top + ROWS)
        top = sel + ROWS / 2 < fn_n ? sel - ROWS / 2 : fn_n - ROWS;
    if (top != t)
        list();
    else if (old != sel) {
        row(old - top);
        row(sel - top);
    }
}

static void scroll_to(int t)
{
    int most = fn_n > ROWS ? fn_n - ROWS : 0;
    if (t > most)
        t = most;
    if (t < 0)
        t = 0;
    if ((unsigned char)t == top)
        return;
    top = (unsigned char)t;
    list();
    /* (the chosen station stays the one on the screen) */
    if (sel < top)
        select(top);
    else if (sel >= top + ROWS)
        select(top + ROWS - 1);
}

/*---------------------------------------------------------------
  the note under the list, the status bar
 ---------------------------------------------------------------*/
static void note(void)
{
    char t[130];
    seen_song = song_no;
    seen_st = rstate;
    seen_said = said;
    seen_sel = sel;
    t[0] = 0;
    if (said == SAY_ERR)
        strcpy(t, msg);
    else if (rstate != R_OFF) {
        strcpy(t, rstate == R_PLAY ? "Playing: " : "Tuning in: ");
        if (now.tag[T_GAME][0])
            strcat(t, now.tag[T_GAME]);
        else if (cur_st == ST_FOUND || cur_st < n_st) {
            st_name(cur_st);
            strncat(t, ln, 40);
        }
        if (rstate == R_PLAY && now.tag[T_TITLE][0]) {
            strcat(t, ": ");
            strcat(t, now.tag[T_TITLE]);
        }
    } else if (sel < fn_n) {
        get(sel);
        strncpy(t, st.url, 100);
        t[100] = 0;
    }
    clear(0, NOTE_Y, 638, NOTE_Y + 15);
    fit(t, 620, 0);
    ui_text(12, NOTE_Y, sb, 0);
}

static void status(void)
{
    strcpy(seen_msg, fmsg);
    seen_more = fmore;
    clear(0, 465, 638, 479);
    fit(fmsg, 620, 0);
    ui_text(6, 464, sb, 0);
}

static void draw_all(void)
{
    unsigned char i;
    theme_palette();
    hilite = theme.hilite ? theme.hilite : SELECT;
    memcpy(&seen_theme, &theme, sizeof theme);
    window("Find stations", 0);
    pump();
    theme_menus();
    DoMenu((void *)&fbar, 0);
    theme_rect(0, 80, 4, 8, CHROME);
    theme_rect(0, 80, BTN_R, 3, CHROME);
    pump();
    for (i = 0; i < 3; ++i) {
        ui_text(flds[i].lx, ((unsigned int)flds[i].y << 3) + 4, flds[i].label, 1);
        field(i);
        pump();
    }
    ui_text(344, 60, "Order", 1);
    for (i = 0; i < NKEYS; ++i) {
        keyb(i);
        pump();
    }
    ui_text(20, HEAD_Y, "Station", 1);
    ui_text(COUNTRY_X, HEAD_Y, "Country", 1);
    ui_text(RATE_R - ui_width("kbps", 1), HEAD_Y, "kbps", 1);
    list();
    WHorizontalLine(0xFF, 0, 638, LIST_B + 1);
    note();
    status();
}

/*---------------------------------------------------------------
  the commands (the menu's too: GotoFirstMenu closes it)
 ---------------------------------------------------------------*/
static void search(unsigned char more)
{
    farg = more;
    if (!more)
        top = sel = 0;
    said = SAY_NONE;
    far2(fd_bank, fd_search);
    if (!more)
        redo = 1;                       /* (the list emptied) */
}

void f_go(void)
{
    GotoFirstMenu();
    search(0);
}

void f_more(void)
{
    GotoFirstMenu();
    if (fmore)
        search(1);
    else if (!fstate && fn_n)
        strcpy(fmsg, "There are no more stations to get.");
}

void f_play(void)
{
    GotoFirstMenu();
    said = SAY_NONE;
    farg = sel;
    far2(fd_bank, fd_play);
    redo |= 2;
}

void f_stop(void)
{
    GotoFirstMenu();
    said = SAY_NONE;
    if (fstate)
        far2(fd_bank, fd_cancel);
    else if (rstate != R_OFF)
        radio_stop();
    redo |= 2;
}

void f_add(void)
{
    GotoFirstMenu();
    farg = sel;
    far2(fd_bank, fd_add);
}

void f_back(void)
{
    GotoFirstMenu();
    want_back = 1;                      /* (update goes, with no menu open) */
}

void f_quit(void)
{
    GotoFirstMenu();
    far2(ui_bank, m_quit);
}

static void do_key(unsigned char i)
{
    switch (i) {
    case 0: case 1: case 2:
        focus_to(FC_SORT);
        sort_to(i);
        break;
    case K_FIND: f_go(); break;
    case K_PLAY: f_play(); break;
    case K_STOP: f_stop(); break;
    case K_ADD: f_add(); break;
    case K_MORE: f_more(); break;
    case K_BACK: want_back = 1; break;
    }
}

/*---------------------------------------------------------------
  the pointer and the keyboard
 ---------------------------------------------------------------*/
static void pressed(void)
{
    unsigned int y;
    unsigned char i, cx;
    if (mouseData & 0x80)
        return;
    click_at();
    y = clk_y;
    cx = (unsigned char)(clk_x >> 3);
    if (vr_win_hit(&rwin, clk_x, y) == VW_XCLOSE) {
        want_back = 1;
        return;
    }
    if (y >= LIST_Y && y < LIST_B) {
        if (clk_x >= BAR_X) {           /* (above the thumb a page back, below it a page on) */
            if (fn_n > ROWS)
                scroll_to((int)top + ((unsigned long)(y - LIST_Y) * fn_n / (ROWS * ROW_H) < top ? 1 - ROWS : ROWS - 1));
            return;
        }
        i = (unsigned char)(top + (y - LIST_Y) / ROW_H);
        if (i >= fn_n)
            return;
        if (i == sel && focus == FC_LIST && dblClickCount) {
            dblClickCount = 0;
            f_play();
            return;
        }
        select(i);
        dblClickCount = CLICK_COUNT;
        return;
    }
    y >>= 3;
    for (i = 0; i < 3; ++i)
        if (cx >= flds[i].x && cx < flds[i].x + flds[i].w && (unsigned char)(y - flds[i].y) < 3) {
            focus_to(i);
            return;
        }
    for (i = 0; i < NKEYS; ++i)
        if (cx >= keys[i].x && cx < keys[i].x + keys[i].w && (unsigned char)(y - keys[i].y) < 3) {
            do_key(i);
            return;
        }
}

/* a key for the field with the cursor */
static void type(unsigned char k, unsigned char arrow)
{
    char *s = fq[focus];
    unsigned char n = strlen(s);
    if (k == KEY_LEFT && arrow) {
        if (cur)
            --cur;
    } else if (k == KEY_RIGHT) {
        if (cur < n)
            ++cur;
    } else if (k == KEY_HOME)
        cur = 0;
    else if (k == KEY_END)
        cur = n;
    else if (k == KEY_LEFT || k == KEY_DELETE) {
        if (k == KEY_LEFT) {
            if (!cur)
                return;
            --cur;
        }
        if (cur < n)
            memmove(s + cur, s + cur + 1, n - cur);
    } else if ((k >= ' ' && k < 0x7F) || k >= 0xA0) {
        if (n >= flds[focus].max || ui_width(s, 0) + 12 > ((unsigned int)flds[focus].w - 2) << 3)
            return;
        memmove(s + cur + 1, s + cur, n + 1 - cur);
        s[cur++] = k;
    } else
        return;
    field(focus);
}

static void key(void)
{
    unsigned char k = keyData, m = keyDataMods, arrow = m & KEYM_ARROW;
    if (menuNumber)
        return;
    if (k == (SHORTCUT | 'q') && (m & 12))
        f_quit();
    else if ((m & 2) && !arrow && k < ' ')      /* (Ctrl + a letter: the menu's, the kernel's work) */
        return;
    else if (k == KEY_ESC) {
        if (fstate)
            f_stop();
        else
            want_back = 1;
    } else if (k == KEY_TAB)
        focus_to((unsigned char)((focus + 1) % 5));
    else if (k == 0x18)                 /* (Shift+Tab's ISO code) */
        focus_to((unsigned char)((focus + 4) % 5));
    else if (k == KEY_UP)
        select((int)sel - (focus == FC_LIST));
    else if (k == KEY_DOWN)
        select((int)sel + (focus == FC_LIST));
    else if (k == KEY_PGUP)
        select((int)sel - ROWS);
    else if (k == KEY_PGDN)
        select((int)sel + ROWS);
    else if (k == CR) {
        if (focus == FC_LIST)
            f_play();
        else
            f_go();
    } else if (focus < FC_SORT)
        type(k, arrow);
    else if (focus == FC_SORT) {
        if (k == ' ' || k == KEY_RIGHT)
            sort_to((unsigned char)((fsort + 1) % 3));
        else if (k == KEY_LEFT)
            sort_to((unsigned char)((fsort + 2) % 3));
    } else if (k == KEY_HOME)
        select(0);
    else if (k == KEY_END)
        select(255);
    else if (k == KEY_INSERT || k == 'a' || k == 'A')
        f_add();
    else if (k == 'm' || k == 'M')
        f_more();
    else if (k == ' ') {
        if (rstate != R_OFF)
            f_stop();
        else
            f_play();
    }
}

/*---------------------------------------------------------------
  the main loop
 ---------------------------------------------------------------*/
static unsigned int last_tick;

static void update(void)
{
    signed char w;
    radio_poll();
    if (back_aside())
        draw_all();
#ifdef RD_TEST
    far2(test_bank, rd_test_tick);
#endif
    far2(fd_bank, fd_poll);
    if ((unsigned int)(eng_ticks - last_tick) < 3)
        return;
    last_tick = eng_ticks;
    asm("sei");
    w = (signed char)mouseWheel;
    mouseWheel = 0;
    asm("cli");
    if (menuNumber)
        return;
    if (want_back) {
        want_back = 0;
        if (fstate)
            far2(fd_bank, fd_cancel);
        LOG("RD FIND CLOSED", 0);
        far2(ui_bank, ui_back);         /* (its overlay is appBank again) */
        return;
    }
    if (redo & 1)
        list();
    if (drawn < fn_n) {                 /* (stations come: each shown as it does) */
        while (drawn < fn_n) {
            if (drawn >= top && drawn < top + ROWS) {
                row(drawn - top);
                pump();
            }
            ++drawn;
        }
        bar();
        if (!sel)
            redo |= 2;
    }
    if ((redo & 2) || seen_song != song_no || seen_st != rstate || seen_said != said || seen_sel != sel)
        note();
    redo = 0;
    if (strcmp(seen_msg, fmsg))
        status();
    if (w)
        scroll_to((int)top + 3 * w);
}

void find_open(void)
{
    static unsigned char been;
    appBank = find_bank;
    if (!been) {
        been = 1;
        ui_menus(fnames, 1, (unsigned int **)flefts, (unsigned int **)frights, flongest, &fbar.right, barx, barl);
    }
    want_back = redo = 0;
    focus = 0;
    cur = strlen(fq[0]);
    if (!fstate && !fn_n)
        strcpy(fmsg, "Return: the popular stations, or type what to look for. The music stops.");
    otherPressVec = VR_FN(pressed);
    keyVector = VR_FN(key);
    appMain = VR_FN(update);
    if (rstate == R_OFF && !fn_n)       /* (nothing plays: the popular ones at once) */
        search(0);
    draw_all();
    LOG("RD FIND OPEN", 0);
}
