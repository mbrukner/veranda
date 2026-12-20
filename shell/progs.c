/* Veranda shell: the Veranda menu's Programs and recent items, the Apps
   window's search in the category folders
   (overlay 19, a record of its own: DECISIONS V510-V513).

   Programs (V510): the menu's eight category lists are built when one
   opens, from a list of each folder's programs kept in this overlay's
   bank: a folder is read (its listing alone, no file opened) the first
   time its list opens after the shell started, and again after the
   shell changed files (shell_reload clears pmOk). A list opens in main
   RAM's pmPool (the kernel reads menus below $A000): its table, then its
   texts.

   Recent items (V511): the last RECN programs started and documents
   opened, in /VERANDA/.SYSTEM/RECENT.LST (text: "VRECENT 1", then a line
   an item, 'P' or 'D' and its whole path), read the first time they are
   needed after the shell started, written only when they change (before
   the program starts).

   The search (V512): in /VERANDA/APPS the names holding the text in its
   category folders too, as entries "Internet/Veranda Web.cvt" (a path
   below the window's folder: CMDR-DOS opens them so, their icons read as
   the others').

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrpath.h>
#include "shell.h"
#pragma code-name ("OVERLAY19")
#pragma rodata-name ("OVL19RO")
#pragma bss-name ("OVL19BSS")

/* (main.c) */
unsigned char shell_start(unsigned char opts, const char *doc, const char *dir);
unsigned char shell_startapp(const char *dir);
void shell_afterdesk(unsigned char r);
void shell_pick(unsigned char i);
extern unsigned char progMenu[];

#define NCAT    8
#define CACHE   640                             /* the folders' programs' names (the package's: ~510) */
#define PM_MAX  14                              /* a list's items */
#define SHOWN   28                              /* a text's characters at most */
#define RECN    5                               /* recent programs, documents */
#define RECL    (PATHMAX + NAMELEN + 2)         /* a recent item's path */
#define K_PROG  NCAT                            /* pmKind: 0-7 a category, the recent programs, */
#define K_DOC   (NCAT + 1)                      /* the recent documents */
#define NONE    0xFF

struct mi { const char *t; unsigned char type; void *f; };
struct mt { unsigned char top, bot; unsigned int l, r; unsigned char flags; struct mi it[PM_MAX]; };
#define PT ((struct mt *)pmPool)
#define PM_TXT  sizeof(struct mt)               /* the texts in pmPool from here */

static char cache[CACHE];
static unsigned int used, at[NCAT], ref[PM_MAX];
static unsigned char pmKind, pmN, i_, k_;
static unsigned int sp;
static char rec[2 * RECN][RECL];               /* the programs', then the documents' */
static unsigned char nrec[2];

/* item i of recent list k */
static char *R(unsigned char k, unsigned char i)
{
    return rec[k ? RECN + i : i];
}
static const char tRecent[] = "RECENT.LST";
static const char tMagic[] = "VRECENT 1\n";
static const char tGone[] = "It is gone: taken off the list.";

static void warnT(const char *t)
{
    strcpy(msg, t);
    shell_warn(msg);
}

static void logT(const char *t, const char *s)
{
    strcpy(msg, t);
    strcat(msg, s);
    LogText(msg);
}

static char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* a against b, case aside: <0, 0, >0 */
static signed char cmpi(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b))
        ++a, ++b;
    return lower(*a) - lower(*b);
}

/*---------------------------------------------------------------- the lists */

/* menu table t's width from its texts' (mouse.c's mwidth: the UI font, a
   key 24 pixels) */
static void size(struct mt *t, unsigned char n)
{
    unsigned int w, wmax = 0;
    const char *s;
    unsigned char c;
    UseFont(FONT_UI);
    while (n--) {
        for (w = 0, s = t->it[n].t; (c = *s++) != 0; )
            w += c == 9 ? 24 : c == 0x1F ? 0 : GetCharWidth(c);
        if (w > wmax)
            wmax = w;
    }
    UseSystemFont();
    t->r = wmax + 8;
}

/* an item, text, into pmPool (r: its name's) */
static void add(const char *text, unsigned int r)
{
    unsigned char l = strlen(text);
    struct mi *it = &PT->it[pmN];
    if (pmN >= PM_MAX)
        return;
    if (l > SHOWN)
        l = SHOWN;
    if (sp + l + 1 > PM_POOL)
        return;
    it->t = (char *)pmPool + sp;
    memcpy(pmPool + sp, text, l);
    sp += l;
    pmPool[sp++] = 0;
    it->type = MENU_ACTION;
    it->f = (void *)shell_pick;
    ref[pmN++] = r;
}

/* the emulator's cycle counter (mouse.c's): the gates alone (V101) */
static unsigned long cycles(void)
{
    static unsigned long c;
    unsigned char *q = (unsigned char *)&c;
    if (!testing)
        return 0;
    q[0] = *(volatile unsigned char *)0x9FB8;
    q[1] = *(volatile unsigned char *)0x9FB9;
    q[2] = *(volatile unsigned char *)0x9FBA;
    q[3] = *(volatile unsigned char *)0x9FBB;
    return c;
}

/* (V510) category c's programs read: the folder's listing, its ".cvt"
   files' names without it, in the order of their names, to the end of
   cache */
static void readCat(unsigned char c)
{
    static char *n, *q;
    static unsigned char l;
    unsigned long t0 = cycles();
    at[c] = used;
    XCALL(bPrg, app_dir, RB)(c + 1);
    strcpy(msg, "*");
    if (ChDir(appDir) == 0 && DirOpen(msg) == 0)
        while (DirNext(buf) == 0) {
            n = (char *)buf + 3;
            l = strlen(n) - 4;
            if (buf[0] != 'F' || n[0] == '.' || !shell_is_cvt(n) || used + l + 2 > CACHE)
                continue;
            n[l] = 0;
            for (q = cache + at[c]; q < cache + used && cmpi(q, n) < 0; q += strlen(q) + 1)
                ;
            memmove(q + l + 1, q, cache + used - q);
            strcpy(q, n);
            used += l + 1;
        }
    cache[used++] = 0;
    pmOk |= 1 << c;
    ChDir((char *)curDirName);
    if (testing) {
        t0 = (cycles() - t0) / 8000;
        strcpy(str, appDir);
        strcat(str, " MS ");
        num(t0, str + strlen(str));
        logT("SHELL PROGRAMS READ ", str);
    }
}

/*---------------------------------------------------------------- recent items */

/* (V920) rec_note's: recLoad leaves the card in the file's folder (it
   changes folder after it anyway: a ChDir fewer a program's start) */
static unsigned char recStay;

/* RECENT.LST read, once a start of the shell (V511): a line that is not
   an item (another version's file, a path too long) is left out */
static void recLoad(void)
{
    static unsigned char h, k, l, t;
    static unsigned int n, i;
    if (pmRec)
        return;
    pmRec = 1;
    nrec[0] = nrec[1] = 0;
    vr_cd(VR_DATA);
    strcpy(msg, tRecent);
    h = FOpen(msg, 'r');
    if (h < 2 || h > 9)
        goto out;
    k = NONE;                           /* (the first line: the version) */
    l = 0;
    while ((n = FRead(h, buf, 256)) != 0) {
        for (i = 0; i < n; ++i) {
            if (buf[i] == '\r')         /* (a file written on a PC) */
                continue;
            if (buf[i] != '\n') {
                if (l < RECL + 1)       /* (msg: the line) */
                    msg[l++] = buf[i];
                continue;
            }
            msg[l] = 0;
            t = msg[0] == 'D';
            if (k == NONE)
                k = l + 1 == sizeof tMagic - 1 && !memcmp(msg, tMagic, l) ? 0 : 1;
            else if (!k && l < RECL && msg[1] == '/' && (t || msg[0] == 'P') && nrec[t] < RECN
                     && strrchr(msg, '/')[1])
                strcpy(R(t, nrec[t]++), msg + 1);
            l = 0;
        }
        if (n < 256 || dosStatus >= 20)
            break;
    }
    FClose(h);
out:
    if (!recStay)
        ChDir((char *)curDirName);
}

/* the file written again (the lists' lines, buf) */
static void recSave(void)
{
    unsigned char h, e;
    vr_cd(VR_DATA);
    strcpy(msg, tRecent);
    h = FOpen(msg, 'w');
    if (h < 2 || h > 9)
        return;
    strcpy((char *)buf, tMagic);
    e = FWrite(h, buf, sizeof tMagic - 1);
    for (k_ = 0; k_ < 2 && !e; ++k_)
        for (i_ = 0; i_ < nrec[k_] && !e; ++i_) {
            buf[0] = k_ ? 'D' : 'P';
            strcpy((char *)buf + 1, R(k_, i_));
            strcat((char *)buf, "\n");
            e = FWrite(h, buf, strlen((char *)buf));
        }
    FClose(h);
    if (testing)
        LogText(e ? "SHELL RECENT NOT SAVED" : "SHELL RECENT SAVED");
}

/* path dir + "/" + name first in list k: 1 if the list changed */
static unsigned char recPut(unsigned char k, const char *dir, const char *name)
{
    static char p[RECL];
    static unsigned char i, n;
    n = nrec[k];
    if (strlen(dir) + strlen(name) + 2 > RECL)
        return 0;
    strcpy(p, dir);
    if (p[1])
        strcat(p, "/");
    strcat(p, name);
    for (i = 0; i < n && cmpi(R(k, i), p); ++i)
        ;
    if (i == 0 && n)
        return 0;                       /* (first already) */
    if (i == n) {
        if (n < RECN)
            ++nrec[k];
        else
            --i;                        /* (the oldest goes) */
    }
    memmove(R(k, 1), R(k, 0), i * RECL);
    strcpy(R(k, 0), p);
    return 1;
}

/* (main.c's shell_start, shell_startapp: a program about to start) the
   program tmp in folder dir kept as the most recent; with doc the
   document E (in curDirName) too; the file written if they changed; dir
   current again */
void rec_note(const char *dir, unsigned char doc)
{
    unsigned char ch;
    if (doc && !strcmp((char *)curDirName, VR_HELPDIR))
        return;                         /* (Veranda > Help's manual: not the user's document) */
    recStay = 1;
    recLoad();
    recStay = 0;
    ch = recPut(0, dir, tmp);
    if (doc)
        ch |= recPut(1, (char *)curDirName, E.name);
    if (ch)
        recSave();
    ChDir((void *)dir);
}

/*---------------------------------------------------------------- starting */

/* the program tmp (a GEOS name) in folder dir (main RAM), as a double
   click on it starts it: a desk accessory over the shell, an application,
   a GEOS document with its program (shell_go); 0 if it is not there */
static unsigned char run(const char *dir)
{
    unsigned char r;
    shell_keep();                       /* (before the folder changes: desk()'s order) */
    if (ChDir((void *)dir) || FindFile(tmp)) {
        ChDir((char *)curDirName);
        return 0;
    }
    r = dirEntryBuf[OFF_GFILE_TYPE];
    if (r == DESK_ACC) {
        r = shell_start(ST_DA_ROOM, 0, dir);
        ChDir((char *)curDirName);
        shell_afterdesk(r);
    } else if (r == APPLICATION) {
        mouseSource = 0;                /* (the player is overwritten by the load) */
        r = shell_startapp(dir);
        strcpy(str, "Cannot start it:");
        shell_err(str, r);
    } else {
        ChDir((char *)curDirName);
        strcat(tmp, ".cvt");
        if (dir != str)
            strcpy(str, dir);
        shell_go(str, tmp, 1);
    }
    return 1;
}

/* a document (tmp in folder str) opened as a double click on it in its
   folder; 0 if it is not there */
static unsigned char doc(void)
{
    unsigned char h;
    if (ChDir(str)) {
        ChDir((char *)curDirName);
        return 0;
    }
    h = FOpen(tmp, 'r');
    ChDir((char *)curDirName);
    if (h < 2 || h > 9)
        return 0;
    FClose(h);
    shell_go(str, tmp, 1);
    return 1;
}

/* (the lists' items' action: main.c's shell_pick, the menu closed) item
   i of the list shown last */
void pm_pick(unsigned char i)
{
    static const char *n, *s;
    static unsigned char k;
    if (i >= pmN || ref[i] == 0xFFFF)
        return;
    if (pmKind < NCAT) {
        strcpy(tmp, cache + ref[i]);
        XCALL(bPrg, app_dir, RB)(pmKind + 1);
        if (testing)
            logT("SHELL PROGRAMS START ", tmp);
        if (!run(appDir)) {
            pmOk = 0;                   /* (the folder changed) */
            warnT(tGone);
        }
        return;
    }
    k = pmKind == K_DOC;
    n = R(k, ref[i]);
    s = strrchr(n, '/');                /* (its folder into str, its name into tmp) */
    strcpy(tmp, s + 1);
    memcpy(str, n, s - n);
    str[s == n ? 1 : s - n] = 0;
    if (testing)
        logT("SHELL RECENT OPEN ", n);
    if (k ? doc() : run(str))
        return;
    if (testing)
        LogText("SHELL RECENT GONE");
    i = ref[i];
    memmove(R(k, i), R(k, i + 1), (--nrec[k] - i) * RECL);
    recSave();
    warnT(tGone);
}

/* (V510) Programs > Veranda Update: in APPS (app_find: else in a folder) */
void pm_update(void)
{
    strcpy(tmp, "Veranda Update");
    if (!XCALL(bPrg, app_find, RB)(0) || !run(appDir))
        warnT(tGone);
}

/* (main.c's dyn: a DYN_SUB_MENU item, menuNumber its menu's level) the
   list item i opens: Veranda's 1 Programs (progMenu: 2), 2 the recent
   programs, 3 the recent documents; Programs' 0-7 a category's (pmPool:
   1); 0 none */
unsigned char pm_dyn(unsigned char i)
{
    static const char *c;
    static unsigned char k;
    if (menuNumber == 1 && i == 1) {
        size((struct mt *)progMenu, progMenu[6] & 31);
        return 2;
    }
    pmN = 0;
    sp = PM_TXT;
    if (menuNumber == 1) {
        k = i == 3;
        pmKind = K_PROG + k;
        recLoad();
        for (i = 0; i < nrec[k]; ++i) {
            strcpy(str, strrchr(R(k, i), '/') + 1);
            if (shell_is_cvt(str))
                str[strlen(str) - 4] = 0;
            add(str, i);
        }
        c = k ? "No documents yet" : "No programs yet";
    } else {
        if (i >= NCAT)
            return 0;
        if (!pmOk)
            used = 0;                   /* (V510: the shell changed files, or it started) */
        if (!(pmOk & 1 << i)) {
            if (used + 64 > CACHE)      /* (full: the others read again when they open) */
                used = pmOk = 0;
            readCat(i);
        }
        pmKind = i;
        for (c = cache + at[i]; *c; c += strlen(c) + 1)
            add(c, c - cache);
        c = "No programs";
    }
    if (!pmN)
        add(c, 0xFFFF);
    PT->flags = VERTICAL | pmN;
    size(PT, pmN);
    if (testing) {
        num(pmN, str);
        logT("SHELL MENU LIST ", str);
        for (i = 0; i < pmN; ++i)
            LogText(PT->it[i].t);
    }
    return 1;
}

/*---------------------------------------------------------------- the search (V512) */

/* does n hold f (case aside)? */
static unsigned char holds(const char *n, const char *f)
{
    unsigned char i;
    for (; *n; ++n) {
        for (i = 0; f[i] && lower(n[i]) == lower(f[i]); ++i)
            ;
        if (!f[i])
            return 1;
    }
    return 0;
}

/* (dir.c's dir_read, window w's listing read: p->n entries) a search in
   /VERANDA/APPS: the files of its category folders whose names hold it,
   as entries "<folder>/<name>"; p->first on its entries (dir.c's) */
void dir_more(unsigned char w)
{
    static struct win *p;
    static unsigned char c, l, first, n;
    static const char *cat;
    p = &wins[w];
    n = p->n;
    if (!p->find[0] || strcmp(p->path, VR_APPSDIR))
        goto out;
    for (c = 1; c <= NCAT; ++c) {
        XCALL(bPrg, app_dir, RB)(c);
        cat = appDir + sizeof VR_APPSDIR;
        l = strlen(cat);
        strcpy(msg, "=L");
        if (ChDir(appDir) || DirOpen(msg))
            continue;
        first = 1;
        while (DirNext(buf) == 0) {
            buf[125] = 0;
            if (first || n >= MAXE || !strchr((char *)buf + 3, '"')) {
                first = 0;
                continue;
            }
            if (!XCALL(bDir, dir_line, unsigned char (*)(char *))((char *)buf + 3) || E.type != 'F'
                || !holds(E.name, p->find) || l + strlen(E.name) + 1 > NAMELEN)
                continue;
            memmove(E.name + l + 1, E.name, strlen(E.name) + 1);
            memcpy(E.name, cat, l);
            E.name[l] = '/';
            ent_put(w, n++);
            ++p->nfiles;
            p->used += E.size;
        }
    }
    ChDir(p->path);
    p->n = n;
out:
    if (p->first >= n)
        p->first = 0;
}

/* (dir.c's, for overlay 3's room) the gates: window w's status line */
void dir_log(unsigned char w)
{
    strcpy(msg, "SHELL STATUS ");
    num(w, msg + 13);
    strcat(msg, " ");
    strcat(msg, wins[w].path);
    strcat(msg, ": ");
    XCALL(bDir, dir_status, void (*)(unsigned char, char *))(w, msg + strlen(msg));
    LogText(msg);
}

/* E.name "<folder>/<name>" (a search's): its folder (in window w's) into
   str, its name into tmp; 0 too long */
static unsigned char found(unsigned char w)
{
    static const char *s;
    static unsigned char l, f;
    s = strchr(E.name, '/');
    l = strlen(wins[w].path);
    f = s - E.name;
    if (l + f + 2 > PATHMAX)
        return 0;
    strcpy(str, wins[w].path);
    if (l > 1)
        str[l++] = '/';
    memcpy(str + l, E.name, f);
    str[l + f] = 0;
    strcpy(tmp, s + 1);
    return 1;
}

/* (main.c's shell_open) a search's entry E of window w opened: from its
   folder, as a double click there */
void pm_found(unsigned char w)
{
    if (!found(w))
        return;
    if (testing)
        logT("SHELL FOUND OPEN ", E.name);
    if (shell_is_cvt(tmp)) {
        tmp[strlen(tmp) - 4] = 0;
        if (run(str))
            return;
    } else if (doc())
        return;
    warnT(tGone);
}

/* (pins.c's pin_add) P, pinned from a search's entry E: its folder's */
void pm_pin(void)
{
    if (strchr(P.name, '/') && found(front) && strlen(str) < PINDIR) {
        strcpy(P.dir, str);
        strcpy(P.name, tmp);
    }
}

/* (V612, V614, V615: the dock's, after dock_init, with its summary in
   buf; here for the room, overlays 1 and 10 are full) a program aside
   that could not come back from the card (it stays there), one closed for
   the desktop's memory, the ones on the card before Veranda started */
void dock_lost(void)
{
    unsigned char e = buf[TS_ERR];
    if (e >= TASK_STAYS) {              /* (TASK_STAYS .. TASK_OLD: the last errors) */
        strcpy(msg, (char *)buf + TS_NAME);
        strcat(msg, e == TASK_STAYS ? " could not come back." : " was closed for memory.");
        shell_warn(e == TASK_OLD ? "Programs put aside earlier were closed." : msg);
    }
}
