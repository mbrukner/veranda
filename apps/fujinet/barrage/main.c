/* FujiBarrage on Veranda (DECISIONS V1240-V1259): the program (overlay
   1, mapped for good; bar.h). It finds its server and room (the Lobby's
   join file GAMES.JN: "tcp://fujinet.online:9913/?table=room1"; without
   one the server's own room list), opens the TCP connection through the
   modem (common/fjtcp.c), sits down with the HELLO and then follows what
   the server sends: the STATE (patches and a commit), the CATALOG (the
   shop's 48 items), the TERRAIN and each shot's SCRIPT, which overlay 2
   plays. The keys aim, fire and shop; the HUD (the canvas's top 40 rows)
   says whose turn it is, the wind, the aim, the weapon and the money.
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <vrnet.h>
#include <vrcanvas.h>
#include "bar.h"
#include "../common/fjtcp.h"

#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")
#pragma data-name ("OVL1DATA")
#pragma bss-name ("OVL1BSS")

static unsigned char my_tv = 0xFF;      /* the field's version we have (0xFF: none) */
static unsigned char played_sid;        /* the last shot played to its end */
static unsigned char seg_whole;         /* the segment in the buffer is whole */
static unsigned char cur_sid, cur_seg;  /* ... which it is */
static unsigned int cat_have;           /* CATALOG bytes held from 0 */
static unsigned char cat_ok;
static unsigned int resync_at;
static unsigned char me = NO_SEAT, last_phase = 0xFF, last_turn = NO_SEAT, last_seq = 0xFF, tk_seq = 0xFF;
static unsigned char ang = 90, weapon;
static unsigned int pow_ = 200;
static unsigned char aim_dirty;
static unsigned int aim_at, hud_at, ping_at, key_at;
static unsigned char last_key, fast;
static unsigned char item_sel = I_NONE, guide = I_NONE, target = NO_SEAT;
static char line[64];

#define SEAT(s) (st + OFF_SEATS + (s) * SEAT_SIZE)

/*---------------------------------------------------------------- the HUD */
static void __fastcall__ band(unsigned char c)
{
    fxr_x = 0;
    fxr_w = 320;
    fxr_y = 0;
    fxr_h = FIELD_TOP;
    fxr_c = c;
    fx_rect(0);
}

static char *__fastcall__ put(char *p, const char *s)
{
    strcpy(p, s);
    return p + strlen(p);
}

static char *__fastcall__ seatname(char *p, unsigned char s)
{
    char n[NAME_LEN + 1];
    unsigned char i;
    memcpy(n, SEAT(s) + P_NAME, NAME_LEN);
    n[NAME_LEN] = 0;
    for (i = 1; n[i]; ++i)      /* (shown "Rusty", not "RUSTY") */
        if (n[i] >= 'A' && n[i] <= 'Z' && n[i - 1] != ' ')
            n[i] += 32;
    return put(p, n);
}

static unsigned char can_aim(void)
{
    const unsigned char *s;
    if (st[OFF_PHASE] != PH_AIM || me >= SEATS || play_on || seg_whole)
        return 0;
    s = SEAT(me);
    if (!(s[P_FLAGS] & PF_ALIVE))
        return 0;
    if (st[OFF_MODE] == MODE_SEQUENTIAL)
        return st[OFF_TURN] == me;
    return !(s[P_FLAGS] & PF_DONE);
}

static void hud(void)
{
    char *p;
    unsigned char ph = st[OFF_PHASE], t = st[OFF_TURN];
    int w;
    hud_dirty = 0;
    hud_at = frames;
    clr(0, 0, 319, FIELD_TOP - 1);
    if (screen != SCR_FIELD) {
        p = put(line, "FujiBarrage");
        if (p_room[0]) {
            p = put(p, " - room ");
            p = put(p, p_room);
        }
        p = put(p, " - as ");
        put(p, p_name);
        txt(4, 2, line);
        txt(4, 14, msgline);
        return;
    }
    /* line 1: the round, the wind, whose turn, the time */
    p = put(line, "Round ");
    p = num(p, st[OFF_ROUND]);
    *p++ = '/';
    p = num(p, st[OFF_ROUNDS]);
    p = put(p, "  Wind ");
    w = wind_now;
    if (w < 0) {
        p = put(p, "<");
        w = -w;
    } else if (w > 0)
        p = put(p, ">");
    p = num(p, w);
    p = put(p, "  ");
    if (ph == PH_AIM && t < SEATS) {
        if (t == me)
            p = put(p, "Your turn");
        else {
            p = seatname(p, t);
            p = put(p, "'s turn");
        }
    } else if (ph == PH_AIM)
        p = put(p, "Everyone aims");
    else if (ph == PH_DEFENSE)
        p = put(p, "Defences up");
    else if (ph == PH_SHOT)
        p = put(p, "Shot!");
    else if (ph == PH_ROUNDEND) {
        if (st[OFF_RESULT] < SEATS) {
            p = seatname(p, st[OFF_RESULT]);
            p = put(p, " wins the round");
        } else
            p = put(p, "No one is left");
    }
    if (st[OFF_TIMER] && (ph == PH_AIM || ph == PH_DEFENSE)) {
        p = put(p, "  ");
        p = num(p, st[OFF_TIMER]);
        p = put(p, "s");
    }
    txt(4, 2, line);
    /* line 2: our tank */
    if (me < SEATS) {
        p = put(line, "Angle ");
        p = num(p, ang > 90 ? 180 - ang : ang);
        p = put(p, ang > 90 ? "<" : ang < 90 ? ">" : "^");
        p = put(p, " Power ");
        p = num(p, pow_);
        p = put(p, "  ");
        call3(cat_name, weapon);
        p = put(p, iname);
        if (weapon) {
            p = put(p, " x");
            p = num(p, st[OFF_INV + weapon]);
        }
        p = put(p, "  Energy ");
        p = num(p, tk[me].energy);
        txt(4, 13, line);
        p = put(line, "$");
        num(p, *(unsigned long *)(st + OFF_CASH));
        txt(270, 13, line);
    } else
        txt(4, 13, "Watching (no seat at this table)");
    /* line 3: what was said, or what to do */
    if (talk_seat < SEATS && frames - talk_at < 240) {
        p = seatname(line, talk_seat);
        p = put(p, ": ");
        put(p, talk);
        txt(4, 24, line);
    } else if (msgline[0])
        txt(4, 24, msgline);
    else if (can_aim())
        txt(4, 24, "Arrows aim, Space fires, W weapon, I/U items, Esc quits");
    else if (ph == PH_DEFENSE && me < SEATS)
        txt(4, 24, "I picks an item, U uses it, Return when ready");
    else if (ph == PH_ROUNDEND)
        txt(4, 24, "The shop opens next...");
}

static void __fastcall__ msg(const char *s)
{
    strncpy(msgline, s, sizeof msgline - 1);
    hud_dirty = 1;
    say(s);
}

/*---------------------------------------------------------------- the screens */
static void show(unsigned char sc)
{
    if (sc == screen && (sc != SCR_FIELD || field_shown))
        return;
    screen = sc;
    msgline[0] = 0;
    if (sc == SCR_FIELD) {
        MouseOff();                     /* (V1280: the field is played with the keys) */
        clr(0, FIELD_TOP, 319, 239);
        call2(fx_field, 0);
        fx_tanks(1);
    } else {
        fx_tanks(0);
        MouseUp();                      /* (the lists take clicks) */
        field_shown = 0;
        call3(scr_draw, 0);
    }
    hud_dirty = 1;
}

/* the tanks from the STATE (not while a script moves them) */
static void tanks_from_state(void)
{
    unsigned char s;
    const unsigned char *p;
    struct tank *t;
    for (s = 0; s < SEATS; ++s) {
        p = SEAT(s);
        t = &tk[s];
        t->kind = p[P_KIND];
        t->alive = (p[P_FLAGS] & PF_ALIVE) != 0;
        t->x = p[P_X] | (p[P_X + 1] << 8);
        t->y = p[P_Y];
        if (s != me || !can_aim())
            t->ang = p[P_ANGLE];
        t->shield = p[P_SHIELD] != I_NONE;
        t->energy = p[P_ENERGY];
        t->fn = 0;
    }
    tk_seq = st[OFF_SEQ];
    if (tanks_on)
        fx_tanks(1);
}

static void on_state(void)
{
    unsigned char ph = st[OFF_PHASE], sc;
    const unsigned char *p;
    me = st[OFF_MY_SEAT];
    if (st[OFF_SEQ] != last_seq) {      /* (a new round: its colours) */
        last_seq = st[OFF_SEQ];
        call2(fx_palette, 0);
        wind_now = (int)(st[OFF_WIND] | (st[OFF_WIND + 1] << 8));
    }
    if (ph != PH_SHOT && !play_on && !seg_whole)
        wind_now = (int)(st[OFF_WIND] | (st[OFF_WIND + 1] << 8));
    if ((ph != PH_SHOT && !play_on && !seg_whole) || tk_seq != st[OFF_SEQ])
        tanks_from_state();
    if (me < SEATS && ph == PH_AIM && (last_phase != PH_AIM || last_turn != st[OFF_TURN]) && can_aim()) {
        p = SEAT(me);
        ang = p[P_ANGLE];
        pow_ = p[P_POWER] | (p[P_POWER + 1] << 8);
        weapon = p[P_WEAPON] < N_WEAPONS ? p[P_WEAPON] : 0;
        msgline[0] = 0;
#ifndef BAR_TEST
        PlaySound(SND_ALERT);
#endif
    }
    if (me < SEATS) {
        p = SEAT(me);
        if (!can_aim())
            weapon = p[P_WEAPON] < N_WEAPONS ? p[P_WEAPON] : 0;
        if (weapon && !st[OFF_INV + weapon])
            weapon = 0;
    }
    last_phase = ph;
    last_turn = st[OFF_TURN];
    switch (ph) {
    case PH_WAIT: sc = SCR_WAIT; break;
    case PH_SHOP: sc = me < SEATS ? SCR_SHOP : SCR_FIELD; break;
    case PH_GAMEOVER: sc = SCR_OVER; break;
    default: sc = SCR_FIELD;
    }
    if (play_on || seg_whole)
        sc = SCR_FIELD;
    show(sc);
    if (screen != SCR_FIELD)
        call3(scr_state, 0);
    hud_dirty = 1;
#ifdef BAR_TEST
    {
        void t_bar_state(void);
        t_bar_state();
    }
#endif
}

/*---------------------------------------------------------------- what comes */
static void resync(void)
{
    static unsigned char r[8];
    if (frames - resync_at < 120)
        return;
    resync_at = frames;
    r[0] = fjt_taken;
    r[1] = 0xFF;                /* (the field again, whole) */
    r[2] = cur_sid;
    r[3] = cur_seg;
    r[4] = r[5] = 0;
    r[6] = (unsigned char)cat_have;
    r[7] = cat_have >> 8;
    if (play_on)
        call4(fx_stop, 0);
    seg_whole = 0;
    seg_len = 0;
    my_tv = 0xFF;
    fjt_send(SC_RESYNC, r, 8);
    fjt_credit_mark();
    say("BAR RESYNC");
}

static void patch(void)
{
    unsigned char i = 1, n;
    unsigned int off;
    while (i + 3 <= fjt_flen) {
        off = fjt_frame[i] | (fjt_frame[i + 1] << 8);
        n = fjt_frame[i + 2];
        i += 3;
        if (off + n > STATE_SIZE || i + n > fjt_flen) {
            resync();
            return;
        }
        memcpy(stb + off, fjt_frame + i, n);
        i += n;
    }
}

static void catalog(void)
{
    unsigned int off = fjt_frame[1] | (fjt_frame[2] << 8), n = fjt_flen - 3;
    if (off > cat_have) {
        resync();
        return;
    }
    if (off + n > 4096)
        return;
    sb_put(SCRIPT_BUF + off, fjt_frame + 3, n);
    if (off + n > cat_have)
        cat_have = off + n;
}

static void cat_check(void)
{
    unsigned int len = st[OFF_CAT_LEN] | (st[OFF_CAT_LEN + 1] << 8), i, s1 = 0, s2 = 0;
    if (cat_ok || !len || cat_have < len)
        return;
    for (i = 0; i < len; ++i) {
        s1 += sb_byte(SCRIPT_BUF + i);
        if (s1 >= 255)
            s1 -= 255;
        s2 += s1;
        if (s2 >= 255)
            s2 -= 255;
    }
    if (s1 != st[OFF_CAT_SUM] || s2 != st[OFF_CAT_SUM + 1]) {
        cat_have = 0;
        resync();
        return;
    }
    cat_ok = 1;
    call3(cat_parse, len);
    say("BAR CATALOG");
    hud_dirty = 1;
    if (screen == SCR_SHOP)
        call3(scr_draw, 0);
}

static void terrain(void)
{
    unsigned char base = fjt_frame[1];
    if (base != 0xFF && base != my_tv) {
        resync();
        return;
    }
    if (base == 0xFF && my_tv != 0xFF && fjt_frame[4] == 0 && fjt_frame[5] == 0)
        my_tv = 0xFF;
    call2(fx_terrain, 0);
    if (fjt_frame[3] & G_LAST)
        my_tv = fjt_frame[2];
}

static void script(void)
{
    unsigned char sid = fjt_frame[1], seg = fjt_frame[2], fl = fjt_frame[3];
    unsigned int off = fjt_frame[4] | (fjt_frame[5] << 8);
    unsigned char n = fjt_flen - 6;
    if (sid == played_sid)
        return;
    if ((play_on || seg_whole) && sid == cur_sid && seg == cur_seg)
        return;                 /* (sent again after a resync: we have it) */
    if (play_on)
        call4(fx_stop, 0);      /* (a new shot while we were still playing the last: its end) */
    if (sid != cur_sid || seg != cur_seg || seg_whole) {
        cur_sid = sid;
        cur_seg = seg;
        seg_whole = 0;
    }
    if (off + n > SCRIPT_BUF)
        return;
    sb_put(off, fjt_frame + 6, n);
    if (fl & S_LAST_FRAME) {
        seg_len = off + n;
        seg_flags = fl;
        seg_whole = 1;
        seg_sid = sid;
        seg_no = seg;
    }
}

static void error(void)
{
    static const char *const e[] = { "The server said no.", "That room is not on the server.",
        "The server speaks another version of the game.", "The room is full.",
        "The server cannot draw for this screen." };
    unsigned char c = fjt_frame[1];
    msg(e[c < 5 ? c : 0]);
    if (c == ERR_NO_ROOM || c == ERR_FULL) {
        p_room[0] = 0;
        nstate = N_ROOMS;
        fjt_send(SC_LIST, 0, 0);
    }
    screen = SCR_NONE;
    show(SCR_MSG);
}

static void on_frame(void)
{
    unsigned char a;
    switch (fjt_frame[0]) {
    case CS_PATCH:
        patch();
        break;
    case CS_COMMIT:
        memcpy(st, stb, STATE_SIZE);
        have_state = 1;
        a = fjt_frame[1];
        if (a && a == act_pend)
            act_pend = 0;
        if (nstate == N_ROOMS)
            nstate = N_PLAY;
        on_state();
        cat_check();
        break;
    case CS_ROOM:
        call3(scr_room, 0);
        break;
    case CS_ERROR:
        error();
        break;
    case CS_CATALOG:
        catalog();
        if (have_state)
            cat_check();
        break;
    case CS_TERRAIN:
        terrain();
        break;
    case CS_SCRIPT:
        script();
        break;
    }
}

/*---------------------------------------------------------------- the keys */
static void aim_send(void)
{
    act_args[0] = ang;
    act_args[1] = (unsigned char)pow_;
    act_args[2] = pow_ >> 8;
    act(ACT_AIM, 3);
    aim_dirty = 0;
    aim_at = frames;
}

static void fire(void)
{
    act_args[0] = ang;
    act_args[1] = (unsigned char)pow_;
    act_args[2] = pow_ >> 8;
    act_args[3] = weapon;
    act_args[4] = guide;
    act_args[5] = guide == I_NONE ? NO_SEAT : target;
    act(ACT_FIRE, 6);
    aim_dirty = 0;
#ifdef BAR_TEST
    {
        char *p = put(line, "BAR FIRE ");
        p = num(p, ang);
        *p++ = ' ';
        p = num(p, pow_);
        *p++ = ' ';
        num(p, weapon);
        say(line);
    }
#endif
}

static unsigned char __fastcall__ owned(unsigned char i)
{
    return i == 0 || st[OFF_INV + i];
}

static void next_weapon(void)
{
    unsigned char i, w = weapon;
    for (i = 0; i < N_WEAPONS; ++i) {
        if (++w >= N_WEAPONS)
            w = 0;
        if (owned(w))
            break;
    }
    weapon = w;
    act_args[0] = w;
    act(ACT_WEAPON, 1);
}

static unsigned char __fastcall__ usable(unsigned char i)
{
    return (i == I_BATTERY || i == I_PARACHUTE || i == I_IMPACT_FUSE || (i >= I_DEFLECTOR && i <= I_SUPER_DEFLECTOR))
        && st[OFF_INV + i];
}

static void next_item(void)
{
    unsigned char i, it = item_sel == I_NONE ? I_FUEL : item_sel;
    char *p;
    for (i = 0; i < 12; ++i) {
        if (++it > I_IMPACT_FUSE)
            it = I_FUEL;
        if (usable(it))
            break;
    }
    if (!usable(it)) {
        item_sel = I_NONE;
        msg("No items to use: the shop sells them.");
        return;
    }
    item_sel = it;
    call3(cat_name, it);
    p = put(msgline, "Item: ");
    p = put(p, iname);
    p = put(p, " x");
    p = num(p, st[OFF_INV + it]);
    put(p, " (U uses it)");
    hud_dirty = 1;
}

static void next_guide(void)
{
    unsigned char i, g = guide == I_NONE ? I_HEAT_SEEKER - 1 : guide, s;
    char *p;
    for (i = 0; i < 6; ++i) {
        if (++g > I_AUTOPILOT) {
            g = I_NONE;
            break;
        }
        if (st[OFF_INV + g])
            break;
    }
    guide = g;
    if (g == I_NONE) {
        msg("No guidance.");
        return;
    }
    if (target >= SEATS || target == me || !tk[target].alive)
        for (s = 0; s < SEATS; ++s)
            if (s != me && tk[s].alive && tk[s].kind) {
                target = s;
                break;
            }
    call3(cat_name, g);
    p = put(msgline, iname);
    p = put(p, " at ");
    if (target < SEATS)
        seatname(p, target);
    put(msgline + strlen(msgline), " (T: another)");
    hud_dirty = 1;
}

static void next_target(void)
{
    unsigned char i, s = target;
    for (i = 0; i < SEATS; ++i) {
        if (++s >= SEATS)
            s = 0;
        if (s != me && tk[s].alive && tk[s].kind)
            break;
    }
    target = s;
    if (guide != I_NONE) {
        guide = guide - 1 < I_HEAT_SEEKER ? I_NONE : guide - 1;
        next_guide();
    }
}

static void quit(void)
{
    unsigned int t0;
    if (fjt_state == FJT_OPEN) {
        fjt_send(SC_BYE, 0, 0);
        t0 = frames;
        while (frames - t0 < 60) {
            net_poll();
            fjt_poll();
        }
    }
#ifdef BAR_TEST
    {
        void t_bar_end(void);
        t_bar_end();
    }
#endif
    quit_now();
}

static void __fastcall__ aim_key(unsigned char k)
{
    unsigned char step;
    unsigned int maxp = me < SEATS ? tk[me].energy * 10u : 1000;
    step = fast > 8 ? 5 : 1;
    switch (k) {
    case KEY_LEFT:
        ang = ang + step > 180 ? 180 : ang + step;
        break;
    case KEY_RIGHT:
        ang = ang < step ? 0 : ang - step;
        break;
    case KEY_UP:
        pow_ += step * 10;
        if (pow_ > maxp)
            pow_ = maxp;
        break;
    case KEY_DOWN:
        pow_ = pow_ < step * 10u ? 0 : pow_ - step * 10;
        break;
    default:
        return;
    }
    aim_dirty = 1;
    tk[me].ang = ang;
    fx_tanks(1);
    hud_dirty = 1;
}

void __fastcall__ bar_key(unsigned char k)
{
    unsigned char arrow = (keyDataMods & KEYM_ARROW) != 0 || k == KEY_UP || k == KEY_DOWN || k == KEY_RIGHT;
    if (k == last_key && frames - key_at < 8)
        ++fast;
    else
        fast = 0;
    last_key = k;
    key_at = frames;
    if (k == KEY_ESC || ((k == 'q' || k == 'Q') && screen != SCR_SHOP)) {
        quit();
        return;
    }
    if (screen != SCR_FIELD) {
        if (k == 'n' || k == 'N') {
            if (screen == SCR_ROOMS && ask_name())
                hud_dirty = 1;
            return;
        }
        call3(scr_key, k);
        return;
    }
    if (can_aim()) {
        if (arrow && (k == KEY_LEFT || k == KEY_RIGHT || k == KEY_UP || k == KEY_DOWN)) {
            aim_key(k);
            return;
        }
        switch (k) {
        case ' ':
        case CR:
            fire();
            return;
        case 'w':
        case 'W':
        case KEY_TAB:
            next_weapon();
            return;
        case 'g':
        case 'G':
            next_guide();
            return;
        case 't':
        case 'T':
            next_target();
            return;
        case 'z':
        case 'Z':
        case 'x':
        case 'X':
            if (!st[OFF_INV + I_FUEL]) {
                msg("No fuel: the shop sells it.");
                return;
            }
            act_args[0] = k == 'x' || k == 'X';
            act(ACT_DRIVE, 1);
            return;
        }
    }
    if (me < SEATS && (can_aim() || st[OFF_PHASE] == PH_DEFENSE)) {
        if (k == 'i' || k == 'I') {
            next_item();
            return;
        }
        if ((k == 'u' || k == 'U') && item_sel != I_NONE && usable(item_sel)) {
            act_args[0] = item_sel;
            act(ACT_USE, 1);
            return;
        }
    }
    if (k == CR && (st[OFF_PHASE] == PH_DEFENSE || st[OFF_PHASE] == PH_ROUNDEND)) {
        act(ACT_DONE, 0);
        msg("Ready.");
    }
}

static void keys(void)
{
    bar_key(keyData);
}

static void press(void)
{
    if (screen != SCR_FIELD && (mouseData & 0x80) == 0)
        call3(scr_press, 0);
}

/*---------------------------------------------------------------- the main loop */
static void __fastcall__ fail(const char *s)
{
    nstate = N_FAIL;
    msg(s);
    screen = SCR_NONE;
    show(SCR_MSG);
#ifdef BAR_TEST
    {
        void t_bar_fail(void);
        t_bar_fail();
    }
#endif
}

static void loop(void)
{
    unsigned char i, r;
#ifdef BAR_TEST
    static unsigned char lst = 0xFF;
    if (nstate != lst) {
        char *p = put(line, "BAR NSTATE ");
        p = num(p, nstate);
        *p++ = ' ';
        p = num(p, net_state());
        *p++ = ' ';
        p = num(p, fjt_rx);
        *p++ = ' ';
        p = num(p, fjt_frames);
        *p++ = ' ';
        p = num(p, fjt_bad);
        *p++ = ' ';
        num(p, screen);
        say(line);
        lst = nstate;
    }
#endif
    net_poll();
    switch (nstate) {
    case N_MODEM:
        if (no_card) {
            fail("No Wi-Fi modem card was found: the game needs the network.");
            break;
        }
        if (net_state() == NET_FAULT) {
            fail("The Wi-Fi modem did not answer.");
            break;
        }
        if (net_state() != NET_READY)
            break;
        if (fjt_open(p_host, p_port)) {
            fail("Could not connect to the game's server.");
            break;
        }
        nstate = N_DIAL;
        msg("Connecting to the game's server...");
        break;
    case N_DIAL:
        fjt_poll();
        if (fjt_state == FJT_ENDED) {
            fail("Could not connect to the game's server: is the Wi-Fi on?");
            break;
        }
        if (fjt_state != FJT_OPEN)
            break;
        say("BAR OPEN");
        if (p_room[0]) {
            hello();
            nstate = N_PLAY;
            msg("Sitting down...");
        } else {
            fjt_send(SC_LIST, 0, 0);
            nstate = N_ROOMS;
            msg("Asking for the rooms...");
        }
        ping_at = frames;
        break;
    case N_ROOMS:
    case N_PLAY:
        for (i = 0; i < 12; ++i) {
            r = fjt_poll();
            if (r == FJT_FRAME)
                on_frame();
            else if (r == FJT_BAD)
                resync();
            else
                break;
            if (play_on)
                break;          /* (the script's frames come first) */
        }
        if (fjt_state == FJT_ENDED) {
            fail("The connection to the game's server was lost.");
            break;
        }
        if (seg_whole && !play_on && !play_ended) {
            if (screen != SCR_FIELD)
                show(SCR_FIELD);
            if (!field_shown)
                show(SCR_FIELD);
            call4(fx_play, 0);
#ifdef BAR_TEST
            {
                char *p = put(line, "BAR SEG ");
                p = num(p, seg_sid);
                *p++ = ' ';
                p = num(p, seg_no);
                *p++ = ' ';
                p = num(p, seg_len);
                p = put(p, " at ");
                num(p, frames);
                say(line);
            }
#endif
        }
        if (play_on)
            call4(fx_step, 0);
        else if (fx_busy || sound_on)
            call4(fx_tick, 0);
        if (play_ended) {
            static unsigned char d[3];
            play_ended = 0;
            seg_whole = 0;
            d[0] = seg_sid;
            d[1] = seg_no;
            d[2] = fjt_taken;
            fjt_send(SC_DONE, d, 3);
            fjt_credit_mark();
            if (seg_flags & S_LAST_SEG) {
                played_sid = seg_sid;
#ifdef BAR_TEST
                num(put(line, "BAR PLAYED at "), frames);
                say(line);
#endif
            }
            seg_len = 0;
        }
        if (aim_dirty && frames - aim_at > 12 && can_aim())
            aim_send();
        act_again();
        if (frames - fjt_last_tx > 600)
            fjt_send(SC_PING, 0, 0);    /* (the server hangs up after 35 s of silence) */
        break;
    }
    if (vr_canvas_back()) {             /* (back from Alt+Tab: the picture, the palette and the sprites' pictures again) */
        call2(fx_init, 0);
        call2(fx_palette, 0);
        band(C_PANEL);
        field_shown = 0;
        hud_dirty = 1;
        if (screen != SCR_FIELD)
            call3(scr_draw, 0);
    }
    if (screen == SCR_FIELD && !field_shown && !play_on)
        show(SCR_FIELD);
    if (hud_dirty && (frames - hud_at > 6 || !play_on))
        hud();
#ifdef BAR_TEST
    {
        void t_bar_tick(void);
        t_bar_tick();
    }
#endif
}

void bar_start(void)
{
    call3(cfg_load, 0);
    call2(fx_init, 0);
    call2(fx_palette, 0);
    band(C_PANEL);
    fxr_y = FIELD_TOP;
    fxr_h = FIELD_H;
    fxr_c = C_PAPER;
    fx_rect(0);
    appMain = VR_FN(loop);
    keyVector = VR_FN(keys);
    otherPressVec = VR_FN(press);
#ifdef BAR_TEST
    {
        void t_bar_start(void);
        t_bar_start();
    }
#endif
    screen = SCR_MSG;
    msg("FujiBarrage: starting the Wi-Fi modem...");
    call3(scr_draw, 0);
    if (!p_name[0] && !ask_name()) {
        quit_now();
        return;
    }
    nstate = N_MODEM;
}

#ifdef BAR_TEST
/* the test's view (tests/barrage_play.c) */
unsigned char *t_me = &me, *t_ang = &ang, *t_weapon = &weapon, *t_cat_ok = &cat_ok, *t_played = &played_sid;
unsigned int *t_pow = &pow_;
unsigned char t_can_aim(void)
{
    return can_aim();
}
#endif
