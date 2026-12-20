/* gamekit (DECISIONS V856): the map's cells. The attributes (.att) are
   in RAM banks, a byte a cell row by row; a cell's bank is mapped at
   $A000 for the moment it is read (the bank the program had is put back).
   gk_hits is Try it's test: the hitbox's corners and every tile's step
   between them. MIT licence (see LICENSE). */
#include "gamekit.h"
#include "gkint.h"

unsigned int gk_fx, gk_fy;

/* (a cell's byte: cy * width + cx < 65536 for every map VERA has) */
unsigned char __fastcall__ gk_cell(unsigned int cx, unsigned int cy)
{
    unsigned int i;
    unsigned char keep, v;
    if (cx >= gk_mapw || cy >= gk_maph)
        return GK_SOLID;
    i = (cy << gk_mwl) + cx;
    keep = RAMBANK;
    RAMBANK = gk_abank + (i >> 13);
    v = *(unsigned char *)(0xA000 + (i & 8191));
    RAMBANK = keep;
    return v;
}

unsigned char __fastcall__ gk_attr(int x, int y)
{
    if (x < 0 || y < 0)
        return GK_SOLID;
    return gk_cell((unsigned int)x >> gk_twl, (unsigned int)y >> gk_thl);
}

void __fastcall__ gk_set_cell(unsigned int cx, unsigned int cy, unsigned int t, unsigned char a)
{
    unsigned int i;
    unsigned char keep;
    if (cx >= gk_mapw || cy >= gk_maph)
        return;
    i = (cy << gk_mwl) + cx;
    keep = RAMBANK;
    RAMBANK = gk_abank + (i >> 13);
    *(unsigned char *)(0xA000 + (i & 8191)) = a;
    RAMBANK = keep;
    gk_vaddr(gk_mbase + (unsigned long)i * 2);
    VDATA = t;
    VDATA = t >> 8;
}

unsigned char __fastcall__ gk_hits(int x, int y, unsigned char a)
{
    int l = x + gk_hx, t = y + gk_hy, r = l + gk_hw - 1, b = t + gk_hh - 1, i, j;
    for (j = t; ; j += gk_th) {
        if (j > b)
            j = b;
        for (i = l; ; i += gk_tw) {
            if (i > r)
                i = r;
            if (gk_attr(i, j) == a)
                return 1;
            if (i == r)
                break;
        }
        if (j == b)
            break;
    }
    return 0;
}

unsigned char __fastcall__ gk_find(unsigned char a)
{
    unsigned int x, y;
    for (y = 0; y < gk_maph; ++y)
        for (x = 0; x < gk_mapw; ++x)
            if (gk_cell(x, y) == a) {
                gk_fx = x;
                gk_fy = y;
                return 1;
            }
    return 0;
}

unsigned char __fastcall__ gk_take(int x, int y, unsigned char a, unsigned int t)
{
    int l = x + gk_hx, u = y + gk_hy, r = l + gk_hw - 1, b = u + gk_hh - 1, i, j;
    unsigned char n = 0;
    for (j = u; ; j += gk_th) {
        if (j > b)
            j = b;
        for (i = l; ; i += gk_tw) {
            if (i > r)
                i = r;
            if (i >= 0 && j >= 0 && gk_attr(i, j) == a) {
                gk_set_cell((unsigned int)i >> gk_twl, (unsigned int)j >> gk_thl, t, GK_EMPTY);
                ++n;
            }
            if (i == r)
                break;
        }
        if (j == b)
            break;
    }
    return n;
}
