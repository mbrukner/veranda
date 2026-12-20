/*
 * net.c -- Veranda Radio's overlay 2 (radio.h says what is where):
 * the start, the stations, the network, a song's bytes to its player.
 *
 * A song comes one of four ways:
 *   - the modem's firmware (Veranda Zimodem's AT+VCHIP, veranda-zimodem's
 *     VCHIP.md): VGM, VGZ, a track of a ZIP, a ZSM; its reply (a header,
 *     the tags, ZSM's commands at the frame's rate) into the ring as the
 *     tick takes it: the main loop reads the socket only when the ring has
 *     room, so the modem sends only as fast as the music plays;
 *   - a ZSM on the web without the firmware: fetched (vrnet, HTTP/1.0,
 *     https by the modem's ATCS) straight into the ring, its own rate;
 *   - a MIDI file on the web: fetched whole into RAM banks (stock Zimodem
 *     is enough), then Melodius plays it;
 *   - a ZSM or MIDI file on the card: the same, read from the file.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include "../sysui/sysui.h"
#include "net.h"
#include <vrcs.h>

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVERLAY2")


unsigned char buf[256];          /* the sockets' and files' bytes (below $A000) */

/*---------------------------------------------------------------
  the ring (play.s reads it in the interrupt)
 ---------------------------------------------------------------*/


/* n bytes at offset off of the RAM banks from bank b */



/*---------------------------------------------------------------
  the stations: STATIONS.TXT whole in a RAM bank (8 KB at most)
 ---------------------------------------------------------------*/
unsigned char st_bank, list_bank, q_bank;
unsigned char n_st, cur_st = 0xFF, qn, cur_e, cur_t;
unsigned int st_len;
unsigned char st_mine;
#pragma bss-name ("OVL2BSS")           /* (V1050: overlay 2's alone: main RAM for vrresend.s) */
unsigned int q_off[Q_MAX];
unsigned char q_tracks[Q_MAX];
#pragma bss-name ("BSS")

/* the line at offset o of bank b into ln (its end of line off); the next
   line's offset */


/* a file into bank b ($A000, 8191 bytes at most, a 0 after it): its size, 0 none */

/* a path ("/MUSIC/SONG.ZSM") in CMD's syntax ("//MUSIC/:SONG.ZSM") into
   ln (main RAM: the kernel reads it there) */
static void cmd_path(const char *p)
{
    const char *e = strrchr(p, '/');
    unsigned char k = (unsigned char)(e - p);
    if (*p != '/' || !e) {
        strcpy(ln, p);
        return;
    }
    ln[0] = '/';
    memcpy(ln + 1, p, k + 1);
    ln[k + 2] = ':';
    strcpy(ln + k + 3, e + 1);
}

unsigned char o_stations(void)
{
    unsigned int o = 0, n;
    n_st = 0;
    cmd_path("/DOCUMENTS/STATIONS.TXT");
    n = file_to_bank(ln, st_bank);
    st_mine = 1;
    if (!n) {
        cmd_path("/VERANDA/STATIONS.TXT");
        n = file_to_bank(ln, st_bank);
        st_mine = 0;
    }
    st_len = n;
    if (!n)
        return 0;
    while (!at_end(st_bank, o) && n_st < ST_MAX) {
        unsigned int here = o;
        o = line_at(st_bank, o);
        if (ln[0] == '[')
            bput(list_bank, ST_OFF + 2 * n_st++, (unsigned char *)&here, 2);
    }
    LOG("RD STATIONS", 0);
    return n_st;
}

static unsigned char lower(unsigned char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

/* does s end with e (lower case, any case in s)? */
static unsigned char ends(const char *s, const char *e)
{
    unsigned char l = (unsigned char)strlen(s), m = (unsigned char)strlen(e), i;
    if (l < m)
        return 0;
    s += l - m;
    for (i = 0; i < m; ++i)
        if (lower(s[i]) != e[i])
            return 0;
    return 1;
}

unsigned char __fastcall__ kind_of(const char *s)
{
    char t[16];
    unsigned char l, i, web;
    if (!strncmp(s, "list ", 5))
        return K_LIST;
    if (!strncmp(s, "radio ", 6))      /* (V960) an internet radio station */
        return K_NET;
    web = !strncmp(s, "http://", 7) || !strncmp(s, "https://", 8);
    if (!web && s[0] != '/')
        return K_NONE;
    /* the name's end, before any ?query or #fragment */
    l = (unsigned char)strlen(s);
    for (i = 0; i < l && s[i] != '?' && s[i] != '#'; ++i)
        ;
    l = i > 15 ? 15 : i;
    memcpy(t, s + i - l, l);
    t[l] = 0;
    if (ends(t, ".mid") || ends(t, ".midi"))
        return web ? K_MID : K_LMID;
    if (ends(t, ".zsm"))
        return web ? K_ZSM : K_LZSM;
    if (ends(t, ".mod"))
        return K_MOD;
    return web ? K_CHIP : K_NONE;
}

void __fastcall__ q_text(unsigned char e)
{
    line_at(q_bank, q_off[e]);
}

/* station s's songs: the lines after its name to the next station */
static void queue_of(unsigned char b, unsigned int o)
{
    qn = 0;
    q_bank = b;
    while (!at_end(b, o) && qn < Q_MAX) {
        unsigned int here = o;
        o = line_at(b, o);
        if (ln[0] == '[')
            break;
        if (kind_of(ln) != K_NONE) {
            q_tracks[qn] = 0;
            q_off[qn++] = here;
        }
    }
}

/*---------------------------------------------------------------
  the network (vrnet) and what is under way on it
 ---------------------------------------------------------------*/
unsigned char net_on, fw;
char fw_line[48];
struct now now;
unsigned char rstate, paused, volume = 10, shuffle, song_no, said;
char msg[64];

unsigned char op, sub;
signed char sock = -1;
unsigned int ot;                 /* the step's start (eng_ticks) */
unsigned char sink, hops, pend, fails, boxed, retried, ffile = 0xFF;
unsigned long got, clen;
unsigned char mbank, mbanks;     /* a MIDI file's RAM banks */
unsigned char hdr[32];
unsigned int tagn;
unsigned char tg_t, tg_i;
char host[64];
unsigned char hdrn, zrate;
char url[164];
unsigned int reqp, pathp;
unsigned char rs, redir;
char slash[2] = "/";
unsigned int fail_t;
unsigned char seed = 0x5A;

static void say(unsigned char k, const char *m)
{
    said = k;
    if (m)
        strncpy(msg, m, sizeof msg - 1);
}

static void sock_close(void)
{
    if (sock >= 0) {
        net_close(sock);
        sock = -1;
    }
}


/* everything under way stopped, the music silent */
static void halt(void)
{
    sock_close();
    if (ffile != 0xFF) {
        FClose(ffile);
        ffile = 0xFF;
    }
    op = OP_NONE;
    pend = 0;
    if (pcm_bank)
        far2(http_bank, inet_halt);     /* (V960) the interrupt vrnet's again, the ring freed */
    eng_stop();
    mid_free();
}

/* the file's name: an address's last part (%xx decoded), a path's */
static void name_of(const char *s, char *d)
{
    const char *p = s, *q;
    unsigned char i = 0, c, web = !memcmp(s, "http", 4);
    unsigned int u;
    for (q = s; *q && *q != '?' && *q != '#'; ++q)
        if (*q == '/')
            p = q + 1;
    cs_dec_reset();
    while (p < q && i < 39) {
        c = *p++;
        if (c == '%' && p + 1 < q) {
            unsigned char h = p[0], l = p[1];
            h = h <= '9' ? h - '0' : (h | 32) - 'a' + 10;
            l = l <= '9' ? l - '0' : (l | 32) - 'a' + 10;
            c = (unsigned char)(h << 4 | l);
            p += 2;
        } else if (c == '_')
            c = ' ';
        if (web) {                      /* (V503) an address's name is UTF-8: the set's, else the letter */
            u = cs_dec(c);
            if (!u)
                continue;
            c = cs_near(u);
        }
        if (c >= 0xA0 && ui_fnt == FONT_UI)
            c = cs_ascii(c);            /* (no Gate Sans: the UI font has ASCII alone) */
        d[i++] = c;
    }
    d[i] = 0;
}

/* the song failed: why, then on to the next a moment later */
void failed_msg(void);
static void song_started(void);
static void start_song(void);
static void list_ready(void);
static void failed(const char *why)
{
    halt();
    ++fails;
    say(SAY_ERR, why);
    LOG("RD FAIL", why);
    rstate = R_TUNING;
    fail_t = eng_ticks | 1;
}

static const char *const vstat[] = { "", "The site answered with an error", "The modem could not reach the site",
    "Too large for the modem", "Not a music file the modem knows", "Nothing in it for the YM2151 or PSG",
    "The file is damaged", "The modem is short of memory", "No such track in the pack",
    "The modem did not take the request", "", "The site did not answer", "", "Stopped" };

static void vchip_start(void)
{
    char a[24];
    char *p;
    strcpy(a, "+VCHIP\"5952,1,");
    p = ui_num(a + 14, cur_t);
    *p = 0;
    sock = net_opencmd(a, strlen(url));
    op = OP_VCHIP;
    sub = 0;
    hdrn = 0;
    tagn = 0;
    reqp = 0;
    ot = eng_ticks;
    if (sock < 0)
        failed("The modem did not take the request");
}

/* the tags (six strings) into now.tag */

static void vchip_poll(void)
{
    unsigned char st = net_sock(sock);
    int n;
    unsigned int room, k;
    if (st == NET_FAILED) {
#ifdef RD_TEST
        {
            char e[8];
            ui_num(e, (unsigned char)-net_sockerr(sock));
            LOG("RD NETERR", e);
        }
#endif
        if (sub == 2 && prebuf && !retried) {  /* (lost before it plays: asked again, once) */
            retried = 1;
            start_song();
            return;
        }
        if (sub == 2) {                 /* (the connection lost while it plays: what came plays out) */
            sock_close();
            op = OP_NONE;
            rb_eof = 1;
            return;
        }
        failed("The modem did not take the request");
        return;
    }
    if (st != NET_OPEN && st != NET_EOF)
        return;
    if (reqp < strlen(url)) {
        n = net_write(sock, url + reqp, strlen(url) - reqp);
        if (n > 0)
            reqp += n;
        return;
    }
    room = sizeof buf;
    if (sub == 2) {
        room = ring_room();
        if (room > sizeof buf)
            room = sizeof buf;
        if (room < 64)
            return;
    }
    n = net_read(sock, buf, room);
    if (n == NET_ECLOSED) {
        sock_close();
        op = OP_NONE;
        if (sub < 2) {
            failed("The modem's reply was cut short");
            return;
        }
        rb_eof = 1;
        return;
    }
    if (n < 0) {
        failed("The connection broke");
        return;
    }
    k = 0;
    while (sub == 0 && k < (unsigned int)n) {
        hdr[hdrn++] = buf[k++];
        if (hdrn == 32) {
            if (hdr[0] != 'V' || hdr[1] != 'C') {
                failed("The modem's reply made no sense");
                return;
            }
            now.status = hdr[3];
            if (hdr[3]) {
                if (hdr[3] == 1) {
                    strcpy(msg, "The site answered ");
                    ui_num(msg + 18, hdr[28] | hdr[29] << 8);
                    failed(msg);
                } else
                    failed(hdr[3] < 14 && vstat[hdr[3]][0] ? vstat[hdr[3]] : "The modem could not play it");
                return;
            }
            now.kind = hdr[4];
            now.chips = hdr[5];
            memcpy(&now.ycl, hdr + 6, 4);
            memcpy(&now.scl, hdr + 10, 4);
            now.len = (*(unsigned long *)(hdr + 16) * 100UL) / RATE;
            now.track = hdr[25];
            now.tracks = hdr[26];
            if (hdr[26] && cur_e < qn)
                q_tracks[cur_e] = hdr[26];
            tagn = hdr[30] | hdr[31] << 8;
            tg_t = tg_i = 0;
            if (!tagn) {
                sub = 2;
                song_started();
            }
            hdrn = 0;
            sub = 1;
            eng_reset();
            st_step = 256;
        }
    }
    while (sub == 1 && k < (unsigned int)n) {
        unsigned char c = buf[k++];
        if (hdrn < tagn) {
            if (!c) {
                ++tg_t;
                tg_i = 0;
            } else if (tg_t < 6 && tg_i < 39)   /* (the firmware's: the set's bytes) */
                now.tag[tg_t][tg_i++] = c >= 0xA0 && ui_fnt == FONT_UI ? cs_ascii(c) : c;
            ++hdrn;
        }
        if (hdrn >= tagn) {
            sub = 2;
            song_started();
        }
    }
    if (sub == 2 && k < (unsigned int)n)
        ring_put(buf + k, n - k);
}

/*---------------------------------------------------------------
  files on the card
 ---------------------------------------------------------------*/
static unsigned char local_midi(const char *path)
{
    unsigned char fh;
    unsigned long size;
    cmd_path(path);
    fh = FOpen(ln, 'r');
    if (fh < 2 || fh > 4)
        return 1;
    FSize(fh);
    size = r0 | ((unsigned long)r1 << 16);
    if (size < 14 || size > 32UL * 8192) {
        FClose(fh);
        return 2;
    }
    mid_free();
    mbanks = (unsigned char)((size + 8191) >> 13);
    mbank = BankAlloc(mbanks);
    if (!mbank) {
        FClose(fh);
        return 2;
    }
    size = read_banks(fh, mbank, size);
    FClose(fh);
    return size ? 1 : midi_go() ? 3 : 0;
}

static void file_poll(void)
{
    unsigned int room = ring_room(), n;
    if (room < sizeof buf)
        return;
    n = FRead(ffile, buf, sizeof buf);
    if (n)
        ring_put(buf, n);
    if (n < sizeof buf) {
        FClose(ffile);
        ffile = 0xFF;
        op = OP_NONE;
        rb_eof = 1;
    }
}

/*---------------------------------------------------------------
  a song: started, playing, ended
 ---------------------------------------------------------------*/
unsigned char prebuf;

/* (V699) the first track's name (meta FF 03) as the song's title: the
   file's first 256 bytes (its first bank: Melodius has taken it) copied
   into buf, the name looked for in the first MTrk; printable ASCII, else
   '?'. None: the file's name (song_started) */
static void midi_title(void)
{
    unsigned char *m = buf, n, i, c;
    char *t = now.tag[T_TITLE];
    BankCopy((void *)0xA000, buf, 256, mbank, 0);
    if (memcmp(m, "MThd", 4) || m[4] | m[5] | m[6] || m[7] > 64)
        return;
    m += 8 + m[7];
    if (memcmp(m, "MTrk", 4))
        return;
    for (m += 8; m < buf + 253; ++m)
        if (m[0] == 0xFF && m[1] == 3 && (n = m[2]) != 0 && n < 128) {
            m += 3;
            for (i = 0; i < n && i < 39 && m + i < buf + 256; ++i) {
                c = m[i];
                t[i] = c >= 32 && c < 127 ? c : '?';
            }
            t[i] = 0;
            return;
        }
}

/* the song's bytes are coming: now playing filled in; a stream plays when
   the ring holds enough */
static void song_started(void)
{
    rstate = R_PLAY;
    sndOwner = 1;                       /* (DECISIONS V532: no Robot UI sounds meanwhile) */
    paused = 0;
    fails = 0;
    ++song_no;
    prebuf = eng_mode == E_STREAM;
    if (said == SAY_ERR)
        said = SAY_NONE;
    if (eng_mode == E_MIDI && mbank)    /* (V699) a MIDI file's own name for the song */
        midi_title();
    if (!now.tag[T_TITLE][0])
        strcpy(now.tag[T_TITLE], now.tag[T_FILE]);
    LOG("RD PLAY", now.tag[T_TITLE]);
}

static unsigned char rnd(void)
{
    seed ^= (unsigned char)eng_ticks;
    seed = (unsigned char)((seed << 1) ^ (seed & 0x80 ? 0x1D : 0));
    return seed;
}

/* entry cur_e, track cur_t: asked for */
static void start_song(void)
{
    unsigned char k;
    halt();
    memset(&now, 0, sizeof now);
    rstate = R_TUNING;
    fail_t = 0;
    if (cur_e >= qn) {
        rstate = R_OFF;
        return;
    }
    q_text(cur_e);
    k = kind_of(ln);
    strcpy(url, k == K_NET ? ln + 6 : ln);
    name_of(url, now.tag[T_FILE]);
    hops = 0;
    LOG("RD TUNE", url);
    if (k == K_MOD) {
        say(SAY_MOD, 0);
        failed("MOD stations come in a later version");
        return;
    }
    if (k == K_LMID || k == K_LZSM) {
        if (k == K_LMID) {
            k = local_midi(url);
            if (k) {
                failed(k == 2 ? "Not enough memory for the MIDI file" : "Cannot play the file");
                return;
            }
            strcpy(now.tag[T_SYSTEM], "MIDI, played by Melodius");
            song_started();
            return;
        }
        cmd_path(url);
        ffile = FOpen(ln, 'r');
        if (ffile < 2 || ffile > 4 || FRead(ffile, hdr, 16) != 16 || hdr[0] != 'z' || hdr[1] != 'm') {
            if (ffile >= 2 && ffile <= 4)
                FClose(ffile);
            ffile = 0xFF;
            failed("Cannot play the file");
            return;
        }
        zrate = hdr[12] ? hdr[12] : 60;
        eng_reset();
        st_step = (unsigned int)(((unsigned long)zrate * 25600UL) / RATE);
        op = OP_FILE;
        strcpy(now.tag[T_SYSTEM], "ZSM");
        song_started();
        return;
    }
    if (!net_on) {
        failed("No Wi-Fi card: only songs on the card play");
        return;
    }
    if (net_state() != NET_READY || hq_on || fw == FW_UNKNOWN || op == OP_FWQ) {
        pend = 1;                       /* (radio_poll starts it when the modem is ready) */
        return;
    }
    if (k == K_NET) {
        far2(http_bank, inet_start_g);  /* (V960) inet.c */
        return;
    }
    if (k == K_CHIP || (k == K_ZSM && fw == FW_VCHIP)) {
        if (fw != FW_VCHIP) {
            if (boxed) {               /* (the box once; then the status bar) */
                failed("Chip music needs the Veranda Zimodem firmware");
                return;
            }
            boxed = 1;
            halt();
            ++fails;
            say(SAY_FW, 0);
            strcpy(msg, "Chip music needs the Veranda Zimodem firmware");
            LOG("RD BOX FIRMWARE", 0);
            rstate = R_TUNING;
            fail_t = eng_ticks | 1;
            return;
        }
        vchip_start();
    } else if (k == K_ZSM) {
        strcpy(now.tag[T_SYSTEM], "ZSM");
        (sink = SK_ZSM, far2(http_bank, http_start_g));
    } else if (k == K_MID) {
        strcpy(now.tag[T_SYSTEM], "MIDI, played by Melodius");
        (sink = SK_MIDI, far2(http_bank, http_start_g));
    } else
        failed("Cannot play this address");
}

static void list_ready(void)
{
    unsigned char save = BANK;
    MAPBANK(list_bank);
    *((char *)0xA000 + (got > 0x1DFE ? 0x1DFE : (unsigned int)got)) = 0;
    MAPBANK(save);
    queue_of(list_bank, 0);
    LOG("RD LIST", 0);
    if (!qn) {
        failed("The station's list is empty");
        rstate = R_OFF;
        return;
    }
    cur_e = shuffle ? rnd() % qn : 0;
    cur_t = 1;
    start_song();
}

void o_tune(unsigned char s)
{
    unsigned int o;
    retried = 0;
    if (s >= n_st)
        return;
    halt();
    cur_st = s;
    fails = 0;
    o = line_at(st_bank, st_at(s));
    queue_of(st_bank, o);
    cur_e = 0;
    cur_t = 1;
    LOG("RD STATION", 0);
    if (qn && (q_text(0), kind_of(ln) == K_LIST)) {
        memset(&now, 0, sizeof now);
        strcpy(url, ln + 5);
        rstate = R_TUNING;
        if (!net_on) {
            failed("No Wi-Fi card: only songs on the card play");
            return;
        }
        hops = 0;
        if (net_state() != NET_READY || hq_on) {
            pend = 2;
            return;
        }
        (sink = SK_LIST, far2(http_bank, http_start_g));
        return;
    }
    if (!qn) {
        rstate = R_OFF;
        return;
    }
    if (shuffle)
        cur_e = rnd() % qn;
    start_song();
}

/* (V1080) the station found in the directory, "[Name]" and its line in
   list_bank, tuned in as a station of the list */
void found_g(void)
{
    retried = 0;
    halt();
    cur_st = ST_FOUND;
    fails = 0;
    queue_of(list_bank, line_at(list_bank, 0));
    cur_e = 0;
    cur_t = 1;
    LOG("RD FOUND", 0);
    start_song();
}

void o_next(signed char d)
{
    retried = 0;
    if (!qn)
        return;
    if (shuffle && d > 0) {
        cur_e = rnd() % qn;
        cur_t = q_tracks[cur_e] ? 1 + rnd() % q_tracks[cur_e] : 1;
    } else if (d > 0) {
        if (q_tracks[cur_e] > cur_t)
            ++cur_t;
        else {
            cur_e = (unsigned char)(cur_e + 1 >= qn ? 0 : cur_e + 1);
            cur_t = 1;
        }
    } else {
        if (cur_t > 1)
            --cur_t;
        else {
            cur_e = cur_e ? cur_e - 1 : qn - 1;
            cur_t = q_tracks[cur_e] ? q_tracks[cur_e] : 1;
        }
    }
    start_song();
}

void o_stop(void)
{
    halt();
    rstate = R_OFF;
    sndOwner = 0;
    paused = 0;
    ++song_no;
    LOG("RD STOP", 0);
}




/* every pass of the main loop */
void o_poll(void)
{
    if (hq_on == 2)
        far2(hq_bank, hq_left);         /* (V1090: the modem goes back to commands by itself) */
    if (net_on && !hq_on) {
        net_poll();
        if (net_state() == NET_FAULT && fw == FW_UNKNOWN)
            fw = FW_NONE;
        if (net_state() == NET_READY && fw == FW_UNKNOWN && op == OP_NONE)
            far2(http_bank, fw_ask);
    }
    switch (op) {
    case OP_FWQ: far2(http_bank, fw_poll); break;
    case OP_VCHIP: vchip_poll(); break;
    case OP_HTTP: far2(http_bank, http_poll); break;
    case OP_FILE: file_poll(); break;
    case OP_VMP3: far2(http_bank, inet_poll); break;
    }
    if (pend && op == OP_NONE && !hq_on && (fw != FW_UNKNOWN || !net_on || net_state() == NET_FAULT)) {
        if (net_on && net_state() == NET_FAULT) {
            pend = 0;
            failed("The Wi-Fi modem does not answer");
        } else if (pend == 2) {
            pend = 0;
            (sink = SK_LIST, far2(http_bank, http_start_g));
        } else {
            pend = 0;
            start_song();
        }
    }
    if (rstate == R_PLAY && !paused) {
        if (prebuf && eng_mode == E_STREAM && (ring_used() >= PREBUF || rb_eof)) {
            prebuf = 0;
            eng_volume(volume);
            eng_go();
            LOG("RD STREAM GO", 0);
        }
        if ((eng_mode == E_STREAM && st_end) || (eng_mode == E_MIDI && !eng_midi_playing())) {
            LOG("RD SONG END", 0);
            o_next(1);
        }
    }
    if (fail_t && (unsigned int)(eng_ticks - fail_t) > 150) {
        fail_t = 0;
        if (fails < qn && fails < 16)
            o_next(1);
        else {
            rstate = R_OFF;
            LOG("RD GIVE UP", 0);
        }
    }
}

/*---------------------------------------------------------------
  the start
 ---------------------------------------------------------------*/


/* (V1053) a tag's letters $A0-$FF made ASCII when the UI font has no
   others: cs_ascii is in this overlay (vrcs, VRCS_OVL=2), so inet.c
   (overlay 3) comes here through far2 with asc_p set */
char *asc_p;
void ascii_g(void)
{
    for (; *asc_p; ++asc_p)
        if ((unsigned char)*asc_p >= 0xA0)
            *asc_p = cs_ascii(*asc_p);
}

/* (V1080, for overlay 6, finddata.c) */
void near_g(void)
{
    char *d = asc_p;
    unsigned char c;
    unsigned int u;
    cs_dec_reset();
    while ((c = *asc_p++) != 0) {
        u = cs_dec(c);
        if (u)
            *d++ = cs_near(u);
    }
    *d = 0;
}

void utf8_g(void)
{
    char *d = ln;
    while (*asc_p)
        d += cs_utf8(*asc_p++, d);
    *d = 0;
}

/* (overlay 3's calls back: main.c's far) */
void failed_msg(void) { char m[64]; strcpy(m, msg); failed(m); }
void song_started_g(void) { song_started(); }
void list_ready_g(void) { list_ready(); }
