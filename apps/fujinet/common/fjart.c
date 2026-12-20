/* Five Card Stud's and Fujitzee's pictures, made in a buffer and put on
   the screen in one go (WBitmapUp's raw rows: DECISIONS V81): a card
   (24 x 32: 3 x 4 cards of the screen), a die (32 x 32). The art is
   art.txt's (mkart.py: art.c). MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include "fj.h"

#include "fjart.h"

/* the drawing: overlay 3, called through the wrappers at the end (main
   RAM), which map its bank and map overlay 1 (appBank) again */
#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")

unsigned char art_buf[4 * 32];

/* rows (16-bit, the left pixel bit 15) ORed into the buffer of stride
   bytes at pixel x, row y */
void __fastcall__ art_put(unsigned char stride, unsigned char x, unsigned char y, const unsigned int *rows,
                          unsigned char h)
{
    unsigned char *p = art_buf + y * stride + (x >> 3);
    unsigned char sh = x & 7, room = stride - (x >> 3);
    unsigned long v;
    while (h--) {
        v = (unsigned long)*rows++ << (8 - sh);
        p[0] |= (unsigned char)(v >> 16);
        if (room > 1)
            p[1] |= (unsigned char)(v >> 8);
        if (room > 2)
            p[2] |= (unsigned char)v;
        p += stride;
    }
}

/* a rounded frame round the buffer's w x h pixels */
static void __fastcall__ frame(unsigned char stride, unsigned char w, unsigned char h)
{
    unsigned char y, x;
    for (x = 2; x < w - 2; ++x) {
        art_buf[x >> 3] |= 0x80 >> (x & 7);
        art_buf[(h - 1) * stride + (x >> 3)] |= 0x80 >> (x & 7);
    }
    for (y = 2; y < h - 2; ++y) {
        art_buf[y * stride] |= 0x80;
        art_buf[y * stride + ((w - 1) >> 3)] |= 0x80 >> ((w - 1) & 7);
    }
    art_buf[stride] |= 0x40;
    art_buf[stride + ((w - 2) >> 3)] |= 0x80 >> ((w - 2) & 7);
    art_buf[(h - 2) * stride] |= 0x40;
    art_buf[(h - 2) * stride + ((w - 2) >> 3)] |= 0x80 >> ((w - 2) & 7);
}

static unsigned char __fastcall__ rank_of(char c)
{
    static const char order[] = "23456789TJQKA";
    const char *p = strchr(order, c);
    return p ? p - order : 0xFF;
}

static unsigned char __fastcall__ suit_of(char c)
{
    return c == 'C' ? 0 : c == 'D' ? 1 : c == 'H' ? 2 : c == 'S' ? 3 : 0xFF;
}

/* card "KS" ("??": its back) at cards x, y of the screen */
static void __fastcall__ card_o(unsigned char x, unsigned char y, const char *c)
{
    unsigned char r = rank_of(c[0]), s = suit_of(c[1]), i;
    memset(art_buf, 0, 3 * 32);
    frame(3, 23, 32);
    if (r == 0xFF || s == 0xFF) {
        /* the back: a frame inside, a fine lattice in it */
        for (i = 3; i < 29; ++i) {
            art_buf[i * 3] |= 0x10;
            art_buf[i * 3 + 2] |= 0x08;
            if (i > 4 && i < 27) {
                art_buf[i * 3] |= (i & 1) ? 0x05 : 0x02;
                art_buf[i * 3 + 1] |= (i & 1) ? 0x55 : 0xAA;
                art_buf[i * 3 + 2] |= (i & 1) ? 0x40 : 0xA0;
            }
        }
        art_buf[3 * 3] |= 0x1F, art_buf[3 * 3 + 1] = 0xFF, art_buf[3 * 3 + 2] |= 0xF8;
        art_buf[28 * 3] |= 0x1F, art_buf[28 * 3 + 1] = 0xFF, art_buf[28 * 3 + 2] |= 0xF8;
        theme_rect(x, 3, y, 4, theme_none() ? 0 : SKY2);
    } else {
        art_put(3, 3, 3, art_rank[r], 7);
        art_put(3, 3, 12, art_small[s], 7);
        art_put(3, 10, 18, art_big[s], 11);
        theme_rect(x, 3, y, 4, theme_none() ? 0 : (s == 1 || s == 2) ? RED : PAPER);
    }
    WBitmapUp(art_buf, x, 3, (unsigned int)y << 3, 32 | 0x8000);
}

/* die showing v (1-6; 0 blank) at cards x, y; colour c */
static void __fastcall__ die_o(unsigned char x, unsigned char y, unsigned char v, unsigned char c)
{
    static const unsigned char px[3] = { 6, 13, 20 };
    /* the pips of 1-6 as bits: 0 top left, 1 top right, 2 middle left,
       3 centre, 4 middle right, 5 bottom left, 6 bottom right */
    static const unsigned char pips[7] = { 0, 0x08, 0x41, 0x49, 0x63, 0x6B, 0x77 };
    static const unsigned char pxy[7][2] = { { 0, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { 0, 2 }, { 2, 2 } };
    unsigned char i, m = v <= 6 ? pips[v] : 0;
    memset(art_buf, 0, 4 * 32);
    frame(4, 31, 31);
    for (i = 0; i < 7; ++i)
        if (m & (1 << i))
            art_put(4, px[pxy[i][0]], px[pxy[i][1]], art_pip, 6);
    theme_rect(x, 4, y, 4, theme_none() ? 0 : c);
    WBitmapUp(art_buf, x, 4, (unsigned int)y << 3, 32 | 0x8000);
}

#pragma code-name ("CODE")
#pragma rodata-name ("RODATA")

static unsigned char bank3;

static void to3(void)
{
    if (!bank3) {
        LoadOverlay(3, 0);
        bank3 = r1L;
    }
    *(volatile unsigned char *)0x00 = bank3;
}

void __fastcall__ art_card(unsigned char x, unsigned char y, const char *c)
{
    to3();
    card_o(x, y, c);
    *(volatile unsigned char *)0x00 = appBank;
}

void __fastcall__ art_die(unsigned char x, unsigned char y, unsigned char v, unsigned char c)
{
    to3();
    die_o(x, y, v, c);
    *(volatile unsigned char *)0x00 = appBank;
}

/* an empty place for a card: cleared to the table */
void __fastcall__ art_nocard(unsigned char x, unsigned char y, unsigned char felt)
{
    fj_area(x, y, 3, 4, felt);
}

