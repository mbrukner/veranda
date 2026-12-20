# A Veranda game in C (the SDK's game template, DECISIONS V852)
#
#   make             the program: "<name>.cvt" (the name from app.hdr), checked
#   make run         in the emulator with its level (the SDK's tools/vrun; EMU,
#                    ROM name x16emu and its ROM): run/ holds the program,
#                    the level and the hero, as a folder on the card would
#   make test        headless: passes if the program logs "TEMPLATE GAME RUNNING"
#   make clean
#
# Copy "<name>.cvt" and the game's files (DATA below) into one folder of
# the SD card; open the program there (or double-click level.mhd).
#
# Needs cc65 (cl65 on the PATH) and Python 3. VSDK is the Veranda SDK's
# folder (what "make sdk" makes in a Veranda checkout: build/sdk):
#   make VSDK=/path/to/sdk
# Without it: this folder's SDK when it is <sdk>/template/game, else a
# checkout's build/sdk when it is the checkout's sdk/template/game.
ifndef VSDK
  ifdef SDK
    VSDK := $(SDK)
  else ifneq ($(wildcard ../../include/veranda.h),)
    VSDK := ../..
  else
    VSDK := ../../../build/sdk
  endif
endif
ifeq ($(wildcard $(VSDK)/include/veranda.h),)
  $(error No Veranda SDK in "$(VSDK)": run "make sdk" in Veranda, then "make VSDK=<its build/sdk>")
endif

NAME  := $(shell sed -n 's/^name *= *//p' app.hdr)
SRC   := main.c alerticon.c
DATA  := level.til level.pal level.map level.att level.mhd hero.spr hero.pal hero.ani
CC65  := cl65 -t none --cpu 65C02 -O -I $(VSDK)/include --asm-include-dir $(VSDK)/include
PY    := python3 -I -B

all: cvt

# the program: raw bytes for $0801 (cfg/app-c.cfg), with the SDK's library
# (gamekit is in it: only its files whose calls the game makes are linked)
app.bin: $(SRC) app.hdr
	$(CC65) $(CFLAGS) -C $(VSDK)/cfg/app-c.cfg -m app.map -o app.bin $(SRC) $(EXTRA) $(VSDK)/lib/veranda.lib

# the alerts' icon: icon.txt in black and white
alerticon.c: icon.txt
	$(PY) $(VSDK)/tools/vicon.py --alert icon.txt alerticon.c

# the GEOS file: the header, the program and the icons; then checked
cvt: app.bin app.hdr icon.pbm icon.txt small.txt tile.txt
	$(PY) $(VSDK)/tools/vpack.py --load 0x0801 -o "$(NAME).cvt" app.hdr app.bin
	$(PY) $(VSDK)/tools/vpack.py --check "$(NAME).cvt"

# a folder as the card's: the program (also as AUTOSTART.cvt) and its files
runfolder: cvt
	rm -rf run
	mkdir -p run
	cp "$(NAME).cvt" $(DATA) run/
	cp "$(NAME).cvt" run/AUTOSTART.cvt

run: runfolder
	$(VSDK)/tools/vrun run

test: runfolder
	$(VSDK)/tools/vrun --test "TEMPLATE GAME RUNNING" run

clean:
	rm -rf *.o app.bin app.map alerticon.c "$(NAME).cvt" run

.PHONY: all cvt runfolder run test clean
