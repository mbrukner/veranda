/* The FujiNet Game System on Veranda (DECISIONS V1000-V1019): what
   Veranda Games Lobby, Five Card Stud and Fujitzee share (common/fjnet.c,
   common/fjui.c). The protocol is docs/FUJINET.md's: HTTP GETs to the
   lobby (lobby.fujinet.online) and to the game servers, answers in their
   fixed binary records (bin=1). Our own code (MIT); nothing of the
   FujiNet clients' or servers' code is in it.
   MIT licence (see LICENSE). */
#ifndef FJ_H
#define FJ_H

#include <veranda.h>

#define RAMBANK (*(volatile unsigned char *)0)

/*---------------------------------------------------------------- settings */
/* GAMES.CFG in /VERANDA/.SYSTEM (key=value lines): name= the player's name
   at the tables (1-8 letters, digits, spaces); lobby=, stud=, fujitzee=:
   the servers (empty: FujiNet's public ones, below). (V1203) A program
   built with FJ_CFGKEY ("holdem=", "blackjack=", "fujirkle=") reads its
   own server's line into game[] too; a save keeps every line but name= */
#define FJ_NAME_MAX 8
struct fjcfg {
    char name[FJ_NAME_MAX + 1];
    char lobby[64];
    char stud[64];
    char tzee[64];
#ifdef FJ_CFGKEY
    char game[64];
#endif
};
extern struct fjcfg fjc;
/* overlay 1 (the program's code) mapped for good as appBank: first thing in main() */
void fj_bank(void);
void fj_cfg_load(void);
unsigned char fj_cfg_save(void);        /* 0: written */
/* a name's rules: 1 if s may be a name (trimmed in place) */
unsigned char __fastcall__ fj_name_ok(char *s);

#define FJ_LOBBY_URL "https://lobby.fujinet.online/"
#define FJ_STUD_URL  "https://5card.carr-designs.com/"
#define FJ_TZEE_URL  "https://fujitzee.carr-designs.com/"
#define FJ_KEY_STUD  1                  /* the lobby's appkeys */
#define FJ_KEY_TZEE  3
/* (V1200) Texas Hold'em, Blackjack and Fujirkle */
#define FJ_HOLDEM_URL "https://th.carr-designs.com/"
#define FJ_BJ_URL     "https://blackjack.carr-designs.com/"
#define FJ_FK_URL     "https://fujirkle.carr-designs.com/"
#define FJ_KEY_HOLDEM 8
#define FJ_KEY_FK     9
#define FJ_KEY_BJ     12
#define FJ_KEY_SEA   5                  /* (V1220) Sea Battle */

/* the join file (the lobby's hand-off, as FujiNet's AppKey): GAMES.JN in
   /VERANDA/.SYSTEM, one line: the server's address with its table
   ("https://5card.carr-designs.com/?table=basement") */
unsigned char __fastcall__ fj_join_write(const char *url);
unsigned char fj_join_read(char *url);  /* 1: read (and deleted) */

/*---------------------------------------------------------------- requests */
#define FJ_BUF 1100
extern unsigned char fj_buf[FJ_BUF];    /* the last answer's body */
extern unsigned int fj_len;
extern unsigned char fj_over;           /* it was longer than FJ_BUF */
extern unsigned char fj_kind;           /* the request's kind (the program's) */
extern unsigned char fj_busy;           /* a request is out */
extern unsigned char fj_fails;          /* failed requests in a row */
extern char fj_base[72];                /* the game server: its address up to the "?" */
extern char fj_table[24];               /* the table's id */
/* the address: base + path, then "?table=&player=&bin=1" (table and
   player only when given) */
void __fastcall__ fj_url(const char *base, const char *path, unsigned char table, unsigned char player);
/* "&" or "?" and k=v added to the address */
void __fastcall__ fj_arg(const char *k, const char *v);
void __fastcall__ fj_get(unsigned char kind);           /* the address made by fj_url */
/* every pass of the main loop: the request's next step; when it ends,
   fj_done(kind, result) (the program's) */
void fj_tick(void);
void __fastcall__ fj_done(unsigned char kind, unsigned char res);
/* an address into base (up to its "?") and its table (fj_table); 1 if it
   has one */
unsigned char __fastcall__ fj_split(const char *url);
/* the error's words for the status bar */
const char *__fastcall__ fj_err(unsigned char res);
/* the frame counter (vrnet's, 60 a second) */
unsigned int fj_now(void);
/* the modem: started at once (fj_net_start), stopped before quitting */
void fj_net_start(void);
extern unsigned char net_on;
extern unsigned char fj_nocard;         /* 1: no Wi-Fi modem card at all */
/* /leave sent and waited for (3 s at most), the modem stopped, the desktop */
void __fastcall__ fj_quit(unsigned char leave);
/* the next poll: after frames (the wait doubled for each failure, 8 s at most) */
void __fastcall__ fj_wait(unsigned int frames);
unsigned char fj_due(void);             /* 1: time for the next poll */

/* (V1017) a string the servers lower-cased, for display: the words "ai"
   and "bot" (a digit before "ai" kept: "1ai") in capitals, the first
   letter of the first word (each: of every word) */
void __fastcall__ fj_cap(char *s, unsigned char each);

/* fixed records: a string field of n bytes (NUL padded) copied out */
void __fastcall__ fj_str(char *d, const unsigned char *s, unsigned char n);
unsigned int __fastcall__ fj_u16(const unsigned char *p);

/*---------------------------------------------------------------- the window */
#define FJ_BODY_TOP 48
#define FJ_BODY_BOT 463
void __fastcall__ fj_window(const char *title);
void __fastcall__ fj_status(const char *left, const char *right);
/* text in the UI font (sysui's ui_text) */
unsigned int __fastcall__ fj_text(unsigned int x, unsigned int y, const char *s, unsigned char bold);
/* a number at p (ui_num) */
char *__fastcall__ fj_num(char *p, unsigned long v);
/* an area of cards cleared to the paper and coloured c (0 none) */
void __fastcall__ fj_area(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char c);
/* the player's name asked for in a box; 1 changed */
unsigned char fj_ask_name(void);
/* the menu bar: the program's menu (About, Your name, Quit) */
void __fastcall__ fj_menus(const char *app, void (*about)(void), void (*name)(void), void (*quit)(void));

#ifdef FJ_TEST
void __fastcall__ t_say(const char *s);
void __fastcall__ t_say2(const char *a, const char *b);
void __fastcall__ t_saynum(const char *a, unsigned long v);
void __fastcall__ snap(const char *name);
void __fastcall__ t_end(const char *pfx);
#define FJLOG(a, b) t_say2(a, b)
#else
#define FJLOG(a, b)
#endif

#endif
