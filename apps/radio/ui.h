/* ui.h -- what Veranda Radio's window (ui.c, overlay 1) and its menus
   in main RAM (menus.c) share. MIT licence (see LICENSE). */
#ifndef UI_H
#define UI_H
struct item { const char *text; unsigned char type; void *p; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };
struct menu4 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[4]; };
struct menu1 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[1]; };
struct menu7 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[7]; };
extern struct menu4 mapp;
extern struct menu4 mst;
extern struct menu7 mplay;
extern struct menu3 mbar;
extern const char t_sh0[], t_sh1[];
extern const char *const barnames[3];
extern const char *const longest[3];
extern unsigned int *const lefts[3];
extern unsigned int *const rights[3];
extern unsigned int barx[3], barl[3];
extern const unsigned char (*const rd_pics)[22];
extern const unsigned char pic_find[22];
extern const unsigned char pic_radio[9], pic_playing[9];
/* ui.c's (overlay 1) */
void m_about(void), m_quit(void), m_play(void), m_stop(void), m_next(void), m_prev(void);
void m_rate(void), m_fmt(void), m_loud(void), m_soft(void), m_shuf(void), m_read(void), m_tune(void), m_find(void), m_remove(void);
void __fastcall__ ui_back(void);        /* from Find stations: this window again */
/* share.c's, in main RAM: what both windows (overlays 1 and 5) draw with */
extern char sb[80];
extern const struct vrwin rwin;
void window(const char *title, unsigned char tool);
void pump(void);
void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
void fit(const char *s, unsigned int w, unsigned char bold);
void keybox(unsigned char x, unsigned char w, unsigned char y, unsigned char c);
void sbar(unsigned int x, unsigned int y, unsigned int h, unsigned char n, unsigned char shown, unsigned char top);
extern unsigned int clk_x, clk_y;
void click_at(void);
extern unsigned char hilite;
/* find.c's (overlay 5) */
extern struct menu7 mfind;
extern struct menu1 fbar;
extern const char *const fnames[1];
extern const char *const flongest[1];
extern unsigned int *const flefts[1];
extern unsigned int *const frights[1];
void f_go(void), f_more(void), f_play(void), f_stop(void), f_add(void), f_back(void), f_quit(void);
#endif
