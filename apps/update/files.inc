/* Veranda Update: the card's files (DECISIONS V130, V280), included by
   swap.c (overlay 3) and undo.c (overlay 5): each overlay has its own copy
   of these functions (an overlay cannot call into another one with its
   own strings), the folder and the name the calls work in (pa, pn) in
   main RAM, where the kernel reads them (main.c's). The includer sets the
   code, rodata and bss segments; undo.c names exists_o ... its own.

   The paths are from the card's top without the first "/"
   ("VERANDA/APPS/Paint.cvt"). The file calls change to the file's folder
   (pa) and take its name (pn); a string of an overlay handed to the
   kernel goes through K() (main.c).

   MIT licence (see LICENSE). */
extern char pa[72], pn[64];             /* the folder a file call works in, the file's name there (main.c's, main RAM) */
extern char oldb[16];                   /* the backup's folder (the build replaced; main.c's, main RAM) */
static char pb[96], po[96], ps[96];     /* paths: scratch, a backup's, a source's (OLD/<15>/<a name of 55>: 91) */
static char p[64];                      /* the step's path (UNDO.LST's line) */
static char lt;                         /*   its kind: 'R' replaced, 'N' new */
static unsigned char sys_touched;
static char sw[40];                     /* SWAP.ON's text */

/* the system's files, in the order their renames go (V280: the loader
   first, so a cut leaves the new loader to find VERANDA.SYS older and
   say so; Undo: a restart after them) */
static const char *const sysfiles[] = {
    "VERANDA/AUTOBOOT.X16", "VERANDA/VERANDA.PRG", "VERANDA/VERANDA.SYS", "VERANDA/RBOOT", "VERANDA/SHELL.cvt"
};
#define NSYS 5
#define UP_SELF "VERANDA/APPS/Veranda Update.cvt"
#define MAN     "VERANDA/UPDATE.LST"
/* the card's file calls (exists_o, del_o, mkdirs_o, fcheck_o, cpv, cpto,
   mv, fput): the SDK's src/net/vrcard.inc since V481 (this file's first
   part until then, now shared with Veranda Shop) */
#include "vrcard.inc"
/*---------------------------------------------------------------- texts, lists, folders */
/* (an error: the job ends, the window says why) */
static void __fastcall__ stop(const char *why)
{
    job = J_NONE;
    ui_all();
    say(why);
}
/* a text file into the RAM bank TXTBANK (8000 bytes at most): its
   length; (V289) 0 for a longer one (not read cut short) */
static unsigned int __fastcall__ bload(const char *p)
{
    unsigned char h;
    unsigned int n, at = 0;
    const char *nm = cd_of(p);
    if (ChDir(pa))
        return 0;
    h = FOpen((char *)nm, 'r');
    if (!h_ok(h))
        return 0;
    while (at < 8000 && (n = FRead(h, iobuf, at + sizeof iobuf > 8000 ? 8000 - at : sizeof iobuf)) != 0) {
        BankCopy(iobuf, BANKMEM + at, n, 0, TXTBANK);
        at += n;
    }
    if (at == 8000 && FRead(h, iobuf, 1))
        at = 0;
    FClose(h);
    return at;
}

/* the line at *at of the text in the bank (len bytes) into line: 0 at the end */
static unsigned char __fastcall__ bline(unsigned int *at, unsigned int len)
{
    unsigned int k;
    unsigned char i;
    if (*at >= len)
        return 0;
    k = len - *at;
    if (k > 100)
        k = 100;
    BankCopy(BANKMEM + *at, iobuf, k, TXTBANK, 0);
    for (i = 0; i < k && iobuf[i] != '\n'; ++i)
        line[i] = iobuf[i];
    line[i] = 0;
    if (i && line[i - 1] == '\r')
        line[i - 1] = 0;
    *at += i + 1;
    return 1;
}

/* the backup of p in OLD/<b> into po */
static void __fastcall__ old_path(const char *b, const char *p)
{
    strcpy(po, SYS_OLD);
    strcat(po, b);
    strcat(po, "/");
    strcat(po, base_(p));
}

/* OLD/<b>/<name> into pb */
static void __fastcall__ old_file(const char *b, const char *name)
{
    strcpy(pb, SYS_OLD);
    strcat(pb, b);
    strcat(pb, "/");
    strcat(pb, name);
}

#ifndef FILES_UNDO
static unsigned char __fastcall__ find(const char *p)
{
    unsigned char i;
    for (i = 0; i < nents; ++i) {
        ent_get(i);
        if (!strcmp(E.path, p))
            return i;
    }
    return 0xFF;
}
#endif

static unsigned char __fastcall__ is_sys(const char *p)
{
    unsigned char i;
    for (i = 0; i < NSYS; ++i)
        if (!strcmp(p, sysfiles[i]))
            return 1;
    return 0;
}

/* (V280) the pass a path's step goes in: 0 the applications and the rest,
   1 the system set, 2 Veranda Update itself, 3 the list */
static unsigned char __fastcall__ cls(const char *p)
{
    return is_sys(p) ? 1 : !strcmp(p, UP_SELF) ? 2 : !strcmp(p, MAN) ? 3 : 0;
}

/* the first line of file p into oldb ("" none) */
static void __fastcall__ fline(const char *p)
{
    unsigned int at = 0, n = bload(p);
    oldb[0] = 0;
    if (n && bline(&at, n) && strlen(line) < sizeof oldb)
        strcpy(oldb, line);
}

/* (V283) the folder name in parent emptied, every file in it whatever its
   name (a long one, a UP.TMP or AS.TMP left by a cut), and removed: a few
   names at a time into the text bank (TXTBANK: no list is read then),
   no listing open while deleting */
static void __fastcall__ wipe(const char *parent, const char *name)
{
    unsigned char k, n, i;
    for (k = 0; k < 40; ++k) {
        n = 0;
        if (ChDir(K(parent)) || ChDir(K(name)) || DirOpen(K("*")))
            return;
        while (!DirNext(iobuf))
            if (iobuf[0] == 'F' && n < 8)
                BankCopy(iobuf + 3, BANKMEM + (unsigned int)n++ * 128, 125, 0, TXTBANK);
        for (i = 0; i < n; ++i) {
            BankCopy(BANKMEM + (unsigned int)i * 128, line, 125, TXTBANK, 0);
            line[124] = 0;
            FDelete(line);
        }
        if (n < 8)
            break;
    }
    ChDir(K(parent));
    RmDir(K(name));
}

/* a backup folder (OLD/<b>) emptied and removed */
static void __fastcall__ old_clear(const char *b)
{
    wipe(OLD_DIR, b);
}

/* UPD emptied and removed */
static void upd_clear(void)
{
    wipe(VR_DATADIR, "UPD");
}

/* (V280) a step's line ("R path", "N path") into p and lt: 0 if not one */
static unsigned char uline(void)
{
    if ((line[0] != 'R' && line[0] != 'N') || line[1] != ' ')
        return 0;
    lt = line[0];
    strncpy(p, line + 2, sizeof p - 1);
    p[sizeof p - 1] = 0;
    return 1;
}

/* (V280) SWAP.ON: the backup's folder, then the phase (apps, system, done) */
static unsigned char __fastcall__ phase(const char *ph)
{
    strcpy(sw, oldb);
    strcat(sw, "\n");
    strcat(sw, ph);
    strcat(sw, "\n");
    return fput(SYS_UPD "SWAP.ON", sw);
}
