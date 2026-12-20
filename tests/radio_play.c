/* gate radio (DECISIONS V430-V439): Veranda Radio's test build
   (apps/radio, make test: RD_TEST). RADIO.TST in the top folder names the
   session; /VERANDA/STATIONS.TXT is the gate's (tools/gate_radio.sh):
     [Gate chip]   ym4m.vgz, sn.vgm, pack.zip (3 tracks), song.zsm (the stand-in's server)
     [Gate MIDI]   tune.mid (fetched whole)
     [Gate card]   /MUSIC/SONG.ZSM, /MUSIC/FMT0.MID
     [Gate ZSM]    song.zsm (fetched: no firmware asked for it when there is none)
   main   (the modem with the firmware's stand-in) the firmware found;
          ym4m.vgz 65 s with the window drawn again every 40 frames
          (PLAY.RAW), the underruns and the ticks' gaps logged; Next:
          sn.vgm (SN.RAW); the pack's tracks 1-3 by Next; song.zsm; paused
          2 s and resumed; dark mode (DARK.RAW); stopped; the MIDI station
          (MIDI.RAW); the card's ZSM and MIDI; quit
   nofw   (stock Zimodem's stand-in) no firmware: the chip station gives
          the box (BOX.RAW; Return closes it), the others MIDI and the ZSM
          fetched; quit
   nocard (no UART) the card's station plays (NOCARD.RAW), the web's fails
   inet   (V960: tests/zimreal.py --vmp3, real time) internet radio: 40 s
          with redraws (INET.RAW), pause and resume, a PLS station, a
          stream that drops, AAC refused, the card's ZSM after it
   ihang  (V1052: tests/zimreal.py --vmp3script, real time) internet radio
          when things go wrong: no answer to AT+VMP3, ERROR to it, a stream
          that stops, one cut short (asked again), a line that damages and
          drops bytes (packets asked again), Esc while a station plays
   find   (V1086: tests/radio_dir.py the directory, tests/zimreal.py with the
          firmware's packet code, real time) Find stations: opened by a
          click, the popular ones (FIND.RAW), the next page, nothing found
          (typed), an answer cut short and its rest, a busy server, one that
          goes silent, none that answers, Esc while asking; a station added
          (no list of the user's yet), again (said so), a second one (the
          Polish name); one played (FPLAY.RAW), a search while it plays, the
          radio's window again while it plays (FBACK.RAW), one removed
   hq, hqdown  (V1096) the modem's fast link (tests/zimreal.py --vmlink
          --linkscript: what each session meets), the steps in hq_t and
          hqd_t below: damaged and lost frames, late answers, a station
          that stalls, the modem silent for a while, a goodbye unheard, a
          stream cut, the modem busy; Alt+Tab, a box, pause, Esc; the CPU's
          share; (hqdown) rates that do not hold, a line too slow, 8 kHz
   A marker in the chip log: PSG register $34 (voice 13's frequency, a
   voice nothing plays) written with the step's number ("RD T MARK n").
   The session ends with "RD END" and dump.bin.
   The driver is overlay 8 (main.c's far2 calls it); t_say and the line
   buffers are in main RAM. MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vr.h>
#include "../apps/radio/radio.h"
#include "../apps/radio/net.h"
#include "../apps/sysui/sysui.h"
#include <vrnet.h>

/*---------------------------------------------------------------- main RAM */
extern char ui_tl[140];            /* (sysui.c's: the test's log line) */
#define tl ui_tl
/* (main.c's: cc65 puts a file's static data in the segment named last,
   overlay 8's here, where the kernel could not reach a buffer) */
extern unsigned char t_row[80];
extern char t_session[16];
#define row t_row

void __fastcall__ t_say(const char *s)
{
    strncpy(tl, s, sizeof tl - 1);
    LogText(tl);
}

void __fastcall__ t_say2(const char *a, const char *b)
{
    strncpy(tl, a, sizeof tl - 1);
    strncat(tl, b, sizeof tl - 1 - strlen(tl));
    LogText(tl);
}

void __fastcall__ t_saynum(const char *a, unsigned long v)
{
    char n[12];
    ui_num(n, v);
    t_say2(a, n);
}

/* (the kernel's ReadRow and GetCardColor leave the application's bank
   mapped, not the caller's: called from main RAM, the caller's put back) */
static void rrow(unsigned int r)
{
    unsigned char b = BANK;
    ReadRow(row, 0, 80, r);
    MAPBANK(b);
}

static unsigned char ccol(unsigned char x, unsigned char y)
{
    unsigned char b = BANK, c = GetCardColor(x, y);
    MAPBANK(b);
    return c;
}

/*---------------------------------------------------------------- overlay 8 */
#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVERLAY8")
#pragma bss-name ("OVL8BSS")
#pragma data-name ("OVL8DATA")

extern unsigned long t_gap_max;
extern unsigned char ui_bank;
void t_tune_g(void), t_redraw(void), t_quit(void), t_dark_g(void), t_remove_g(void);
extern unsigned char t_arg;

static unsigned char step, waits, boxn;
static unsigned int t0, lastf;

static void snap(const char *name)
{
    unsigned char h, keep = dispBufferOn, x, y, i;
    unsigned int r;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    h = FOpen(tl, 'w');
    if (h < 2 || h > 4) {
        t_say2("SNAP FAILED ", name);
        return;
    }
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        rrow(r);
        FWrite(h, row, 80);
    }
    for (y = 0; y < 60; ++y) {
        for (x = 0; x < 80; ++x)
            row[x] = ccol(x, y);
        FWrite(h, row, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 32; ++i)
        row[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, row, 32);
    FClose(h);
    dispBufferOn = keep;
    t_say2("SNAP ", name);
}

static void t_end(void)
{
    t_say("RD END");
    *(volatile unsigned char *)0x9FB4 = 1;     /* EMU_SAVE_ON_EXIT */
    asm("jmp $FFFF");
}

static void mark(unsigned char n)
{
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0xF4;   /* $1F9F4: PSG voice 13's frequency */
    *(volatile unsigned char *)0x9F21 = 0xF9;
    *(volatile unsigned char *)0x9F22 = 0x01;
    *(volatile unsigned char *)0x9F23 = n;
    asm("cli");
    t_saynum("RD T MARK ", n);
}

static void next(void)
{
    ++step;
    waits = 0;
    t0 = eng_ticks;
}

static unsigned int since(void) { return eng_ticks - t0; }

static void tune_ui(unsigned char s)
{
    t_arg = s;
    far2(ui_bank, t_tune_g);
}

static void state(void)
{
    t_saynum("RD T UNDER ", st_under);
    t_saynum("RD T TICKS ", st_ticks);
    t_saynum("RD T GAP ", t_gap_max);
    t_saynum("RD T SECS ", play_secs());
    t_saynum("RD T TRACK ", now.track);
    t_saynum("RD T TRACKS ", now.tracks);
    t_say2("RD T TITLE ", now.tag[T_TITLE]);
    t_say2("RD T GAME ", now.tag[T_GAME]);
    t_say2("RD T COMPOSER ", now.tag[T_COMPOSER]);
}

static void quit(void)
{
    state();
    far2(ui_bank, t_quit);
}

/* playing for n frames since it started (a timeout of 3000 frames otherwise) */
static unsigned char played(unsigned int n)
{
    if (rstate == R_PLAY && eng_run) {
        if (!waits) {
            waits = 1;
            t0 = eng_ticks;
            t_say("RD T PLAYING");
        }
        return since() >= n;
    }
    if (!waits && since() > 3000) {
        t_saynum("RD T TIMEOUT ", step);
        quit();
    }
    return 0;
}

void rd_test_start(void)
{
    unsigned char h, n;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, "RADIO.TST");
    h = FOpen(tl, 'r');
    t_session[0] = 0;
    if (h >= 2 && h <= 4) {
        n = FRead(h, tl, 15);
        FClose(h);
        tl[n] = 0;
        for (h = 0; h < n && tl[h] > ' '; ++h)
            t_session[h] = tl[h];
        t_session[h] = 0;
    }
    t_say2("RD T SESSION ", t_session);
    t0 = eng_ticks;
}

void rd_test_quit(void)
{
    t_end();
}

/* inside the firmware's box: its picture, then Return closes it */
void rd_test_inbox(void)
{
    ++boxn;
    if (boxn == 40)
        snap("BOX.RAW");
    if (boxn == 41) {
        t_say("RD T BOX RETURN");
        asm("lda #13");
        asm("jsr $FEC3");               /* (the ROM's kbdbuf_put) */
    }
}

static void s_main(void)
{
    switch (step) {
    case 0:
        if (fw != FW_UNKNOWN) {
            t_say2("RD T FW ", fw == FW_VCHIP ? fw_line : "none");
            snap("START.RAW");
            mark(1);
            tune_ui(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* ym4m.vgz: 65 s, the window drawn again meanwhile */
        if (played(3870)) {
            state();
            mark(2);
            radio_next(1);
            next();
        } else if (waits && !(since() % 40) && since() != lastf) {
            unsigned int r0t = eng_ticks;
            lastf = since();
            far2(ui_bank, t_redraw);
            if (lastf == 40)
                t_saynum("RD T REDRAW FRAMES ", eng_ticks - r0t);
            if (lastf == 2000)
                snap("PLAY.RAW");
        }
        break;
    case 2:                             /* sn.vgm */
        if (played(600)) {
            state();
            snap("SN.RAW");
            mark(3);
            radio_next(1);
            next();
        }
        break;
    case 3: case 4: case 5:             /* the pack's tracks 1, 2, 3 */
        if (played(300)) {
            state();
            mark(step + 1);
            radio_next(1);
            next();
        }
        break;
    case 6:                             /* song.zsm by the firmware */
        if (played(300)) {
            state();
            radio_pause(1);
            mark(7);
            next();
        }
        break;
    case 7:
        if (since() >= 120) {
            mark(8);
            radio_pause(0);
            next();
        }
        break;
    case 8:
        if (since() >= 300) {
            t_arg = 1;
            far2(ui_bank, t_dark_g);
            snap("DARK.RAW");
            t_arg = 0;
            far2(ui_bank, t_dark_g);
            radio_stop();
            mark(9);
            next();
        }
        break;
    case 9:
        if (since() >= 120) {
            mark(10);
            tune_ui(1);
            next();
        }
        break;
    case 10:                            /* MIDI from the web */
        if (played(300)) {
            state();
            snap("MIDI.RAW");
            mark(11);
            tune_ui(2);
            next();
        }
        break;
    case 11:                            /* the card's ZSM */
        if (played(200)) {
            state();
            mark(12);
            radio_next(1);
            next();
        }
        break;
    case 12:                            /* the card's MIDI */
        if (played(200)) {
            mark(13);
            quit();
        }
        break;
    }
}

static void s_nofw(void)
{
    switch (step) {
    case 0:
        if (fw != FW_UNKNOWN) {
            t_say2("RD T FW ", fw == FW_VCHIP ? fw_line : "none");
            mark(1);
            tune_ui(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* the box, then the station given up */
        if (since() > 900) {            /* (the box closed; the chip songs passed over, the ZSM fetched by the X16 plays) */
            t_say2("RD T MSG ", msg);
            mark(2);
            tune_ui(1);
            next();
        }
        break;
    case 2:                             /* MIDI */
        if (played(300)) {
            state();
            mark(3);
            tune_ui(3);
            next();
        }
        break;
    case 3:                             /* the ZSM fetched by the X16 */
        if (played(300)) {
            mark(4);
            quit();
        }
        break;
    }
}

static void s_nocard(void)
{
    switch (step) {
    case 0:
        mark(1);
        tune_ui(2);
        next();
        break;
    case 1:
        if (played(200)) {
            state();
            snap("NOCARD.RAW");
            mark(2);
            tune_ui(1);
            next();
        }
        break;
    case 2:
        if (since() >= 60) {
            t_say2("RD T MSG ", msg);
            quit();
        }
        break;
    }
}

/* (V960) internet radio through tests/zimreal.py --vmp3 (host/vmp3, the
   firmware's code on the PC) and host/vmp3serve.py, in real time:
     [Gate radio]    radio .../tune128.mp3 (ICY titles every 5 s of audio)
     [Gate playlist] radio .../tune64m.pls
     [Gate drop]     radio .../drop/tune128.mp3 (closed after 96 KB: asked again)
     [Gate AAC]      radio .../aac (refused: why)
     [Gate card]     /MUSIC/SONG.ZSM (the chips again after PCM) */
static unsigned char seen_t;

static unsigned char lowest = 255;      /* (V1096) the ring's lowest level since it was 40 pages full */
static unsigned char filled;

static void pstate(void)
{
    state();
    t_saynum("RD T RING LOWEST ", lowest);
    t_saynum("RD T RING PAGES ", pcm_pages);
    lowest = 255;
    filled = 0;
    t_saynum("RD T PCM DRY ", pcm_dry);
    t_saynum("RD T PCM EMPTY ", pcm_empty);
#ifndef RD_TM
    {
        extern unsigned int pcm_empty_at;
        t_saynum("RD T PCM EMPTY AT ", pcm_empty_at);
        t_saynum("RD T PCM EMPTY NOW ", eng_ticks);
    }
#endif
    t_saynum("RD T PCM BUF ", (unsigned char)(pcm_head - pcm_tail));
    t_saynum("RD T PCM HZ ", pcm_hz);
    t_say2("RD T SYSTEM ", now.tag[T_SYSTEM]);
    t_say2("RD T CHIPS ", now.tag[T_DATE]);
}

/* the PCM playing for n frames since it started (3000 frames at most to start) */
static unsigned char pplayed(unsigned int n)
{
    if (rstate == R_PLAY && pcm_on) {
        if (!waits) {
            waits = 1;
            t0 = eng_ticks;
            t_say("RD T PLAYING");
        }
        return since() >= n;
    }
    if (!waits && since() > 3000) {
        t_saynum("RD T TIMEOUT ", step);
        quit();
    }
    return 0;
}

static void s_inet(void)
{
    switch (step) {
    case 0:
        if (net_state() == NET_READY && fw != FW_UNKNOWN) {
            lastf = 0;
            mark(1);
            tune_ui(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* 65 s, the window drawn again every 300 frames (0.6 s each: the main loop held) */
        if (pplayed(3900)) {
            pstate();
            mark(2);
            radio_pause(1);
            next();
        } else if (waits && since() >= lastf + 300) {  /* (the main loop's passes are not every frame) */
            lastf += 300;
            far2(ui_bank, t_redraw);
            if (lastf == 1200)
                snap("INET.RAW");
        }
        if (song_no != seen_t) {
            seen_t = song_no;
            t_say2("RD T NOW ", now.tag[T_TITLE]);
        }
        break;
    case 2:
        if (since() >= 120) {
            mark(3);
            radio_pause(0);
            next();
        }
        break;
    case 3:
        if (pplayed(300)) {
            pstate();
            mark(4);
            tune_ui(1);
            next();
        }
        break;
    case 4:                             /* the playlist's station */
        if (pplayed(300)) {
            pstate();
            mark(5);
            tune_ui(2);
            next();
        }
        break;
    case 5:                             /* closed after 96 KB: the firmware asks again */
        if (pplayed(1500)) {
            pstate();
            mark(6);
            tune_ui(3);
            next();
        }
        break;
    case 6:                             /* AAC: refused */
        if (since() >= 240) {
            t_say2("RD T MSG ", msg);
            mark(7);
            tune_ui(4);
            next();
        }
        break;
    case 7:                             /* the card's ZSM on the chips */
        if (played(200)) {
            state();
            mark(8);
            quit();
        }
        break;
    }
}

/* (V1052) internet radio when things go wrong (tools/gate_radio.sh's ihang
   stations, each the same MP3 station; tests/zimreal.py's --vmp3script
   says what each request meets):
     0 silent    no answer to AT+VMP3: "The modem did not answer the request"
     1 error*5   ERROR five times: the firmware asked for
     2 stall     40,000 bytes, then nothing: "The stream stopped" (45 s)
     3 cut, ok   30,000 bytes, closed with no end record: asked again, plays on
     4 damage    bytes changed and lost on the line: asked again by vrnet, plays on
     5 ok        Esc while it plays: stopped, the modem's stream ended */
extern void SerIrq(void);
static unsigned long tk;

static void hmsg(void)
{
    t_say2("RD T MSG ", msg);
    t_saynum("RD T STATE ", rstate);
}

static void htune(unsigned char st)
{
    said = SAY_NONE;                    /* (the last station's words gone) */
    tune_ui(st);
}

static void s_ihang(void)
{
    switch (step) {
    case 0:
        if (net_state() == NET_READY && fw != FW_UNKNOWN) {
            mark(1);
            htune(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* silent: vrnet's 15 s, then the words */
    case 3:                             /* error: 5 asks a second apart */
        if (said == SAY_ERR && op == OP_NONE) {
            hmsg();
            next();
        } else if (since() > 3000) {
            t_saynum("RD T TIMEOUT ", step);
            quit();
        }
        break;
    case 2:
        if (since() >= 300) {           /* (the give-up's 2.5 s gone by) */
            mark(2);
            htune(1);
            next();
        }
        break;
    case 4:
        if (since() >= 300) {
            mark(3);
            htune(2);
            next();
        }
        break;
    case 5:                             /* stall: plays, then 45 s after the last byte the words */
        if (pcm_on && !waits) {
            waits = 1;
            t_say("RD T PLAYING");
        }
        if (said == SAY_ERR && op == OP_NONE) {
            hmsg();
            t_saynum("RD T WAITED ", since());
            next();
        } else if (since() > 6000) {
            t_saynum("RD T TIMEOUT ", step);
            quit();
        }
        break;
    case 6:
        if (since() >= 300) {
            mark(4);
            htune(3);
            next();
        }
        break;
    case 7:                             /* cut: the relink's words, then playing on */
        if (said == SAY_ERR && !waits) {
            waits = 1;
            hmsg();
            tk = st_ticks;
        }
        if (waits && said != SAY_ERR && pcm_on && st_ticks > tk + 80) {
            t_say("RD T PLAYING AGAIN");
            pstate();
            mark(5);
            htune(4);
            next();
        } else if (since() > 3600 || (waits && op == OP_NONE)) {
            hmsg();
            t_saynum("RD T TIMEOUT ", step);
            quit();
        }
        break;
    case 8:                             /* damage: 30 s playing, nothing failed */
        if (pplayed(1800)) {
            pstate();
            hmsg();
            t_saynum("RD T RESENDS ", net_stats.resends);
            t_saynum("RD T BADCRC ", net_stats.badcrc);
            mark(6);
            htune(5);
            next();
        } else if (waits && op != OP_VMP3) {
            hmsg();
            t_saynum("RD T TIMEOUT ", step);
            quit();
        }
        break;
    case 9:                             /* Esc while it plays */
        if (pplayed(180)) {
            t_say("RD T ESC");
            asm("lda #27");
            asm("jsr $FEC3");           /* (the ROM's kbdbuf_put) */
            next();
        }
        break;
    case 10:
        if (rstate == R_OFF) {
            t_saynum("RD T STOPPED AFTER ", since());
            t_saynum("RD T OP ", op);
            if (intFirstVector == VR_FN(SerIrq) && !pcm_bank)
                t_say("RD T VECTOR SERIRQ");
            next();
        } else if (since() > 300) {
            t_say("RD T ESC IGNORED");
            quit();
        }
        break;
    case 11:
        if (since() >= 180) {           /* (its ATH answered) */
            mark(7);
            quit();
        }
        break;
    }
}

/* (V1086) Find stations */
static const char *keys;                /* typed, a key every 4 frames */
static unsigned int key_t;
static char t_fs[128];

static void put(unsigned char c)
{
    t_arg = c;
    asm("lda %v", t_arg);
    asm("jsr $FEC3");
}

static void found(unsigned char e)      /* result e's record on the console */
{
    char *p;
    if (e >= fn_n)
        return;
    BankCopy((void *)(0xA000 + ((unsigned int)(e & 31) << 8)), t_fs, 70, res_bank + (e >> 5), test_bank);
    strcpy(tl, "RD T ROW ");
    p = ui_num(tl + 9, e);
    *p++ = ' ';
    strcpy(p, t_fs);
    strcat(p, "|");
    strcat(p, t_fs + 40);
    strcat(p, "|");
    ui_num(p + strlen(p), *(unsigned int *)(t_fs + 66));
    LogText(tl);
    BankCopy((void *)(0xA000 + ((unsigned int)(e & 31) << 8) + 96), t_fs, 100, res_bank + (e >> 5), test_bank);
    t_fs[90] = 0;
    t_say2("RD T URL ", t_fs);
}

/* the first field's text, then Return in it: tabs to it (5: from itself,
   1: from the list; the fields drawn again on the way) */
static void ask(const char *name, unsigned char tabs)
{
    strcpy(fq[0], name);
    keys = "\t\t\t\t\t" + (5 - tabs);
    next();
}

static unsigned char asked(void)        /* a search ended (or 60 s) */
{
    if (since() < 12 || fstate) {
        if (since() > 5400) {
            t_saynum("RD T TIMEOUT ", step);
            quit();
        }
        return 0;
    }
    t_saynum("RD T FOUND ", fn_n);
    t_say2("RD T SAID ", fmsg);
    t_saynum("RD T TOOK ", since());
    return 1;
}

static void click(unsigned int x, unsigned int y)
{
    mouseXPos = x;
    mouseYPosW = y;
    mouseData = 0;
    far2(appBank, (void (*)(void))otherPressVec);
}

static void s_find(void)
{
    unsigned char i;
    if (keys) {
        if ((unsigned int)(eng_ticks - key_t) < 8)
            return;
        key_t = eng_ticks;
        if (*keys)
            put(*keys++);
        else
            keys = 0;
        t0 = eng_ticks;
        return;
    }
    switch (step) {
    case 0:
        if (net_state() == NET_READY && fw != FW_UNKNOWN) {
            click(440, 42);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* the popular ones, by themselves */
        if (asked()) {
            for (i = 0; i < 6; ++i)
                found(i);
            next();
        }
        break;
    case 2:
        if (since() > 60) {             /* (drawn) */
            snap("FIND.RAW");
            keys = "\x11\x11m";         /* Down twice: the list; M: More */
            next();
        }
        break;
    case 3:
        if (asked()) {
            found(fn_n - 1);
            keys = "\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11m";
            next();
        }
        break;
    case 4:
        if (since() > 60) {
            t_say2("RD T SAID ", fmsg);
            snap("FIND2.RAW");
            keys = "\tnothing\r";       /* Tab: the list to the first field; typed */
            next();
        }
        break;
    case 5:
        if (asked()) {
            t_say2("RD T TYPED ", fq[0]);
            ask("cut", 5);
        }
        break;
    case 6: case 8: case 10: case 12: case 15: case 31:
        keys = "\r";
        next();
        break;
    case 7:                             /* cut, then the rest */
        if (asked()) {
            keys = "\x11m";
            next();
            step = 20;
        }
        break;
    case 20:
        if (asked()) {
            step = 7;
            ask("busy", 1);
        }
        break;
    case 9:
        if (asked()) {
            step = 30;
            ask("edge", 5);
        }
        break;
    case 32:                            /* cut short between two stations: its length says so */
        if (asked()) {
            step = 9;
            ask("stall", 5);
        }
        break;
    case 11:
        if (asked())
            ask("silent", 5);
        break;
    case 13:
        if (asked()) {
            keys = "\r";                /* asked again: Esc */
            next();
        }
        break;
    case 14:
        if (since() > 180) {
            t_saynum("RD T ASKING ", fstate);
            put(27);
            t0 = eng_ticks;
            step = 21;
        }
        break;
    case 21:
        if (!fstate || since() > 300) {
            t_saynum("RD T ESC AFTER ", since());
            t_say2("RD T SAID ", fmsg);
            t_saynum("RD T OP ", op);
            step = 14;
            ask("", 5);
        }
        break;
    case 16:
        if (asked()) {
            keys = "\x11" "a";           /* the first: added */
            next();
        }
        break;
    case 17:
        if (since() > 30) {
            t_say2("RD T SAID ", fmsg);
            t_saynum("RD T LIST ", n_st);
            keys = "a";
            next();
        }
        break;
    case 18:
        if (since() > 30) {
            t_say2("RD T SAID ", fmsg);
            keys = "\x11" "a";           /* the second, its name with Polish letters */
            next();
        }
        break;
    case 19:
        if (since() > 30) {
            t_say2("RD T SAID ", fmsg);
            t_saynum("RD T LIST ", n_st);
            keys = "\x91\x18\t\r";     /* up; Shift+Tab and Tab: away and back; Return: played */
            next();
            step = 22;
        }
        break;
    case 22:
        if (pplayed(420)) {
            t_say2("RD T NOW ", now.tag[T_TITLE]);
            snap("FPLAY.RAW");
            keys = "m";                 /* the next page while it plays */
            next();
        }
        break;
    case 23:
        if (asked()) {
            t_saynum("RD T STATE ", rstate);
            keys = "\r";
            next();
        }
        break;
    case 24:
        if (pplayed(120)) {
            t_saynum("RD T PCM BUF ", (unsigned char)(pcm_head - pcm_tail));
            put(27);                    /* (no search under way: the radio's window) */
            next();
        }
        break;
    case 25:
        if (since() > 240) {
            t_saynum("RD T STATE ", rstate);
            t_saynum("RD T PCM BUF ", (unsigned char)(pcm_head - pcm_tail));
            t_saynum("RD T PLAYS ", pcm_on);
            t_saynum("RD T WINDOW ", appBank == ui_bank);
            snap("FBACK.RAW");
            put(27);
            next();
        }
        break;
    case 26:
        if (since() > 60) {             /* the station added first: out again (the box: Return) */
            t_arg = n_st - 2;
            far2(ui_bank, t_remove_g);
            t_say2("RD T SAID ", msg);
            t_saynum("RD T LIST ", n_st);
            tune_ui(n_st - 1);          /* the second, from the list now */
            next();
        }
        break;
    case 27:
        if (pplayed(120)) {
            t_say2("RD T NOW ", now.tag[T_GAME]);
            quit();
        }
        break;
    }
}

/* (V1096) the fast link: the sessions' steps */
#define H_TUNE  1                       /* station n */
#define H_PLAY  2                       /* n x 60 frames of sound since the last step (100 s at most), the window
                                           drawn again every 300 frames; the state */
#define H_FAIL  3                       /* until the station stopped with its words */
#define H_ASIDE 4                       /* as Alt+Tab and back */
#define H_BOX   5                       /* as a box */
#define H_PAUSE 6
#define H_ESC   7
#define H_CPU   8                       /* the main loop's share of a second: n 0 nothing playing, 1 while it plays,
                                           2 while it plays and nothing is fetched (the decoder's alone) */
static const unsigned char hq_t[] = {
    H_CPU, 0,
    H_TUNE, 0, H_PLAY, 25,              /* lose=4+hurt=4 */
    H_TUNE, 1, H_PLAY, 25,              /* latep=1000 */
    H_TUNE, 2, H_FAIL, 0,               /* stall */
    H_TUNE, 3, H_PLAY, 35,              /* muteback, ok */
    H_TUNE, 4, H_PLAY, 5,               /* nobye */
    H_TUNE, 5, H_PLAY, 20,              /* cut, ok */
    H_TUNE, 0, H_PLAY, 20, H_CPU, 1, H_CPU, 2,  /* busy=3; then a clean line, the ring full */
    H_ASIDE, 0, H_PLAY, 5, H_BOX, 0, H_PLAY, 5, H_PAUSE, 0, H_PLAY, 5,
    H_TUNE, 1, H_TUNE, 2, H_TUNE, 3, H_PLAY, 3,     /* three quick changes */
    H_ESC, 0, 0 };
static const unsigned char hqd_t[] = {
    H_TUNE, 0, H_PLAY, 25,              /* max=230400; 230400 */
    H_TUNE, 1, H_PLAY, 25,              /* mute, then back at the same rate */
    H_TUNE, 2, H_PLAY, 20,              /* late=1000: too slow; 8 kHz */
    H_TUNE, 3, H_PLAY, 70,
    H_ESC, 0, 0 };
static const unsigned char hqc_t[] = {  /* (V1100) hqcpu: the CPU's share alone, a clean line */
    H_CPU, 0, H_TUNE, 0, H_PLAY, 20, H_CPU, 1, H_CPU, 2, H_CPU, 1, H_ESC, 0, 0 };
static const unsigned char *hp;
static unsigned long cpu0;

/* (V1100) the emulator's cycle counter, and where the radio's passes spend
   it: hqlink.s's tm_acc (the wait for an answer, its bytes, lk_send, the
   frames), the passes whole here */
#ifdef RD_TM
extern unsigned long tm_acc[4];
static unsigned long tm_poll, tm_all;

static unsigned long clk(void)
{
    static unsigned long c;
    asm("php");
    asm("sei");
    ((unsigned char *)&c)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&c)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&c)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&c)[3] = *(volatile unsigned char *)0x9FBB;
    asm("plp");
    return c;
}
#endif

static unsigned int spw = 90;           /* (V1100: hqcpu 600, 10 s) */

static unsigned long spare(unsigned char fetch)        /* a second and a half of work between the radio's passes, one a frame */
{
    unsigned long n = 0;
#ifdef RD_TM
    unsigned long c;
#endif
    unsigned int a = eng_ticks, f;
    while ((f = eng_ticks) == a)
        ;
    a = f;
#ifdef RD_TM
    memset(tm_acc, 0, sizeof tm_acc);
    tm_poll = 0;
    tm_all = clk();
#endif
    while ((unsigned int)(eng_ticks - a) < (fetch ? spw : 90)) {     /* (nothing fetched: the ring's 5.5 s at most) */
        if (fetch) {
#ifdef RD_TM
            c = clk();
            radio_poll();
            tm_poll += clk() - c;
#else
            radio_poll();
#endif
        }
        f = eng_ticks;
        while (eng_ticks == f)
            ++n;
    }
#ifdef RD_TM
    tm_all = clk() - tm_all;
#endif
    return fetch ? n : n * spw / 90;
}

static void s_hq(const unsigned char *t)
{
    if (!step) {
        if (net_state() == NET_READY && fw != FW_UNKNOWN) {
            hp = t;
            if (t == hqc_t)
                spw = 600;
            next();
        } else if (since() > 1800)
            quit();
        return;
    }
    if (!*hp) {
        if (since() > 400) {            /* (the line vrnet's again, the modem in commands) */
            t_saynum("RD T LINE ", hq_on);
            quit();
        }
        return;
    }
    if (!waits) {
        waits = 1;
        t0 = eng_ticks;
        tk = st_ticks;
        lastf = 0;
        t_saynum("RD T STEP ", *hp * 100 + hp[1]);
        switch (*hp) {
        case H_TUNE:
            htune(hp[1]);
            break;
        case H_ASIDE:
            aside();
            break;
        case H_BOX:
            radio_pause(1);
            hq_leave();
            t_saynum("RD T LINE ", hq_on);
            break;
        case H_PAUSE:
            radio_pause(1);
            break;
        case H_ESC:
            put(27);
            break;
        case H_CPU:
            if (hp[1])
            {
                t_saynum(hp[1] == 1 ? "RD T CPU " : "RD T CPU DECODER ",
                         100 - (unsigned int)(spare(hp[1] == 1) * 100 / cpu0));
#ifdef RD_TM
                if (hp[1] == 1) {
                    t_saynum("RD T TM C ", tm_all);
                    t_saynum("RD T TM P ", tm_poll);
                    t_saynum("RD T TM W ", tm_acc[0]);
                    t_saynum("RD T TM R ", tm_acc[1]);
                    t_saynum("RD T TM F ", (unsigned int)tm_acc[3]);
                }
#endif
            }
            else
                cpu0 = spare(1);
            break;
        }
        return;
    }
    switch (*hp) {
    case H_PLAY:
        if (since() >= lastf + 300) {
            lastf += 300;
            far2(ui_bank, t_redraw);
        }
        if (st_ticks < tk)
            tk = st_ticks;
        if ((st_ticks - tk) * pcm_spp / pcm_hz < hp[1]) {
            if (since() > 6000 || (op != OP_VMP3 && !hq_on && since() > 120)) {
                hmsg();
                t_saynum("RD T TIMEOUT ", (unsigned int)(hp - t));
                quit();
            }
            return;
        }
        pstate();
        break;
    case H_FAIL:
        if (said != SAY_ERR || op != OP_NONE) {
            if (since() > 6000) {
                t_saynum("RD T TIMEOUT ", (unsigned int)(hp - t));
                quit();
            }
            return;
        }
        hmsg();
        pstate();
        break;
    case H_BOX:
    case H_PAUSE:
        if (since() < (*hp == H_BOX ? 60 : 420))
            return;
        radio_pause(0);
        break;
    case H_ESC:
        if (rstate != R_OFF && since() < 300)
            return;
        t_saynum("RD T STOPPED AFTER ", since());
        break;
    }
    hp += 2;
    waits = 0;
    t0 = eng_ticks;
}

void rd_test_tick(void)
{
    unsigned char l = pcm_head - pcm_tail;
    if (pcm_on) {
        if (l >= 40)
            filled = 1;
        if (filled && l < lowest)
            lowest = l;
    }
    if (t_session[0] == 'h' && t_session[1] == 'q') {     /* hq, hqdown, hqcpu */
        s_hq(t_session[2] == 'd' ? hqd_t : t_session[2] == 'c' ? hqc_t : hq_t);
        return;
    }
    if (!strcmp(t_session, "find"))
        s_find();
    else if (!strcmp(t_session, "inet"))
        s_inet();
    else if (!strcmp(t_session, "ihang"))
        s_ihang();
    else if (!strcmp(t_session, "main"))
        s_main();
    else if (!strcmp(t_session, "nofw"))
        s_nofw();
    else if (!strcmp(t_session, "nocard"))
        s_nocard();
    else
        quit();
}
