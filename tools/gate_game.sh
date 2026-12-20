#!/bin/bash
# Gate game (DECISIONS V850-V869): the SDK's game template and gamekit,
# headless in the emulator.
#
#   tools/gate_game.sh   (OUT=dir; EMU, ROM: x16emu and its ROM; R49: ROM
#                         R49 for the VeraBASIC starter; GAME_BASIC=0: not)
#
# 1. the kernel and the SDK (gamekit in veranda.lib, include/gamekit.h,
#    template/game, docs/GAMEKIT.md); the template's data are
#    tools/gameart.py's, gkfont.c tools/gkfont.py's
# 2. newapp.py --template game: a new game, its names in main.c, app.hdr
#    and the Makefile, its data beside it; built and checked (vpack.py
#    --check); main RAM to its BSS's end within the program's room
# 3. its test build (tests/game_test.c: keys typed by a script) in the
#    emulator: the game runs; the fox walks right, picks a berry up, falls
#    into the pond and stops at its far wall (the pause logs 116 208: the
#    collision); it pauses and goes on in place; it jumps out and goes on
#    right; Esc ends it; no frame late (gk_wait's writes all in the
#    vertical blank) or slow; VERA's registers, palette and sprites after
#    the game are what they were before it
# 4. screenshots (tests/game_shot.py): the start, and paused in the pond
#    ("PAUSED", "BERRIES 01/13", "SCORE 00010" on layer 1; the fox's
#    sprite where the log says)
# 5. the level and the fox as a PC paints them (gameart.py --pictures),
#    made into the files again by tools/veranda-pixel.py: the game plays
#    the same with them (the same places logged)
# 6. Berry Hill.bas (the VeraBASIC starter) in VeraBASIC Run's test build
#    under ROM R49: the same files; Right held: a berry, the pond's far
#    wall (116 208); a screenshot; Esc: the screen back, the score printed
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/game}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
TOP=$(pwd)
[ -x "$EMU" ] || fail "no emulator at $EMU"
[ -f "$ROM" ] || fail "no ROM at $ROM"

# 1. the builds, the data
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$OUT/sdk
for f in include/gamekit.h template/game/main.c template/game/level.att "template/game/Berry Hill.bas" \
		docs/GAMEKIT.md tools/veranda-pixel.py; do
	[ -f "$SDK/$f" ] || fail "the SDK has no $f"
done
ar65 l "$SDK/lib/veranda.lib" | grep -q gkplay.o || fail "veranda.lib has no gamekit"
$PY tools/gameart.py --check sdk/template/game >/dev/null || fail "sdk/template/game's data are not tools/gameart.py's"
$PY tools/gkfont.py --check >/dev/null || fail "sdk/lib/gamekit/gkfont.c is not tools/gkfont.py's"
ok "the SDK: gamekit in veranda.lib, gamekit.h, template/game, GAMEKIT.md, veranda-pixel.py; the data gameart.py's"

# 2. newapp.py --template game
(cd "$OUT" && PATH=$CC65_HOME/bin:$PATH $PY "$SDK/tools/newapp.py" "Fox Trail" fox --template game --author Gate \
	> new.log 2>&1) || { tail "$OUT/new.log"; fail "newapp.py --template game"; }
G=$OUT/fox
[ -f "$G/Fox Trail.cvt" ] || fail "no Fox Trail.cvt"
grep -q '^name *= Fox Trail$' "$G/app.hdr" || fail "app.hdr's name"
grep -q '#define APP_NAME "Fox Trail"' "$G/main.c" || fail "main.c's name"
grep -q 'FOXTRAIL RUNNING' "$G/main.c" && grep -q 'FOXTRAIL RUNNING' "$G/Makefile" || fail "the log line"
for f in level.til level.pal level.map level.att level.mhd hero.spr hero.pal hero.ani "Berry Hill.bas"; do
	cmp -s "$G/$f" "sdk/template/game/$f" || fail "newapp.py: $f"
done
seg() { sed -n "s/^$2  *\([0-9A-F]*\)  *\([0-9A-F]*\).*/\1 \2/p" "$1"; }
size=$(stat -c %s "$G/app.bin")
bss=$(seg "$G/app.map" BSS | cut -d' ' -f2)
[ -n "$bss" ] && [ $((16#$bss)) -lt $((0x8000)) ] || fail "main RAM to \$$bss"
gk=$(awk '/^Modules list:/{m=1} /^Segment list:/{m=0} m && /^[^ ]/{g=($0 ~ /gk[a-z]*\.o/)} m && g && /CODE|RODATA|DATA/ {sub(/.*Size=/,""); s+=strtonum("0x" $1)} END{print s}' "$G/app.map")
ok "newapp.py --template game: \"Fox Trail\" (its names, its data), built and checked: $size bytes,"
ok "  main RAM to \$$bss (gamekit's code and constants $gk bytes)"

# 3. the test build: $1 the folder, $2 more CFLAGS; the log in $1/run/game.log
testrun() {
	local d=$1
	make -s -C "$d" CFLAGS="-Dmain=app_main -DEnterDeskTop=gt_quit -Dgk_begin=gt_begin $2" \
		EXTRA="$TOP/tests/game_test.c $TOP/tests/sdk_play.s" runfolder > "$d/build.log" 2>&1 \
		|| { cat "$d/build.log"; fail "the test build ($d)"; }
	cp "$TOP/build/VERANDA.PRG" "$TOP/build/VERANDA.SYS" "$d/run/"
	(cd "$d/run" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run -warp \
		-sound none -echo -dump V > console.txt 2>&1) || true
	tr -d '\r' < "$d/run/console.txt" | grep -a -o "GAME.*\|FOXTRAIL RUNNING\|TEMPLATE GAME RUNNING\|PANIC.*" \
		> "$d/run/game.log" || true
}
want() { grep -q "^$2" "$1" || { cat "$1"; fail "$3: no \"$2\" ($1)"; }; }
cp -r "$G" "$OUT/t"
rm -f "$OUT/t"/*.o "$OUT/t/app.bin"
testrun "$OUT/t" ""
L=$OUT/t/run/game.log
want "$L" "FOXTRAIL RUNNING" "the game"
want "$L" "GAME BLANK INK POINTER OFF" "the loading's screen (V1284: dark, no pointer)"
want "$L" "GAME BERRY" "the berry"
want "$L" "GAME PAUSE AT 00116 00208" "the pond's wall"
want "$L" "GAME GO ON AT 00116 00208" "the pause"
want "$L" "GAME QUIT" "Esc"
# "GAME END SCORE s FRAMES f LATE l SLOW w AT x y": the field after $2 (a number)
field() { grep "^GAME END" "$1" | sed -n "s/.* $2 0*\([0-9][0-9]*\).*/\1/p" | head -1; }
gameend() {
	local f=$1 what=$2
	grep -q "^GAME END" "$f" || { cat "$f"; fail "$what: no GAME END"; }
	score=$(field "$f" SCORE) frames=$(field "$f" FRAMES) ex=$(field "$f" AT)
	[ "$score" -ge 10 ] || fail "$what: the score ($f)"
	[ "$ex" -gt 116 ] || fail "$what: the fox did not get out of the pond ($f)"
	grep -q "^GAME END.* LATE 00000 SLOW 00000 " "$f" || fail "$what: frames late or slow ($f)"
}
gameend "$L" "the game"
[ "$(grep -c '^GAME REGS' "$L")" = 2 ] || fail "the registers' lines"
[ "$(grep '^GAME REGS' "$L" | sort -u | wc -l)" = 1 ] || { grep '^GAME REGS' "$L"; fail "VERA is not as it was after the game"; }
ok "the loading: the pointer hidden and the screen in the ink's colour before the game's screen (V1284)"
ok "the game: a berry, the pond's far wall (paused at 116 208, on again in place), out of the pond (x $ex),"
ok "  Esc: score $score, $frames frames, none late or slow; VERA's registers, palette and sprites as before"

# 4. screenshots: $1 the frame, $2 the picture
shot() {
	rm -rf "$OUT/s$1"
	cp -r "$G" "$OUT/s$1"
	rm -f "$OUT/s$1"/*.o "$OUT/s$1/app.bin"
	testrun "$OUT/s$1" "-DGAME_STOP=$1"
	[ -f "$OUT/s$1/run/dump.bin" ] || fail "no dump at frame $1"
	$PY tests/game_shot.py "$OUT/s$1/run/dump.bin" "$OUT/$2" 2 > "$OUT/$2.txt" || fail "game_shot.py ($2)"
}
shot 250 start.png
shot 480 pond.png
want "$OUT/pond.png.txt" "sprite 2: 16 x 16 at 4 bpp" "the fox's sprite"
grep -q "PAUSED" "$OUT/pond.png.txt" || fail "no PAUSED on layer 1 ($OUT/pond.png.txt)"
grep -q "BERRIES 01/13" "$OUT/pond.png.txt" || fail "no BERRIES 01/13 ($OUT/pond.png.txt)"
grep -q "SCORE 00010" "$OUT/pond.png.txt" || fail "no SCORE 00010 ($OUT/pond.png.txt)"
grep -q "BERRIES 00/13" "$OUT/start.png.txt" || fail "no BERRIES 00/13 at the start ($OUT/start.png.txt)"
ok "screenshots: $OUT/start.png, $OUT/pond.png (PAUSED, BERRIES 01/13, SCORE 00010, the fox's sprite)"

# 5. veranda-pixel.py's files from pictures
$PY tools/gameart.py --pictures "$OUT/pc" || fail "gameart.py --pictures"
VP="$PY $SDK/tools/veranda-pixel.py"
$VP level "$OUT/pc/hill.png" --key 443366 --attributes "$OUT/pc/hill-att.png" --names 5=berry,6=goal,7=start \
	-o "$OUT/pc/level" -q || fail "veranda-pixel.py level"
$VP sprite "$OUT/pc/fox.png" --size 16x16 --anim idle:0-1:3 --anim walk:2-5:12 --anim jump:6:8:once --hitbox 4,2,8,14 \
	-o "$OUT/pc/hero" -q || fail "veranda-pixel.py sprite"
cp -r "$G" "$OUT/p"
rm -f "$OUT/p"/*.o "$OUT/p/app.bin"
cp "$OUT"/pc/level.* "$OUT"/pc/hero.* "$OUT/p/"
cmp -s "$OUT/p/level.map" "$G/level.map" && cmp -s "$OUT/p/level.til" "$G/level.til" && fail "the converted level is the template's own files"
testrun "$OUT/p" ""
want "$OUT/p/run/game.log" "GAME BERRY" "the converted level"
want "$OUT/p/run/game.log" "GAME PAUSE AT 00116 00208" "the converted level"
gameend "$OUT/p/run/game.log" "the converted level"
ok "veranda-pixel.py: the level and the fox from PC pictures (other tile numbers) play the same: a berry,"
ok "  the pond's far wall at 116 208, out of it, no frame late or slow"

# 6. the VeraBASIC starter
if [ "${GAME_BASIC:-1}" = 0 ] || [ ! -f "$R49" ]; then
	echo "skip  Berry Hill.bas (GAME_BASIC=0 or no ROM R49 at $R49)"
else
	B=$OUT/bas
	mkdir -p "$B/test" "$B/desk" "$B/p/berry.dir"
	$PY tools/vbgen.py >/dev/null || fail "vbgen.py"
	make -s -C apps/vbasic test SDK="$SDK" OUT="$B/test" > "$B/test/build.log" 2>&1 \
		|| { tail "$B/test/build.log"; fail "VeraBASIC Run's test build"; }
	ca65 --cpu 65C02 -I "$SDK/include" -o "$B/desk/desk.o" tests/vbasic/vb_desk.s || fail "tests/vbasic/vb_desk.s"
	ld65 -C "$SDK/cfg/app.cfg" -o "$B/desk/desk.bin" "$B/desk/desk.o" || fail "the test desktop"
	printf 'name = SHELL\nclass = VbDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$B/desk/desk.hdr"
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$B/desk/SHELL.cvt" "$B/desk/desk.hdr" "$B/desk/desk.bin" >/dev/null \
		|| fail "vpack the test desktop"
	$PY tools/vbasic.py check "$G/Berry Hill.bas" || fail "vbasic.py check Berry Hill.bas"
	cp "$G"/level.* "$G"/hero.* "$B/p/berry.dir/"
	# the test's lines: Right held from frame 30 to 150, then $1 > 0: a dump
	# and stop at that frame; $1 < 0: Esc at -$1
	bas() {
		$PY - "$G/Berry Hill.bas" "$B/p/berry.bas" "$1" <<'EOF' || fail "the test's lines"
import sys
src, dst, stop = sys.argv[1], sys.argv[2], int(sys.argv[3])
t = open(src).read()
a = "    IF PEEK($7F22) = 0 THEN j = j AND PEEK($7F20): j1 = j1 AND PEEK($7F21)\n"
add = "    IF TI - t0 > 30 AND TI - t0 < 150 THEN j = 254\n"
if stop > 0:
    add += ("    IF TI - t0 >= %d THEN PRINT \"STOP\"; x; y; score: POKE $7F10, $4C: POKE $7F11, $FF: "
            "POKE $7F12, $FF: POKE $9FB4, 1: SYS $7F10\n" % stop)
e = "  IF k$ = CHR$(27) THEN EXIT DO\n"
b = "SYS $7F10: t = PEEK($7F23)\nDO\n"
assert t.count(a) == 1 and t.count(e) == 1 and t.count(b) == 1
t = t.replace(a, a + add).replace(b, "SYS $7F10: t = PEEK($7F23): t0 = TI\nDO\n")
if stop < 0:
    t = t.replace(e, "  IF TI - t0 >= %d THEN k$ = CHR$(27)\n" % -stop + e)
open(dst, 'w').write(t)
EOF
		SD=0 TMO=120 MAP="$B/test/vbrun.map" R49="$R49" EMU="$EMU" \
			tests/vbasic/vb_session.sh "$B/s$2" "$B/test/VBRun.cvt" "$B/desk/SHELL.cvt" "$B/p/berry.bas" >/dev/null 2>&1 || true
	}
	bas 240 stop
	grep -q "^VB| STOP 116  208  10" "$B/sstop/x16.log" || { grep "VB|\|ERROR" "$B/sstop/x16.log"; fail "Berry Hill.bas: not at the pond's wall with a berry"; }
	[ -f "$B/sstop/dump.bin" ] || fail "Berry Hill.bas: no dump"
	$PY tests/game_shot.py "$B/sstop/dump.bin" "$OUT/basic.png" 2 > "$OUT/basic.png.txt" || fail "game_shot.py (basic)"
	grep -q "sprite 2: 16 x 16 at 4 bpp from \$04000 at 116, 192" "$OUT/basic.png.txt" || { cat "$OUT/basic.png.txt"; fail "Berry Hill.bas: the fox's sprite"; }
	grep -q "^sprite 0" "$OUT/basic.png.txt" && fail "Berry Hill.bas: the pointer shows"
	bas -240 esc
	grep -q "^VB| Berries: 1  of 13 , score 10" "$B/sesc/x16.log" || { grep "VB|\|ERROR" "$B/sesc/x16.log"; fail "Berry Hill.bas: Esc"; }
	grep -q "^VB END" "$B/sesc/x16.log" || fail "Berry Hill.bas: no END"
	[ -f "$B/sesc/dump.bin" ] && $PY tests/game_shot.py --regs "$B/sesc/dump.bin" | grep -q "scale 80 80" \
		|| fail "Berry Hill.bas: the screen not back at 640 x 480"
	ok "Berry Hill.bas (VeraBASIC Run, ROM R49): a berry, the pond's far wall (116 208) as the C game; the fox's"
	ok "  sprite, the pointer hidden ($OUT/basic.png); Esc: 640 x 480 back, the score printed"
fi
echo "GATE game: PASS"
