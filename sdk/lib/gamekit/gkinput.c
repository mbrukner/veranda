/* gamekit (DECISIONS V854): the keys and the joysticks, as Pixel
   Editor's Try it reads them. The X16 ROM's joystick_get: 0 the
   keyboard's (its arrows and keys held), 1 the first SNES pad; and the
   keys typed (the ROM's buffer: Veranda's main loop does not run while
   the game does, so it gets none of them). A typed arrow, Space, Z or X
   counts as held for a few frames, as the keys repeat.
   MIT licence (see LICENSE). */
#include "gamekit.h"

unsigned char gk_action_key;

static unsigned char kv, kx, ky, held[5], was;

static void getin(void)
{
    __asm__("jsr $FFE4");
    __asm__("sta %v", kv);
}

static void __fastcall__ joyget(unsigned char n)
{
    kv = n;
    __asm__("lda %v", kv);
    __asm__("jsr $FF56");
    __asm__("sta %v", kv);
    __asm__("stx %v", kx);
    __asm__("sty %v", ky);
}

unsigned char gk_input(void)
{
    unsigned char out = 0, k, i, j, j1, on, now;
    for (;;) {
        getin();
        k = kv;
        if (!k)
            break;
        if (k == 27)
            out |= GK_QUIT;
        else if (k == 'p' || k == 'P')          /* (Return: the keyboard joystick's START, below) */
            out |= GK_PAUSE;
        else if (gk_action_key && (k == gk_action_key || k == (gk_action_key ^ 0x20)))
            out |= GK_ACTION;
        else {
            i = k == 0x9D ? 0 : k == 0x1D ? 1 : k == 0x91 ? 2 : k == 0x11 ? 3
                : (k == ' ' || k == 'z' || k == 'Z' || k == 'x' || k == 'X') ? 4 : 0xFF;
            if (i != 0xFF)
                held[i] = i == 4 ? 6 : 12;
        }
    }
    /* the joysticks: bits 0 when pressed */
    joyget(0);
    j = kv;
    j1 = kx;
    on = ky == 0;
    joyget(1);
    if (ky == 0) {
        j &= kv;
        j1 &= kx;
    } else if (!on)
        j = j1 = 0xFF;
    if (!(j & 2) || held[0]) out |= GK_LEFT;
    if (!(j & 1) || held[1]) out |= GK_RIGHT;
    if (!(j & 8) || held[2]) out |= GK_UP;
    if (!(j & 4) || held[3]) out |= GK_DOWN;
    if (!(j & 0x80) || !(j1 & 0x80) || held[4]) out |= GK_JUMP;
    for (i = 0; i < 5; ++i)
        if (held[i])
            --held[i];
    /* START and Y: once a press */
    now = ~j & 0x50;
    if (now & ~was & 0x10)
        out |= GK_PAUSE;
    if (now & ~was & 0x40)
        out |= GK_ACTION;
    was = now;
    return out;
}
