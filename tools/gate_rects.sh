#!/bin/bash
# Gate rects (DECISIONS V1030): bank G's rectangles and rows, and bank GF's
# (the 11th kernel bank, its fast rows), give the same pixels.
#
#   tools/gate_rects.sh        (OUT=... where the results go, default build/gate/rects)
#
# 1. the kernel (bank GF built with it: tools/kbuild.py) and the SDK;
#    tests/rects_app.c as AUTOSTART (fills in every pattern, inverts,
#    recovers, imprints, frames and lines, every edge offset, widths of 1
#    to 600 pixels, on either screen and both, the clip off and on; a sum
#    of both screens; the stub WRectangle goes through)
# 2. on an SD card image at 512 KB (bank G: the stubs as built) and at
#    1 MB and 2 MB (the loader puts bank GF in the top bank and points
#    the rectangles' stubs at it: DispF): the same sums, the other stub
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/rects}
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
$PY tools/kbuild.py --out "$OUT/k" >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
D=$(cd "$OUT/k/k" && pwd)
DISPF=$(awk '$3 == ".DispF" { print toupper(substr($2, 3)) }' "$D/resident.lab")
[ -n "$DISPF" ] || fail "DispF: not in the resident core's labels"
printf 'name = AUTOSTART\nclass = Rects\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$OUT/app.hdr"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$OUT/app.bin" tests/rects_app.c "$SDK/lib/veranda.lib" \
	|| fail "tests/rects_app.c"
rm -f tests/rects_app.o
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$OUT/AUTOSTART.cvt" "$OUT/app.hdr" "$OUT/app.bin" >/dev/null || fail "vpack"
ok "the kernel with bank GF and tests/rects_app.c built"

run() {         # run <ram>
	S=$OUT/r$1
	mkdir -p "$S/card/VERANDA"
	cp "$OUT/k/VERANDA.SYS" "$S/card/VERANDA/"
	cp "$OUT/k/VERANDA.SYS" "$OUT/AUTOSTART.cvt" "$S/card/"
	$PY tools/vcard.py make --mb 64 "$S/sd.img" "$S/card" >/dev/null || fail "vcard make"
	cp "$OUT/k/VERANDA.PRG" "$S/"
	(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram "$1" -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo > console.txt 2>&1) || true
	grep -a -q 'RECTS DONE' "$S/console.txt" || { tail -20 "$S/console.txt"; fail "$1 KB: the session did not end"; }
	tr -d '\r' < "$S/console.txt" | grep -a -o 'RECTS SUM2\? [0-9A-F]*' > "$S/sum.txt"
	tr -d '\r' < "$S/console.txt" | grep -a -o 'RECTS STUB [0-9A-F]*' | cut -d' ' -f3 > "$S/stub.txt"
}
run 512
[ -s "$OUT/r512/stub.txt" ] && [ "$(cat "$OUT/r512/stub.txt")" != "$DISPF" ] || fail "512 KB: WRectangle's stub goes to bank GF's dispatcher"
ok "512 KB: the rectangles drawn by bank G (their stubs as built: \$$(cat "$OUT/r512/stub.txt")); $(tr '\n' ' ' < "$OUT/r512/sum.txt")"
for r in 1024 2048; do
	run $r
	[ "$(cat "$OUT/r$r/stub.txt")" = "$DISPF" ] || fail "$r KB: WRectangle's stub goes to $(cat "$OUT/r$r/stub.txt"), not bank GF's (DispF \$$DISPF)"
	cmp -s "$OUT/r512/sum.txt" "$OUT/r$r/sum.txt" || { diff "$OUT/r512/sum.txt" "$OUT/r$r/sum.txt"; fail "$r KB: bank GF's pixels are not bank G's"; }
	ok "$r KB: the rectangles drawn by bank GF (DispF \$$DISPF), both screens the same sums as bank G's"
done
echo "GATE RECTS PASS"
