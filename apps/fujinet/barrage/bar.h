/* FujiBarrage on Veranda (DECISIONS V1240-V1259): what its parts share.
   The protocol is docs/FUJINET.md's "FujiBarrage": raw TCP to the game's
   server (tcp://fujinet.online:9913), COBS frames with a Fletcher-16 sum
   and a receive credit (common/fjtcp.c), the server playing the whole
   game and sending this client its field, its STATE and every shot as a
   script already in its own pixels (320 x 200) and frames (60 a second).
   The numbers below are the protocol's (its version 1), as its
   documentation and its server's sources give them; the code is ours.

   The parts: low.c (main RAM: start, the kernel's vectors, the modem, the
   RAM banks' helpers), main.c (overlay 1, mapped for good: the frames,
   the STATE, the keys, the HUD), scr.c (overlay 3: the screens: rooms,
   waiting room, shop, the game's end), field.c (overlay 2: the palette,
   the tanks' pictures, the field), play.c (overlay 4: the script player),
   draw.c (main RAM: the canvas's drawing both use).
   MIT licence (see LICENSE). */
#ifndef BAR_H
#define BAR_H

#include <veranda.h>

#define RAMBANK (*(volatile unsigned char *)0)

/*---------------------------------------------------------------- the protocol */
#define PROTO_VERSION 1
#define MAXFRAME    128
#define SEATS       10
#define NO_SEAT     0xFF
#define HELLO_LEN   30
#define ROOM_REC    24
#define NAME_LEN    8
#define ROOM_LEN    8

/* client -> server */
#define SC_HELLO  'H'
#define SC_LIST   'T'
#define SC_ACT    'A'
#define SC_DONE   'D'
#define SC_RESYNC 'R'
#define SC_CREDIT 'C'
#define SC_PING   'P'
#define SC_BYE    'B'
/* server -> client */
#define CS_PATCH   'Q'
#define CS_COMMIT  'C'
#define CS_ROOM    'T'
#define CS_ERROR   'E'
#define CS_CATALOG 'K'
#define CS_TERRAIN 'G'
#define CS_SCRIPT  'S'
#define CS_HOLD    'Z'

#define G_LAST       1
#define S_LAST_FRAME 1
#define S_LAST_SEG   2

#define ERR_NO_ROOM 1
#define ERR_VERSION 2
#define ERR_FULL    3
#define ERR_CAPS    4

#define ACT_AIM    1
#define ACT_WEAPON 2
#define ACT_FIRE   3
#define ACT_USE    4
#define ACT_DRIVE  5
#define ACT_BUY    6
#define ACT_SELL   7
#define ACT_DONE   8
#define ACT_SET    9
#define ACT_START  10
#define ACT_LEAVE  11

#define PH_WAIT     0
#define PH_SHOP     1
#define PH_DEFENSE  2
#define PH_AIM      3
#define PH_SHOT     4
#define PH_ROUNDEND 5
#define PH_GAMEOVER 6

#define KIND_EMPTY 0
#define KIND_HUMAN 1
#define KIND_BOT   2

#define N_ITEMS    48
#define N_WEAPONS  33
#define I_NONE     0xFF
#define I_HEAT_SEEKER 33
#define I_BALLISTIC   34
#define I_LEVEL_SEEKER 35
#define I_DROP_SEEKER 36
#define I_AUTOPILOT   37
#define I_FUEL        38
#define I_PARACHUTE   39
#define I_BATTERY     40
#define I_DEFLECTOR   41
#define I_SHIELD      42
#define I_BOUNCE_SHIELD 43
#define I_HEAVY_SHIELD 44
#define I_SUPER_DEFLECTOR 45
#define I_DEFENSE_COMPUTER 46
#define I_IMPACT_FUSE 47
#define N_SETTINGS 27

/* the STATE */
#define OFF_PHASE   0
#define OFF_ROUND   1
#define OFF_ROUNDS  2
#define OFF_HOST    3
#define OFF_TURN    4
#define OFF_TIMER   5
#define OFF_MODE    6
#define OFF_TANKS   7
#define OFF_WIND    8
#define OFF_WALL    10
#define OFF_SKY     11
#define OFF_TV      12
#define OFF_SID     13
#define OFF_EPOCH   14
#define OFF_SEQ     15
#define OFF_SPECT   16
#define OFF_RESULT  17
#define OFF_MY_SEAT 18
#define OFF_PALETTE 19
#define OFF_CAT_LEN 20
#define OFF_CAT_SUM 22
#define OFF_ROOM_FLAGS 24
#define ROOM_PEOPLE 1
#define OFF_SETTINGS 32
#define OFF_SEATS   72
#define SEAT_SIZE   25
#define OFF_CASH    322
#define OFF_FUEL    326
#define OFF_GUIDE   328
#define OFF_TARGET  329
#define OFF_INV     330
#define STATE_SIZE  378

#define P_NAME      0
#define P_COLOUR    8
#define P_KIND      9
#define P_TIER      10
#define P_ENERGY    11
#define P_SHIELD    12
#define P_SHIELD_HP 13
#define P_ANGLE     14
#define P_POWER     15
#define P_X         17
#define P_Y         19
#define P_WEAPON    20
#define P_FLAGS     21
#define P_WINS      22
#define P_SCORE     23

#define PF_ALIVE   0x01
#define PF_CONN    0x02
#define PF_CHUTE   0x04
#define PF_FUSE    0x08
#define PF_DONE    0x10
#define PF_FIRING  0x20
#define PF_DEFENSE 0x40

#define SET_MODE   18
#define MODE_SEQUENTIAL 0

/* the script's ops */
#define OP_END     0x00
#define OP_WAIT    0x01
#define OP_ARC     0x10
#define OP_PATH    0x11
#define OP_STOP    0x12
#define OP_EXPLODE 0x20
#define OP_DIRT    0x21
#define OP_TUNNEL  0x22
#define OP_BEAM    0x23
#define OP_FLOW    0x24
#define OP_SETTLE  0x25
#define OP_TALK    0x30
#define OP_SOUND   0x31
#define OP_SHIELD  0x32
#define OP_DAMAGE  0x33
#define OP_FALL    0x34
#define OP_DEATH   0x35
#define OP_TANK    0x36
#define OP_WIND    0x37
#define OP_SHAKE   0x38
#define OP_FLASH   0x39
#define OP_FIRE    0x3A

#define ST_SHELL   0
#define ST_TRACER  1
#define ST_SMOKE   2
#define ST_ROLLER  3
#define ST_DIGGER  4
#define ST_BOMBLET 5

#define EX_FIRE    0
#define EX_NUKE    1
#define EX_CLEAR   2
#define EX_PLASMA  3
#define EX_PUFF    4
#define EX_DEATH   5

#define SH_HIT     0
#define SH_BREAK   1
#define SH_DEFLECT 2
#define SH_UP      3
#define SH_LIFT    4

/* the HELLO we send (docs/FUJINET.md: why these) */
#define FIELD_W    320
#define FIELD_H    200
#define FIELD_TOP  40           /* the field's first canvas row (the HUD above) */
#define FIELD_PAR  64           /* square pixels: 320 x 240 on a 4:3 screen */
#define FIELD_HZ   60
#define SCRIPT_BUF 4096         /* the script buffer: the data bank's first half */
#define PLAT_X16   0x58         /* ('X'): the server knows no X16 id; see docs/FUJINET.md */

/*---------------------------------------------------------------- shared data (main RAM) */
extern unsigned char st[STATE_SIZE];    /* the STATE (committed) */
extern unsigned char stb[STATE_SIZE];   /* the STATE being built */
extern unsigned char have_state;
extern volatile unsigned int frames;    /* 60 a second (our interrupt) */
extern unsigned char bank1, bank2, bank3, bank4;       /* the overlays' banks */
extern unsigned char dbank, tbank;      /* data: script + catalog; terrain */

/* the tanks as the field shows them (the STATE's, then the script's) */
struct tank {
    int x;                      /* bottom centre, field pixels */
    unsigned char y;            /* the row under it */
    unsigned char ang;
    unsigned char alive;
    unsigned char shield;       /* 1: a shield up */
    unsigned char energy;
    unsigned char kind;
    /* a fall in progress */
    int fx0, fx1;
    unsigned char fy0, fy1, fn, fi;
};
extern struct tank tk[SEATS];
extern unsigned char tanks_on;          /* the sprites are shown */

/* the field's column, as a bitmap: 200 rows, bit 7 of byte 0 the top */
extern unsigned char tcol[25];
extern unsigned char ebuf[32];          /* an entry's bytes */

/* the script being played */
extern unsigned int seg_len;            /* its bytes in the buffer (0: none whole) */
extern unsigned char seg_sid, seg_no, seg_flags;
extern unsigned char play_on;           /* playing */
extern unsigned char play_ended;        /* the segment reached OP_END */
extern unsigned char field_shown;       /* the field is on the canvas */
extern unsigned char hud_dirty;
extern unsigned char talk_seat;         /* OP_TALK's (NO_SEAT none) */
extern char talk[44];
extern unsigned int talk_at;
extern int wind_now;
extern unsigned char fx_busy;           /* effects still going after the script */
extern unsigned char sound_on;
extern unsigned char flash_left;        /* the sky white this many frames more */
unsigned char ask_name(void);           /* low.c: the name asked for in a box; 1 given */

/* low.c: who and where; the screen; what we send */
extern char p_name[NAME_LEN + 1], p_room[ROOM_LEN + 1], p_host[64];
extern unsigned int p_port;
#define SCR_NONE  0
#define SCR_ROOMS 1
#define SCR_WAIT  2
#define SCR_SHOP  3
#define SCR_FIELD 4
#define SCR_OVER  5
#define SCR_MSG   6
extern unsigned char screen;
#define N_START 0
#define N_MODEM 1
#define N_DIAL  2
#define N_ROOMS 3
#define N_PLAY  4
#define N_FAIL  5
extern unsigned char nstate;
extern char iname[20];                  /* an item's name (cat_name) */
extern char msgline[64];                /* the HUD's third line */
extern unsigned char act_args[6];
extern unsigned char act_seq, act_pend;
void __fastcall__ act(unsigned char code, unsigned char n);
void act_again(void);
void hello(void);
unsigned char __fastcall__ readf(unsigned char which, char *buf, unsigned int max);   /* 0 GAMES.CFG, 1 GAMES.JN */
void fdel_join(void);

/* scr.c (overlay 3): call3(scr_..., a) */
unsigned char __fastcall__ scr_draw(unsigned int a);            /* the screen `screen` */
unsigned char __fastcall__ scr_key(unsigned int k);             /* a key: 1 taken */
unsigned char __fastcall__ scr_press(unsigned int a);           /* a click at mouseXPos, mouseYPosW */
unsigned char __fastcall__ scr_room(unsigned int a);            /* a room record (fjt_frame) */
unsigned char __fastcall__ cat_parse(unsigned int a);           /* the CATALOG whole: its items */
unsigned char __fastcall__ cat_name(unsigned int i);            /* item i's name into iname */
unsigned char __fastcall__ scr_state(unsigned int a);           /* a new STATE for the screen shown */
unsigned char __fastcall__ cfg_load(unsigned int a);            /* GAMES.CFG and GAMES.JN read */
unsigned char __fastcall__ name_ok(const char *s);              /* (call3 with the address) */

/* low.c: the banks */
unsigned char __fastcall__ sb_byte(unsigned int off);           /* the data bank */
void __fastcall__ sb_put(unsigned int off, const unsigned char *src, unsigned char n);
void __fastcall__ ter_get(unsigned int x);                      /* column x -> tcol */
void __fastcall__ ter_put(unsigned int x);                      /* tcol -> column x */
void ter_clear(void);
/* overlay calls: f (in that bank) with one argument */
unsigned char __fastcall__ call2(void *f, unsigned int a);
unsigned char __fastcall__ call3(void *f, unsigned int a);
unsigned char __fastcall__ call4(void *f, unsigned int a);
void quit_now(void);
/* text in the 1 bpp screen at (x, top y), the system font; an area cleared */
void __fastcall__ txt(unsigned int x, unsigned char y, const char *s);
void __fastcall__ clr(unsigned int x0, unsigned char y0, unsigned int x1, unsigned char y1);
char *__fastcall__ num(char *p, unsigned long v);
void __fastcall__ say(const char *s);    /* (test builds) a console line */
void net_restart(void);
extern unsigned char net_ok, no_card;

/* draw.c (main RAM): the canvas */
#define VAL   (*(volatile unsigned char *)0x9F20)
#define VAM   (*(volatile unsigned char *)0x9F21)
#define VAH   (*(volatile unsigned char *)0x9F22)
#define VD0   (*(volatile unsigned char *)0x9F23)
#define VD1   (*(volatile unsigned char *)0x9F24)
#define VCTRL (*(volatile unsigned char *)0x9F25)
#define INC1   0x10
#define INC320 0xE0
#define ISDIRT(v) ((unsigned char)((v) - DIRT0) < 25)
#define ISFIRE(v) ((unsigned char)(v) >= FIRE0)
extern unsigned int rowa[240];
extern unsigned char rowh[240], skyc[200], dirtc[200];
extern unsigned int skypal[25];
void __fastcall__ vaddr(unsigned long a, unsigned char inc);
void __fastcall__ cat(unsigned int x, unsigned char y, unsigned char inc);  /* port 0 at canvas (x, y) */
void __fastcall__ cat2(unsigned int x, unsigned char y);        /* both ports: read 0, write 1 */
void __fastcall__ pset(int x, int y, unsigned char c);          /* field pixels, clipped */
unsigned char __fastcall__ pget(int x, int y);
void __fastcall__ pair(int x, int y);                           /* ... made air */
void __fastcall__ spr(unsigned char n, unsigned long im, int x, int y, unsigned char z, unsigned char pal_);
void __fastcall__ bits(unsigned char a, unsigned char e);       /* tcol's rows a .. e - 1 dirt */
unsigned char __fastcall__ entry(const unsigned char *p);       /* a column's entry into tcol: its length */
void __fastcall__ col_draw(unsigned int x);                     /* tcol at column x */
void __fastcall__ dline(int x0, int y0, int x1, int y1, unsigned char c);    /* c 0: air */
int __fastcall__ hw(unsigned char rx, unsigned char ry, unsigned char d);
#define E_FIRE 0                /* the ring between the two sizes lit, over air */
#define E_DIRT 1                /* ... dirt over air */
#define E_CUT  2                /* the whole ellipse air */
#define E_OUT  3                /* the whole ellipse: fire back to air */
void __fastcall__ span(int x0, int x1, int y, unsigned char mode, unsigned char c);
void __fastcall__ ell(int cx, int cy, unsigned char rx, unsigned char ry, unsigned char prx, unsigned char pry,
                      unsigned char mode, unsigned char c);

/* field.c (overlay 2): call2(fx_..., a); play.c (overlay 4): call4 */
unsigned char __fastcall__ fx_init(unsigned int a);            /* palette, sprites' pictures */
unsigned char __fastcall__ fx_field(unsigned int a);           /* the field from the store */
unsigned char __fastcall__ fx_terrain(unsigned int a);         /* a G frame (fjt_frame) */
unsigned char __fastcall__ fx_tanks(unsigned int a);           /* the sprites from tk (a 0: hidden) */
unsigned char __fastcall__ fx_play(unsigned int a);            /* start the segment */
unsigned char __fastcall__ fx_step(unsigned int a);            /* to now: 1 while playing */
unsigned char __fastcall__ fx_stop(unsigned int a);            /* the segment ends now */
unsigned char __fastcall__ fx_rect(unsigned int a);            /* the canvas rect fxr */
unsigned char __fastcall__ fx_palette(unsigned int a);         /* the round's colours */
unsigned char __fastcall__ fx_sound(unsigned int a);           /* a: id | size << 8 */
unsigned char __fastcall__ fx_tick(unsigned int a);            /* sounds and effects between scripts */
unsigned char __fastcall__ fx_fxstep(unsigned int a);          /* (overlay 2) the flash and the sounds a frame */
extern unsigned int fxr_x, fxr_w;
extern unsigned char fxr_y, fxr_h, fxr_c;

/* colours (canvas palette entries) */
#define C_PAPER   0
#define C_PANEL   40            /* the HUD's band */
#define C_SHELL   38
#define C_BEAM    39
#define C_DARK    41
#define C_LINE    42
#define C_SEL     43
#define C_GOOD    44
#define C_BAD     45
#define SKY0      192
#define DIRT0     224
#define FIRE0     249
#define TANKROW(s) (2 + (s))    /* a tank's palette row (its sprite's offset) */
#define TANKC(s)  (((2 + (s)) << 4) + 1)

#endif
