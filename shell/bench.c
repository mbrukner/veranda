/* Veranda shell: the speed bench's steps (tools/speed_bench.sh, DECISIONS
   V560; V920: a file of its own, in main RAM: overlay 19, progs.c's, had
   no room left, and the bench shell's C stack is smaller to make room,
   shell/Makefile's DEFS). Without -DBENCH this file is empty.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "shell.h"

#ifdef BENCH
unsigned char shell_start(unsigned char opts, const char *doc, const char *dir);
unsigned char shell_startapp(const char *dir);
void shell_afterdesk(unsigned char r);
/*---------------------------------------------------------------- the speed bench */

/* (V560) the speed bench's shell (tools/speed_bench.sh, shell/Makefile
   DEFS=-DBENCH; not in a release): its steps, one at each start, counted
   in the resident core's last byte (the bench kernel sets it to 0):
   BenchApp started three times (it quits); after its first time a desk
   accessory that quits at once, twice, and window 0 showing three
   folders; then BenchSw (it asks to be put aside, twice, then quits),
   brought back each time; then the emulator ends. -DBENCHDRAW: twenty
   redraws of the windows after the first program, then the end (a
   profile: x16emu -memorystats) */
#define BSTEP (*(unsigned char *)0x9EFF)
void bmark(char c);
unsigned char shell_goto(unsigned char w, const char *p);
void shell_keep(void);
extern unsigned char wallMode;
extern char bpath[];

/* a path in main RAM (this overlay's texts are in its bank, which the
   kernel and the other overlays do not see) */
static char *bp(const char *t)
{
    strcpy(bpath, t);
    return bpath;
}

#ifdef BENCHLAUNCH
/* (V920) BENCHDEFS=-DBENCHLAUNCH=<n>: after the first start, program n
   started (its folder, its name) as a double click starts it, marked "@S"
   first; the kernel marks "@L" at its start and "@I" at the main loop's
   first pass after it (its own start done); the emulator then runs on
   until the bench's time is up. -DBENCHEND (a profile's base, with
   -memorystats): the emulator ends at the first start's end */
static const char *const lDir[] = { "/VERANDA/APPS/Office", "/VERANDA/APPS/Office", "/VERANDA/APPS/Office",
                                    "/VERANDA/APPS/Graphics", "/VERANDA/APPS/Graphics", "/VERANDA/APPS/Music and Video",
                                    "/VERANDA/APPS/Internet", "/VERANDA/APPS" };
static const char *const lName[] = { "Veranda Edit", "Veranda Write", "Veranda Calc", "Paint", "Colour Paint",
                                     "Veranda Composer", "Veranda Gemini", "Preferences" };
#endif

void bench(void)
{
    unsigned char s = BSTEP++;
#if defined(BENCHEND) && !defined(BENCHLAUNCH)
    LogText("BENCH DONE");
    ((void (*)(void))0xFFFF)();
#endif
#ifdef BENCHLAUNCH
    if (s == 0) {
        LogText("BENCH DONE");
        strcpy(tmp, lName[BENCHLAUNCH]);
        mouseSource = 0;
        bmark('S');
        shell_startapp(bp(lDir[BENCHLAUNCH]));
    }
    s = 9;
#endif
#ifdef BENCHSTARTS
    /* (V570) a profile (tests/speed_prof.py): BenchApp BENCHSTARTS times,
       the desktop started after each, then the end */
    if (s < BENCHSTARTS) {
        strcpy(tmp, "BenchApp");
        mouseSource = 0;
        shell_startapp(bp("/"));
    }
    s = 9;
#endif
#ifdef BENCHPINS
    /* (V1026) gate pins (tools/gate_pins.sh): PinApp after each start
       (tests/pins_app.c: its step, BSTEP), PinSw instead after start 5
       (put aside onto the card), brought back after start 6 (it quits);
       the end at start BENCHPINS */
    if (s == 6)
        s = 5;                          /* (brought back, below) */
    else {
        if (s < BENCHPINS) {
            strcpy(tmp, s == 5 ? "PinSw" : "PinApp");
            mouseSource = 0;
            shell_startapp(bp("/"));
        }
        s = 9;
    }
#endif
#ifdef BENCHDRAW
    if (s == 1) {
        for (s = 0; s < 20; ++s)
            XCALL(bWin, win_all, FV)();
        s = 9;
    }
#endif
    if (s == 1) {
        bmark('1');
        for (s = '2'; s < '4'; ++s) {   /* (twice: V562's daFail is set by the first) */
            strcpy(tmp, "BenchDa");
            ChDir(bp("/"));
            shell_afterdesk(shell_start(ST_DA_ROOM, 0, bpath));
            ChDir((char *)curDirName);
            bmark(s);
        }
        shell_goto(0, bp("/VERANDA/APPS"));
        bmark('4');
        shell_goto(0, bp("/VERANDA/APPS/Internet"));
        bmark('5');
        shell_goto(0, bp("/DOCUMENTS"));
        bmark('6');
        s = 1;
    }
    if (s < 4) {
        strcpy(tmp, s < 3 ? "BenchApp" : "BenchSw");
        mouseSource = 0;
        shell_startapp(bp("/"));
    } else if (s < 6) {
        shell_keep();
        if (wallMode == W_PICTURE)      /* (main.c's lend) */
            XCALL(bWall, wall_drop, FV)();
        for (s = 0; s < TASK_MAX; ++s)  /* (it returns only when there is no such task) */
            TaskCtl(TASK_RESUME, s, 0);
    }
    LogText("BENCH DONE");
    ((void (*)(void))0xFFFF)();         /* (the emulator ends) */
}
#endif
