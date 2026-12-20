# Veranda Radio, a Veranda application in C and assembly (DECISIONS V430-V439)
#   make        "Veranda Radio.cvt" (Radio.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/radio_play.c linked in (RD_TEST)
# OUT: where the results go (default here)
#
# main RAM: main.c, play.s, MooingLemur's Melodius MIDI engine (MIDI
# Player's copy, apps/midiplay/vendor/melodius: midi.s, math.s, assembled
# from there), ../sysui/sysui.c, vrnet (veranda.lib), pcm.s's interrupt
# half; overlay 1 (appBank): ui.c; 2: net.c; 3: http.c, inet.c (internet
# radio, V960); 4: pcm.s's decoder (copied into the ring's banks; its
# tables imatab.inc, from imatab.py); 5: find.c (Find stations, V1080); 6:
# finddata.c, vrcommit.s (VRC_OVL=6); 7: hq.c, hqlink.s (the modem's fast
# link, V1090); 8: the test build's driver.
SDK      ?= ../../build/sdk
OUT      ?= .
STACK    ?= 0x600
TSTACK   ?= 0x5A0                       # (V1105: the test build's, its main RAM full)
MEL      := ../midiplay/vendor/melodius
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src --asm-include-dir $(SDK)/include --asm-define VRCS_OVL=2 --asm-define VRC_OVL=6 -DSYSUI_LEAN \
            --asm-include-dir . --asm-include-dir ../midiplay --asm-include-dir $(MEL)
SRC      := main.c menus.c ui.c net.c http.c inet.c csnear.c share.c find.c finddata.c hq.c hqlink.s $(SDK)/src/vrcs.s $(SDK)/src/vrcommit.s play.s pcm.s $(MEL)/midi.s $(MEL)/math.s ../sysui/sysui.c
HDRS     := radio.h net.h ui.h imatab.inc ../midiplay/pics.h ../sysui/sysui.h app.hdr $(MEL)/x16.inc $(MEL)/audio.inc $(MEL)/macros.inc
TEST_SRC ?= ../../tests/radio_play.c

all: $(OUT)/Radio.cvt

$(OUT)/radio.bin: $(SRC) $(HDRS)
	$(CC65) $(CFLAGS) $(AFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=$(STACK) -m $(OUT)/radio.map -o $@ $(SRC) $(EXTRA) $(SDK)/lib/veranda.lib

$(OUT)/Radio.cvt: $(OUT)/radio.bin icon.pbm tile.txt icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/radio.bin $(OUT)/radio.bin.1 $(OUT)/radio.bin.2 $(OUT)/radio.bin.3 $(OUT)/radio.bin.4 \
		$(OUT)/radio.bin.5 $(OUT)/radio.bin.6 $(OUT)/radio.bin.7 $(TESTOVL)

test:
	rm -f $(OUT)/radio.bin
	$(MAKE) OUT=$(OUT) STACK=$(TSTACK) CFLAGS="-DRD_TEST -DSYSUI_TEST $(TESTFLAGS)" AFLAGS="--asm-define RD_TEST $(TESTAFLAGS)" EXTRA="$(TEST_SRC)" TESTOVL=$(OUT)/radio.bin.8 all

clean:
	rm -f *.o ../sysui/*.o $(MEL)/*.o radio.bin radio.bin.* radio.map Radio.cvt

.PHONY: all test clean
