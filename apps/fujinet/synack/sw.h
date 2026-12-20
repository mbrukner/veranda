/* Syn-Ack Wire on Veranda (DECISIONS V1260-V1279): what main.c (the
   screens, overlay 1), swnet.c (the TCP link and the frames, overlay 1)
   and swdraw.c (the Grid and the panels, overlay 2) share. The game's
   wire protocol is its own (docs/FUJINET.md "Syn-Ack Wire"; v3 of
   docs/protocol.md in github.com/michaelsternberg/syn-ack-wire): raw TCP,
   one-letter binary frames. Our own code (MIT); nothing of that project's
   (GPL-3) code is in it.
   MIT licence (see LICENSE). */
#ifndef SW_H
#define SW_H

#define SW_VER   3              /* the protocol's version (H, I) */
#define NODES    108            /* the Grid: 12 columns (A-L) x 9 rows (0-8); node = row * 12 + col */
#define COLS     12
#define ROWS     9
#define NSYN     7
#define NSEAT    6
#define KIT      6
#define SW_HOST  "syn-ack-wire.fly.dev"
#define SW_PORT  6502

/*---------------------------------------------------------------- the table, as the server says (main RAM) */
extern unsigned char board[NODES];      /* 0 empty, 1 a lone spike, 2-8 a hive of syndicate (v - 2) */
extern unsigned char hsize[NSYN];       /* nodes of each hive (0: off the Grid) */
extern unsigned int cash[NSEAT];        /* in units of 100 new yen */
extern unsigned char coins[NSEAT][NSYN];
extern unsigned char turn;              /* the seat whose turn it is ($FF: the lobby) */
extern unsigned char kit[KIT];          /* our exploits: node, bit 7 can't run now, $FF none */
extern unsigned char kind[NSEAT];       /* 0 empty, 1 a person, 2 away (a bot plays), 3 a bot */
extern char seatname[NSEAT][9];
extern unsigned char me;                /* our seat ($FF: none yet) */
extern unsigned char winners;           /* e: a seat bit each (0: no game over shown) */
extern char region[14];
/* the prompt (p): its kind ('P', 'F', 'K', 'D', 'B', 'S'; 0 none), its
   clock (seconds; 0 none), its parameters, the frame it came */
extern unsigned char pkind, ptime, pn;
extern unsigned char par[20];
extern unsigned int pat;
/* the log: the last LOGN lines (at most 38 characters) */
#define LOGN 9
extern char logl[LOGN][40];
extern unsigned char logh;              /* the oldest line */
/* what changed since the screen was drawn */
#define D_SYN    0x01
#define D_SEATS  0x02
#define D_LOG    0x04
#define D_PROMPT 0x08
#define D_ALL    0x0F
extern unsigned char dirty;
extern unsigned char cdirty[14];        /* nodes to draw again, a bit each */
void __fastcall__ cell_dirty(unsigned char n);
void all_dirty(void);

/*---------------------------------------------------------------- the link (swnet.c) */
#define L_OFF   0
#define L_MODEM 1                       /* the modem being found */
#define L_DIAL  2
#define L_UP    3
#define L_DOWN  4                       /* failed or closed: sw_why says why */
extern unsigned char link;
extern signed char sw_why;              /* vrnet's error */
extern char sw_host[64];
extern unsigned int sw_port;
extern unsigned int sw_rx_at;           /* the frame of the last frame received */
void sw_connect(void);                  /* sw_host, sw_port */
void sw_poll(void);                     /* every pass of the main loop */
void sw_close(void);
void __fastcall__ sw_send(const unsigned char *b, unsigned char n);
const char *__fastcall__ sw_errtext(signed char e);
/* the program's: the link is up; a frame (its type, payload, length) */
void sw_up(void);
void __fastcall__ sw_frame(unsigned char t, const unsigned char *p, unsigned char n);
void sw_down(void);

/*---------------------------------------------------------------- drawing (swdraw.c, overlay 2, through main RAM wrappers) */
#define GX 24                           /* the Grid's left edge (pixels; card 3) */
#define GY 72                           /* its top (card 9) */
#define CELL 24                         /* a node: 3 x 3 cards */
void __fastcall__ draw_cell(unsigned char n);
void draw_frame(void);                  /* the Grid's labels and edges */
void draw_cells(void);                  /* the nodes cdirty marks */
void draw_syn(void);                    /* the syndicates' panel */
void draw_seats(void);                  /* the netrunners' panel */
void draw_log(void);
extern const char *const synname[NSYN];
extern const char synletter[NSYN + 1];
extern const unsigned char syncol[NSYN];
/* money (units of 100) as "Y6,000" at p; the end */
char *__fastcall__ yen(char *p, unsigned int v);
unsigned char __fastcall__ price_of(unsigned char syn);

/*---------------------------------------------------------------- the prompt and the regions (swui.c, overlay 3) */
#define APP "Syn-Ack Wire"
#define PX 336                          /* the prompt's panel: x 336-631, y 312-463 */
#define PY 312
#define NPB 14
#define NREG 4                          /* the public regions: ports 6502-6505 */
struct pbtn { unsigned int l, r, y; unsigned char id; };
extern struct pbtn pb[NPB];             /* the prompt's buttons (id: what act() is told) */
extern unsigned char npb;
extern unsigned char sell, swap, nbuy, buys[3], callend;        /* (D and B: what is chosen) */
extern unsigned char joined, t_shown;
extern char cfghost[64];                /* GAMES.CFG's synack= (none: the four regions) */
extern unsigned int cfgport;
unsigned char seconds_left(void);
unsigned int buy_cost(void);
void draw_prompt(void);
void draw_clock(void);
void draw_regions(void);

#endif
