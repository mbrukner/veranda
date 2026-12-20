#!/bin/bash
# Gate pixel (DECISIONS V740-V749): Pixel Editor (apps/pixel), icons,
# sprites and tiles for developers, in the kernel's canvas mode.
#
#   tools/gate_pixel.sh
#
# 1. the kernel, the SDK installed; apps/pixel built against it (its CVT
#    an application: class PixelEditor, 320x240, VRND, its colour and
#    small icons; main RAM under the C stack) and its test build (PX_TEST:
#    tests/pixel_play.c, tests/cpaint_player.s, the script
#    tests/pixel_script.h, which tests/pixel_script.py writes); glyphs.h
#    what mkglyphs.py writes; Target.cvt, a program without icons
# 2. the session (AUTOSTART.cvt): an icon drawn (box, frame, line, fill,
#    two strokes, one undone with Ctrl+Z), Small icon from large, a GEOS
#    icon drawn; saved (icon.txt, small.txt, icon.pbm); Icons to a
#    program (Target.cvt); Icons from a program, saved as back.txt; a
#    sprite of 16 x 16 drawn, a colour's red set, the frame duplicated
#    flipped, turned and shifted, saved (ship.spr, ship.pal), exported as C and BASIC,
#    played; tiles of 8 x 8, two drawn, two map cells set, saved
#    (land.til, .pal, .map, .att, .mhd); ship.spr opened again and saved as
#    ship2.spr; (V810-V815) frame 1 with the onion skin, a hitbox drawn, two
#    animations (walk 0-1 ping-pong, idle 0), saved (ship2.ani); (V800-V806)
#    land.til opened, a tile drawn, the map made 128 x 128 in the map view
#    and painted (fill, flips, palette rows, a block, the eyedropper, copy
#    and paste, a metatile, cells at the far ends through the scroll bars),
#    attributes (solid, ladder, water), saved as world.til (.map .att .mhd
#    .mtl), exported as C and BASIC; (V820-V825) Try it (F5) with ship2.spr:
#    moved right, gravity on (G) down to the solid floor, Esc; ship2.spr
#    opened again (its .ani read) and saved as hero.spr, exported as C;
#    (V804) old.til and old.map (1.0.7's 64 x 64 pixel preview, no .mhd;
#    check_pixel.py --old writes them) opened and saved as old2.til;
#    a stroke, then Ctrl+Q: asked about the change (Esc)
# 3. tests/check_pixel.py: each file against the steps drawn again in
#    Python, Target.cvt against vpack.add_icon3's bytes, small.txt against
#    mkicons3.reduce
# 4. screenshots at 2x (vram2png --color --scale 2): icon, sprite,
#    playing, tiles, opened, onion, tilesopen (V830), map, attrs, asksave; tryit composed by
#    tests/pixel_tryit.py (the tile layer and the sprite as VERA shows
#    them); pretry and posttry: the editor's VRAM the same before and after
#    Try it (pixel_tryit.py --same)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/pixel
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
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
TOP=$(pwd)
$PY tests/pixel_script.py "$OUT/pixel_script.h" && cmp -s "$OUT/pixel_script.h" tests/pixel_script.h \
	|| fail "tests/pixel_script.h is not what tests/pixel_script.py writes"
$PY apps/pixel/mkglyphs.py --check || fail "apps/pixel/glyphs.h is not what mkglyphs.py writes"
shot() { sed -n "s|^/\* shot $1 \([0-9]*\) \*/|\1|p" tests/pixel_script.h; }

mkdir -p "$OUT/app" "$OUT/test"
make -s -C apps/pixel SDK="$SDK" OUT="$TOP/$OUT/app" >"$OUT/app/build.log" 2>&1 \
	|| { cat "$OUT/app/build.log"; fail "Pixel Editor does not build"; }
A=$OUT/app/PixelEd.cvt
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$A" 'geos type')" = 6 ] && [ "$(field "$A" class)" = 'PixelEditor V1.0' ] \
	&& [ "$(field "$A" mode)" = 320x240 ] && [ "$(field "$A" veranda)" = True ] || fail "PixelEd.cvt: type, class, mode"
case "$(field "$A" icon3)" in "16 tiles,"* | "1"[0-9]" tiles,"*) ;; *) fail "PixelEd.cvt: no colour icon (icon.txt)" ;; esac
case "$(field "$A" icon16)" in [1-4]" tiles,"*) ;; *) fail "PixelEd.cvt: no small icon of its own (small.txt)" ;; esac
end=$(sed -n 's/^BSS *[0-9A-F]* *\([0-9A-F]*\).*/\1/p' "$OUT/app/pixel.map" | head -1)
[ $((16#$end)) -lt $((0x8400)) ] || fail "main RAM: BSS to \$$end, over the C stack (\$8400-\$87FF)"
ok "Pixel Editor builds: main RAM \$0801-\$${end#00} (the C stack below \$8800 from \$8400), overlays 1-5 and 7-12 in banks"

make -s -C apps/pixel test SDK="$SDK" OUT="$TOP/$OUT/test" >"$OUT/test/build.log" 2>&1 \
	|| { cat "$OUT/test/build.log"; fail "Pixel Editor's test build"; }

# Target.cvt: a program of the SDK's template header, no colour icon
T=$OUT/target
mkdir -p "$T"
$PY -c 'import sys; open(sys.argv[1], "wb").write(bytes((i * 37 + 11) & 255 for i in range(3000)))' "$T/t.bin"
printf 'name = Target\nclass = Target\nversion = 1.0\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$T/t.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$T/Target.cvt" "$T/t.hdr" "$T/t.bin" >/dev/null || fail "vpack Target"
$PY tests/check_pixel.py --old "$T" || fail "old.til, old.map"

# run <dir> <cvt> <seconds>
run() {
	mkdir -p "$1"
	cp "$2" "$1/AUTOSTART.cvt"
	cp "$T/Target.cvt" "$T/old.til" "$T/old.map" "$1/"
	cp build/VERANDA.PRG build/VERANDA.SYS "$1/"
	(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT "$3" "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
}
R=$OUT/run
run "$R" "$OUT/test/PixelEd.cvt" 900
[ -f "$R/dump.bin" ] || { tr -d '\r' < "$R/console.txt" | grep -a "PIXEL\|PANIC" | tail -10; fail "the session did not end"; }
echo "== the session"
$PY tests/check_pixel.py "$R" "$T/Target.cvt" || { tr -d '\r' < "$R/console.txt" | grep -a "PIXEL\|PANIC" | tail -30; fail "the session"; }
c=$(tr -d '\r' < "$R/console.txt")
[ "$(echo "$c" | grep -ac 'PIXEL UNDONE')" = 1 ] || fail "undo: Ctrl+Z through the kernel's menu keys (PIXEL UNDONE once)"
echo "$c" | grep -aq 'PIXEL PLAYING' || fail "the animation did not play (PIXEL PLAYING)"
[ "$(echo "$c" | grep -ac 'PIXEL ASK SAVE')" = 1 ] || fail "Quit with a change not saved: not asked (PIXEL ASK SAVE once)"
for f in "~PIXEL.TMP" "~BAK.TMP"; do [ ! -e "$R/$f" ] || fail "$f left"; done
for w in START RUNNING END; do
	[ "$(echo "$c" | grep -ac "PIXEL TRY $w")" = 1 ] || fail "Try it: PIXEL TRY $w not once"
done
echo "$c" | grep -aq 'PIXEL TRY GRAVITY ON' || fail "Try it: G did not turn gravity on"
# (the hitbox 3, 2, 10 x 12 from x 136: over the water, down to row 20's solid cells at y 160)
at=$(echo "$c" | sed -n 's/^.*PIXEL TRY AT \([0-9]*\) \([0-9]*\)$/\1 \2/p')
[ "$at" = "00136 00146" ] || fail "Try it: the sprite at $at, not 136 146 (on the solid floor)"
ok "Try it: the sprite moved right (x 136), fell with gravity onto the solid floor (y 146: its hitbox's bottom on row 20), Esc back"
# (V831) the scroll and the sprite written together in the vertical blank: a
# screenshot cannot show tearing (the emulator's dump is one moment), so the
# program counts the writes that ended outside VGA's blank (lines 480-524)
fl=$(echo "$c" | sed -n 's/^.*PIXEL TRY FRAMES \([0-9]*\) LATE \([0-9]*\)$/\1 \2/p')
[ -n "$fl" ] && [ "${fl% *}" -gt 0 ] && [ "${fl#* }" = 00000 ] || fail "Try it: scroll and sprite writes outside the blank (frames, late: ${fl:-none})"
ok "Try it: ${fl% *} frames' scroll and sprite written in the vertical blank (none late)"
t=$(echo "$c" | sed -n 's/^.*TIME SCREEN \([0-9A-F]*\)$/\1/p' | tail -1)
ok "undo (Ctrl+Z), the animation, Quit with a change asked (Esc: Cancel), saving safely (no temporary file left); the whole screen drawn in $((16#${t:-0})) cycles"
t=$(echo "$c" | sed -n 's/^.*TIME MAPEDIT \([0-9A-F]*\)$/\1/p' | tail -1)
[ -n "$t" ] || fail "no TIME MAPEDIT: the map edit area was never drawn"
ok "(V841) the map edit area drawn in $((16#$t)) cycles (the last time)"
$PY tools/vram2png.py --color --scale 2 "$R/dump.bin" "$OUT/end.png" 320 240 || fail "vram2png"

# the screenshots: the session stopped there
for s in icon sprite playing tiles opened onion tilesopen map attrs pretry tryit posttry asksave; do
	S=$OUT/shot-$s
	mkdir -p "$S/b"
	make -s -C apps/pixel test SDK="$SDK" OUT="$TOP/$S/b" TESTFLAGS=-DPX_STOP="$(shot $s)" >"$S/build.log" 2>&1 \
		|| { cat "$S/build.log"; fail "the $s shot's build"; }
	run "$S" "$S/b/PixelEd.cvt" 600
	[ -f "$S/dump.bin" ] || fail "the $s shot: no dump"
	if [ $s = tryit ]; then
		$PY tests/pixel_tryit.py "$S/dump.bin" "$OUT/$s.png" 2 >"$S/tryit.txt" || fail "pixel_tryit ($s)"
		grep -q '^layer 0: map 128 x 128 at \$02A00, tiles 8 x 8 at 4 bpp at \$02800' "$S/tryit.txt" \
			&& grep -q '^sprite 4: 16 x 16 at 4 bpp' "$S/tryit.txt" || { cat "$S/tryit.txt"; fail "Try it's VRAM: not the map and the sprite"; }
		ok "Try it's screen: $(head -1 "$S/tryit.txt"); $(sed -n 2p "$S/tryit.txt")"
	else
		$PY tools/vram2png.py --color --scale 2 "$S/dump.bin" "$OUT/$s.png" 320 240 || fail "vram2png ($s)"
	fi
	if [ $s = map ] || [ $s = attrs ]; then         # (V841: the map's rows as 1.0.8 drew them)
		$PY tests/pixel_mapview.py "$OUT/$s.png" 2 $s >"$S/mapview.txt" || { cat "$S/mapview.txt"; fail "the $s shot's map view"; }
		ok "the $s shot's map view: the cells, flips, palette rows$([ $s = attrs ] && echo ' and attributes') as before V841"
	fi
done
r=$($PY tests/pixel_tryit.py --same "$OUT/shot-pretry/dump.bin" "$OUT/shot-posttry/dump.bin") || fail "after Try it: $r"
ok "after Try it, $r as before it"
ok "screenshots: $OUT/icon.png, sprite.png, playing.png, tiles.png, opened.png, onion.png, tilesopen.png, map.png, attrs.png, tryit.png, asksave.png, end.png"
echo "GATE pixel: PASS"
