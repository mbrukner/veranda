/*
 * menus.c -- what of Veranda Radio's window the kernel reads, in main RAM:
 * the menus (their structures and texts) and the toolbar's signs for
 * WBitmapUp. The kernel runs in its own RAM banks, so it cannot read an
 * overlay's $A000-$BFFF (ui.c, overlay 1); the routines the menus call are
 * ui.c's (overlay 1 is appBank, mapped when the kernel calls them).
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include "../midiplay/pics.h"
#include "ui.h"
#include "net.h"

const unsigned char (*const rd_pics)[22] = pics;
const unsigned char pic_radio[9] = { 0x88, 0x04, 0x08, 0x7F, 0x41, 0x55, 0x41, 0x7F, 0x00 };
const unsigned char pic_playing[9] = { 0x88, 0x40, 0x60, 0x70, 0x78, 0x70, 0x60, 0x40, 0x00 };

#define IH 14
const char t_sh0[] = "\x1f" "Shuffle: off\tS", t_sh1[] = "\x1f" "Shuffle: on\tS";
const unsigned char hq_rates[HQ_PICKS] = { HQ_VRATE, 58, 64, 84, 116, 128 };
unsigned char hq_rate = HQ_VRATE, hq_down, hq_fmt = 1;
char t_rate[] = "\x1f" "Internet sound: 48.8 kHz";
char t_fmt[] = "Samples: 16-bit";
struct menu4 mapp = { 14, 14 + 4 * IH, 0, 0, VERTICAL | 4, {
    { "About Veranda Radio...", MENU_ACTION, m_about }, { t_rate, MENU_ACTION, m_rate },
    { t_fmt, MENU_ACTION, m_fmt }, { "\x1f" "Quit\tCtrl Q", MENU_ACTION, m_quit } } };
struct menu7 mplay = { 14, 14 + 7 * IH, 0, 0, VERTICAL | 7, {
    { "Play or pause\tSpace", MENU_ACTION, m_play }, { "Stop\tEsc", MENU_ACTION, m_stop },
    { "Next\tRight", MENU_ACTION, m_next }, { "Previous\tLeft", MENU_ACTION, m_prev },
    { "\x1f" "Volume up\t+", MENU_ACTION, m_loud }, { "Volume down\t-", MENU_ACTION, m_soft },
    { t_sh0, MENU_ACTION, m_shuf } } };
struct menu4 mst = { 14, 14 + 4 * IH, 0, 0, VERTICAL | 4, {
    { "Tune in\tReturn", MENU_ACTION, m_tune }, { "Find stations...\tCtrl F", MENU_ACTION, m_find },
    { "\x1f" "Remove from the list...\tDel", MENU_ACTION, m_remove },
    { "Read the stations again", MENU_ACTION, m_read } } };
struct menu3 mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 3, {
    { "Radio", SUB_MENU, &mapp }, { "Play", SUB_MENU, &mplay }, { "Stations", SUB_MENU, &mst } } };
const char *const barnames[3] = { "Radio", "Play", "Stations" };
const char *const longest[3] = { t_rate + 1, "Play or pause\tSpace", "Remove from the list...\tDel" };
unsigned int *const lefts[3] = { &mapp.left, &mplay.left, &mst.left };
unsigned int *const rights[3] = { &mapp.right, &mplay.right, &mst.right };
unsigned int barx[3], barl[3];

/*---------------------------------------------------------------
  Find stations (V1080; find.c, overlay 5): its menu, what the kernel
  reads of it, and what it shares with finddata.c (overlay 6)
 ---------------------------------------------------------------*/
const unsigned char pic_find[22] = { 0x0F, 0x00, 0x30, 0xC0, 0x40, 0x20, 0x40, 0x20, 0x40, 0x20, 0x40, 0x20,
                                     0x30, 0xE0, 0x0F, 0x70, 0x00, 0x38, 0x00, 0x1C, 0x00, 0x0C };
struct menu7 mfind = { 14, 14 + 7 * IH, 0, 0, VERTICAL | 7, {
    { "Find\tCtrl F", MENU_ACTION, f_go }, { "More stations\tCtrl G", MENU_ACTION, f_more },
    { "\x1f" "Play\tReturn", MENU_ACTION, f_play }, { "Stop\tCtrl T", MENU_ACTION, f_stop },
    { "Add to my stations\tCtrl A", MENU_ACTION, f_add },
    { "\x1f" "Back to Radio\tEsc", MENU_ACTION, f_back }, { "Quit\tCtrl Q", MENU_ACTION, f_quit } } };
struct menu1 fbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 1, { { "Stations", SUB_MENU, &mfind } } };
const char *const fnames[1] = { "Stations" };
const char *const flongest[1] = { "Add to my stations\tCtrl A" };
unsigned int *const flefts[1] = { &mfind.left };
unsigned int *const frights[1] = { &mfind.right };

unsigned char res_bank, fstate, fn_n, fn_max, fmore, fsort, farg;
char fq[3][FQ_MAX], fmsg[80];
const char t_tmp[] = "~RADIO.TMP", t_list[] = "STATIONS.TXT", t_docs[] = "/DOCUMENTS", t_root[] = "/";
