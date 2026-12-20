/* Pixel Editor: what its parts share (DECISIONS V740-V749).

   A pixel editor for developers: Veranda Look 3 icons (the 32 x 32 colour
   icon, the 16 x 16 small icon, the 24 x 21 GEOS icon), VERA sprites
   (8-64 by 8-64, 4 or 8 bpp, frames) and VERA tiles (8 or 16 by 8 or 16,
   1, 2, 4 or 8 bpp, a tile set and a small map), in the kernel's canvas
   mode (vrcanvas.h: 320 x 240, a byte a pixel under the 1 bpp screen).

   The frame being edited is pix[] in main RAM (a byte a pixel: a palette
   index; an icon's 0 none, 1-15 the icons' palette's a-o, 16 the ink K);
   every frame (an icon's three parts) is a slot of fsz bytes in the frame
   banks, the current one written back there before another is taken.
   Undo and redo keep whole frames (pix) in banks of their own.

   Overlays (banked): 1 the Open and Save dialog (vrchoose); 2 file.c (the
   files: icon texts, PBM, raw VERA data, palette, map); 3 icon.c (the
   colour icon packed, a program's .cvt given its icons or read for them);
   4 export.c (C and BASIC text); 5 ops.c (fill, flip, rotate, shift, the
   format changed); 6 the test build's script.

   MIT licence (see LICENSE). */
#ifndef PIXEL_H
#define PIXEL_H

#define RAMBANK (*(volatile unsigned char *)0)
typedef unsigned char (*ofn)(void);

/* the modes */
#define M_ICON   0
#define M_SPRITE 1
#define M_TILE   2

/* an icon's parts (its frames) */
#define P_LARGE  0              /* 32 x 32, the colour icon (icon.txt) */
#define P_SMALL  1              /* 16 x 16, the small icon (small.txt) */
#define P_MONO   2              /* 24 x 21, the GEOS icon (icon.pbm) */
#define IKC      16             /* an icon's K */

#define FRBANKS  16             /* the frames: 128 KB (frbanks: 8 when RAM is short, V807) */
extern unsigned char frbanks;
#define UNDO_N   16             /* undo's levels (and redo's) */
#define MAXPIX   4096

extern unsigned char mode, bpp, fw, fh, nfr, cur, prow, col;
extern unsigned int fsz;        /* a slot's bytes */
extern unsigned int pal[256];
extern unsigned char pix[MAXPIX];
extern unsigned char fbank, cbank, sbank;
extern unsigned char hdr2;      /* the files' 2-byte header */
/* the tile map (V800): VERA's 2-byte entries, row by row, in the banks
   mbk[0-15] (rows of 2 << mwl bytes); the attributes a byte a cell in
   mbk[16-23] (rows of 1 << mwl); 1 << mwl cells across, 1 << mhl down
   (5-8). (V807) Banks taken one at a time: at 512 KB the free ones are
   seldom side by side */
extern unsigned char mbk[24], mwl, mhl;
#define MW (1u << mwl)
#define MH (1u << mhl)
extern unsigned char mview, mz, mox, moy;       /* the map edited; its zoom (1, 2); the view's first cell */
extern unsigned char bflip;                     /* the brush's flips (byte 1's bits 2, 3) */
extern unsigned char apaint, ashow, aval;       /* attributes painted, shown; the value painted */
extern unsigned char brw, brh;                  /* the brush a block (cbank $B000), 0: a tile */
extern unsigned char dbase;                     /* the palette panel's first entry (the map: the row's) */
extern unsigned char mbuf[96];                  /* (the map's rows: main RAM) */
/* (V841, vout.s) a tile's row for the map view: fw pixels from kq_src in
   bank kq_bank, flipped across (kq_flip fw - 1), on palette offset kq_pr,
   kq_z times wide, through disp (kq_bg: 0 as the paper), to out */
extern unsigned char kq_bank, kq_flip, kq_pr, kq_fw, kq_z, kq_bg;
extern unsigned int kq_src;
void __fastcall__ kpx(unsigned char *out);
/* row y of the map (att 0) or the attributes (1), from byte off, n bytes to (to 0) or from p */
void __fastcall__ mxfer(unsigned char att, unsigned char y, unsigned int off, unsigned char *p, unsigned int n, unsigned char to);
void __fastcall__ bclear(unsigned char b, unsigned char n);     /* n banks of 0 */

/* animations (V810), the hitbox, onion skin */
#define NANIM 8
struct anim { char name[9]; unsigned char first, last, fps, how; };     /* how: 0 loop, 1 ping-pong, 2 once */
extern struct anim anims[NANIM];
extern unsigned char nanim, canim, adir;
extern unsigned char hbx, hby, hbw, hbh, hbdraw, onion;   /* hbw 0: no hitbox */

/* a row hook (main.c's screen_out, each row after the right panel): the
   map, the scroll bars; onion skin, the hitbox. hy the row, hl..hr the
   columns drawn */
extern unsigned char hookb, hy;
extern ofn hookfn;
extern unsigned int hx, hl, hr;
extern unsigned char erow;
extern unsigned char rowbuf[320], pv[64], ptmp[64];
extern unsigned char monoset;   /* the GEOS icon drawn or opened */
extern unsigned char iobuf[256];        /* (main RAM: the kernel's) */
extern char docname[64], namebuf[64];
extern char line[96];
extern unsigned char sp_w, sp_h, sp_b, ti_w, ti_h, ti_b;  /* the formats kept while the other mode is used */
#define dirty appUnsaved
/* the palette entry of the colour chosen (V800: with the row shown) */
#define PIDX ((mode != M_ICON && bpp < 8) ? (unsigned char)((prow << 4) | col) : col)
extern unsigned char acol[16];
extern int px0, py0, plx, ply;
extern unsigned char pvf, playing, speed, tool, grid, seethru, z, ox, oy, nvx, nvy;
extern unsigned int gx, gy, gx2, gy2;

/* the icons' palette (tools/mkicons3.py PAL) and the ink */
extern const unsigned int icopal[15];

/* main.c: frames */
unsigned char __fastcall__ part_w(unsigned char k);
unsigned char __fastcall__ part_h(unsigned char k);
void __fastcall__ fr_load(unsigned char k);     /* slot k to pix */
void __fastcall__ fr_store(unsigned char k);    /* pix to slot k */
void __fastcall__ fr_get(unsigned char k, unsigned int off, unsigned char *to, unsigned int n);
void __fastcall__ fr_put(unsigned char k, unsigned int off, const unsigned char *from, unsigned int n);
void __fastcall__ fr_clear(unsigned char k);
unsigned int maxframes(void);
void __fastcall__ pack_row(const unsigned char *src, unsigned char *out);   /* fw pixels to VERA's bytes */
void set_mode(unsigned char m);         /* fw, fh, fsz from mode, bpp (and the part) */
void msg(const char *a, const char *b);
void err(unsigned char e);
void redraw(void);
void redraw_side(void);
void palette_out(void);
void changed(void);
void undo_push(void);
void undo_clear(void);
void __fastcall__ go_frame(unsigned char k);

/* the overlays' routines run through ovc (main.c), their arguments in
   ga, gb, gc; each returns 0 or an error (FE_SHOWN: already told) */
unsigned char __fastcall__ ovc(unsigned char bank, ofn f);
extern unsigned char ga, gb, gc;
extern unsigned char ovbank, ov2, ov3, ov4, ov5, ov7, ov8, ov9, ov10;
struct proc { void *f; unsigned int frames; };
extern struct proc procs[1];
unsigned char __fastcall__ file_dlg(unsigned char m, const char *ttl);
extern const char *ftypes;
void screen_out(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
void __fastcall__ cmd(unsigned char k);
#define FE_SHOWN 0xFE

/* file.c (overlay 2) */
unsigned char f_save(void);             /* the document as docname says */
unsigned char f_open(void);             /* namebuf, by its extension */
unsigned char f_savepal_nb(void);       /* the palette to namebuf */
unsigned char f_defpal(void);

/* file2.c (overlay 11): the game files (namebuf: the .til's or .spr's name) */
unsigned char f2_savemap(void);         /* .map, .att, .mhd, .mtl */
unsigned char f2_saveani(void);         /* .ani */
unsigned char f2_fmt(void);             /* the .mhd's or .ani's format to xw, xh, xb, xr: 1 if there */
unsigned char f2_openani(void);
unsigned char f2_openmap(void);
unsigned char f_vload(void);            /* namebuf into VRAM (gvaddr, gvmax, gvskip, gvunit): fsz32 bytes */
extern unsigned char xw, xh, xb, xr, nmeta, ov11, ov12;
extern unsigned long fsz32, gvaddr, gvmax;
extern unsigned int gvskip, gvunit;

/* map.c (overlay 8) */
unsigned char t_pvrow(void);            /* the preview's row hy (tiles) to pv */
unsigned char t_pvpix(void);            /* the tile's pixel (hx, hy) shown in the preview */
unsigned char t_press(void);            /* the preview clicked at (hx, hy) */
unsigned char m_hook(void);             /* the row hook in the map view */
unsigned char m_poll(void);             /* the pointer at (hx, hy) */
unsigned char m_press(void);            /* a press or release (ga: mouseData) */
unsigned char m_key(void);              /* a key in the map view (ga): 1 taken */
unsigned char m_cmd(void);              /* ga: MC_... */

/* map2.c (overlay 12) */
unsigned char m_new(void);              /* the map cleared */
unsigned char m_size(void);             /* to ga x gb (log2): 0, or no room */
unsigned char m2_fill(void);            /* the fill from cell ga, gb */
unsigned char m2_cmd(void);             /* ga: MC_ACOL, MC_COPY, MC_PASTE, MC_KEEP, MC_META */

/* anim.c (overlay 10) */
unsigned char n_cmd(void);              /* ga: the new menus' K_... */
unsigned char a_step(void);             /* the animation's next frame (pvf) */
unsigned char s_hook(void);             /* the row hook for sprites: onion skin, the hitbox */
unsigned char a_hitbox(void);           /* px0..ply: the hitbox drawn */
unsigned char x_hooks(void);            /* hookb, hookfn for what is shown */

/* game.c (overlay 9) */
unsigned char g_try(void);              /* Try it */

/* icon.c (overlay 3) */
unsigned char i_apply(void);            /* namebuf: a .cvt */
unsigned char i_fromcvt(void);          /* namebuf: a .cvt */
unsigned char i_reduce(void);           /* part P_SMALL (pix) from P_LARGE */

/* export.c (overlay 4) */
unsigned char x_name(void);             /* ga: BASIC; namebuf: the export's name offered */
unsigned char x_export(void);           /* ga: BASIC; namebuf */

/* ops.c (overlay 5) */
void __fastcall__ o_fill(unsigned char x, unsigned char y);
unsigned char o_flip(void);             /* ga: down */
unsigned char o_rotate(void);
unsigned char o_shift(void);            /* ga, gb: dx, dy (signed) */
unsigned char o_format(void);           /* ga x gb, gc bpp: 1 if frames were left out */

/* file helpers (main.c): a temporary file, then vr_commit */
#define TMPNAME tmpname
extern char tmpname[];
/* (V800) an overlay's texts are in its bank (OVLnRO): these copy them to
   main RAM for the kernel first */
void __fastcall__ omsg(const char *a, const char *b);
void __fastcall__ olog(const char *s);
unsigned char __fastcall__ commit(const char *name);

#endif
