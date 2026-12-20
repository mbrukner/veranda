/* Veranda Edit: shared declarations (MIT licence, see LICENSE). The text,
   the view, editing, undo, find, the clipboard and the files are textkit's
   (the SDK's src/textkit: textkit.h, DECISIONS V93); this is the rest. */
#ifndef EDIT_H
#define EDIT_H

#include <veranda.h>
#include <vr.h>

/* (V833) overlay 4: textkit's u8.c (UTF-8 files, the document's own
   characters) and vrcs (the set); misc.c's call_u8 maps it, calls f, maps
   the caller's bank again (textkit calls it as TK_U8) */
extern unsigned char bank4;
unsigned int __fastcall__ call_u8(unsigned int (*f)(void));
#define TK_U8(f) call_u8(f)
/* (V902) overlay 5: textkit's u8key.c (the keyboard's layouts, composing);
   misc.c's call_kb, as call_u8 */
extern unsigned char bank5;
unsigned int __fastcall__ call_kb(unsigned int (*f)(void));
#define TK_KB(f) call_kb(f)
unsigned char __fastcall__ edit_commit(const char *tmp, const char *name);
#define TK_COMMIT edit_commit           /* (vr_commit in overlay 5, V902) */
#define TK_U8_SH 3072                   /* (u8.c: the copy's '?' remembered) */
#ifdef EDIT_TEST
/* (V215) the test build's code in a bank of the program's (tests/edit_test.c:
   overlay 5 since V902, with u8key.c): misc.c's callt maps it, calls f,
   maps the caller's bank again; the arguments in main RAM */
void __fastcall__ callt(void (*f)(void));
extern unsigned char t_arg;
extern const char *t_what;
extern unsigned int t_col;
void test_clock_reset(void);
void test_clock_log(void);
#define T_RESET() callt(test_clock_reset)
#define T_LOG(s) (t_what = (s), callt(test_clock_log))
#endif

#define TK_UTF8                         /* (V143, V833: UTF-8 files, textkit's u8.c) */
/* (V906) undo's log in five RAM banks (40 KB; textkit's default six): the
   bank overlay 5 (V902) takes, so the largest text is as large as before */
#define TK_UNDO_BANKS 5
#define TK_PUT_SEG "CODE"               /* (V215: tk_put_ul, tk_put_s in main RAM: overlay 1's room) */
#include <textkit.h>

extern unsigned char iobuf[TK_IOBUF];   /* file and scrap transfers */
extern unsigned char font[2048];
extern const unsigned char vr_icon[128];  /* (V148) the alerts' icon: alerticon.c, from icon.txt */

/* misc.c (main RAM) */
void menus_off(void);
void __fastcall__ call2(void (*f)(void));
extern unsigned char edit_idle, need_fix, bank1, bank2;
extern char status_msg[48];
void font_load(void);
void sys_dir(void);
unsigned char __fastcall__ alert(unsigned char kind, const char *head, const char *text);  /* (V148) vr_alert (overlay 1) */                     /* the desk accessories' folder (/VERANDA/APPS) */

/* main.c (overlay 1) */
void __fastcall__ a_main(unsigned char opts);
void quit(void), m_about(void), m_undo(void), m_selall(void), m_desk(void);
void c_new(void), c_open(void), c_save(void), c_saveas(void), c_find(void), c_findnext(void);
void c_replnext(void), c_goto(void), mc_cut(void), mc_copy(void), mc_paste(void), c_enc(void);

/* menus.c (overlay 2: call2(layout)) */
void layout(void);
extern void *const menubar;
extern unsigned int barx[4];

#ifdef EDIT_TEST
void test_start(void);
void test_log_state(void);
void __fastcall__ play_slow(unsigned char cur);
extern unsigned char test_log;
void test_key(void);
void test_drawn(void);
void test_redraw(void), test_redraw_a(void), test_redraw_b(void);
void test_idle(void);                   /* (V215, tests/tk_hash.s: a timed record's end) */
void __fastcall__ test_hash(unsigned char which);
extern unsigned char test_hbad, test_hfirst;
#endif

#endif
