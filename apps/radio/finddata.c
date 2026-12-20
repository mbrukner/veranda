/*
 * finddata.c -- Veranda Radio's overlay 6 (DECISIONS V1080-V1089): the
 * public station directory (radio-browser.info) asked for MP3 stations,
 * its answer read as it comes, and the user's own list of stations
 * (/DOCUMENTS/STATIONS.TXT) added to and taken from. find.c (overlay 5)
 * is the window; they share the variables of net.h (main RAM, menus.c).
 *
 * The answer is the directory's CSV (half its JSON's size): a line of the
 * columns' names, then a station a line, some 600 bytes each, 37 columns
 * of which 6 are kept. It is parsed a byte at a time into one field's
 * buffer and one station's record; the records go into RAM banks, 256
 * bytes each. HTTP/1.0: the answer ends when the connection closes, or at
 * its length when the head gives one (a short answer's does). Plain
 * HTTP: the directory speaks it, and no TLS is needed for a public list.
 *
 * One modem carries either a station's stream or the directory's answer:
 * a search stops the music (the window says so).
 *
 * Every wait ends: the modem not ready 40 s, a connection 20 s, silence
 * 15 s; then the other server once, then the reason in the status bar.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include <vrsave.h>
#include "../sysui/sysui.h"
#include "net.h"

#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVERLAY6")
#pragma bss-name ("OVL6BSS")
#pragma data-name ("OVL6DATA")

extern signed char sock;                /* (net.c's, main RAM) */
extern char host[64];
extern const char t_tmp[], t_list[], t_docs[], t_root[];

#define LIMIT 25                        /* stations asked for at a time (15 KB) */

static const char *const servers[2] = { "de1.api.radio-browser.info", "all.api.radio-browser.info" };
static unsigned char srv, tried;        /* the server asked; 1: the other one was asked before it */
static unsigned int ft;                 /* the step's start, or the answer's last byte (eng_ticks) */
static unsigned char part, plen, psent; /* the request's piece under way */

/* the answer */
static unsigned int hstat;              /* the head: the status; the body's length, if it says */
static unsigned char haslen;
static unsigned long length, came;      /* came: the body's bytes so far */
static unsigned char inbody, heads, cut;/* heads: the line of names read */
static unsigned char col, inq, wasq, over;
static char fld[160];
static unsigned char fi;
static unsigned int total;              /* stations of this search received (kept or not): More's offset */
static unsigned char rows, left_out;    /* of this page */
static unsigned char any;               /* something of the line under way came */

#define NK 6
static const char *const want[NK] = { "name", "url", "url_resolved", "country", "bitrate", "hls" };
static unsigned char at[NK];            /* each one's column, 0xFF none */
static struct fstation rec;
static unsigned char bad;               /* this line's station cannot be played */

static unsigned long number(const char *p)
{
    unsigned long v = 0;
    while (*p >= '0' && *p <= '9')
        v = v * 10 + (*p++ - '0');
    return v;
}

static void say(const char *m) { strcpy(fmsg, m); }     /* (79 characters at most) */

static void sock_close(void)
{
    if (sock >= 0) {
        net_close(sock);
        sock = -1;
    }
    if (op == OP_FIND)
        op = OP_NONE;
}

static void done(const char *m)
{
    sock_close();
    fstate = F_IDLE;
    say(m);
    LOG("RD FIND END", fmsg);
}

/*---------------------------------------------------------------
  the request, a piece at a time through buf
 ---------------------------------------------------------------*/
static char *enc(char *p, const char *s)
{
    static const char hx[] = "0123456789ABCDEF";
    unsigned char c;
    while ((c = *s++) != 0) {
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '.')
            *p++ = c;
        else {
            *p++ = '%';
            *p++ = hx[c >> 4];
            *p++ = hx[c & 15];
        }
    }
    *p = 0;
    return p;
}

/* "&key=" and what was typed in field i, UTF-8, %xx; nothing typed: nothing */
static void arg(const char *key, unsigned char i)
{
    char t[FQ_MAX], *s = t;
    unsigned char n;
    strcpy(t, fq[i]);
    for (n = strlen(t); n && t[n - 1] == ' ';)
        t[--n] = 0;
    while (*s == ' ')
        ++s;
    buf[0] = 0;
    if (!*s)
        return;
    if (i == 1) {                       /* a country: its two letters, or part of its name */
        n = strlen(s);
        if (n == 3 && !((s[0] ^ 'u') & 0xDF) && !((s[1] ^ 's') & 0xDF) && !((s[2] ^ 'a') & 0xDF))
            s[n = 2] = 0;
        if (n == 2) {
            key = "&countrycode=";
            if (!((s[0] ^ 'u') & 0xDF) && !((s[1] ^ 'k') & 0xDF))
                strcpy(s, "GB");
        }
    }
    strcpy((char *)buf, key);
    asc_p = s;                          /* (on the C stack: main RAM) */
    far2(net_bank, utf8_g);
    enc((char *)buf + strlen(key), ln);
}

static void piece(void)
{
    char *p = (char *)buf;
    switch (part) {
    case 0:
        strcpy(p, "GET /csv/stations/search?codec=MP3&hidebroken=true&limit=25&offset=");
        p = ui_num(p + strlen(p), total);
        strcpy(p, fsort == 1 ? "&order=name" : fsort == 2 ? "&order=bitrate&reverse=true" : "&order=votes&reverse=true");
        break;
    case 1: arg("&name=", 0); break;
    case 2: arg("&country=", 1); break;
    case 3: arg("&tag=", 2); break;
    case 4:
        strcpy(p, " HTTP/1.0\r\nHost: ");
        strcat(p, host);
        strcat(p, "\r\nUser-Agent: VerandaRadio/1.1\r\nConnection: close\r\n\r\n");
        break;
    }
    plen = strlen((char *)buf);
    psent = 0;
}

/*---------------------------------------------------------------
  the search's steps
 ---------------------------------------------------------------*/
static void page_start(void)
{
    hstat = 0;
    haslen = 0;
    came = 0;
    memset(at, 0xFF, sizeof at);
    inbody = heads = cut = 0;
    col = inq = wasq = over = fi = any = 0;
    rows = left_out = 0;
    bad = 0;
    memset(&rec, 0, sizeof rec);
}

static void begin(const char *m)
{
    page_start();
    say(m);
    fstate = F_WAIT;
    ft = eng_ticks;
}

static void fail(const char *m)
{
    fmore = fn_n != 0;                  /* (the page can be asked for again) */
    done(m);
}

/* this server did not give an answer: the other one, once */
static void no_answer(void)
{
    sock_close();
    LOG("RD FIND NO ANSWER", host);
    if (tried) {
        fail("The station directory does not answer. Try again later.");
        return;
    }
    tried = 1;
    srv ^= 1;
    begin("No answer yet: asking the directory's other server...");
}

static void count_msg(char *p)
{
    p = ui_num(p, fn_n);
    strcpy(p, fn_n == 1 ? " station" : " stations");
}

void fd_search(void)
{
    unsigned char music = rstate != R_OFF;
    if (fstate)
        fd_cancel();
    if (farg && !fmore)
        return;
    if (!net_on) {
        say("No Wi-Fi card: the station directory is on the internet.");
        return;
    }
    if (!res_bank) {
        for (fn_max = FRES_BANKS; fn_max && !(res_bank = BankAlloc(fn_max)); fn_max >>= 1)
            ;
        fn_max <<= 5;
        if (!res_bank) {
            say("Not enough memory for the list of stations.");
            return;
        }
    }
    if (music)
        radio_stop();
    if (!farg) {
        fn_n = 0;
        total = 0;
    }
    fmore = 0;
    tried = 0;
    LOG("RD FIND START", 0);
    begin(music ? "Searching (the music stops for it)..." : "Searching...");
}

void fd_cancel(void)
{
    char t[40];
    if (!fstate)
        return;
    strcpy(t, "Search stopped. ");
    count_msg(t + 16);
    fmore = fn_n != 0;                  /* (what came stays; More asks on from there) */
    done(t);
}

/* a page read to its end, or (cut) as far as it came */
static void page_done(void)
{
    char t[80], *p = t;
    if (any || inq || (haslen && came < length))        /* (the rest of the answer is missing) */
        cut = 1;
    /* (no station at all: the directory's answer is empty, its length 0,
       without even the line of names. Else no line of names: not the
       directory's: a sign-in page, an error, nothing) */
    if ((cut && !rows) || (!heads && !(hstat == 200 && haslen && !length))) {
        no_answer();
        return;
    }
    fmore = cut || rows >= LIMIT;
    if (!fn_n)
        strcpy(t, fmore ? "None of these can be played here. More looks on." :
               "No stations found. Try fewer or shorter words.");
    else {
        count_msg(p);
        p += strlen(p);
        if (fn_n >= fn_max) {
            fmore = 0;
            strcpy(p, ", as many as fit: search for fewer.");
        } else if (cut)
            strcpy(p, ". The answer was cut short: More asks for the rest.");
        else if (left_out) {
            strcpy(p, " (");
            p = ui_num(p + 2, left_out);
            strcpy(p, fmore ? " left out: not playable). More: the next." : " left out: not playable here).");
        } else
            strcpy(p, fmore ? ". More gets the next." : rows ? ". That is all of them." : ". There are no more.");
    }
    done(t);
}

/*---------------------------------------------------------------
  the answer, a byte at a time
 ---------------------------------------------------------------*/
/* fld, UTF-8, as the set's bytes into d (n with its 0): [ ] made ( ),
   control characters made spaces, spaces at the start or doubled left out;
   the letters and digits in it */
static unsigned char text(char *d, unsigned char n)
{
    unsigned char c, k = 0, i = 0, g = 0;
    asc_p = strcpy(ln, fld);
    far2(net_bank, near_g);
    for (; (c = ln[k]) != 0 && i < n - 1; ++k) {
        if (c < ' ' || c == 0xA0)
            c = ' ';
        if (c == 0x7F || (c == ' ' && (!i || d[i - 1] == ' ')))
            continue;
        if (c == '[')
            c = '(';
        if (c == ']')
            c = ')';
        d[i++] = c;
        if ((c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || c > 0xA0)
            ++g;
    }
    while (i && d[i - 1] == ' ')
        --i;
    d[i] = 0;
    return g;
}

/* can fld be a station's line in STATIONS.TXT? */
static unsigned char address_ok(void)
{
    unsigned char i;
    if (over || fi < 12 || fi > FURL_MAX || (strncmp(fld, "http://", 7) && strncmp(fld, "https://", 8)))
        return 0;
    for (i = 0; i < fi; ++i)
        if ((unsigned char)fld[i] <= ' ' || (unsigned char)fld[i] > 126)
            return 0;
    return 1;
}

/* a column ended */
static void field(void)
{
    unsigned char k;
    char *p;
    fld[fi] = 0;
    for (k = 0; k < NK; ++k) {
        if (!heads) {
            if (!strcmp(fld, want[k]))
                at[k] = col;
            continue;
        }
        if (at[k] != col)
            continue;
        switch (k) {
        case 0:
            if (!text(rec.name, sizeof rec.name))
                rec.name[0] = 0;        /* (no letter the set has: the address's host, below) */
            break;
        case 1:
            if (address_ok())
                strcpy(rec.url, fld);
            break;
        case 2:                         /* (where it led when the directory last looked) */
            if (!rec.url[0] && address_ok())
                strcpy(rec.url, fld);
            break;
        case 3:
            p = fld;
            if (!strncmp(p, "The ", 4))
                memmove(fld, fld + 4, strlen(fld + 4) + 1);
            if (!strncmp(fld, "United ", 7) && (p = strchr(fld + 7, ' ')) != 0)
                *p = 0;                 /* (United States, United Kingdom) */
            text(rec.country, sizeof rec.country);
            break;
        case 4:
            rec.rate = (unsigned int)number(fld);
            break;
        case 5:
            if (fld[0] == '1')
                bad = 1;
            break;
        }
    }
    fi = over = 0;
    ++col;
}

/* a line ended: a station into the results' banks, page fn_n */
static void line_end(void)
{
    char *p;
    unsigned char i;
    if (!heads) {
        heads = at[0] != 0xFF && (at[1] != 0xFF || at[2] != 0xFF);
        if (!heads)
            cut = 1;                    /* (not the directory's answer) */
    } else {
        ++rows;
        ++total;
        if (bad || !rec.url[0])
            ++left_out;
        else if (fn_n < fn_max) {
            if (!rec.name[0]) {
                p = strchr(rec.url, ':') + 3;
                for (i = 0; p[i] && p[i] != '/' && p[i] != ':' && i < 39; ++i)
                    rec.name[i] = p[i];
                rec.name[i] = 0;        /* (the name's question marks after it) */
            }
            BankCopy(&rec, (void *)(0xA000 + ((unsigned int)(fn_n & 31) << 8)), 256, fd_bank, res_bank + (fn_n >> 5));
            ++fn_n;
        }
        memset(&rec, 0, sizeof rec);
        bad = 0;
    }
    col = 0;
    any = 0;
}

static void csv(char c)
{
    any = 1;
    if (inq) {
        if (c != '"')
            goto put;
        inq = 0;                        /* (the end, unless another follows) */
        wasq = 1;
        return;
    }
    if (c == '"') {
        inq = 1;
        if (wasq) {                     /* "" in quotes: one */
            wasq = 0;
            goto put;
        }
        return;
    }
    wasq = 0;
    if (c == ',') {
        field();
        return;
    }
    if (c == '\n') {
        field();
        line_end();
        return;
    }
    if (c == '\r')
        return;
put:
    if (fi < sizeof fld - 1)
        fld[fi++] = c;
    else
        over = 1;
}

/* the head's lines, in fld, small letters: the status of the first, the
   body's length when there is one; an empty line ends it */
static void head(char c)
{
    char *p;
    if (c == '\n') {
        fld[fi] = 0;
        if (!fi)
            inbody = 1;
        else if (!hstat) {
            hstat = 1;
            if ((p = strchr(fld, ' ')) != 0)
                hstat = (unsigned int)number(p + 1);
        } else if (!strncmp(fld, "content-length: ", 16)) {
            length = number(fld + 16);
            haslen = 1;
        }
        fi = 0;
    } else if (c != '\r' && fi < 40)
        fld[fi++] = c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static void answer(void)
{
    unsigned char k;
    unsigned int i;
    int n;
    for (k = 0; k < 4; ++k) {           /* (1 KB a pass: the pointer and the keys go on) */
        n = net_read(sock, buf, sizeof buf);
        if (n == NET_ECLOSED) {
            page_done();
            return;
        }
        if (n < 0) {
            cut = 1;
            page_done();
            return;
        }
        if (!n)
            break;
        ft = eng_ticks;
        for (i = 0; i < (unsigned int)n; ++i) {
            if (inbody)
                ++came;
            if (!inbody) {
                head(buf[i]);
                if (inbody && hstat != 200) {
                    no_answer();        /* (busy, or moved: the other server) */
                    return;
                }
            } else {
                csv(buf[i]);
                if (cut) {              /* (its first line is not the columns' names) */
                    no_answer();
                    return;
                }
            }
        }
        if (inbody && haslen && came >= length) {       /* (all of it: not waiting for the close) */
            page_done();
            return;
        }
        net_poll();
    }
    if ((unsigned int)(eng_ticks - ft) > 900) {
        cut = 1;
        page_done();
    }
}

void fd_poll(void)
{
    unsigned char st;
    unsigned int el = eng_ticks - ft;
    int n;
    if (!fstate)
        return;
    if (net_state() == NET_FAULT) {
        fail("The Wi-Fi modem does not answer.");
        return;
    }
    if (fstate == F_WAIT) {
        if (net_state() == NET_READY && !hq_on && fw != FW_UNKNOWN && op == OP_NONE) {
            op = OP_FIND;
            net_tls = 0;
            strcpy(host, servers[srv]);
            sock = net_open(host, 80);
            part = 0;
            piece();
            fstate = F_DIAL;
            ft = eng_ticks;
            LOG("RD FIND ASK", host);
            if (sock < 0)
                fail("The modem did not take the request.");
        } else if (el > 2400)
            fail("The Wi-Fi modem does not answer.");
        return;
    }
    if (fstate == F_DIAL) {
        st = net_sock(sock);
        if (st == NET_FAILED || el > 1200) {
            no_answer();
            return;
        }
        if (st != NET_OPEN && st != NET_EOF)
            return;
        while (psent < plen || part < 4) {
            if (psent >= plen) {
                ++part;
                piece();
                continue;
            }
            n = net_write(sock, buf + psent, plen - psent);
            if (n <= 0)
                return;                 /* (its buffer full: the next pass) */
            psent += n;
        }
        fstate = F_READ;
        ft = eng_ticks;
        return;
    }
    answer();
}

/*---------------------------------------------------------------
  a station found: played, kept
 ---------------------------------------------------------------*/
/* result farg into rec; its text for STATIONS.TXT into buf: the length */
static unsigned char lines_of(void)
{
    char *p = (char *)buf;
    BankCopy((void *)(0xA000 + ((unsigned int)(farg & 31) << 8)), &rec, 256, res_bank + (farg >> 5), fd_bank);
    *p = '[';
    strcpy(p + 1, rec.name);
    strcat(p, "]\nradio ");
    strcat(p, rec.url);
    strcat(p, "\n");
    return strlen(p);
}

void fd_play(void)
{
    unsigned char n;
    if (farg >= fn_n)
        return;
    if (fstate)
        fd_cancel();
    n = lines_of();
    BankCopy(buf, (void *)0xA000, n + 1, 0, list_bank);
    far2(net_bank, found_g);
}

/* the user's list written again: the stations' text less its bytes
   a .. b - 1, then (add) lines_of's two lines. Whole under a temporary
   name first, its size read back, then in the old one's place (vr_commit:
   the old file never gone before the new one has its name): 0, or why not */
static const char *save(unsigned int a, unsigned int b, unsigned char add)
{
    unsigned char h, e = 0, last = '\n';
    unsigned int o, k, size = 0;
    if (ChDir((void *)t_docs)) {
        ChDir((void *)t_root);
        MkDir((void *)(t_docs + 1));
        if (ChDir((void *)t_docs))
            return "The card has no /DOCUMENTS folder, and none could be made.";
    }
    if (!st_mine) {                     /* (the text is the list Radio comes with: is there one of the user's it could not read?) */
        h = FOpen((void *)t_list, 'r');
        if (h >= 2 && h <= 4) {
            k = FSize(h);
            FClose(h);
            if (k)
                return "/DOCUMENTS/STATIONS.TXT cannot be read: it was not changed.";
        }
    }
    h = FOpen((void *)t_tmp, 'w');
    if (h < 2 || h > 4)
        return "The card cannot be written to: the list was not changed.";
    for (o = 0; o < st_len && !e; o += k) {
        if (o == a)
            o = b;
        k = (o < a ? a : st_len) - o;
        if (k > 256)
            k = 256;
        if (!k)
            break;
        BankCopy((void *)(0xA000 + o), buf, k, st_bank, 0);
        last = buf[k - 1];
        e = FWrite(h, buf, k);
        size += k;
    }
    if (add && !e) {
        k = 0;
        if (last != '\n' && last != '\r')
            buf[k++] = '\n';
        buf[k++] = '\n';
        e = FWrite(h, buf, k);
        size += k;
        k = lines_of();
        e |= FWrite(h, buf, k);
        size += k;
    }
    e |= FClose(h);
    if (!e) {
        h = FOpen((void *)t_tmp, 'r');
        e = h < 2 || h > 4;
        if (!e) {
            e = FSize(h) != size;
            FClose(h);
        }
    }
    if (e) {
        FDelete((void *)t_tmp);
        return "The card did not take the list (is it full?): it was not changed.";
    }
    e = vr_commit(t_tmp, t_list);
    if (e == VC_OK)
        return 0;
    if (e == VC_BAK)
        return "The card refused the new list: the old one is ~BAK.TMP in /DOCUMENTS.";
    FDelete((void *)t_tmp);
    return e == VC_RDONLY ? "Your list is locked (read-only): it was not changed." :
        "The card did not take the new list: the old one is as it was.";
}

void fd_add(void)
{
    const char *m;
    unsigned int o;
    unsigned char n;
    if (farg >= fn_n)
        return;
    if (fstate)
        fd_cancel();
    stations_read();                    /* (the file as it is now) */
    n = lines_of();
    for (o = 0; !at_end(st_bank, o);) {
        o = line_at(st_bank, o);
        if (!strncmp(ln, "radio ", 6) && !strcmp(ln + 6, rec.url)) {
            say("This station is in your list already.");
            return;
        }
    }
    if (n_st >= ST_MAX || st_len + n > 8180) {
        say("Your list of stations is full: remove one first.");
        return;
    }
    m = save(st_len, st_len, 1);
    if (m)
        say(m);
    else {
        strcpy(fmsg, "Added to your stations: ");
        strcat(fmsg, rec.name);
    }
    stations_read();
    LOG("RD ADD", fmsg);
}

/* station farg out of the list: its name's line to its last song (a note
   for the next station stays) */
void fd_remove(void)
{
    unsigned int o, a = 0xFFFF, b = 0;
    unsigned char i = 0;
    const char *m;
    stations_read();
    if (st_len >= 8191) {               /* (longer than Radio reads: never written back cut) */
        say("The list is too long for Radio to change it.");
        return;
    }
    for (o = 0; !at_end(st_bank, o);) {
        unsigned int here = o;
        o = line_at(st_bank, o);
        if (ln[0] == '[') {
            if (i++ == farg) {
                a = here;
                b = o;
            } else if (a != 0xFFFF)
                break;
        } else if (a != 0xFFFF && ln[0] != '#')
            b = o;
    }
    if (a == 0xFFFF)
        return;
    if (q_bank == st_bank) {            /* (its songs' places in the text move) */
        radio_stop();
        qn = 0;
        cur_st = 0xFF;
    }
    m = save(a, b, 0);
    say(m ? m : "Removed from your stations.");
    stations_read();
    LOG("RD REMOVE", fmsg);
}
