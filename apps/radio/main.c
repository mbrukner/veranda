/*
 * main.c -- Veranda Radio's main RAM part (radio.h says what is where): the
 * start, what must not be in an overlay (everything that maps another RAM
 * bank at $A000: the ring, the stations' text, a MIDI file read into RAM
 * banks), and the doors into overlay 2 (net.c: the stations, the network,
 * the songs' ways in).
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include "../sysui/sysui.h"
#include "net.h"

char ln[164];
unsigned char ui_bank, net_bank, http_bank, inet_bank, find_bank, fd_bank, hq_bank;
volatile unsigned char hq_on;           /* (V1090) hq.c's */
int hq_n;
#ifdef RD_TEST
unsigned char test_bank, t_arg;
unsigned char t_row[80];               /* (tests/radio_play.c's, in main RAM) */
char t_session[16];
#endif

void far2(unsigned char bank, void (*f)(void))
{
    unsigned char b = BANK;
    MAPBANK(bank);
    f();
    MAPBANK(b);
}

#define IN2(call) do { unsigned char b_ = BANK; MAPBANK(net_bank); call; MAPBANK(b_); } while (0)

unsigned int ring_used(void)
{
    unsigned int t;
    asm("sei");
    t = rb_tail;
    asm("cli");
    return rb_head - t;
}

unsigned int ring_room(void) { return RING - ring_used(); }

void bput(unsigned char b, unsigned long off, const unsigned char *p, unsigned int n)
{
    unsigned char save = BANK;
    unsigned int a, k;
    while (n) {
        a = (unsigned int)off & 0x1FFF;
        k = 0x2000 - a;
        if (k > n)
            k = n;
        MAPBANK((unsigned char)(b + (unsigned char)(off >> 13)));
        memcpy((void *)(0xA000 + a), p, k);
        off += k;
        p += k;
        n -= k;
    }
    MAPBANK(save);
}

void ring_put(const unsigned char *p, unsigned int n)
{
    unsigned int h = rb_head & (RING - 1), k = RING - h;
    if (k > n)
        k = n;
    bput(rb_bank, h, p, k);
    if (n > k)
        bput(rb_bank, 0, p + k, n - k);
    asm("sei");
    rb_head += n;
    asm("cli");
}

unsigned int line_at(unsigned char b, unsigned int o)
{
    unsigned char save = BANK, i = 0;
    const char *p;
    MAPBANK(b);
    p = (const char *)0xA000 + o;
    while (*p && *p != '\n' && *p != '\r') {
        if (i < sizeof ln - 1)
            ln[i++] = *p;
        ++p;
    }
    while (*p == '\r' || *p == '\n')
        ++p;
    ln[i] = 0;
    while (i && (ln[i - 1] == ' ' || ln[i - 1] == '\t'))
        ln[--i] = 0;
    o = (unsigned int)(p - (const char *)0xA000);
    MAPBANK(save);
    return o;
}

unsigned char at_end(unsigned char b, unsigned int o)
{
    unsigned char save = BANK, c;
    MAPBANK(b);
    c = *((const char *)0xA000 + o);
    MAPBANK(save);
    return c == 0 || o >= 8191;
}

unsigned int file_to_bank(const char *name, unsigned char b)
{
    unsigned char fh, save = BANK;
    unsigned int n;
    fh = FOpen((void *)name, 'r');
    if (fh < 2 || fh > 4)
        return 0;
    MAPBANK(b);
    n = FRead(fh, (void *)0xA000, 8191);
    *((char *)0xA000 + n) = 0;
    MAPBANK(save);
    FClose(fh);
    return n;
}

/* (V1097) where station s begins: kept above the text in list_bank */
unsigned int __fastcall__ st_at(unsigned char s)
{
    unsigned char save = BANK;
    unsigned int o;
    MAPBANK(list_bank);
    o = ((unsigned int *)(0xA000 + ST_OFF))[s];
    MAPBANK(save);
    return o;
}

/* station s's name into ln (ST_FOUND: the one found in the directory) */
void __fastcall__ st_name(unsigned char s)
{
    unsigned char i;
    if (s == ST_FOUND)
        line_at(list_bank, 0);
    else
        line_at(st_bank, st_at(s));
    for (i = 1; ln[i] && ln[i] != ']'; ++i)
        ln[i - 1] = ln[i];
    ln[i - 1] = 0;
    if (ui_fnt == FONT_UI) {            /* (V1080: names the directory gave may have accents) */
        asc_p = ln;
        far2(net_bank, ascii_g);
    }
}

void mid_free(void)
{
    if (mbank) {
        BankFree(mbank);
        mbank = 0;
    }
}

unsigned char midi_go(void)
{
    unsigned char b = BANK, r;
    r = eng_midi_load(mbank);
    MAPBANK(b);
    if (r)
        return 1;
    eng_volume(volume);
    eng_go();
    return 0;
}

/* a file's next bytes into the RAM banks from b (the file's end or n
   bytes): what is left of n */
unsigned long read_banks(unsigned char fh, unsigned char b, unsigned long left)
{
    unsigned char save = BANK;
    unsigned int g;
    for (; left; ++b) {
        MAPBANK(b);
        g = FRead(fh, (void *)0xA000, left > 8192 ? 8192 : (unsigned int)left);
        MAPBANK(save);
        if (!g)
            break;
        left -= g;
    }
    return left;
}

unsigned int pcm_spp = 504;             /* (V1105) samples a ring page: 504 IMA4, 256 PCM8, 128 PCM16 */
unsigned int pcm_hz = 8011;            /* (V960) the internet radio's rate (inet.c's) */

unsigned long play_secs(void)
{
    if (eng_mode == E_PCM)              /* (pcm.s counts the blocks played in st_ticks) */
        return (st_ticks * pcm_spp) / pcm_hz;
    if (eng_mode == E_MIDI)
        return ((unsigned long)eng_frames * 100UL) / RATE;
    if (eng_mode == E_STREAM)
        return op == OP_VCHIP || now.kind ? (st_ticks * 100UL) / RATE : st_ticks / (zrate ? zrate : 60);
    return 0;
}

void radio_pause(unsigned char p)
{
    if (rstate != R_PLAY || p == paused)
        return;
    paused = p;
    if (p)
        eng_pause();
    else if (!prebuf)
        eng_go();
    if (p)
        LOG("RD PAUSE", 0);
    else
        LOG("RD RESUME", 0);
}

unsigned char overlay_bank(unsigned char n)
{
    return LoadOverlay(n, 0) == 0 && r0 == 0xA000 ? r1L : 0;
}

int main(void)
{
    ui_bank = overlay_bank(1);
    net_bank = overlay_bank(2);
    http_bank = overlay_bank(3);
    inet_bank = overlay_bank(4);        /* (V960) pcm.s's decoder, copied into the ring's banks */
    find_bank = overlay_bank(5);        /* (V1080) Find stations: its window, its data */
    fd_bank = overlay_bank(6);
    hq_bank = overlay_bank(7);          /* (V1090) the modem's fast link */
#ifdef RD_TEST
    test_bank = overlay_bank(8);
#endif
    st_bank = BankAlloc(1);
    list_bank = BankAlloc(1);
    rb_bank = BankAlloc(2);
    if (!ui_bank || !net_bank || !http_bank || !inet_bank || !find_bank || !fd_bank || !hq_bank || !st_bank || !list_bank || !rb_bank) {
        LogText("RD NO BANKS");
        EnterDeskTop();
    }
    appBank = ui_bank;
    MAPBANK(ui_bank);
    ui_start();                         /* (V1050: the font, the engine, the stations, the modem there) */
    LogText("RD RUNNING");
    return 0;
}

/*---------------------------------------------------------------
  the doors into overlay 2
 ---------------------------------------------------------------*/
void tune(unsigned char s) { IN2(o_tune(s)); }
void radio_next(signed char d) { IN2(o_next(d)); }
void radio_stop(void) { IN2(o_stop()); }
void radio_poll(void) { IN2(o_poll()); }
unsigned char stations_read(void) { unsigned char r; IN2(r = o_stations()); return r; }
