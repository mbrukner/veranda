/* gamekit (DECISIONS V850, V853): the game's screen. gk_begin keeps what
   it changes (the palette, the layers' and the composer's registers,
   sprites 2-7, blankDelay, sndOwner) and shows the level: layer 0 its
   tile map, layer 1 a text layer (1 bpp tiles of gamekit's own font,
   colour 0 see-through), the sprites in front of both. Each frame's
   camera and sprites are kept in RAM until gk_wait writes them right
   after the vertical blank's interrupt, all at once (Pixel Editor's Try
   it does the same, V831), so no part of the screen is drawn with the
   old scroll and another with the new.
   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include <vr.h>
#include "gamekit.h"
#include "gkint.h"

extern const unsigned char gk_font[512];
void gk_sfx_begin(void);
void gk_sfx_step(void);
void gk_sfx_off(void);

int gk_camx, gk_camy;
unsigned char gk_on;
unsigned int gk_nflush, gk_nlate, gk_nslow;

static unsigned char savpal[512], savl[14], savspr[48], savvid, savhs, savvs, savown;
static unsigned int savblank;
static unsigned char sat[48], dirty, scrolled, last;

static unsigned char kv;
static unsigned char jiffy(void)
{
    __asm__("jsr $FFDE");
    __asm__("sta %v", kv);
    return kv;
}

static unsigned char __fastcall__ lg(unsigned char v)
{
    return v == 8 ? 0 : v == 16 ? 1 : v == 32 ? 2 : 3;
}

static unsigned char __fastcall__ mlg(unsigned int v)
{
    return v == 32 ? 0 : v == 64 ? 1 : v == 128 ? 2 : 3;
}

void gk_clear_text(void)
{
    unsigned int n;
    gk_vaddr(GK_TMAP);
    for (n = 0; n < 64 * 32; ++n) {
        VDATA = 0;
        VDATA = 0;
    }
}

void gk_begin(void)
{
    unsigned int n;
    unsigned char i;
    MouseOff();
    gk_on = 1;
    savblank = blankDelay;
    blankDelay = 0;                     /* (no screen saver over the game) */
    savown = sndOwner;
    sndOwner = 1;                       /* (the Robot sounds keep off voice 0) */
    gk_sfx_begin();
    VCTRL = 0;
    savvid = VDCVID;
    savhs = VSCALEH;
    savvs = VSCALEV;
    for (i = 0; i < 7; ++i) {
        savl[i] = VL0[i];
        savl[7 + i] = VL1[i];
    }
    VDCVID = savvid & 0x8F;             /* (the layers and sprites off while they change) */
    gk_vaddr(GK_PALV);
    for (n = 0; n < 512; ++n)
        savpal[n] = VDATA;
    gk_vaddr(GK_SPRA + 16);
    for (i = 0; i < 48; ++i)
        savspr[i] = VDATA;
    /* the font, an empty text layer, the level's palette, no sprites */
    gk_vaddr(GK_FONT);
    for (n = 0; n < 512; ++n)
        VDATA = gk_font[n];
    gk_clear_text();
    gk_vaddr(GK_PALV);
    for (n = 0; n < 512; ++n)
        VDATA = gk_pal[n];
    memset(sat, 0, sizeof sat);
    gk_vaddr(GK_SPRA + 16);
    for (i = 0; i < 48; ++i)
        VDATA = 0;
    dirty = scrolled = 0;
    gk_camx = gk_camy = 0;
    gk_nflush = gk_nlate = gk_nslow = 0;
    /* layer 0: the map; layer 1: the text (64 x 32 entries of 1 bpp 8 x 8 tiles) */
    VL0[0] = mlg(gk_maph) << 6 | mlg(gk_mapw) << 4 | (gk_tbpp == 1 ? 0 : gk_tbpp == 2 ? 1 : gk_tbpp == 4 ? 2 : 3);
    VL0[1] = gk_mbase >> 9;
    VL0[2] = (GK_TILES >> 11) << 2 | (gk_th == 16) << 1 | (gk_tw == 16);
    VL0[3] = VL0[4] = VL0[5] = VL0[6] = 0;
    VL1[0] = 0x10;
    VL1[1] = GK_TMAP >> 9;
    VL1[2] = (GK_FONT >> 11) << 2;
    VL1[3] = VL1[4] = VL1[5] = VL1[6] = 0;
    VCTRL = 0;
    VSCALEH = VSCALEV = 64;             /* 320 x 240 */
    VDCVID = (savvid & 0x0F) | 0x70;    /* sprites, layers 1 and 0 */
    last = jiffy();
}

void gk_end(void)
{
    unsigned int n;
    unsigned char i;
    gk_sfx_off();
    VCTRL = 0;
    VDCVID = savvid & 0x8F;
    gk_vaddr(GK_SPRA + 16);
    for (i = 0; i < 48; ++i)
        VDATA = savspr[i];
    gk_vaddr(GK_PALV);
    for (n = 0; n < 512; ++n)
        VDATA = savpal[n];
    for (i = 0; i < 7; ++i) {
        VL0[i] = savl[i];
        VL1[i] = savl[7 + i];
    }
    VCTRL = 0;
    VSCALEH = savhs;
    VSCALEV = savvs;
    VDCVID = savvid;
    /* (the keys typed during the game are the game's) */
    do {
        __asm__("jsr $FFE4");
        __asm__("sta %v", kv);
    } while (kv);
    sndOwner = savown;
    blankDelay = savblank;
    gk_on = 0;
    MouseUp();
}

void __fastcall__ gk_camera(int x, int y)
{
    x -= 160;
    y -= 120;
    if (x > (int)gk_pixw - 320)
        x = gk_pixw - 320;
    if (y > (int)gk_pixh - 240)
        y = gk_pixh - 240;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x != gk_camx || y != gk_camy) {
        gk_camx = x;
        gk_camy = y;
        scrolled = 1;
    }
}

void __fastcall__ gk_sprite(unsigned char n, int x, int y, unsigned char f, unsigned char flip)
{
    unsigned char *s = sat + n * 8;
    unsigned long a;
    if (n > 5)
        return;
    x -= gk_camx;
    y -= gk_camy;
    if (f >= gk_frames)
        f = gk_frames - 1;
    a = gk_sbase + (unsigned long)f * gk_sbytes;
    s[0] = a >> 5;
    s[1] = ((a >> 13) & 15) | (gk_sbpp == 8 ? 0x80 : 0);
    s[2] = x;
    s[3] = (x >> 8) & 3;
    s[4] = y;
    s[5] = (y >> 8) & 3;
    /* in front of the layers; off when far outside the screen (VERA's
       places wrap at 1024) */
    s[6] = (x < -64 || x >= 320 || y < -64 || y >= 240) ? 0 : 0x0C | (flip ? 1 : 0);
    s[7] = lg(gk_sh) << 6 | lg(gk_sw) << 4 | (gk_sbpp == 4 ? gk_srow : 0);
    dirty |= 1 << n;
}

void __fastcall__ gk_hide(unsigned char n)
{
    if (n > 5)
        return;
    sat[n * 8 + 6] = 0;
    dirty |= 1 << n;
}

/* the line VERA draws now (0-524; VGA: 480-524 the blank) */
static unsigned int scanline(void)
{
    return (*(volatile unsigned char *)0x9F26 & 0x40) << 2 | *(volatile unsigned char *)0x9F28;
}

void gk_sync(void)
{
    last = jiffy();
}

void gk_wait(void)
{
    unsigned char i, m, t;
    t = jiffy();
    if (t != last)
        ++gk_nslow;                     /* (the frame's work took more than a frame) */
    else
        while ((t = jiffy()) == last)
            ;
    last = t;
    VCTRL = 0;
    if (dirty) {
        for (i = 0, m = 1; i < 6; ++i, m <<= 1)
            if (dirty & m) {
                gk_vaddr(GK_SPRA + 16 + i * 8);
                VDATA = sat[i * 8];
                VDATA = sat[i * 8 + 1];
                VDATA = sat[i * 8 + 2];
                VDATA = sat[i * 8 + 3];
                VDATA = sat[i * 8 + 4];
                VDATA = sat[i * 8 + 5];
                VDATA = sat[i * 8 + 6];
                VDATA = sat[i * 8 + 7];
            }
    }
    if (scrolled) {
        VL0[3] = gk_camx;
        VL0[4] = gk_camx >> 8;
        VL0[5] = gk_camy;
        VL0[6] = gk_camy >> 8;
    }
    if (dirty | scrolled) {
        ++gk_nflush;
        /* (counted for the gate: written in VGA's blank, lines 480-524) */
        if ((VDCVID & 3) == 1 && scanline() < 480)
            ++gk_nlate;
    }
    dirty = scrolled = 0;
    gk_sfx_step();
}

void __fastcall__ gk_text(unsigned char col, unsigned char row, const char *s)
{
    unsigned char c;
    gk_vaddr(GK_TMAP + row * 128 + col * 2);
    while ((c = *s++) != 0 && col++ < 40) {
        if (c >= 'a' && c <= 'z')
            c -= 32;
        VDATA = c >= 32 && c < 96 ? c - 32 : 0;
        VDATA = c == ' ' ? 0 : gk_paper << 4 | gk_ink;     /* (a space: see-through) */
    }
}

void __fastcall__ gk_number(unsigned char col, unsigned char row, unsigned int n, unsigned char digits)
{
    static char b[6];
    unsigned char i = digits > 5 ? 5 : digits;
    b[i] = 0;
    while (i--) {
        b[i] = '0' + n % 10;
        n /= 10;
    }
    gk_text(col, row, b);
}
