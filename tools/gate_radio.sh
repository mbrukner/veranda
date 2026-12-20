#!/bin/bash
# Gate radio (DECISIONS V430-V439): Veranda Radio (apps/radio) under ROM R49
# at 512 KB.
#
#   tools/gate_radio.sh        (OUT=... where the results go, default build/gate/radio)
#
# 1. the kernel and the SDK; Veranda Radio built against it (Radio.cvt:
#    main RAM, overlays 1-3) and its test build (overlay 4: tests/radio_play.c);
#    the sizes; tools/check_ymwrite.py (play.s's YM2151 writes: 10 cycles
#    or more between the address and the value)
# 2. the songs: veranda-zimodem's host/vchipfiles.py (VCHIP_SRC, its own
#    test songs: a YM2151 VGZ at 4 MHz with a loop, an SN76489 VGM, a ZSM,
#    a ZIP of three tracks) and tests/midiplay_files.py (a MIDI file, a ZSM
#    for the card), served by host/vchipserve.py (HTTP/1.1 with Range, its
#    log of every request); host/vchip (the firmware's conversion built for
#    the PC) the reference stream
# 3. main: the emulator with the modem's stand-in and the firmware's
#    (EMU_VCHIP: x16-emulator-vchip, -uart ... modem:vchip=host/vchip;
#    -chiplog, every YM2151 and PSG write with its frame): the firmware
#    found; ym4m.vgz 65 s with the window drawn again every 40 frames: the
#    YM2151 writes the X16 makes, each at the reference's tick (frames from
#    the first), no underrun, no tick more than 1.03 frames after the one
#    before; Next: sn.vgm on the PSG (the same check), the pack's tracks
#    1-3 (Range: at most 3 requests a track, never the whole pack), the
#    ZSM; pause (no key-on, the PSG silent) and resume; dark mode; stop
#    (silent); the MIDI station (fetched whole: one GET; key-ons); the
#    card's ZSM and MIDI; (V503) Gate Sans in /VERANDA/FONTS: the tags in
#    it, the test tune's composer (Lucja Pioro with its Polish letters)
#    as Veranda's bytes
# 4. nofw: the stand-in without the firmware (stock Zimodem): the box
#    "Veranda Radio needs the optional Veranda Zimodem firmware", then
#    MIDI and a ZSM fetched by the X16 still play
# 5. nocard: no UART: the card's songs play, the web's say why not
# 6. inet (V960-V979; V1096: over the fast link at 16 kHz, inet8 the same
#    over vrnet at 8 kHz): internet radio: veranda-zimodem's AT+VMP3 (VMP3_SRC:
#    host/vmp3, the firmware's MP3 code built for the PC;
#    host/vmp3files.py's MP3s of its own tune; host/vmp3serve.py a station
#    with ICY titles, a playlist, a stream that drops, AAC) through
#    tests/zimreal.py --vmp3 (inet: and --vmlink, the firmware's own link
#    code, src/vmp3/vmlink.c, as host/vmlink.so), in real time with sound
#    (SDL's dummy driver, the emulator's -wav): the station plays 65 s with
#    the window drawn again every 300 frames, the ring never dry, the titles shown; pause and
#    resume; a PLS station (MP3 64 kbps, 22 kHz mono); the dropping
#    stream asked again by the firmware; AAC refused with the reason; a
#    ZSM on the chips after it. The WAV against what the firmware sent:
#    the X16's decoder's samples (host/vmp3model.py) found in the
#    emulator's output, aligned, their SNR (inet.wav kept)
# 7. ihang (V1050-V1052): internet radio when things go wrong, through
#    tests/zimreal.py --vmp3script (real time): no answer to AT+VMP3, ERROR
#    five times, a stream that stops (45 s), one cut short (asked again,
#    playing on), a line that changes and drops bytes after the start
#    (packets asked again with ATL, playing on), Esc while it plays (the
#    modem's stream ended, the interrupt vrnet's again)
# 8. hq (V1096): the fast link when things go wrong: frames lost and damaged
#    both ways, answers a second late, a station that stalls, the modem
#    silent in the middle of a station and back, no goodbye answered, the
#    stream cut, the modem busy; another station, a search while one plays,
#    pause, put aside and back; the CPU's share measured
# 9. hqdown (V1096): a modem or line that does not hold 460,800, then not
#    230,400: each fall back, the last to 8 kHz, its words, RADIO.CFG, and
#    the faster rate tried again later
# (hq, hqdown and inet need VMP3 1.1's host/vmlink.c in VMP3_SRC)
# (V1070) inet8 and ihang through the firmware's own packet code: tests/zimpkt.py
# builds zcommand.ino's sendNextPacket, reSendLastPacket, doLastPacket ...
# from VMP3_SRC for the PC, and tests/zimreal.py --realpkt answers the X16's
# XONs and ATLs with it, not with its own model of them; first zimpkt.py
# check: zimreal.py's model (what gate net meets) gives the same bytes as
# that code on random XONs, data, ATL/ATL0 and closes. In ihang the damaged
# station and the last one are paced in real time (rt=: a record at a time
# after the header, as a real station after its burst), so XONs meet the
# firmware's numbered empty answers between packets, as on the card.
# IHANG_SCRIPT: another --vmp3script for it; ZIMPKT_SRC: another
# zcommand.ino for the packets (tests/zimodem-pkt.patch's; no check then).
# Without EMU_VCHIP or VCHIP_SRC (tools/ci/gates.sh on GitHub): steps 1-2
# only, said so.
# ONLY=main|nofw|nocard|inet|inet8|ihang|hq|hqdown|find|hqcpu: that session only (no screenshots;
# hqcpu only so, V1100).
# Screenshots: $OUT/start.png play.png sn.png dark.png midi.png box.png nocard.png inet.png
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/radio}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_VCHIP=${EMU_VCHIP:-$HOME/Projects/x16-emulator-vchip/build/x16emu}
VCHIP_SRC=${VCHIP_SRC:-$HOME/Projects/veranda-zimodem-vchip}
# (V1070: firmware 1.2's tree, the one on the user's card, before the vmp3 branch's)
if [ -z "${VMP3_SRC:-}" ]; then
	VMP3_SRC=$HOME/Projects/veranda-zimodem-wt/v12
	[ -f "$VMP3_SRC/host/vmp3serve.py" ] || VMP3_SRC=$HOME/Projects/veranda-zimodem-wt/vmp3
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

# 1. the application and its test build
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/radio all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/radio does not build"; }
make -s -C apps/radio test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/radio's test build"; }
$PY tests/check_radio.py sizes "$A/rel" "$A/test" || fail "the sizes"
$PY tools/check_ymwrite.py > "$A/ymwrite.log" 2>&1 || { cat "$A/ymwrite.log"; fail "a YM2151 write too soon after its address"; }
ok "the YM2151 writes: $(tail -1 "$A/ymwrite.log")"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
$PY tools/fontcvt.py testfonts "$A/fonts" > /dev/null || fail "Gate Sans (tools/fontcvt.py testfonts)"
ok "Veranda Radio builds against the installed SDK (and its test build)"

# 2. the songs
if [ ! -f "$VCHIP_SRC/host/Makefile" ] || [ ! -f "$VCHIP_SRC/host/vchipfiles.py" ]; then
	echo "      (no $VCHIP_SRC/host: the sessions, V430-V439, not run)"
	echo "GATE radio: PASS (build only)"
	exit 0
fi
V=$OUT/vchip
mkdir -p "$V"
make -s -C "$VCHIP_SRC/host" OUT="$V" "$V/vchip" > "$V/build.log" 2>&1 || { cat "$V/build.log"; fail "veranda-zimodem's host/vchip does not build"; }
VCHIP=$V/vchip
SRV=$OUT/srv
mkdir -p "$SRV" "$OUT/mid"
$PY "$VCHIP_SRC/host/vchipfiles.py" "$SRV" > /dev/null || fail "host/vchipfiles.py"
$PY tests/midiplay_files.py "$OUT/mid" > /dev/null || fail "tests/midiplay_files.py"
cp "$OUT/mid/More/DESERT.MID" "$SRV/tune.mid"
for f in ym4m.vgz sn.vgm song.zsm; do
	"$VCHIP" convert "$SRV/$f" 5952,1,0 > "$V/$f.ref" || fail "host/vchip convert $f"
done
ok "the songs ($(ls "$SRV" | tr '\n' ' ')) and the reference streams ($("$VCHIP" info))"
if [ ! -x "$EMU_VCHIP" ] || ! "$EMU_VCHIP" -h 2>&1 | grep -q -- "-chiplog"; then
	echo "      (no $EMU_VCHIP with -chiplog and the modem's vchip=: the sessions, V430-V439, not run)"
	echo "GATE radio: PASS (build and songs only)"
	exit 0
fi

SRVPID=
server() {
	mkdir -p "$(dirname "$1")"
	rm -f "$1.port"
	$PY "$VCHIP_SRC/host/vchipserve.py" "$SRV" --log "$1.log" --portfile "$1.port" > /dev/null 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -s "$1.port" ] && break; sleep 0.1; done
	[ -s "$1.port" ] || fail "the songs' server does not start"
	PORT=$(cat "$1.port")
}
server_end() {
	[ -n "$SRVPID" ] && kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
	SRVPID=
}
ZIMPID=
DIRPID=
trap 'server_end; kill $ZIMPID $DIRPID 2>/dev/null || true' EXIT

# a session: $1 the folder, $2 the session, $3 seconds at most, $4 the UART's back-end ("" none)
run() {
	local R=$1 uart=$4
	mkdir -p "$R/VERANDA/.SYSTEM/TASKS" "$R/VERANDA/FONTS" "$R/MUSIC" "$R/DOCUMENTS"
	cp "$A/fonts/Gate Sans.cvt" "$R/VERANDA/FONTS/"     # (V503: the tags in Gate Sans 12)
	cp "$OUT/mid/SONG.ZSM" "$OUT/mid/More/DESERT.MID" "$R/MUSIC/"
	if [ "$2" = ihang ]; then
		{ echo "# gate radio's internet radio when things go wrong"
		  for n in silent error stall cut damage esc; do
			printf '[H %s]\nradio http://127.0.0.1:%s/quiet128.mp3\n' "$n" "$PORT"
		  done; } > "$R/VERANDA/STATIONS.TXT"
	elif [ "${2#hq}" != "$2" ]; then
		# (V1100) hqcpu at another rate: RADIO.CFG says it, as the menu's choice
		[ "$2" = hqcpu ] && [ -n "${HQ_RATE:-}" ] && printf "RD\\0\\0\\$(printf %o "$HQ_RATE")\\$(printf %o "${HQ_FMT:-1}")" > "$R/VERANDA/.SYSTEM/RADIO.CFG"
		{ echo "# gate radio's fast link"
		  for n in 0 1 2 3 4 5; do
			printf '[H %s]\nradio http://127.0.0.1:%s/quiet128.mp3\n' "$n" "$PORT"
		  done; } > "$R/VERANDA/STATIONS.TXT"
	elif [ "$2" = find ]; then
		printf '# gate radio: the list Radio comes with\n[Gate card]\n/MUSIC/SONG.ZSM\n\n[Gate radio]\nradio http://127.0.0.1:%s/tune64m.pls' "$PORT" > "$R/VERANDA/STATIONS.TXT"
	elif [ "${2%8}" = inet ]; then
		# (V1093: three stations played well at 230,400: 460,800 tried again, and kept)
		[ "$2" = inet ] && printf 'RD\1\3' > "$R/VERANDA/.SYSTEM/RADIO.CFG"
		cat > "$R/VERANDA/STATIONS.TXT" <<EOF
# gate radio's internet stations
[Gate radio]
radio http://127.0.0.1:$PORT/quiet128.mp3
[Gate playlist]
radio http://127.0.0.1:$PORT/tune64m.pls
[Gate drop]
radio http://127.0.0.1:$PORT/drop/tune128.mp3
[Gate AAC]
radio http://127.0.0.1:$PORT/aac
[Gate card]
/MUSIC/SONG.ZSM
EOF
	else
	cat > "$R/VERANDA/STATIONS.TXT" <<EOF
# gate radio's stations
[Gate chip]
http://127.0.0.1:$PORT/ym4m.vgz
http://127.0.0.1:$PORT/sn.vgm
http://127.0.0.1:$PORT/pack.zip
http://127.0.0.1:$PORT/song.zsm
[Gate MIDI]
http://127.0.0.1:$PORT/tune.mid
[Gate card]
/MUSIC/SONG.ZSM
/MUSIC/DESERT.MID
[Gate ZSM]
http://127.0.0.1:$PORT/song.zsm
EOF
	fi
	echo "${2%8}" > "$R/RADIO.TST"
	cp "${TESTCVT:-$A/test/Radio.cvt}" "$R/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$R/"
	cp "$A/SHELL.cvt" "$R/VERANDA/"
	local t0 U="" SND="-warp -sound none"
	t0=$(date +%s.%N)
	[ -n "$uart" ] && U="-uartclock 14.7456 -uart 9FE0 $uart"
	case "$2" in                    # (V960: real time, with sound: the FIFO drained, recorded)
	inet*|ihang|find|hq*) SND="-wav $2.wav" ;;
	esac
	[ "$2" = nofw ] && [ -z "${NOGIF:-}" ] && U="$U -gif box.gif,wait"     # (the box's picture: the emulator's GIF, a frame the test asks for)
	(cd "$R" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT "$3" "$EMU_VCHIP" -rom "$ROM" -prg VERANDA.PRG -run \
		$SND -echo -dump V -rtc -ram 512 -chiplog chip.log $U > console.txt 2>&1) || true
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	echo "      ($2: $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	grep -q "^RD END" "$R/log.txt" || { grep -a "^RD\|^MP\|ERR" "$R/log.txt" | tail -30; fail "$2: the session did not end"; }
}

if [ -z "${ONLY:-}" ] || [ "$ONLY" = main ]; then
echo "== main: the firmware's chip music, the pack, ZSM, pause, stop, MIDI, the card"
R=$OUT/main
server "$R/server"
run "$R" main 900 "modem:baud=57600,vchip=$VCHIP,vchiplog=$R/vchip.log,log=$R/modem.log"
server_end
$PY tests/check_radio.py main "$R" "$V" "$R/server.log" || fail "main"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = nofw ]; then
echo "== nofw: stock Zimodem: the box, then MIDI and ZSM fetched by the X16"
R=$OUT/nofw
server "$R/server"
run "$R" nofw 600 "modem:baud=57600,log=$R/modem.log"
server_end
$PY tests/check_radio.py nofw "$R" "$V" "$R/server.log" || fail "nofw"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = nocard ]; then
echo "== nocard: no Wi-Fi card: the card's songs"
R=$OUT/nocard
PORT=1
run "$R" nocard 300 ""
$PY tests/check_radio.py nocard "$R" "$V" "" || fail "nocard"
fi

# the internet radio's sessions: veranda-zimodem's AT+VMP3 (VMP3_SRC) built for the PC, the test MP3s
M=$OUT/mp3
B=$OUT/vmp3b
LINK=                           # (V1095) VMP3 1.1's fast link: host/vmlink.so, the firmware's code (none in an older tree)
mp3ready() {
	[ -x "$B/ready" ] && return
	mkdir -p "$M" "$B"
	make -s -C "$VMP3_SRC/host" OUT="$B" "$B/vmp3" > "$B/build.log" 2>&1 || { cat "$B/build.log"; fail "veranda-zimodem's host/vmp3 does not build"; }
	if [ -f "$VMP3_SRC/host/vmlink.c" ]; then
		make -s -C "$VMP3_SRC/host" OUT="$B" "$B/vmlink.so" > "$B/build.log" 2>&1 || { cat "$B/build.log"; fail "veranda-zimodem's host/vmlink.so does not build"; }
	fi
	$PY tests/zimpkt.py build "${ZIMPKT_SRC:-$VMP3_SRC/zimodem/zcommand.ino}" "$B/zimpkt.so" > "$B/zimpkt.log" 2>&1 || { cat "$B/zimpkt.log"; fail "the firmware's packet code does not build for the PC (tests/zimpkt.py)"; }
	[ -n "${ZIMPKT_SRC:-}" ] || $PY tests/zimpkt.py check "$B/zimpkt.so" 300 || fail "tests/zimreal.py's packets differ from the firmware's (tests/zimpkt.py check)"
	$PY "$VMP3_SRC/host/vmp3files.py" "$M" 24 > /dev/null 2>&1 || fail "host/vmp3files.py (lame or ffmpeg)"
	# (the first station's tune at 0.45: the emulator doubles a PCM sample and
	# limits it above 30,000, so the WAV is compared exactly only below that)
	if command -v lame > /dev/null; then
		lame --quiet --scale 0.45 -b 128 --cbr -m s "$M/tune.wav" "$M/quiet128.mp3" || fail "lame: quiet128.mp3"
	else
		ffmpeg -loglevel error -y -i "$M/tune.wav" -af volume=0.45 -b:a 128k "$M/quiet128.mp3" || fail "ffmpeg: quiet128.mp3"
	fi
	printf '#!/bin/sh\n' > "$B/ready"
	chmod +x "$B/ready"
}
# one of them: $1 the session, $2 seconds at most, then tests/zimreal.py's options
mp3run() {
	local R=$OUT/$1 name=$1 secs=$2
	shift 2
	mkdir -p "$R"
	rm -f "$R/server.port" "$R/zim.port"
	$PY "$VMP3_SRC/host/vmp3serve.py" "$M" --log "$R/server.log" --portfile "$R/server.port" > /dev/null 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -s "$R/server.port" ] && break; sleep 0.1; done
	[ -s "$R/server.port" ] || fail "the station's server does not start"
	PORT=$(cat "$R/server.port")
	if [ "$name" = find ]; then
		$PY tests/radio_dir.py --stream "http://127.0.0.1:$PORT" --portfile "$R/dir.port" --log "$R/dir.log" > "$R/dir.err" 2>&1 &
		DIRPID=$!
		for _ in $(seq 50); do [ -s "$R/dir.port" ] && break; sleep 0.1; done
		[ -s "$R/dir.port" ] || fail "tests/radio_dir.py does not start"
		local D=127.0.0.1:$(cat "$R/dir.port")
		set -- "$@" --hosts "de1.api.radio-browser.info=$D,all.api.radio-browser.info=$D"
	fi
	$PY tests/zimreal.py "$R" --vmp3 "$B/vmp3" --realpkt "$B/zimpkt.so" --mlog "$R/modem.log" "$@" > "$R/zim.err" 2>&1 &
	ZIMPID=$!
	for _ in $(seq 50); do [ -f "$R/zim.port" ] && break; sleep 0.1; done
	[ -f "$R/zim.port" ] || { cat "$R/zim.err"; fail "tests/zimreal.py does not start"; }
	run "$R" "$name" "$secs" "tcp:127.0.0.1:$(cat "$R/zim.port")"
	kill $ZIMPID $DIRPID 2>/dev/null || true
	wait $ZIMPID $DIRPID 2>/dev/null || true
	DIRPID=
	server_end
	[ ! -s "$R/zim.err" ] || { cat "$R/zim.err"; fail "$name: tests/zimreal.py"; }
}
want() { [ -z "${ONLY:-}" ] || [ "$ONLY" = "$1" ]; }

if [ ! -f "$VMP3_SRC/host/vmp3serve.py" ] || [ ! -f "$VMP3_SRC/host/vmp3model.py" ]; then
	echo "      (no $VMP3_SRC/host with AT+VMP3's: the internet radio sessions, V960-V1096, not run)"
else
mp3ready
[ -f "$B/vmlink.so" ] && LINK="--vmlink $B/vmlink.so"
if [ -z "$LINK" ]; then
	echo "      (no $VMP3_SRC/host/vmlink.c: the firmware there has no fast link: inet, hq and hqdown not run, V1090-V1096)"
fi
if want inet && [ -n "$LINK" ]; then
	echo "== inet: internet radio at 16 kHz (AT+VMP3=460800 through tests/zimreal.py --vmlink, real time)"
	mp3run inet 450 $LINK
	$PY tests/check_radio.py inet "$OUT/inet" "$VMP3_SRC/host" "$OUT/inet/server.log" || fail "inet"
	cp "$OUT/inet/inet.wav" "$OUT/inet.wav"
fi
if want inet8; then
	echo "== inet8: the same with the older firmware's AT+VMP3 (no fast link): 8 kHz by vrnet's packets"
	mp3run inet8 450
	$PY tests/check_radio.py inet8 "$OUT/inet8" "$VMP3_SRC/host" "$OUT/inet8/server.log" || fail "inet8"
fi
if want hq && [ -n "$LINK" ]; then
	echo "== hq: the fast link when things go wrong (tests/zimreal.py --linkscript, real time)"
	mp3run hq 700 $LINK --linkscript "${HQ_SCRIPT:-lose=4+hurt=4,latep=1000,stall=90000,muteback=12,ok,nobye,cut=90000,ok,busy=3,ok*9}"
	$PY tests/check_radio.py hq "$OUT/hq" "$VMP3_SRC/host" || fail "hq"
	rm -f "$OUT/hq/hq.wav"
fi
if [ "${ONLY:-}" = hqcpu ] && [ -n "$LINK" ]; then
	# (V1100: not in the gate's run) the CPU's share alone on a clean line, and
	# where the radio's passes spend it (the emulator's cycle counter):
	# tests/check_radio.py cpu; HQ_RATE= another VERA rate (58: 22 kHz, over
	# 921,600 baud: V1103); HQCPU_SCRIPT= the link's (max=460800: at 460,800)
	echo "== hqcpu: the CPU's share at ${HQ_RATE:-42} (a clean line, real time)"
	# (its own test build: RD_TM, the cycle counts)
	mkdir -p "$A/tm"
	make -s -C apps/radio test SDK="$SDK" OUT="$A/tm" TESTFLAGS=-DRD_TM TESTAFLAGS="--asm-define RD_TM" > "$A/tm.log" 2>&1 || { cat "$A/tm.log"; fail "apps/radio's RD_TM build"; }
	TESTCVT=$A/tm/Radio.cvt mp3run hqcpu 300 $LINK --linkscript "${HQCPU_SCRIPT:-ok}"
	$PY tests/check_radio.py cpu "$OUT/hqcpu" || fail "hqcpu"
	rm -f "$OUT/hqcpu/hqcpu.wav"
fi
if want hqdown && [ -n "$LINK" ]; then
	echo "== hqdown: the rates it falls back to (real time)"
	mp3run hqdown 700 $LINK --linkscript "max=230400,ok,mute=8,ok,late=1000"
	$PY tests/check_radio.py hqdown "$OUT/hqdown" "$VMP3_SRC/host" || fail "hqdown"
	rm -f "$OUT/hqdown/hqdown.wav"
fi
if want ihang; then
	echo "== ihang: vrnet's way when things go wrong (tests/zimreal.py --vmp3script, real time)"
	mp3run ihang 420 --vmp3script "${IHANG_SCRIPT:-silent,error*5,stall=40000,cut=30000,ok,damage=30+rt=16000,ok+rt=0}"
	$PY tests/check_radio.py ihang "$OUT/ihang" "" "" || fail "ihang"
	rm -f "$OUT/ihang/ihang.wav"
fi
if want find; then
	echo "== find: Find stations (tests/radio_dir.py the directory, tests/zimreal.py --realpkt, real time)"
	mp3run find 420 $LINK
	$PY tests/check_radio.py find "$OUT/find" "" "" || fail "find"
	rm -f "$OUT/find/find.wav"
	for p in FIND FIND2 FPLAY FBACK; do
		$PY tests/ftp_shot.py "$OUT/find/$p.RAW" "$OUT/$(echo $p | tr 'A-Z' 'a-z').png" || fail "$p.png"
	done
fi
fi
[ -n "${ONLY:-}" ] && { echo "GATE radio: $ONLY only"; exit 0; }

$PY -c "from PIL import Image; import sys; Image.open(sys.argv[1]).convert('RGB').save(sys.argv[2])" "$OUT/nofw/box.gif" "$OUT/box.png" \
	|| fail "box.png (the emulator's GIF of the firmware's box)"
for p in main/START main/PLAY main/SN main/DARK main/MIDI nocard/NOCARD inet/INET; do
	f=$OUT/$p.RAW
	[ "$p" = inet/INET ] && [ ! -d "$OUT/inet" ] && continue
	[ -f "$f" ] || fail "no screen $p"
	$PY tests/ftp_shot.py "$f" "$OUT/$(basename "$p" | tr 'A-Z' 'a-z').png" || fail "$p.png"
done
[ -n "${KEEPRAW:-}" ] || rm -f "$OUT"/*/dump.bin "$OUT"/*/*.RAW
echo "screenshots: $(cd "$OUT" && ls *.png | tr '\n' ' ')"
echo "GATE radio: PASS"
