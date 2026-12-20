/* FujiBarrage on Veranda: the script player (overlay 4; bar.h). It
   follows the protocol's rules (docs/FUJINET.md, "FujiBarrage: the
   script"): each frame every track, path, blast, flow, dirt ball, beam and
   settle moves a step, then the ops due run, up to an OP_WAIT or OP_END;
   tracks run the server's own integers (12.12 fixed point), so the shells
   land where the server says. The script's bytes are in the data bank
   (sb_byte); the drawing is draw.c's (main RAM).
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <vrcanvas.h>
#include "bar.h"

#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

static unsigned int last_tick;

/*================================================================ the script player */
#define NTRK 16
#define NPATH 4
#define NBLAST 8
#define NBEAM 4
#define NFLOW 4
#define NSET 8

static long tX[NTRK], tY[NTRK], tVX[NTRK], tVY[NTRK];
static int tAX[NTRK], tAY[NTRK];
static unsigned int tN[NTRK];
static unsigned char tLive[NTRK], tStyle[NTRK], tDrawn[NTRK];
static int tHx[NTRK], tHy[NTRK];
static unsigned char tSave[NTRK][4];

static unsigned int pOff[NPATH];
static unsigned char pLeft[NPATH], pLive[NPATH], pStyle[NPATH], pSave[NPATH], pDrawn[NPATH];
static int pX[NPATH], pY[NPATH];

static int bX[NBLAST], bY[NBLAST];
static unsigned char bRx[NBLAST], bRy[NBLAST], bKind[NBLAST], bFr[NBLAST], bAge[NBLAST], bPrx[NBLAST], bPry[NBLAST];
static unsigned char bLive[NBLAST];
#define B_DIRT 0x80

static int mX0[NBEAM], mY0[NBEAM], mX1[NBEAM], mY1[NBEAM];
static unsigned char mFr[NBEAM], mAge[NBEAM], mLive[NBEAM];

static unsigned int fOff[NFLOW];
static unsigned char fN[NFLOW], fLit[NFLOW], fFr[NFLOW], fAge[NFLOW], fHold[NFLOW], fKind[NFLOW], fLive[NFLOW];

static unsigned int sX[NSET], sDue[NSET];
static unsigned char sN[NSET], sLive[NSET];

static unsigned int pc, fno, wait_left, t0;
static unsigned char a[20];             /* an op's arguments */

#define S16(i) ((int)(a[i] | (a[(i) + 1] << 8)))

/*---------------------------------------------------------------- tracks */
static void __fastcall__ head_off(unsigned char s)
{
    unsigned char k;
    if (!tDrawn[s])
        return;
    tDrawn[s] = 0;
    for (k = 0; k < 4; ++k)
        pset(tHx[s] + (k & 1), tHy[s] + (k >> 1), tSave[s][k]);
}

static void __fastcall__ head_on(unsigned char s)
{
    unsigned char k, n;
    int x = (int)(tX[s] >> 12), y = (int)(tY[s] >> 12);
    /* a smoke trail from where the head was */
    if ((tStyle[s] & 15) == ST_SMOKE && tDrawn[s] == 0 && tHx[s] != -32000)
        dline(tHx[s], tHy[s], x, y, TANKC(tStyle[s] >> 4));
    tHx[s] = x;
    tHy[s] = y;
    n = (tStyle[s] & 15) == ST_BOMBLET ? 1 : 4;
    for (k = 0; k < 4; ++k)
        tSave[s][k] = pget(x + (k & 1), y + (k >> 1));
    for (k = 0; k < n; ++k)
        pset(x + (k & 1), y + (k >> 1), C_SHELL);
    if (n == 1)
        for (k = 1; k < 4; ++k)
            tSave[s][k] = pget(x + (k & 1), y + (k >> 1));
    tDrawn[s] = 1;
}

static void trk_step(void)
{
    unsigned char s;
    for (s = 0; s < NTRK; ++s) {
        if (!tLive[s])
            continue;
        head_off(s);
        if (!tN[s]) {
            tLive[s] = 0;
            continue;
        }
        tX[s] += tVX[s];
        tY[s] += tVY[s];
        tVX[s] += tAX[s];
        tVY[s] += tAY[s];
        --tN[s];
        head_on(s);
    }
}

static long __fastcall__ s24(unsigned char i)
{
    long v = a[i] | ((unsigned int)a[i + 1] << 8) | ((long)a[i + 2] << 16);
    if (a[i + 2] & 0x80)
        v -= 0x1000000L;     /* (sign-extended) */
    return v;
}

static void op_arc(void)
{
    unsigned char s = a[0] & 15;
    head_off(s);
    if (!tLive[s])
        tHx[s] = -32000;
    tStyle[s] = a[1];
    tX[s] = (long)S16(2) << 8;
    tY[s] = (long)S16(4) << 8;
    tVX[s] = s24(6);
    tVY[s] = s24(9);
    tAX[s] = S16(12);
    tAY[s] = S16(14);
    tN[s] = a[16] | (a[17] << 8);
    tLive[s] = 1;
    head_on(s);
}

/*---------------------------------------------------------------- paths (rollers, diggers) */
static void __fastcall__ path_off(unsigned char s)
{
    if (!pDrawn[s])
        return;
    pDrawn[s] = 0;
    if (pStyle[s] == ST_DIGGER)
        pair(pX[s], pY[s]);
    else
        pset(pX[s], pY[s], pSave[s]);
}

static void __fastcall__ path_on(unsigned char s)
{
    unsigned char v = pget(pX[s], pY[s]);
    if (pStyle[s] != ST_DIGGER && ISDIRT(v))
        return;                 /* (a roller over air only) */
    pSave[s] = v;
    pset(pX[s], pY[s], C_SHELL);
    pDrawn[s] = 1;
}

static void path_step(void)
{
    unsigned char s, b;
    signed char dx, dy;
    for (s = 0; s < NPATH; ++s) {
        if (!pLive[s])
            continue;
        path_off(s);
        if (!pLeft[s]) {
            pLive[s] = 0;
            continue;
        }
        b = sb_byte(pOff[s]++);
        dx = (signed char)b >> 4;
        dy = (signed char)(b << 4) >> 4;
        pX[s] += dx;
        pY[s] += dy;
        --pLeft[s];
        path_on(s);
    }
}

static void paths_end(void)
{
    unsigned char s;
    for (s = 0; s < NPATH; ++s)
        if (pLive[s]) {
            path_off(s);
            pLive[s] = 0;
        }
}

/*---------------------------------------------------------------- blasts and dirt balls */
static unsigned char __fastcall__ grow(unsigned char r, unsigned char age, unsigned char fr)
{
    return (unsigned char)(((unsigned int)r * age) / fr);
}

static void blast_step(void)
{
    unsigned char s, rx, ry, k;
    for (s = 0; s < NBLAST; ++s) {
        if (!bLive[s])
            continue;
        ++bAge[s];
        rx = grow(bRx[s], bAge[s], bFr[s]);
        ry = grow(bRy[s], bAge[s], bFr[s]);
        k = bKind[s];
        if (k == B_DIRT)
            ell(bX[s], bY[s], rx, ry, bPrx[s], bPry[s], E_DIRT, 0);
        else
            ell(bX[s], bY[s], rx, ry, bPrx[s], bPry[s], E_FIRE, FIRE0 + (bAge[s] * 6) / bFr[s]);
        bPrx[s] = rx;
        bPry[s] = ry;
        if (bAge[s] < bFr[s])
            continue;
        bLive[s] = 0;
        if (k == EX_FIRE || k == EX_NUKE || k == EX_CLEAR || k == EX_DEATH)
            ell(bX[s], bY[s], bRx[s], bRy[s], 0, 0, E_CUT, 0);
        else if (k != B_DIRT)
            ell(bX[s], bY[s], bRx[s], bRy[s], 0, 0, E_OUT, 0);
    }
}

static void __fastcall__ blast_new(unsigned char kind, unsigned char fr)
{
    unsigned char s;
    for (s = 0; s < NBLAST && bLive[s]; ++s)
        ;
    if (s == NBLAST)
        s = 0;                  /* (all busy: the oldest slot's) */
    bX[s] = S16(0);
    bY[s] = S16(2);
    bRx[s] = a[4];
    bRy[s] = a[5];
    bKind[s] = kind;
    bFr[s] = fr ? fr : 1;
    bAge[s] = bPrx[s] = bPry[s] = 0;
    bLive[s] = 1;
    if (kind == EX_NUKE)
        flash_left = 8;
}

/*---------------------------------------------------------------- beams */
static void beam_step(void)
{
    unsigned char s;
    for (s = 0; s < NBEAM; ++s) {
        if (!mLive[s] || ++mAge[s] < mFr[s])
            continue;
        mLive[s] = 0;
        dline(mX0[s], mY0[s], mX1[s], mY1[s], 0);
    }
}

/*---------------------------------------------------------------- flows (fire, mud) */
static void __fastcall__ cell(unsigned char s, unsigned char i, unsigned char out)
{
    unsigned int o = fOff[s] + i * 3;
    int x = sb_byte(o) | (sb_byte(o + 1) << 8);
    int y = sb_byte(o + 2);
    unsigned char v = pget(x, y);
    if ((unsigned int)x >= FIELD_W || y >= FIELD_H)
        return;
    if (out) {
        if (ISFIRE(v))
            pset(x, y, skyc[y]);
    } else if (!ISDIRT(v))
        pset(x, y, fKind[s] ? dirtc[y] : FIRE0 + 2 + (i & 3));
}

static void __fastcall__ flow_light(unsigned char s, unsigned char to)
{
    while (fLit[s] < to && fLit[s] < fN[s])
        cell(s, fLit[s]++, 0);
}

static void __fastcall__ flow_out(unsigned char s)
{
    unsigned char i;
    if (!fKind[s])
        for (i = 0; i < fN[s]; ++i)
            cell(s, i, 1);
    fLive[s] = 0;
}

static void flow_step(void)
{
    unsigned char s;
    for (s = 0; s < NFLOW; ++s) {
        if (!fLive[s])
            continue;
        if (fAge[s] < fFr[s]) {
            ++fAge[s];
            flow_light(s, (unsigned char)(((unsigned int)fN[s] * fAge[s]) / fFr[s]));
            continue;
        }
        if (fHold[s] && !fKind[s]) {
            --fHold[s];
            continue;
        }
        flow_out(s);
    }
}

static void flows_end(void)
{
    unsigned char s;
    for (s = 0; s < NFLOW; ++s)
        if (fLive[s]) {
            flow_light(s, 255);
            flow_out(s);
        }
}

/*---------------------------------------------------------------- settles */
static void __fastcall__ set_draw(unsigned char s)
{
    unsigned char k;
    unsigned int x = sX[s];
    for (k = 0; k < sN[s] && x < FIELD_W; ++k, ++x) {
        ter_get(x);
        if (field_shown)
            col_draw(x);
    }
    sLive[s] = 0;
}

static void set_step(void)
{
    unsigned char s;
    for (s = 0; s < NSET; ++s)
        if (sLive[s] && (int)(fno - sDue[s]) >= 0)
            set_draw(s);
}

static void sets_end(void)
{
    unsigned char s;
    for (s = 0; s < NSET; ++s)
        if (sLive[s])
            set_draw(s);
}

/* OP_SETTLE: x16, n, frames, then n entries (pc at the first) */
static void op_settle(void)
{
    unsigned int x = S16(0);
    unsigned char n = a[2], fr = a[3], k, j, len, s;
    for (k = 0; k < n; ++k) {
        ebuf[0] = sb_byte(pc++);
        len = ebuf[0] > 0xF0 ? (ebuf[0] - 0xF0) * 2 : 0;
        for (j = 0; j < len && j < sizeof ebuf - 1; ++j)
            ebuf[1 + j] = sb_byte(pc++);
        for (; j < len; ++j)
            ++pc;
        entry(ebuf);
        if (x + k < FIELD_W) {
            ter_put(x + k);
            if (!fr && field_shown)
                col_draw(x + k);
        }
    }
    if (!fr)
        return;
    for (s = 0; s < NSET && sLive[s]; ++s)
        ;
    if (s == NSET) {
        sX[0] = x;              /* (no room: at once) */
        sN[0] = n;
        set_draw(0);
        return;
    }
    sX[s] = x;
    sN[s] = n;
    sDue[s] = fno + fr;
    sLive[s] = 1;
}

/*---------------------------------------------------------------- the tanks in a script */
static void tank_step(void)
{
    unsigned char s, moved = 0;
    struct tank *t;
    for (s = 0; s < SEATS; ++s) {
        t = &tk[s];
        if (!t->fn)
            continue;
        ++t->fi;
        t->x = t->fx0 + (int)(((long)(t->fx1 - t->fx0) * t->fi) / t->fn);
        t->y = t->fy0 + (int)(((int)(t->fy1 - t->fy0) * t->fi) / t->fn);
        if (t->fi >= t->fn)
            t->fn = 0;
        moved = 1;
    }
    if (moved && tanks_on)
        fx_tanks(1);
}

/* every moving thing a step */
static void step_all(void)
{
    trk_step();
    path_step();
    blast_step();
    beam_step();
    flow_step();
    set_step();
    tank_step();
    call2(fx_fxstep, 0);
}

static unsigned char busy(void)
{
    unsigned char s;
    for (s = 0; s < NTRK; ++s)
        if (tLive[s])
            return 1;
    for (s = 0; s < NBLAST; ++s)
        if (bLive[s])
            return 1;
    for (s = 0; s < NBEAM; ++s)
        if (mLive[s])
            return 1;
    for (s = 0; s < SEATS; ++s)
        if (tk[s].fn)
            return 1;
    return flash_left != 0;
}

/*---------------------------------------------------------------- the ops */
static void __fastcall__ args(unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; ++i)
        a[i] = sb_byte(pc++);
}

static void seg_end(void)
{
    sets_end();
    paths_end();
    flows_end();
    play_on = 0;
    play_ended = 1;
}

static void run_ops(void)
{
    unsigned char op, s, i, n;
    struct tank *t;
    for (;;) {
        if (pc >= seg_len) {
            seg_end();
            return;
        }
        op = sb_byte(pc++);
        switch (op) {
        case OP_END:
            seg_end();
            return;
        case OP_WAIT:
            args(1);
            wait_left = a[0] ? a[0] : 256;
            return;
        case OP_ARC:
            args(18);
            op_arc();
            break;
        case OP_PATH:
            args(6);
            s = a[0] & 3;
            if (pLive[s])
                path_off(s);
            pStyle[s] = a[1];
            pX[s] = S16(2);
            pY[s] = S16(4);
            pLeft[s] = a[6 - 0] = sb_byte(pc++);
            pOff[s] = pc;
            pc += pLeft[s];
            pLive[s] = 1;
            path_on(s);
            break;
        case OP_STOP:
            args(1);
            s = a[0] & 15;
            head_off(s);
            tLive[s] = 0;
            break;
        case OP_EXPLODE:
            args(8);
            blast_new(a[6], a[7]);
            break;
        case OP_DIRT:
            args(7);
            blast_new(B_DIRT, a[6]);
            break;
        case OP_TUNNEL:
            args(9);
            break;
        case OP_BEAM:
            args(10);
            for (s = 0; s < NBEAM && mLive[s]; ++s)
                ;
            if (s == NBEAM)
                s = 0;
            mX0[s] = S16(0);
            mY0[s] = S16(2);
            mX1[s] = S16(4);
            mY1[s] = S16(6);
            mFr[s] = a[9] ? a[9] : 1;
            mAge[s] = 0;
            mLive[s] = 1;
            dline(mX0[s], mY0[s], mX1[s], mY1[s], C_BEAM);
            break;
        case OP_FLOW:
            args(4);
            for (s = 0; s < NFLOW && fLive[s]; ++s)
                ;
            if (s == NFLOW) {
                s = 0;
                flow_light(0, 255);
                flow_out(0);
            }
            fKind[s] = a[0];
            fFr[s] = a[1] ? a[1] : 1;
            fHold[s] = a[2];
            fN[s] = a[3];
            fOff[s] = pc;
            fLit[s] = fAge[s] = 0;
            fLive[s] = 1;
            pc += (unsigned int)a[3] * 3;
            break;
        case OP_SETTLE:
            args(4);
            op_settle();
            break;
        case OP_TALK:
            args(2);
            n = a[1];
            for (i = 0; i < n; ++i) {
                s = sb_byte(pc++);
                if (i < sizeof talk - 1)
                    talk[i] = s < ' ' || s > '~' ? ' ' : s;
            }
            talk[n < sizeof talk - 1 ? n : sizeof talk - 1] = 0;
            talk_seat = a[0];
            talk_at = frames;
            hud_dirty = 1;
            break;
        case OP_SOUND:
            args(2);
            call2(fx_sound, a[0] | (a[1] << 8));
            break;
        case OP_SHIELD:
            args(3);
            if (a[0] < SEATS) {
                if (a[1] == SH_UP)
                    tk[a[0]].shield = 1;
                else if (a[1] == SH_BREAK)
                    tk[a[0]].shield = 0;
                fx_tanks(tanks_on);
            }
            break;
        case OP_DAMAGE:
            args(3);
            if (a[0] < SEATS)
                tk[a[0]].energy = a[2];
            hud_dirty = 1;
            break;
        case OP_FALL:
            args(6);
            if (a[0] < SEATS) {
                t = &tk[a[0]];
                t->fx0 = t->x;
                t->fy0 = t->y;
                t->fx1 = S16(1);
                t->fy1 = a[3];
                t->fn = a[4] ? a[4] : 1;
                t->fi = 0;
            }
            break;
        case OP_DEATH:
            args(2);
            if (a[0] < SEATS) {
                tk[a[0]].alive = 0;
                tk[a[0]].fn = 0;
                fx_tanks(tanks_on);
            }
            hud_dirty = 1;
            break;
        case OP_TANK:
            args(5);
            if (a[0] < SEATS) {
                t = &tk[a[0]];
                t->x = S16(1);
                t->y = a[3];
                t->ang = a[4];
                t->fn = 0;
                fx_tanks(tanks_on);
            }
            break;
        case OP_WIND:
            args(2);
            wind_now = S16(0);
            hud_dirty = 1;
            break;
        case OP_SHAKE:
            args(1);
            break;
        case OP_FLASH:
            args(2);
            flash_left = 0xFE;
            break;
        case OP_FIRE:
            args(5);
            if (a[0] < SEATS) {
                tk[a[0]].ang = a[1];
                fx_tanks(tanks_on);
            }
            break;
        default:                /* (an op we cannot read: the segment ends here) */
            seg_end();
            return;
        }
    }
}

static void frame1(void)
{
    step_all();
    if (wait_left && --wait_left)
        return;
    run_ops();
}

unsigned char __fastcall__ fx_play(unsigned int a_)
{
    (void)a_;
    pc = 0;
    wait_left = 0;
    fno = 0;
    t0 = frames;
    play_on = 1;
    play_ended = 0;
    return 0;
}

unsigned char __fastcall__ fx_step(unsigned int a_)
{
    unsigned int want = frames - t0;
    unsigned char n = 0;
    (void)a_;
    while (play_on && (int)(want - fno) >= 0 && n < 6) {
        frame1();
        ++fno;
        ++n;
    }
    last_tick = frames;
    fx_busy = busy();
    return play_on;
}

unsigned char __fastcall__ fx_stop(unsigned int a_)
{
    unsigned char s;
    (void)a_;
    if (play_on)
        seg_end();
    for (s = 0; s < NTRK; ++s)
        if (tLive[s]) {
            head_off(s);
            tLive[s] = 0;
        }
    for (s = 0; s < NBLAST; ++s)
        if (bLive[s]) {
            bAge[s] = bFr[s] - 1;
        }
    blast_step();
    for (s = 0; s < NBEAM; ++s)
        if (mLive[s]) {
            mAge[s] = mFr[s];
            mLive[s] = 0;
            dline(mX0[s], mY0[s], mX1[s], mY1[s], 0);
        }
    for (s = 0; s < SEATS; ++s)
        tk[s].fn = 0;
    if (flash_left) {
        flash_left = 0;
        vr_canvas_palette(skypal, SKY0, 25);
    }
    fx_busy = 0;
    return 0;
}

/* between segments and scripts: what still moves, at the clock's pace */
unsigned char __fastcall__ fx_tick(unsigned int a_)
{
    unsigned char n = 0;
    (void)a_;
    while (last_tick != frames && n < 6) {
        ++last_tick;
        ++n;
        trk_step();
        blast_step();
        beam_step();
        tank_step();
        call2(fx_fxstep, 0);
    }
    last_tick = frames;
    fx_busy = busy();
    return fx_busy;
}
