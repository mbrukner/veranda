#!/bin/bash
# The speed bench (DECISIONS V560): how long the system itself takes, on an
# SD card image, at 8 MHz and 512 KB, with the real shell in the card's
# layout. Not a gate: it prints times, it has no limits.
#
#   tools/speed_bench.sh [<out>]          (default build/bench)
#
# PKG: a package folder (tools/mkdist.sh's, with VERANDA and DOCUMENTS) for
# the card's files; default the newest pkg-* in ~/Projects/veranda-dist.
# Without one: the shell alone in /VERANDA and 30 notes in /DOCUMENTS.
# RAM (default 512), ROM (default R49's, else the built one), SECS (a
# run's most seconds, 240). STAGES=1: the shell's start by stage.
# BENCHDEFS=-DBENCHDRAW with EMUARGS="-memorystats <file>": twenty redraws
# of the desktop after the first program, then the end (a profile).
# (V570) BENCHDEFS=-DBENCHSTARTS=<n>: BenchApp n times, the desktop started
# after each, then the end; two such runs with -memorystats (n 21 and 1,
# and "-g -Wl --dbgfile,shell.dbg" for the shell's routines) are a start's
# profile by routine: tests/speed_prof.py. STAGES=1 has the menu bar (m),
# the picture's settings (t) and its file (u) as stages of their own.
#
# (V920) BENCHDEFS=-DBENCHLAUNCH=<n> (shell/bench.c's list: 0 Veranda Edit,
# 1 Write, 2 Calc, 3 Paint, 4 Colour Paint, 5 Composer, 6 Gemini, 7
# Preferences) with SECS=20 NOIO=1: that program's start, from the shell's
# call to its first idle pass of the main loop (tools/speed_launch.sh).
#
# 1. the bench kernel (KBUILD_DEFS=BENCH: marks "@E" at EnterDeskTop, "@L"
#    at a program's start, StartAppl, each with the emulator's cycle
#    counter) and the bench shell (shell/Makefile DEFS=-DBENCH: "@M" at its
#    start, "@a" to "@l" its stages, "@U" when the desktop is drawn and it
#    returns to the main loop; then its steps: BenchApp started three
#    times; after its first time BenchDa, a desk accessory that quits at
#    once, twice, and window 0 showing /VERANDA/APPS, /VERANDA/APPS/Internet and
#    /DOCUMENTS; then BenchSw, which asks to be put aside twice and is
#    brought back)
# 2. the times (tests/speed_times.py): a program's exit to the desktop (E
#    to L the load, L to U the desktop's start), the accessory and back,
#    the folders, Alt+Tab to the desktop (the switcher's clock starts at 0
#    when it begins) and back ("TASK BACK")
# 3. the file operations (tests/speed_io.c as AUTOSTART on the same card)
set -e
cd "$(dirname "$0")/.."
OUT=${1:-build/bench}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
[ -f "$ROM" ] || ROM=$HOME/Projects/x16-rom/build/x16/rom.bin
RAM=${RAM:-512}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
PKG=${PKG-$(ls -dt "$HOME"/Projects/veranda-dist/pkg-* 2>/dev/null | head -1)}

fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
KBUILD_DEFS=BENCH $PY tools/kbuild.py --out "$OUT/k" >/dev/null || fail "the bench kernel does not build"
cp -r shell "$OUT/src"
rm -f "$OUT/src"/*.cvt "$OUT/src"/*.bin "$OUT/src"/*.map "$OUT/src"/*.o
make -s -C "$OUT/src" SDK="$SDK" DEFS="-DBENCH $BENCHDEFS -Wl -D,__STACKSIZE__=0x0400" >"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "the bench shell does not build"; }

A=$OUT/apps
mkdir -p "$A"
app() {         # app <name> <source> [defines]
	nm=$1 src=$2
	shift 2
	ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 "$@" -o "$A/$nm.o" "$src" || fail "$src"
	ld65 -C "$SDK/cfg/app.cfg" -o "$A/$nm.bin" "$A/$nm.o" || fail "$nm does not link"
	printf 'name = %s\nclass = %s\nmode = 640x480\napi = 6\nicon = %s\n' $nm $nm "$SDK/template/c/icon.pbm" > "$A/$nm.hdr"
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/$nm.cvt" "$A/$nm.hdr" "$A/$nm.bin" >/dev/null || fail "vpack $nm"
}
app BenchApp tests/shell_app.s
app BenchSw tests/switch_app.s
ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 -D DA -o "$A/da.o" tests/shell_app.s || fail "tests/shell_app.s (the accessory)"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/da.bin" "$A/da.o" || fail "BenchDa does not link"
printf 'name = BenchDa\nclass = BenchDa\ntype = deskacc\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/da.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/BenchDa.cvt" "$A/da.hdr" "$A/da.bin" >/dev/null || fail "vpack BenchDa"

C=$OUT/card
mkdir -p "$C"
if [ -n "$PKG" ] && [ -d "$PKG/VERANDA" ]; then
	cp -r "$PKG/VERANDA" "$PKG/DOCUMENTS" "$C/"
	echo "the card: $PKG"
else
	mkdir -p "$C/VERANDA" "$C/DOCUMENTS"
	$PY tests/shell_speed_script.py make "$C"
	echo "the card: the shell alone"
fi
cp "$OUT/src/SHELL.cvt" "$OUT/k/VERANDA.SYS" "$C/VERANDA/"
cp "$OUT/k/VERANDA.SYS" "$A/BenchApp.cvt" "$A/BenchSw.cvt" "$A/BenchDa.cvt" "$C/"
$PY tools/vcard.py make --mb 64 "$OUT/sd.img" "$C" >/dev/null || fail "vcard make"
cp "$OUT/k/VERANDA.PRG" "$OUT/"
(cd "$OUT" && SDL_VIDEODRIVER=dummy timeout -s INT ${SECS:-240} "$EMU" -rom "$ROM" -ram "$RAM" -sdcard sd.img -prg VERANDA.PRG \
	-run -warp -sound none -echo $EMUARGS > console.txt 2>&1) || true
grep -a -q 'BENCH DONE' "$OUT/console.txt" || { tail -20 "$OUT/console.txt"; fail "the bench did not end"; }
$PY tests/speed_times.py "$OUT/console.txt" ${STAGES:+--stages}

# 3. the file operations (tests/speed_io.c as AUTOSTART on the same card,
#    which has the desktop's files now), microseconds a call (NOIO=1: not)
[ -n "$NOIO" ] && exit 0
mkdir -p "$A/io"
printf 'name = AUTOSTART\nclass = SpeedIo\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/io/app.hdr"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$A/io/app.bin" tests/speed_io.c "$SDK/lib/veranda.lib" \
	|| fail "tests/speed_io.c"
rm -f tests/speed_io.o
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/io/AUTOSTART.cvt" "$A/io/app.hdr" "$A/io/app.bin" >/dev/null || fail "vpack speed_io"
$PY tools/vcard.py add "$OUT/sd.img" "$A/io/AUTOSTART.cvt" >/dev/null || fail "vcard add"
(cd "$OUT" && SDL_VIDEODRIVER=dummy timeout -s INT ${SECS:-240} "$EMU" -rom "$ROM" -ram "$RAM" -sdcard sd.img -prg VERANDA.PRG \
	-run -warp -sound none -echo > console-io.txt 2>&1) || true
grep -a -q 'IO DONE' "$OUT/console-io.txt" || { tail -20 "$OUT/console-io.txt"; fail "the file operations did not end"; }
echo "file operations (microseconds a call):"
tr -d '\r' < "$OUT/console-io.txt" | grep -a -o 'IO [A-Z/a-z].*: [0-9]*' | sed 's/^IO /    /'
