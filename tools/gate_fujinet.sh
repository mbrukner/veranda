#!/bin/bash
# Gate fujinet (DECISIONS V1000-V1019): Veranda Games Lobby, Five Card Stud
# and Fujitzee (apps/fujinet) under ROM R49, through vrnet and the
# emulator's Zimodem back-end (-uart 9FE0 modem), against the FujiNet
# lobby and the two game servers played on localhost by tests/fujinet_fake.py
# (a stand-in written from the protocol: docs/FUJINET.md). Never the
# public servers: no network.
#
#   tools/gate_fujinet.sh        (OUT=... where the results go, default build/gate/fujinet)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" (default
# ~/Projects/x16-emulator-modem/build/x16emu); R49: the ROM. Without that
# emulator (tools/ci/gates.sh), the parts that can run: 1 and 2.
#
# 1. the kernel and the SDK; the three built against it (banked overlays:
#    the classes, the tiles) and their test builds; the room in main RAM
#    and in each overlay
# 2. host: the stand-in's answers byte for byte against the layouts the
#    clients read (tests/check_fujinet.py host); the art and the icons
# 3. the sessions (each a card with the three test builds in
#    /VERANDA/APPS/Games and GAMES.CFG pointing at the stand-in):
#      stud    the lobby (no "x16" there: "atari" asked), Five Card Stud's
#              first table (2 bots) joined: the Five Card Stud test build
#              started by the lobby plays 2 hands to their end, leaves the
#              table, quits (lobby.png, table.png, stud1.png, stud2.png,
#              studt.png)
#      tzee    the lobby, Fujitzee's first table (2 bots) joined: a whole
#              game of 13 rounds played, left (tzee0.png, tzee1.png,
#              tzee2.png)
#      barrage (V1240) the lobby, FujiBarrage's first room joined (its
#              stand-in tests/barrage_fake.py, raw TCP): the FujiBarrage
#              test build started by the lobby plays two rounds with bots,
#              a purchase in each shop, its own shots, then leaves
#              (bar-rooms.png is not made: the lobby gives the room;
#              bar-shop.png, bar-field.png, bar-shot.png, bar-over.png)
#      x16     the stand-in lists "x16": the lobby asks for it and gets it
#      down    the lobby with no lobby server: the error said, its retries
#              slowed (err.png)
#      nogame  Five Card Stud with no game server: the error said (studerr.png)
#      synack  (V1260-V1279) the lobby, Syn-Ack Wire's first region joined
#              (TCP://127.0.0.1:<port>/, tests/synack_fake.py --demo): the
#              Syn-Ack Wire test build started by the lobby hosts a table of
#              3 (two bots), plays a game to its end (a tied hivejack: K and
#              D; a founding: F; buys; the null-route called), leaves (Q)
#              (sw1-sw5.png, swt.png)
#      swalone Syn-Ack Wire started alone (GAMES.CFG synack=), the region
#              clicked, a game of 4 (three bots) to its end
#      swerr   Syn-Ack Wire with no server at its port: the error said, the
#              retry 2 s later (swerr.png)
#      holdem, bj, fk, fkerr  Texas Hold'em, Blackjack and Fujirkle (V1200-V1219:
#              tools/gate_fujinet_x.sh, against tests/fujinet_fake_x.py)
#      sea     (V1220) the lobby, Sea Battle's "AI - 1 on 1" joined: the
#              five ships placed (four by clicks, one turned; one by the
#              arrow keys), a whole game
#              against the bot, left (sea0.png, sea1.png, sea2.png)
#      sea4    (V1220) Sea Battle alone: its tables, "AI - 3 Bots": four
#              seas, 4 shots of ours, left (sea3.png)
#    after each, tests/check_fujinet.py session: the requests (bin=1, the
#    player's name, the table, a poll at most every 1.5 s, /leave on
#    leaving), the hands' or the game's end; tests/check_synack.py for
#    Syn-Ack Wire's (its frames, the stand-in's notes)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/fujinet}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
SHOTS=${SHOTS:-}                # (a folder the screenshots are copied to as well)
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }
SRVPID=
SWPID=
RSRV=
RPORT=
trap 'rc=$?; [ -n "$SRVPID" ] && kill "$SRVPID" 2>/dev/null; [ -n "$SWPID" ] && kill "$SWPID" 2>/dev/null; [ -n "$RSRV" ] && kill "$RSRV" 2>/dev/null; exit $rc' EXIT     # (a failed session: its stand-in stopped too)

HOSTONLY=
[ -f "$ROM" ] || HOSTONLY="no ROM at $ROM: no session"
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || HOSTONLY="$EMU_NET has no -uart modem back-end (the emulator's modem branch): no session"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# 1. the programs and their test builds
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/fujinet all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/fujinet does not build"; }
make -s -C apps/fujinet test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/fujinet's test builds"; }
$PY - "$A/rel" "$A/test" <<'EOF' || fail "the sizes"
import re, sys
TOP = 0x8800 - 0x400                    # (the C stack, 1 KB below $8800)
bad = 0
for d, kind in ((sys.argv[1], 'release'), (sys.argv[2], 'test')):
    out = []
    for p, n in (('lobby', 2), ('stud', 3), ('tzee', 3), ('synack', 3), ('sea', 3), ('barrage', 4)):
        m = open('%s/%s.map' % (d, p)).read()
        seg = {g[0]: int(g[1], 16) for g in re.findall(r'^(\w+)\s+[0-9A-F]{6}\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M)}
        end = max(int(g[1], 16) for g in re.findall(r'^(CODE|RODATA|DATA|BSS)\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M))
        o = [sum(seg.get(s % i, 0) for s in ('OVERLAY%d', 'OVL%dRO', 'OVL%dDATA', 'OVL%dBSS')) for i in range(1, n + 1)]
        out.append('%s: main RAM to $%04X (%d free), overlays %s' % (p, end, TOP - end - 1, ' '.join('%d' % (8192 - x) for x in o)))
        if end >= TOP or max(o) > 8192:
            bad = 1
    print('ok    the sizes (%s; the overlays\' bytes spare): %s' % (kind, '; '.join(out)))
sys.exit('FAIL  out of room' if bad else 0)
EOF
for p in Lobby:VGamesLobby:green Stud:VFiveStud:red Fujitzee:VFujitzee:yellow SynAck:VSynAckWire:cyan SeaBattle:VSeaBattle:sky2 FujiBarrage:VFujiBarrage:orange; do
	f=${p%%:*}; r=${p#*:}; c=${r%%:*}; t=${r#*:}
	$PY "$SDK/tools/vpack.py" --list "$A/rel/$f.cvt" > "$A/$f.list" || fail "vpack --list $f.cvt"
	grep -q "^class *$c *V1.0" "$A/$f.list" && grep -q "^tile *$t" "$A/$f.list" || { cat "$A/$f.list"; fail "$f.cvt: its class or its tile"; }
done
ok "the programs build against the installed SDK (classes VGamesLobby, VFiveStud, VFujitzee, VSynAckWire, VSeaBattle, VFujiBarrage; green, red, yellow, cyan, sky and orange tiles; banked overlays) and their test builds"
. tools/gate_fujinet_x.sh               # (V1200-V1219: Texas Hold'em, Blackjack, Fujirkle)
fjx_builds

# 2. host
$PY apps/fujinet/common/mkart.py apps/fujinet/common/art.txt "$OUT/art.c" || fail "common/art.txt"
$PY apps/fujinet/synack/mkart.py apps/fujinet/synack/art.txt "$OUT/sart.c" || fail "synack/art.txt"
$PY apps/fujinet/common/mkart.py all apps/fujinet/sea/art.txt "$OUT/sea.c" sea_ || fail "sea/art.txt"
for p in lobby stud tzee synack sea barrage; do
	$PY tools/mkicons3.py check "apps/fujinet/$p/icon.txt" > "$OUT/icon-$p.log" 2>&1 || { cat "$OUT/icon-$p.log"; fail "apps/fujinet/$p/icon.txt"; }
done
ok "the art (common/art.txt) and the icons"
$PY tests/check_fujinet.py host "$OUT/host" || fail "host: the stand-in's answers"
$PY tests/check_synack.py host "$OUT/swhost" || fail "host: Syn-Ack Wire's stand-in"
fjx_host
# (V1240) FujiBarrage: its stand-in played by a client written from the protocol
$PY tests/check_barrage.py host "$OUT/barrage-host" || fail "host: FujiBarrage's stand-in"

if [ -n "$HOSTONLY" ]; then
	echo "      ($HOSTONLY)"
	echo "GATE fujinet: PASS (the builds and the host checks only: $HOSTONLY)"
	exit 0
fi

# the stand-in: $1 its folder, the rest its options; sets LPORT SPORT FPORT
server() {
	local d=$1
	shift
	mkdir -p "$d"
	rm -f "$d/ready"
	$PY tests/fujinet_fake.py "$d" "$@" > "$d/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$d/ready" ] && break; sleep 0.1; done
	[ -f "$d/ready" ] || fail "the stand-in does not start"
	read -r LPORT SPORT FPORT < "$d/ready"
	read -r BPORT < "$d/port.seabattle"         # (V1220: Sea Battle's)
}
# (V1260) Syn-Ack Wire's stand-in: $1 its folder, the rest its options; sets SWPORT
swserver() {
	local d=$1
	shift
	mkdir -p "$d"
	rm -f "$d/ready"
	$PY tests/synack_fake.py "$d" "$@" > "$d/server.log" 2>&1 &
	SWPID=$!
	for _ in $(seq 50); do [ -f "$d/ready" ] && break; sleep 0.1; done
	[ -f "$d/ready" ] || fail "Syn-Ack Wire's stand-in does not start"
	read -r SWPORT < "$d/ready"
}
swserver_end() {
	kill "$SWPID" 2>/dev/null || true
	wait "$SWPID" 2>/dev/null || true
	SWPID=
}
server_end() {
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
	SRVPID=
}
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"

# a session: $1 its folder, $2 the program started (Lobby, Stud, Fujitzee),
# $3 the session line (into LOBBY.TST, STUD.TST, TZEE.TST and SYNACK.TST),
# $4 the seconds allowed, $5 lobby port, $6 stud port, $7 fujitzee port,
# $8 (V1260) Syn-Ack Wire's stand-in's port for GAMES.CFG's synack= (or none)
run() {
	local dir=$1 prog=$2 tst=$3 secs=$4
	local G=$dir/VERANDA/APPS/Games
	mkdir -p "$dir/VERANDA/.SYSTEM" "$G"
	cp "$A/test/$prog.cvt" "$dir/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$dir/"
	cp "$A/SHELL.cvt" "$dir/VERANDA/"
	cp "$A/test/Lobby.cvt" "$G/Veranda Games Lobby.cvt"
	cp "$A/test/Stud.cvt" "$G/Five Card Stud.cvt"
	cp "$A/test/Fujitzee.cvt" "$G/Fujitzee.cvt"
	cp "$A/test/SynAck.cvt" "$G/Syn-Ack Wire.cvt"
	cp "$A/test/SeaBattle.cvt" "$G/Sea Battle.cvt"
	cp "$A/test/FujiBarrage.cvt" "$G/FujiBarrage.cvt"
	printf 'name=Vera\r\nlobby=http://127.0.0.1:%s/\r\nstud=http://127.0.0.1:%s/\r\nfujitzee=http://127.0.0.1:%s/\r\n' \
		"$5" "$6" "$7" > "$dir/VERANDA/.SYSTEM/GAMES.CFG"
	[ -n "$8" ] && printf 'synack=127.0.0.1:%s\r\n' "$8" >> "$dir/VERANDA/.SYSTEM/GAMES.CFG"
	printf 'seabattle=http://127.0.0.1:%s/\r\n' "$BPORT" >> "$dir/VERANDA/.SYSTEM/GAMES.CFG"
	[ -n "$RPORT" ] && printf 'barrage=tcp://127.0.0.1:%s/\r\n' "$RPORT" >> "$dir/VERANDA/.SYSTEM/GAMES.CFG"
	for f in LOBBY STUD TZEE SYNACK SEA; do echo "$tst" > "$dir/$f.TST"; done
	echo "${BTST:-run rounds:2 snap:1}" > "$dir/BARRAGE.TST"
	local t0=$(date +%s.%N)
	(cd "$dir" && SDL_VIDEODRIVER=dummy timeout -s INT "$secs" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "modem:baud=57600,log=$dir/modem.log" \
		> console.txt 2>&1) || true
	tr '\r' '\n' < "$dir/console.txt" > "$dir/log.txt"
	echo "      ($(basename "$dir"): $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	grep -a -q "^FJ END\|^BAR END" "$dir/log.txt" || { grep -a "^FJ\|^LOBBY\|^STUD\|^TZEE\|^SEA\|^SW\|^SAY\|^BOX" "$dir/log.txt" | tail -30; fail "$(basename "$dir"): the session did not end"; }
	! grep -a -q "^FJ STUCK\|^BAR STUCK\|^BAR FAIL" "$dir/log.txt" || { grep -a "^FJ\|^LOBBY\|^STUD\|^TZEE\|^SEA\|^SW\|^SAY" "$dir/log.txt" | tail -30; fail "$(basename "$dir"): stuck"; }
}
# the screens: RAW (snap) to PNG, named in lower case
shots() {
	local f n
	for f in "$1"/*.RAW; do
		[ -f "$f" ] || continue
		n=$(basename "$f" .RAW | tr 'A-Z' 'a-z')
		$PY tests/ftp_shot.py "$f" "$OUT/$n.png" || fail "the screen $f"
		[ -n "$SHOTS" ] && cp "$OUT/$n.png" "$SHOTS/fujinet-$n.png"
	done
	rm -f "$1"/*.RAW "$1/dump.bin"
}
chk() {
	$PY tests/check_fujinet.py session "$1" "$OUT/$1" || { grep -a "^FJ\|^LOBBY\|^STUD\|^TZEE\|^SEA\|^SAY" "$OUT/$1/log.txt" | tail -30; fail "$1"; }
}
[ -n "$SHOTS" ] && mkdir -p "$SHOTS"

# 3. the sessions
FAST="--bot-ms 300 --move-s 20 --end-s 2 --start-s 2"
echo "== stud: the lobby, a Five Card Stud table joined, 2 hands"
server "$OUT/stud/srv" $FAST
run "$OUT/stud" Lobby "run snap:1 table:0 hands:2 bet:1" 900 "$LPORT" "$SPORT" "$FPORT"
server_end
chk stud
shots "$OUT/stud"

echo "== tzee: the lobby, a Fujitzee table joined, a whole game"
server "$OUT/tzee/srv" $FAST
run "$OUT/tzee" Lobby "run key:3 table:0 games:1" 1500 "$LPORT" "$SPORT" "$FPORT"
server_end
chk tzee
shots "$OUT/tzee"

echo "== barrage: the lobby, a FujiBarrage room joined (raw TCP), two rounds with bots"
mkdir -p "$OUT/barrage/srv"
rm -f "$OUT/barrage/srv/ready"
$PY tests/barrage_fake.py "$OUT/barrage/srv" --bot-ms 300 --shop-s 20 --aim-s 30 --end-s 2 > "$OUT/barrage/srv/out.txt" 2>&1 &
RSRV=$!
for _ in $(seq 50); do [ -f "$OUT/barrage/srv/ready" ] && break; sleep 0.1; done
[ -f "$OUT/barrage/srv/ready" ] || { kill $RSRV; fail "FujiBarrage's stand-in does not start"; }
RPORT=$(cat "$OUT/barrage/srv/ready")
server "$OUT/barrage/fsrv" $FAST --barrage "$RPORT"
run "$OUT/barrage" Lobby "run key:19 table:0" 900 "$LPORT" "$SPORT" "$FPORT"
server_end
kill $RSRV 2>/dev/null || true
wait $RSRV 2>/dev/null || true
RSRV=
RPORT=
$PY tests/check_barrage.py session "$OUT/barrage" || { grep -a "^BAR\|^LOBBY" "$OUT/barrage/log.txt" | tail -30; fail "barrage"; }
for f in "$OUT/barrage"/*.RAW; do
	[ -f "$f" ] || continue
	n=bar-$(basename "$f" .RAW | tr 'A-Z' 'a-z')
	$PY tests/check_barrage.py png "$f" "$OUT/$n.png" || fail "the screen $f"
	[ -n "$SHOTS" ] && cp "$OUT/$n.png" "$SHOTS/fujinet-$n.png"
done
rm -f "$OUT/barrage"/*.RAW "$OUT/barrage/dump.bin"

echo "== x16: the lobby lists the X16"
server "$OUT/x16/srv" $FAST --x16
run "$OUT/x16" Lobby "run quit:1" 300 "$LPORT" "$SPORT" "$FPORT"
server_end
chk x16
rm -f "$OUT/x16"/*.RAW "$OUT/x16/dump.bin"

echo "== down: no lobby server"
server "$OUT/down/srv" $FAST --down lobby
run "$OUT/down" Lobby "run err:1" 300 "$LPORT" "$SPORT" "$FPORT"
server_end
chk down
shots "$OUT/down"

echo "== nogame: no Five Card Stud server"
server "$OUT/nogame/srv" $FAST --down stud
run "$OUT/nogame" Stud "run err:1" 300 "$LPORT" "$SPORT" "$FPORT"
server_end
chk nogame
[ -f "$OUT/nogame/ERR.RAW" ] && mv "$OUT/nogame/ERR.RAW" "$OUT/nogame/STUDERR.RAW"
shots "$OUT/nogame"

# (V1260-V1279) Syn-Ack Wire
swchk() {
	$PY tests/check_synack.py session "$1" "$OUT/$1" || { grep -a "^FJ\|^LOBBY\|^SW\|^SAY" "$OUT/$1/log.txt" | tail -30; fail "$1"; }
}
echo "== synack: the lobby, a Syn-Ack Wire region joined, a game to its end"
swserver "$OUT/synack/srv" --demo --bot-ms 200 --clock 30 --keepalive 2 --end-size 7 --bot-end 12
server "$OUT/synack/lsrv" $FAST --synack "$SWPORT"
run "$OUT/synack" Lobby "run key:11 table:0 seats:3 games:1 end:3" 900 "$LPORT" "$SPORT" "$FPORT"
server_end
swserver_end
cp "$OUT/synack/lsrv/requests.log" "$OUT/synack/requests.log"
swchk synack
shots "$OUT/synack"

echo "== swalone: Syn-Ack Wire started alone, a game of 4 to its end"
swserver "$OUT/swalone/srv" --bot-ms 150 --clock 30 --keepalive 2 --end-size 6 --bot-end 8 --seed 1979
run "$OUT/swalone" SynAck "run seats:4 games:1 end:4" 900 1 1 1 "$SWPORT"
swserver_end
swchk swalone
rm -f "$OUT/swalone"/*.RAW "$OUT/swalone/dump.bin"

echo "== swerr: Syn-Ack Wire with no server"
swserver "$OUT/swerr/srv"
P0=$SWPORT
swserver_end                            # (the port closed again: refused)
run "$OUT/swerr" SynAck "run err:1" 300 1 1 1 "$P0"
swchk swerr
[ -f "$OUT/swerr/ERR.RAW" ] && mv "$OUT/swerr/ERR.RAW" "$OUT/swerr/SWERR.RAW"
shots "$OUT/swerr"
fjx_sessions

echo "== sea: the lobby, a Sea Battle table joined, the ships placed, a whole game (V1220)"
server "$OUT/sea/srv" $FAST
run "$OUT/sea" Lobby "run key:5 table:0 games:1" 1500 "$LPORT" "$SPORT" "$FPORT"
server_end
chk sea
shots "$OUT/sea"

echo "== sea4: Sea Battle alone, the 3 bots' table, four seas (V1220)"
server "$OUT/sea4/srv" $FAST
run "$OUT/sea4" SeaBattle "run table:2 turns:4" 900 "$LPORT" "$SPORT" "$FPORT"
server_end
chk sea4
rm -f "$OUT/sea4/SEA0.RAW" "$OUT/sea4/SEA1.RAW" "$OUT/sea4/SEAT.RAW"
shots "$OUT/sea4"

echo "screenshots: $(ls "$OUT"/*.png 2>/dev/null | tr '\n' ' ')"
echo "GATE fujinet: PASS"
