/* gamekit (DECISIONS V855): short sound effects on VERA's PSG voice 0,
   a step each frame from gk_wait (not from the interrupt: VERA's address
   registers are the game's between frames). Veranda's own sounds keep to
   voices 14 and 15; gk_begin sets sndOwner, so the Robot scheme's sounds
   stay off while the game plays. The settings' "sounds off" makes them
   silent and their volume scales them.
   A step: the frequency (VERA's: Hz x 2.684), the volume (0-63), the
   wave (0 pulse, $40 sawtooth, $80 triangle, $C0 noise; a pulse's width
   32); a volume of 255 ends it. MIT licence (see LICENSE). */
#include <veranda.h>
#include "gamekit.h"
#include "gkint.h"

unsigned char gk_sound;

struct step { unsigned int f; unsigned char v, w; };

#define END { 0, 255, 0 }
static const struct step jump[] = {
    { 698, 40, 32 }, { 832, 40, 32 }, { 966, 38, 32 }, { 1101, 36, 32 }, { 1235, 32, 32 },
    { 1369, 28, 32 }, { 1503, 24, 32 }, { 1664, 18, 32 }, END
};
static const struct step pick[] = {
    { 2652, 48, 0x80 }, { 2652, 48, 0x80 }, { 2652, 44, 0x80 }, { 3541, 48, 0x80 }, { 3541, 44, 0x80 },
    { 3541, 38, 0x80 }, { 3541, 30, 0x80 }, { 3541, 22, 0x80 }, { 3541, 12, 0x80 }, END
};
static const struct step hurt[] = {
    { 1074, 48, 0x40 }, { 966, 46, 0x40 }, { 859, 44, 0x40 }, { 752, 42, 0x40 }, { 671, 40, 0x40 },
    { 591, 36, 0x40 }, { 510, 32, 0x40 }, { 456, 28, 0x40 }, { 403, 24, 0x40 }, { 349, 20, 0x40 },
    { 322, 14, 0x40 }, { 322, 8, 0x40 }, END
};
static const struct step goal[] = {
    { 1404, 44, 0x80 }, { 1404, 44, 0x80 }, { 1404, 40, 0x80 }, { 1404, 36, 0x80 }, { 1404, 30, 0x80 },
    { 1769, 44, 0x80 }, { 1769, 44, 0x80 }, { 1769, 40, 0x80 }, { 1769, 36, 0x80 }, { 1769, 30, 0x80 },
    { 2105, 44, 0x80 }, { 2105, 44, 0x80 }, { 2105, 40, 0x80 }, { 2105, 36, 0x80 }, { 2105, 30, 0x80 },
    { 2810, 48, 0x80 }, { 2810, 46, 0x80 }, { 2810, 44, 0x80 }, { 2810, 40, 0x80 }, { 2810, 36, 0x80 },
    { 2810, 32, 0x80 }, { 2810, 28, 0x80 }, { 2810, 22, 0x80 }, { 2810, 16, 0x80 }, { 2810, 8, 0x80 }, END
};
static const struct step stepping[] = { { 5369, 18, 0xC0 }, { 5369, 10, 0xC0 }, END };
static const struct step *const sounds[] = { 0, jump, pick, hurt, goal, stepping };

static const struct step *now;
static unsigned char vol = 63;
static unsigned char prefs[PREFS_SIZE];

static void __fastcall__ voice(unsigned int f, unsigned char v, unsigned char w)
{
    gk_vaddr(0x1F9C0UL);
    VDATA = f;
    VDATA = f >> 8;
    VDATA = v ? 0xC0 | v : 0;           /* both sides */
    VDATA = w == 32 ? 32 : w;
}

/* (gk_begin) the settings: sounds on or off, their volume */
void gk_sfx_begin(void)
{
    SysPrefs(PREFS_GET, prefs);
    gk_sound = !(prefs[6] & PREFS_NOSOUND);
    vol = prefs[PREFS_VOLUME] & PREFS_VOLSET ? 63 - (prefs[PREFS_VOLUME] & 63) : 63;
    now = 0;
}

void __fastcall__ gk_sfx(unsigned char id)
{
    if (!gk_sound || !id || id >= sizeof sounds / sizeof sounds[0])
        return;
    now = sounds[id];
}

void gk_sfx_step(void)
{
    if (!now)
        return;
    if (now->v == 255) {
        voice(0, 0, 0);
        now = 0;
        return;
    }
    voice(now->f, (unsigned char)((unsigned int)now->v * vol / 63), now->w);
    ++now;
}

void gk_sfx_off(void)
{
    now = 0;
    voice(0, 0, 0);
}
