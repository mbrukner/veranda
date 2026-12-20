/* Gate game (DECISIONS V858): the game template's test build: its
   main.c unchanged, built with -Dmain=app_main and this file, which plays
   a script of keys (tests/sdk_play.s: into the X16 ROM's keyboard buffer,
   where the game reads them, as typed keys) and then app_main. At the
   script's end (or at frame GAME_STOP) a VRAM dump and the emulator
   stops.

   The keys: the fox walks right from the start, picks the first berry
   up, falls into the pond and stops at its far wall (collision); P
   pauses (the place logged) and P goes on; a jump with Right out of the
   pond; Esc ends the game (its score and place logged). The build has
   -DEnterDeskTop=gt_quit: the template's way back to the desktop here
   dumps VRAM (after gk_end: the screen put back) and stops.

   "GAME REGS ..." is logged before the game and again at gt_quit: VERA's
   DC_VIDEO, scale, both layers' registers, a sum of the palette and one of
   sprites 2-7's attributes; the gate wants the two lines the same. */
#undef main
#include <veranda.h>

int app_main(void);
void __fastcall__ vr_play(const void *script);

#ifndef GAME_STOP
#define GAME_STOP 0xFFFE
#endif
#define AT(f, x, y) ((f) > GAME_STOP ? 0xFFFF : (f)), ((f) > GAME_STOP ? GAME_STOP : (x)), (y)
#define K(f, c) AT(f, c, 0x8000)
#define END(f) 0xFFFF, ((f) > GAME_STOP ? GAME_STOP : (f)), 0
#define RIGHT 0x1D
#define R8(f) K(f, RIGHT), K(f + 8, RIGHT), K(f + 16, RIGHT), K(f + 24, RIGHT), K(f + 32, RIGHT), \
              K(f + 40, RIGHT), K(f + 48, RIGHT), K(f + 56, RIGHT)

static const unsigned int script[] = {
    R8(300), R8(364),                   /* right for 128 frames: into the pond, to its far wall */
    K(470, 'p'),                        /* pause: "GAME PAUSE AT 00116 00208" */
    K(530, 'p'),                        /* on */
    K(540, ' '), K(540, RIGHT), K(548, RIGHT), K(556, RIGHT), K(564, RIGHT), K(572, RIGHT),
    K(640, 27),                         /* Esc */
    END(760)
};

#define VREG(a) (*(volatile unsigned char *)(a))

static char regs[80];
static char *put;

static void hex(unsigned char b)
{
    static const char digit[] = "0123456789ABCDEF";
    *put++ = ' ';
    *put++ = digit[b >> 4];
    *put++ = digit[b & 15];
}

/* a sum of n bytes of VRAM from $1xxxx (a, its low 16 bits) */
static unsigned int vsum(unsigned int a, unsigned int n)
{
    unsigned int s = 0;
    VREG(0x9F25) = 0;
    VREG(0x9F20) = a & 0xFF;
    VREG(0x9F21) = a >> 8;
    VREG(0x9F22) = 0x11;
    while (n--)
        s = (s << 1 | s >> 15) + VREG(0x9F23);
    return s;
}

static void snap(void)
{
    unsigned char i;
    unsigned int s;
    put = regs;
    for (i = 0; i < 9; ++i)
        *put++ = "GAME REGS"[i];
    VREG(0x9F25) = 0;
    hex(VREG(0x9F29) & 0x7F);           /* (bit 7: the current field, read only) */
    hex(VREG(0x9F2A));
    hex(VREG(0x9F2B));
    for (i = 0; i < 14; ++i)
        hex(VREG(0x9F2D + i));
    s = vsum(0xFA00, 512);
    hex(s >> 8);
    hex(s);
    s = vsum(0xFC10, 48);
    hex(s >> 8);
    hex(s);
    *put = 0;
    LogText(regs);
}

/* (V1284) the template's gk_begin (-Dgk_begin=gt_begin): the files are
   loaded; gk_load hid the pointer and filled the 1 bpp screen ($00000,
   320 x 240) with ink before it read them: "GAME BLANK INK POINTER OFF",
   else what was found */
#undef gk_begin
void gk_begin(void);
void gt_begin(void)
{
    unsigned int n, white = 0;
    unsigned char z;
    VREG(0x9F25) = 0;
    VREG(0x9F20) = 0;
    VREG(0x9F21) = 0;
    VREG(0x9F22) = 0x10;
    for (n = 0; n < 9600; ++n)
        if (VREG(0x9F23) != 0xFF)
            ++white;
    VREG(0x9F20) = 0x06;                /* sprite 0's z (the pointer) */
    VREG(0x9F21) = 0xFC;
    VREG(0x9F22) = 0x01;
    z = VREG(0x9F23) & 0x0C;
    LogText(!white && !z && !(mouseOn & 0x80) ? "GAME BLANK INK POINTER OFF"
            : white ? "GAME BLANK NOT INK" : "GAME BLANK POINTER SHOWN");
    gk_begin();
}

/* the emulator: a VRAM dump, and stop */
void gt_quit(void)
{
    snap();
    LogText("GAME QUIT");
    *(unsigned char *)0x9FB4 = 1;
    __asm__("jmp $FFFF");
}

int main(void)
{
    snap();
    vr_play(script);
    return app_main();
}
