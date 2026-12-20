/* Veranda SDK: gamekit, a scrolling game on VERA from Pixel Editor's
   files (DECISIONS V850-V859; docs/GAMEKIT.md explains every call).

   A level is Pixel Editor's tile set and map: name.til (the tiles),
   name.pal (the palette), name.map (VERA's tile map), name.att (a byte a
   cell: what the cell is to the game), name.mhd (the map's size, the
   tiles' format, the attributes' names). A hero is a sprite: name.spr
   (its frames), name.pal (its palette row), name.ani (its format, hitbox
   and animations). The formats: docs/PIXELFMT.md.

   gk_load reads them from the current folder into VRAM and RAM banks;
   gk_begin gives the whole screen to the game (the map on layer 0, a line
   of text on layer 1, the hero as a hardware sprite); each frame the
   program reads gk_input, moves things with the collision calls, sets
   the camera and the sprites, and gk_wait writes them all in the next
   vertical blank; gk_end puts the screen back as it was.

       if (gk_load("level", "hero")) { ... gk_error_text(e) ... }
       gk_begin();
       for (;;) {
           gk_wait();
           k = gk_input();
           if (k & GK_QUIT) break;
           ... move x, y with gk_hits ...
           gk_camera(x + 8, y + 8);
           gk_sprite(0, x, y, gk_anim(&a, moving ? walk : idle), left);
       }
       gk_end();

   Its VRAM (the 320 x 240 mode's back screen and the save-under's room,
   which the kernel does not use while the game runs): $02800-$153FF.
   Sprites 2-7 (0 is the pointer, 1 the text cursor). The whole palette,
   the layers, the scale and the sprites' attributes are kept by gk_begin
   and put back by gk_end; the back screen is not: draw the program's
   screen again after gk_end, or quit (EnterDeskTop). Main RAM: about
   9.5 KB of code and constants and 2 KB of variables in the template.
   MIT licence (see LICENSE). */
#ifndef GAMEKIT_H
#define GAMEKIT_H

/* the attributes (.att): Pixel Editor's names for 0-4, the template's for 5-7 */
#define GK_EMPTY   0
#define GK_SOLID   1
#define GK_LADDER  2
#define GK_HURT    3
#define GK_WATER   4
#define GK_BERRY   5    /* the template's: a thing to pick up */
#define GK_GOAL    6    /* the template's: the level's end */
#define GK_START   7    /* the template's: where the hero starts */

/* gk_load's errors (0: loaded); gk_error_text says each in words */
#define GK_OK      0
#define GK_ENOFILE 1    /* a file is not there: gk_errname names it */
#define GK_EFORMAT 2    /* a .mhd or .ani that is not Pixel Editor's, or sizes VERA has not */
#define GK_EBIG    3    /* the tiles, the map and the frames do not fit in 69 KB of VRAM */
#define GK_EBANKS  4    /* not enough RAM banks for the attributes */

/* gk_input's bits */
#define GK_LEFT    0x01
#define GK_RIGHT   0x02
#define GK_UP      0x04
#define GK_DOWN    0x08
#define GK_JUMP    0x10 /* Space, Z, X, joystick B or A (held) */
#define GK_PAUSE   0x20 /* P, or START (Return on the keyboard joystick): once a press */
#define GK_QUIT    0x40 /* Esc: once */
#define GK_ACTION  0x80 /* joystick Y, or the key in gk_action_key: once a press */

/* gk_sfx's sounds (PSG voice 0; silent when the settings say so) */
#define GK_SFX_JUMP 1
#define GK_SFX_PICK 2
#define GK_SFX_HURT 3
#define GK_SFX_GOAL 4
#define GK_SFX_STEP 5

/*---------------------------------------------------------------
  what gk_load found
 ---------------------------------------------------------------*/
extern unsigned int gk_mapw, gk_maph;   /* the map in cells (32, 64, 128 or 256 each) */
extern unsigned int gk_pixw, gk_pixh;   /* ... and in pixels */
extern unsigned char gk_tw, gk_th;      /* a tile: 8 or 16 pixels each way */
extern unsigned char gk_tiles;          /* how many tiles */
extern unsigned char gk_sw, gk_sh;      /* a sprite frame: 8, 16, 32 or 64 */
extern unsigned char gk_frames;         /* how many frames */
extern unsigned char gk_hx, gk_hy, gk_hw, gk_hh;  /* the hitbox in the frame (the whole frame without one) */
#define GK_NAME 58                      /* the longest level or hero name (63 with its extension) */
extern char gk_errname[GK_NAME + 5];    /* the file gk_load could not read */

struct gk_anim {
    char name[9];                       /* up to 8 letters */
    unsigned char first, last, fps, how;    /* how: 0 loop, 1 ping-pong, 2 once */
};
extern struct gk_anim gk_anims[8];
extern unsigned char gk_nanims;

/* an animation playing: gk_anim's state (set .an to 0xFF to start one) */
struct gk_player {
    unsigned char an, frame, count, back;
};

/*---------------------------------------------------------------
  loading
 ---------------------------------------------------------------*/
/* level.til .pal .map .att .mhd and hero.spr .pal .ani from the current
   folder (names without their extension, up to GK_NAME characters: long
   names are the card's); GK_OK or
   an error. Safe to call again (another level). Before gk_begin it hides
   the pointer and fills the screen with the ink's colour first, so the
   loading is not the mode's white screen; an error shows the pointer
   again (V1284). */
unsigned char __fastcall__ gk_load(const char *level, const char *hero);
/* the level's map and attributes again (what gk_set_cell changed back) */
unsigned char gk_reload_map(void);
/* the error in words: a line for an alert */
const char *__fastcall__ gk_error_text(unsigned char e);

/*---------------------------------------------------------------
  the screen
 ---------------------------------------------------------------*/
void gk_begin(void);                    /* the game's screen on (the pointer off, the screen saver held) */
void gk_end(void);                      /* everything back */
/* wait for the next frame (1/60 s), then write the camera and the
   sprites set since into VERA in its vertical blank: call it once a frame */
void gk_wait(void);
/* after long work between two frames (a level loaded again): the next
   gk_wait waits for a whole frame and does not count the time as slow */
void gk_sync(void);
/* the camera's middle at map pixel x, y (kept inside the map) */
void __fastcall__ gk_camera(int x, int y);
extern int gk_camx, gk_camy;            /* its top left corner, in map pixels */
/* sprite n (0-5: VERA's 2-7) at map pixel x, y showing frame f, flipped
   across when flip; gk_hide(n) takes it off */
void __fastcall__ gk_sprite(unsigned char n, int x, int y, unsigned char f, unsigned char flip);
void __fastcall__ gk_hide(unsigned char n);
/* text on layer 1 (40 x 30 cells of 8 x 8; A-Z, 0-9 and . , : ! ? - / ' ( ) +
   in palette entry gk_ink on gk_paper, which gk_load sets to the lightest
   and the darkest of palette row 0; gk_paper 0: see-through; a space is
   always see-through) */
void __fastcall__ gk_text(unsigned char col, unsigned char row, const char *s);
void __fastcall__ gk_number(unsigned char col, unsigned char row, unsigned int n, unsigned char digits);
void gk_clear_text(void);
extern unsigned char gk_ink, gk_paper;

/*---------------------------------------------------------------
  the map
 ---------------------------------------------------------------*/
unsigned char __fastcall__ gk_attr(int x, int y);       /* the attribute at map pixel x, y (outside: solid) */
unsigned char __fastcall__ gk_cell(unsigned int cx, unsigned int cy);   /* ... of cell cx, cy */
/* cell cx, cy becomes tile t (with its flips and palette row: VERA's
   byte 1 in t's high byte) and attribute a */
void __fastcall__ gk_set_cell(unsigned int cx, unsigned int cy, unsigned int t, unsigned char a);
/* 1 if the hitbox at map pixel x, y (the frame's top left) touches a cell of attribute a */
unsigned char __fastcall__ gk_hits(int x, int y, unsigned char a);
/* every cell of attribute a the hitbox at x, y touches becomes tile t
   and empty (GK_EMPTY): how many (things picked up) */
unsigned char __fastcall__ gk_take(int x, int y, unsigned char a, unsigned int t);
/* the first cell of attribute a (row by row): 1 and its place in gk_fx, gk_fy */
unsigned char __fastcall__ gk_find(unsigned char a);
extern unsigned int gk_fx, gk_fy;

/*---------------------------------------------------------------
  animations, input, sound
 ---------------------------------------------------------------*/
/* the animation called name (any case), 0xFF if none */
unsigned char __fastcall__ gk_anim_find(const char *name);
/* the frame to show now of animation an (0xFF: all frames) in p; call once a frame */
unsigned char __fastcall__ gk_anim(struct gk_player *p, unsigned char an);
/* the keys and joysticks 1 and 2 (the keyboard's arrows, a SNES pad) */
unsigned char gk_input(void);
extern unsigned char gk_action_key;     /* a key that gives GK_ACTION (0: none) */
void __fastcall__ gk_sfx(unsigned char id);
extern unsigned char gk_sound;          /* 0: gk_sfx silent (gk_begin: the settings' sounds) */

/* (diagnostics, from gk_begin) gk_wait's writes, those that ended
   outside VGA's vertical blank (lines 480-524: 0 is right), and the
   frames whose work took longer than a frame (0 is right) */
extern unsigned int gk_nflush, gk_nlate, gk_nslow;

#endif
