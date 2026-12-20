/* gamekit (DECISIONS V850-V851): Pixel Editor's files into VRAM and RAM
   banks. The level: name.mhd (the map's size, the tiles' format), .til
   into VRAM at GK_TILES, .map after it (a 512-byte step), .att into RAM
   banks (a byte a cell), .pal into gk_pal (gk_begin shows it). The hero:
   name.ani (its format, hitbox, animations), .spr after the map (a
   32-byte step), its palette row from its .pal over the level's. A file
   whose size is two more than whole units has Pixel Editor's 2-byte
   header (View > 2-byte file header): it is skipped.
   MIT licence (see LICENSE). */
#include <string.h>
#include <stdlib.h>
#include <veranda.h>
#include <vr.h>
#include "gamekit.h"
#include "gkint.h"

unsigned int gk_mapw, gk_maph, gk_pixw, gk_pixh;
unsigned char gk_tw, gk_th, gk_tiles, gk_sw, gk_sh, gk_frames;
unsigned char gk_hx, gk_hy, gk_hw, gk_hh;
char gk_errname[GK_NAME + 5];
struct gk_anim gk_anims[8];
unsigned char gk_nanims;
unsigned char gk_ink = 1, gk_paper;

unsigned long gk_mbase, gk_sbase;
unsigned int gk_sbytes;
unsigned char gk_sbpp, gk_srow, gk_tbpp, gk_twl, gk_thl, gk_mwl;
unsigned char gk_abank, gk_anb;
unsigned char gk_pal[512];
unsigned char gk_buf[256];
char gk_lname[GK_NAME + 1];

static char hname[GK_NAME + 1];
static unsigned char rh;
static unsigned int rp, rn;
static char line[48];
static char *word;
static unsigned long got;

void __fastcall__ gk_vaddr(unsigned long a)
{
    VCTRL = 0;
    VADDRL = a;
    VADDRM = a >> 8;
    VADDRH = ((a >> 16) & 1) | 0x10;
}

/* base + ext into gk_errname, opened: 1 if there */
static unsigned char __fastcall__ r_open(const char *base, const char *ext)
{
    strcpy(gk_errname, base);
    strcat(gk_errname, ext);
    rp = rn = 0;
    rh = vr_fopen(gk_errname, 'r');
    return rh != 0;
}

static int r_byte(void)
{
    if (rp == rn) {
        rn = FRead(rh, gk_buf, 256);
        rp = 0;
        if (!rn || rn > 256)
            return -1;
    }
    return gk_buf[rp++];
}

/* a line (no CR, LF) into line: 0 at the end */
static unsigned char r_line(void)
{
    int c;
    unsigned char n = 0;
    for (;;) {
        c = r_byte();
        if (c < 0) {
            if (!n)
                return 0;
            break;
        }
        if (c == '\n')
            break;
        if (c != '\r' && n < sizeof line - 1)
            line[n++] = c;
    }
    line[n] = 0;
    word = line;
    return 1;
}

/* the next word of line (0 terminated in place), "" at its end */
static char *next(void)
{
    char *w;
    while (*word == ' ' || *word == '\t')
        ++word;
    w = word;
    while (*word && *word != ' ' && *word != '\t')
        ++word;
    if (*word)
        *word++ = 0;
    return w;
}

static unsigned int num(void)
{
    return atoi(next());
}

/* a file's bytes (0: none) */
static unsigned long __fastcall__ fsize(const char *base, const char *ext)
{
    unsigned long n = 0;
    unsigned int k;
    if (!r_open(base, ext))
        return 0;
    while ((k = FRead(rh, gk_buf, 256)) != 0 && k <= 256)
        n += k;
    FClose(rh);
    return n;
}

/* the file's bytes from skip (and the 2-byte header when its size is two
   more than whole units) to sink: 0 VRAM at at, 1 the attributes' RAM
   banks from offset at (a multiple of 256), 2 gk_pal + at; at most max;
   got: how many */
static unsigned char __fastcall__ load(const char *base, const char *ext, unsigned char sink, unsigned long at,
                                       unsigned long max, unsigned long unit, unsigned int skip)
{
    unsigned long n = fsize(base, ext);
    unsigned int k, i;
    unsigned char keep;
    got = 0;
    if (!n || !r_open(base, ext))
        return GK_ENOFILE;
    if (n % unit == 2)
        skip += 2;
    while (skip) {
        k = skip > 256 ? 256 : skip;
        if (FRead(rh, gk_buf, k) != k)
            break;
        skip -= k;
    }
    if (sink == 0)
        gk_vaddr(at);
    while (got < max) {
        k = FRead(rh, gk_buf, 256);
        if (!k || k > 256)
            break;
        if (got + k > max)
            k = max - got;
        if (sink == 0) {
            for (i = 0; i < k; ++i)
                VDATA = gk_buf[i];
        } else if (sink == 1) {
            /* (256-byte steps from a multiple of 256: never across a bank) */
            keep = RAMBANK;
            RAMBANK = gk_abank + (unsigned char)((at + got) >> 13);
            memcpy((void *)(0xA000 + (unsigned int)((at + got) & 8191)), gk_buf, k);
            RAMBANK = keep;
        } else
            memcpy(gk_pal + at + got, gk_buf, k);
        got += k;
    }
    FClose(rh);
    return GK_OK;
}

static unsigned char __fastcall__ mlg(unsigned int v)
{
    return v == 32 ? 5 : v == 64 ? 6 : v == 128 ? 7 : v == 256 ? 8 : 0;
}

/* the map and the attributes: into VRAM at gk_mbase and the banks */
unsigned char gk_reload_map(void)
{
    unsigned long cells = (unsigned long)gk_mapw * gk_maph;
    unsigned char i, keep;
    if (load(gk_lname, ".map", 0, gk_mbase, cells * 2, cells * 2, 0))
        return GK_ENOFILE;
    if (got != cells * 2)
        return GK_EFORMAT;
    /* (a .att shorter than the map, or none: the rest empty) */
    keep = RAMBANK;
    for (i = 0; i < gk_anb; ++i) {
        RAMBANK = gk_abank + i;
        memset((void *)0xA000, 0, 8192);
    }
    RAMBANK = keep;
    load(gk_lname, ".att", 1, 0, cells, cells, 0);
    return GK_OK;
}

/* (V1284) the first load, before gk_begin: the pointer off and the
   screen in the ink's colour while the files come, so the program's
   start is a dark screen, not the 320 x 240 mode's white paper with the
   pointer (twice its size in that mode); an error puts the pointer back
   for the program's alert */
static void blank(void)
{
    unsigned char d = dispBufferOn;
    MouseOff();
    dispBufferOn = ST_WR_FORE;          /* (the back screen is gamekit's VRAM) */
    SetPattern(1);
    WRectangle(0, 0, screenWidth - 1, screenHeight - 1);
    dispBufferOn = d;
}

static unsigned char __fastcall__ load_all(const char *level, const char *hero);

unsigned char __fastcall__ gk_load(const char *level, const char *hero)
{
    unsigned char e, on = gk_on;
    if (!on)
        blank();
    e = load_all(level, hero);
    if (e && !on)
        MouseUp();
    return e;
}

static unsigned char __fastcall__ load_all(const char *level, const char *hero)
{
    unsigned char e, i, n, j;
    char *w;
    unsigned int best, dark, c;
    unsigned long cells, tb;
    strncpy(gk_lname, level, GK_NAME);
    gk_lname[GK_NAME] = 0;
    strncpy(hname, hero, GK_NAME);
    hname[GK_NAME] = 0;
    /* the level's size and format (.mhd) */
    gk_mapw = gk_maph = 0;
    gk_tw = gk_th = 8;
    gk_tbpp = 4;
    if (!r_open(gk_lname, ".mhd"))
        return GK_ENOFILE;
    while (r_line()) {
        w = next();
        if (!strcmp(w, "map")) {
            gk_mapw = num();
            gk_maph = num();
        } else if (!strcmp(w, "tiles")) {
            gk_tw = num();
            gk_th = num();
            gk_tbpp = num();
        }
    }
    FClose(rh);
    if (!mlg(gk_mapw) || !mlg(gk_maph) || (gk_tw != 8 && gk_tw != 16) || (gk_th != 8 && gk_th != 16)
        || (gk_tbpp != 1 && gk_tbpp != 2 && gk_tbpp != 4 && gk_tbpp != 8))
        return GK_EFORMAT;
    gk_mwl = mlg(gk_mapw);
    gk_twl = 3 + (gk_tw == 16);
    gk_thl = 3 + (gk_th == 16);
    gk_pixw = gk_mapw << gk_twl;
    gk_pixh = gk_maph << gk_thl;
    /* the hero's format, hitbox and animations (.ani) */
    gk_sw = gk_sh = 16;
    gk_sbpp = 4;
    gk_srow = 0;
    gk_hw = 0;
    gk_nanims = 0;
    if (!r_open(hname, ".ani"))
        return GK_ENOFILE;
    while (r_line()) {
        w = next();
        if (!strcmp(w, "sprite")) {
            gk_sw = num();
            gk_sh = num();
            gk_sbpp = num();
            gk_srow = num() & 15;
        } else if (!strcmp(w, "hitbox")) {
            gk_hx = num();
            gk_hy = num();
            gk_hw = num();
            gk_hh = num();
        } else if (!strcmp(w, "anim") && gk_nanims < 8) {
            struct gk_anim *a = &gk_anims[gk_nanims++];
            strncpy(a->name, next(), 8);
            a->name[8] = 0;
            a->first = num();
            a->last = num();
            a->fps = num();
            w = next();
            a->how = *w == 'p' ? 1 : *w == 'o' ? 2 : 0;
            if (!a->fps || a->fps > 60)
                a->fps = 8;
        }
    }
    FClose(rh);
    if ((gk_sw != 8 && gk_sw != 16 && gk_sw != 32 && gk_sw != 64) || (gk_sh != 8 && gk_sh != 16 && gk_sh != 32
        && gk_sh != 64) || (gk_sbpp != 4 && gk_sbpp != 8))
        return GK_EFORMAT;
    if (!gk_hw || !gk_hh || gk_hx + gk_hw > gk_sw || gk_hy + gk_hh > gk_sh) {
        gk_hx = gk_hy = 0;
        gk_hw = gk_sw;
        gk_hh = gk_sh;
    }
    gk_sbytes = (unsigned int)gk_sw * gk_sh * gk_sbpp / 8;
    /* the attributes' RAM banks */
    cells = (unsigned long)gk_mapw * gk_maph;
    n = (unsigned char)((cells + 8191) >> 13);
    if (n > gk_anb) {
        if (gk_anb)
            BankFree(gk_abank);
        gk_anb = 0;
        gk_abank = BankAlloc(n);
        if (!gk_abank)
            return GK_EBANKS;
        gk_anb = n;
    }
    /* the tiles, the map, the frames */
    tb = (unsigned long)gk_tw * gk_th * gk_tbpp / 8;
    if ((e = load(gk_lname, ".til", 0, GK_TILES, GK_VEND - GK_TILES, tb, 0)) != 0)
        return e;
    gk_tiles = got / tb > 255 ? 255 : (unsigned char)(got / tb);
    gk_mbase = (GK_TILES + got + 511) & ~511UL;
    if (gk_mbase + cells * 2 + gk_sbytes > GK_VEND)
        return GK_EBIG;
    if ((e = gk_reload_map()) != 0)
        return e;
    gk_sbase = (gk_mbase + cells * 2 + 31) & ~31UL;
    if ((e = load(hname, ".spr", 0, gk_sbase, GK_VEND - gk_sbase, gk_sbytes, 0)) != 0)
        return e;
    gk_frames = got / gk_sbytes > 255 ? 255 : (unsigned char)(got / gk_sbytes);
    if (!gk_frames)
        return GK_EFORMAT;
    /* the palette: the level's 256 entries, the hero's row over them (4 bpp) */
    if ((e = load(gk_lname, ".pal", 2, 0, 512, 512, 0)) != 0)
        return e;
    if (gk_sbpp == 4) {
        cells = fsize(hname, ".pal");           /* (a row alone: 32 bytes) */
        if (load(hname, ".pal", 2, gk_srow * 32, 32, cells <= 34 ? 32 : 512, cells <= 34 ? 0 : gk_srow * 32))
            return GK_ENOFILE;
    }
    /* the text's ink and paper: the lightest and the darkest of row 0 */
    best = 0;
    dark = 99;
    for (i = 1; i < 16; ++i) {
        j = gk_pal[i * 2];
        c = (j >> 4) + (j & 15) + (gk_pal[i * 2 + 1] & 15);
        if (c >= best) {
            best = c;
            gk_ink = i;
        }
        if (c < dark) {
            dark = c;
            gk_paper = i;
        }
    }
    return GK_OK;
}

static const char *const texts[] = {
    "Loaded.",
    "A file of the game is not there: ",
    "A level or sprite file is not Pixel Editor's.",
    "The level is too big for the video memory.",
    "Not enough memory: close other programs.",
};
static char etext[100];

const char *__fastcall__ gk_error_text(unsigned char e)
{
    if (e > GK_EBANKS)
        e = GK_EFORMAT;
    strcpy(etext, texts[e]);
    if (e == GK_ENOFILE)
        strcat(etext, gk_errname);
    return etext;
}
