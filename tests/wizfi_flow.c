/* sim65c02: exercise vrser's actual IRQ flow control and banked read
   with a simulated modem and a slow consumer. MIT licence (see LICENSE). */
#include <assert.h>
#include <stdio.h>
#include "vrser.h"

#define MCR (*(volatile unsigned char *)0x9fe4)
#define RING ((unsigned char *)0xa000)
#define SIZE 99314UL             /* Solitaire.cvt in the 1.0.8 catalogue */
static unsigned char chunk[256];

int main(void)
{
    unsigned long sent = 0, read = 0;
    unsigned int n, i, pauses = 0, resumes = 0;
    unsigned char tick = 0, paused = 0;
    *(volatile unsigned char *)0x9fe5 = 0; /* idle LSR */
    *(volatile unsigned char *)0x9f27 = 0; /* idle VERA */
    ser_rxbank = 5;
    ser_fast = 1;
    assert(!ser_open(0xe0, 8, 0));
    assert(MCR & 2);
    /* With plain RAM standing in for UART registers, inject at the
       head of the IRQ ring. The IRQ itself controls MCR. */
    while (read < SIZE) {
        if (MCR & 2) {
            for (i = 0; i < 128 && sent < SIZE; ++i) {
                n = (ser_rxhead + 1) & 8191;
                assert(n != ser_rxtail);
                RING[ser_rxhead] = (unsigned char)(sent ^ (sent >> 8));
                ser_rxhead = n;
                ++sent;
            }
        }
        SerIrq();
        if (!(MCR & 2) && !paused) {
            paused = 1;
            ++pauses;
            ser_pause();
            ser_resume();
            assert(!(MCR & 2));
        } else if ((MCR & 2) && paused) {
            paused = 0;
            ++resumes;
        }
        /* Simulate disk writes. Read at one quarter of the input rate. */
        if (!(++tick & 7)) {
            n = ser_get(chunk, sizeof chunk);
            assert(n);
            for (i = 0; i < n; ++i, ++read)
                assert(chunk[i] == (unsigned char)(read ^ (read >> 8)));
        }
    }
    assert(pauses > 1 && pauses == resumes && !ser_lost && !ser_oe);
    ser_stop();
    printf("%lu bytes verified, %u pause/resume cycles\n", read, pauses);
    return 0;
}
