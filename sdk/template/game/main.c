/* Berry Hill: a game from the Veranda SDK's game template.

   A little fox gathers wild raspberries on a dusk hillside and goes home
   to his den. The level and the fox are Pixel Editor's files in this
   folder (level.til .pal .map .att .mhd, hero.spr .pal .ani): change
   them in Pixel Editor (Programming), or make them on a PC from a PNG
   with veranda-pixel.py, and the game changes with them.

   The SDK's gamekit (gamekit.h; docs/GAMEKIT.md) does the work for the
   machine: it loads the files into VRAM, shows the map on a VERA tile
   layer and the fox as a hardware sprite, scrolls, reads the keys and
   joysticks, tells what is under the fox and plays the sounds. This file
   is the game itself: its rules are below, to change.

   The attributes (Pixel Editor's View > Paint attributes) say what each
   cell is: 1 solid, 2 ladder, 3 hurt (thorns), 4 water, 5 a berry,
   6 the goal (the den), 7 where the fox starts.

   Keys: the arrows (or joystick 1) move, Up, Space, Z or X jump (on a
   ladder Up and Down climb), P or Return pause, Esc goes back to the
   desktop. */
#include <string.h>
#include <veranda.h>            /* the system's calls and variables */
#include <vr.h>                 /* VR_FN */
#include <vralert.h>            /* alerts */
#include <vrchoose.h>           /* the Open dialog */
#include <gamekit.h>            /* the game's screen, map, keys and sounds */

#define APP_NAME "Berry Hill"
#define LEVEL    "level"        /* level.til, .pal, .map, .att, .mhd (or the .mhd double-clicked) */
#define HERO     "hero"         /* hero.spr, .pal, .ani */

/* the program's icon in black and white for its alerts (alerticon.c,
   which the Makefile writes from icon.txt) */
extern const unsigned char vr_icon[128];

/*---------------------------------------------------------------
  The rules: speeds in sixteenths of a pixel a frame (60 frames a
  second), except WALK in pixels.
 ---------------------------------------------------------------*/
#define WALK      2     /* pixels a frame, walking and climbing */
#define JUMP      72    /* the jump's first speed up (30 pixels high) */
#define GRAVITY   5     /* added to the speed down each frame */
#define FALL      64    /* the fastest fall: 4 pixels a frame */
#define SINK      16    /* ... in water: 1 pixel a frame */
#define BERRY     10    /* points a berry */
#define AT_HOME   100   /* points for reaching the den */
#define EMPTY_TILE 0    /* what a berry's cell becomes: tile 0, the sky */

int hero_x, hero_y;             /* the fox: the top left of his frame, in map pixels */
static int start_x, start_y;
static int vy, sub;             /* the speed down and its part of a pixel */
static unsigned char facing;    /* 1: left (the frame flipped) */
unsigned int score;
static unsigned char berries, total, done, paused, wait;
static struct gk_player anim;
static unsigned char a_idle, a_walk, a_jump;

static char level[64];          /* the level's name, without .mhd */
static unsigned char opts;      /* how the program was started (r0L) */
static char line[64], msg[80];  /* (LogText: the emulator's console; nothing on hardware) */

static void __fastcall__ put5(char *s, unsigned int v)
{
    unsigned char i;
    for (i = 5; i--; v /= 10)
        s[i] = '0' + v % 10;
}

static void __fastcall__ log_at(const char *what)
{
    strcpy(msg, what);
    strcat(msg, " AT 00000 00000");
    put5(msg + strlen(msg) - 11, hero_x);
    put5(msg + strlen(msg) - 5, hero_y);
    LogText(msg);
}

/* the line at the top: the berries and the score (the words once) */
static void show_score(void)
{
    gk_number(9, 0, berries, 2);
    gk_number(34, 0, score, 5);
}

static void show_words(void)
{
    gk_text(1, 0, "BERRIES");
    gk_text(11, 0, "/");
    gk_number(12, 0, total, 2);
    gk_text(28, 0, "SCORE");
    show_score();
}

/* the fox at the start, the berries back */
static void start_level(void)
{
    unsigned int x, y;
    gk_reload_map();
    total = berries = 0;
    for (y = 0; y < gk_maph; ++y)
        for (x = 0; x < gk_mapw; ++x)
            if (gk_cell(x, y) == GK_BERRY)
                ++total;
    score = 0;
    done = paused = 0;
    hero_x = start_x;
    hero_y = start_y;
    vy = sub = 0;
    facing = 0;
    anim.an = 0xFE;
    gk_clear_text();
    show_words();
    gk_sync();                          /* (the next frame a whole one) */
}

/* a step of one pixel across or down, if nothing solid is there */
static void __fastcall__ step_x(signed char dx)
{
    if (!gk_hits(hero_x + dx, hero_y, GK_SOLID))
        hero_x += dx;
}

static unsigned char __fastcall__ step_y(signed char dy)
{
    if (gk_hits(hero_x, hero_y + dy, GK_SOLID))
        return 0;
    hero_y += dy;
    return 1;
}

/* what is under the middle of the fox's hitbox */
static unsigned char centre(void)
{
    return gk_attr(hero_x + gk_hx + gk_hw / 2, hero_y + gk_hy + gk_hh / 2);
}

/* one frame of the game: k the keys (gk_input) */
static void move(unsigned char k)
{
    signed char dx = 0, dy = 0;
    unsigned char i, here, an, n;
    if (k & GK_LEFT) dx = -1;
    if (k & GK_RIGHT) dx = 1;
    if (k & GK_UP) dy = -1;
    if (k & GK_DOWN) dy = 1;
    if (dx)
        facing = dx < 0;
    here = centre();
    if (here == GK_LADDER) {            /* on a ladder: up, down and across, no gravity */
        for (i = 0; i < WALK; ++i) {
            step_x(dx);
            step_y(dy);
        }
        vy = sub = 0;
        an = dx || dy ? a_walk : a_idle;
    } else {
        for (i = 0; i < WALK; ++i)
            step_x(dx);
        if ((k & (GK_JUMP | GK_UP)) && gk_hits(hero_x, hero_y + 1, GK_SOLID)) {
            vy = -JUMP;                 /* a jump: only from the ground */
            gk_sfx(GK_SFX_JUMP);
        }
        vy += GRAVITY;
        if (vy > (here == GK_WATER ? SINK : FALL))
            vy = here == GK_WATER ? SINK : FALL;
        sub += vy;
        while (sub >= 16) {             /* down, a pixel at a time, until the ground */
            sub -= 16;
            if (!step_y(1)) {
                vy = sub = 0;
                break;
            }
        }
        while (sub <= -16) {            /* up, until a ceiling */
            sub += 16;
            if (!step_y(-1)) {
                vy = sub = 0;
                break;
            }
        }
        an = !gk_hits(hero_x, hero_y + 1, GK_SOLID) && a_jump != 0xFF ? a_jump : dx ? a_walk : a_idle;
    }
    /* berries: picked up, their cells empty */
    if ((n = gk_take(hero_x, hero_y, GK_BERRY, EMPTY_TILE)) != 0) {
        berries += n;
        score += n * BERRY;
        gk_sfx(GK_SFX_PICK);
        show_score();
        LogText("GAME BERRY");
    }
    /* thorns: back to the start */
    if (gk_hits(hero_x, hero_y, GK_HURT)) {
        hero_x = start_x;
        hero_y = start_y;
        vy = sub = 0;
        gk_sfx(GK_SFX_HURT);
        LogText("GAME HURT");
    }
    /* the den: the level's end */
    if (centre() == GK_GOAL) {
        done = 1;
        wait = 60;
        score += AT_HOME;
        show_score();
        gk_text(12, 12, "HOME AT LAST!");
        gk_text(8, 14, "JUMP TO PLAY AGAIN");
        gk_sfx(GK_SFX_GOAL);
        log_at("GAME HOME");
    }
    gk_camera(hero_x + gk_sw / 2, hero_y + gk_sh / 2);
    gk_sprite(0, hero_x, hero_y, gk_anim(&anim, an), facing);
}

static void play(void)
{
    unsigned char k;
    for (;;) {
        gk_wait();                      /* the next frame; last frame's picture written */
        k = gk_input();
        if (k & GK_QUIT)
            break;
        if (k & GK_PAUSE) {
            paused = !paused;
            gk_text(16, 12, paused ? "PAUSED" : "      ");
            log_at(paused ? "GAME PAUSE" : "GAME GO ON");
        }
        if (paused)
            continue;
        if (done) {                     /* at home: a jump plays again */
            if (wait)
                --wait;
            else if (k & GK_JUMP)
                start_level();
            continue;
        }
        move(k);
    }
}

/* the level's name: the .mhd double-clicked (app.hdr: documents = MHD), else LEVEL */
static void level_name(const char *name)
{
    char *dot;
    strncpy(level, name, sizeof level - 1);
    dot = strrchr(level, '.');
    if (dot)
        *dot = 0;
}

static void start(void)
{
    unsigned char e;
    appMain = 0;                        /* (once) */
    ChDir((void *)curDirName);          /* the folder the program (or the level) was opened in */
    if ((opts & ST_LD_DATA) && dataLongName[0])
        level_name((const char *)dataLongName);
    else
        strcpy(level, LEVEL);
    while ((e = gk_load(level, HERO)) != GK_OK) {
        /* not there (the program started from elsewhere): ask where the level is */
        if (e != GK_ENOFILE || vr_alert(VA_OKCANCEL, APP_NAME " cannot find its level.",
                                        gk_error_text(e)) != OK) {
            vr_alert(VA_OK, APP_NAME " cannot start.", gk_error_text(e));
            EnterDeskTop();
        }
        msg[0] = 0;
        vr_file_types = "Levels:MHD";
        if (!vr_file(VRF_OPEN, "Open the level (its .mhd)", msg))
            EnterDeskTop();
        level_name(msg);
    }
    a_idle = gk_anim_find("idle");
    a_walk = gk_anim_find("walk");
    a_jump = gk_anim_find("jump");
    /* the start: the cell of attribute 7, the fox's feet on its bottom */
    if (gk_find(GK_START)) {
        start_x = gk_fx * gk_tw + gk_tw / 2 - gk_sw / 2;
        start_y = (gk_fy + 1) * gk_th - gk_hy - gk_hh;
    } else {
        start_x = 2 * gk_tw;
        start_y = 0;
    }
    gk_begin();
    start_level();
    LogText("TEMPLATE GAME RUNNING");   /* the emulator's console; nothing on hardware */
    play();
    strcpy(line, "GAME END SCORE 00000 FRAMES 00000 LATE 00000 SLOW 00000");
    put5(line + 15, score);
    put5(line + 28, gk_nflush);
    put5(line + 39, gk_nlate);
    put5(line + 50, gk_nslow);
    log_at(line);
    gk_end();
    EnterDeskTop();                     /* back to the desktop */
}

int main(void)
{
    opts = r0L;                         /* (first: r0L says how it was started) */
    vr_alert_icon = vr_icon;
    appMain = VR_FN(start);             /* the game starts from Veranda's main loop */
    return 0;
}
