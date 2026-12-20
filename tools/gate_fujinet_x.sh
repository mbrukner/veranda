# Gate fujinet's part for Texas Hold'em, Blackjack and Fujirkle (DECISIONS
# V1200-V1219): sourced by tools/gate_fujinet.sh (its variables and its
# functions: ok, fail, shots, $A, $SDK, $OUT, $PY, $EMU_NET, $ROM), which
# calls the three steps below where its own are. Against
# tests/fujinet_fake_x.py, the stand-in for the three game servers
# (written from the protocol: docs/FUJINET.md). Never the public servers.
#
#   fjx_builds    the three built (classes VHoldem, VBlackjack, VFujirkle;
#                 orange, purple and cyan tiles), the room in main RAM and
#                 in each overlay (release and test builds)
#   fjx_host      the icons; tests/check_fujinet_x.py host
#   fjx_sessions  each program started alone (no join file), the tables
#                 listed, "AI Room - 2 bots" clicked:
#                   holdem  2 hands of Texas Hold'em to their end, never a
#                           fold, a bet among the moves; left (holdem1.png,
#                           holdem2.png, holdemt.png)
#                   bj      2 hands of Blackjack (a bet, hit or stand); left
#                           (bj1.png, bj2.png, bjt.png)
#                   fk      a whole game of Fujirkle (to 1500 in the
#                           stand-in): ready, every turn's dice picked by
#                           clicks, thrown or banked; left (fk0.png, fk1.png,
#                           fk2.png, fkt.png)
#                   fkerr   Fujirkle with no game server: the error said
#                 after each, tests/check_fujinet_x.py session

fjx_builds() {
	$PY - "$A/rel" "$A/test" <<'EOF' || fail "the sizes (Texas Hold'em, Blackjack, Fujirkle)"
import re, sys
TOP = 0x8800 - 0x400                    # (the C stack, 1 KB below $8800)
bad = 0
for d, kind in ((sys.argv[1], 'release'), (sys.argv[2], 'test')):
    out = []
    for p in ('holdem', 'bj', 'fk'):
        m = open('%s/%s.map' % (d, p)).read()
        seg = {g[0]: int(g[1], 16) for g in re.findall(r'^(\w+)\s+[0-9A-F]{6}\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M)}
        end = max(int(g[1], 16) for g in re.findall(r'^(CODE|RODATA|DATA|BSS)\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M))
        o = [sum(seg.get(s % i, 0) for s in ('OVERLAY%d', 'OVL%dRO', 'OVL%dDATA', 'OVL%dBSS')) for i in (1, 2, 3)]
        out.append('%s: main RAM to $%04X (%d free), overlays %s' % (p, end, TOP - end - 1, ' '.join('%d' % (8192 - x) for x in o)))
        if end >= TOP or max(o) > 8192:
            bad = 1
    print('ok    the sizes (%s; the overlays\' bytes spare): %s' % (kind, '; '.join(out)))
sys.exit('FAIL  out of room' if bad else 0)
EOF
	local p f c t
	for p in Holdem:VHoldem:orange Blackjack:VBlackjack:purple Fujirkle:VFujirkle:cyan; do
		f=${p%%:*}; t=${p#*:}; c=${t%%:*}; t=${t#*:}
		$PY "$SDK/tools/vpack.py" --list "$A/rel/$f.cvt" > "$A/$f.list" || fail "vpack --list $f.cvt"
		grep -q "^class *$c *V1.0" "$A/$f.list" && grep -q "^tile *$t" "$A/$f.list" || { cat "$A/$f.list"; fail "$f.cvt: its class or its tile"; }
	done
	ok "Texas Hold'em, Blackjack and Fujirkle build (classes VHoldem, VBlackjack, VFujirkle; orange, purple and cyan tiles; banked overlays) and their test builds"
}

fjx_host() {
	local p
	for p in holdem bj fk; do
		$PY tools/mkicons3.py check "apps/fujinet/$p/icon.txt" "apps/fujinet/$p/small.txt" > "$OUT/icon-$p.log" 2>&1 || { cat "$OUT/icon-$p.log"; fail "apps/fujinet/$p's icons"; }
	done
	ok "the icons of Texas Hold'em, Blackjack and Fujirkle"
	$PY tests/check_fujinet_x.py host "$OUT/hostx" || fail "host: the stand-in for Texas Hold'em, Blackjack and Fujirkle"
}

# the stand-in: $1 its folder, the rest its options; sets XH XB XK (its ports)
fjx_server() {
	local d=$1
	shift
	mkdir -p "$d"
	rm -f "$d/ready"
	$PY tests/fujinet_fake_x.py "$d" "$@" > "$d/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$d/ready" ] && break; sleep 0.1; done
	[ -f "$d/ready" ] || fail "the stand-in (fujinet_fake_x.py) does not start"
	read -r XH XB XK < "$d/ready"
}

# a session: $1 its folder, $2 the program started (Holdem, Blackjack,
# Fujirkle), $3 its session file's name, $4 the session line, $5 the
# seconds allowed
fjx_run() {
	local dir=$1 prog=$2 tst=$3 line=$4 secs=$5
	local G=$dir/VERANDA/APPS/Games
	mkdir -p "$dir/VERANDA/.SYSTEM" "$G"
	cp "$A/test/$prog.cvt" "$dir/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$dir/"
	cp "$A/SHELL.cvt" "$dir/VERANDA/"
	cp "$A/test/Holdem.cvt" "$G/Texas Holdem.cvt"
	cp "$A/test/Blackjack.cvt" "$G/Blackjack.cvt"
	cp "$A/test/Fujirkle.cvt" "$G/Fujirkle.cvt"
	printf 'name=Vera\r\nholdem=http://127.0.0.1:%s/\r\nblackjack=http://127.0.0.1:%s/\r\nfujirkle=http://127.0.0.1:%s/\r\n' \
		"$XH" "$XB" "$XK" > "$dir/VERANDA/.SYSTEM/GAMES.CFG"
	echo "$line" > "$dir/$tst.TST"
	local t0=$(date +%s.%N)
	(cd "$dir" && SDL_VIDEODRIVER=dummy timeout -s INT "$secs" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "modem:baud=57600,log=$dir/modem.log" \
		> console.txt 2>&1) || true
	tr '\r' '\n' < "$dir/console.txt" > "$dir/log.txt"
	echo "      ($(basename "$dir"): $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	grep -a -q "^FJ END" "$dir/log.txt" || { grep -a "^FJ\|^HOLDEM\|^BJ\|^FK\|^SAY\|^BOX" "$dir/log.txt" | tail -30; fail "$(basename "$dir"): the session did not end"; }
	! grep -a -q "^FJ STUCK" "$dir/log.txt" || { grep -a "^FJ\|^HOLDEM\|^BJ\|^FK\|^SAY" "$dir/log.txt" | tail -30; fail "$(basename "$dir"): stuck"; }
}

fjx_chk() {
	$PY tests/check_fujinet_x.py session "$1" "$OUT/$1" || { grep -a "^FJ\|^HOLDEM\|^BJ\|^FK\|^SAY" "$OUT/$1/log.txt" | tail -30; fail "$1"; }
}

fjx_sessions() {
	local FASTX="--bot-ms 300 --move-s 20 --end-s 2 --fk-target 1500"
	echo "== holdem: Texas Hold'em alone, a table picked, 2 hands"
	fjx_server "$OUT/holdem/srv" $FASTX
	fjx_run "$OUT/holdem" Holdem HOLDEM "run table:2 hands:2 save:1" 900
	server_end
	fjx_chk holdem
	shots "$OUT/holdem"

	echo "== bj: Blackjack alone, a table picked, 2 hands"
	fjx_server "$OUT/bj/srv" $FASTX
	fjx_run "$OUT/bj" Blackjack BJ "run table:2 hands:2" 900
	server_end
	fjx_chk bj
	shots "$OUT/bj"

	echo "== fk: Fujirkle alone, a table picked, a whole game"
	fjx_server "$OUT/fk/srv" $FASTX
	fjx_run "$OUT/fk" Fujirkle FK "run table:1 games:1" 1500
	server_end
	fjx_chk fk
	shots "$OUT/fk"

	echo "== fkerr: Fujirkle with no game server"
	fjx_server "$OUT/fkerr/srv" $FASTX --down fujirkle
	fjx_run "$OUT/fkerr" Fujirkle FK "run err:1" 300
	server_end
	fjx_chk fkerr
	[ -f "$OUT/fkerr/ERR.RAW" ] && mv "$OUT/fkerr/ERR.RAW" "$OUT/fkerr/FKERR.RAW"
	shots "$OUT/fkerr"
}
