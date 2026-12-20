/* Five Card Stud's and Fujitzee's pictures (fjart.c; art.c: mkart.py of
   art.txt). MIT licence (see LICENSE). */
#ifndef FJART_H
#define FJART_H
extern const unsigned int art_rank[13][7];
extern const unsigned int art_small[4][7];
extern const unsigned int art_big[4][11];
extern const unsigned int art_pip[6];
extern unsigned char art_buf[4 * 32];
void __fastcall__ art_put(unsigned char stride, unsigned char x, unsigned char y, const unsigned int *rows,
                          unsigned char h);
void __fastcall__ art_card(unsigned char x, unsigned char y, const char *c);
void __fastcall__ art_nocard(unsigned char x, unsigned char y, unsigned char felt);
void __fastcall__ art_die(unsigned char x, unsigned char y, unsigned char v, unsigned char c);
#endif
