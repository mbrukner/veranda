/* FujiBarrage on Veranda: the canvas's drawing (main RAM; bar.h): what
   overlay 2 (the field) and overlay 4 (the script player) both draw with.
   The canvas (vrcanvas.h): pixel (x, y) at VRAM $02800 + 320 y + x; the
   field's rows from FIELD_TOP. Air is the sky's colour of its row, dirt
   the dirt's of its row (skyc, dirtc), so "is this dirt?" is a look at the
   pixel.
   MIT licence (see LICENSE). */
#include <string.h>
#include "bar.h"

#define IMG     0x15600UL       /* the tanks' pictures (13 angles), then the shield's */
#define SPR     0x1FC00UL       /* sprite attributes */
#define SPR_TANK 16             /* sprites 16-25 the tanks, 26-35 their shields */
#define SPR_SHLD 26

unsigned int fxr_x, fxr_w;
unsigned char fxr_y, fxr_h, fxr_c;
unsigned int rowa[240];                 /* canvas row y: VRAM address, low 16 bits */
unsigned char rowh[240];                /* ... bit 16 */
unsigned char skyc[200], dirtc[200];
unsigned int skypal[25];

static const unsigned char circ64[65] = {
    64, 64, 64, 64, 64, 64, 64, 64, 63, 63, 63, 63, 63, 63, 62, 62, 62, 62, 61, 61, 61, 60, 60, 60, 59, 59, 58,
    58, 58, 57, 57, 56, 55, 55, 54, 54, 53, 52, 51, 51, 50, 49, 48, 47, 46, 46, 44, 43, 42, 41, 40, 39, 37, 36,
    34, 33, 31, 29, 27, 25, 22, 19, 16, 11, 0 };

/*---------------------------------------------------------------- VRAM */
void __fastcall__ vaddr(unsigned long a, unsigned char inc)
{
    VCTRL = 0;
    VAL = (unsigned char)a;
    VAM = (unsigned char)(a >> 8);
    VAH = (unsigned char)(a >> 16) | inc;
}

/* port 0 at canvas (x, y) */
void __fastcall__ cat(unsigned int x, unsigned char y, unsigned char inc)
{
    unsigned int a = rowa[y] + x;
    VCTRL = 0;
    VAL = (unsigned char)a;
    VAM = a >> 8;
    VAH = (rowh[y] + (a < x)) | inc;
}

/* both ports at canvas (x, y), step 1: read port 0, write port 1 */
void __fastcall__ cat2(unsigned int x, unsigned char y)
{
    unsigned int a = rowa[y] + x;
    unsigned char h = (rowh[y] + (a < x)) | INC1;
    VCTRL = 1;
    VAL = (unsigned char)a;
    VAM = a >> 8;
    VAH = h;
    VCTRL = 0;
    VAL = (unsigned char)a;
    VAM = a >> 8;
    VAH = h;
}


/* field pixels (clipped) */
void __fastcall__ pset(int x, int y, unsigned char c)
{
    if ((unsigned int)x >= FIELD_W || (unsigned int)y >= FIELD_H)
        return;
    cat(x, FIELD_TOP + y, 0);
    VD0 = c;
}

unsigned char __fastcall__ pget(int x, int y)
{
    if ((unsigned int)x >= FIELD_W || (unsigned int)y >= FIELD_H)
        return 0;
    cat(x, FIELD_TOP + y, 0);
    return VD0;
}

void __fastcall__ pair(int x, int y)
{
    if ((unsigned int)x < FIELD_W && (unsigned int)y < FIELD_H)
        pset(x, y, skyc[y]);
}

unsigned char __fastcall__ fx_rect(unsigned int a)
{
    unsigned char y, n;
    unsigned int k;
    (void)a;
    for (y = fxr_y, n = fxr_h; n; --n, ++y) {
        cat(fxr_x, y, INC1);
        for (k = fxr_w; k; --k)
            VD0 = fxr_c;
    }
    return 0;
}

void __fastcall__ spr(unsigned char n, unsigned long im, int x, int y, unsigned char z, unsigned char pal_)
{
    vaddr(SPR + n * 8, INC1);
    VD0 = (unsigned char)(im >> 5);
    VD0 = (unsigned char)(im >> 13);
    VD0 = (unsigned char)x;
    VD0 = (x >> 8) & 3;
    VD0 = (unsigned char)y;
    VD0 = (y >> 8) & 3;
    VD0 = z;
    VD0 = 0x50 | pal_;
}

unsigned char __fastcall__ fx_tanks(unsigned int a)
{
    unsigned char s, on;
    struct tank *t;
    tanks_on = a;
    for (s = 0; s < SEATS; ++s) {
        t = &tk[s];
        on = a && t->alive && t->kind;
        spr(SPR_TANK + s, IMG + ((t->ang + 7) / 15) * 128, t->x - 8, FIELD_TOP + t->y - 16, on ? 0x08 : 0, TANKROW(s));
        spr(SPR_SHLD + s, IMG + 13 * 128, t->x - 8, FIELD_TOP + t->y - 16, on && t->shield ? 0x08 : 0, TANKROW(s));
    }
    return 0;
}

/*---------------------------------------------------------------- the field */
void __fastcall__ bits(unsigned char a, unsigned char e)
{
    if (e > FIELD_H)
        e = FIELD_H;
    for (; a < e; ++a)
        tcol[a >> 3] |= 0x80 >> (a & 7);
}

/* an entry (the protocol's column code) into tcol: its length */
unsigned char __fastcall__ entry(const unsigned char *p)
{
    unsigned char v = *p, n, k;
    memset(tcol, 0, sizeof tcol);
    if (v < 0xF0) {
        bits(v, FIELD_H);
        return 1;
    }
    n = v - 0xF0;
    for (k = 0; k < n; ++k)
        bits(p[1 + 2 * k], p[2 + 2 * k]);
    return 1 + 2 * n;
}

void __fastcall__ col_draw(unsigned int x)
{
    unsigned char y, m = 0x80, i = 0, b = tcol[0];
    cat(x, FIELD_TOP, INC320);
    for (y = 0; y < FIELD_H; ++y) {
        VD0 = (b & m) ? dirtc[y] : skyc[y];
        m >>= 1;
        if (!m) {
            m = 0x80;
            b = tcol[++i];
        }
    }
}

/*---------------------------------------------------------------- lines and ellipses */
/* the beam's pixels: c, or air (c 0) */
void __fastcall__ dline(int x0, int y0, int x1, int y1, unsigned char c)
{
    int dx = x1 - x0, dy = y1 - y0, sx = 1, sy = 1, e, e2;
    unsigned int n = 0;
    if (dx < 0) {
        dx = -dx;
        sx = -1;
    }
    if (dy < 0) {
        dy = -dy;
        sy = -1;
    }
    e = dx - dy;
    for (;;) {
        if (c)
            pset(x0, y0, c);
        else
            pair(x0, y0);
        if ((x0 == x1 && y0 == y1) || ++n > 700)
            return;
        e2 = e << 1;
        if (e2 > -dy) {
            e -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            e += dx;
            y0 += sy;
        }
    }
}

/* the half width of an ellipse of radii rx, ry at row offset d (-1: past it) */
int __fastcall__ hw(unsigned char rx, unsigned char ry, unsigned char d)
{
    if (!ry || d > ry)
        return -1;
    return ((unsigned int)rx * circ64[((unsigned int)d << 6) / ry]) >> 6;
}


void __fastcall__ span(int x0, int x1, int y, unsigned char mode, unsigned char c)
{
    unsigned char v, cy;
    if ((unsigned int)y >= FIELD_H || x1 < 0 || x0 >= FIELD_W)
        return;
    if (x0 < 0)
        x0 = 0;
    if (x1 >= FIELD_W)
        x1 = FIELD_W - 1;
    if (x0 > x1)
        return;
    cy = FIELD_TOP + y;
    if (mode == E_CUT) {
        cat(x0, cy, INC1);
        c = skyc[y];
        for (; x0 <= x1; ++x0)
            VD0 = c;
        return;
    }
    cat2(x0, cy);
    if (mode == E_DIRT)
        c = dirtc[y];
    for (; x0 <= x1; ++x0) {
        v = VD0;
        if (mode == E_OUT)
            VD1 = ISFIRE(v) ? skyc[y] : v;
        else
            VD1 = ISDIRT(v) ? v : c;
    }
}

void __fastcall__ ell(int cx, int cy, unsigned char rx, unsigned char ry, unsigned char prx, unsigned char pry,
                             unsigned char mode, unsigned char c)
{
    unsigned char d;
    int w, pw;
    for (d = 0; d <= ry; ++d) {
        w = hw(rx, ry, d);
        if (w < 0)
            continue;
        pw = mode >= E_CUT ? -1 : hw(prx, pry, d);
        if (pw >= w)
            continue;
        if (pw < 0) {
            span(cx - w, cx + w, cy - d, mode, c);
            if (d)
                span(cx - w, cx + w, cy + d, mode, c);
        } else {
            span(cx - w, cx - pw - 1, cy - d, mode, c);
            span(cx + pw + 1, cx + w, cy - d, mode, c);
            if (d) {
                span(cx - w, cx - pw - 1, cy + d, mode, c);
                span(cx + pw + 1, cx + w, cy + d, mode, c);
            }
        }
    }
}
