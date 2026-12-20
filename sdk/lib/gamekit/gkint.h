/* gamekit's own (DECISIONS V850): what its parts share. MIT licence. */
#ifndef GKINT_H
#define GKINT_H

#define VADDRL  (*(volatile unsigned char *)0x9F20)
#define VADDRM  (*(volatile unsigned char *)0x9F21)
#define VADDRH  (*(volatile unsigned char *)0x9F22)
#define VDATA   (*(volatile unsigned char *)0x9F23)
#define VCTRL   (*(volatile unsigned char *)0x9F25)
#define VDCVID  (*(volatile unsigned char *)0x9F29)
#define VSCALEH (*(volatile unsigned char *)0x9F2A)
#define VSCALEV (*(volatile unsigned char *)0x9F2B)
#define VL0     ((volatile unsigned char *)0x9F2D)     /* layer 0's 7 registers */
#define VL1     ((volatile unsigned char *)0x9F34)     /* layer 1's */
#define RAMBANK (*(volatile unsigned char *)0x0000)

/* VRAM: the text's font and map, then the level's tiles, map and the
   hero's frames, below VEND (DECISIONS V851) */
#define GK_FONT   0x02800UL     /* 64 glyphs of 8 bytes (1 bpp), tile base 2 KB steps */
#define GK_TMAP   0x03000UL     /* the text's map: 64 x 32 entries (40 x 30 shown) */
#define GK_TILES  0x04000UL     /* the level's tiles (a 2 KB step) */
#define GK_VEND   0x15400UL
#define GK_PALV   0x1FA00UL
#define GK_SPRA   0x1FC00UL     /* sprite attributes; gamekit's are 2-7 */

extern unsigned long gk_mbase, gk_sbase;    /* the level's map, the frames */
extern unsigned int gk_sbytes;              /* a frame's bytes */
extern unsigned char gk_sbpp, gk_srow, gk_tbpp, gk_twl, gk_thl, gk_mwl;   /* (gk_mwl: log2 of the map's width) */
extern unsigned char gk_abank, gk_anb;      /* the attributes' first RAM bank, how many */
extern unsigned char gk_pal[512];           /* the palette gk_begin shows */
extern unsigned char gk_buf[256];
extern char gk_lname[GK_NAME + 1];

extern unsigned char gk_on;                 /* (V1284) between gk_begin and gk_end */

void __fastcall__ gk_vaddr(unsigned long a);

#endif
