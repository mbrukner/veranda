/* gate rects (tools/gate_rects.sh, DECISIONS V1030): the rectangles and
   rows of bank G and of bank GF (the 11th bank, at 1 MB or more) give the
   same pixels. As AUTOSTART: fills in every pattern, inverts, recovers,
   imprints, frames and lines, at every bit offset of their edges and
   widths of 1 to 600 pixels, on the foreground, the back screen and both,
   with the clip off and on; then a sum of both screens (VRAM $00000-
   $12BFF) and which stub WRectangle's goes through ("RECTS STUB <addr>":
   bank G's dispatcher or bank GF's); then the emulator ends. */
#include <veranda.h>

#define VERA_ADDR_L (*(volatile unsigned char *)0x9F20)
#define VERA_ADDR_M (*(volatile unsigned char *)0x9F21)
#define VERA_ADDR_H (*(volatile unsigned char *)0x9F22)
#define VERA_DATA0  (*(volatile unsigned char *)0x9F23)
#define VERA_CTRL   (*(volatile unsigned char *)0x9F25)

static char line[40];

static void hex4(char *p, unsigned int v)
{
    unsigned char i;
    for (i = 0; i < 4; ++i, v <<= 4)
        p[i] = "0123456789ABCDEF"[v >> 12];
}

static void log4(const char *t, unsigned int v)
{
    unsigned char i;
    for (i = 0; t[i]; ++i)
        line[i] = t[i];
    hex4(line + i, v);
    line[i + 4] = 0;
    LogText(line);
}

static void shapes(unsigned char sel, unsigned char clip)
{
    unsigned int x, y, w;
    unsigned char p = 0, k = 0;
    dispBufferOn = sel;
    clipOn = clip;
    if (clip) {
        leftMargin = 21;
        rightMargin = 590;
        windowTopW = 30;
        windowBottomW = 440;
    }
    for (y = 20, w = 1; y < 440; y += 9, w = w * 3 + 7) {
        if (w > 600)
            w -= 600;
        for (x = 1 + (y & 15); x + w < 639 && x < 600; x += w + 13 + (k & 7), ++k) {
            SetPattern(p);
            p = (p + 5) % 34;
            switch (k % 7) {
            case 0:
            case 1:
            case 2:
                WRectangle(x, y, x + w, y + 3 + (k & 7));
                break;
            case 3:
                WInvertRectangle(x, y, x + w, y + 5);
                break;
            case 4:
                WFrameRectangle(0x5A, x, y, x + w, y + 6);
                break;
            case 5:
                WHorizontalLine(0xC3, x, x + w, y + 1);
                WInvertLine(x, x + w, y + 2);
                break;
            case 6:
                if (sel == (ST_WR_FORE | ST_WR_BACK)) {
                    dispBufferOn = ST_WR_FORE;
                    WRecoverRectangle(x, y, x + w, y + 4);
                    WRecoverLine(x, x + w, y + 6);
                    dispBufferOn = ST_WR_BACK;
                    WImprintRectangle(x + 3, y + 1, x + w, y + 3);
                    dispBufferOn = sel;
                }
                break;
            }
        }
    }
    clipOn = 0;
}

void main(void)
{
    unsigned int s = 0, t = 0, n;
    unsigned char b, i;
    unsigned char *j;
    shapes(ST_WR_FORE | ST_WR_BACK, 0);
    shapes(ST_WR_FORE, 0);
    shapes(ST_WR_BACK, 0);
    shapes(ST_WR_FORE | ST_WR_BACK, 1);
    shapes(ST_WR_FORE, 1);
    VERA_CTRL = 0;
    VERA_ADDR_L = 0;
    VERA_ADDR_M = 0;
    VERA_ADDR_H = 0x10;
    for (i = 0; i < 3; ++i)             /* (3 x 25,600 bytes: both screens) */
        for (n = 0; n < 25600; ++n) {
            b = VERA_DATA0;
            s += b;
            t += s;
        }
    log4("RECTS SUM ", s);
    log4("RECTS SUM2 ", t);
    j = (unsigned char *)0x8A0C;        /* (WRectangle's jump: jmp S_k_WRectangle; jsr Disp0 or DispF) */
    j = (unsigned char *)(j[1] | j[2] << 8);
    log4("RECTS STUB ", j[1] | j[2] << 8);
    LogText("RECTS DONE");
    ((void (*)(void))0xFFFF)();
}
