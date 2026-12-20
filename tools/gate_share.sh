#!/bin/bash
# Gate share (DECISIONS V940-V959): Veranda File Share (apps/share) and
# tools/x16share.py under ROM R49 at 512 KB, against the Wi-Fi card's
# firmware 1.2 (veranda-zimodem, AT+VFILE) as its stand-in on the PC.
#
#   tools/gate_share.sh        (OUT=... where the results go, default build/gate/share)
#
# 1. the kernel and the SDK; Veranda File Share built against it and its
#    test build (SH_TEST); its size; tools/x16share.py compiles and says
#    its usage
# 2. VFILE_SRC (veranda-zimodem with host/vfile.c: the firmware's core,
#    zimodem/src/vfile, on the PC): host/vfile built and its unit test;
#    session model: the stand-in for the card (host/vfile card: the core
#    with a real web server) and host/vfilex16.py (the X16's side in
#    Python, a folder its card), tests/share_session.py main through
#    x16share.py and HTTP: push, push again, backup and its resuming,
#    get, put, sum, mkdir, mv, rm, a task file, a wrong CRC, a wrong PIN
# 3. EMU_NET (an x16emu with the UART's tcp: back-end): the X16's program
#    itself, in real time (no -warp: the stand-in's timeouts are the
#    PC's), its serial line on the stand-in's socket:
#      main      tests/share_session.py main (as 2, on the emulator's host
#                folder), the speed measured; the end: the program says
#                goodbye, the modem's 57600 again (SHARE.RAW)
#      fallback  a stand-in whose link fails above 230400: 460800 tried,
#                fallen back from, 230400 works
#      nofw      stock Zimodem: the box's text (FAIL.RAW)
#      flaky     (V1040-V1045) a line (tests/share_proxy.py) that damages
#                every frame over 64 bytes at 460800: the hello and polls
#                work, the first listing does not; the X16 falls back to
#                230400 (goodbye, its rate found again), a listing, a put
#                and a get; SHARE.CFG remembers 230400; the next start
#                begins there (again); after CFGN clean sessions one start
#                tries 460800 once more and falls back again (stepup)
#      realroot  (V1060) an SD card image like a real card (tests/
#                share_bigroot.py: FAT32 7.3 GB, 5.9 GB used, 83 entries in
#                /, 150 in /GAMES, every kind of name): the listings go
#                through CMDR-DOS's directory code, not the host folder's;
#                at 460800, then (realslow) again at 57600 (SHARE.CFG);
#                the line through tests/share_proxy.py --frames, every
#                frame checked by tests/share_frames.py against the
#                firmware's Python model (V1062); RR_PROXY="<more
#                share_proxy.py options>" (e.g. "--slowd 1000": passes, slowly)
#      silent    the modem goes silent at 460800 when the first operation
#                comes (no goodbye answered): the X16 waits out the
#                modem's 10 s, finds its rate, 230400, the same checks
# Without VFILE_SRC or EMU_NET (tools/ci/gates.sh on GitHub): what can
# run, said so. ONLY=model|main|fallback|nofw|flaky|silent|realroot: that session only.
# Screenshots: $OUT/share.png nofw.png
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/share}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
if [ -z "${VFILE_SRC:-}" ]; then
	for d in "$HOME/Projects/veranda-zimodem-wt/v12" "$HOME/Projects/veranda-zimodem-wt/vfile" "$HOME/Projects/veranda-zimodem"; do
		[ -f "$d/host/vfile.c" ] && { VFILE_SRC=$d; break; }
	done
fi
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# 1. the program, its test build, the PC's tool
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/share all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/share does not build"; }
make -s -C apps/share test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/share's test build"; }
grep -q "good: no errors, no warnings" "$A/rel.log" || { cat "$A/rel.log"; fail "vpack --check"; }
SIZE=$(stat -c %s "$A/rel/share.bin")
END=$(awk '$1 == "BSS" && $2 ~ /^00/ { print $3 }' "$A/rel/share.map")
TEND=$(awk '$1 == "BSS" && $2 ~ /^00/ { print $3 }' "$A/test/share.map")
[ -n "$END" ] && [ -n "$TEND" ] || fail "no BSS in share.map"
# (app-c.cfg with a 1 KB C stack (V1061): the program and its variables below $8400, the stack $8400-$87FF)
[ $((0x$TEND)) -le $((0x8400)) ] || fail "the test build's variables past \$8400"
ok "Veranda File Share builds ($SIZE bytes; its variables to \$${END#00}, $((0x8400 - 0x$END)) bytes left below \$8400; the test build's to \$${TEND#00})"
$PY -c "import sys; compile(open(sys.argv[1]).read(), sys.argv[1], 'exec')" tools/x16share.py || fail "tools/x16share.py"
$PY tools/x16share.py --help | grep -q "backup <folder>" || fail "x16share.py --help"
ok "tools/x16share.py"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"

# 2. the firmware's core on the PC
if [ -z "${VFILE_SRC:-}" ]; then
	echo "      (no veranda-zimodem with host/vfile.c (VFILE_SRC): the sessions, V940-V959, not run)"
	echo "GATE share: PASS (build only)"
	exit 0
fi
V=$OUT/vfile
mkdir -p "$V"
make -s -C "$VFILE_SRC/host" OUT="$V" "$V/vfile" > "$V/build.log" 2>&1 || { cat "$V/build.log"; fail "veranda-zimodem's host/vfile does not build"; }
"$V/vfile" unit > "$V/unit.log" || { cat "$V/unit.log"; fail "host/vfile unit"; }
ok "host/vfile (the firmware's core on the PC): $(grep -c '^ok' "$V/unit.log") unit checks"

CPID=
XPID=
card() {        # $1 the folder, then the stand-in's options: CPORT HPORT set
	rm -f "$1/ports"
	"$V/vfile" card --portfile "$1/ports" --log "$1/card.log" ${ONCE---once} "${@:2}" > "$1/card.out" 2>&1 &
	CPID=$!
	for _ in $(seq 50); do [ -s "$1/ports" ] && break; sleep 0.1; done
	[ -s "$1/ports" ] || fail "the stand-in for the card does not start"
	read -r CPORT HPORT < "$1/ports"
}
ends() {
	for p in $XPID $CPID; do
		for _ in $(seq 100); do kill -0 "$p" 2>/dev/null || break; sleep 0.1; done
		kill "$p" 2>/dev/null || true
		wait "$p" 2>/dev/null || true
	done
	XPID=
	CPID=
}
trap ends EXIT

# a card folder as Veranda's
cardfolder() {
	local R=$1
	mkdir -p "$R/VERANDA/.SYSTEM/TASKS" "$R/VERANDA/APPS/Tools" "$R/DOCUMENTS"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$R/"
	cp "$A/SHELL.cvt" "$R/VERANDA/"
	printf 'Hello from the card.\r\n' > "$R/DOCUMENTS/Hello.txt"
}

if [ -z "${ONLY:-}" ] || [ "$ONLY" = model ]; then
echo "== model: the stand-in and the X16's side in Python (host/vfilex16.py)"
R=$OUT/model
mkdir -p "$R/card"
cardfolder "$R/card"
card "$R"
$PY "$VFILE_SRC/host/vfilex16.py" "$CPORT" "$R/card" > "$R/x16.log" 2>&1 &
XPID=$!
$PY tests/share_session.py main "$HPORT" "$R/card" "$R/work" > "$R/session.log" 2>&1 || { cat "$R/session.log"; tail "$R/x16.log"; fail "model"; }
ends
grep "^ok\|SPEED\|^      " "$R/session.log" | sed 's/^/      /' | tail -4
ok "model: $(grep -c '^ok' "$R/session.log") checks"
fi

# 3. the X16's program in the emulator
if [ ! -x "$EMU_NET" ] || ! "$EMU_NET" -h 2>&1 | grep -q "tcp:"; then
	echo "      (no $EMU_NET with -uart ... tcp:: the emulator's sessions not run)"
	echo "GATE share: PASS (build and the model only)"
	exit 0
fi

# $1 the folder, $2 seconds at most: the emulator on the stand-in's socket
emu() {
	local R=$1
	cp "$A/test/Share.cvt" "$R/card/AUTOSTART.cvt"
	(cd "$R/card" && SDL_VIDEODRIVER=dummy timeout -s INT "$2" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		-sound none -echo -rtc -ram 512 -uartclock 14.7456 -uart 9FE0 "tcp:127.0.0.1:$CPORT" > ../console.txt 2>&1) || true
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
}

if [ -z "${ONLY:-}" ] || [ "$ONLY" = main ]; then
echo "== main: the program, push, backup, every operation, the speed"
R=$OUT/main
mkdir -p "$R/card"
cardfolder "$R/card"
card "$R" ${MAIN_OPTS:---late 40}       # (every 40th answer 70 ms late: the X16 waits in 25 ms slices, V951)
$PY tests/share_session.py main "$HPORT" "$R/card" "$R/work" > "$R/session.log" 2>&1 &
SPID=$!
emu "$R" 900
wait $SPID && sres=0 || sres=1
ends
grep -a "^SH " "$R/log.txt" > "$R/sh.txt" || true
[ $sres = 0 ] || { cat "$R/session.log"; tail -30 "$R/sh.txt"; fail "main: the session"; }
grep -q "^SH READY" "$R/sh.txt" || { tail "$R/sh.txt"; fail "main: never ready"; }
grep -q "^SH RATE 460800" "$R/sh.txt" || fail "main: not at 460800"
grep -q "^SH BACK AT 57600" "$R/sh.txt" || { tail "$R/sh.txt"; fail "main: the modem not back at 57600 after goodbye"; }
grep -q "^SH END" "$R/sh.txt" || fail "main: the program did not end"
grep -q "goodbye" "$R/card.log" || fail "main: no goodbye at the card"
[ ! -e "$R/card/VERANDA/.SYSTEM/TASKS/T1" ] || fail "main: a task file written"
ok "main: $(grep -c '^ok' "$R/session.log") checks; $(grep SPEED "$R/session.log" | sed 's/SPEED //; s/put \([0-9.]*\) get \([0-9.]*\)/to the X16 \1 KB\/s, from it \2 KB\/s/')"
grep "session is over" "$R/card.log" | sed 's/^ *[0-9.]* /      card: /'
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = fallback ]; then
echo "== fallback: a link that fails above 230400"
R=$OUT/fallback
mkdir -p "$R/card"
cardfolder "$R/card"
card "$R" ${FB_OPTS:---failabove 230400}
$PY tests/share_session.py fallback "$HPORT" "$R/card" "$R/work" > "$R/session.log" 2>&1 &
SPID=$!
emu "$R" 400
wait $SPID && sres=0 || sres=1
ends
grep -a "^SH " "$R/log.txt" > "$R/sh.txt" || true
[ $sres = 0 ] || { cat "$R/session.log"; tail -30 "$R/sh.txt"; fail "fallback: the session"; }
grep -q "^SH FALLBACK" "$R/sh.txt" && grep -q "^SH RATE 230400" "$R/sh.txt" || { tail "$R/sh.txt"; fail "fallback: not fallen back to 230400"; }
grep -q "^SH END" "$R/sh.txt" || fail "fallback: the program did not end"
ok "fallback: 460800 tried, 230400 works"
fi

# $1 the folder, then share_proxy.py's options: between the emulator and the
# stand-in (CPORT the proxy's port after it)
proxy() {
	rm -f "$1/pport"
	$PY tests/share_proxy.py "$CPORT" "$1/pport" "$1/proxy.log" "${@:2}" > "$1/proxy.out" 2>&1 &
	XPID=$!
	for _ in $(seq 50); do [ -s "$1/pport" ] && break; sleep 0.1; done
	[ -s "$1/pport" ] || fail "share_proxy.py does not start"
	read -r CPORT < "$1/pport"
}
# $1 the folder, $2 the name, $3 the session, $4 seconds, then the stand-in's
# options, "--" and the proxy's (none: no proxy)
fbrun() {
	local R=$1 N=$2 S=$3 T=$4
	shift 4
	local co=() po=()
	while [ $# -gt 0 ] && [ "$1" != "--" ]; do co+=("$1"); shift; done
	[ "${1:-}" = "--" ] && { shift; po=("$@"); }
	card "$R" "${co[@]}"
	[ ${#po[@]} -gt 0 ] && proxy "$R" "${po[@]}"
	$PY tests/share_session.py "$S" "$HPORT" "$R/card" "$R/work" > "$R/$N.session.log" 2>&1 &
	SPID=$!
	emu "$R" "$T"
	wait $SPID && sres=0 || sres=1
	ends
	grep -a "^SH " "$R/log.txt" > "$R/$N.sh.txt" || true
	cp "$R/card.log" "$R/$N.card.log"
	[ -f "$R/proxy.log" ] && mv "$R/proxy.log" "$R/$N.proxy.log"
	[ $sres = 0 ] || { cat "$R/$N.session.log"; tail -30 "$R/$N.sh.txt"; fail "$N: the session"; }
	grep -q "^SH END" "$R/$N.sh.txt" || { tail "$R/$N.sh.txt"; fail "$N: the program did not end"; }
}
cfgis() {       # $1 the folder, $2 the bytes SHARE.CFG should hold (hex)
	[ "$(od -An -tx1 "$1/card/VERANDA/.SYSTEM/SHARE.CFG" 2>/dev/null | tr -d ' \n')" = "$2" ]
}
# the fall-back's checks: $1 the sh.txt, $2 DROP BYE or DROP WAIT
fbcheck() {
	grep -q "^SH LOG The link at 460800 was not reliable; trying 230400\.$" "$1" || { tail -20 "$1"; fail "$N: not said"; }
	grep -q "^SH $2" "$1" || { tail -20 "$1"; fail "$N: not $2"; }
	grep -q "^SH RATE 230400" "$1" || { tail -20 "$1"; fail "$N: not at 230400 after"; }
	! grep -q "^SH FAIL" "$1" || { tail -20 "$1"; fail "$N: failed"; }
}

if [ -z "${ONLY:-}" ] || [ "$ONLY" = flaky ]; then
echo "== flaky: big frames damaged at 460800: the fall-back, the rate remembered"
R=$OUT/flaky
mkdir -p "$R/card"
cardfolder "$R/card"
N=flaky
fbrun "$R" flaky flaky 500 -- --bad 460800 --big 64
fbcheck "$R/flaky.sh.txt" "DROP BYE"
grep -q "damaged" "$R/flaky.proxy.log" || fail "flaky: nothing damaged"
# (V1061) why the listing stopped, in the log
grep -aEq "SH LOG   D [0-9]+ bytes, [0-9]+ tries in [0-9]+\.[0-9] s: none [0-9]+, cut [0-9]+, old [0-9]+, CRC [0-9]+$" "$R/log.txt" || { tail -20 "$R/flaky.sh.txt"; fail "flaky: no line of why the listing stopped"; }
grep -Eq "^SH LOG   frame 1, lines before it 0, DOS [0-9]+$" "$R/flaky.sh.txt" || { tail -20 "$R/flaky.sh.txt"; fail "flaky: no line of the listing's frame"; }
cfgis "$R" 53480101 || fail "flaky: SHARE.CFG not 230400 with 1 clean session"
ok "flaky: \"The link at 460800 was not reliable; trying 230400.\" goodbye, 230400, listing, put, get ($(grep -c '^ok' "$R/flaky.session.log") checks; $(grep -c damaged "$R/flaky.proxy.log") frames damaged)"
N=again
fbrun "$R" again again 300
grep -aq "SH LOG Starting at the speed that worked last time\." "$R/log.txt" || { tail "$R/again.sh.txt"; fail "again: not said"; }
! grep -aq "SH LOG Trying 460800" "$R/log.txt" || fail "again: 460800 tried"
grep -q "^SH RATE 230400" "$R/again.sh.txt" || fail "again: not at 230400"
cfgis "$R" 53480102 || fail "again: SHARE.CFG not 230400 with 2 clean sessions"
ok "again: the next start at 230400, 460800 not tried"
N=stepup
printf 'SH\001\003' > "$R/card/VERANDA/.SYSTEM/SHARE.CFG"
fbrun "$R" stepup flaky 500 -- --bad 460800 --big 64
grep -aq "SH LOG Trying one speed faster than last time\." "$R/log.txt" || { tail "$R/stepup.sh.txt"; fail "stepup: not said"; }
fbcheck "$R/stepup.sh.txt" "DROP BYE"
cfgis "$R" 53480101 || fail "stepup: SHARE.CFG not 230400 with 1 clean session"
ok "stepup: after 3 clean sessions 460800 tried once more, fallen back, 230400 kept"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = silent ]; then
echo "== silent: the modem silent at 460800 from the first operation"
R=$OUT/silent
mkdir -p "$R/card"
cardfolder "$R/card"
N=silent
ONCE= fbrun "$R" silent flaky 500 -- --silent 460800
fbcheck "$R/silent.sh.txt" "DROP WAIT"
grep -q "silent from here" "$R/silent.proxy.log" || fail "silent: never silent"
cfgis "$R" 53480101 || fail "silent: SHARE.CFG not 230400"
ok "silent: no goodbye answered, the modem's 10 s waited out, 230400, listing, put, get"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = realroot ]; then
echo "== realroot: an SD card image like a real card (FAT32, 7.3 GB, 5.9 GB used, 83 entries in /, 150 in /GAMES)"
R=$OUT/realroot
mkdir -p "$R/src"
cardfolder "$R/src"
cp "$A/test/Share.cvt" "$R/src/AUTOSTART.cvt"
$PY tests/share_bigroot.py "$R/src" "$R/card.img" "$R/names.json" > "$R/img.log" || { cat "$R/img.log"; fail "realroot: the image"; }
cp build/VERANDA.PRG "$R/"
printf 'SH\003\000' > "$R/SHARE.CFG"
# $1 the name, $2 the rate it should run at: the image as made (460800), or
# with SHARE.CFG saying 57600 (the rate of the hardware's report)
rrun() {
	local N=$1
	cp --sparse=always "$R/card.img" "$R/sd.img"
	[ "$2" = 57600 ] && { $PY tools/vcard.py add "$R/sd.img" "$R/SHARE.CFG" VERANDA/.SYSTEM || fail "$N: SHARE.CFG"; }
	card "$R"
	proxy "$R" --frames "$R/$N.frames" ${RR_PROXY:-}
	$PY tests/share_session.py realroot "$HPORT" "$R/names.json" "$R/work" > "$R/$N.session.log" 2>&1 &
	SPID=$!
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 400 "$EMU_NET" -rom "$ROM" -sdcard sd.img -prg VERANDA.PRG -run \
		-sound none -echo -rtc -ram 512 -uartclock 14.7456 -uart 9FE0 "tcp:127.0.0.1:$CPORT" > console.txt 2>&1) || true
	tr '\r' '\n' < "$R/console.txt" > "$R/$N.log.txt"
	wait $SPID && sres=0 || sres=1
	ends
	rm -f "$R/sd.img"
	grep -a "^SH " "$R/$N.log.txt" > "$R/$N.sh.txt" || true
	[ $sres = 0 ] || { cat "$R/$N.session.log"; tail -30 "$R/$N.sh.txt"; fail "$N: the session"; }
	grep -q "^SH RATE $2$" "$R/$N.sh.txt" || { tail "$R/$N.sh.txt"; fail "$N: not at $2"; }
	grep -q "^SH END" "$R/$N.sh.txt" || { tail "$R/$N.sh.txt"; fail "$N: the program did not end"; }
	! grep -q "^SH FAIL" "$R/$N.sh.txt" || { tail -20 "$R/$N.sh.txt"; fail "$N: failed"; }
	grep -q "^SH LOG Wrong PIN from 127.0.0.1$" "$R/$N.sh.txt" || { tail -20 "$R/$N.sh.txt"; fail "$N: the wrong PIN not said"; }
	mv "$R/proxy.log" "$R/$N.proxy.log"
	$PY tests/share_frames.py "$VFILE_SRC/host" "$R/$N.frames" > "$R/$N.frames.txt" || { cat "$R/$N.frames.txt"; fail "$N: the frames not as the model's"; }
	ok "$N: $(tail -1 "$R/$N.frames.txt")"
	ok "$N: $(grep -c '^ok' "$R/$N.session.log") checks at $2; $(grep -E '^ok.*ls /[^ ]*: [0-9]+ entries' "$R/$N.session.log" | sed 's/.*ls \([^:]*\): \([0-9]*\) entries.*(\(.*\))/\1 \2 in \3/' | tr '\n' ',' | sed 's/,$//; s/,/, /g')"
}
rrun realroot 460800
rrun realslow 57600
rm -f "$R/card.img"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = nofw ]; then
echo "== nofw: stock Zimodem"
R=$OUT/nofw
mkdir -p "$R/card"
cardfolder "$R/card"
card "$R" --nofirmware
emu "$R" 300
ends
grep -a "^SH " "$R/log.txt" > "$R/sh.txt" || true
grep -q "^SH FAIL File sharing needs the Wi-Fi card's Veranda Zimodem 1.2" "$R/sh.txt" || { tail "$R/sh.txt"; fail "nofw: not said"; }
grep -q "^SH END" "$R/sh.txt" || fail "nofw: the program did not end"
ok "nofw: \"File sharing needs the Wi-Fi card's Veranda Zimodem 1.2 or later.\""
fi
[ -n "${ONLY:-}" ] && { echo "GATE share: $ONLY only"; exit 0; }

$PY tests/ftp_shot.py "$OUT/main/card/SHARE.RAW" "$OUT/share.png" || fail "share.png"
$PY tests/ftp_shot.py "$OUT/nofw/card/FAIL.RAW" "$OUT/nofw.png" || fail "nofw.png"
[ -n "${KEEPRAW:-}" ] || rm -f "$OUT"/*/card/*.RAW
echo "screenshots: $(cd "$OUT" && ls *.png | tr '\n' ' ')"
echo "GATE share: PASS"
