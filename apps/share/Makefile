# Veranda File Share (DECISIONS V940-V959): the card shared with a PC on
# the network, through the Wi-Fi card's firmware (Veranda Zimodem 1.2)
#   make        Share.cvt ("Veranda File Share.cvt" on the card), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build (SH_TEST: logs "SH ..." on the emulator's console, the PIN 123456,
#               a put of /SHARE.END ends the session and the emulator)
# OUT: where the results go (default here)
SDK      ?= ../../build/sdk
OUT      ?= .
PY       := python3 -I -B
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include
SRC      := main.c link.s $(OUT)/alerticon.c

all: $(OUT)/Share.cvt

$(OUT)/alerticon.c: icon.txt
	$(PY) $(SDK)/tools/vicon.py --alert icon.txt $@

$(OUT)/share.bin: main.c link.s $(OUT)/alerticon.c app.hdr
	$(CC65) $(CFLAGS) -C $(SDK)/cfg/app-c.cfg -Wl -D,__STACKSIZE__=0x0400 -m $(OUT)/share.map -o $@ $(SRC) $(SDK)/lib/veranda.lib

$(OUT)/Share.cvt: $(OUT)/share.bin app.hdr icon.pbm icon.txt small.txt tile.txt
	$(PY) $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/share.bin
	$(PY) $(SDK)/tools/vpack.py --check $@

test:
	rm -f $(OUT)/share.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DSH_TEST" all

clean:
	rm -f *.o share.bin share.map alerticon.c Share.cvt

.PHONY: all test clean
