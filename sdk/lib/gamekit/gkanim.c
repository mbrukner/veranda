/* gamekit (DECISIONS V857): the .ani's animations played, as Pixel
   Editor's Try it and its preview play them: fps frames a second (60
   steps of the counter a second), loop, ping-pong or once.
   MIT licence (see LICENSE). */
#include <string.h>
#include "gamekit.h"

unsigned char __fastcall__ gk_anim_find(const char *name)
{
    unsigned char i, k;
    char a, b;
    for (i = 0; i < gk_nanims; ++i) {
        for (k = 0; ; ++k) {
            a = gk_anims[i].name[k];
            b = name[k];
            if (a >= 'a' && a <= 'z')
                a -= 32;
            if (b >= 'a' && b <= 'z')
                b -= 32;
            if (a != b)
                break;
            if (!a)
                return i;
        }
    }
    return 0xFF;
}

unsigned char __fastcall__ gk_anim(struct gk_player *p, unsigned char an)
{
    unsigned char first, last, fps, how;
    if (an != p->an) {
        p->an = an;
        p->count = p->back = 0;
        p->frame = 0xFF;
    }
    if (an >= gk_nanims) {
        first = 0;
        last = gk_frames - 1;
        fps = 8;
        how = 0;
    } else {
        first = gk_anims[an].first;
        last = gk_anims[an].last;
        fps = gk_anims[an].fps;
        how = gk_anims[an].how;
    }
    if (last >= gk_frames)
        last = gk_frames - 1;
    if (first > last)
        first = last;
    if (p->frame == 0xFF || p->frame < first || p->frame > last)
        p->frame = first;
    p->count += fps;
    if (p->count >= 60) {
        p->count -= 60;
        if (how == 1) {
            if (p->back) {
                if (p->frame > first)
                    --p->frame;
                else
                    p->back = 0;
            } else if (p->frame < last)
                ++p->frame;
            else {
                p->back = 1;
                if (p->frame > first)
                    --p->frame;
            }
        } else if (p->frame < last)
            ++p->frame;
        else if (how == 0)
            p->frame = first;
    }
    return p->frame;
}
