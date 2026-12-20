#!/bin/bash
# Gate pins (DECISIONS V1020-V1026): the kernel's count of the card's
# changes (cardChanges) and the desktop's pins kept with the kept desktop
# (shell/pinc.s): read again whenever the card changed, kept otherwise.
#
#   tools/gate_pins.sh        (OUT=... where the results go, default build/gate/pins)
#
# 1. the bench kernel and the bench shell with -DBENCHPINS (shell/bench.c:
#    a program after each desktop start; the shell logs "SHELL PINS NEW",
#    "KEPT" or "CHANGED" and each pin, " K" when it came from its entry);
#    tests/pins_app.c as PinApp, tests/switch_app.s -D HUGE -D ONCE as
#    PinSw (Roomy at 512 KB: put aside onto the card); four programs in
#    /VERANDA/APPS as the dock's default pins (Veranda Write, Veranda
#    Edit and Paint with colour icons and tiles of their own, Term with
#    neither)
# 2. a session on an SD card image at 512 KB, starts 0-8: the first start
#    reads the pins (NEW); nothing changed: KEPT; a file written into the
#    pinned programs' folder: CHANGED; a file written by its name in
#    /VERANDA/.SYSTEM (not counted): KEPT; File Share's calls for a put
#    (its temporary file, then vr_commit): CHANGED; Paint's file deleted:
#    CHANGED, and its pin has no file (no tile of its own), and a file put
#    into the trash: the trash full ("SHELL TRASH", files.c's trash_full
#    kept with the count, V1027: empty until then); PinSw put
#    aside onto the card (Alt+Tab's task file; it took the kept desktop's
#    banks too: NEW); brought back (its file read, deleted): NEW; nothing:
#    KEPT (Paint's pin, not there, not looked for again). cardChanges as
#    each PinApp saw it: the task file's writes counted.
# 3. the same session ended at start 7 (the pins read from the card): its
#    screen below the menu bar, pixel for pixel, as start 8's (the pins and
#    their colour icons from their entries)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/pins}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
[ -f "$ROM" ] || ROM=$HOME/Projects/x16-rom/build/x16/rom.bin
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
KBUILD_DEFS=BENCH $PY tools/kbuild.py --out "$OUT/k" >/dev/null || fail "the bench kernel does not build"
shell() {       # shell <folder> <last start>
	cp -r shell "$1"
	rm -f "$1"/*.cvt "$1"/*.bin "$1"/*.map "$1"/*.o
	make -s -C "$1" SDK="$SDK" DEFS="-DBENCH -DBENCHPINS=$2 -Wl -D,__STACKSIZE__=0x0400" >"$1.log" 2>&1 \
		|| { cat "$1.log"; fail "the bench shell (-DBENCHPINS=$2) does not build"; }
}
shell "$OUT/src8" 8
shell "$OUT/src7" 7
ok "the bench kernel and the bench shell (-DBENCHPINS) built"

A=$OUT/apps
mkdir -p "$A"
hdr() {         # hdr <name> <class> [header lines]
	nm=$1 cl=$2
	shift 2
	printf 'name = %s\nclass = %s\nmode = 640x480\napi = 6\nicon = %s\n' "$nm" "$cl" "$SDK/template/c/icon.pbm" > "$A/$nm.hdr"
	for l in "$@"; do echo "$l" >> "$A/$nm.hdr"; done
}
ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 -o "$A/quit.o" tests/shell_app.s || fail "tests/shell_app.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/quit.bin" "$A/quit.o" || fail "the pins' program does not link"
hdr "Veranda Write" PinW "tile = $(pwd)/apps/edit/tile.txt" "icon3 = $(pwd)/apps/edit/icon.txt"
hdr "Veranda Edit" PinE "tile = $(pwd)/apps/calc/tile.txt" "icon3 = $(pwd)/apps/calc/icon.txt"
hdr "Paint" PinP "tile = $(pwd)/apps/paint/tile.txt" "icon3 = $(pwd)/apps/paint/icon.txt"
hdr "Term" PinT
for nm in "Veranda Write" "Veranda Edit" "Paint" "Term"; do
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/$nm.cvt" "$A/$nm.hdr" "$A/quit.bin" >/dev/null || fail "vpack $nm"
done
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$A/pins.bin" tests/pins_app.c "$SDK/lib/veranda.lib" \
	|| fail "tests/pins_app.c"
rm -f tests/pins_app.o
hdr PinApp PinApp
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/PinApp.cvt" "$A/PinApp.hdr" "$A/pins.bin" >/dev/null || fail "vpack PinApp"
ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 -D HUGE -D ONCE -o "$A/sw.o" tests/switch_app.s || fail "tests/switch_app.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/sw.bin" "$A/sw.o" || fail "PinSw does not link"
hdr PinSw PinSw
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/PinSw.cvt" "$A/PinSw.hdr" "$A/sw.bin" >/dev/null || fail "vpack PinSw"
ok "PinApp (tests/pins_app.c), PinSw (tests/switch_app.s -D HUGE -D ONCE) and four programs for the dock's pins built"

run() {         # run <folder> <shell folder>
	C=$1/card
	mkdir -p "$C/VERANDA/APPS" "$C/VERANDA/.SYSTEM"
	$PY tests/shell_speed_script.py make "$C"
	cp "$2/SHELL.cvt" "$OUT/k/VERANDA.SYS" "$C/VERANDA/"
	for nm in "Veranda Write" "Veranda Edit" "Paint" "Term"; do cp "$A/$nm.cvt" "$C/VERANDA/APPS/"; done
	cp "$OUT/k/VERANDA.SYS" "$A/PinApp.cvt" "$A/PinSw.cvt" "$C/"
	$PY tools/vcard.py make --mb 64 "$1/sd.img" "$C" >/dev/null || fail "vcard make"
	cp "$OUT/k/VERANDA.PRG" "$1/"
	(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT 400 "$EMU" -rom "$ROM" -ram 512 -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo -dump V > console.txt 2>&1) || true
	grep -a -q 'BENCH DONE' "$1/console.txt" || { tail -20 "$1/console.txt"; fail "$1: the session did not end"; }
	[ -f "$1/dump.bin" ] || fail "$1: no dump"
}
S=$OUT/s8
run "$S" "$OUT/src8"
lines() { tr -d '\r' < "$1" | grep -a -o -E 'SHELL PINS? .*|SHELL TRASH [A-Z]*|PINS STEP [0-9]|TASK (ASIDE|CARD|BACK) PinSw' | sed 's/ *$//'; }
lines "$S/console.txt" > "$OUT/got.txt"
cat > "$OUT/want.txt" <<-'EOF'
	SHELL PINS DEFAULT 4
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint OWN
	SHELL PIN Term ICON
	SHELL PINS NEW
	SHELL TRASH EMPTY
	PINS STEP 1
	SHELL PIN Veranda Write OWN K
	SHELL PIN Veranda Edit OWN K
	SHELL PIN Paint OWN K
	SHELL PIN Term ICON K
	SHELL PINS KEPT
	SHELL TRASH EMPTY
	PINS STEP 2
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint OWN
	SHELL PIN Term ICON
	SHELL PINS CHANGED
	SHELL TRASH EMPTY
	PINS STEP 3
	SHELL PIN Veranda Write OWN K
	SHELL PIN Veranda Edit OWN K
	SHELL PIN Paint OWN K
	SHELL PIN Term ICON K
	SHELL PINS KEPT
	SHELL TRASH EMPTY
	PINS STEP 4
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint OWN
	SHELL PIN Term ICON
	SHELL PINS CHANGED
	SHELL TRASH EMPTY
	PINS STEP 5
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint ICON
	SHELL PIN Term ICON
	SHELL PINS CHANGED
	SHELL TRASH FULL
	TASK CARD PinSw
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint ICON
	SHELL PIN Term ICON
	SHELL PINS NEW
	SHELL TRASH FULL
	TASK BACK PinSw
	SHELL PIN Veranda Write OWN
	SHELL PIN Veranda Edit OWN
	SHELL PIN Paint ICON
	SHELL PIN Term ICON
	SHELL PINS NEW
	SHELL TRASH FULL
	PINS STEP 8
	SHELL PIN Veranda Write OWN K
	SHELL PIN Veranda Edit OWN K
	SHELL PIN Paint ICON K
	SHELL PIN Term ICON K
	SHELL PINS KEPT
	SHELL TRASH FULL
EOF
diff "$OUT/want.txt" "$OUT/got.txt" > "$OUT/diff.txt" || { head -30 "$OUT/diff.txt"; fail "the starts' pins (want.txt, got.txt in $OUT)"; }
ok "the first start reads the pins; nothing changed: kept (each pin from its entry)"
ok "a file written into the pinned programs' folder: read again; one written by its name in /VERANDA/.SYSTEM: kept"
ok "File Share's put (its temporary file, vr_commit): read again; Paint's file deleted: read again, its pin without its file (its tile gone)"
ok "the trash: empty while kept and after each change; a file put into it: full at the next start, and kept so"
ok "a program put aside onto the card (Alt+Tab's task file) and brought back: read again; then kept, Paint's missing file not looked for again"
# cardChanges as PinApp saw it, at its start and before it quit
tr -d '\r' < "$S/console.txt" | grep -a -o 'PINS STEP [0-9] [0-9A-F]* [0-9A-F]*' > "$OUT/steps.txt"
$PY - "$OUT/steps.txt" <<-'EOF' || fail "cardChanges as PinApp saw it ($OUT/steps.txt)"
	import sys
	s = {int(l.split()[2]): (int(l.split()[3], 16), int(l.split()[4], 16)) for l in open(sys.argv[1])}
	assert s[1][1] == s[1][0], s          # nothing
	assert s[2][1] > s[2][0], s           # a file written in /VERANDA/APPS
	assert s[3][1] == s[3][0], s          # by its name in /VERANDA/.SYSTEM: not counted
	assert s[4][1] >= s[4][0] + 2, s      # the temporary file, vr_commit's rename
	assert s[5][1] > s[5][0], s           # a scratch
	assert s[8][0] > s[5][1], s           # the task file written, read and deleted
	assert s[8][1] == s[8][0], s
	EOF
ok "cardChanges: + 1 for each write and each command that changes the card, not for /VERANDA/.SYSTEM's own files by name ($(tr '\n' ';' < "$OUT/steps.txt"))"

S7=$OUT/s7
run "$S7" "$OUT/src7"
lines "$S7/console.txt" | tail -4 > "$OUT/got7.txt"
grep -q -E "SHELL PINS (CHANGED|NEW)" "$OUT/got7.txt" || { cat "$OUT/got7.txt"; fail "the session ended at start 7: its pins were not read from the card"; }
$PY tools/vram2png.py --color "$S/dump.bin" "$OUT/kept.png" >/dev/null || fail "vram2png"
$PY tools/vram2png.py --color "$S7/dump.bin" "$OUT/read.png" >/dev/null || fail "vram2png"
$PY - "$S/dump.bin" "$S7/dump.bin" <<-'EOF' || fail "the desktop with its pins kept is not drawn as with its pins read: $OUT/kept.png, $OUT/read.png"
	import sys
	sys.path.insert(0, 'tools')
	from vram2png import section, compose
	a, b = (compose(section(f)) for f in sys.argv[1:3])
	bad = [(x, y) for y in range(16, 480) for x in range(640) if a[y][x] != b[y][x]]
	if bad:
	    xs, ys = [p[0] for p in bad], [p[1] for p in bad]
	    print(len(bad), 'pixels differ in', min(xs), min(ys), max(xs), max(ys))
	    sys.exit(1)
	EOF
ok "the desktop drawn with its pins and their colour icons from their entries is the one drawn from the card, pixel for pixel below the menu bar: $OUT/kept.png"
echo "GATE PINS PASS"
