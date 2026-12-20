/*
 * share.c -- what Veranda Radio's two windows share, in main RAM (V1080):
 * ui.c (overlay 1, the radio) and find.c (overlay 5, Find stations) draw
 * with these, and each is appBank while it is shown; Alt+Tab's routines,
 * which must run whichever of them is.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include <vrwin.h>
#include "../sysui/sysui.h"
#include "ui.h"
#include "net.h"

unsigned char hilite;
char sb[80];

/* the network looked after while the window is drawn at length (a row at
   a time): vrnet's pulls have deadlines of half a second, and a packet cut
   short by one is lost (V433). An internet station's blocks are taken too
   (V1084): a window drawn a moment after it began to play emptied the
   ring */
void pump(void)
{
    if (op == OP_VMP3)
        radio_poll();
    else if (net_on)
        net_poll();
}

void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

/* either window's frame: the whole screen under the menu bar. vr_win (the
   SDK's) fills all of it at once, whole rows with the interrupt off
   (V206): some 20 ms, in which the UART loses bytes of a station that
   plays (V1084): here 16 rows at a time, the last column by itself, the
   network looked after between */
const struct vrwin rwin = { 0, 2, 80, 58, 0, 2, VW_CLOSE };

void window(const char *title, unsigned char tool)
{
    unsigned int y;
    theme_load();
    for (y = 16; y < 480; y += 16) {
        clear(0, y, 638, y + 15);
        pump();
    }
    clear(639, 16, 639, 479);
    theme_rect(0, 80, 2, 58, 0);
    if (tool) {
        WHorizontalLine(0xFF, 0, 639, ((unsigned int)(tool + 4) << 3) - 1);
        theme_rect(0, 80, 4, tool, CHROME);
    }
    WHorizontalLine(0xFF, 0, 639, 464);
    theme_rect(0, 80, 58, 2, CHROME);
    vr_win_title(&rwin, title);
}

/* s into sb, cut to w pixels ("..." if cut) */
void fit(const char *s, unsigned int w, unsigned char bold)
{
    unsigned char i = 0, j;
    unsigned int x = 0, dots;
    UseFont(ui_fnt);                    /* (V503: Gate Sans 12 when there is one) */
    dots = 3 * (GetCharWidth('.') + bold);
    while (s[i] && i < 70) {
        sb[i] = s[i];
        x += GetCharWidth(s[i]) + bold;
        ++i;
    }
    sb[i] = 0;
    if (x > w) {
        while (i && x + dots > w) {
            --i;
            x -= GetCharWidth(sb[i]) + bold;
        }
        for (j = 0; j < 3; ++j)
            sb[i++] = '.';
        sb[i] = 0;
    }
    UseSystemFont();
}

/* a key of a toolbar: w cards from card x, in the 3 card rows from y */
void keybox(unsigned char x, unsigned char w, unsigned char y, unsigned char c)
{
    unsigned int l = (unsigned int)x << 3, r = l + ((unsigned int)w << 3) - 1, t = (unsigned int)y << 3;
    clear(l, t, r, t + 22);
    theme_rect(x, w, y, 3, c);
    ++t;
    WHorizontalLine(0xFF, l + 2, r - 2, t);
    WHorizontalLine(0xFF, l + 2, r - 2, t + 20);
    WHorizontalLine(0xFF, l + 1, r - 1, t + 19);
    WVerticalLine(0xFF, l, t + 2, t + 18);
    WVerticalLine(0xFF, r, t + 2, t + 18);
    WDrawPoint(DRAW_INK, l + 1, t + 1);
    WDrawPoint(DRAW_INK, r - 1, t + 1);
}

/* a list's scroll bar, h rows from y: a frame, its thumb where the rows
   shown are (the SDK's vrscroll is 1.7 KB of main RAM) */
void sbar(unsigned int x, unsigned int y, unsigned int h, unsigned char n, unsigned char shown, unsigned char top)
{
    unsigned int t = 0, len = h - 4;
    clear(x, y, x + 15, y + h - 1);
    WFrameRectangle(0xFF, x + 2, y, x + 13, y + h - 1);
    if (n > shown) {
        t = (unsigned int)((unsigned long)len * top / n);
        len = (unsigned int)((unsigned long)len * shown / n);
    }
    SetPattern(1);
    WRectangle(x + 4, y + 2 + t, x + 11, y + 1 + t + len);
}

/* where the pointer was pressed (read whole: the interrupt moves it) */
unsigned int clk_x, clk_y;
void click_at(void)
{
    do {
        clk_x = mouseXPos;
        clk_y = mouseYPosW;
    } while (clk_x != mouseXPos || clk_y != mouseYPosW);
}

/* Alt+Tab: Veranda calls nothing of a program put aside: the music
   pauses, and goes on when the program is back (vrnet's own aside first) */
static unsigned char asided, aside_play;
unsigned int net_aside;
struct theme seen_theme;

/* (V1094) the modem's fast link left, the line vrnet's again (5.5 s at
   most, when the modem does not answer): before the interrupt stops (a
   box, V68), another program or the end */
void hq_leave(void)
{
    if (hq_on)
        far2(hq_bank, hq_end);
}

void aside(void)
{
    hq_leave();                         /* (before vrnet's: the frames are counted still) */
    if (net_aside)
        ((void (*)(void))net_aside)();
    aside_play = rstate == R_PLAY && !paused;
    if (aside_play)
        radio_pause(1);
    asided = 1;
    LOG("RD ASIDE", 0);
}

unsigned char back_aside(void)
{
    if (!asided)
        return 0;
    asided = 0;
    eng_irq_on();
    theme_load();
    if (aside_play)
        radio_pause(0);
    LOG("RD BACK", 0);
    return memcmp(&seen_theme, &theme, sizeof theme) != 0;
}
