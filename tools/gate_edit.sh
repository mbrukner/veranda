#!/bin/bash
# Gate edit: Veranda Edit (apps/edit), a text editor in C with the SDK.
#
#   tools/gate_edit.sh          (EDIT_SD=0: skip the SD card run)
#
# 1. the SDK installed; Veranda Edit built against it: an application
#    (VRND, 640x480, API 2), its code in main RAM and two banked overlays
#    (tests/check_edit_banks.py: no call into an overlay that may not be
#    mapped), "documents" TXT MD INI LOG (the shell opens them with it)
# 2. the gap buffer alone (tests/edit_buftest.c): 700 random edits across
#    nine banks against a Python copy of them; the text written in its
#    three line-end forms and read back (tests/check_edit_buf.py)
# 3. the session (tests/edit_script.py; tests/edit_play.s plays it): a
#    100 KB file opened through the file chooser, edited at the start, the
#    middle and the end, find and replace all, a selection deleted, undo,
#    a styled Text Scrap pasted plain, two lines copied and pasted (the
#    scrap written), saved; the mouse, the wheel, the geos menu; Save as
#    into a folder with a long name; CR LF, LF and CR files edited and
#    saved; a 262,000-byte file (more than application RAM) edited at both
#    ends and saved; (V143) a UTF-8 file in Polish opened (decoded into
#    the set), "Żółw" typed in the set's bytes, saved (UTF-8 again), Ctrl+E
#    and Save as (the set's bytes). tests/check_edit.py: 22 states as the Python model,
#    the files on the host byte for byte, the Text Scrap; the timings
# 1b. (V833-V836) textkit's u8.c on the host (sim65: tests/u8host/u8_test.c,
#    tests/check_u8.py): 23 files, valid UTF-8 and not, read in pieces,
#    saved both ways, copied and pasted, against the model; (V900-V905)
#    u8key.c too: typing sessions (layouts, composing, a text made
#    Cyrillic and one that cannot be, Find's field)
# 3b. (V833-V836, GitHub issue 8) tests/edit_utf8.py's session: UTF-8 files
#    with characters the set lacks (Norwegian, Russian, more kinds than the
#    31 slots, a byte-order mark and an emoji, a file that is not UTF-8)
#    opened and saved byte for byte the same, in the set ('?'), copied and
#    pasted (in the document, into a new one, into a text read byte by
#    byte); (V900-V905) all 66 Russian letters opened and saved byte for
#    byte, "БУЛОК" typed into Find with the Russian layout and found,
#    Russian typed, Norwegian composed, a Norwegian text made Cyrillic by
#    the letters typed; screenshots norsk.png, russian.png, alphabet.png,
#    find.png, typed.png, the lines found in the ROM's glyphs
#    (tests/check_l10_text.py --u8); (V1290) a Russian file with Polish
#    lines (DVA.TXT: the Polish slots in ISO-8859-16's glyphs) and the
#    reverse (JAZN.TXT), byte for byte; rupl.png, plru.png
# 3c. (V909) files larger than the text's room: tests/edit_toobig.py's
#    session, started by a test desktop (tests/edit_desk.c) with the
#    document as the shell starts it; the alert, Edit working after it,
#    Ctrl+Q back to the desktop; screenshot toobig.png (the alert)
# 4. screenshots on the way (the session stopped there; check_vera.py):
#    the chooser, a selection, the find dialog, Save as
# 5. the session on an SD card image
# 6. (V215) scrolling's speed: tests/scroll_speed.py's session timed (a
#    line within 50 ms, a page within 300 ms at 8 MHz, R49) and again with
#    the redraw check after every step (the window against a full drawing)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/edit
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
TOP=$(pwd)

mkdir -p "$OUT/app" "$OUT/test"
make -s -C apps/edit SDK="$SDK" OUT="$TOP/$OUT/app" >"$OUT/app/build.log" 2>&1 \
	|| { cat "$OUT/app/build.log"; fail "Veranda Edit does not build"; }
A="$OUT/app/Veranda Edit.cvt"
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$A" 'geos type')" = 6 ] && [ "$(field "$A" veranda)" = True ] && [ "$(field "$A" mode)" = 640x480 ] \
	|| fail "Veranda Edit.cvt: not an application (VRND, 640x480)"
$PY "$SDK/tools/vpack.py" --list "$A" | grep -q "TXT" || fail "Veranda Edit.cvt: no documents TXT"
end=$(sed -n 's/^BSS  *[0-9A-F]*  *\([0-9A-F]*\).*/\1/p' "$OUT/app/edit.map")
[ $((16#$end)) -lt $((16#8400)) ] || fail "main RAM ends at \$$end (the C stack is at \$8400)"
for n in 1 2; do
	s=$(stat -c %s "$OUT/app/edit.bin.$n")
	[ "$s" -le 8191 ] || fail "overlay $n: $s bytes"
done
ok "Veranda Edit builds against the installed SDK: an application, main RAM to \$$end, overlays of $(stat -c %s "$OUT/app/edit.bin.1") and $(stat -c %s "$OUT/app/edit.bin.2") bytes, documents TXT MD INI LOG"
$PY tests/check_edit_banks.py apps/edit || fail "the overlays' calls"
[ "$(stat -c %s "$OUT/app/edit.bin.4")" -le 8191 ] || fail "overlay 4: $(stat -c %s "$OUT/app/edit.bin.4") bytes"
[ "$(stat -c %s "$OUT/app/edit.bin.5")" -le 8191 ] || fail "overlay 5: $(stat -c %s "$OUT/app/edit.bin.5") bytes"
# (V833-V836) textkit's u8.c on the host (cc65's sim65): tests/u8host/u8_test.c against
# tests/check_u8.py's model (files read, saved both ways, copied and pasted)
mkdir -p "$OUT/u8"
cl65 -t sim65c02 -O -I tests/u8host -I "$SDK/include" -I "$SDK/src/textkit" -o "$OUT/u8/u8.prg" \
	tests/u8host/u8_test.c "$SDK/src/textkit/u8key.c" "$SDK/src/textkit/u8scan.s" "$SDK/src/vrcs.s" >"$OUT/u8/build.log" 2>&1 \
	|| { cat "$OUT/u8/build.log"; fail "tests/u8host/u8_test.c does not build (sim65)"; }
$PY tests/check_u8.py "$OUT/u8/u8.prg" "$OUT/u8" || fail "textkit's u8.c on the host"

# the gap buffer alone
B=$OUT/buf
mkdir -p "$B/run"
printf 'name = BufTest\nclass = BufTest\nmode = 640x480\napi = 2\nicon = %s/apps/edit/icon.pbm\n' "$TOP" > "$B/app.hdr"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$B/bt.bin" \
	-I "$SDK/src/textkit" -I tests tests/edit_buftest.c "$SDK/src/textkit/text.c" "$SDK/src/textkit/buf.s" "$SDK/lib/veranda.lib" >"$B/build.log" 2>&1 \
	|| { cat "$B/build.log"; fail "the buffer test does not build"; }
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$B/run/AUTOSTART.cvt" "$B/app.hdr" "$B/bt.bin" >/dev/null
cp build/VERANDA.PRG build/VERANDA.SYS "$B/run/"
(cd "$B/run" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
$PY tests/check_edit_buf.py "$B/run" || fail "the gap buffer"

make -s -C apps/edit test SDK="$SDK" OUT="$TOP/$OUT/test" >"$OUT/test/build.log" 2>&1 \
	|| { cat "$OUT/test/build.log"; fail "the test build does not build"; }
# (V902) the test build's overlay 5: u8key.c, vr_commit and the test code below the session's script ($B800)
end5=$(sed -n 's/^OVL5BSS  *[0-9A-F]*  *\([0-9A-F]*\).*/\1/p' "$OUT/test/edit.map")
[ $((16#$end5)) -lt $((16#B800)) ] || fail "the test build's overlay 5 ends at \$$end5 (the script is at \$B800)"

# the session in folder $1 (made here), stopped at $2 if given
run() {
	rm -rf "$1"
	mkdir -p "$1"
	cp "$OUT/test/Edit.cvt" "$1/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$1/"
	$PY tests/${SCRIPT:-edit_script.py} "$1" ${2:+--stop $2} || fail "tests/${SCRIPT:-edit_script.py}"
	(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	[ -f "$1/dump.bin" ] || { tail -5 "$1/console.txt"; fail "the session did not finish ($1)"; }
}
R=$OUT/run
run "$R"
$PY tools/check_vera.py "$R/dump.bin" || fail "the display"
$PY tools/vram2png.py --color "$R/dump.bin" "$OUT/end.png" 2>/dev/null || true
echo "== the session on the host folder"
$PY tests/check_edit.py "$R" || fail "the session (host folder)"

for s in chooser select findfull saveas2 newfolder popup polish; do
	run "$OUT/shot-$s" $s
	$PY tools/check_vera.py "$OUT/shot-$s/dump.bin" || fail "the display ($s)"
	$PY tools/vram2png.py --color "$OUT/shot-$s/dump.bin" "$OUT/$s.png" 2>/dev/null || true
	$PY tests/check_edit.py "$OUT/shot-$s" --partial >/dev/null || fail "the session stopped at $s"
done
ok "screenshots: $OUT/chooser.png, select.png, findfull.png, saveas2.png, newfolder.png (the Save dialog moved), popup.png (its folder pop-up), polish.png, end.png"
# (V143) the UTF-8 file in Polish, decoded into the set, in the ROM's
# ISO-8859-16 glyphs (the cursor is on the first line's Z)
$PY tests/check_l10_text.py "$OUT/shot-polish/dump.bin" "$ROM" "ażółć gęślą jaźń" "ZAŻÓŁĆ GĘŚLĄ JAŹŃ" \
	|| fail "the Polish text on the screen"

# (V833-V836, issue 8) UTF-8 with characters the set lacks
SCRIPT=edit_utf8.py run "$OUT/utf8"
echo "== the UTF-8 session (tests/edit_utf8.py)"
$PY tests/check_edit.py "$OUT/utf8" || fail "the UTF-8 session"
for s in norsk russian alphabet find typed rupl plru; do
	SCRIPT=edit_utf8.py run "$OUT/shot-$s" $s
	$PY tools/check_vera.py "$OUT/shot-$s/dump.bin" || fail "the display ($s)"
	$PY tools/vram2png.py --color "$OUT/shot-$s/dump.bin" "$OUT/$s.png" 2>/dev/null || true
	$PY tests/check_edit.py "$OUT/shot-$s" --partial >/dev/null || fail "the UTF-8 session stopped at $s"
done
# (the cursor is on the first line's first letter)
$PY tests/check_l10_text.py --u8 "$OUT/shot-norsk/dump.bin" "$ROM" "eg snakker norsk bokmål." \
	"Blåbærsyltetøy på brødskiva." "Å, Ø og Æ." || fail "the Norwegian text on the screen"
$PY tests/check_l10_text.py --u8 "$OUT/shot-russian/dump.bin" "$ROM" " люблю тебя" "Привет, мир!" \
	|| fail "the Russian text on the screen"
# (V900-V905) all 66 Russian letters (ISO-8859-5's upper half); "БУЛОК" typed
# into Find's field with the Russian layout (its 8 x 8 font); Russian typed,
# Norwegian composed, a heart by its code
$PY tests/check_l10_text.py --u8 "$OUT/shot-alphabet/dump.bin" "$ROM" "БВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ" \
	"абвгдеёжзийклмнопрстуфхцчшщъыьэюя" "Съешь же ещё этих мягких французских булок, да выпей чаю." \
	|| fail "the Russian alphabet on the screen"
$PY tests/check_l10_text.py --u8 "$OUT/shot-find/dump.bin" "$ROM" "БУЛОК" || fail "Find's field in Russian"
$PY tests/check_l10_text.py --u8 "$OUT/shot-typed/dump.bin" "$ROM" "Привет, мир!" "Blåbærsyltetøy på brødskiva." \
	"♥" "Я люблю тебя" || fail "the typed text on the screen"
# (V1290) a Russian file with Polish lines: the Polish letters (slots) in
# their ISO-8859-16 glyphs, not boxes, the Russian in ISO-8859-5's; the
# reverse (Polish with a Russian line): the Cyrillic slots in ISO-8859-5's
$PY tests/check_l10_text.py --u8 "$OUT/shot-rupl/dump.bin" "$ROM" "Po polsku też: Zażółć gęślą jaźń." \
	"ZAŻÓŁĆ GĘŚLĄ JAŹŃ." "Эх, чужак, общий съём цен шляп." "Люблю тебя, мой край родной." \
	|| fail "the Polish letters in a Russian text on the screen"
$PY tests/check_l10_text.py --u8 "$OUT/shot-plru/dump.bin" "$ROM" "Pchnąć w tę łódź jeża lub ośm skrzyń fig." \
	"Po rosyjsku: Привет, мир!" || fail "the Russian letters in a Polish text on the screen"
ok "screenshots: $OUT/norsk.png, $OUT/russian.png, $OUT/alphabet.png, $OUT/find.png, $OUT/typed.png, $OUT/rupl.png, $OUT/plru.png"

# (V909) files larger than the text's room (tests/edit_toobig.py): a test
# desktop (tests/edit_desk.c) opens TOOBIG.TXT as the shell does; the alert
# each time (the chooser's VAST.TXT and TOOBIG.TXT too), then typing, Save
# as, HUGE.TXT loaded whole (every bank given back), Ctrl+Q to the desktop
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$OUT/test/desk.bin" tests/edit_desk.c \
	"$SDK/lib/veranda.lib" > "$OUT/test/desk.log" 2>&1 || { cat "$OUT/test/desk.log"; fail "tests/edit_desk.c"; }
printf 'name = SHELL\nclass = EditDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$OUT/test/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$OUT/test/DESK.cvt" "$OUT/test/desk.hdr" "$OUT/test/desk.bin" >/dev/null \
	|| fail "vpack the test desktop"
toobig() {
	rm -rf "$1"
	mkdir -p "$1/VERANDA/APPS" "$1/VERANDA/.SYSTEM/TASKS"
	cp "$OUT/test/Edit.cvt" "$1/VERANDA/APPS/Veranda Edit.cvt"
	cp "$OUT/test/DESK.cvt" "$1/SHELL.cvt"
	cp "$OUT/test/DESK.cvt" "$1/VERANDA/SHELL.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$1/"
	$PY tests/edit_toobig.py "$1" ${2:+--stop $2} || fail "tests/edit_toobig.py"
	(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	[ -f "$1/dump.bin" ] || { tail -5 "$1/console.txt"; fail "the toobig session did not finish ($1)"; }
}
toobig "$OUT/toobig"
echo "== files larger than the text's room (tests/edit_toobig.py)"
$PY tests/check_edit.py "$OUT/toobig" || fail "the toobig session"
toobig "$OUT/shot-toobig" toobig
$PY tools/vram2png.py --color "$OUT/shot-toobig/dump.bin" "$OUT/toobig.png" 2>/dev/null || true
$PY tests/check_edit.py "$OUT/shot-toobig" --partial >/dev/null || fail "the toobig session stopped at its alert"
ok "too large: the alert three times (opened by the desktop, through the chooser), Edit working after it, back to the desktop; $OUT/toobig.png"

# (V215) scrolling's speed (tests/scroll_speed.py): 3,000 lines of plain
# text, each way of scrolling timed exactly at 8 MHz under R49 (a line
# within 50 ms, a page within 300 ms), and again with the redraw check
# after every step (the window against a full drawing, view_all)
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
if [ -f "$R49" ]; then
	for v in speed speedcheck; do
		C=$OUT/$v
		rm -rf "$C"
		mkdir -p "$C"
		cp "$OUT/test/Edit.cvt" "$C/AUTOSTART.cvt"
		cp build/VERANDA.PRG build/VERANDA.SYS "$C/"
		$PY tests/scroll_speed.py edit "$C" $( [ $v = speedcheck ] && echo --check) || fail "tests/scroll_speed.py"
		(cd "$C" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$R49" -prg VERANDA.PRG -run \
			-warp -sound none -echo -dump V > console.txt 2>&1) &
	done
	wait
	$PY tests/scroll_speed.py report "$OUT/speed" --max 50,300 > "$OUT/speed.txt" || { cat "$OUT/speed.txt"; fail "scrolling's speed"; }
	$PY tests/scroll_speed.py report "$OUT/speedcheck" --check > "$OUT/speedcheck.txt" \
		|| { cat "$OUT/speedcheck.txt"; fail "the redraw check"; }
	ok "scrolling's speed (R49, 8 MHz; $OUT/speed.txt): $(sed -n 's/^Down at the last row: a line *//p' "$OUT/speed.txt") a line,"
	ok "  $(sed -n 's/^Page Down *//p' "$OUT/speed.txt") a page; $(tail -1 "$OUT/speedcheck.txt")"
fi

# the session on an SD card image: $1 the folder's name, $2 the ROM
sdsession() {
	S=$OUT/$1
	rm -rf "$S"
	mkdir -p "$S/card" "$S/out"
	cp "$OUT/test/Edit.cvt" "$S/card/AUTOSTART.cvt"
	cp build/VERANDA.SYS "$S/card/"
	$PY tests/edit_script.py "$S/card" || fail "tests/edit_script.py"
	mv "$S/card/expect.json" "$S/out/"
	$PY tools/vcard.py make --mb 64 "$S/sd.img" "$S/card" >/dev/null || fail "vcard make"
	cp build/VERANDA.PRG "$S/"
	(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$2" -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo -dump V > out/console.txt 2>&1) || true
	[ -f "$S/dump.bin" ] || { tail -5 "$S/out/console.txt"; fail "SD card: the session did not finish"; }
	mkdir -p "$S/out/Docs" "$S/out/VERANDA/.SYSTEM" "$S/out/A folder with a long name"
	for f in BIG.TXT HUGE.TXT "Docs/Copy of big.txt" "Docs/CRLF Long Name File.txt" Docs/Lone.txt \
		"Docs/OLD MAC.TXT" "VERANDA/.SYSTEM/Text  Scrap.cvt" "A folder with a long name/Notes from the dialog - the longest name an Open box lists.txt" ZAZOLC.TXT Polski.txt; do
		$PY tools/vcard.py get "$S/sd.img" "$f" "$S/out/$f" >/dev/null || fail "SD card: no $f"
	done
	echo "== the same on an SD card image ($2)"
	$PY tests/check_edit.py "$S/out" || fail "the session (SD card, $2)"
}
if [ "${EDIT_SD:-1}" != 0 ]; then
	sdsession sd "$ROM"
	R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
	[ -f "$R49" ] && sdsession sd49 "$R49"         # (V82: the long names under R49)
fi
echo "GATE edit: PASS"
