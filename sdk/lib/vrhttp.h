/* vrhttp: one HTTP/1.1 GET on vrnet at a time, stepped from the main loop
   (DECISIONS V130; in the SDK since V481: Veranda Update's http.c, shared
   with Veranda Shop). Compile src/net/vrhttp.c into the program's main
   RAM with vrnet (lib/veranda.lib). https:// is the modem's TLS (Zimodem's
   ATCS: the certificate checked by Veranda Zimodem 1.1 and later, not by
   stock Zimodem or Veranda Zimodem 1.0; a refused one is H_ECONN, hnet
   NET_ISTLS: V890); http:// plain. Redirects
   (301-308) followed, Content-Length, chunked, until the close; with
   hrange an HTTP Range (206), with hkeep the connection kept for the next
   request to the same host. MIT licence (see LICENSE). */
#ifndef VRHTTP_H
#define VRHTTP_H

#ifndef URLMAX
#define URLMAX 1100             /* GitHub's signed asset addresses are near 1 KB */
#endif

/* the program's: */
extern char hurl[URLMAX];       /* the address asked for (then a redirect's), mapped while http_poll runs */
extern unsigned char net_on;    /* the modem is started */
void net_restart(void);         /*   (start it: net_on 1 if it answered) */
extern const char http_ua[];    /* "Name/1.0": the User-Agent's start (" (Commander X16)" follows) */

/* vrhttp's: */
extern unsigned int hstatus;    /* the last reply's status */
extern unsigned long hlen;      /* Content-Length, 0xFFFFFFFF none (chunked or until closed) */
extern unsigned char hredir, hchunked;
extern signed char hnet;        /* vrnet's error */
/* the body's bytes go here (main RAM): 0 = a local error, the request stops */
extern unsigned char __fastcall__ (*hsink)(const unsigned char *b, unsigned int n);
/* (V210) 1: the request asks for bytes hr0 to hr1 (an HTTP Range) and
   wants 206 for them */
extern unsigned char hrange;
extern unsigned long hr0, hr1;
/* (V210) 1: "Connection: keep-alive", and the connection kept for the
   next request to the same host */
extern unsigned char hkeep;
enum { H_RUN, H_OK, H_ENOCARD, H_EMODEM, H_ECONN, H_EDROP, H_ETIMEOUT, H_E404, H_ESTATUS,
       H_EREDIR, H_EURL, H_ELOCAL, H_ECANCEL, H_EHDR };
void http_get(void);            /* hurl, already set */
unsigned char http_poll(void);  /* H_RUN, else the result (once) */
void http_cancel(void);

#endif
