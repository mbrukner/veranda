#!/bin/bash
# Gate console (DECISIONS V400-V409): Veranda Console (apps/console), a
# console in a window: VeraBASIC's runtime runs BASIC lines at once, with
# MS-DOS's and the X16's DOS commands, under ROM R49.
#
#   tools/gate_console.sh     (OUT=dir, default build/gate/console; R49=the
#                              ROM image; CON_JOBS=n sessions at a time)
#
# 1. the kernel and the SDK; Veranda Console built against it (an
#    application, 640x480, API 6, documents BAT, its colour icon in 9
#    tiles), the front end's main RAM part within the interpreter's code's
#    place, its banks within 8 KB, main RAM's room for a program's names
#    (2,048 at least); its test build (IDE_TEST: tests/edit_play.s plays
#    CON.PLY); VeraBASIC and VeraBASIC Run still build
# 2. the sessions (tests/console_gate.py: their keys and what they must
#    leave), several at a time: basic, keys, help (host folders), files (an
#    SD card image: the files checked on the image afterwards), the
#    screenshots' dark runs, aside (2 MB, tests/vbasic/vb_desk.s the
#    desktop that brings it back)
# 3. screenshots: $OUT/dir.png, dir-dark.png (a prompt with DIR's output),
#    basic.png, basic-dark.png (a BASIC session), help.png, help-dark.png
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/console}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH
JOBS=${CON_JOBS:-6}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$R49" ] || fail "no ROM R49 at $R49"
rm -rf "$OUT"
mkdir -p "$OUT"
TOP=$(pwd)
OUT=$(cd "$OUT" && pwd)

# 1. the builds
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
mkdir -p "$OUT/k"
cp build/VERANDA.SYS build/VERANDA.PRG "$OUT/k/"
K=$OUT/k
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$OUT/sdk
make -s -C apps/console SDK="$SDK" OUT="$OUT/app" >"$OUT/app.log" 2>&1 || { grep -v Warning "$OUT/app.log" | tail; fail "Veranda Console does not build"; }
make -s -C apps/console SDK="$SDK" OUT="$OUT/test" test >"$OUT/test.log" 2>&1 || { grep -v Warning "$OUT/test.log" | tail; fail "Veranda Console's test build does not build"; }
A=$OUT/app/Console.cvt
T=$OUT/test/Console.cvt
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$A" 'geos type')" = 6 ] && [ "$(field "$A" veranda)" = True ] && [ "$(field "$A" mode)" = 640x480 ] \
	&& [ "$(field "$A" documents)" = BAT ] && [ "$(field "$A" class)" = "VerandaCons V1.0" ] \
	|| fail "Console.cvt: not an application (VRND, 640x480, class VerandaCons, documents BAT)"
[ "$(field "$A" icon3)" = "9 tiles, 144 ink pixels" ] || fail "Console.cvt: its colour icon ($(field "$A" icon3))"
$PY - "$OUT/app" "$OUT/test" <<'EOF' || fail "the sizes"
import re, sys
def segs(path):
    out = {}
    for m in re.finditer(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', open(path).read(), re.M):
        out[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return out
def lbl(path, name):
    for ln in open(path):
        if ln.strip().endswith(' .' + name):
            return int(ln.split()[1], 16)
for d in sys.argv[1:]:
    rt, fe = segs(d + '/conrt.map'), segs(d + '/con.map')
    s0, s1 = lbl(d + '/conrt.lbl', '_ide_s0'), lbl(d + '/conrt.lbl', '_ide_s1')
    low = max(fe[s][1] for s in ('LOWENT', 'CODE', 'RODATA', 'DATA', 'BSS') if s in fe) + 1
    if low > s1:
        sys.exit('FAIL  the front end\'s main RAM part ends at $%04X, its place at $%04X' % (low, s1))
    banks = {}
    for n in (1, 2, 3):
        e = max(fe[s][1] for s in ('B%dCODE' % n, 'B%dRO' % n, 'B%dBSS' % n) if s in fe) + 1
        if e > 0xC000:
            sys.exit('FAIL  bank B%d ends at $%04X' % (n, e))
        banks[n] = e - 0xA000
    room = 0x8600 - (rt['BSS'][1] + 1)
    if 'test' not in d:
        if room < 2048:
            sys.exit('FAIL  main RAM for a program\'s names: %d bytes (2,048 at least)' % room)
        print('ok    the sizes: the front end\'s main RAM part $%04X-$%04X (%d of %d bytes: %d free); its banks '
              'B_HELP %d, B_CMD %d, B_DOS %d of 8,192; main RAM for a BASIC program\'s names %d bytes '
              '(the runtime\'s BSS to $%04X)' % (s0, low - 1, low - s0, s1 - s0, s1 - low, banks[1], banks[2], banks[3],
                                                room, rt['BSS'][1]))
EOF
mkdir -p "$OUT/vb"
make -s -C apps/vbasic SDK="$SDK" OUT="$OUT/vb" all ide >"$OUT/vb.log" 2>&1 || fail "VeraBASIC (the editor, Run) does not build"
ok "Veranda Console builds against the installed SDK (VRND, 640x480, VerandaCons, BAT, its icon in 9 tiles), its test build; VeraBASIC and VeraBASIC Run still build"

# 2. the sessions: $1 its name, $2 the script's session, $3 light|dark, $4 host|sd|aside
session() {
	local d=$OUT/s/$1 sc=$2 dk=$3 kind=$4 ram=512
	rm -rf "$d"
	mkdir -p "$d/card/VERANDA/HELP"
	local C=$d/card
	$PY tests/console_gate.py script "$sc" "$C" || { echo script > "$d/fail"; return; }
	cp "$T" "$C/AUTOSTART.cvt"
	cp "$K/VERANDA.SYS" "$C/"
	[ "$dk" = dark ] && $PY tests/check_theme.py prefs "$C/Veranda Prefs.cvt" 5 13 4 0 129
	if [ "$kind" = aside ]; then
		cp "$OUT/desk/SHELL.cvt" "$C/"
		cp "$OUT/desk/SHELL.cvt" "$C/VERANDA/"
		ram=2048
	fi
	if [ "$kind" = sd ]; then
		$PY tools/vcard.py make --mb 64 "$d/sd.img" "$C" >/dev/null
		cp "$K/VERANDA.PRG" "$d/"
		(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$R49" -sdcard sd.img -prg VERANDA.PRG \
			-run -warp -sound none -echo -dump V -rtc -ram $ram > console.txt 2>&1) || true
	else
		cp "$K/VERANDA.PRG" "$C/"
		(cd "$C" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$R49" -prg VERANDA.PRG -run \
			-warp -sound none -echo -dump V -rtc -ram $ram > ../console.txt 2>&1) || true
		[ -f "$C/dump.bin" ] && mv "$C/dump.bin" "$d/"
	fi
	echo done > "$d/done"
}
export -f session
export OUT T EMU R49 PY K
mkdir -p "$OUT/desk"
ca65 --cpu 65C02 -I "$SDK/include" -o "$OUT/desk/desk.o" tests/vbasic/vb_desk.s || fail "tests/vbasic/vb_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$OUT/desk/desk.bin" "$OUT/desk/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = VbDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$OUT/desk/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$OUT/desk/SHELL.cvt" "$OUT/desk/desk.hdr" "$OUT/desk/desk.bin" >/dev/null || fail "vpack the test desktop"
SESS=("basic basic light host" "keys keys light host" "help help light host" "files files light sd"
	"basic-dark basic dark host" "help-dark help dark host" "files-dark files dark sd" "aside aside light aside"
	"wins wins light host" "overlap overlap light host")
printf '%s\n' "${SESS[@]}" | xargs -P "$JOBS" -L 1 bash -c 'session "$@"' _
ok "${#SESS[@]} sessions run (ROM R49, $JOBS at a time)"

# 3. their checks, the screenshots
for s in "${SESS[@]}"; do
	read n sc dk kind <<< "$s"
	d=$OUT/s/$n
	[ -f "$d/fail" ] && fail "$n: $(cat "$d/fail")"
	[ -f "$d/dump.bin" ] || { tr '\r' '\n' < "$d/console.txt" | grep -a "VB|\|HUNG\|PANIC" | tail -5; fail "$n: the session did not end"; }
	where=$d/card
	[ "$kind" = sd ] && where=$d/sd.img
	$PY tests/console_gate.py check "$sc" "$d/console.txt" "$where" > "$d/check.txt" || { cat "$d/check.txt"; fail "$n"; }
	[ "$dk" = light ] && sed 's/^/  /' "$d/check.txt" | sed 's/^  ok    /ok    /'
	[ "$dk" = dark ] && ok "$n: the same, in dark mode"
done
shot() { $PY tools/vram2png.py --color "$OUT/s/$1/dump.bin" "$OUT/$2.png" 2>/dev/null || fail "$2.png"; }
shot files dir
shot files-dark dir-dark
shot basic basic
shot basic-dark basic-dark
shot help help
shot help-dark help-dark
shot wins wins
shot overlap overlap
# (V840) a program's windows over one another as VeraBASIC Run draws them
$PY tests/vbasic/check_overlap.py region "$OUT/s/overlap/dump.bin" || fail "overlap.png: overlap.bas's windows"
# (V684, V685) after a program with its own window the console's rows are
# drawn again (its text, not the paper alone, in rows 0-6 of the console:
# the banner, the lines typed); the picture also shows the status bar's
# "Folder: /" right after CD .. (V685; looked at, not measured)
$PY - "$OUT/wins.png" <<'EOF' || fail "wins.png: the console after a program with its own window"
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
px = im.load()
paper = px[600, 4 * 8 + 7 * 8 + 4]          # (an empty row's right end)
def inked(y0, y1, x0=8, x1=600):
    return sum(1 for y in range(y0, y1) for x in range(x0, x1) if px[x, y] != paper)
n = inked(4 * 8, 4 * 8 + 7 * 8)
if n < 400:
    sys.exit('FAIL  the console\'s first rows after the window: %d pixels of ink (empty)' % n)
print('ok    (V684) the console drawn again after a program with its own window: %d pixels of text in its first rows' % n)
EOF
ok "screenshots: $OUT/dir.png, dir-dark.png (DIR at the prompt), basic.png, basic-dark.png (a BASIC session),"
ok "  help.png, help-dark.png (HELP), wins.png (V684: after a program with a window; V685: Folder: / after CD ..),"
ok "  overlap.png (V840: a program's windows over one another, as VeraBASIC Run draws them)"
echo "GATE console: PASS"
