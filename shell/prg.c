/* Veranda shell: an X16 program (a plain .PRG) run from the desktop
   (overlay 17, its own: no other had the room; DECISIONS V197).

   A double click on (or Open of) a file ending in ".PRG" that is not a
   Veranda program: the shell asks, then goes to BASIC with Veranda kept
   (ToBASIC with TOBASIC_KEEP, DECISIONS V64) and has BASIC's EXEC type
   the rest:

     the keyboard queue  EXEC<a>          (a: msg's address, in decimal)
     msg (main RAM)      EXEC$BF00,<RB>   (the next hop, read at once)
     bank RB, $BF00      DOS"CD:<the program's folder>"
                         LOAD"<the program>",8
                         RUN
                         DOS"CD:/VERANDA"   (or "/" without it)
                         LOAD"RBOOT",8
                         RUN

   ToBASIC types at most 9 characters and RETURN (the ROM's queue holds
   10), and BASIC's warm start clears EXEC's state, so the first hop is
   typed; a line read by EXEC is copied out before it runs, so msg may be
   overwritten by the LOAD after it. EXEC is suspended while the program
   runs and goes on when BASIC is back at READY (its END, an error, RUN
   STOP): the last three lines are read then, from bank RB, the bank
   under the kernel banks' copy that holds Veranda's resident core while
   BASIC runs (BASIC's banks end below it: MEMTOP). RBOOT puts Veranda
   back from its copy in RAM, or loads it from the card if a program
   overwrote the copy.

   RB is kBankBase - RB_BELOW (kernel/kernel.inc): while Veranda runs,
   MEMTOP's bank count is kBankBase - KCOPY_BANKS (the loader), so RB is
   that count less one.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrpath.h>
#include "shell.h"
#include "winp.h"
#pragma code-name ("OVERLAY17")
#pragma rodata-name ("OVL17RO")
/* (V561) its variables (13 bytes) in main RAM's BSS, not OVL17BSS: this
   overlay's record goes on past them (the small icons after its code,
   mkicons3.py ovf), so the loader, which clears a bank after its record,
   would not clear them when the kernel starts the desktop from its kept
   overlays (they came as the file's zeros from the card) */

void boxPlain(void);
unsigned char __fastcall__ dlg(const void *b);

#define SCRIPT  0x1F00          /* in bank RB: $BF00 (RB_IMAGE's core ends at $BA00) */
#define MAXPRG  (0x9F00 - 0x0801 + 2)   /* $0801 up to $9EFF, with its 2-byte address */

/* The kernel reads a dialog box, its texts and a path with another bank
   mapped at $A000 (a font's, its own), so all of them are copied below
   $A000 first: the box to buf, its texts to buf and msg */
struct boxr {                   /* three lines (r5, r6, r7), OK, CANCEL */
    unsigned char pos, w;           /* (V240: DB_WIDTH, its width: from the texts) */
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char t3, x3, y3, reg3;
    unsigned char usr; void (*fn)(void);
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
};
static const struct boxr runBox = {
    DEF_DB_POS | DB_WIDTH | 1, 0,
    DBVARSTR, TXT_LN_X, TXT_LN_1_Y, 0x0C,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0E,
    DBVARSTR, TXT_LN_X, TXT_LN_3_Y, 0x10,
    DB_USR_ROUT, boxPlain,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
#define L2      64              /* in buf: the box's second and third lines */
#define L3      112
static const char tGoes[] = "BASIC runs it, and Veranda";     /* (28 characters at most a line) */
static const char tBack[] = "comes back when it ends.";
static const char tLost[] = "Programs put aside are lost;";
static const char tAfter[] = "Veranda comes back after it.";
static const char tOnly[] = "Only GEOS applications open.";
static const char tBig[] = "It is too big to run beside Veranda.";
static const char tNotAt[] = "BASIC cannot RUN this: it loads elsewhere.";
static const char tSelf[] = "Veranda is running already.";
static const char tCd[] = "DOS\"CD:";
static const char tLoad[] = "\"\x0dLOAD\"";
static const char tRun[] = "\",8\x0dRUN\x0d";
static const char tBoot[] = "\"\x0dLOAD\"RBOOT\",8\x0dRUN\x0d";
static const char tExec[] = "EXEC$BF00,";
static unsigned char rb;

static void warnT(const char *t)
{
    strcpy(msg, t);
    shell_warn(msg);
}

/* (main.c's openDoc) E, a plain file of window w: 0 if its name ends in
   an extension other than ".PRG"; else 1: it was run, or the user was
   told why not (no extension: only GEOS applications open, main.c's
   message before V197) */
unsigned char prg_run(unsigned char w)
{
    struct win *p = &wins[w];
    unsigned char h;
    const char *e = strrchr(E.name, '.');

    if (!e || !e[1] || strlen(e + 1) > 4) {     /* (main.c's extOf fails) */
        warnT(tOnly);
        return 1;
    }
    if ((e[1] | 32) != 'p' || (e[2] | 32) != 'r' || (e[3] | 32) != 'g' || e[4])
        return 0;
    if (!strcmp(E.name, "VERANDA.PRG") && vr_insys(p->path)) {
        warnT(tSelf);
        return 1;
    }
    if (E.size > MAXPRG) {
        warnT(tBig);
        return 1;
    }
    ChDir(p->path);
    h = FOpen(E.name, 'r');
    buf[0] = 0;
    if (h >= 2) {
        FRead(h, buf, 2);
        FClose(h);
    }
    if (buf[0] != 0x01 || buf[1] != 0x08) {
        warnT(tNotAt);
        return 1;
    }
    TaskCtl(TASK_INFO, 0xFF, buf);
    h = buf[TS_COUNT];
    strcpy((char *)buf + L2, h ? tLost : tGoes);
    strcpy((char *)buf + L3, h ? tAfter : tBack);
    memcpy(buf, &runBox, sizeof runBox);
    strcpy(msg, "Run ");
    strcat(msg, E.name);
    strcat(msg, "?");
    if (testing)
        LogText(msg);
    r5 = (unsigned int)msg;
    r6 = (unsigned int)(buf + L2);
    r7 = (unsigned int)(buf + L3);
    if (dlg(buf) != OK || (h && XCALL(bOps, shut_aside, RB)(0)))     /* (V644: their work asked about first) */
        return 1;
    /* the script: BASIC's text (crunched by BASIC as it is typed) */
    strcpy(tmp, VR_SYSDIR);
    if (ChDir(tmp))
        strcpy(tmp, "/");               /* (no /VERANDA: RBOOT in the top folder) */
    strcpy((char *)buf, tCd);
    strcat((char *)buf, p->path);
    strcat((char *)buf, tLoad);
    strcat((char *)buf, E.name);
    strcat((char *)buf, tRun);
    strcat((char *)buf, tCd);
    strcat((char *)buf, tmp);
    strcat((char *)buf, tBoot);
    if (testing)
        LogText((char *)buf);
    __asm__("sec");
    __asm__("jsr $FF99");       /* MEMTOP: a = the RAM banks BASIC may use */
    __asm__("sta %v", rb);
    --rb;
    /* the folder to come back to: window 0 shows the program's */
    if (w) {
        strcpy(wins[0].path, p->path);
        wins[0].open = 1;
    }
    shell_keep();
    bput(rb, SCRIPT, buf, strlen((char *)buf) + 1);
    strcpy(msg, tExec);
    num(rb, msg + sizeof tExec - 1);
    strcpy(tmp, "EXEC");
    num((unsigned int)msg, tmp + 4);
    r1 = TOBASIC_KEEP;
    ToBASIC(tmp);
    return 1;
}

/* (gates; main.c's until V198, for main RAM) each window the shell kept,
   logged at its start */
void prg_log(void)
{
    unsigned char w;
    for (w = 0; w < NWIN; ++w)
        if (wins[w].open) {
            strcpy(msg, "SHELL WINDOW 0 KEPT AT ");
            msg[13] += w;
            num(wins[w].x * 8, msg + 23);
            strcat(msg, " ");
            num(wins[w].y, msg + strlen(msg));
            strcat(msg, " VIEW ");
            num(wins[w].view, msg + strlen(msg));
            strcat(msg, " ");
            strcat(msg, wins[w].path);
            LogText(msg);
        }
}

/* (V207) the colour icon of a window's plain file by its extension (here
   for overlay 12's room; look3.c's cwr): kind 0: E's (window w's entry),
   by its name; else that kind. Its library key (tools/mkicons3.py) into
   k3buf; the kind: 1 ".cwr" (Veranda Write's documents, V156), 2 ".prg"
   (an X16 program, V197), 3 music and sound (".mid", ".midi", ".zsm",
   ".zcm", ".wav", ".mod", ".sid"), 4 video (".spv"), (V305) 5 a picture
   (".jpg", ".jpeg", ".png", ".gif", ".bmp"), 6 a web page (".htm",
   ".html"); (V492) 7-14 a category folder of /VERANDA/APPS (a window's
   folder of that name there: app_cat), its emblem's; 0 none (not a
   window's plain file or category folder, another extension) */
extern char k3buf[13];
static const char extKey[14][13] = { "Write Image ", "*Prg        ", "*Music      ", "*Video      ",
                                     "*Picture    ", "*Web page   ",
                                     "*Office     ", "*Graphics   ", "*Media      ", "*Internet   ",
                                     "*Programming", "*Tools      ", "*Games      ", "*Ai         " };
static unsigned char catOf(const char *dir, const char *name);
static const char exts[] = "cwrprgmidzsmzcmwavmodsidspvvcsjpgpnggifbmphtm";   /* (.vcs: Veranda Composer's songs, V227) */
static const unsigned char extK[] = { 1, 2, 3, 3, 3, 3, 3, 3, 4, 3, 5, 5, 5, 5, 6 };
static const char exts4[] = "midijpeghtml";                     /* (V305) the four letters' */
static const unsigned char ext4K[] = { 3, 5, 6 };

unsigned char ic3_ext(unsigned char w, unsigned char kind)
{
    char x[5];
    const char *e;
    unsigned char i, n;
    if (!kind && E.type == 'D') {       /* (V492) a category folder */
        if (w >= 2 || !(kind = catOf(wins[w].path, E.name)))
            return 0;
        kind += 6;
    }
    if (!kind) {
        if (w >= 2 || E.geos || (e = strrchr(E.name, '.')) == 0)
            return 0;
        n = strlen(++e);
        if (n < 3 || n > 4)
            return 0;
        for (i = 0; i <= n; ++i)
            x[i] = e[i] | (e[i] >= 'A' && e[i] <= 'Z' ? 32 : 0);
        if (n == 4) {
            for (i = 0; i < sizeof ext4K; ++i)
                if (!memcmp(x, exts4 + 4 * i, 4)) {
                    kind = ext4K[i];
                    break;
                }
        } else
            for (i = 0; i < sizeof extK; ++i)
                if (!memcmp(x, exts + 3 * i, 3)) {
                    kind = extK[i];
                    break;
                }
        if (!kind)
            return 0;
    }
    memcpy(k3buf, extKey[kind - 1], 12);
    return kind;
}

/* (V207) key k in the shell's library of colour icons (look3.c's inLib,
   here for overlay 12's room): records 13 and 14 (banks bLook3 + 1 and
   + 2), then (V492) record 18 (bank bPrg + 1: the icons past them, the
   category folders' among them; they were after this overlay's code,
   from $1500, 4 at most); its icon's offset in its bank (0: none), the
   bank in k3buf[12] */
#define IC_LEN  658

unsigned int ic3_lib(const char *k)
{
    unsigned char i, c, n;
    for (n = 0; n < 3; ++n) {
        k3buf[12] = n == 2 ? bPrg + 1 : bLook3 + 1 + n;
        bget(k3buf[12], 0, buf, 1 + 12 * 12);
        c = buf[0] > 12 ? 0 : buf[0];
        for (i = 0; i < c; ++i)
            if (!memcmp(buf + 1 + 12 * i, k, 12))
                return 160 + i * IC_LEN;
    }
    return 0;
}

/*---------------------------------------------------------------- the category folders
   (V490) /VERANDA/APPS holds a folder for each category of programs
   (vrpath.h's VR_CATS: Office, Graphics, Music and Video, Internet,
   Programming, Tools, Games, AI, the order programs are looked for in);
   Veranda Update and the user's own programs may be in APPS itself.
   A program is found by its name by trying the folders (a ChDir and an
   open each), never by listing them */
extern char appDir[40];                 /* (main.c's: main RAM, the kernel reads it) */
static const char cats[] = VR_CATS;

/* the category named name: 1-8 (VR_CATS's order), 0 none */
static unsigned char isCat(const char *name)
{
    const char *c = cats;
    unsigned char k = 1;
    for (; *c; c += strlen(c) + 1, ++k)
        if (!strcmp(c, name))
            return k;
    return 0;
}

/* the category of folder name in folder dir: when dir is /VERANDA/APPS */
static unsigned char catOf(const char *dir, const char *name)
{
    return strcmp(dir, VR_APPSDIR) ? 0 : isCat(name);
}

/* (files.c's delete, here for overlay 4's room) path s (of type type)
   stays, as Veranda needs it: /VERANDA, what is right in it (VERANDA.PRG,
   SHELL.cvt, APPS ...), all in its dot folders (.SYSTEM; V182); (V490)
   a category folder of APPS. 8, 9: VR_SYSDIR's length, past its "/" */
unsigned char app_keep(const char *s, char type)
{
    const char *n;
    if (!vr_insys(s))
        return 0;
    if (!s[8] || s[9] == '.' || !strchr(s + 9, '/'))
        return 1;
    n = strrchr(s, '/');
    return type == 'D' && n - s == sizeof VR_APPSDIR - 1 && !memcmp(s, VR_APPSDIR, n - s) && isCat(n + 1);
}

/* where programs are looked for, place i into appDir: 0 /VERANDA/APPS,
   1-8 its category folders, 9 /VERANDA (a card not set up), 10 the top
   folder; 0 past them */
unsigned char app_dir(unsigned char i)
{
    const char *c = cats;
    if (i > 10)
        return 0;
    strcpy(appDir, i == 10 ? "/" : i == 9 ? VR_SYSDIR : VR_APPSDIR);
    if (i && i < 9) {
        while (--i)
            c += strlen(c) + 1;
        strcat(appDir, "/");
        strcat(appDir, c);
    }
    return 1;
}

/* the program tmp (its GEOS name, FindFile's) in those places from place
   i on: 1, its folder in appDir and the current one (dirEntryBuf its
   entry); 0 none (back in curDirName) */
unsigned char app_find(unsigned char i)
{
    for (; app_dir(i); ++i)
        if (ChDir(appDir) == 0 && FindFile(tmp) == 0)
            return 1;
    ChDir((char *)curDirName);
    return 0;
}

/*---------------------------------------------------------------- documents
   (V513: main.c's openDoc until then, here for main RAM's room) */

static char ext[4];
static const char tNoApp[] = "No application opens this file.";

/* the extension of n into ext, upper case, space padded; 0: none */
static unsigned char extOf(const char *n)
{
    static const char *d;
    static unsigned char i;
    d = strrchr(n, '.');
    if (!d || !*++d || strlen(d) > 4)
        return 0;
    memset(ext, ' ', 4);
    for (i = 0; d[i]; ++i)
        ext[i] = d[i] >= 'a' && d[i] <= 'z' ? d[i] - 32 : d[i];
    if (!memcmp(ext, "JPEG", 4)) {      /* (V325) ".jpeg" is a JPG document (info blocks' slots are 3 letters) */
        ext[2] = 'G';
        ext[3] = ' ';
    }
    return 1;
}

/* does an info block's documents (16 bytes) name ext? */
static unsigned char opensExt(const unsigned char *d)
{
    unsigned char i;
    for (i = 0; i < 16; i += 4)
        if (d[i] && memcmp(d + i, ext, 4) == 0)
            return 1;
    return 0;
}

/* in folder dir: an application whose documents name the file's extension
   (the name in tmp, the folder made current); 0 if none (back in
   curDirName) */
static unsigned char appIn(const char *dir)
{
    static unsigned char i, n;
    static const char *a;
    if (ChDir((void *)dir))
        return 0;
    n = 60 - FindFTypes(buf, APPLICATION, 60, 0);       /* names, 17 bytes each */
    for (i = 0, a = (char *)buf; i < n; ++i, a += 17)
        if (FindFile((void *)a) == 0 && GetFHdrInfo((void *)dirEntryBuf) == 0 && opensExt(fileHeader + 144)) {
            strcpy(tmp, a);
            return 1;
        }
    ChDir((char *)curDirName);
    return 0;
}

/* a plain file (E, of window w): the application that opens it, here, in
   /VERANDA/APPS and its category folders, /VERANDA or the top folder
   (prg.c's app_dir: V490) */
void doc_open(unsigned char w)
{
    static unsigned char i;
    shell_keep();                     /* (before the folders change) */
    /* (V197) prg.c: an X16 program (.PRG) run by BASIC; no extension
       (the warning there: main RAM's room) */
    if (prg_run(w) || !extOf(E.name))
        return;
    strcpy(str, E.name);                /* (a long name: dataLongName, V82) */
    for (i = 0; i < wins[w].n; ++i) {
        ent_get2(w, i);
        if (E2.geos == APPLICATION && E2.icon >= I_OWN && opensExt(icon_get(w, E2.icon - I_OWN, 1))) {
            shown(&E2, tmp);
            startDoc((char *)curDirName);
            return;
        }
    }
    for (i = 0; app_dir(i); ++i)
        if (strcmp((char *)curDirName, appDir) && appIn(appDir)) {
            startDoc(appDir);
            return;
        }
    warnT(tNoApp);
}
