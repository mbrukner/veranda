/* FujiBarrage on Veranda: the field (overlay 2; bar.h): the palette, the
   tanks' pictures, the field drawn from the terrain bank and the TERRAIN
   frames. (The drawing itself: draw.c, main RAM; the script player:
   play.c, overlay 4.) The kernel's
   canvas mode (320 x 240, a byte a pixel: vrcanvas.h) holds the HUD's
   band (rows 0-39) and the field (rows 40-239: the 320 x 200 the HELLO
   declares). Air is the sky's colour of its row, dirt the dirt's of its
   row, so a column is drawn from its 200 bits alone and "is this dirt?"
   is a look at the pixel. The field's truth (the TERRAIN and the
   scripts' SETTLE columns) is kept as bits in the terrain bank (low.c),
   so the field can be drawn again after a box or the shop.

   The tanks are VERA sprites (16 x 16, 4 bpp; ours, drawn below), one
   palette row each, between the canvas and the kernel's 1 bpp screen: the
   effects never have to save what is under a tank.

   The script player follows the protocol's rules (docs/FUJINET.md,
   "FujiBarrage: the script"): each frame every track, path, blast, flow,
   dirt ball, beam and settle moves a step, then the ops due run, up to an
   OP_WAIT or OP_END; tracks run the server's own integers (12.12 fixed
   point), so the shells land where the server says.
   MIT licence (see LICENSE). */#include <string.h>
#include <vr.h>
#include <vrcanvas.h>
#include "bar.h"
#include "../common/fjtcp.h"

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma data-name ("OVL2DATA")
#pragma bss-name ("OVL2BSS")

#define IMG     0x15600UL
#define PSG     0x1F9C0UL

static const signed char cos15[13] = { 64, 62, 55, 45, 32, 17, 0, -17, -32, -45, -55, -62, -64 };
static const signed char sin15[13] = { 0, 17, 32, 45, 55, 62, 64, 62, 55, 45, 32, 17, 0 };

/*---------------------------------------------------------------- the palette */
static unsigned int pal[25];

static unsigned int __fastcall__ mix(unsigned int a, unsigned int b, unsigned char i, unsigned char n)
{
    unsigned int r = 0;
    unsigned char k, ca, cb;
    for (k = 0; k < 12; k += 4) {
        ca = (a >> k) & 15;
        cb = (b >> k) & 15;
        r |= (unsigned int)((ca * (n - i) + cb * i + n / 2) / n) << k;
    }
    return r;
}

static const unsigned int skies[7][2] = {
    { 0x5AE, 0x5AE }, { 0x27C, 0x9DF }, { 0x003, 0x126 }, { 0x444, 0x888 },
    { 0x418, 0xF95 }, { 0x210, 0x432 }, { 0x000, 0x000 } };
static const unsigned int dirts[8][2] = {
    { 0x6A3, 0x241 }, { 0xB85, 0x421 }, { 0xDC8, 0x754 }, { 0x999, 0x333 },
    { 0xC64, 0x511 }, { 0xEEF, 0x88A }, { 0x8B5, 0x353 }, { 0xA7C, 0x325 } };
static const unsigned int fires[7] = { 0xFF8, 0xFF4, 0xFE0, 0xFB0, 0xF80, 0xF40, 0xD20 };
static const unsigned int tankc[10] = { 0xF44, 0x48F, 0x4D4, 0xFE4, 0xF4F, 0x4EE, 0xF94, 0xEEE, 0xA6F, 0xAF4 };
static const unsigned int misc[8] = { 0xFFF, 0xF4F, 0xDDC, 0x333, 0x888, 0xFD6, 0x3A3, 0xD33 };

unsigned char __fastcall__ fx_palette(unsigned int a)
{
    unsigned char i, s = st[OFF_SKY], d = st[OFF_PALETTE];
    (void)a;
    if (s > 6)
        s = 1;
    d &= 7;
    for (i = 0; i < 25; ++i)
        skypal[i] = mix(skies[s][0], skies[s][1], i, 24);
    vr_canvas_palette(skypal, SKY0, 25);
    for (i = 0; i < 25; ++i)
        pal[i] = mix(dirts[d][0], dirts[d][1], i, 24);
    vr_canvas_palette(pal, DIRT0, 25);
    vr_canvas_palette(fires, FIRE0, 7);
    vr_canvas_palette(misc, C_SHELL, 8);
    for (i = 0; i < 10; ++i) {
        pal[0] = tankc[i];
        pal[1] = (tankc[i] >> 1) & 0x777;
        pal[2] = 0x333;
        pal[3] = 0xBBB;
        pal[4] = 0x9EF;
        vr_canvas_palette(pal, TANKC(i), 5);
    }
    return 0;
}

/*---------------------------------------------------------------- the tanks' pictures */
static const char body[6][13] = {
    "....1111....",
    "...111111...",
    ".1111111111.",
    "122222222221",
    "333333333333",
    ".3.33.33.33." };

static unsigned char img[128];

static void __fastcall__ ipix(unsigned char x, unsigned char y, unsigned char c)
{
    unsigned char *p;
    if (x > 15 || y > 15)
        return;
    p = img + (y << 3) + (x >> 1);
    if (x & 1)
        *p = (*p & 0xF0) | c;
    else
        *p = (*p & 0x0F) | (c << 4);
}

static void __fastcall__ iput(unsigned long a)
{
    unsigned char i;
    vaddr(a, INC1);
    for (i = 0; i < 128; ++i)
        VD0 = img[i];
}

static signed char __fastcall__ rnd64(int v)
{
    return v >= 0 ? (v + 32) >> 6 : -((-v + 32) >> 6);
}

unsigned char __fastcall__ fx_init(unsigned int a)
{
    unsigned char i, x, y, k;
    unsigned int r = 0x2800 + FIELD_TOP * 0;
    unsigned char h = 0;
    signed char dx, dy;
    (void)a;
    /* the canvas's rows */
    r = 0x2800;
    for (y = 0; y < 240; ++y) {
        rowa[y] = r;
        rowh[y] = h;
        if (r + 320 < r)
            ++h;
        r += 320;
    }
    for (y = 0; y < 200; ++y) {
        skyc[y] = SKY0 + (y >> 3);
        dirtc[y] = DIRT0 + (y >> 3);
    }
    for (i = 0; i < 13; ++i) {
        memset(img, 0, sizeof img);
        for (y = 0; y < 6; ++y)
            for (x = 0; x < 12; ++x)
                if (body[y][x] != '.')
                    ipix(x + 2, y + 10, body[y][x] - '0');
        for (k = 2; k <= 7; ++k) {
            dx = rnd64(k * cos15[i]);
            dy = rnd64(k * sin15[i]);
            ipix(8 + dx, 10 - dy, 4);
        }
        iput(IMG + i * 128);
    }
    memset(img, 0, sizeof img);
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x) {
            dx = x - 8;
            dy = y - 13;
            k = dx * dx + dy * dy;
            if (dy <= 0 && k >= 40 && k <= 58)
                ipix(x, y, 5);
        }
    iput(IMG + 13 * 128);
    return 0;
}

unsigned char __fastcall__ fx_field(unsigned int a)
{
    unsigned int x;
    (void)a;
    for (x = 0; x < FIELD_W; ++x) {
        ter_get(x);
        col_draw(x);
    }
    field_shown = 1;
    return 0;
}

/* a G frame: base, tv, flags, x16, entries (the caller checked the base) */
unsigned char __fastcall__ fx_terrain(unsigned int a)
{
    unsigned char i = 6, n = fjt_flen;
    unsigned int x = fjt_frame[4] | (fjt_frame[5] << 8);
    (void)a;
    while (i < n && x < FIELD_W) {
        i += entry(fjt_frame + i);
        ter_put(x);
        if (field_shown)
            col_draw(x);
        ++x;
    }
    return 0;
}

/*---------------------------------------------------------------- sounds (PSG voices 0 and 1) */
static unsigned char vol[2];


unsigned char __fastcall__ fx_sound(unsigned int a)
{
    unsigned char id = a, size = a >> 8, v;
    unsigned int f;
    if (!sound_on)
        return 0;
    v = id == 0 ? 1 : 0;        /* (a shot's sound on voice 1, the rest on 0) */
    f = id == 0 ? 1800 : id == 4 || id == 5 ? 3000 : 600 - size * 120;
    vol[v] = 40 + size * 7;
    vaddr(PSG + v * 4, INC1);
    VD0 = (unsigned char)f;
    VD0 = f >> 8;
    VD0 = 0xC0 | vol[v];
    VD0 = id == 0 || id == 4 || id == 5 ? 0x40 | 0x3F : 0xC0;   /* (sawtooth, or noise) */
    return 0;
}

static void snd_step(void)
{
    unsigned char v;
    for (v = 0; v < 2; ++v)
        if (vol[v]) {
            vol[v] = vol[v] > 3 ? vol[v] - 3 : 0;
            vaddr(PSG + v * 4 + 2, 0);
            VD0 = vol[v] ? 0xC0 | vol[v] : 0;
        }
}

/*---------------------------------------------------------------- the flash (nukes, OP_FLASH) */
static void flash_step(void)
{
    static unsigned int white[25];
    unsigned char i;
    if (!flash_left)
        return;
    if (flash_left == 8 || flash_left == 0xFE) {
        for (i = 0; i < 25; ++i)
            white[i] = 0xFFE;
        vr_canvas_palette(white, SKY0, 25);
    }
    if (flash_left == 0xFE)
        flash_left = 6;
    if (!--flash_left)
        vr_canvas_palette(skypal, SKY0, 25);
}

unsigned char __fastcall__ fx_fxstep(unsigned int a)
{
    (void)a;
    flash_step();
    snd_step();
    return 0;
}
