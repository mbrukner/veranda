/* gate pins (tools/gate_pins.sh, DECISIONS V1020-V1026): the program the
   bench shell (-DBENCHPINS) starts after each desktop start; what it
   changes on the card by step (the bench's count, the resident core's
   last byte: the desktop's start before it + 1), so that the desktop's
   next start keeps its pins' entries or reads them again:

     1  nothing
     2  a file written into a pinned program's folder (/VERANDA/APPS)
     3  a file written by its name in /VERANDA/.SYSTEM (the desktop's own
        files' way: not counted)
     4  File Share's put, its calls on the card (apps/share: the temporary
        file written in the folder, then vr_commit to its name)
     5  a pinned program's file deleted (Paint), a file put into the
        trash (/VERANDA/.SYSTEM/TRASH)
     8  nothing

   It logs "PINS STEP <n> <cardChanges before> <after>" and quits. */
#include <veranda.h>
#include <vrsave.h>
#include <string.h>

#define BSTEP (*(unsigned char *)0x9EFF)

static char line[40];
static const char text[] = "pins gate\r";

static void hex4(char *p, unsigned int v)
{
    unsigned char i;
    for (i = 0; i < 4; ++i, v <<= 4)
        p[i] = "0123456789ABCDEF"[v >> 12];
}

static void put(const char *name)
{
    unsigned char h = FOpen((void *)name, 'w');
    if (h >= 2) {
        FWrite(h, (void *)text, sizeof text - 1);
        FClose(h);
    }
}

void main(void)
{
    unsigned char s = BSTEP;
    unsigned int c = cardChanges;
    switch (s) {
    case 2:
        ChDir("/VERANDA/APPS");
        put("PINTEST.TXT");
        break;
    case 3:
        ChDir("/VERANDA/.SYSTEM");
        put("PINTEST.TXT");
        break;
    case 4:
        ChDir("/DOCUMENTS");
        FDelete("~SHARE.TMP");
        put("~SHARE.TMP");
        vr_commit("~SHARE.TMP", "UPLOAD.TXT");
        break;
    case 5:
        ChDir("/VERANDA/APPS");
        FDelete("Paint.cvt");
        ChDir("/VERANDA/.SYSTEM");
        MkDir("TRASH");
        ChDir("/VERANDA/.SYSTEM/TRASH");
        put("PINTEST.TXT");
        break;
    }
    strcpy(line, "PINS STEP 0 ");
    line[10] += s;
    hex4(line + 12, c);
    line[16] = ' ';
    hex4(line + 17, cardChanges);
    line[21] = 0;
    LogText(line);
    EnterDeskTop();
}
