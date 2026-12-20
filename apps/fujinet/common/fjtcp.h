/* A small TCP game layer for FujiNet games on Veranda (fjtcp.c; DECISIONS
   V1240-V1259): one raw TCP connection through vrnet (net_open: the
   modem's ATC"host:port"), its bytes cut into frames as FujiBarrage,
   FujiBlast and M.U.L.E.'s servers send them:

     each frame COBS-encoded and ended by a 0 byte; decoded, it is
     type, payload..., sum1, sum2: a Fletcher-16 (mod 255) over the type
     and the payload

   and the receive credit those servers want: the bytes taken from the
   line so far, mod 256, sent back as a frame of its own (fjt_credit_type,
   FujiBarrage's 'C') at least every fjt_credit_every bytes, so that the
   server never has more than its window (FujiBarrage: 192 bytes) on its
   way. A frame that fails its COBS or its sum is counted and reported
   (FJT_BAD): the program asks its server again as its protocol says.

   Games with another framing (Syn-Ack Wire's letter-typed records) do not
   use this. Our own code (MIT); nothing of FujiNet's is in it.
   MIT licence (see LICENSE). */
#ifndef FJTCP_H
#define FJTCP_H

#define FJT_MAXFRAME 128        /* a decoded frame, its sum included */

/* fjt_state */
#define FJT_OFF    0
#define FJT_DIAL   1            /* the modem is connecting */
#define FJT_OPEN   2
#define FJT_ENDED  3            /* the other side closed, or it failed: fjt_err */

/* fjt_poll's answers */
#define FJT_NONE   0
#define FJT_FRAME  1            /* fjt_frame[0] the type, then fjt_flen - 1 payload bytes */
#define FJT_BAD    2            /* a damaged frame was dropped */

extern unsigned char fjt_state;
extern signed char fjt_err;     /* vrnet's error when it ended (NET_ECLOSED: closed) */
extern unsigned char fjt_frame[FJT_MAXFRAME];
extern unsigned char fjt_flen;
extern unsigned char fjt_taken;         /* bytes taken from the line, mod 256 */
extern unsigned char fjt_credit_type;   /* the credit frame's type (0: none sent) */
extern unsigned char fjt_credit_every;  /* ... sent after this many bytes */
extern unsigned int fjt_last_rx;        /* the frame (60 a second) bytes last came */
extern unsigned int fjt_last_tx;        /* ... a frame was last sent */
/* counters (gates, the About box) */
extern unsigned long fjt_rx;            /* bytes received */
extern unsigned int fjt_frames, fjt_bad, fjt_credits;

/* the connection opened (vrnet started and ready): 0, else vrnet's error */
signed char __fastcall__ fjt_open(const char *host, unsigned int port);
/* hang up (what was queued is sent first) */
void fjt_close(void);
/* every pass of the main loop: what was queued sent, what came read and
   decoded; FJT_FRAME when a frame is whole (call again for the next) */
unsigned char fjt_poll(void);
/* a frame queued: type and n payload bytes (n at most FJT_MAXFRAME - 3);
   0, or 1 if the queue has no room (try again after fjt_poll) */
unsigned char __fastcall__ fjt_send(unsigned char type, const unsigned char *p, unsigned char n);
/* the credit sent now if any byte is not reported yet */
void fjt_credit_now(void);
/* the credit count set again (FujiBarrage's D and R frames carry it) */
#define fjt_credit_mark() (fjt_reported = fjt_taken)
extern unsigned char fjt_reported;
/* Fletcher-16 (mod 255) of n bytes: sum1 low byte, sum2 high */
unsigned int __fastcall__ fjt_sum(const unsigned char *p, unsigned int n);

#endif
