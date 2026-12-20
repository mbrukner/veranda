/* Sea Battle (DECISIONS V1220-V1239): what sea/main.c (overlay 1: the
   protocol, the user) and sea/draw.c (overlay 3: the screen, the art)
   share. The state lives in main RAM, so both banks read it.
   MIT licence (see LICENSE). */
#ifndef SEA_H
#define SEA_H

#define NPL 4                   /* the server's MAX_PLAYERS */
#define NOSHIP 0xFF             /* a ship not placed yet */

/* the game's state, as the last answer had it (bin=1, v=2: docs/FUJINET.md) */
struct seapl {
    char name[9];               /* for display: "Clyd BOT" */
    unsigned char st;           /* 0 playing, 1 defeated, 3 ready, 10 placing */
    unsigned char has;          /* the grid and the ships came (the game is on) */
    unsigned char field[100];   /* 0 not shot at, 1 hit, 2 miss */
    unsigned char left[5];      /* 1 afloat, 0 sunk */
};
struct seast {
    unsigned char n, status, pstat, last, mtime;
    signed char active;         /* relative to us; at the game's end the winner (v=2) */
    char prompt[33];
    char tname[21];
    unsigned char ships[10];    /* ours (5), the winner's at the game's end (5) */
    struct seapl pl[NPL];
};
extern struct seast st, old;

#define ST_LOBBY 0
#define ST_PLACE 1
#define ST_GAME 10
#define ST_MISS 11
#define ST_HIT 12
#define ST_SUNK 13
#define ST_OVER 99
#define PS_PLAYING 0
#define PS_DEFEATED 1
#define PS_VIEWING 2
#define PS_READY 3
#define PS_PLACE 10

/* the views (each drawn whole when it changes) */
enum { V_NONE, V_TABLES, V_LOBBY, V_PLACE, V_GAME };
extern unsigned char view;

/* our placement: the codes (cell + 100 down) or NOSHIP; the ship in hand
   (NOSHIP none), its direction (0 across, 1 down); the cell pointed at
   (0xFF none) */
extern unsigned char pcode[5], psel, pdir, hover;
extern unsigned char pok;         /* the ship in hand fits at the cell pointed at */
/* the aim on the rivals' seas (0xFF none) */
extern unsigned char aim;
extern const unsigned char sizes[5];
extern const char names[5][12];   /* the ships' names (main RAM) */

/* the buttons of the body (draw.c draws them, main.c is told of clicks) */
enum { B_READY, B_TURN, B_RANDOM, B_CLEAR, B_SEND, NBTN };
extern unsigned int bl[NBTN], br[NBTN], bt[NBTN];
extern unsigned char bon;       /* bit i: button i shown */

/* the shots' log, newest first */
#define NLOG 6
extern char slog[NLOG][32];

/* a ship's cell: the glyph at pos for ship code c of size n (0 none,
   1-6: bow, middle, stern across, then down) */
unsigned char __fastcall__ part_at(unsigned char c, unsigned char n, unsigned char pos);
/* the slot (grid on the screen) of player i, and back */
#define SLOT_X(s) (sx[s])
#define SLOT_Y(s) (sy[s])
extern const unsigned char sx[4], sy[4];

/* the drawing (draw.c, overlay 3), called through sd() in main RAM:
   op and its arguments da, db */
enum {
    D_BODY,                     /* the view drawn whole */
    D_CELL,                     /* cell db of slot da */
    D_SHIP,                     /* the cells of ship code db, size da, on our sea */
    D_PLATE,                    /* player da's name plate */
    D_INFO,                     /* the prompt and the turn */
    D_TIMER,                    /* the seconds left (da) */
    D_LOG,                      /* the shots' log */
    D_FLEET,                    /* the placement's list and buttons */
    D_LOBBY,                    /* the players before a game */
    D_GRID,                     /* slot da's sea whole */
    D_TABLES,                   /* the tables' list */
    P_HOVER,                    /* placing: the cell pointed at is da (0xFF none) */
    P_PLACE,                    /* placing: a click (or Return) on our sea's cell da */
    P_PICK,                     /* placing: ship da taken in hand */
    P_TURN, P_RANDOM, P_CLEAR,  /* placing: the ship in hand turned; the fleet placed at random; cleared */
    P_AIM,                      /* the aim on the rivals' seas to cell da */
    Q_CELL,                     /* the cell of slot da at pixel qx, qy (0xFF none) */
    Q_BUTTON,                   /* the button at qx, qy (0xFF none) */
    Q_ARROW                     /* an arrow key da moving cell db: the cell (0xFF: not an arrow) */
};
extern unsigned char da, db;
extern unsigned int qx, qy;
unsigned char __fastcall__ sd(unsigned char op);

/* the tables' list (main.c's) */
#define NTAB 10
extern char tid[NTAB][9], tname[NTAB][21], tcount[NTAB][6];
extern unsigned char ntab;

#endif
