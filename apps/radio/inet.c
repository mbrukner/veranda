/*
 * inet.c -- Veranda Radio's internet radio (DECISIONS V960-V979), in
 * overlay 3 with http.c: a station's MP3 stream, which the optional
 * Veranda Zimodem firmware (1.1, its MP3.md) fetches, decodes and sends
 * as IMA ADPCM at VERA's rate: AT+VMP3"21,1:<n>", then the station's
 * address (n bytes), then its reply on the connection: a 32-byte header,
 * then records: 'A' and 256 bytes (an IMA block: 504 samples), 'T' a
 * title (ICY's StreamTitle), 'N' the station's name, 'R' the stream lost
 * and asked for again, 'E' the end and its status.
 *
 * The blocks go into pcm.s's ring (8 RAM banks, a block a page) through
 * the kernel's BankCopy (this runs in an overlay's bank); pcm.s decodes
 * them into VERA's FIFO from the interrupt. The reply is read only when
 * the ring has a page free, so the modem sends only as fast as the X16
 * plays (its 16 KB ring full, the station's TCP waits). Playing starts
 * with 1.5 s in the ring (24 blocks at 8 kHz, 48 at 16), and again so
 * after the ring ran dry. Paused: the blocks that come are dropped (a
 * station is live), the ring emptied when it plays again.
 *
 * (V1090) Two ways the reply comes. The fast link (hq.c, overlay 7): the
 * modem's line at 460,800 or 230,400 baud, the X16 asking for each piece:
 * VERA's rate 42 (16,021.7 Hz, 8,170 bytes a second). Where the modem has
 * no such link (VMP3 1.0) or it does not hold: vrnet at 57,600 baud and
 * VERA's rate 21 (8,010.9 Hz, 4,085 bytes a second of the line's 5,400 or
 * so; the polled 16C550 does not keep up with 115,200: V98, V880). There
 * one XON at a time (V213) carries 2,000-3,300 bytes a second with the
 * window being drawn (measured: gate radio's inet session), so while a
 * station plays vrnet's one XON ahead (vrahead.c, V210) is on (off again
 * when it stops): V213 turned it off for connections whose packets the
 * firmware's loop reads from a TLS socket (its pause stops a packet half
 * way on the line); AT+VMP3's connection is the firmware's own ring,
 * filled by its own task, which never holds the loop.
 *
 * (V1050-V1053) Nothing waits for ever: vrnet asks a packet lost or
 * damaged on the line again (net_resend_on, main.c); a link that breaks
 * anyway while the station plays is hung up and the station asked again
 * (three times in a row at most) while the ring plays on; 60 s with no
 * header, 45 s with nothing after it, vrnet's fault: the station stops
 * with the reason in the status bar.
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include <vrnet.h>
#include <vrser.h>
#include <vrcs.h>
#include "../sysui/sysui.h"
#include "net.h"

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVERLAY3")
#pragma bss-name ("OVL3BSS")
#pragma data-name ("OVL3DATA")

/* net.c's (main RAM) */
extern signed char sock;
extern unsigned char sub, hdrn, hdr[32];
extern unsigned int ot, reqp;
extern char url[164];
extern unsigned int pcm_hz;
#ifndef WIZFI360                        /* (the WizFi360 SDK has no vrahead.c) */
extern void (*net__ahead)(void);        /* (vrnet's: vrahead.c's one XON ahead while set) */
#endif


#define S_HDR  0
#define S_TYPE 1
#define S_AUD  2
#define S_LEN  3
#define S_TXT  4
#define S_ONE  5

static unsigned char ps;                /* the reply's parser */
static unsigned char rt, left, ti;
static unsigned int aleft;
static unsigned int bp, bn;             /* buf's bytes not taken yet */
static unsigned char wb, wp;            /* the page being written: the ring's bank (0-3), the page */
static unsigned char drop, was_paused, seen_dry, seen_vol, going, ended, tries;
static unsigned int prime;              /* (V1104) VERA's FIFO being filled before its rate is set: until when (0 not) */
static unsigned char pcm_fmt, abits = 0x20;     /* (V1105) the format VERA plays: 1 IMA4, 2 PCM8, 3 PCM16; its AUDIO_CTRL bit */
static unsigned int retry_t;            /* (an ERROR: asked again at this tick; 0 none) */
static unsigned int heard_t;            /* (V1050) the modem last sent a byte (or the ring was full) */
static unsigned char relinks, blocks;   /* (V1050) links lost and asked again; blocks taken since */
static unsigned char fast, rate, pre;   /* (V1090) the reply by hq.c's link; VERA's rate; pages before it plays */
static char tt[40];

static const unsigned char vol_ctrl[11] = { 0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15 };

static void failed(const char *why)
{
    strncpy(msg, why, sizeof msg - 1);
    far2(net_bank, failed_msg);
}

static void sock_close(void)
{
    if (sock >= 0) {
        net_close(sock);
        sock = -1;
    }
}

/* the ring empty, the decoder at its first page (pcm_on 0) */
static void ring_reset(void)
{
    asm("sei");
    pcm_on = 0;
    pcm_head = pcm_tail = 0;
    pcm_cb = pcm_bank;
    pcm_tp = PCM_P0;
    pcm_y = pcm_half = 0;
    asm("cli");
    wb = 0;
    wp = PCM_P0;
}

/* AT+VMP3: asked (again); by vrnet */
static void ask8(void)
{
    char a[16];
    fast = 0;
    net_ahead_on();                     /* (the stream at the line's rate: below) */
    strcpy(a, "+VMP3\"21,1");
    sock = net_opencmd(a, strlen(url));
    if (sock < 0)
        failed("The modem did not take the request");
}

/* (V1090) by the fast link, when there is one */
static void ask(void)
{
    ps = S_HDR;
    hdrn = 0;
    bp = bn = 0;
    reqp = 0;
    retry_t = 0;
    heard_t = eng_ticks;
    fast = 1;
    far2(hq_bank, hq_ask);
    if (hq_n)
        ask8();
}

/* (V1050) the link to the modem lost or its reply out of step: why, in
   words (the overruns the UART reported, for a report from a real card) */
static void link_why(signed char e)
{
    const char *m = e == NET_EIO ? "Data from the modem was lost" :
        e == NET_EBADCRC ? "Data from the modem came damaged" :
        e == NET_ETIMEOUT ? "The modem stopped answering" :
        e == NET_ECLOSED ? "The modem's reply was cut short" :
        e > 0 ? "The modem's reply made no sense" :
        "The connection to the modem broke";
    char *p = msg + strlen(strcpy(msg, m));
    if (ser_oe) {
        strcpy(p, " (overruns ");
        p = ui_num(p + 11, ser_oe);
        *p++ = ')';
        *p = 0;
    }
}

/* (V1050) the link lost: before the header, the request failed; while the
   station plays, the connection hung up (ATH: the firmware stops its
   stream) and the station asked again a second later, what is in the
   ring playing on; three times in a row, then the station stops */
static void relink(signed char e)
{
    link_why(e);
    sock_close();
    far2(hq_bank, hq_out);
    if (ps == S_HDR || ++relinks > 3) {
        if (ps == S_HDR && e == NET_ETIMEOUT)
            strcpy(msg, "The modem did not answer the request");
        far2(net_bank, failed_msg);
        return;
    }
    LOG("RD VMP3 RELINK", msg);
    strcpy(msg + strlen(msg), ": asking again");
    said = SAY_ERR;
    tries = 0;
    retry_t = eng_ticks | 1;
}

/* the station (url) asked for: the ring and its decoder, AT+VMP3 */
void inet_start_g(void)
{
    unsigned char i;
    pcm_nb = PCM_NB;
    if (!(pcm_bank = BankAlloc(PCM_NB)))
        pcm_bank = BankAlloc(pcm_nb = PCM_NB / 2);
    if (!pcm_bank) {
        failed("Not enough memory for internet radio");
        return;
    }
    pcm_pages = pcm_nb * (0xC0 - PCM_P0);
    for (i = 0; i < pcm_nb; ++i)        /* (pcm.s's decoder in every ring bank) */
        BankCopy((void *)0xA000, (void *)0xA000, (PCM_P0 - 0xA0) * 256U, inet_bank, pcm_bank + i);
    ring_reset();
    pcm_dry = seen_dry = 0;
    rate = pcm_fmt = 0;
    eng_reset();                        /* (the chips silent, st_ticks 0) */
    eng_mode = E_PCM;
    asm("sei");
    intFirstVector = VR_FN(pcm_irq);
    asm("cli");
    drop = was_paused = going = ended = 0;
    seen_vol = 0xFF;
    prime = 0;
    sub = 0;
    ot = eng_ticks;
    if (cur_st < n_st || cur_st == ST_FOUND) {
        st_name(cur_st);
        strncpy(now.tag[T_GAME], ln, 39);
    }
    strcpy(now.tag[T_SYSTEM], "Internet radio");
    tries = relinks = 0;
    op = OP_VMP3;
    LOG("RD VMP3", url);
    ask();
}

/* everything stopped (net.c's halt): the interrupt back to vrnet's, the
   ring freed */
void inet_halt(void)
{
#ifndef WIZFI360
    net__ahead = 0;                     /* (one XON at a time again) */
#endif
    far2(hq_bank, hq_out);              /* (V1090: the fast link ended, the line vrnet's) */
    asm("sei");
    pcm_on = 0;
    if (intFirstVector == VR_FN(pcm_irq))
        intFirstVector = VR_FN(SerIrq);
    asm("cli");
    *(volatile unsigned char *)0x9F3C = 0;      /* AUDIO_RATE: the DAC held */
    if (pcm_bank) {
        BankFree(pcm_bank);
        pcm_bank = 0;
    }
}

/* the header's status (not 0): why, in words (hq.c's: overlay 3 is full) */
static void vm_fail(void)
{
    far2(hq_bank, vm_why);
    far2(net_bank, failed_msg);
}

/* the header: the stream's form for now playing */
static unsigned char header(void)
{
    char *p;
    unsigned long hz;
    if (hdr[0] != 'V' || hdr[1] != 'M') {
        failed("The modem's reply made no sense");
        return 1;
    }
    now.status = hdr[3];
    if (hdr[3] == 7 && fast && !hq_down && (hq_rate != HQ_VRATE || hq_fmt != 1)) {    /* (VM_E_NOMEM) */
        /* (V1100, V1105: no room in the modem for the higher rate or the
           larger samples: 16 kHz 4-bit, said so) */
        hq_down = 1;
        far2(hq_bank, hq_out);
        strcpy(msg, "The modem has no room for that sound setting: 16 kHz 4-bit");
        LOG("RD VMP3 RATE", msg);
        said = SAY_ERR;
        ask();
        return 1;
    }
    if (hdr[3]) {
        vm_fail();
        return 1;
    }
    if (!hdr[4] || hdr[4] > 3 || hdr[5] < 16 || hdr[5] > 128) {       /* (V1105: 2 PCM8, 3 PCM16; to 128) */
        failed("The modem's reply made no sense");
        return 1;
    }
    pcm_hz = (unsigned int)(*(unsigned long *)(hdr + 6) / 100UL);
    if (rate != hdr[5] || pcm_fmt != hdr[4]) {      /* (V1092: 8 kHz after 16: what the ring holds is not at this rate; V1105: nor in this format) */
        ring_reset();
        rate = hdr[5];
        pcm_fmt = hdr[4];
        pcm_raw = pcm_fmt != 1;
        pcm_spp = hdr[18] | hdr[19] << 8;   /* (a page's samples: 504, 256, 128) */
        if (!pcm_spp)
            pcm_spp = 504;
        abits = pcm_fmt == 2 ? 0 : 0x20;    /* (AUDIO_CTRL: 8-bit for PCM8) */
        /* (samples an interrupt at most: 32 at 16-24 kHz IMA4, 64 above;
           PCM's bytes 255) */
        pcm_n = pcm_raw ? 255 : rate > 64 ? 64 : rate > 30 ? 32 : 10;
        pre = rate > 30 ? 48 : 24;
    }
    p = now.tag[T_SYSTEM];
    strcpy(p, "Internet radio, MP3 ");
    p = ui_num(p + 20, hdr[16] | hdr[17] << 8);
    strcpy(p, " kbps");
    /* the chips line: the source and what VERA plays */
    hz = *(unsigned long *)(hdr + 10);
    p = now.tag[T_DATE];
    p = ui_num(p, (unsigned int)(hz / 1000));
    if (hz % 1000) {
        *p++ = '.';
        *p++ = '0' + (unsigned char)((hz % 1000) / 100);
    }
    strcpy(p, hdr[14] == 2 ? " kHz stereo, played at " : " kHz mono, played at ");
    p = ui_num(p + strlen(p), (pcm_hz + 500) / 1000);
    strcpy(p, pcm_fmt == 2 ? " kHz, 8-bit" : pcm_fmt == 3 ? " kHz, 16-bit" : " kHz");
    if (rstate != R_PLAY)               /* (V1050: not again after a relink) */
        far2(net_bank, song_started_g);
    LOG("RD VMP3 HEADER", now.tag[T_SYSTEM]);
    return 0;
}

/* a text record ended */
static void text_done(void)
{
    char *t = now.tag[rt == 'T' ? T_TITLE : T_GAME];
    tt[ti] = 0;
    if (ti) {
        strcpy(t, tt);
        if (ui_fnt == FONT_UI) {        /* (V1053: the firmware's set's bytes; ASCII without Gate Sans,
                                           by overlay 2's cs_ascii: called from here it ran into this
                                           overlay's code) */
            asc_p = t;
            far2(net_bank, ascii_g);
        }
        ++song_no;                      /* (the window shows it again) */
    }
    if (rt == 'T')
        LOG("RD TITLE", tt);
    else if (ti)
        LOG("RD NAME", tt);
}

/* the bytes in buf[bp..bn): what can be taken now */
static void take(void)
{
    unsigned char c;
    unsigned int k;
    while (bp < bn) {
        switch (ps) {
        case S_HDR:
            hdr[hdrn++] = buf[bp++];
            if (hdrn == 32) {
                if (header())
                    return;
                ps = S_TYPE;
            }
            break;
        case S_TYPE:
            rt = buf[bp];
            if (rt == 'A') {
                drop = paused;
                if (!drop && (unsigned char)(pcm_head - pcm_tail) >= pcm_pages)
                    return;             /* (the ring full: the record waits in buf) */
                aleft = 256;
                ps = S_AUD;
                if (said == SAY_ERR && going) {
                    said = SAY_NONE;    /* (connected again) */
                }
            } else if (rt == 'T' || rt == 'N')
                ps = S_LEN;
            else if (rt == 'R' || rt == 'E')
                ps = S_ONE;
            else {
                relink(1);              /* (V1050: out of step: asked again) */
                return;
            }
            ++bp;
            break;
        case S_AUD:
            k = bn - bp > aleft ? aleft : bn - bp;
            if (!drop)
                BankCopy(buf + bp, (void *)(((unsigned int)wp << 8) + (256 - aleft)), k, 0, pcm_bank + wb);
            bp += k;
            aleft -= k;
            if (!aleft) {
                ps = S_TYPE;
                if (!++blocks)
                    relinks = 0;        /* (V1050: 256 blocks, 16 s, since the last relink) */
                if (!drop) {
                    ++pcm_head;         /* (one byte: the interrupt sees it whole) */
                    if (++wp == 0xC0) {
                        wp = PCM_P0;
                        if (++wb == pcm_nb)
                            wb = 0;
                    }
                }
            }
            break;
        case S_LEN:
            left = buf[bp++];
            ti = 0;
            ps = S_TXT;
            if (!left) {
                text_done();
                ps = S_TYPE;
            }
            break;
        case S_TXT:
            c = buf[bp++];
            if (ti < 39)                /* (the firmware's: the set's bytes) */
                tt[ti++] = c;
            if (!--left) {
                text_done();
                ps = S_TYPE;
            }
            break;
        case S_ONE:
            c = buf[bp++];
            ps = S_TYPE;
            if (rt == 'R') {
                strcpy(msg, "The station's stream broke: asking again");
                said = SAY_ERR;
                LOG("RD VMP3 AGAIN", 0);
            } else {
                ended = 1;
                LOG("RD VMP3 END", 0);
                if (c) {
                    hdr[3] = c;
                    hdr[26] = 0;
                    vm_fail();
                } else
                    failed("The station stopped sending");
                return;
            }
            break;
        }
    }
}

/* (V1090) hq_n, less than 0: what the fast link says */
static void hq_said(void)
{
    if (hq_n == HQ_NONE)
        ask8();
    else if (hq_n == HQ_BUSY)
        failed("The modem is busy, or not on the Wi-Fi");
    else if (hq_n == HQ_END)
        relink(NET_ECLOSED);
    else {                              /* (lost, or left on purpose: at once, the ring playing on) */
        if (hq_n == HQ_LOST)
            said = SAY_ERR;
        ask();
    }
}

/* every pass of the main loop while a station is asked for */
void inet_poll(void)
{
    unsigned char st, v;
    int n;
    if (retry_t) {                      /* (ERROR: asked again a second later) */
        if ((unsigned int)(eng_ticks - retry_t) > 60)
            ask();
        return;
    }
    if (net_state() == NET_FAULT) {     /* (V1050: vrnet gave up on the modem: no socket ends by itself) */
        failed("The Wi-Fi modem stopped answering");
        return;
    }
    if ((unsigned int)(eng_ticks - heard_t) > (ps == S_HDR ? 3600U : 2700U)) {
        failed(ps == S_HDR ? "The station did not answer" : "The stream stopped");
        return;                         /* (V1050: 60 s for the header, 45 s with nothing after it) */
    }
    if (fast)
        goto play;
    st = net_sock(sock);
    if (st == NET_FAILED) {
        if (net_sockerr(sock) == NET_ERR && ps == S_HDR && !hdrn) {
            /* ERROR: the firmware without AT+VMP3, or the station before
               this one not yet ended in the modem (its task stops at the
               next block): asked again 4 times, a second apart */
            sock_close();
            if (++tries < 5) {
                retry_t = eng_ticks | 1;
                LOG("RD VMP3 BUSY", 0);
                return;
            }
            failed("Internet radio needs Veranda Zimodem 1.2 on the modem");
            return;
        }
        relink(net_sockerr(sock));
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
play:
    /* the volume, pause, the ring run dry, playing (again); (V1104) the
       volume 0 until VERA plays */
    v = paused || !pcm_on || prime ? 0 : vol_ctrl[volume];
    if (v != seen_vol) {
        seen_vol = v;
        *(volatile unsigned char *)0x9F3B = abits | v;      /* AUDIO_CTRL: 16-bit mono (8-bit: PCM8), the volume */
    }
    if (paused && !was_paused) {
        was_paused = 1;
        asm("sei");
        pcm_on = 0;
        asm("cli");
        *(volatile unsigned char *)0x9F3C = 0;
        LOG("RD PCM PAUSE", 0);
    }
    if (!paused && was_paused) {        /* (playing again: the ring emptied, the stream from now) */
        was_paused = 0;
        if (ps == S_AUD)
            drop = 1;                   /* (a block begun before: dropped) */
        ring_reset();
    }
    if (pcm_dry != seen_dry) {
        seen_dry = pcm_dry;
        if (pcm_on) {
            asm("sei");
            pcm_on = 0;
            asm("cli");
            ++st_under;
            LOG("RD PCM DRY", 0);
            if (fast) {                 /* (V1093: the line too slow: the next rate down) */
                far2(hq_bank, hq_dry);
                if (hq_n) {
                    hq_said();
                    return;
                }
            }
        }
    }
    if (!pcm_on && rstate == R_PLAY && !paused && !was_paused &&
        rate && (unsigned char)(pcm_head - pcm_tail) >= pre) {
        /* (V1104) the FIFO emptied, VERA not playing, the volume 0: the
           interrupt fills the FIFO with the first block's samples, VERA's
           rate set 2 frames later (some 36 ms of sound in it at least) */
        *(volatile unsigned char *)0x9F3C = 0;
        *(volatile unsigned char *)0x9F3B = 0x80 | abits;
        seen_vol = 0;
        asm("sei");
        pcm_live = 0;
        pcm_on = 1;
        asm("cli");
        prime = (eng_ticks + 2) | 1;    /* (when the rate is set: 2 or 3 frames on; odd, never 0) */
    }
    if (prime && (!pcm_on || paused))
        prime = 0;
    else if (prime && (int)(eng_ticks - prime) >= 0) {
        prime = 0;
        seen_vol = vol_ctrl[volume];
        *(volatile unsigned char *)0x9F3B = abits | seen_vol;
        *(volatile unsigned char *)0x9F3C = rate;
        pcm_live = 1;
        if (!going) {
            going = 1;
            LOG("RD STREAM GO", 0);
        }
    }
    for (v = fast ? 4 : 0; v < 8 && op == OP_VMP3; ++v) {  /* (up to 2 KB a pass: vrnet's buffer emptied, the line kept busy;
                                           V1090: two answers of the fast link, 25 ms) */
        if (bp >= bn) {
            if (!paused && (unsigned char)(pcm_head - pcm_tail) >= pcm_pages) {
                heard_t = eng_ticks;    /* (the ring full: the modem waits, not silent) */
                return;
            }
            if (fast) {
                far2(hq_bank, hq_read);
                n = hq_n;
                if (n < 0) {
                    hq_said();
                    return;
                }
            } else
                n = net_read(sock, buf, sizeof buf);
            if (n == NET_ECLOSED) {
                if (ended) {
                    sock_close();
                    op = OP_NONE;
                } else
                    relink(NET_ECLOSED);        /* (V1050: cut short: asked again while playing) */
                return;
            }
            if (n < 0) {
                relink(n);
                return;
            }
            if (!n)
                break;
            heard_t = eng_ticks;
            bp = 0;
            bn = n;
        }
        take();
        if (bp < bn || op != OP_VMP3)
            break;                      /* (the ring full, or the station failed) */
        if (!fast)
            net_poll();                 /* (the next packet asked for sooner) */
    }
}
