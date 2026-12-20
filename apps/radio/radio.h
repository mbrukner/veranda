/*
 * radio.h -- Veranda Radio (apps/radio; DECISIONS V430-V439): music for
 * the X16's own chips from the web: chip music (VGM, VGZ, vgmrips.net's
 * packs) made into register writes by the Wi-Fi card's optional firmware
 * (Veranda Zimodem's AT+VCHIP), ZSM, and MIDI files played by MIDI
 * Player's Melodius engine.
 *
 * Where the code lives (app.hdr: overlays = banked):
 *   main RAM   main.c: the start, the stations, the network (vrnet), the
 *              songs' bytes into the ring or RAM banks; play.s: the
 *              players (the interrupt's tick); Melodius (midi.s, math.s,
 *              from apps/midiplay/vendor/melodius)
 *   overlay 1  ui.c: the window, the menus, the keys (appBank)
 *   overlay 5  find.c: Find stations (V1080), appBank while it is shown
 *   overlay 6  finddata.c: the directory's answers, the user's list of stations
 *
 * The players (play.s) sit behind one door, eng_mode: E_STREAM (ZSM's
 * commands from a ring), E_MIDI (Melodius, the song whole in RAM banks).
 * Stage 2 (MOD) would be a third mode with its own engine and the song
 * whole in RAM banks as MIDI's (radio.h's K_MOD entries are read already).
 *
 * MIT licence (see LICENSE).
 */
#ifndef RADIO_H
#define RADIO_H
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <theme.h>

#define MAPBANK(b) (*(volatile unsigned char *)0 = (b))
#define BANK       (*(volatile unsigned char *)0)

/*---------------------------------------------------------------- play.s */
#define E_STREAM 1
#define E_MIDI   2
#define E_PCM    3                      /* (V960) internet radio: pcm.s's decoder into VERA's PCM FIFO */
extern unsigned char eng_mode;
extern volatile unsigned char eng_run;
extern volatile unsigned int eng_ticks, eng_frames;
extern unsigned char rb_bank;
extern volatile unsigned int rb_head, rb_tail;
extern volatile unsigned char rb_eof, st_end, st_loops;
extern volatile unsigned int st_under;
extern volatile unsigned long st_ticks;
extern unsigned int st_step;
extern unsigned char ym_kon[8], vu_ym[8], psg_sh[64], psg_on;
extern unsigned char ymnote[8];         /* Melodius: each channel's note (0 released) */
void eng_init(void);
void eng_irq_on(void);
void eng_irq_off(void);
void eng_reset(void);                   /* a stream next: chips and ring cleared */
void eng_pause(void);
void eng_go(void);
void eng_stop(void);
void __fastcall__ eng_volume(unsigned char v);
unsigned char __fastcall__ eng_midi_load(unsigned char bank);
unsigned char eng_midi_playing(void);
#define RING 16384U

/*---------------------------------------------------------------- pcm.s (V960) */
#define PCM_P0 0xAA                     /* the ring's first page in each of its banks */
#define PCM_NB 8                        /* its banks (4 when there are not 8: pcm_nb) */
extern volatile unsigned char pcm_on, pcm_head, pcm_tail, pcm_dry;
extern unsigned char pcm_bank, pcm_nb, pcm_pages, pcm_n, pcm_cb, pcm_tp, pcm_y, pcm_half;
extern volatile unsigned char pcm_full, pcm_live, pcm_empty;    /* (V1104) */
extern unsigned char pcm_raw;           /* (V1105) */
void pcm_irq(void);                     /* the program's intFirstVector while a station plays */
extern unsigned int pcm_hz, pcm_spp;             /* the rate VERA plays it at (Hz) */

/*---------------------------------------------------------------- main.c */
/* an entry's kind (by its text) */
#define K_NONE  0
#define K_CHIP  1               /* VGM, VGZ, a ZIP: the modem's firmware */
#define K_ZSM   2               /* a ZSM on the web: the firmware, else fetched */
#define K_MID   3               /* a MIDI file on the web: fetched whole */
#define K_LZSM  4               /* a ZSM on the card */
#define K_LMID  5               /* a MIDI file on the card */
#define K_MOD   6               /* (stage 2) a MOD: not played yet */
#define K_LIST  7               /* "list <address>": the station's songs from the web */
#define K_NET   8               /* (V960) "radio <address>": an internet radio station (AT+VMP3) */

#define ST_MAX  100
#define ST_FOUND 0xFE                    /* (V1080) cur_st: a station found in the directory (list_bank holds it) */
#define Q_MAX   80
extern unsigned char n_st, cur_st, qn, cur_e, cur_t;
extern unsigned char q_tracks[Q_MAX];
extern char ln[164];                    /* a line read back */
void __fastcall__ st_name(unsigned char s);     /* its name into ln */
void __fastcall__ q_text(unsigned char e);      /* the entry's text into ln */
unsigned char __fastcall__ kind_of(const char *s);
unsigned char stations_read(void);      /* 0: none found */

/* the network and the firmware */
#define FW_UNKNOWN 0
#define FW_NONE    1                    /* stock Zimodem (or no modem) */
#define FW_VCHIP   2
extern unsigned char net_on, fw;
extern char fw_line[48];

/* now playing */
struct now {
    char tag[6][40];                    /* title, game, system, composer, date, file */
    unsigned char kind, chips, track, tracks, status;
    unsigned long ycl, scl;             /* the clocks */
    unsigned long secs, len;            /* the length in seconds (0: not known) */
};
extern struct now now;
#define T_TITLE 0
#define T_GAME 1
#define T_SYSTEM 2
#define T_COMPOSER 3
#define T_DATE 4
#define T_FILE 5

/* the radio's state */
#define R_OFF     0             /* stopped */
#define R_TUNING  1             /* asked, nothing playing yet */
#define R_PLAY    2
extern unsigned char rstate, paused, volume, shuffle, song_no;
extern unsigned char said;                      /* a message for the window: */
#define SAY_NONE    0
#define SAY_FW      1                           /*   the firmware is needed (the box) */
#define SAY_ERR     2                           /*   msg holds why a song failed */
#define SAY_MOD     3
extern char msg[64];
void tune(unsigned char s);             /* station s: its songs, the first */
void radio_next(signed char d);         /* the next or previous song */
void radio_stop(void);
void radio_pause(unsigned char p);
void radio_volume(unsigned char v);
void radio_poll(void);                  /* every pass of the main loop */
unsigned long play_secs(void);          /* the time played */
unsigned char buffered(void);           /* the ring's fill, 0-100 % */
extern unsigned char ui_bank;
void aside(void);                       /* asideVector's (main RAM: either window's overlay is appBank) */
void hq_leave(void);                    /* (V1094) the modem's fast link left, before the interrupt stops */
unsigned char back_aside(void);         /* back from Alt+Tab (the music goes on): 1 the theme changed: draw again */
extern struct theme seen_theme;
extern unsigned int net_aside;

/*---------------------------------------------------------------- ui.c */
void ui_start(void);

/*---------------------------------------------------------------- the test build */
#ifdef RD_TEST
extern unsigned char test_bank, t_arg;
void rd_test_start(void);
void rd_test_tick(void);
void rd_test_inbox(void);
void __fastcall__ t_say(const char *s);
void __fastcall__ t_say2(const char *a, const char *b);
void __fastcall__ t_saynum(const char *a, unsigned long v);
#define LOG(a, b) ((b) ? t_say2(a " ", b) : t_say(a))
#else
#define LOG(a, b)
#endif

#endif
