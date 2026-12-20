/* Veranda shell: the pins' icons and the tiles of the programs put aside
   (record 20, overlay 20: dir.c's until V1024, with pinc.s and pins.c's
   pins_default; DECISIONS V1024, V1025). A record of its own costs the
   desktop no bank: the loader gives one more only for a last record whose
   padding goes past its bank (shell/Makefile checks it does not). */
#include <veranda.h>
#include <string.h>
#include "shell.h"
#include "tiles.h"
#pragma code-name ("OVERLAY20")
#pragma rodata-name ("OVL20RO")
#pragma bss-name ("OVL20BSS")

/* (V1024) the pins' files kept with the kept desktop: pinc.s */
typedef char pcPsz[sizeof(struct pin) == 130 ? 1 : -1];   /* (pinc.s's PSZ) */

static const char tTile[] = "SHELL DOCK TILE ";
static const char tBuilt[] = " BUILT";
static const char tOwn[] = " OWN";
static const char tIcon[] = " ICON";
static const char tKept[] = "SHELL PINS KEPT";
#ifdef BENCHPINS
static const char tPins[] = "SHELL PINS NEW\0\0\0\0KEPT\0\0\0CHANGED";   /* (gate pins: pc_open's answer) */
static const char tPin[] = "SHELL PIN ";
static const char tK[] = " K";
static const char tTFull[] = "SHELL TRASH FULL";
static const char tTEmpty[] = "SHELL TRASH EMPTY";
#endif

/* (V571) the GEOS file tmp (its GEOS name: ".cvt" added) in the current
   folder: its first 508 bytes in buf (the directory entry, the signature
   with the tile block and the I3 offset, the info block), its info block
   in fileHeader as GetFHdrInfo leaves it (look3b.c's dir_info) and its
   icon in pic, from one open, left open (pinH) until pinEnd: look3.c's
   own reads its colour icon through it. FindFile, GetFHdrInfo, the tile
   block's read and the colour icon's opened it once each (four opens,
   about 50 ms a program at 8 MHz). 0: not there, or shorter */
static const char tCvt[] = ".cvt";

static void pinEnd(void)
{
    if (pinH) {
        FClose(pinH);
        pinH = 0;
    }
}

static unsigned char pinFile(void)
{
    unsigned char t;
    pinEnd();
    if (pcHit)                          /* (V1024: its entry's) */
        t = pcHit - 1;
    else {
        t = 0;
        strcat(tmp, tCvt);
        pinH = FOpen(tmp, 'r');
        if (pinH < 2)
            pinH = 0;
        else
            t = FRead(pinH, buf, 508) == 508;
        tmp[strlen(tmp) - 4] = 0;
    }
    if (t) {
        fileHeader[0] = 0;
        fileHeader[1] = 0xFF;
        memcpy((void *)(fileHeader + 2), buf + 254, 254);
        memcpy(pic, (void *)(fileHeader + 4), 64);
        pic[0] = 0xBF;
    }
    return t;
}

/* the tile of the GEOS file pinFile read (its info block in fileHeader;
   DECISIONS V77): a Veranda application's own (its file's tile block to
   offset off of the desk bank: TL_OWN, the caller adds the slot), the
   shell's for its class, else its icon on a chrome tile */
static unsigned char tileFor(unsigned int off)
{
    unsigned char t;
    if (!memcmp(fileHeader + 137, "VRND", 4) && (fileHeader[143] & 2)) {
        bput(bDesk, off, buf + 96, TILELEN);
        return TL_OWN;
    }
    t = XCALL(bTile, tile_class, unsigned char (*)(const unsigned char *))(fileHeader + 77);
    return t ? t : TL_ICON;
}

/* the pins' icons (their info blocks) into the desk bank; the tiles of
   the programs put aside (V84: from the paths they were started by, the
   switcher's notes, dock_note) */
void pins_icons(void)
{
    unsigned char i, t;
    unsigned char tt[TASK_MAX];
    char *p;
    XCALL(bLook3, ic3_file, FIC3)(2, 0xFF, 0);     /* (V152: the dock's classes forgotten) */
    t = pc_open();                                 /* (V1024) the entries hold? (1; 2 changed, 0 none) */
    for (i = 0; i < npins; ++i) {
        memset(pic, 0, 64);
        pic[0] = 0xBF;
        pin_get(i);
        strcpy(tmp, P.name);
        if (shell_is_cvt(tmp))
            tmp[strlen(tmp) - 4] = 0;
        if ((!pc_load() && ChDir(P.dir)) || !pinFile()) {
            /* a pin from before V71 (in /VERANDA) or V490 (in
               /VERANDA/APPS): its application moved, to /VERANDA/APPS
               or a category folder there: looked for by its name
               (V1024: not when its entry says it was not there) */
            if (pcHit)
                goto none;
            if (strncmp(P.dir, VR_SYSDIR, sizeof VR_SYSDIR - 1) || !XCALL(bPrg, app_find, RB)(0))
                goto none;
            strcpy(P.dir, appDir);
            pin_put(i);
            deskDirty = 1;
            if (!pinFile())
                goto none;
        }
        pc_save(1);
        pinTile[i] = tileFor(DT_AT + i * TILELEN);
        if (pinTile[i] == TL_OWN)
            pinTile[i] += i;
        XCALL(bLook3, ic3_file, FIC3)(2, i, P.name);
        if (0) {
    none:
            pinTile[i] = TL_ICON;
            pc_save(0);
        }
        pinEnd();
        icon_put(2, i, pic, 0);
#ifdef BENCHPINS
        strcpy(msg, tPin);
        strcat(msg, tmp);
        strcat(msg, pinTile[i] & TL_BUILT ? tBuilt : pinTile[i] & TL_OWN ? tOwn : tIcon);
        if (pcHit)
            strcat(msg, tK);
        LogText(msg);
#endif
    }
    pc_seal();
#ifdef BENCHPINS
    strcpy(msg, tPins);
    strcpy(msg + 11, tPins + 11 + t * 7);
    LogText(msg);
#endif
    if (testing && t == 1) {
        strcpy(msg, tKept);
        LogText(msg);
    }
    for (i = 0; i < TASK_MAX; ++i) {
        t = TL_BUILT + T_DOCUMENT;
        TaskCtl(TASK_INFO, i, buf);
        if (buf[TR_STATE] && buf[TR_NOTE] == '/') {
            strcpy(msg, (char *)buf + TR_NOTE);
            p = strrchr(msg, '/');
            strcpy(tmp, p + 1);
            p[p == msg] = 0;            /* (the top folder: "/") */
            if (ChDir(msg) == 0 && pinFile()) {
                icon_put(2, MAXPINS + i, pic, 0);
                strcat(tmp, tCvt);
                t = tileFor(DT_AT + (MAXPINS + i) * TILELEN);
                XCALL(bLook3, ic3_file, FIC3)(2, MAXPINS + i, tmp);
                tmp[strlen(tmp) - 4] = 0;
                if (t == TL_OWN)
                    t += MAXPINS + i;
            }
            pinEnd();
            if (testing) {
                strcpy(msg, tTile);
                strcat(msg, tmp);
                strcat(msg, t & TL_BUILT ? tBuilt : t & TL_OWN ? tOwn : tIcon);
                LogText(msg);
            }
        }
        tt[i] = t;
    }
    bput(bDesk, TT_AT, tt, TASK_MAX);
    ChDir((char *)curDirName);
}

/* (V198) a program's request that the desktop start another program
   while it waits aside: /VERANDA/.SYSTEM/START.REQ, one line, the
   program's folder and GEOS name ("/VERANDA/APPS/Veranda Update"),
   deleted before anything is started (so a program that cannot start is
   not tried again at every start of the desktop). Veranda Write's Tools >
   Get dictionaries writes one (and Veranda Update's own request,
   UPDATE.REQ), then puts itself aside. 1: the folder in str, the name in
   tmp; 0: none. (V1027: here, record 20, since prg.c's overlay 19 had
   no room: opened by its path, VR_DATAPATH, so that the CD there and back
   are only made when there is one) */
static const char tReq[] = "START.REQ";
static const char tReqP[] = VR_DATAPATH "START.REQ";
static unsigned char req(void);
unsigned char prg_req(unsigned char u)
{
    unsigned char n;
    strcpy(msg, tReqP);
    u = FOpen(msg, 'r');
    if (u < 2 || u > 9)
        return 0;
    n = dosStatus;
    FClose(u);
    if (n >= 20)                        /* (not there) */
        return 0;
    u = req();
    ChDir((char *)curDirName);          /* (the shell works in its window's folder) */
    return u;
}

static unsigned char req(void)
{
    unsigned char h, n;
    char *s;
    strcpy(msg, VR_DATADIR);
    if (ChDir(msg))
        return 0;
    strcpy(msg, tReq);
    h = FOpen(msg, 'r');
    if (h < 2 || h > 9)
        return 0;
    n = 0;
    if (dosStatus < 20)
        n = FRead(h, str, sizeof str - 1);
    FClose(h);
    if (!n)
        return 0;
    FDelete(msg);
    str[n] = 0;
    for (s = str; *s && *s != '\r' && *s != '\n'; ++s)
        ;
    *s = 0;
    s = strrchr(str, '/');
    if (str[0] != '/' || !s || !s[1])
        return 0;
    strcpy(tmp, s + 1);
    if (s == str)
        ++s;                            /* (a program in the top folder) */
    *s = 0;
    /* (V490) not there (a request naming /VERANDA/APPS, from before the
       category folders): looked for by its name */
    if ((ChDir(str) || FindFile(tmp)) && XCALL(bPrg, app_find, RB)(0))
        strcpy(str, appDir);
    if (testing) {
        strcpy(msg, "SHELL START.REQ ");
        strcat(msg, str);
        LogText(msg);
    }
    return 1;
}

/* (V1027) the items, and whether the trash holds anything (pinc.s's
   pc_trash: files.c's trash_full, its answer kept while the card does
   not change): win.c's win_all (here for overlay 10's room) */
unsigned char dock_all(void)
{
    unsigned char t;
    XCALL(bDock, dock_layout, FV)();
    t = pc_trash();
#ifdef BENCHPINS
    strcpy(msg, t ? tTFull : tTEmpty);   /* (gate pins) */
    LogText(msg);
#endif
    return t;
}
