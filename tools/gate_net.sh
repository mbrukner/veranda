#!/bin/bash
# Gate net (DECISIONS V98): vrnet, the SDK's TCP sockets through a Zimodem
# Wi-Fi modem, under ROM R49, with the emulator's Zimodem back-end
# (-uart 9FE0 modem: the "modem" branch of the user's UART emulator, its
# UART.md); the test application tests/net_app.c against test servers on
# localhost (tests/net_servers.py: an echo server, a file server).
#
#   tools/gate_net.sh           (OUT=... where the results go, default build/gate/net;
#                                ONLY=review: section 6 alone)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" (default
# ~/Projects/x16-emulator-modem/build/x16emu, else the UART emulator's);
# R49: the ROM (~/Downloads/Release.R49.ROM.Image/rom.bin).
#
# 1. the kernel and the SDK (vrser, vrnet in lib/veranda.lib; vrnet.h,
#    vrser.h; docs/NET.md); the test application built against it
# 2. main (57600): the emulated modem starts at 38400 (as if a program left
#    it there): vrnet tries AT at 57600 (the rate wanted first, V272) and
#    115200 (noise), 38400 answers,
#    ATB57600, its OK at 57600; Packet16's profile (ATE0V1X1Q0&M&D,
#    ATS40=254S45=0S0=0, ATF3; V633: ATH first, bare); two sockets at once: the echo
#    server gets 16,384 bytes (every byte value, "+++", "NO CARRIER 1",
#    XON, XOFF, a packet header, pseudo-random bytes) and sends them back,
#    the file server sends 65,536 bytes and closes; every byte checked
#    both ways (in the program, and the echo server's copy here); Alt+Tab
#    (switchReq) while the file comes: put aside, the test desktop
#    (tests/term_desk.s) 3 s, brought back, both go on; then a host that
#    never answers (the modem's stall=): NET_ETIMEOUT after 15 s, the
#    main loop never blocked (the longest gap between its passes < 20
#    frames, the busy pointer's 1/3 s), the modem asked again until it
#    answers; a closed port: NET_ERR; the echo again
# 3. main with the modem at 115200 (its rate at power-on: ATB57600), and
#    (V272) at 57600, the rate wanted: AT answered at once, no ATB; and
#    (V711) midi: the modem at $9F80 behind the emulator's serial MIDI
#    card at $9F60 (-midicard: the same 16C550, its scratch register too;
#    SF2: a SoundFont, default FluidR3_GM's): the probe takes $9F60 (the
#    first UART found, nothing saved), the modem does not answer there,
#    vrnet moves on to $9F80, saves it (VERANDA/.SYSTEM/MODEM.CFG "9F80"),
#    and the whole session runs there; the MIDI card never got a byte at
#    its divisor 32 (31250 baud)
# 4. nomodem: nothing on the line (-uart 9FE0 file:): the five rates
#    tried, NET_FAULT with NET_ENOMODEM, the main loop running
# 5. nocard: no UART: net_start returns NET_ENOCARD
# 6. (V630-V637) review: tests/net_review.c (vrnet and vrhttp) against
#    tests/zimreal.py in real time: the modem's ids past 255 (from 254 and
#    from 1000), an ATT answered ERROR (a closing socket freed and hung up;
#    a payload with ath, atz, at&f run by the modem, then the profile
#    again), a packet stopped half way whose rest forges a NO CARRIER and a
#    packet for the other connection, vrhttp's kept connection with two
#    hosts the old hash took for one, a request longer than the send ring
#    to a server that closes at once; the profile's and net_stop's bare ATH;
#    every C read of ser_frames ser_now()
#    (V890) tls: zimreal as Veranda Zimodem 1.1 (--vtls 1.1: certificates
#    checked; --tlsfail): a refused certificate's "TLS ERROR 3" made
#    NET_ETLS - 3 and its words; net_nocheck_on's AT+VTLS=NEXT0 before each
#    TLS dial and before no plain one, answered before the dial; STARTTLS
#    (net_starttls) made and refused (NET_ETLS - 5); a TLS socket closed
#    between its NEXT0 and its dial: AT+VTLS=NEXT1, no ATCS. tlsstock: the
#    stock firmware: the same host connects, one NEXT0 answered ERROR (the
#    dial after it all the same) and no AT+VTLS after it, STARTTLS NET_ERR
# Screenshot: $OUT/net.png (the composed display, tools/vram2png.py).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/net}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
[ -x "$EMU_NET" ] || EMU_NET=${EMU_UART:-$HOME/Projects/x16-emulator-uart/build/x16emu}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || fail "$EMU_NET has no -uart modem back-end (the emulator's modem branch)"
rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
TOP=$(pwd)
for f in include/vrnet.h include/vrser.h docs/NET.md src/vrsync.c; do
	[ -f "$SDK/$f" ] || fail "the SDK has no $f"
done
for o in vrnet.o vrserc.o vrser.o vrsync.o; do
	ar65 t "$SDK/lib/veranda.lib" | grep -qx "$o" || fail "veranda.lib has no $o"
done
ok "the SDK installs vrnet.h, vrser.h, docs/NET.md and src/vrsync.c; veranda.lib holds vrnet, vrser"

# 1. the test application and the test desktop
A=$OUT/app
mkdir -p "$A"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -m "$A/net.map" -o "$A/net.bin" \
	tests/net_app.c "$SDK/lib/veranda.lib" > "$A/build.log" 2>&1 || { cat "$A/build.log"; fail "tests/net_app.c does not build"; }
printf 'name = NetTest\nclass = NetTest\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/app.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/NetTest.cvt" "$A/app.hdr" "$A/net.bin" >/dev/null || fail "vpack the test application"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
ok "tests/net_app.c builds against the installed SDK ($(stat -c %s "$A/net.bin") bytes)"

freeport() { $PY -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])'; }
# the servers for one run, in folder $1; sets EPORT, FPORT
servers() {
	mkdir -p "$1"
	rm -f "$1/ready"
	$PY tests/net_servers.py "$1" > "$1/servers.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$1/ready" ] && break; sleep 0.1; done
	[ -f "$1/ready" ] || fail "the test servers do not start"
	read -r EPORT FPORT < "$1/ready"
}
servers_end() {
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
}
# run the test application in folder $1 with NET.TST $2 for at most $3
# seconds (more arguments: the emulator's)
run() {
	local dir=$1 tst=$2 secs=$3
	shift 3
	mkdir -p "$dir"
	cp "$A/NetTest.cvt" "$dir/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$dir/"
	echo "$tst" > "$dir/NET.TST"
	(cd "$dir" && SDL_VIDEODRIVER=dummy timeout -s INT "$secs" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V "$@" > console.txt 2>&1) || true
	tr '\r' '\n' < "$dir/console.txt" > "$dir/log.txt"
}
val() { sed -n "s/^$2 //p" "$1/log.txt" | head -1; }

# 2, 3. the main session
main_session() {
	local name=$1 rate=$2 mrate=$3 addr=${4:-9FE0}
	shift 3
	[ $# -gt 0 ] && shift
	echo "== $name: two sockets at $rate baud (the modem left at $mrate, at \$$addr), Alt+Tab, a host that never answers"
	local R=$OUT/$name
	servers "$R/srv"
	local STALL
	STALL=$(freeport)
	run "$R" "main $EPORT $FPORT $STALL $((rate / 100))" 400 \
		-uartclock 14.7456 -uart "$addr" "modem:baud=$mrate,stall=$STALL,ctimeout=20,log=$TOP/$R/modem.log" "$@"
	servers_end
	[ -f "$R/dump.bin" ] || { tail -12 "$R/log.txt"; fail "$name: the session did not end"; }
	grep -q "^NET END$" "$R/log.txt" || { grep "^NET" "$R/log.txt" | tail -12; fail "$name: the test application failed"; }
	$PY - "$R" "$rate" "$mrate" <<-'EOF' || fail "$name"
	import json, os, re, sys
	sys.path.insert(0, 'tests')
	import net_servers as ns
	r, rate, mrate = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
	log = open(os.path.join(r, 'log.txt'), encoding='latin-1').read().split('\n')
	net = {}
	for l in log:
	    m = re.match(r'^(NET [A-Z+ ]+?) (-?\d+)$', l)
	    if m:
	        net.setdefault(m.group(1), int(m.group(2)))
	def need(c, msg):
	    if not c:
	        sys.exit('FAIL  ' + msg)
	# the modem's side: the rate looked for, the profile, the commands
	ml = open(os.path.join(r, 'modem.log'), encoding='latin-1').read().split('\n')
	cmds = [(int(m.group(1)), m.group(2)) for m in (re.match(r'^@(\d+) (.*)$', l) for l in ml) if m]
	ats = [c for b, c in cmds if c.startswith('AT')]
	ratecmds = [c for c in ats if c.startswith('ATB')]
	if rate == mrate:
	    need(not ratecmds, 'no ATB wanted at the modem\'s own rate: %s' % ratecmds)
	    need(ats[0] == 'AT', 'the first command %r' % ats[:2])
	else:
	    need(ratecmds == ['ATB%d' % rate], 'ATB: %s' % ratecmds)
	    tried = sum(1 for l in ml if l.startswith('@%d ' % mrate) and l.endswith(' AT'))
	    need(tried >= 1, 'AT at the modem\'s rate')
	prof = ['ATH', 'ATE0V1X1Q0&M&D', 'ATS40=254S45=0S0=0', 'ATF3']   # (V633: ATH first, bare)
	i = ats.index(prof[0])
	need(ats[i:i + 4] == prof, 'the profile: %s' % ats[i:i + 4])
	need(all(b == rate for b, c in cmds[cmds.index((rate, prof[0])):]), 'every command after the sync at %d' % rate)
	conns = [l for l in ml if l.startswith('CONNECT ')]
	need(len(conns) == 3, 'three connections made: %s' % conns)
	need(any(l.startswith('STALL ') for l in ml) and any('timeout' in l for l in ml), 'the stalled connect, its ERROR after ctimeout')
	need(any('Connection refused' in l for l in ml), 'the closed port refused')
	att = [c for c in ats if c.startswith('ATT')]
	need(max(int(c[3:]) for c in att) == 254, 'ATT at most 254 bytes')
	# both ways, byte for byte
	sent = ns.echo_bytes()
	e1 = open(os.path.join(r, 'srv', 'echo1.bin'), 'rb').read()
	need(e1 == sent, 'the echo server got %d bytes, %s' % (len(e1), 'equal' if e1 == sent else 'not equal to what was sent'))
	e2 = open(os.path.join(r, 'srv', 'echo2.bin'), 'rb').read()
	need(e2 == b'after', 'the second echo: %r' % e2)
	need(net.get('NET ECHO OK') == len(sent), 'the program\'s check of the echo: %s' % net.get('NET ECHO OK'))
	need(net.get('NET FILE OK') == 65536 and net.get('NET FILE EOF') == 65536, 'the file: %s' % net.get('NET FILE OK'))
	# Alt+Tab
	text = '\n'.join(log)
	at = 0
	for w in ['NET ALT+TAB AT', 'TASK ASIDE', 'TERMDESK WAITED', 'TASK BACK', 'NET BACK AT', 'NET FILE EOF']:
	    k = text.find(w, at)
	    need(k >= 0, 'Alt+Tab: %r not in order' % w)
	    at = k
	# the timeout, the main loop
	need(net.get('NET STALL FAILED') == -2, 'the stall: %s' % net.get('NET STALL FAILED'))
	sf = net.get('NET STALL FRAMES', 0)
	need(880 <= sf <= 960, 'NET_ETIMEOUT after %d frames (15 s wanted)' % sf)
	need(net.get('NET REFUSED') == -1, 'the closed port: %s' % net.get('NET REFUSED'))
	gap = net.get('NET MAXGAP', 999)
	need(gap < 20, 'the main loop\'s longest gap %d frames' % gap)
	need(net.get('NET LOST', 1) == 0, 'bytes lost in the UART or the ring: %s' % net.get('NET LOST'))
	need(net.get('NET BADCRC', 1) == 0, 'bad CRCs: %s' % net.get('NET BADCRC'))
	fr = net.get('NET BOTH FRAMES', 1)
	ff = net.get('NET FILE FRAMES', 1)
	print('ok    the modem\'s rate: %s; Packet16\'s profile, then every command at %d' %
	      ('AT at %d answered, no ATB' % rate if rate == mrate else
	       'the modem found at %d (AT at the rate wanted, then from 115200 down; noise at the others), ATB%d, its OK at the new rate' % (mrate, rate), rate))
	print('ok    two sockets at once: the echo server got all %d bytes sent (every byte value, "+++", "NO CARRIER 1", XON, XOFF, a header) '
	      'and the program got them back, equal; the file, 65,536 bytes, equal, then NET_ECLOSED' % len(sent))
	print('ok    %d frames for both (%.1f s; the file alone %.1f s: %d bytes/s); %d XONs, %d packets, %d empty, %d ATT, %d XON retries; '
	      'nothing lost in the UART or the ring, no bad CRC' % (fr, fr / 60, ff / 60, 65536 * 60 // ff, net['NET PULLS'],
	      net['NET PACKETS'], net['NET EMPTIES'], net['NET SENDS'], net['NET XONRETRY']))
	print('ok    Alt+Tab at byte %d of the file: put aside (asideVector: the packet arriving taken whole), the desktop\'s 3 s, '
	      'brought back at byte %d: both transfers went on to the end' % (net['NET ALT+TAB AT'], net['NET BACK AT']))
	print('ok    a host that never answers: NET_FAILED, NET_ETIMEOUT after %d frames (%.1f s); the main loop never waited '
	      '(longest gap %d frames); the modem answered again after %d frames; a closed port NET_ERR; the echo again: "after"' %
	      (sf, sf / 60, gap, net.get('NET RECOVERED FRAMES', 0), ))
	EOF
}
if [ "$ONLY" != review ]; then          # (ONLY=review: section 6 alone)
main_session main 57600 38400
$PY tools/vram2png.py --color "$OUT/main/dump.bin" "$OUT/net.png" 2>/dev/null || true
main_session main2 57600 115200
main_session main3 57600 57600
SF2=${SF2:-/usr/share/soundfonts/FluidR3_GM.sf2}
if [ -f "$SF2" ]; then
	mkdir -p "$OUT/midi/VERANDA/.SYSTEM"   # (MODEM.CFG's folder; with a /VERANDA
	cp "$A/SHELL.cvt" "$OUT/midi/VERANDA/" # the switcher looks for the desktop there)
	main_session midi 57600 57600 9F80 -midicard 9F60 -sf2 "$SF2"
	R=$OUT/midi
	# (net_start's port: the probe's first UART; the session itself ran at
	# $9F80: the modem there saw every connection, checked above)
	[ "$(val "$R" "NET PORT")" = 96 ] || fail "midi: net_start took \$9F$(printf %X "$(val "$R" "NET PORT")"), not \$9F60 (the first found)"
	[ "$(head -c 4 "$R/VERANDA/.SYSTEM/MODEM.CFG" 2>/dev/null)" = 9F80 ] || fail "midi: MODEM.CFG is not 9F80"
	grep -q "Serial MIDI: Warning: improper divisor" "$R/console.txt" || fail "midi: AT was not tried at \$9F60 first"
	N=$(grep -c "^@57600 AT$" "$R/modem.log")
	ok "midi: the MIDI card at \$9F60 asked first (its bytes at a divisor not 32: the emulator's card dropped them), then the modem at \$9F80, saved in MODEM.CFG ($N AT at 57600 there)"
else
	echo "skip  midi: no SoundFont (SF2=$SF2) for the emulator's -midicard"
fi

echo "== nomodem: nothing on the line"
R=$OUT/nomodem
run "$R" "nomodem 0 0 0 576" 120 -uartclock 14.7456 -uart 9FE0 "file:,$TOP/$R/out.bin"
[ -f "$R/dump.bin" ] || { tail -8 "$R/log.txt"; fail "nomodem: the session did not end"; }
[ "$(val "$R" "NET NOMODEM")" = -6 ] || { grep "^NET" "$R/log.txt"; fail "nomodem: not NET_ENOMODEM"; }
F=$(val "$R" "NET FRAMES")
GAP=$(val "$R" "NET MAXGAP")
[ "$GAP" -lt 20 ] || fail "nomodem: the main loop's longest gap $GAP frames"
N=$($PY -c 'import sys; print(open(sys.argv[1], "rb").read().count(b"AT\r"))' "$R/out.bin")
[ "$N" = 5 ] || fail "nomodem: AT sent $N times, want 5 (one a rate)"
ok "nomodem: AT at each of the five rates, then NET_FAULT, NET_ENOMODEM, after $F frames; the main loop's longest gap $GAP frames"

echo "== nocard: no UART"
R=$OUT/nocard
run "$R" "nocard 0 0 0 576" 60
grep -q "NET START -7$" "$R/log.txt" && grep -q "^NET END$" "$R/log.txt" || { grep "^NET" "$R/log.txt"; fail "nocard"; }
ok "nocard: net_start returns NET_ENOCARD at once"
fi

# 6. (V630-V637) the review sessions: tests/net_review.c (with the SDK's
#    vrhttp) against tests/zimreal.py (Zimodem as its firmware behaves:
#    tools/zimreal.inc.sh), in real time, and tests/net_review_servers.py
. tools/zimreal.inc.sh
echo "== review: the modem's ids past 255, ERROR to ATT, a packet cut short, vrhttp's kept connection, net_stop's ATH"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -I "$SDK/src" -I "$SDK/src/net" -C "$SDK/cfg/app-c.cfg" -m "$A/rev.map" -o "$A/rev.bin" \
	tests/net_review.c "$SDK/src/net/vrhttp.c" "$SDK/lib/veranda.lib" > "$A/rev.log" 2>&1 || { cat "$A/rev.log"; fail "tests/net_review.c does not build"; }
printf 'name = NetReview\nclass = NetReview\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/rev.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/NetReview.cvt" "$A/rev.hdr" "$A/rev.bin" >/dev/null || fail "vpack the review application"
# (V635) every C read of ser_frames is ser_now(): vrser.h's macro; no C file declares ser_frames itself
printf '#include <vrser.h>\nunsigned int f(void) { return ser_frames; }\n' > "$A/frames.c"
cc65 -t none --cpu 65C02 -O -I "$SDK/include" -o "$A/frames.s" "$A/frames.c" || fail "vrser.h's ser_frames"
grep -q "\(jsr\|jmp\)  *_ser_now" "$A/frames.s" && ! grep -q "_ser_frames" "$A/frames.s" || fail "a C read of ser_frames is not ser_now() (V635)"
D=$(grep -rln --include='*.c' --include='*.h' 'extern[^;]*\bser_frames\b' apps sdk tests | grep -v '^sdk/lib/vrser\.h$' || true)
[ -z "$D" ] || fail "ser_frames declared outside vrser.h (read in two halves there): $D"
ok "a C read of ser_frames is ser_now() (vrser.h; no other declaration of it in apps, sdk, tests)"
# (V636) the old key of vrhttp's and Web's kept connection: these two hosts were one
$PY - <<-'EOF' || fail "the old hash"
	def h(s, port):
	    v = 0
	    for c in s.encode():
	        v = ((v << 1) ^ c) & 0xFFFF
	    return v ^ (port & 0xFFFF)
	a, b = 'raw.githubusercontent.com', 'objects.githubusercontent.com'
	assert h(a, 8080) == h(b, 8080), 'no collision'
	print('ok    the old 16-bit host hash: %s and %s the same (%04X): the http session tells them apart' % (a, b, h(a, 8080)))
EOF
review() {
	local name=$1 secs=$2 zopts=$3
	local R=$OUT/$name
	rm -rf "$R"
	mkdir -p "$R/srv"
	$PY tests/net_review_servers.py "$R/srv" > "$R/srv/servers.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$R/srv/ready" ] && break; sleep 0.1; done
	[ -f "$R/srv/ready" ] || fail "$name: the review servers do not start"
	read -r EPORT HPORT CPORT < "$R/srv/ready"
	cp "$A/NetReview.cvt" "$R/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$R/"
	echo "${name%%[0-9]*} $EPORT $HPORT $CPORT 576" > "$R/NET.TST"
	MODEM=real ZIMREAL="$zopts" zim_uart "$R" "modem:baud=57600,log=$TOP/$R/modem.log"
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT "$secs" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		-sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "$UART" > console.txt 2>&1) || true
	zim_end
	servers_end
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	grep -q "^NET END$" "$R/log.txt" || { grep "^NET" "$R/log.txt" | tail -12; fail "$name: the review application failed"; }
}
# the modem's log: its commands, its events
rcheck() {
	$PY - "$OUT/$1" "$2" <<-'EOF' || fail "$1"
	import os, re, sys
	r, what = sys.argv[1], sys.argv[2]
	log = open(os.path.join(r, 'log.txt'), encoding='latin-1').read().split('\n')
	net = {}
	for l in log:
	    m = re.match(r'^(NET [A-Z+ ]+?) (-?\d+)$', l)
	    if m:
	        net.setdefault(m.group(1), int(m.group(2)))
	ml = open(os.path.join(r, 'modem.log'), encoding='latin-1').read().split('\n')
	cmds = [m.group(1) for m in (re.match(r'^@\d+ (.*)$', l) for l in ml) if m]
	def need(c, msg):
	    if not c:
	        sys.exit('FAIL  %s: %s' % (os.path.basename(r), msg))
	# (V633) the profile's ATH and net_stop's: bare, every channel
	i = cmds.index('ATE0V1X1Q0&M&D')
	need(cmds[i - 1] == 'ATH', 'the profile: ATH before ATE0 (%s)' % cmds[max(0, i - 2):i + 1])
	need(cmds[-1] == 'ATH', 'net_stop: bare ATH last (%s)' % cmds[-3:])
	need('ATH0' not in cmds, 'ATH0 sent')
	if what.startswith('ids'):
	    first = int(what[3:])
	    want = [first, first + 1, first + 2]
	    got = [net.get('NET ID A'), net.get('NET ID B'), net.get('NET ID C')]
	    need(got == want, 'the ids %s, want %s' % (got, want))
	    for k in want:
	        need('CONNECT %d 127.0.0.1:' % k in '\n'.join(ml), 'CONNECT %d' % k)
	        need('HANGUP %d' % k in ml, 'ATH%d' % k)
	    need(net.get('NET ORPHANS') == 0, 'orphans')
	    print('ok    ids %d, %d, %d: 600 bytes echoed on each (two at once), each hung up with ATH<id>, its socket freed '
	          '(%d, %d frames)' % (want[0], want[1], want[2], net['NET FREED AB FRAMES'], net['NET FREED C FRAMES']))
	elif what == 'errs':
	    d, b = net['NET CLOSEERR ID'], net['NET ATTERR ID']
	    need('ATTCLOSE %d 55' % d in ml, 'the 55 bytes\' ATT closed')
	    need('HANGUP %d' % d in ml, 'the closed socket\'s ATH%d (V634)' % d)
	    k = ml.index('ATTCLOSE %d 77' % b)
	    after = cmds[cmds.index('ath'):] if 'ath' in cmds else []
	    need(after, 'the payload\'s ath run by the modem (the model)')
	    need('RESET ATZ' in ml[k:] and 'RESET AT&F' in ml[k:], 'the payload\'s atz, at&f run by the modem')
	    j = after.index('ATE0V1X1Q0&M&D') if 'ATE0V1X1Q0&M&D' in after else -1
	    need(j > 0 and after[j + 1:j + 3] == ['ATS40=254S45=0S0=0', 'ATF3'], 'the profile again after the payload (V631): %s' % after[:8])
	    need('ATH' not in after[:j], 'no bare ATH of the X16\'s in the recovery')
	    need(net.get('NET ATTERR FAILED') == -1, 'the socket NET_ERR: %s' % net.get('NET ATTERR FAILED'))
	    print('ok    a socket closed with its data out, its ATT answered ERROR: freed (%d frames), ATH%d sent (V634)' %
	          (net['NET CLOSEERR FREED FRAMES'], d))
	    print('ok    ERROR to ATT77 (ath, atz, at&f in it, run by the modem): the socket NET_ERR, a CR, the answers let go by, '
	          'AT, the profile again; the modem usable after %d frames: a new connection echoes "after"' % net['NET ATTERR RECOVERED FRAMES'])
	elif what == 'cut':
	    need(any(l.startswith('CUT ') for l in ml), 'no packet cut')
	    need(net.get('NET CUT FAILED') == -11, 'the cut socket: %s' % net.get('NET CUT FAILED'))
	    print('ok    a packet stopped half way for 4 s, its rest a NO CARRIER and a good packet for the other connection: '
	          'the first NET_EIO, the rest swallowed (V632), the other open, nothing forged in it, its echo exact')
	elif what == 'resend':
	    dmg = [l for l in ml if l.startswith('DAMAGE ')]
	    rs = [l for l in ml if l.startswith('RESEND ')]
	    need(any(l.startswith('CUT ') for l in ml), 'no packet cut')
	    need(len(dmg) >= 1, "no packet damaged (at 12%: some 0.2% of runs; V1074)")
	    need(len(rs) >= len(dmg) + 1 and net.get('NET RESENDS', 0) >= len(dmg) + 1,
	         '%d damaged and one cut, %d asked again (%s)' % (len(dmg), len(rs), net.get('NET RESENDS')))
	    need(net.get('NET RESEND OK') == 12000, 'the echo: %s' % net.get('NET RESEND OK'))
	    need('ATF3S45=4' in cmds and 'ATF3' not in cmds, 'the profile: packets numbered (ATF3S45=4 after ATS45=0, V1070)')
	    need(any(c.startswith('ATL') for c in cmds), 'no ATL')
	    print('ok    net_resend_on: packets numbered (ATS45=4); one stopped half way for 4 s (past vrnet\'s 3 s) and %d '
	          'damaged on the line (%d a byte changed, %d a byte lost) in 12,017 bytes echoed: each asked again with '
	          'ATL<id> (%d in all), the echoes exact, the socket never failed' % (
	              len(dmg), sum('corrupt' in l for l in dmg), sum('lose' in l for l in dmg), net['NET RESENDS']))
	elif what in ('tls', 'tlsstock'):
	    v11 = what == 'tls'
	    log_t = '\n'.join(log)
	    vt = [c for c in cmds if c.upper().startswith('AT+VTLS')]
	    dials = [c for c in cmds if c.startswith('ATC"') or c.startswith('ATCS"')]
	    # every AT+VTLS=NEXT0: the very next command the TLS dial (or, the last, its NEXT1)
	    nx = [k for k, c in enumerate(cmds) if c == 'AT+VTLS=NEXT0']
	    plain = [k for k, c in enumerate(cmds) if c.startswith('ATC"mail.example') or c.startswith('ATC"badmail.example')]
	    need(plain and all(cmds[k - 1] != 'AT+VTLS=NEXT0' for k in plain), 'a plain dial after a NEXT0: %s' % [cmds[k - 1] for k in plain])
	    sts = [c for c in cmds if c.startswith('AT+VTLS=STARTTLS,')]
	    need(len(sts) == 2, 'two AT+VTLS=STARTTLS,<id>: %s' % sts)
	    if v11:
	        need(net.get('NET TLS BAD ERR') == -23 and 'NET TLS TEXT certificate not trusted' in log_t,
	             'the refused certificate: %s' % net.get('NET TLS BAD ERR'))
	        need('VTLS bad.example fail 3' in ml, 'the modem\'s check of bad.example')
	        need(len(nx) == 3, 'three NEXT0 (two dials, the abandoned socket): %d' % len(nx))
	        need(cmds[nx[0] + 1].startswith('ATCS"bad.example:') and cmds[nx[1] + 1].startswith('ATCS"bad.example:'),
	             'the dial right after each NEXT0: %s' % [cmds[k + 1] for k in nx])
	        need(cmds[nx[2] + 1] == 'AT+VTLS=NEXT1', 'the abandoned socket\'s NEXT1: %s' % cmds[nx[2]:nx[2] + 3])
	        need(sum(1 for l in ml if l == 'VTLS bad.example unchecked') == 2, 'two connections unchecked')
	        need(not any(c.startswith('ATCS') for c in cmds[nx[2]:]), 'an ATCS after the NEXT1')
	        need(net.get('NET NOCHECK OK') == 300 and net.get('NET NOCHECK AGAIN OK') == 300, 'the unchecked connections\' echoes')
	        need(any(l.startswith('STARTTLS ') and 'fail' not in l for l in ml), 'STARTTLS made')
	        need(net.get('NET STARTTLS ECHO OK') == 200, 'the echo after STARTTLS: %s' % net.get('NET STARTTLS ECHO OK'))
	        need(any(l.startswith('STARTTLS ') and l.endswith('fail 5') for l in ml), 'STARTTLS refused by the modem')
	        need(net.get('NET STARTTLS BAD ERR') == -25 and 'NET TLS TEXT certificate expired' in log_t,
	             'STARTTLS refused: %s' % net.get('NET STARTTLS BAD ERR'))
	        print('ok    (Veranda Zimodem 1.1) "TLS ERROR 3 certificate not trusted" before NO ANSWER: the socket NET_ETLS - 3, '
	              '"certificate not trusted"; net_nocheck_on: AT+VTLS=NEXT0 answered, then at once the ATCS, twice, both unchecked, '
	              'echoed; none before a plain ATC')
	        print('ok    net_starttls: ATC<id> (if needed), AT+VTLS=STARTTLS,<id>, NET_DIAL then NET_OPEN after %d frames, the echo '
	              'on; refused (certificate expired): NET_ETLS - 5; a TLS socket closed after its NEXT0: AT+VTLS=NEXT1, no ATCS' %
	              net.get('NET STARTTLS OPEN FRAMES', 0))
	    else:
	        need('NET TLS BAD OPEN' in log, 'the stock firmware: bad.example connects')
	        need(len(nx) == 1 and cmds[nx[0] + 1].startswith('ATCS"bad.example:'), 'one NEXT0, then the dial: %s' % vt)
	        need(len(vt) == 3, 'after its ERROR no AT+VTLS but the two STARTTLS: %s' % vt)
	        need(net.get('NET STARTTLS ERR') == -1 and net.get('NET STARTTLS BAD ERR') == -1, 'STARTTLS: NET_ERR')
	        need(sum(1 for c in dials if c.startswith('ATCS')) == 4, 'four ATCS: %s' % dials)
	        print('ok    (stock firmware) no check: bad.example connects; NEXT0 answered ERROR, the dial after it all the same, '
	              'no AT+VTLS after it; STARTTLS ERROR: NET_ERR')
	elif what == 'http':
	    h1 = open(os.path.join(r, 'srv', 'http1.log')).read().split()
	    h2 = open(os.path.join(r, 'srv', 'http2.log')).read().split()
	    need(h1 == ['/one', '/three'] and h2 == ['/two'], 'the servers got %s and %s' % (h1, h2))
	    cf = net.get('NET CLOSER FRAMES', 9999)
	    need(cf < 300, 'H_ECONN after %d frames (V637: at once wanted, not 30 s)' % cf)
	    print('ok    keep-alive: raw. and objects.githubusercontent.com each answered by its own server (V636); a 300-byte '
	          'path to a server that closes at once: H_ECONN after %d frames (V637)' % cf)
	print('ok    the profile\'s ATH and net_stop\'s: bare (every channel, V633)')
	EOF
}
review ids254 150 "--first-id 254"
rcheck ids254 ids254
review ids1000 150 "--first-id 1000"
rcheck ids1000 ids1000
review errs 180 "--attclose 55,77"
rcheck errs errs
review cut 150 "--cutmark PADDING --cutstall 4000"
rcheck cut cut
# (http: no latency, so the closer's close is there with its CONNECT: the first step a pull, its NO
# CARRIER with the request half written; before V637 that waited 30 s)
# (V677) a damaged or cut packet asked again (net_resend_on, vrresend.s)
review resend 240 "--cutmark PADDING --cutstall 4000 --corrupt 0.06 --lose 0.06"
rcheck resend resend
review http 150 "--net 0 --jitter 0 --hosts raw.githubusercontent.com=127.0.0.1,objects.githubusercontent.com=127.0.0.2"
rcheck http http
# (V890) Veranda Zimodem 1.1's certificate check, and the stock firmware
TH="--hosts bad.example=127.0.0.1,mail.example=127.0.0.1,badmail.example=127.0.0.1"
review tls 200 "$TH --vtls 1.1 --tlsfail bad.example=3,badmail.example=5"
rcheck tls tls
review tlsstock 200 "$TH --tlsfail bad.example=3,badmail.example=5"
rcheck tlsstock tlsstock

echo "screenshot: $OUT/net.png (the main session's end)"
echo "GATE net: PASS"
