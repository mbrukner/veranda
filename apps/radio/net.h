/* net.h -- what Veranda Radio's main RAM part (main.c) and overlay 2
   (net.c) share. MIT licence (see LICENSE). */
#ifndef NET_H
#define NET_H
#define RATE    5952U           /* VERA's frame in hundredths of a hertz */
#define PREBUF  3072U           /* bytes in the ring before a stream starts */
#define OP_NONE  0
#define OP_FWQ   1              /* the firmware asked whether it is there */
#define OP_VCHIP 2              /* a song from the firmware */
#define OP_HTTP  3              /* a file fetched */
#define OP_FILE  4              /* a ZSM read from the card into the ring */
#define OP_FIND  6              /* (V1080) the station directory asked (finddata.c) */
#define OP_VMP3  5              /* (V960) an internet radio station (AT+VMP3) */
extern unsigned char buf[256];
extern unsigned char st_bank, list_bank, q_bank, mbank, mbanks, op, zrate, prebuf;
extern unsigned int q_off[];
unsigned int __fastcall__ st_at(unsigned char s);       /* station s's place in st_bank (main.c) */
#define ST_OFF 0x1E00                   /* (V1097) the places, in list_bank above the list's text */
extern unsigned int st_len;             /* (V1080) the stations' text: its bytes */
extern unsigned char st_mine;           /* 1: it is /DOCUMENTS/STATIONS.TXT */
extern unsigned char net_bank;
unsigned int ring_used(void);
unsigned int ring_room(void);
void bput(unsigned char b, unsigned long off, const unsigned char *p, unsigned int n);
void ring_put(const unsigned char *p, unsigned int n);
unsigned int line_at(unsigned char b, unsigned int o);
unsigned char at_end(unsigned char b, unsigned int o);
unsigned int file_to_bank(const char *name, unsigned char b);
void mid_free(void);
unsigned char midi_go(void);
unsigned long read_banks(unsigned char fh, unsigned char b, unsigned long left);
extern unsigned char http_bank;
/* f called with bank mapped, the caller's put back (main.c) */
void far2(unsigned char bank, void (*f)(void));
/* overlay 3 (http.c) */
#define SK_MIDI 1
#define SK_ZSM  2
#define SK_LIST 3
void http_start_g(void);
void http_poll(void);
void fw_ask(void);
void fw_poll(void);
/* (V960) overlay 3's inet.c: internet radio */
void inet_start_g(void);
void inet_poll(void);
void inet_halt(void);
extern unsigned char inet_bank;         /* overlay 4: the decoder */
/* (V1090) overlay 7's hq.c: the station over the modem's fast link, at
   16 kHz; far2(hq_bank, ...), its answers in hq_n */
#define HQ_VRATE 42                     /* 16 kHz: the default, and the step down from the others */
/* (V1100) the rates Radio's menu offers over the fast link (menus.c's
   table, VERA's rates: 42 16,021.7 Hz, 58 22,125, 64 24,414; the
   firmware's vmlink.c takes 16-64): the one chosen kept in RADIO.CFG */
#define HQ_PICKS 6                      /* (V1105: and 84 32,043 Hz, 116 44,250, 128 48,828: VMP3 1.2's RATE128) */
extern const unsigned char hq_rates[HQ_PICKS];
extern unsigned char hq_rate;           /* the one chosen */
extern unsigned char hq_fmt;            /* (V1105) the samples chosen: 1 IMA4 (4-bit), 2 PCM8, 3 PCM16 (VMP3 1.2's PCM16) */
extern char t_fmt[];
extern unsigned char hq_down;           /* 1: 16 kHz until another is chosen (the modem did not take it, or did not keep up) */
extern char t_rate[];                   /* the menu's item */
void hq_cfg(void);
void hq_save(void);
#define HQ_NONE  (-1)                   /* not over the fast link: vrnet's way */
#define HQ_BUSY  (-2)                   /* the modem does not take a station (busy, no Wi-Fi) */
#define HQ_END   (-3)                   /* the reply is over */
#define HQ_LOST  (-4)                   /* the link lost: ask again (msg says it) */
#define HQ_QUIET (-5)                   /* the same, left on purpose: nothing said */
extern unsigned char hq_bank;
extern volatile unsigned char hq_on;    /* 0 the line is vrnet's; 1 the fast link's; 2 the modem not back yet */
extern int hq_n;
void hq_ask(void);
void hq_read(void);
void hq_dry(void);
void hq_out(void);
void hq_left(void);
void hq_end(void);
void vm_why(void);                      /* a station's status (hdr[3], hdr[26]) in words, in msg */
/* overlay 2's calls from overlay 3 */
void failed_msg(void);
void song_started_g(void);
void list_ready_g(void);
extern char *asc_p;                     /* (V1053) ascii_g's string (main RAM) */
void ascii_g(void);
void near_g(void);                      /* (V1080) asc_p, UTF-8, made the set's bytes in place */
void utf8_g(void);                      /* (V1080) asc_p, the set's bytes, as UTF-8 into ln */
void found_g(void);                     /* (V1080) the station in list_bank tuned in */
/* overlay 2's doors (main.c maps it) */
void o_tune(unsigned char s);
void o_next(signed char d);
void o_stop(void);
void o_poll(void);
unsigned char o_stations(void);
/* (V1080) Find stations: find.c (overlay 5, the window) and finddata.c
   (overlay 6, the directory and the user's list) */
#define F_IDLE 0
#define F_WAIT 1                        /* the modem not ready yet */
#define F_DIAL 2                        /* the connection, the request */
#define F_READ 3                        /* the answer */
#define FQ_MAX 33
#define FRES_BANKS 4                    /* 32 stations a RAM bank */
#define FURL_MAX 157                    /* STATIONS.TXT's line: 163 with "radio " */
struct fstation {                       /* a station found: 256 bytes, a page of the results' banks */
    char name[40], country[26];         /* the set's bytes */
    unsigned int rate;
    unsigned char pad[28];
    char url[160];
};
extern unsigned char find_bank, fd_bank, res_bank;
extern unsigned char fstate, fn_n, fn_max, fmore, fsort, farg;
extern char fq[3][FQ_MAX];              /* the name, the country, the genre asked for */
extern char fmsg[80];                   /* the status bar's */
void find_open(void);                   /* overlay 5 */
void fd_search(void);                   /* overlay 6: a new search (farg 0) or the next page (1) */
void fd_poll(void);
void fd_cancel(void);
void fd_play(void);                     /* result farg */
void fd_add(void);                      /* result farg into the user's list */
void fd_remove(void);                   /* station farg out of it */
#endif
