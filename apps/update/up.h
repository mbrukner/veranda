/* Veranda Update (DECISIONS V130): what its files share. MIT licence (see
   LICENSE). */
#ifndef UP_H
#define UP_H

#include "../sysui/sysui.h"

/*---------------------------------------------------------------- the settings (main.c) */
#define SRC_GITHUB 0
#define SRC_PC     1
struct cfg {
    unsigned char src;
    char repo[48];              /* owner/repo */
    char pc[40];                /* host:port */
    char gh[40];                /* GitHub's host[:port] (github.com; a gate's stand-in) */
    unsigned char test;         /* GitHub's channel: 0 Stable (the latest release), 1 Test (the release "test") */
};
extern struct cfg C;
void cfg_load_o(void);          /* (cfg.c, overlay 6: V289) */
unsigned char cfg_save(void), cfg_save_o(void); /*   1 if written whole (V287) */
void back_o(void);              /* (cfg.c, overlay 6: V289) */

/*---------------------------------------------------------------- the dictionaries (V198) */
/* Veranda Write's spelling dictionaries are not in Veranda's releases:
   they are the assets of one release of Write's repository, tagged by
   their format (dict-1: the format Write reads now; a later format gets
   a new tag, so an older Write never fetches what it cannot read), with
   their list DICT.LST (UPDATE.LST's format: every file under
   VERANDA/DICT/). Dictionaries for Write (D) checks that list instead of
   Veranda's; Update then asks which to get. Always from GitHub (C.gh),
   whatever the source */
#define X_REPO  "veranda-x16/veranda-write"
#define X_TAG   "dict-1"
#define X_LIST  "DICT.LST"
#define X_DIR   "VERANDA/DICT/"
extern unsigned char xmode;     /* 1: the dictionaries' list is the one checked (job_dict) */
extern char back[18];           /* UPDATE.REQ's "back": the program put aside that asked (Quit brings it back) */
unsigned char req_load(void);   /* UPDATE.REQ read and deleted: 1 if it asks for the dictionaries */
unsigned char req_load_o(void);

/*---------------------------------------------------------------- the network (the SDK's vrhttp, V481: http.c until then) */
/* hurl: overlay 1's BSS (job.c); http_ua, net_on, net_restart: main.c's */
#include <vrhttp.h>
const char *__fastcall__ http_why(unsigned char e);   /* (job.c: overlay 1) */

/*---------------------------------------------------------------- CRC-32 (crc.s) */
extern unsigned long crcv;      /* the running value: crc_start, crc_add..., then crc_end */
extern unsigned char crcbank;   /* the table's RAM bank (crc_init makes it there) */
void crc_init(void);            /* the tables (once) */
void crc_start(void);
void __fastcall__ crc_add(const void *buf, unsigned int n);
unsigned long crc_end(void);

/*---------------------------------------------------------------- the manifest (man.c) */
#define K_SYSTEM 0
#define K_APP    1
#define K_FONT   2
#define K_HELP   3
#define K_WALL   4
#define K_PC     5
#define K_DOC    6              /* doc-sample: never written (the user's /DOCUMENTS) */
#define K_OTHER  7

/* an entry: 109 bytes in the table's RAM banks */
#define S_UNKNOWN 0
#define S_SAME    1
#define S_CHANGED 2
#define S_NEW     3
#define S_SKIP    4
struct ent {
    unsigned long size, crc;
    unsigned long zoff, zsize;  /* (V210) its deflated bytes in the release's pack (zsize 0: not in one) */
    unsigned char kind, st, ready, shared;
    char min[11];               /* "-" or YYYY-MM-DD */
    char asset[14];
    char path[64];
};
#define ENT_SIZE 109
#define ENT_PER_BANK 75
/* (V1110) 250 files (an Update from before 1.1.0: 150, still the release's
   rule: tools/mkmanifest.py's OLD_ENT_MAX); nents and the loops are bytes */
#define ENT_MAX 250
#define T_BANKS ((ENT_MAX + ENT_PER_BANK - 1) / ENT_PER_BANK)  /* the table's banks: 4 */
#define TXTBANK (tbank + T_BANKS)       /* the text's bank, then the CRC table's */
#define U_BANKS (T_BANKS + 2)           /* the banks the program takes: 6 */
extern struct ent E;            /* the one being looked at */
extern unsigned char nents;
extern unsigned char tbank;     /* the table's T_BANKS banks (tbank ...), the text's (TXTBANK), the CRC's (TXTBANK + 1) */
void __fastcall__ ent_get(unsigned char i);
void __fastcall__ ent_put(unsigned char i);

extern char nbuild[16], ndate[11], ntag[48];
extern char npack[14];          /* (V210) the release's pack (the list's pack line), "" none */
extern char nver[16], iver[16];  /* the manifest's and the card's "version" line (0.N.M), "" none */
#define NOTES 4                 /* (the window shows 4: V287, 308 bytes of overlay 2 kept for room; a list's others not read) */
extern char notes[NOTES][77];
extern unsigned char nnotes;
extern char ibuild[16], idate[11];      /* the card's (VERANDA/UPDATE.LST) */
/* the manifest file (in folder dir, name) read into the table: 0 or why not */
const char *__fastcall__ man_load(const char *dir, const char *name);
void man_installed(void);       /* ibuild, idate from the card */
const char *__fastcall__ man_load_o(const char *dir, const char *name);
void man_installed_o(void);

/*---------------------------------------------------------------- the jobs (job.c) */
enum { J_NONE, J_MAN, J_SCAN, J_DL };
extern unsigned char job;
extern unsigned char checked;   /* a manifest is loaded and the card compared */
extern unsigned char nchanged, nnew, nready, nsys, nskip;
extern unsigned long tchanged;  /* bytes of what is to come */
extern unsigned long tfetch, tdone;     /* bytes to fetch, fetched so far */
extern unsigned long dl_el;             /* (V241) frames spent fetching */
extern char dl_spd[28];                 /* (V241) the speed and the time left, for the progress line */
extern unsigned char ifetch, nfetch;    /* the file being fetched (1-based), of */
extern unsigned char cur;       /* the entry being worked on */
extern unsigned char slept;     /* put aside while a file was open */
void job_check(void);
void job_dict(void);            /* (V198) Check, the dictionaries' list */
void job_update(void);
void job_undo(void);
void job_tick(void);
void __fastcall__ job_stop(const char *why);
void job_wake(void);            /* back from the switcher */
void job_aside(void);           /* the switcher puts us aside */
unsigned char __fastcall__ sink_dl(const unsigned char *b, unsigned int n);

/*---------------------------------------------------------------- the pack (V210: main.c, inflate.s in overlay 4) */
/* a file's deflated bytes from the pack, inflated as they come (sink_z),
   then to sink_dl: z_start for each file first. zbad: they were not
   deflate */
extern unsigned char bOv4, zbad;
void __fastcall__ zstart(unsigned long zsize);
/* (pick.c, overlay 4) the dictionaries to get (V198): 0 none chosen; room
   on the card for tfetch: 0 not (said) */
unsigned char choose(void), room(void);
unsigned char choose_o(void), room_o(void);
unsigned char __fastcall__ sink_z(const unsigned char *b, unsigned int n);
#define UPD_DIR "/VERANDA/.SYSTEM/UPD"
#define OLD_DIR "/VERANDA/.SYSTEM/OLD"
/* the paths job.c and swap.c take: from the card's top, no leading "/" */
#define SYS_UPD "VERANDA/.SYSTEM/UPD/"
#define SYS_OLD "VERANDA/.SYSTEM/OLD/"

/*---------------------------------------------------------------- the card (swap.c, overlay 3; undo.c, overlay 5: V280) */
unsigned char job_resume_swap(void);    /* a swap cut short finished: 1 if there was one */
extern unsigned char pend;              /* (V284) a swap or an undo not finished: 1; 2 the system files' renames may have run */
unsigned char pend_ask(void);           /* (V284) pend: Finish or Undo asked again, 1 */
void swap_go(void);             /* every file verified in UPD: the swap */
void __fastcall__ del(const char *p);
void __fastcall__ mkdirs(const char *p);
/* file p of size bytes against crc: 0 not there, 1 equal, 2 not */
unsigned char __fastcall__ fcheck(const char *p, unsigned long size, unsigned long crc);
unsigned char job_resume_swap_o(void);
unsigned char undo_ready_o(void);
void job_undo_o(void);
void spd_text(void), spd_text_o(void);  /* (V285, undo.c) dl_spd from tdone, tfetch, dl_el */
void swap_go_o(void);
void __fastcall__ swap_fin(unsigned char ph);    /* (V280) the swap run (swap.c) and ended; ph 'd': its files in place already */
void __fastcall__ swap_fin_o(unsigned char ph);
unsigned char __fastcall__ exists_o(const char *p);
void __fastcall__ del_o(const char *p);
void __fastcall__ mkdirs_o(const char *p);
unsigned char __fastcall__ fcheck_o(const char *p, unsigned long size, unsigned long crc);

/*---------------------------------------------------------------- overlays (main.c) */
/* overlay 1 (job.c) is appBank, mapped whenever Veranda calls the program;
   overlay 2 (man.c, ui.c) and 3 (swap.c) are mapped by main.c's wrappers
   around each call (their functions end in _o) and the bank before
   mapped again after. A pointer handed from one overlay to another, or to
   the kernel, must be below $A000: K(s) copies a string there (two
   buffers in turn) */
extern unsigned char bOv2, bOv3, bOv5, bOv6;
char *__fastcall__ K(const char *s);

/*---------------------------------------------------------------- the window (ui.c) */
void ui_all(void);
void ui_head(void);
void ui_list(void);
void __fastcall__ ui_progress(const char *name);
void __fastcall__ say(const char *s);
void ui_source(void);           /* Source...: the boxes */
void ui_all_o(void);
void ui_head_o(void);
void ui_list_o(void);
void __fastcall__ ui_progress_o(const char *name);
void ui_source_o(void);
extern char line[128];
#define IOBUF 512
extern unsigned char iobuf[IOBUF];      /* (main RAM: the file calls' buffer, shared) */
unsigned char __fastcall__ up_confirm(const char *a, const char *b);
void __fastcall__ up_message(const char *a, const char *b);
void __fastcall__ up_log(const char *a, const char *b);
/* (V289) the test build's log; nothing (not even its strings) in a
   release build */
#ifdef UP_TEST
#define UPLOG(a, b) up_log(a, b)
#else
#define UPLOG(a, b)
#endif
void up_restart(void);

#ifdef UP_TEST
/* (V280) the power cut of gate update's cut sessions: at the n-th step of
   a kind ('a' a file of a pass, 's' a system rename, 't' a copy's block,
   'm' a copy renamed, 'u' an Undo step) the program stops dead (UP CUT)
   and the gate kills the emulator */
void __fastcall__ t_cut(unsigned char k);
#define CUT(k) t_cut(k)
#else
#define CUT(k)
#endif

#ifdef UP_TEST
extern unsigned int t_free;             /* the card's free KB as the test says (0: CalcBlksFree's) */
extern unsigned char t_aside_at;        /* put aside at this many KB of a file (0: no) */
void up_test_start(void);
void up_test_tick(void);
#endif

#endif
