# Pixel Editor, a Veranda application in C (DECISIONS V740-V749)
#   make        PixelEd.cvt ("Pixel Editor.cvt" in the package), against the
#               installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: a scripted session linked in (TEST_SRC;
#               TESTFLAGS=-DPX_STOP=n ends it at frame n with a dump)
# OUT: where the results go (default here)
# Overlays (banked): 1 the Open and Save dialog (the SDK's vrchoose), 2
# file.c, 3 icon.c, 4 export.c, 5 ops.c, 7 cmd.c (the menus' actions, the
# status lines), 8 map.c (the tile map), 9 game.c (Try it), 10 anim.c
# (animations, onion skin, the hitbox, the new items), 11 file2.c (the
# game files), 12 map2.c (the map's memory, fill, blocks, metatiles); 6 the test build's script (else a byte).
# Each overlay's code alone is in its bank (--code-name): its strings and
# variables stay in main RAM, where the kernel can read them. cc65's
# zero page from $54: a0 and a1 ($50-$53) stay free for the test build's
# player (tests/cpaint_player.s).
SDK      ?= ../../build/sdk
OUT      ?= .
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include
TEST_SRC ?= ../../tests/pixel_play.c ../../tests/cpaint_player.s
VRF      := $(OUT)/vrchoose.o

all: $(OUT)/PixelEd.cvt

$(VRF): $(SDK)/src/vrchoose.c $(SDK)/include/vrchoose.h
	$(CC65) --code-name OVERLAY1 --rodata-name OVL1RO -c -o $@ $<

$(OUT)/file.o: file.c fileio.h pixel.h
	$(CC65) $(CFLAGS) --code-name OVERLAY2 -c -o $@ file.c
$(OUT)/icon.o: icon.c pixel.h
	$(CC65) $(CFLAGS) --code-name OVERLAY3 -c -o $@ icon.c
$(OUT)/export.o: export.c pixel.h
	$(CC65) $(CFLAGS) --code-name OVERLAY4 -c -o $@ export.c
$(OUT)/ops.o: ops.c pixel.h
	$(CC65) $(CFLAGS) --code-name OVERLAY5 -c -o $@ ops.c
$(OUT)/cmd.o: cmd.c pixel.h ui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY7 -c -o $@ cmd.c
$(OUT)/map.o: map.c pixel.h ui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY8 -c -o $@ map.c
$(OUT)/game.o: game.c pixel.h ui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY9 -c -o $@ game.c
$(OUT)/anim.o: anim.c pixel.h ui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY10 -c -o $@ anim.c
$(OUT)/file2.o: file2.c fileio.h pixel.h
	$(CC65) $(CFLAGS) --code-name OVERLAY11 -c -o $@ file2.c
$(OUT)/map2.o: map2.c pixel.h ui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY12 -c -o $@ map2.c

OBJS := $(VRF) $(OUT)/file.o $(OUT)/icon.o $(OUT)/export.o $(OUT)/ops.o $(OUT)/cmd.o $(OUT)/map.o \
	$(OUT)/game.o $(OUT)/anim.o $(OUT)/file2.o $(OUT)/map2.o

$(OUT)/pixel.bin: main.c vout.s mrow.s pixel.h ui.h glyphs.h app.hdr $(OBJS)
	$(CC65) $(CFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x400 -Wl -D,__ZPSTART__=0x54 \
		-m $(OUT)/pixel.map -o $@ main.c vout.s mrow.s $(EXTRA) $(OBJS) $(SDK)/lib/veranda.lib

$(OUT)/empty.6:
	printf '\0' > $@

$(OUT)/PixelEd.cvt: $(OUT)/pixel.bin $(OUT)/empty.6 icon.pbm icon.txt small.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/pixel.bin $(OUT)/pixel.bin.1 \
		$(OUT)/pixel.bin.2 $(OUT)/pixel.bin.3 $(OUT)/pixel.bin.4 $(OUT)/pixel.bin.5 \
		$(if $(EXTRA),$(OUT)/pixel.bin.6,$(OUT)/empty.6) $(OUT)/pixel.bin.7 $(OUT)/pixel.bin.8 \
		$(OUT)/pixel.bin.9 $(OUT)/pixel.bin.10 $(OUT)/pixel.bin.11 $(OUT)/pixel.bin.12

test:
	rm -f $(OUT)/pixel.bin $(OUT)/*.o
	$(MAKE) OUT=$(OUT) CFLAGS="-DPX_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" all

run: $(OUT)/PixelEd.cvt
	$(SDK)/tools/vrun $(OUT)/PixelEd.cvt

clean:
	rm -f *.o pixel.bin pixel.bin.* pixel.map PixelEd.cvt empty.6

.PHONY: all test run clean
