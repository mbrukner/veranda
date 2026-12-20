/* Veranda Shop: what takes time, a step a pass of the main loop
   (overlay 1, appBank; DECISIONS V483, V484).

   The card    each file of each program compared with the catalogue (the
               SDK's vrcard.inc, swap.c: its size, then its CRC-32 read
               whole): there, the same or changed; a doc-sample (an
               example in /DOCUMENTS) only looked for. When a program's
               last file has been looked at, its state: not installed, partly
               installed (its program's file missing, others there),
               installed, or an update (a file changed or missing).
   The list    SHOP.LST fetched (Veranda Update's source: the release's
               asset, or the PC's) to SHOPDL/NEW.LST, read and checked
               (cat.c), kept as /VERANDA/.SYSTEM/SHOP.LST, and the card
               looked at again; a list the same as the one shown is not
               read again. When it does not come: offline, the list kept.
   Install     each file of the program the card lacks or has another of
               (an update: not a doc-sample the user may have deleted)
               fetched to SHOPDL/DL.TMP, its CRC-32 computed as it comes,
               its size and CRC-32 checked, then named after its asset
               (a file fetched whole before, by a cut-short install, is
               kept and not fetched again). A dropped connection, Esc, a
               404, a wrong size or CRC-32 stop it: only SHOPDL has
               files. When every file is there: swap.c moves them into
               place.
   A picture   (V502) a program's picture for its page, when the page
               opens and nothing else runs: its asset fetched into the
               bank sbank, its size and CRC-32 checked; not a job (the
               keys and buttons stay), stopped by anything that fetches
               or looks at the card.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrser.h>
#include <vrnet.h>
#include "shop.h"

#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")      /* (a string the kernel reads goes through K(): main RAM) */

unsigned char job, scanned, online, cur, wprog, slept;
char offwhy[48];
unsigned long tfetch, tdone, dl_el;
unsigned char ifetch, nfetch;
char dl_spd[28];
static unsigned int dl_t, tui;
#ifdef WIZFI360
static unsigned int start_oe, start_lost;
#endif
static unsigned char fh, lastkb, toolong, sto, upd;
static unsigned long dlgot;
static unsigned char p_main, p_other, p_nchg;    /* (the scan of a program: its file missing; others there; to fetch) */
static unsigned long p_tchg;
static char ps[72];
#pragma bss-name ("OVL1BSS")
static unsigned int sgot, ssz;          /* (V502) the picture's bytes come, its size */
static unsigned long scrc;
char hurl[URLMAX];                      /* (overlay 1's: only vrhttp.c and this read it, overlay 1 mapped) */
#pragma bss-name ("BSS")

static const char nowrite[] = "The card could not be written (/VERANDA/.SYSTEM/SHOPDL).";

static unsigned char __fastcall__ h_ok(unsigned char h)
{
    return h >= 2 && h <= 9 && dosStatus < 20;
}

static const char *__fastcall__ base_(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

/* why a request failed (vrhttp's H_ codes), in words */
static const char *const whys[] = {
    "", "", "no network card (TexElec's, at $9FE0) was found",
    "the Wi-Fi modem does not answer", "the connection could not be made",
    "the connection dropped", "nothing came for 30 seconds", "the file is not there (404)",
    "the server said no", "too many redirects", "an address Veranda Shop cannot follow",
    "the card could not be written", "stopped", "the reply was not HTTP"
};

const char *__fastcall__ http_why(unsigned char e)
{
#ifdef WIZFI360
    /* Small requests fit in the transmit ring during NET_DIAL. In
       that case vrhttp is already waiting for headers if SSL fails. */
    if (e == H_EDROP || e == H_ECONN) {
        if (hnet == NET_ERR)
            return hredir ? "WizFi rejected redirect or send" : "WizFi rejected connect or send";
        if (hnet == NET_ETIMEOUT) return "WizFi command timed out";
        if (hnet == NET_EIO) {
            if (ser_oe != start_oe) return "UART overrun";
            if (ser_lost != start_lost) return "serial receive buffer full";
            return "WizFi link or framing lost";
        }
        if (e == H_EDROP) return "incomplete HTTP response";
    }
#endif
    if (e == H_ECONN && NET_ISTLS(hnet))
        return "the modem refused the secure connection (TLS)";     /* (V890: Veranda Zimodem 1.1's TLS ERROR) */
    return e < sizeof whys / sizeof whys[0] ? whys[e] : "?";
}

#ifdef WIZFI360
static void shop_get(void)
{
    start_oe = ser_oe;
    start_lost = ser_lost;
    http_get();
}
#else
#define shop_get http_get               /* (no bytes: overlay 1 is full in the test build) */
#endif

/*---------------------------------------------------------------- the sinks */
static unsigned char __fastcall__ sink_file(const unsigned char *b, unsigned int n)
{
    return fh && !FWrite(fh, (void *)b, n);
}

unsigned char __fastcall__ sink_dl(const unsigned char *b, unsigned int n)
{
    if (dlgot + n > F.size) {
        toolong = 1;
        return 0;
    }
    if (!fh || FWrite(fh, (void *)b, n))
        return 0;
    crc_add(b, n);
    dlgot += n;
    tdone += n;
    return 1;
}

/* (V502) the picture's bytes into its bank */
static unsigned char __fastcall__ sink_shot(const unsigned char *b, unsigned int n)
{
    if (sgot + n > ssz)
        return 0;
    BankCopy((void *)b, BANKMEM + sgot, n, 0, sbank);
    crc_add(b, n);
    sgot += n;
    return 1;
}

static unsigned char close_fh(void)
{
    unsigned char e = 0;
    if (fh)
        e = FClose(fh);
    fh = 0;
    return e;
}

/*---------------------------------------------------------------- the addresses */
/* name's address: the catalogue (list 1) or a file of program P */
static void __fastcall__ url_of(const char *name, unsigned char list)
{
    if (!list && P.base != 0xFFFF) {
        strcpy(hurl, txt_get(P.base, 0));       /* (a program of its own release: V485) */
    } else if (C.src == SRC_PC) {
        strcpy(hurl, "http://");
        strcat(hurl, C.pc);
        strcat(hurl, "/");
    } else {
        strcpy(hurl, "https://");
        strcat(hurl, C.gh);
        strcat(hurl, "/");
        strcat(hurl, C.repo);
        if (list || !ltag[0])
            strcat(hurl, C.test ? "/releases/download/test/" : "/releases/latest/download/");
        else {
            strcat(hurl, "/releases/download/");
            strcat(hurl, ltag);
            strcat(hurl, "/");
        }
    }
    strcat(hurl, name);
}

/*---------------------------------------------------------------- a program's picture (V502) */
/* the one coming stopped (fetched again when its page is shown) */
static void shot_stop(void)
{
    if (shot_st == SH_RUN) {
        http_cancel();
        shot_st = SH_NONE;
        shot_of = 0xFF;
    }
}

/* the page's program's picture: fetched when it has one and it is not
   in sbank yet */
static void shot_want(void)
{
    vstop();
    shot_of = sel;
    shot_st = SH_NONE;
    prog_get(sel);
    if (!(ssz = P.ssize))
        return;
    scrc = P.scrc;
    shot_st = SH_RUN;
    sgot = 0;
    crc_start();
    hsink = sink_shot;
    hrange = hkeep = 0;
    url_of(P.sasset, 0);
    shop_get();
    SHLOG("SHOP SHOT ", P.id);
}

/*---------------------------------------------------------------- the card */
static unsigned char s_from, s_to, s_full;
unsigned char vcur = 0xFF;              /* (V487) the CRC-32s still to read: files vcur to vto (0xFF none) */
static unsigned char vto;
static unsigned char vfh;               /* (V687) file vcur open, its CRC-32 read a few blocks a pass; 0 none */
static unsigned long vgot;

/* (V687) the background read of file vcur stopped: read again from its
   start later. Before anything else that reads the card or the CRC-32
   (a fetch, a look at the card, an install, Remove, the switcher) */
void vstop(void)
{
    if (vfh)
        FClose(vfh);
    vfh = 0;
}

/* offline: why (the status bar: 60 characters; the list's heading says
   which list is shown, the page that Install needs the network) */
static void offline_say(void)
{
    strcpy(line, "Offline: ");
    strcat(line, offwhy);
    strcat(line, ".");
    say(line);
}

static void scan_end(void);

/* the files from cur to s_to looked at again (one program's, or all) */
static void __fastcall__ scan_from(unsigned char from, unsigned char to)
{
    vstop();
    shot_stop();
    cur = from;
    s_to = to;
    s_full = !from && to == nfent;
    s_from = from;
    p_main = p_other = p_nchg = 0;
    p_tchg = 0;
    job = J_SCAN;
    scanned = 0;
    if (from == to)
        scan_end();                     /* (no list: none to look at) */
}

void job_scan(void)
{
    unsigned char i;
    for (i = 0; i < nprog; ++i) {
        prog_get(i);
        P.st = PS_UNKNOWN;
        prog_put(i);
    }
    say(nprog ? "Looking at what the card has ..." : "No catalogue yet: Refresh fetches it.");
    scan_from(0, nfent);
}

static void scan_step(void)
{
    unsigned char r, last;
    fent_get(cur);
    /* (V487: the size only here, so the list is known at once; the
       CRC-32 of each file of the right size is read afterwards, a file
       a pass while nothing else runs: verify_step) */
    quick = 1;
    r = fcheck(F.path, F.size, F.crc);
    quick = 0;
    if (F.kind == K_DOC)
        F.st = r ? FS_SKIP : FS_NEW;    /* (an example: only whether it is there) */
    else
        F.st = r == 0 ? FS_NEW : r == 1 ? FS_SIZE : FS_CHANGED;
    F.ready = 0;
    fent_put(cur);
    prog_get(F.prog);
    if (cur == P.f0) {
        p_main = F.st == FS_NEW;
        p_other = p_nchg = 0;
        p_tchg = 0;
    } else if (F.kind != K_DOC && F.st != FS_NEW)
        p_other = 1;
    if (F.kind != K_DOC && (F.st == FS_NEW || F.st == FS_CHANGED)) {
        ++p_nchg;
        p_tchg += F.size;
    }
    last = cur == P.f0 + P.nf - 1;
    if (last) {
        P.st = p_main ? (p_other ? PS_PART : PS_NONE) : p_nchg ? PS_UPD : PS_OK;
        P.nchg = p_nchg;
        P.tchg = p_tchg;
        prog_put(F.prog);
        ui_row(F.prog);
    }
    if (++cur < s_to)
        return;
    scan_end();
}

/* the card looked at: the catalogue then, the first time */
static void scan_end(void)
{
    job = J_NONE;
    scanned = 1;
    /* (the CRC-32s of those files next, while nothing else runs; those of
       a look not finished kept) */
    if (vcur == 0xFF) {
        vcur = s_from;
        vto = s_to;
    } else {
        if (s_from < vcur)
            vcur = s_from;
        if (vto < s_to)
            vto = s_to;
    }
#ifdef SHOP_TEST
    t_states();                         /* (tests/shop_play.c: SHOP STATE <id> <state>) */
#endif
    if (!online)
        job_cat();                      /* (the card first: the list shown; then the catalogue) */
    else if (!s_full)
        ;                               /* (one program's, after its install: its message stays) */
    else if (online == 2)
        offline_say();
    else if (nprog)
        say("Choose a program for its page: Install, Update or Remove.");
}

/* (V487) file k (F) of the right size, its CRC-32 read: r fcheck's (0 not
   there, 1 the same, 2 not). Another (or gone): its program has an update
   then. 1 if it changed */
static unsigned char __fastcall__ vset(unsigned char k, unsigned char r)
{
    F.st = r == 1 ? FS_SAME : r ? FS_CHANGED : FS_NEW;
    fent_put(k);
    if (r == 1)
        return 0;
    prog_get(F.prog);
    if (P.st == PS_OK)
        P.st = PS_UPD;
    ++P.nchg;
    P.tchg += F.size;
    prog_put(F.prog);
    SHLOG("SHOP CHANGED ", F.path);
    return 1;
}

/* file k's CRC-32 read whole now (Install's own files) */
static unsigned char __fastcall__ verify(unsigned char k)
{
    fent_get(k);
    if (F.st != FS_SIZE)
        return 0;
    return vset(k, fcheck(F.path, F.size, F.crc));
}

/* the next file's CRC-32, while nothing else runs: (V687) 1 KB a pass, so
   the main loop comes round at once (a click, press and release both
   within one long pass, never reached the window: the kernel saw only the
   release) */
static void verify_step(void)
{
    unsigned char i, r;
    unsigned int n;
    char *b;
    if (!vfh) {
        if (vcur >= vto || vcur >= nfent) {
            vcur = 0xFF;
            SHLOG("SHOP CHECKED", "");
            return;
        }
        fent_get(vcur);
        if (F.st != FS_SIZE) {
            ++vcur;
            return;
        }
        ps[0] = '/';
        strcpy(ps + 1, F.path);
        b = strrchr(ps, '/');
        *b = 0;
        if (!ChDir(b == ps ? K("/") : ps))
            vfh = FOpen(b + 1, 'r');
        if (!h_ok(vfh)) {
            vfh = 0;
            if (vset(vcur, 0))
                ui_row(F.prog);
            ++vcur;
            return;
        }
        vgot = 0;
        crc_start();
        return;
    }
    for (i = 0; i < 4; ++i) {
        if (!(n = FRead(vfh, iobuf, sizeof iobuf)))
            break;
        crc_add(iobuf, n);
        vgot += n;
    }
    if (n)
        return;
    vstop();
    fent_get(vcur);                     /* (the page may have read others meanwhile) */
    r = vgot == F.size && crc_end() == F.crc ? 1 : 2;
    if (F.st == FS_SIZE && vset(vcur, r))
        ui_row(F.prog);
    ++vcur;
}

/*---------------------------------------------------------------- the catalogue */
void job_cat(void)
{
    if (job)
        return;
    vstop();
    shot_stop();
    mkdirs(K(SYS_DL "NEW.LST"));
    fh = ChDir(K(DL_DIR)) ? 0 : FOpen(K("NEW.LST"), 'w');
    if (!h_ok(fh)) {
        fh = 0;
        job_stop(nowrite);
        return;
    }
    url_of("SHOP.LST", 1);
    hsink = sink_file;
    hrange = hkeep = 0;
    shop_get();
    job = J_CAT;
    say(C.src == SRC_PC ? "Asking your PC for the list of programs ..." : "Asking GitHub for the list of programs ...");
    SHLOG("SHOP GET ", hurl);
}

/* the list shown again: the one kept, else the package's */
void cat_reload(void)
{
    const char *w;
    shot_of = 0xFF;                     /* (another list: its programs' numbers) */
    shot_st = SH_NONE;
    lfrom = 0;
    if (!(w = cat_load(K(VR_DATADIR), K("SHOP.LST"))))
        lfrom = 2;
    else {
        SHLOG("SHOP KEPT LIST ", w);
        if (!(w = cat_load(K(VR_SYSDIR), K("SHOP.LST"))))
            lfrom = 1;
        else {
            SHLOG("SHOP PACKAGE LIST ", w);
            nprog = nfent = ncat = 0;   /* (none: what a refused list left is not shown) */
            lbuild[0] = ldate[0] = ltag[0] = 0;
        }
    }
}

/* NEW.LST deleted, SHOPDL with it when empty (a cut-short install's
   files keep it) */
static void dl_gone(void)
{
    del(K(SYS_DL "NEW.LST"));
    if (!ChDir(K(VR_DATADIR)))
        RmDir(K("SHOPDL"));
}

static void __fastcall__ cat_done(unsigned char r)
{
    const char *w;
    if (close_fh() && r == H_OK)
        r = H_ELOCAL;
    job = J_NONE;
    if (r != H_OK) {
        dl_gone();
        online = 2;
        strncpy(offwhy, r == H_E404 ? (C.src == SRC_PC ? "the PC has no SHOP.LST" : "the release has no SHOP.LST")
                : http_why(r), sizeof offwhy - 1);
        SHLOG("SHOP OFFLINE ", offwhy);
        ui_all();
        offline_say();
        return;
    }
    online = 1;
    if (cat_same()) {
        dl_gone();
        SHLOG("SHOP SAMELIST ", lbuild);
        say("The list is up to date. Choose a program for its page.");
        return;
    }
    w = cat_load(K(DL_DIR), K("NEW.LST"));
    if (w) {
        strcpy(line, "The new list was refused: ");
        strncat(line, w, 80);
        SHLOG("SHOP BADLIST ", line);
        dl_gone();
        cat_reload();
        ui_all();
        say(line);
        job_scan();
        return;
    }
    keep_cat();                         /* (NEW.LST kept as /VERANDA/.SYSTEM/SHOP.LST: swap.c) */
    dl_gone();
    shot_of = 0xFF;                     /* (another list: its programs' numbers) */
    shot_st = SH_NONE;
    lfrom = 2;
    SHLOG("SHOP LIST ", lbuild);
    view = 0;
    ui_all();
    job_scan();
}

/*---------------------------------------------------------------- Install */
/* program wprog's next file to fetch (cur on), or the swap */
static void dl_next(void)
{
    for (; cur < sto; ++cur) {
        fent_get(cur);
        if (!(F.kind == K_DOC ? !upd && F.st == FS_NEW : F.st == FS_NEW || F.st == FS_CHANGED))
            continue;
        if (F.ready)
            continue;
        strcpy(ps, SYS_DL);
        strcat(ps, F.asset);
        if (fcheck(ps, F.size, F.crc) == 1) {   /* (fetched whole before: kept) */
            F.ready = 1;
            fent_put(cur);
            continue;
        }
        break;
    }
    if (cur == sto) {
        job = J_NONE;
        http_cancel();
        prog_get(wprog);
        if (swap_run()) {
            strcpy(line, P.name);
            strcat(line, upd ? " is up to date." : " is installed, in the Apps folder.");
            SHLOG("SHOP DONE ", P.id);
        } else
            strcpy(line, "Not installed: the card refused a file; nothing changed.");
        ui_all();
        say(line);
        scan_from(P.f0, P.f0 + P.nf);
        return;
    }
    ++ifetch;
    mkdirs(K(SYS_DL "DL.TMP"));         /* (SHOPDL is removed after each install) */
    fh = ChDir(K(DL_DIR)) ? 0 : FOpen(K("DL.TMP"), 'w');
    if (!h_ok(fh)) {
        fh = 0;
        job_stop(nowrite);
        return;
    }
    dlgot = 0;
    toolong = 0;
    crc_start();
    hsink = sink_dl;
    hrange = hkeep = 0;
    url_of(F.asset, 0);
    shop_get();
    SHLOG("SHOP FETCH ", F.path);
    ui_progress(base_(F.path));
}

void __fastcall__ job_install(unsigned char i)
{
    unsigned char k;
    if (job || !pbank)
        return;
    vstop();                            /* (V687: its file's CRC-32 read again below, if it was that one) */
    shot_stop();                        /* (V502: one fetch at a time) */
    prog_get(i);
    if (!scanned || P.st == PS_UNKNOWN) {
        say("Still looking at what the card has: a moment.");
        return;
    }
    for (k = P.f0; k < P.f0 + P.nf; ++k)        /* (V487: its CRC-32s not read yet, now) */
        if (verify(k))
            ui_row(i);
    prog_get(i);
    if (P.st == PS_OK) {
        sh_message(P.name, "is installed and up to date.");
        return;
    }
    if (exists(K(UPD_ON)) == 1) {
        sh_message("Veranda Update has an update that is not finished:", "open Veranda Update first, then the Shop.");
        return;
    }
    upd = P.st == PS_UPD;
    if (upd && aside_has(i))
        return;
    tfetch = 0;
    nfetch = 0;
    for (k = P.f0; k < P.f0 + P.nf; ++k) {
        fent_get(k);
        if (!(F.kind == K_DOC ? !upd && F.st == FS_NEW : F.st == FS_NEW || F.st == FS_CHANGED))
            continue;
        if (strcmp(F.min, "-") && (!idate[0] || strcmp(idate, F.min) < 0)) {
            strcpy(line, "It needs Veranda of ");
            strcat(line, F.min);
            strcat(line, " or later: Veranda Update brings it.");
            SHLOG("SHOP TOOOLD ", F.path);
            sh_message("This program cannot go on this card yet.", line);
            return;
        }
        tfetch += F.size;
        ++nfetch;
    }
    if (!room())
        return;
    strcpy(line, upd ? "Update " : "Install ");
    strcat(line, P.name);
    strcat(line, upd ? " to " : " ");
    strcat(line, P.ver);
    strcat(line, " (");
    ui_size(line + strlen(line), tfetch);
    strcat(line, ")?");
    if (!sh_confirm(line, upd ? "Its settings and your documents are kept." : "Your documents and settings are not touched."))
        return;
    wprog = i;
    cur = P.f0;
    sto = P.f0 + P.nf;
    tdone = 0;
    dl_el = 0;
    dl_t = ser_now();
    dl_spd[0] = 0;
    ifetch = 0;
    lastkb = 0xFF;
    job = J_DL;
    ui_all();
    say("Fetching; the card changes when every file has come whole.");
    dl_next();
}

static void dl_tick(void)
{
    unsigned char r = http_poll(), kb;
    unsigned long c;
    unsigned int now = ser_now();
    dl_el += (unsigned int)(now - dl_t);
    dl_t = now;
    if (r == H_RUN) {
        kb = (unsigned char)(tdone >> 10);
        if (kb != lastkb && ser_now() - tui >= 20) {
            lastkb = kb;
            tui = ser_now();
            ui_progress(0);             /* (ui.c: the speed's text too) */
        }
        return;
    }
    if (close_fh() && r == H_OK)
        r = H_ELOCAL;
    c = r == H_OK ? crc_end() : 0;
    if (r == H_OK) {
        if (dlgot != F.size || c != F.crc) {
            del(K(SYS_DL "DL.TMP"));
            strcpy(line, "Refused: ");
            strcat(line, base_(F.path));
            strcat(line, dlgot != F.size ? " came with the wrong size" : " failed its CRC-32 check");
            SHLOG("SHOP REFUSED ", F.path);
            job_stop(line);
            sh_message(line, "Nothing on the card was changed.");
            return;
        }
        ChDir(K(DL_DIR));
        FDelete(F.asset);
        if (FRename(K("DL.TMP"), F.asset) || dosStatus >= 20) {
            del(K(SYS_DL "DL.TMP"));
            job_stop(nowrite);
            return;
        }
        F.ready = 1;
        fent_put(cur);
        SHLOG("SHOP VERIFIED ", F.path);
        ++cur;
        dl_next();
        return;
    }
    del(K(SYS_DL "DL.TMP"));
    if (toolong)
        r = 0xFE;
    if (r == H_ECANCEL) {
        job_stop("Stopped: nothing on the card was changed.");
        return;
    }
    strcpy(line, base_(F.path));
    if (r == H_E404)
        strcat(line, ": the release does not have it");
    else if (r == 0xFE)
        strcat(line, ": more bytes than the list says");
    else {
        strcat(line, ": ");
        strcat(line, http_why(r));
    }
    SHLOG("SHOP FAILED ", line);
    job_stop(line);
    sh_message(line, "Nothing on the card was changed; Install again goes on from here.");
}

/*---------------------------------------------------------------- the loop */
void job_tick(void)
{
    unsigned char r;
    if (slept) {
        slept = 0;
        job_wake();
    }
    switch (job) {
    case J_SCAN:
        scan_step();
        break;
    case J_CAT:
        r = http_poll();
        if (r != H_RUN)
            cat_done(r);
        break;
    case J_DL:
        dl_tick();
        break;
    case J_NONE:
        if (shot_st == SH_RUN) {
            if ((r = http_poll()) != H_RUN) {
                shot_st = r == H_OK && sgot == ssz && crc_end() == scrc ? SH_OK : SH_FAIL;
                SHLOG(shot_st == SH_OK ? "SHOP SHOT OK" : "SHOP SHOT FAILED", "");
                ui_row(shot_of);        /* (its page again: the picture) */
            }
        } else if (view && shot_of != sel && online == 1 && sel < nprog)
            shot_want();
        else if (vcur != 0xFF)
            verify_step();
        break;
    }
}

void __fastcall__ job_stop(const char *why)
{
    unsigned char j = job;
    http_cancel();
    close_fh();
    if (j == J_DL)
        del(K(SYS_DL "DL.TMP"));
    if (j == J_CAT)
        del(K(SYS_DL "NEW.LST"));
    job = J_NONE;
    ui_all();
    say(why);
    if (j == J_SCAN)
        scanned = 0;
}

/* the switcher: a file open now is closed (and fetched again from its
   start when the program is back) */
void job_aside(void)
{
    vstop();
    if (fh) {
        close_fh();
        slept = 1;
    }
    if (shot_st == SH_RUN)
        slept = 1;
}

void job_wake(void)
{
    http_cancel();
    SHLOG("SHOP BACK", "");
    if (shot_st == SH_RUN) {            /* (V502: fetched again) */
        shot_st = SH_NONE;
        shot_of = 0xFF;
    }
    if (job == J_CAT) {
        job = J_NONE;
        job_cat();
    } else if (job == J_DL) {
        dl_t = ser_now();
        tdone -= dlgot;
        --ifetch;
        dl_next();
    }
}
