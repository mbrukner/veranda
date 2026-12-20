# The FujiNet Game System on Veranda (DECISIONS V1000-V1019): three
# Veranda applications in C, for the Games folder:
#   Lobby.cvt     Veranda Games Lobby   (lobby/)
#   Stud.cvt      Five Card Stud        (stud/)
#   Fujitzee.cvt  Fujitzee              (tzee/)
#   SeaBattle.cvt Sea Battle            (sea/; V1220: its seas and ships
#                 sea/art.txt by common/mkart.py all, drawn by sea/draw.c
#                 in overlay 3)
#   SynAck.cvt    Syn-Ack Wire          (synack/: raw TCP, no vrhttp;
#                 DECISIONS V1260-V1279)
# and (DECISIONS V1200-V1219):
#   Holdem.cvt    Texas Hold'em         (stud/main.c built with FJ_HOLDEM; holdem/ its icons)
#   Blackjack.cvt Blackjack             (bj/)
#   Fujirkle.cvt  Fujirkle              (fk/)
#   FujiBarrage.cvt  FujiBarrage        (barrage/: raw TCP, no vrhttp; V1240)
# each with common/ (the settings, the requests, the window; the cards'
# and dice's art, common/art.txt by common/mkart.py), the SDK's vrhttp.c
# and sysui (apps/sysui).
#
# Overlays (banked, app-c-ovl.cfg): main RAM has the C runtime, vrnet,
# sysui, the data and the wrappers; overlay 1 (appBank, mapped for good)
# the program's code (main.c, common/*.c); overlay 2 the SDK's vrhttp.c
# (http_get, http_poll, http_cancel renamed *_o, called through
# common/fjnet.c's wrappers); overlay 3 the cards and dice (common/fjart.c
# and art.c, Five Card Stud and Fujitzee only).
#
#   make        the three, against the installed SDK (SDK, default ../../build/sdk)
#   make test   their test builds: tests/fujinet_play.c, tests/sysui_test.c
#               and tests/term_play.s linked in (FJ_TEST)
# OUT: where the results go (default here)
SDK      ?= ../../build/sdk
OUT      ?= .
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src/net --asm-include-dir $(SDK)/include \
            -DURLMAX=200 -DHTTP_NUM=ui_num
COMMON   := common/fjnet.c common/fjui.c ../sysui/sysui.c $(OUT)/vrhttp.o
ART      := common/fjart.c $(OUT)/art.c
LINK     := -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x0400
TEST_SRC ?= ../../tests/fujinet_play.c ../../tests/sysui_test.c ../../tests/term_play.s
HDRS     := common/fj.h common/fjart.h ../sysui/sysui.h
SRC_DEPS := common/fjnet.c common/fjui.c ../sysui/sysui.c $(OUT)/vrhttp.o $(HDRS)

all: $(OUT)/Lobby.cvt $(OUT)/Stud.cvt $(OUT)/Fujitzee.cvt $(OUT)/SynAck.cvt $(OUT)/SeaBattle.cvt $(OUT)/FujiBarrage.cvt

$(OUT)/art.c: common/art.txt common/mkart.py
	mkdir -p $(OUT)
	python3 -I -B common/mkart.py common/art.txt $@

$(OUT)/sea.c: sea/art.txt common/mkart.py
	mkdir -p $(OUT)
	python3 -I -B common/mkart.py all sea/art.txt $@ sea_

$(OUT)/vrhttp.o: $(SDK)/src/net/vrhttp.c
	mkdir -p $(OUT)
	$(CC65) --code-name OVERLAY2 --rodata-name OVL2RO -Dhttp_get=http_get_o -Dhttp_poll=http_poll_o \
	    -Dhttp_cancel=http_cancel_o -c -o $@ $<

$(OUT)/lobby.bin: lobby/main.c $(SRC_DEPS)
	$(CC65) $(CFLAGS) $(if $(TEST),-DFJ_APP_LOBBY) $(LINK) -m $(OUT)/lobby.map -o $@ lobby/main.c $(COMMON) $(if $(TEST),$(TEST_SRC)) $(SDK)/lib/veranda.lib

$(OUT)/stud.bin: stud/main.c $(SRC_DEPS) $(ART)
	$(CC65) $(CFLAGS) $(if $(TEST),-DFJ_APP_STUD) $(LINK) -m $(OUT)/stud.map -o $@ stud/main.c $(COMMON) $(ART) $(if $(TEST),$(TEST_SRC)) $(SDK)/lib/veranda.lib

$(OUT)/tzee.bin: tzee/main.c $(SRC_DEPS) $(ART)
	$(CC65) $(CFLAGS) $(if $(TEST),-DFJ_APP_TZEE) $(LINK) -m $(OUT)/tzee.map -o $@ tzee/main.c $(COMMON) $(ART) $(if $(TEST),$(TEST_SRC)) $(SDK)/lib/veranda.lib

$(OUT)/sea.bin: sea/main.c sea/draw.c sea/sea.h $(SRC_DEPS) $(OUT)/sea.c
	$(CC65) $(CFLAGS) $(if $(TEST),-DFJ_APP_SEA) $(LINK) -m $(OUT)/sea.map -o $@ sea/main.c sea/draw.c $(OUT)/sea.c $(COMMON) $(if $(TEST),$(TEST_SRC)) $(SDK)/lib/veranda.lib

$(OUT)/Lobby.cvt: $(OUT)/lobby.bin lobby/app.hdr lobby/icon.pbm lobby/icon.txt lobby/small.txt lobby/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ lobby/app.hdr $(OUT)/lobby.bin $(OUT)/lobby.bin.1 $(OUT)/lobby.bin.2
	python3 -I -B $(SDK)/tools/vpack.py --check $@

$(OUT)/Stud.cvt: $(OUT)/stud.bin stud/app.hdr stud/icon.pbm stud/icon.txt stud/small.txt stud/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ stud/app.hdr $(OUT)/stud.bin $(OUT)/stud.bin.1 $(OUT)/stud.bin.2 $(OUT)/stud.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

$(OUT)/Fujitzee.cvt: $(OUT)/tzee.bin tzee/app.hdr tzee/icon.pbm tzee/icon.txt tzee/small.txt tzee/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ tzee/app.hdr $(OUT)/tzee.bin $(OUT)/tzee.bin.1 $(OUT)/tzee.bin.2 $(OUT)/tzee.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

# (V1260) Syn-Ack Wire: its own TCP link (synack/swnet.c: vrhttp left out,
# stubs for common/fjnet.c's HTTP calls); overlay 1 the program, overlay 2
# the Grid and the panels with their art (synack/art.txt by
# synack/mkart.py), overlay 3 the prompt's panel and the regions
SW_SRC   := synack/main.c synack/swnet.c synack/swdraw.c synack/swui.c $(OUT)/sart.c common/fjnet.c common/fjui.c ../sysui/sysui.c
SW_TEST  ?= ../../tests/synack_play.c ../../tests/sysui_test.c ../../tests/term_play.s
$(OUT)/sart.c: synack/art.txt synack/mkart.py
	mkdir -p $(OUT)
	python3 -I -B synack/mkart.py synack/art.txt $@

$(OUT)/synack.bin: $(SW_SRC) synack/sw.h $(HDRS)
	$(CC65) $(CFLAGS) $(if $(TEST),-DFJ_APP_SYNACK) $(LINK) -m $(OUT)/synack.map -o $@ $(SW_SRC) $(if $(TEST),$(SW_TEST)) $(SDK)/lib/veranda.lib

$(OUT)/SynAck.cvt: $(OUT)/synack.bin synack/app.hdr synack/icon.pbm synack/icon.txt synack/small.txt synack/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ synack/app.hdr $(OUT)/synack.bin $(OUT)/synack.bin.1 $(OUT)/synack.bin.2 $(OUT)/synack.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

$(OUT)/SeaBattle.cvt: $(OUT)/sea.bin sea/app.hdr sea/icon.pbm sea/icon.txt sea/small.txt sea/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ sea/app.hdr $(OUT)/sea.bin $(OUT)/sea.bin.1 $(OUT)/sea.bin.2 $(OUT)/sea.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@


# (V1240) FujiBarrage: 320 x 240 canvas, raw TCP through vrnet with
# common/fjtcp.c (COBS, Fletcher-16, the credit), no vrhttp, no sysui;
# main RAM low.c, draw.c and fjtcp.c, overlay 1 main.c, 2 field.c, 3 scr.c,
# 4 play.c
BAR_SRC  := barrage/low.c barrage/draw.c barrage/main.c barrage/field.c barrage/scr.c barrage/play.c common/fjtcp.c
BAR_DEPS := $(BAR_SRC) barrage/bar.h common/fjtcp.h
BAR_TEST ?= ../../tests/barrage_play.c ../../tests/term_play.s

$(OUT)/barrage.bin: $(BAR_DEPS) $(if $(TEST),$(BAR_TEST))
	$(CC65) $(if $(TEST),-DBAR_TEST $(TESTFLAGS)) $(LINK) -m $(OUT)/barrage.map -o $@ $(BAR_SRC) $(if $(TEST),$(BAR_TEST)) $(SDK)/lib/veranda.lib

$(OUT)/FujiBarrage.cvt: $(OUT)/barrage.bin barrage/app.hdr barrage/icon.pbm barrage/icon.txt barrage/small.txt barrage/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ barrage/app.hdr $(OUT)/barrage.bin $(OUT)/barrage.bin.1 $(OUT)/barrage.bin.2 $(OUT)/barrage.bin.3 $(OUT)/barrage.bin.4
	python3 -I -B $(SDK)/tools/vpack.py --check $@


test:
	rm -f $(OUT)/*.bin
	$(MAKE) OUT=$(OUT) TEST=1 CFLAGS="-DFJ_TEST -DSYSUI_TEST $(TESTFLAGS)" all

clean:
	rm -f *.o common/*.o lobby/*.o stud/*.o tzee/*.o bj/*.o fk/*.o synack/*.o sea/*.o barrage/*.o ../sysui/*.o $(OUT)/*.bin $(OUT)/*.bin.? $(OUT)/*.map $(OUT)/*.cvt \
	    $(OUT)/art.c $(OUT)/sart.c $(OUT)/sea.c $(OUT)/vrhttp.o

# (V1200-V1219) Texas Hold'em, Blackjack, Fujirkle: each its own program as
# Five Card Stud and Fujitzee, its server's line in GAMES.CFG (FJ_CFGKEY);
# their test builds link tests/fujinet_play_x.c
all: $(OUT)/Holdem.cvt $(OUT)/Blackjack.cvt $(OUT)/Fujirkle.cvt
X_TEST := ../../tests/fujinet_play_x.c ../../tests/sysui_test.c ../../tests/term_play.s

$(OUT)/holdem.bin: stud/main.c $(SRC_DEPS) $(ART)
	$(CC65) $(CFLAGS) -DFJ_HOLDEM '-DFJ_CFGKEY="holdem="' $(if $(TEST),-DFJ_APP_HOLDEM) $(LINK) -m $(OUT)/holdem.map -o $@ stud/main.c $(COMMON) $(ART) $(if $(TEST),$(X_TEST)) $(SDK)/lib/veranda.lib

$(OUT)/bj.bin: bj/main.c $(SRC_DEPS) $(ART)
	$(CC65) $(CFLAGS) '-DFJ_CFGKEY="blackjack="' $(if $(TEST),-DFJ_APP_BJ) $(LINK) -m $(OUT)/bj.map -o $@ bj/main.c $(COMMON) $(ART) $(if $(TEST),$(X_TEST)) $(SDK)/lib/veranda.lib

$(OUT)/fk.bin: fk/main.c $(SRC_DEPS) $(ART)
	$(CC65) $(CFLAGS) '-DFJ_CFGKEY="fujirkle="' $(if $(TEST),-DFJ_APP_FK) $(LINK) -m $(OUT)/fk.map -o $@ fk/main.c $(COMMON) $(ART) $(if $(TEST),$(X_TEST)) $(SDK)/lib/veranda.lib

$(OUT)/Holdem.cvt: $(OUT)/holdem.bin holdem/app.hdr holdem/icon.pbm holdem/icon.txt holdem/small.txt holdem/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ holdem/app.hdr $(OUT)/holdem.bin $(OUT)/holdem.bin.1 $(OUT)/holdem.bin.2 $(OUT)/holdem.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

$(OUT)/Blackjack.cvt: $(OUT)/bj.bin bj/app.hdr bj/icon.pbm bj/icon.txt bj/small.txt bj/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ bj/app.hdr $(OUT)/bj.bin $(OUT)/bj.bin.1 $(OUT)/bj.bin.2 $(OUT)/bj.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

$(OUT)/Fujirkle.cvt: $(OUT)/fk.bin fk/app.hdr fk/icon.pbm fk/icon.txt fk/small.txt fk/tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ fk/app.hdr $(OUT)/fk.bin $(OUT)/fk.bin.1 $(OUT)/fk.bin.2 $(OUT)/fk.bin.3
	python3 -I -B $(SDK)/tools/vpack.py --check $@

.PHONY: all test clean
