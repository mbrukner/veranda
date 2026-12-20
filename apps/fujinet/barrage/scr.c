/* FujiBarrage on Veranda: the screens over the field's place (overlay 3;
   bar.h): the server's rooms, the waiting room, the shop with its 33
   weapons and 15 items (the CATALOG's names, prices and bundles), the
   game's end; and the CATALOG read into the items' table. Text in the
   kernel's 1 bpp screen over the canvas's paper; the selected row a
   canvas band.
   MIT licence (see LICENSE). */
#include <string.h>
#include "bar.h"
#include "../common/fjtcp.h"

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")
#pragma data-name ("OVL3DATA")
#pragma bss-name ("OVL3BSS")

#define SEAT(s) (st + OFF_SEATS + (s) * SEAT_SIZE)
#define ROW0 56                 /* the lists' first row (canvas pixels) */
#define ROWH 10

/*---------------------------------------------------------------- the settings and the join file */
static void __fastcall__ copyn(char *d, const char *s, unsigned char max, char stop)
{
    unsigned char n = 0;
    while (*s && *s != stop && *s != '\r' && *s != '\n' && n < max)
        d[n++] = *s++;
    d[n] = 0;
}

/* "tcp://host:port/..." or "host:port": into p_host, p_port */
static void __fastcall__ hostport(const char *u)
{
    const char *p;
    unsigned int v = 0;
    if (!memcmp(u, "tcp://", 6))
        u += 6;
    copyn(p_host, u, sizeof p_host - 1, ':');
    p = strchr(p_host, '/');
    if (p)
        p_host[p - p_host] = 0;
    p = strchr(u, ':');
    if (p) {
        for (++p; *p >= '0' && *p <= '9'; ++p)
            v = v * 10 + (*p - '0');
        if (v)
            p_port = v;
    }
}



unsigned char __fastcall__ name_ok(const char *s)
{
    unsigned char n = 0;
    char c;
    while ((c = *s++) != 0) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' '))
            return 0;
        ++n;
    }
    return n > 0 && n <= NAME_LEN;
}

unsigned char __fastcall__ cfg_load(unsigned int a_)
{
    char *b = (char *)stb;              /* (main RAM: the kernel reads files there) */
    char *p;
    unsigned char own = 0;              /* barrage= names the server */
    (void)a_;
    strcpy(p_host, "fujinet.online");
    if (readf(0, b, STATE_SIZE)) {
        for (p = b; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : 0) {
            if (!memcmp(p, "name=", 5)) {
                copyn(p_name, p + 5, NAME_LEN, 0);
                while (p_name[0] && p_name[strlen(p_name) - 1] == ' ')
                    p_name[strlen(p_name) - 1] = 0;
                if (!name_ok(p_name))
                    p_name[0] = 0;
            } else if (!memcmp(p, "barrage=", 8) && p[8] > ' ') {
                hostport(p + 8);
                own = 1;
            }
        }
    }
    if (readf(1, b, 100)) {
        fdel_join();
        if (!memcmp(b, "tcp://", 6)) {
            if (!own)
                hostport(b);
            p = strstr(b, "table=");
            if (p)
                copyn(p_room, p + 6, ROOM_LEN, '&');
        }
    }
    return 0;
}

/*---------------------------------------------------------------- the CATALOG */
/* (the items' table: low.c, main RAM: overlay 3 is full) */
extern unsigned int it_off[N_ITEMS];    /* its name (length first), in the data bank */
extern unsigned char it_kind[N_ITEMS], it_arms[N_ITEMS], it_bundle[N_ITEMS];
extern unsigned long it_price[N_ITEMS];
extern unsigned char cat_n;

unsigned char __fastcall__ cat_parse(unsigned int len)
{
    unsigned int o = SCRIPT_BUF + 4, end = SCRIPT_BUF + len;
    unsigned char i, np = sb_byte(SCRIPT_BUF + 3), ni = sb_byte(SCRIPT_BUF + 1);
    for (i = 0; i < np; ++i)
        o += 1 + sb_byte(o);
    if (ni > N_ITEMS)
        ni = N_ITEMS;
    for (i = 0; i < ni && o < end; ++i) {
        it_kind[i] = sb_byte(o);
        it_arms[i] = sb_byte(o + 1);
        it_bundle[i] = sb_byte(o + 2);
        it_price[i] = sb_byte(o + 3) | ((unsigned int)sb_byte(o + 4) << 8) | ((unsigned long)sb_byte(o + 5) << 16);
        it_off[i] = o + 6;
        o += 7 + sb_byte(o + 6);
    }
    cat_n = i;
    return 0;
}

unsigned char __fastcall__ cat_name(unsigned int i)
{
    unsigned char n, k, c, up = 1;
    if (i >= cat_n) {
        strcpy(iname, i ? "Item " : "Mini Missile");
        if (i)
            num(iname + 5, i);
        return 0;
    }
    n = sb_byte(it_off[i]);
    if (n > sizeof iname - 1)
        n = sizeof iname - 1;
    for (k = 0; k < n; ++k) {
        c = sb_byte(it_off[i] + 1 + k);
        if (c >= 'A' && c <= 'Z' && !up)
            c += 32;
        up = c == ' ';
        iname[k] = c;
    }
    iname[n] = 0;
    return 0;
}

/*---------------------------------------------------------------- drawing */
static char line[64];
static unsigned char shown;             /* the screen drawn last */
static unsigned int last_sum;

static void __fastcall__ crect(unsigned char y, unsigned char h, unsigned char c)
{
    fxr_x = 0;
    fxr_w = 320;
    fxr_y = y;
    fxr_h = h;
    fxr_c = c;
    fx_rect(0);
}

static void body(void)
{
    crect(FIELD_TOP, FIELD_H, C_PAPER);
    clr(0, FIELD_TOP, 319, 239);
}

static char *__fastcall__ put(char *p, const char *s)
{
    strcpy(p, s);
    return p + strlen(p);
}

static char *__fastcall__ seatname(char *p, unsigned char s)
{
    unsigned char i;
    char c;
    char prev = ' ';
    for (i = 0; i < NAME_LEN && (c = SEAT(s)[P_NAME + i]) != 0; ++i) {
        if (prev != ' ' && c >= 'A' && c <= 'Z')
            c += 32;
        *p++ = c;
        prev = c;
    }
    *p = 0;
    return p;
}

static char *__fastcall__ money(char *p, unsigned long v)
{
    *p++ = '$';
    return num(p, v);
}

/*---------------------------------------------------------------- the rooms */
#define NROOM 10
static char r_id[NROOM][ROOM_LEN + 1], r_name[NROOM][13];
static unsigned char r_people[NROOM], r_phase[NROOM], r_round[NROOM], nroom, rsel;

unsigned char __fastcall__ scr_room(unsigned int a)
{
    unsigned char i = fjt_frame[1], n = fjt_frame[2];
    (void)a;
    if (!n) {
        nroom = 0;
        strcpy(msgline, "The server has no rooms open.");
        hud_dirty = 1;
        return 0;
    }
    if (i >= NROOM)
        return 0;
    memcpy(r_id[i], fjt_frame + 3, ROOM_LEN);
    r_id[i][ROOM_LEN] = 0;
    memcpy(r_name[i], fjt_frame + 11, 12);
    r_name[i][12] = 0;
    r_people[i] = fjt_frame[23];
    r_phase[i] = fjt_frame[25];
    r_round[i] = fjt_frame[26];
    if (i >= nroom)
        nroom = i + 1;
    if (i + 1 >= n || i + 1 >= NROOM) {
        screen = SCR_ROOMS;
        shown = 0xFF;
        scr_draw(0);
        strcpy(msgline, "Pick a room: Up/Down, Return sits down. N: your name");
        hud_dirty = 1;
    }
    return 0;
}

static void rooms(void)
{
    unsigned char i, y;
    char *p;
    txt(8, ROW0 - 14, "The rooms on the FujiBarrage server:");
    for (i = 0; i < nroom; ++i) {
        y = ROW0 + i * 12;
        crect(y, 11, i == rsel ? C_SEL : C_PAPER);
        txt(12, y + 1, r_name[i]);
        p = num(line, r_people[i]);
        put(p, r_people[i] == 1 ? " person" : " people");
        txt(120, y + 1, line);
        if (!r_phase[i])
            put(line, "waiting");
        else {
            p = put(line, "round ");
            num(p, r_round[i]);
        }
        txt(200, y + 1, line);
    }
    put(line, "As ");
    strcat(line, p_name);
    txt(8, 226, line);
}

static void join(void)
{
    if (rsel >= nroom)
        return;
    strcpy(p_room, r_id[rsel]);
    hello();
    nstate = N_PLAY;
    strcpy(msgline, "Sitting down...");
    hud_dirty = 1;
}

/*---------------------------------------------------------------- the waiting room */
static const char *const tiers[8] = { "rookie", "gunner", "ricochet", "lobber", "tactician", "sniper",
    "deadeye", "wildcard" };

static void wait_room(void)
{
    unsigned char s, y = ROW0, n = 0, host = st[OFF_HOST], me = st[OFF_MY_SEAT];
    char *p;
    p = put(line, "Waiting room: ");
    put(p, p_room);
    txt(8, ROW0 - 14, line);
    for (s = 0; s < SEATS; ++s) {
        if (SEAT(s)[P_KIND] == KIND_EMPTY)
            continue;
        crect(y - 1, 10, TANKC(s));
        p = seatname(line, s);
        if (SEAT(s)[P_KIND] == KIND_BOT) {
            p = put(p, " (bot, ");
            p = put(p, tiers[SEAT(s)[P_TIER] & 7]);
            put(p, ")");
        } else if (s == me)
            put(p, " (you)");
        if (s == host)
            strcat(line, " - host");
        txt(12, y, line);
        y += 12;
        ++n;
    }
    p = num(line, 2 + st[OFF_SETTINGS + 16]);
    p = put(p, " tanks, ");
    p = num(p, 1 + st[OFF_SETTINGS + 17]);
    put(p, st[OFF_SETTINGS + 17] ? " rounds; bots take the empty seats" : " round; bots take the empty seats");
    if (st[OFF_ROOM_FLAGS] & ROOM_PEOPLE)
        put(line, "A room for people only: two are needed to start");
    txt(8, 196, line);
    if (me < SEATS && host == me)
        txt(8, 210, "You are the host: press Return to start the game.");
    else if (host < SEATS) {
        p = put(line, "Waiting for ");
        p = seatname(p, host);
        put(p, " to start the game.");
        txt(8, 210, line);
    }
    (void)n;
}

/*---------------------------------------------------------------- the shop */
static unsigned char page, sel;
static const unsigned char pfirst[3] = { 0, 17, N_WEAPONS };
static const unsigned char plast[3] = { 17, N_WEAPONS, N_ITEMS };

static void shop_head(void)
{
    char *p;
    clr(0, FIELD_TOP, 319, FIELD_TOP + 11);
    p = put(line, page < 2 ? "Weapons " : "Items ");
    p = num(p, page + 1);
    p = put(p, "/3   ");
    p = money(p, *(unsigned long *)(st + OFF_CASH));
    if (st[OFF_TIMER]) {
        p = put(p, "   ");
        p = num(p, st[OFF_TIMER]);
        put(p, " s");
    }
    txt(8, FIELD_TOP + 2, line);
}

static void shop_row(unsigned char i)
{
    unsigned char y = ROW0 - 4 + (i - pfirst[page]) * ROWH, have = st[OFF_INV + i];
    char *p;
    crect(y, ROWH, i == sel ? C_SEL : C_PAPER);
    clr(0, y, 319, y + ROWH - 1);
    cat_name(i);
    txt(8, y + 1, iname);
    if (i == 0) {
        txt(130, y + 1, "always");
        return;
    }
    if (have) {
        p = put(line, "x");
        num(p, have);
        txt(130, y + 1, line);
    }
    if (i >= cat_n)
        return;
    if (it_arms[i] > st[OFF_SETTINGS + 23]) {
        txt(170, y + 1, "(not at this table)");
        return;
    }
    p = num(line, it_bundle[i]);
    p = put(p, " for ");
    money(p, it_price[i]);
    txt(170, y + 1, line);
}

static void shop(void)
{
    unsigned char i;
    if (sel < pfirst[page] || sel >= plast[page])
        sel = pfirst[page];
    shop_head();
    for (i = pfirst[page]; i < plast[page]; ++i)
        shop_row(i);
    clr(0, 222, 319, 239);
    if (st[OFF_MY_SEAT] < SEATS && (SEAT(st[OFF_MY_SEAT])[P_FLAGS] & PF_DONE))
        txt(8, 226, "Done: waiting for the others...");
    else
        txt(8, 226, "B buy  S sell  Tab page  Return done");
}

static void __fastcall__ buy(unsigned char act_)
{
    act_args[0] = sel;
    act_args[1] = act_ == ACT_SELL && sel < cat_n ? it_bundle[sel] : 1;
    act(act_, 2);
#ifdef BAR_TEST
    {
        char *p = put(line, act_ == ACT_BUY ? "BAR BUY " : "BAR SELL ");
        num(p, sel);
        say(line);
    }
#endif
}

static void __fastcall__ pick(unsigned char i)
{
    unsigned char o = sel;
    sel = i;
    shop_row(o);
    shop_row(sel);
}

/*---------------------------------------------------------------- the game's end */
static void over(void)
{
    unsigned char s, k, best, y = ROW0, done[SEATS];
    unsigned int sc, bsc;
    char *p;
    txt(8, ROW0 - 14, "The game is over. Wins and score:");
    memset(done, 0, sizeof done);
    for (k = 0; k < SEATS; ++k) {
        best = NO_SEAT;
        bsc = 0;
        for (s = 0; s < SEATS; ++s) {
            if (done[s] || SEAT(s)[P_KIND] == KIND_EMPTY)
                continue;
            sc = SEAT(s)[P_SCORE] | (SEAT(s)[P_SCORE + 1] << 8);
            if (best == NO_SEAT || SEAT(s)[P_WINS] > SEAT(best)[P_WINS]
                || (SEAT(s)[P_WINS] == SEAT(best)[P_WINS] && sc > bsc)) {
                best = s;
                bsc = sc;
            }
        }
        if (best == NO_SEAT)
            break;
        done[best] = 1;
        crect(y - 1, 10, TANKC(best));
        p = seatname(line, best);
        txt(12, y, line);
        p = num(line, SEAT(best)[P_WINS]);
        put(p, SEAT(best)[P_WINS] == 1 ? " win" : " wins");
        txt(120, y, line);
        num(line, bsc * 10UL);
        txt(200, y, line);
        y += 12;
    }
    txt(8, 210, "The waiting room comes back soon. Esc quits.");
}

/*---------------------------------------------------------------- the screens */
static void title(void)
{
    txt(8, ROW0, "FujiBarrage: artillery at the FujiNet Game System's");
    txt(8, ROW0 + 10, "tables, with players on Atari, Apple II, CoCo, MS-DOS");
    txt(8, ROW0 + 20, "and more. A game by the FujiNet community; this");
    txt(8, ROW0 + 30, "client is Veranda's own.");
    txt(8, ROW0 + 50, "Arrows aim, Space fires, W picks a weapon, I and U");
    txt(8, ROW0 + 60, "pick and use an item, G and T guidance and its target,");
    txt(8, ROW0 + 70, "Z and X drive (with fuel). Esc leaves the table.");
}

unsigned char __fastcall__ scr_draw(unsigned int a)
{
    (void)a;
    body();
    shown = screen;
    last_sum = 0xFFFF;
    switch (screen) {
    case SCR_ROOMS:
        rooms();
        break;
    case SCR_WAIT:
        wait_room();
        break;
    case SCR_SHOP:
        shop();
        break;
    case SCR_OVER:
        over();
        break;
    default:
        title();
    }
    last_sum = fjt_sum(st, OFF_TIMER) + fjt_sum(st + OFF_TIMER + 1, STATE_SIZE - OFF_TIMER - 1);
    return 0;
}

/* a new STATE: what changed drawn again */
unsigned char __fastcall__ scr_state(unsigned int a)
{
    unsigned int sum = fjt_sum(st, OFF_TIMER) + fjt_sum(st + OFF_TIMER + 1, STATE_SIZE - OFF_TIMER - 1);
    (void)a;
    if (shown != screen || (sum != last_sum && screen != SCR_SHOP)) {
        scr_draw(0);
        return 0;
    }
    if (screen == SCR_SHOP) {
        if (sum != last_sum)
            shop();
        else
            shop_head();
        last_sum = sum;
    }
    return 0;
}

unsigned char __fastcall__ scr_key(unsigned int k)
{
    unsigned char kk = k;
    switch (screen) {
    case SCR_ROOMS:
        if (kk == KEY_UP && rsel) {
            --rsel;
            scr_draw(0);
        } else if (kk == KEY_DOWN && rsel + 1 < nroom) {
            ++rsel;
            scr_draw(0);
        } else if (kk == CR)
            join();
        return 1;
    case SCR_WAIT:
        if (kk == CR && st[OFF_HOST] == st[OFF_MY_SEAT]) {
            act(ACT_START, 0);
            strcpy(msgline, "Starting the game...");
            hud_dirty = 1;
        }
        return 1;
    case SCR_SHOP:
        if (kk == KEY_UP && sel > pfirst[page])
            pick(sel - 1);
        else if (kk == KEY_DOWN && sel + 1 < plast[page])
            pick(sel + 1);
        else if (kk == KEY_TAB || kk == KEY_RIGHT || kk == KEY_LEFT) {
            page = kk == KEY_LEFT ? (page ? page - 1 : 2) : (page + 1) % 3;
            sel = pfirst[page];
            shop();
        } else if (kk == 'b' || kk == 'B')
            buy(ACT_BUY);
        else if (kk == 's' || kk == 'S')
            buy(ACT_SELL);
        else if (kk == CR) {
            act(ACT_DONE, 0);
            say("BAR SHOP DONE");
        }
        return 1;
    case SCR_OVER:
        if (kk == CR)
            act(ACT_DONE, 0);
        return 1;
    }
    return 0;
}

unsigned char __fastcall__ scr_press(unsigned int a)
{
    unsigned int x = mouseXPos, y = mouseYPosW;
    unsigned char i;
    (void)a;
    switch (screen) {
    case SCR_ROOMS:
        if (y < ROW0 || y >= ROW0 + nroom * 12)
            return 0;
        i = (y - ROW0) / 12;
        if (i == rsel)
            join();
        else {
            rsel = i;
            scr_draw(0);
        }
        return 1;
    case SCR_WAIT:
        return scr_key(CR);
    case SCR_SHOP:
        if (y >= 222) {
            if (x < 40)
                buy(ACT_BUY);
            else if (x < 84)
                buy(ACT_SELL);
            else if (x < 140)
                scr_key(KEY_TAB);
            else
                scr_key(CR);
            return 1;
        }
        if (y < ROW0 - 4)
            return 0;
        i = pfirst[page] + (y - (ROW0 - 4)) / ROWH;
        if (i < plast[page])
            pick(i);
        return 1;
    }
    return 0;
}
