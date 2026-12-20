/*
 * ui.c -- Veranda Radio's window (overlay 1, mapped for good as appBank):
 * Veranda Look 3 "Sunroom", as MIDI Player (apps/midiplay/ui.c, whose
 * toolbar keys, slider and title band it follows): the menu bar, the title
 * band, a toolbar (Previous, Play or Pause, Stop, Next, Shuffle, the
 * volume), the stations at the left, now playing at the right (the song's
 * tags, the time, the track of a pack, the chips, the buffer), a meter for
 * each of the YM2151's 8 voices and the PSG's 16 below, and the status bar
 * (what the radio does, which modem).
 *
 * Drawing is on the foreground only; while a song plays no fill reaches
 * the screen's last column (the kernel fills whole rows with the
 * interrupt off: V206).
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrwin.h>
#include <theme.h>
#include "../sysui/sysui.h"
#include <vrnet.h>
#include "ui.h"
#include "net.h"

#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVERLAY1")
#pragma data-name ("OVL1DATA")
#pragma bss-name ("OVL1BSS")

#define TOOL_Y     32
#define KEY_T      33
#define KEY_B      53
#define PIC_Y      38
#define HEAD_Y     56
#define LIST_Y     72
#define ROW_H      16
#define LIST_N     10
#define LIST_W     32
#define DIV_X      275
#define NOW_X      288
#define PANEL_B    231
#define MET_TOP    31           /* the meters: card rows 31-46 (16 levels) */
#define MET_N      16
#define FM_X       2            /* the YM2151's: 8 of 3 cards, a card apart */
#define PSG_X      36           /* the PSG's: 16 of 2 cards, a card apart (some fall off: 14 shown) */

static unsigned char top, sel;

/*---------------------------------------------------------------
  the toolbar: MIDI Player's keys and slider (its signs, pics.h)
 ---------------------------------------------------------------*/
#define PIC_H 11              /* (MIDI Player's signs, pics.h: menus.c has them in main RAM) */
#define PIC_PREV 0
#define PIC_PLAY 1
#define PIC_PAUSE 2
#define PIC_STOP 3
#define PIC_NEXT 4
#define PIC_SPEAKER 5
#define PIC_MUTE 6
#define PIC_ONWARD 7
#define PIC_FIND 0xFF           /* (V1080) menus.c's */
struct tkey { unsigned char x, w, pic; const char *t; };
enum { T_PREV, T_PLAY, T_STOP, T_NEXT, T_FIND, T_SHUF, NT };
static const struct tkey tkeys[NT] = {
    { 1, 4, PIC_PREV, 0 }, { 6, 4, PIC_PLAY, 0 }, { 11, 4, PIC_STOP, 0 }, { 16, 4, PIC_NEXT, 0 },
    { 50, 17, PIC_FIND, "Find stations" }, { 68, 11, PIC_ONWARD, "Shuffle" } };
#define VOL_C      24
#define VOL_X0     224
#define VOL_STEP   11
#define VOL_END    (VOL_X0 + 10 * VOL_STEP)
static unsigned char flash_k = 0xFF, flash_n, dragging;

static void key_inv(unsigned char i)
{
    unsigned int l = (unsigned int)tkeys[i].x << 3, r = l + ((unsigned int)tkeys[i].w << 3) - 1;
    WInvertRectangle(l + 2, KEY_T + 2, r - 2, KEY_B - 3);
}

static void tool(unsigned char i)
{
    const struct tkey *k = &tkeys[i];
    unsigned char on = i == T_SHUF && shuffle, pic = k->pic;
    if (i == T_PLAY && rstate != R_OFF && !paused)
        pic = PIC_PAUSE;
    keybox(k->x, k->w, TOOL_Y >> 3, on || i == T_PLAY ? hilite : PAPER);
    WBitmapUp(pic == PIC_FIND ? (void *)pic_find : (void *)rd_pics[pic], k->x + 1, 2, PIC_Y, PIC_H | 0x8000);
    if (k->t)
        ui_text(((unsigned int)k->x << 3) + 28, KEY_T + 2, k->t, on);
    if (i == flash_k)
        key_inv(i);
}

static void slider(void)
{
    unsigned int k = VOL_X0 + VOL_STEP * volume;
    char t[8];
    clear(VOL_C * 8, TOOL_Y, VOL_END + 40, TOOL_Y + 22);
    WBitmapUp((void *)rd_pics[volume ? PIC_SPEAKER : PIC_MUTE], VOL_C, 2, PIC_Y, PIC_H | 0x8000);
    WFrameRectangle(0xFF, VOL_X0 - 3, 41, VOL_END + 3, 45);
    SetPattern(1);
    WRectangle(VOL_X0 - 3, 42, k, 44);
    clear(k - 4, 35, k + 4, 51);
    ui_rframe(k - 5, 35, k + 5, 51);
    WVerticalLine(0xFF, k - 2, 40, 46);
    WVerticalLine(0xFF, k, 40, 46);
    WVerticalLine(0xFF, k + 2, 40, 46);
    ui_num(t, volume);
    ui_text(VOL_END + 14, KEY_T + 2, t, 1);
}

static void toolbar(void)
{
    unsigned char i;
    clear(0, TOOL_Y, 638, TOOL_Y + 22);
    theme_rect(0, 80, TOOL_Y >> 3, 3, CHROME);
    for (i = 0; i < NT; ++i)
        tool(i);
    slider();
}

static unsigned char tool_at(unsigned int x)
{
    unsigned char i;
    x >>= 3;
    for (i = 0; i < NT; ++i)
        if (x >= tkeys[i].x && x < tkeys[i].x + tkeys[i].w)
            return i;
    return 0xFF;
}

static void flash(unsigned char i)
{
    if (flash_k != 0xFF)
        key_inv(flash_k);
    flash_k = i;
    flash_n = 3;
    key_inv(i);
}

/*---------------------------------------------------------------
  the title band, the status bar
 ---------------------------------------------------------------*/
static void title(void)
{
    unsigned int w;
    if (cur_st < n_st || cur_st == ST_FOUND) {
        st_name(cur_st);
        fit(ln, 400, 1);
    } else
        strcpy(sb, "Veranda Radio");
    clear(0, 16, 638, 30);
    WFrameRectangle(0xFF, 622, 19, 632, 29);
    WDrawLine(DRAW_INK, 624, 21, 630, 27);
    WDrawLine(DRAW_INK, 630, 21, 624, 27);
    w = ui_width(sb, 1);
    ui_text((639 - w) >> 1, 16, sb, 1);
}

static unsigned char seen_fw = 0xFF, seen_state = 0xFF, seen_said = 0xFF, seen_paused;

static void status(void)
{
    const char *l, *r;
    unsigned int w;
    if (said == SAY_ERR)
        l = msg;
    else if (rstate == R_OFF)
        l = n_st ? "Stopped. Double-click a station to tune in." : "No stations: see the manual's Radio page.";
    else if (rstate == R_TUNING)
        l = "Tuning in...";
    else
        l = paused ? "Paused" : "Playing";
    if (!net_on)
        r = "No Wi-Fi card: songs on the card only";
    else if (fw == FW_VCHIP)
        r = "Modem: Veranda Zimodem (chip music)";
    else if (fw == FW_NONE)
        r = "Modem: Zimodem (MIDI and ZSM)";
    else
        r = "Modem: looking...";
    clear(0, 465, 638, 479);
    w = ui_width(r, 0);
    ui_text(631 - w, 464, r, 0);
    fit(l, 631 - w - 22, 0);
    ui_text(6, 464, sb, 0);
    seen_fw = fw;
    seen_state = rstate;
    seen_said = said;
    seen_paused = paused;
}

/*---------------------------------------------------------------
  the stations
 ---------------------------------------------------------------*/

static void heads(void)
{
    char t[8];
    clear(0, HEAD_Y, 638, HEAD_Y + 15);
    theme_rect(0, 34, HEAD_Y >> 3, 2, CHROME);
    theme_rect(35, 45, HEAD_Y >> 3, 2, CHROME);
    theme_rect(34, 1, HEAD_Y >> 3, 22, PAPER);
    WVerticalLine(0xFF, DIV_X, HEAD_Y, PANEL_B);
    ui_text(8, HEAD_Y, "Stations", 1);
    ui_num(t, n_st);
    ui_text(260 - ui_width(t, 0), HEAD_Y, t, 0);
    ui_text(NOW_X, HEAD_Y, "Now playing", 1);
}

static void list_row(unsigned char r)
{
    unsigned char e = (unsigned char)(top + r), pl;
    unsigned int y = LIST_Y + r * ROW_H;
    clear(0, y, LIST_W * 8 - 1, y + ROW_H - 1);
    theme_rect(0, LIST_W, (LIST_Y >> 3) + 2 * r, 2, e == sel && e < n_st ? hilite : PAPER);
    if (e >= n_st)
        return;
    pl = e == cur_st && rstate != R_OFF;
    if (pl)
        WBitmapUp((void *)pic_playing, 0, 1, y + 4, 8);
    WBitmapUp((void *)pic_radio, 1, 1, y + 4, 8);
    st_name(e);
    fit(ln, LIST_W * 8 - 24, pl);
    ui_text(20, y, sb, pl);
}

static void list_draw(void)
{
    unsigned char r;
    for (r = 0; r < LIST_N; ++r) {
        list_row(r);
        pump();
    }
    sbar(LIST_W * 8, LIST_Y, LIST_N * ROW_H, n_st, LIST_N, top);
}

static void select_st(int e)
{
    unsigned char old = sel, t = top;
    if (!n_st)
        return;
    if (e < 0)
        e = 0;
    if (e >= n_st)
        e = n_st - 1;
    sel = (unsigned char)e;
    if (sel < top)
        top = sel;
    else if (sel >= top + LIST_N)
        top = sel - LIST_N + 1;
    if (top != t)
        list_draw();
    else {
        if (old >= top && old < top + LIST_N)
            list_row(old - top);
        list_row(sel - top);
    }
}

static void scroll_to(int t)
{
    int most = n_st > LIST_N ? n_st - LIST_N : 0;
    if (t > most)
        t = most;
    if (t < 0)
        t = 0;
    if ((unsigned char)t == top)
        return;
    top = (unsigned char)t;
    list_draw();
}

/*---------------------------------------------------------------
  now playing
 ---------------------------------------------------------------*/
static unsigned char seen_song = 0xFF;
static unsigned long seen_secs = 0xFFFFFFFFUL;
static unsigned char seen_buf = 0xFF;

static void line(unsigned int y, const char *label, const char *s, unsigned char bold)
{
    pump();
    clear(NOW_X, y, 636, y + 15);
    if (label)
        ui_text(NOW_X, y, label, 0);
    fit(s, 636 - NOW_X - 84, bold);
    ui_text(NOW_X + 84, y, sb, bold);
}

static char *mmss(char *p, unsigned long s)
{
    p = ui_num(p, s / 60);
    *p++ = ':';
    *p++ = '0' + (unsigned char)(s % 60) / 10;
    *p++ = '0' + (unsigned char)(s % 60) % 10;
    *p = 0;
    return p;
}

static void now_time(void)
{
    char t[40], *p;
    unsigned long s = play_secs();
    seen_secs = s;
    p = mmss(t, s);
    if (now.len) {
        strcpy(p, " of ");
        mmss(p + 4, now.len);
    }
    line(168, "Time", rstate == R_PLAY ? t : "", 1);
}

static void now_buf(void)
{
    char t[16], *p;
    seen_buf = buffered();
    p = ui_num(t, seen_buf);
    strcpy(p, " %");
    line(216, "Buffer", rstate == R_PLAY && (eng_mode & 1) ? t : "", 0);
}

static void now_song(void)
{
    char t[64], *p;
    unsigned char on = rstate != R_OFF;
    seen_song = song_no;
    line(LIST_Y, "Title", on ? now.tag[T_TITLE] : "", 1);
    line(LIST_Y + 16, eng_mode == E_PCM ? "Station" : "Game", on ? now.tag[T_GAME] : "", 0);
    line(LIST_Y + 32, "System", on ? now.tag[T_SYSTEM] : "", 0);
    line(LIST_Y + 48, "Composer", on ? now.tag[T_COMPOSER] : "", 0);
    t[0] = 0;
    if (on && now.tracks) {
        strcpy(t, "Track ");
        p = ui_num(t + 6, now.track);
        strcpy(p, " of ");
        ui_num(p + 4, now.tracks);
    }
    line(LIST_Y + 64, "Track", t, 0);
    t[0] = 0;
    if (on && (now.chips & 1)) {
        strcpy(t, "YM2151");
        if (now.ycl && now.ycl != 3579545UL)
            strcat(t, " (retuned)");
    }
    if (on && (now.chips & 2))
        strcat(t, t[0] ? ", SN76489 on the PSG" : "SN76489 on the PSG");
    if (on && eng_mode == E_MIDI)
        strcpy(t, "YM2151 (MIDI)");
    if (on && eng_mode == E_PCM)        /* (V960) internet radio: the stream's rate, VERA's */
        strcpy(t, now.tag[T_DATE]);
    line(184, "Chips", t, 0);
    line(200, "File", on ? now.tag[T_FILE] : "", 0);
    now_time();
    now_buf();
}

/*---------------------------------------------------------------
  the meters: 16 levels, the colour map's cards
 ---------------------------------------------------------------*/
static unsigned char lv[24], shown[24];

/* a meter drawn whole when its level changes (paper above, then red,
   yellow and green bands: 4 ColorRects at most), so that it never keeps a
   segment it no longer has */
static void meter(unsigned char i, unsigned char to)
{
    unsigned char x, w, k;
    if (to == shown[i])
        return;
    if (i < 8) {
        x = FM_X + i * 4;
        w = 3;
    } else {
        x = PSG_X + (i - 8) * 3;
        w = 2;
        if (x + w > 79)
            return;
    }
    shown[i] = to;
    if (to < MET_N)
        theme_rect(x, w, MET_TOP, MET_N - to, PAPER);
    if (to > 13)
        theme_rect(x, w, MET_TOP + MET_N - to, to - 13, RED);
    if (to > 9) {
        k = to < 13 ? to : 13;
        theme_rect(x, w, MET_TOP + MET_N - k, k - 9, YELLOW);
    }
    k = to < 9 ? to : 9;
    if (k)
        theme_rect(x, w, MET_TOP + MET_N - k, k, GREEN);
}

static void meters_frame(void)
{
    unsigned char i;
    char t[4];
    clear(0, 232, 638, 463);
    theme_rect(0, 80, 29, 29, PAPER);
    WHorizontalLine(0xFF, 0, 638, 232);
    ui_text(8, 236, "YM2151 (FM)", 1);
    ui_text(PSG_X * 8, 236, "VERA PSG", 1);
    for (i = 0; i < 8; ++i) {
        pump();
        ui_num(t, i + 1);
        ui_text((FM_X + i * 4) * 8 + 8, MET_TOP * 8 + MET_N * 8 + 2, t, 0);
    }
    for (i = 0; i < 14; ++i) {
        pump();
        ui_num(t, i + 1);
        ui_text((PSG_X + i * 3) * 8 + (i < 9 ? 4 : 0), MET_TOP * 8 + MET_N * 8 + 2, t, 0);
    }
    memset(shown, 0, sizeof shown);
}

static void meters_tick(void)
{
    unsigned char i, k, v;
    for (i = 0; i < 8; ++i) {
        if (eng_mode == E_MIDI)
            k = ymnote[i];
        else
            k = ym_kon[i];
        if (vu_ym[i]) {
            vu_ym[i] = 0;
            lv[i] = MET_N;
        } else if (k) {
            if (lv[i] > 9)
                --lv[i];
            else if (!lv[i])
                lv[i] = MET_N;
        } else
            lv[i] = lv[i] > 3 ? lv[i] - 3 : 0;
        if (rstate != R_PLAY || paused)
            lv[i] = 0;
        meter(i, lv[i]);
    }
    for (i = 0; i < 16; ++i) {
        v = eng_mode == E_STREAM && rstate == R_PLAY && !paused ? (psg_sh[i * 4 + 2] & 0x3F) >> 2 : 0;
        if (v > MET_N)
            v = MET_N;
        if (v < lv[8 + i])
            v = lv[8 + i] > 2 ? lv[8 + i] - 2 : 0;
        lv[8 + i] = v;
        meter(8 + i, v);
    }
}

/*---------------------------------------------------------------
  the commands
 ---------------------------------------------------------------*/
static void menu_marks(void);

static unsigned char want_find;         /* (V1080) Find stations asked for: opened by update, with no menu open */

static void play_toggle(void)
{
    if (rstate == R_OFF) {
        if (n_st)
            tune(sel);
    } else
        radio_pause(!paused);
    tool(T_PLAY);
}

static void volume_to(signed char v)
{
    if (v < 0)
        v = 0;
    if (v > 10)
        v = 10;
    if ((unsigned char)v == volume)
        return;
    radio_volume((unsigned char)v);
    slider();
}

static void shuffle_toggle(void)
{
    shuffle = !shuffle;
    tool(T_SHUF);
    menu_marks();
}

static void do_tool(unsigned char t)
{
    if (t == 0xFF)
        return;
    flash(t);
    switch (t) {
    case T_PREV: radio_next(-1); break;
    case T_PLAY: play_toggle(); break;
    case T_STOP: radio_stop(); break;
    case T_NEXT: radio_next(1); break;
    case T_FIND: want_find = 1; break;
    case T_SHUF: shuffle_toggle(); break;
    }
}

static void tune_sel(void)
{
    unsigned char was = cur_st;
    said = SAY_NONE;
    tune(sel);
    if (was < n_st && was >= top && was < top + LIST_N)
        list_row(was - top);
    list_row(sel - top);
    title();
}

/*---------------------------------------------------------------
  the menus
 ---------------------------------------------------------------*/
static void menu_marks(void)
{
    char *p;
    unsigned int k = (hq_rate * 381U + 50) / 100;                /* (VERA's rate x 381.47 Hz, in 100 Hz) */
    mplay.i[6].text = shuffle ? t_sh1 : t_sh0;
    p = ui_num(t_rate + 17, k / 10);
    if (k % 10 && hq_rate != HQ_VRATE) {    /* (16 kHz: 16.0) */
        *p++ = '.';
        *p++ = '0' + k % 10;
    }
    strcpy(p, " kHz");
    strcpy(t_fmt + 9, hq_fmt == 1 ? "4-bit" : hq_fmt == 2 ? "8-bit" : "16-bit");
}

static void hq_chosen(void)
{
    hq_down = 0;
    far2(hq_bank, hq_save);
    menu_marks();
    hq_leave();
}

/* (V1105) the samples: 4-bit IMA ADPCM, 8-bit, 16-bit PCM, the next one */
void m_fmt(void)
{
    GotoFirstMenu();
    hq_fmt = hq_fmt == 3 ? 1 : hq_fmt + 1;
    hq_chosen();
}

/* (V1100) the internet stations' rate over the fast link: the next one;
   a station playing over it asked again at once (as after a box) */
void m_rate(void)
{
    unsigned char i = 0;
    GotoFirstMenu();
    while (i < HQ_PICKS - 1 && hq_rates[i] != hq_rate)
        ++i;
    hq_rate = hq_rates[i == HQ_PICKS - 1 ? 0 : i + 1];
    hq_chosen();
}

void m_about(void)
{
    /* (a box stops the interrupt's tick and the main loop, V68: the
       music is paused for it, so that no note hangs) */
    unsigned char p = rstate == R_PLAY && !paused;
    GotoFirstMenu();
    if (p)
        radio_pause(1);
    hq_leave();
    ui_message("Veranda Radio 1.1: chip music, ZSM, MIDI and MP3 stations.",
               "MIDI by Melodius (c) 2023 MooingLemur. MIT licence.");
    if (p)
        radio_pause(0);
}

void m_quit(void)
{
    GotoFirstMenu();
    LOG("RD QUIT", 0);
#ifdef RD_TEST
    {
        extern void rd_test_quit(void);
        far2(test_bank, rd_test_quit);
    }
#endif
    radio_stop();
    hq_leave();
    eng_irq_off();
    net_stop();
    EnterDeskTop();
}

void m_play(void) { GotoFirstMenu(); play_toggle(); }
void m_stop(void) { GotoFirstMenu(); radio_stop(); }
void m_next(void) { GotoFirstMenu(); radio_next(1); }
void m_prev(void) { GotoFirstMenu(); radio_next(-1); }
void m_loud(void) { GotoFirstMenu(); volume_to((signed char)volume + 1); }
void m_soft(void) { GotoFirstMenu(); volume_to((signed char)volume - 1); }
void m_shuf(void) { GotoFirstMenu(); shuffle_toggle(); }
void m_tune(void) { GotoFirstMenu(); if (n_st) tune_sel(); }
void m_find(void) { GotoFirstMenu(); want_find = 1; }
void m_remove(void)                     /* (V1082) the station chosen out of the user's list */
{
    char t[60];
    unsigned char p = rstate == R_PLAY && !paused, ok;
    GotoFirstMenu();
    if (sel >= n_st)
        return;
    strcpy(t, "Remove ");
    st_name(sel);
    strncat(t, ln, 50);
    if (p)
        radio_pause(1);                 /* (as m_about) */
    hq_leave();
    ok = ui_confirm(t, "from your list of stations?");
    if (p)
        radio_pause(0);
    if (!ok)
        return;
    farg = sel;
    far2(fd_bank, fd_remove);
    strncpy(msg, fmsg, sizeof msg - 1);
    said = SAY_ERR;                     /* (the status bar says how it went) */
    if (sel >= n_st && sel)
        --sel;
    if (top > sel || n_st <= LIST_N)
        top = 0;
    heads();
    list_draw();
    title();
    status();
}
void m_read(void)
{
    GotoFirstMenu();
    radio_stop();
    stations_read();
    top = sel = 0;
    cur_st = 0xFF;
    heads();
    list_draw();
    title();
}

/*---------------------------------------------------------------
  the pointer and the keys
 ---------------------------------------------------------------*/
static signed char vol_at(unsigned int x)
{
    return (signed char)(((int)x - VOL_X0 + VOL_STEP / 2 + VOL_STEP) / VOL_STEP - 1);
}

static void pressed(void)
{
    unsigned int x, y;
    unsigned char e;
    if (mouseData & 0x80)
        return;
    click_at();
    x = clk_x;
    y = clk_y;
    if (vr_win_hit(&rwin, x, y) == VW_XCLOSE) {
        m_quit();
        return;
    }
    if (y >= TOOL_Y && y < HEAD_Y) {
        if (x >= VOL_C * 8 && x < VOL_END + 12) {
            volume_to(vol_at(x));
            dragging = 1;
        } else
            do_tool(tool_at(x));
        return;
    }
    if (y < LIST_Y || y >= LIST_Y + LIST_N * ROW_H)
        return;
    if (x >= LIST_W * 8 && x < LIST_W * 8 + 16) {
        if (n_st > LIST_N)          /* (above the thumb a page back, below it a page on) */
            scroll_to((int)top + ((unsigned long)(y - LIST_Y) * n_st / (LIST_N * ROW_H) < top ? -(LIST_N - 1) : LIST_N - 1));
        return;
    }
    if (x >= LIST_W * 8)
        return;
    e = (unsigned char)(top + (y - LIST_Y) / ROW_H);
    if (e >= n_st)
        return;
    if (e == sel && dblClickCount) {
        dblClickCount = 0;
        tune_sel();
        return;
    }
    select_st(e);
    dblClickCount = CLICK_COUNT;
}

static void key(void)
{
    unsigned char k = keyData;
    if (menuNumber)
        return;
    if (k == ' ')
        do_tool(T_PLAY);
    else if (k == KEY_RIGHT)
        do_tool(T_NEXT);
    else if (k == KEY_LEFT && (keyDataMods & KEYM_ARROW))
        do_tool(T_PREV);
    else if (k == KEY_ESC)
        do_tool(T_STOP);
    else if (k == '+' || k == '=')
        volume_to((signed char)volume + 1);
    else if (k == '-')
        volume_to((signed char)volume - 1);
    else if (k == 's' || k == 'S')
        do_tool(T_SHUF);
    else if (k == (SHORTCUT | 'q') || (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2))
        m_quit();
    else if (k == KEY_UP)
        select_st((int)sel - 1);
    else if (k == KEY_DOWN)
        select_st((int)sel + 1);
    else if (k == KEY_HOME)
        select_st(0);
    else if (k == KEY_END)
        select_st(255);
    else if (k == CR && n_st)
        tune_sel();
    else if (k == 'f' || k == 'F')
        do_tool(T_FIND);
    else if (k == KEY_DELETE)
        m_remove();
}

/*---------------------------------------------------------------
  the window whole
 ---------------------------------------------------------------*/
static void draw_all(void)
{
    theme_palette();
    hilite = theme.hilite ? theme.hilite : SELECT;
    memcpy(&seen_theme, &theme, sizeof theme);
    window("Veranda Radio", 3);
    theme_menus();
    pump();
    DoMenu((void *)&mbar, 0);
    title();
    pump();
    toolbar();
    pump();
    heads();
    list_draw();
    meters_frame();
    now_song();
    status();
}

static unsigned int last_tick;
static unsigned char inbox;

static void update(void)
{
    signed char w;
    radio_poll();
    if (inbox) {
#ifdef RD_TEST
        far2(test_bank, rd_test_inbox);
#endif
        return;
    }
    if (back_aside())
        draw_all();
#ifdef RD_TEST
    far2(test_bank, rd_test_tick);
#endif
    if (want_find && !menuNumber) {
        want_find = 0;
        far2(find_bank, find_open);     /* (its overlay is appBank from here, until ui_back) */
        return;
    }
    if (dragging) {
        if (mouseData & 0x80)
            dragging = 0;
        else
            volume_to(vol_at(mouseXPos));
    }
    if (said == SAY_FW && !menuNumber) {
        said = SAY_NONE;
        inbox = 1;
#ifdef RD_TEST
        {
            extern unsigned char t_boxt;
            extern void t_boxhook(void);
            t_boxt = 1;
            mouseSource = (unsigned int)t_boxhook;
        }
#endif
        ui_message("Veranda Radio needs the optional Veranda Zimodem firmware",
                   "for chip music (VGM and packs). The manual's Radio page says how.");
        inbox = 0;
        LOG("RD BOX CLOSED", 0);
    }
    if ((unsigned int)(eng_ticks - last_tick) < 3)
        return;
    last_tick = eng_ticks;
    asm("sei");
    w = (signed char)mouseWheel;
    mouseWheel = 0;
    asm("cli");
    if (flash_n && !--flash_n) {
        key_inv(flash_k);
        flash_k = 0xFF;
    }
    if (menuNumber)
        return;
    if (seen_song != song_no || seen_state != rstate || seen_paused != paused) {
        if (seen_state != rstate)
            list_draw();
        now_song();
        tool(T_PLAY);
        title();
    }
    if (seen_state != rstate || seen_fw != fw || seen_said != said || seen_paused != paused)
        status();
    if (rstate == R_PLAY && play_secs() != seen_secs)
        now_time();
    if (rstate == R_PLAY && (eng_mode & 1) && buffered() != seen_buf)
        now_buf();
    meters_tick();
    if (w)
        scroll_to((int)top + 3 * w);
}

/* (V1050: from main.c, for main RAM) */
unsigned char buffered(void)
{
    if (eng_mode == E_PCM)              /* (V960) the internet radio's ring: its pages */
        return (unsigned char)((unsigned char)(pcm_head - pcm_tail) * 100U / pcm_pages);
    return (unsigned char)(((unsigned long)ring_used() * 100) / RING);
}

void radio_volume(unsigned char v)
{
    volume = v > 10 ? 10 : v;
    eng_volume(volume);
}

static void vectors(void)
{
    otherPressVec = VR_FN(pressed);
    keyVector = VR_FN(key);
    appMain = VR_FN(update);
}

/* (V1080) from Find stations */
void ui_back(void)
{
    appBank = ui_bank;
    flash_k = 0xFF;
    flash_n = 0;
    dragging = 0;
    if (sel >= n_st)
        sel = top = 0;
    vectors();
    draw_all();
}

void ui_start(void)
{
    unsigned char k = LoadFont(strcpy(ln, "Gate Sans"), 12);  /* (V503) the UI font's design with $A0-$FF: Polish in the
                                                                 tags (V1050: its name in main RAM, where the kernel reads it) */
    if (k != FONT_NONE) {
        ui_fnt = k;
        LOG("RD FONT GATE SANS", 0);
    }
    eng_init();
    eng_irq_on();
    stations_read();
    net_resend_on();                    /* (V1050: a packet lost or damaged on the line asked again) */
    net_on = net_start(0, 576) == NET_OK;
    if (!net_on)
        fw = FW_NONE;
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    theme_load();
    far2(hq_bank, hq_cfg);               /* (V1100: the rate chosen) */
    ui_menus(barnames, 3, (unsigned int **)lefts, (unsigned int **)rights, longest, &mbar.right, barx, barl);
    menu_marks();
    draw_all();
    net_aside = net_on ? (unsigned int)asideVector : 0;
    asideVector = VR_FN(aside);
    vectors();
#ifdef RD_TEST
    far2(test_bank, rd_test_start);
#endif
}

#ifdef RD_TEST
void t_tune_g(void) { sel = t_arg; tune_sel(); }
void t_remove_g(void)
{
    extern unsigned char t_boxt;
    extern void t_boxhook(void);
    t_boxt = 1;
    mouseSource = (unsigned int)t_boxhook;     /* (Return closes the box) */
    sel = t_arg;
    m_remove();
}
void t_redraw(void) { heads(); list_draw(); meters_frame(); now_song(); }
void t_quit(void) { m_quit(); }
void t_dark_g(void)
{
    unsigned char on = t_arg;
    unsigned char p[PREFS_SIZE];
    SysPrefs(PREFS_GET, p);
    p[PREFS_LOOK] = on ? p[PREFS_LOOK] | LOOK_DARK : p[PREFS_LOOK] & ~LOOK_DARK;
    SysPrefs(PREFS_SET, p);
    theme_load();
    draw_all();
}
#endif
