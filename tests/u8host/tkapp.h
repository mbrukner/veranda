/* tests/u8_test.c: textkit's view of the host test (cc65's sim65; DECISIONS
   V833, V900-V905: u8.c and u8key.c). MIT licence (see LICENSE). */
#define TK_UTF8
#define TK_FONT font
#define TK_U8_SH 768
#define TK_ROMBANK rombank              /* (no ROM: a variable) */
#undef EOF                              /* (stdio.h's, before veranda.h's) */
#include <veranda.h>
#include <textkit.h>
extern unsigned char font[2048], rombank, t_key, t_mods;
/* (the keys from the test, not the kernel's variables) */
#undef keyData
#undef keyDataMods
#define keyData t_key
#define keyDataMods t_mods
