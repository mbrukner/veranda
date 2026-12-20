#!/bin/bash
# The manual's pictures for the modem pages and File Share's PC side
# (the wiki, 1.1.0), made again:
#
#   tools/wiki_shots.sh [term] [share] [sharex16] [flash] [release]   (default: all)
#
#   term     Veranda Term's test build, its script back-end (TERM.TST
#            "page end", as gate term's page session) playing
#            tools/wikishots/zimodem-term-*.in: what the card answers to
#            AT+VPIC? ... AT+VMP3? (the answers as veranda-zimodem's
#            FLASHING.md gives them), as the X16 shows it
#            -> docs/manual/img/zimodem-term-12.png, zimodem-term-stock.png
#   share    the page the Wi-Fi card serves while Veranda File Share runs:
#            veranda-zimodem's host/vfile card (the firmware's own core
#            and page on the PC) with host/vfilex16.py (the X16's side on a
#            folder of made-up files), headless Chromium through a small
#            proxy that fills in the PIN as the page keeps it (the video's
#            way, tools/video5/browser5.py), framed with a home network's
#            address -> docs/manual/img/share-browser.png
#   sharex16 Veranda File Share itself, its test build in the emulator
#            (the modem branch's -uart tcp:) against host/vfile card built
#            with one change (the video's, tools/video5/net5.py): it tells
#            the X16 the address 192.168.1.23, port 80, as on a home
#            network, not this PC's 127.0.0.1 and a port; a short session
#            (tools/wikishots/share_x16.py) -> docs/manual/img/share.png
#   flash    tools/wikishots/flash-*.txt drawn as a terminal (what esptool
#            and parttable.py print; parttable.py's lines are its own run
#            on the release's merged image) -> docs/manual/img/flash-*.png
#   release  the firmware's GitHub release page (needs the internet): its
#            title and its Assets -> docs/manual/img/zimodem-release.png
#
# EMU, ROM: the emulator and ROM gate term uses; EMU_NET, R49: gate
# share's; VFILE_SRC: veranda-zimodem
# 1.2 (host/vfile.c); CHROME: Chromium. No server of anyone's is asked but
# GitHub's release page (release).
set -e
cd "$(dirname "$0")/.."
TOP=$(pwd)
OUT=${OUT:-build/wikishots}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
CHROME=${CHROME:-/usr/bin/chromium}
IMG=docs/manual/img
REL=https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2
FW=veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH
if [ -z "${VFILE_SRC:-}" ]; then
	for d in "$HOME/Projects/veranda-zimodem-wt/v12" "$HOME/Projects/veranda-zimodem"; do
		[ -f "$d/host/vfile.c" ] && { VFILE_SRC=$d; break; }
	done
fi
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
LIST=${*:-term share sharex16 flash release}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
fail() { echo "FAIL  $*"; exit 1; }
ok() { echo "ok    $*"; }
PIDS=
trap '[ -n "$PIDS" ] && kill $PIDS 2>/dev/null; true' EXIT

for part in $LIST; do case $part in
term)
	$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
	$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
	tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
	mkdir -p "$OUT/term"
	make -s -C apps/term test SDK="$OUT/sdk" OUT="$OUT/term" > "$OUT/term.log" 2>&1 || { cat "$OUT/term.log"; fail "Term's test build"; }
	for f in tools/wikishots/zimodem-term-*.in; do
		n=$(basename "$f" .in)
		R=$OUT/$n
		rm -rf "$R"
		mkdir -p "$R"
		cp "$OUT/term/Term.cvt" "$R/AUTOSTART.cvt"
		cp build/VERANDA.PRG build/VERANDA.SYS "$R/"
		cp "$f" "$R/TERM.IN"
		echo "page end 4 0" > "$R/TERM.TST"
		(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
			-warp -sound none -echo -dump V > console.txt 2>&1) || true
		[ -f "$R/dump.bin" ] || fail "$n: the session did not end"
		$PY tools/vram2png.py --color "$R/dump.bin" "$R/screen.png" >/dev/null 2>&1 || fail "$n: the screen"
		# (only the terminal's text: the window's top line and status line
		# say the script back-end's "page", "Dialling", "Script")
		$PY -c "
from PIL import Image, ImageOps
import sys
im = Image.open(sys.argv[1]).convert('RGB')
bg = im.getpixel((600, 300))
last = max(y for y in range(17, 455) if any(im.getpixel((x, y)) != bg for x in range(640)))
im = im.crop((0, 17, 640, min(455, last + 12)))
im = ImageOps.expand(ImageOps.expand(im, border=6, fill=bg), border=1, fill=(128, 128, 128))
im.quantize(min(256, len(im.getcolors(1 << 16)))).save(sys.argv[2], optimize=True)" "$R/screen.png" "$IMG/$n.png"
		ok "$IMG/$n.png"
	done ;;
share)
	[ -n "$VFILE_SRC" ] || fail "no veranda-zimodem with host/vfile.c (VFILE_SRC)"
	S=$OUT/share
	rm -rf "$S"
	mkdir -p "$S"
	make -s -C "$VFILE_SRC/host" OUT="$S" "$S/vfile" > "$S/build.log" 2>&1 || { cat "$S/build.log"; fail "host/vfile"; }
	# the X16's side, its listing's header as a card named VERANDA with
	# 7.4 GB free (vfilex16.py's own: "MODEL CARD", 1234 MB)
	sed 's/"MODEL CARD"      FAT32/"VERANDA"         FAT32/; s/(1234, .MB FREE\..)/(7412, "MB FREE.")/' \
		"$VFILE_SRC/host/vfilex16.py" > "$S/vfilex16.py"
	C=$S/card
	mkdir -p "$C/VERANDA/APPS" "$C/DOCUMENTS" "$C/MUSIC" "$C/PICTURES" "$C/GAMES"
	printf 'Dear Ola,\r\nthank you for the letter.\r\n' > "$C/DOCUMENTS/Letter to Ola.txt"
	for p in DOCUMENTS/Shopping.wri:5400 DOCUMENTS/Budget.vcl:23000 MUSIC/Harbour.zsm:81234 MUSIC/Sunday.mod:154000 \
		PICTURES/Garden.vpi:76800 PICTURES/Cat.jpg:40000 AUTOBOOT.X16:9000 VERANDA.PRG:30000 README.TXT:1200; do
		head -c "${p#*:}" /dev/zero > "$C/${p%%:*}"
	done
	find "$C" -exec touch -d "2026-12-18 19:42" {} +
	(cd "$S" && ./vfile card --portfile ports --log card.log > card.out 2>&1) &
	PIDS="$PIDS $!"
	for _ in $(seq 50); do [ -s "$S/ports" ] && break; sleep 0.1; done
	read -r CPORT HPORT < "$S/ports"
	$PY "$S/vfilex16.py" "$CPORT" "$C" --pin 482916 --seconds 120 > "$S/x16.log" 2>&1 &
	PIDS="$PIDS $!"
	for _ in $(seq 100); do grep -q "X16 READY" "$S/x16.log" && break; sleep 0.1; done
	grep -q "X16 READY" "$S/x16.log" || fail "the X16's side did not start"
	CHROME=$CHROME $PY tools/wikishots/browser.py "$HPORT" 482916 "$S/page.png" || fail "the browser's picture"
	$PY tools/pcshot.py browser "$S/page.png" "$IMG/share-browser.png" --height 440
	ok "$IMG/share-browser.png" ;;
sharex16)
	[ -n "$VFILE_SRC" ] || fail "no veranda-zimodem with host/vfile.c (VFILE_SRC)"
	X=$OUT/sharex16
	rm -rf "$X"
	mkdir -p "$X/card/VERANDA/.SYSTEM/TASKS" "$X/card/DOCUMENTS" "$X/card/MUSIC" "$X/card/PICTURES"
	$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
	$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
	tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
	mkdir -p "$X/app"
	make -s -C apps/share test SDK="$OUT/sdk" OUT="$X/app" > "$X/app.log" 2>&1 || { cat "$X/app.log"; fail "File Share's test build"; }
	$PY - "$VFILE_SRC/host/vfile.c" "$X/vfile_shot.c" <<'PYEOF' || fail "host/vfile.c has changed"
import sys
s = open(sys.argv[1]).read()
old = 'vf_init(&st, &io, want, "127.0.0.1", (unsigned)portof(httpl), now_ms());'
assert old in s
open(sys.argv[2], 'w').write(s.replace(old, 'vf_init(&st, &io, want, "192.168.1.23", 80u, now_ms());'))
PYEOF
	cc -std=c99 -O2 -D_DEFAULT_SOURCE -I"$VFILE_SRC/host" -o "$X/vfile" "$X/vfile_shot.c" "$VFILE_SRC/zimodem/src/vfile/vfile.c" || fail "host/vfile"
	cp build/VERANDA.PRG build/VERANDA.SYS "$X/card/"
	cp "$X/app/Share.cvt" "$X/card/AUTOSTART.cvt"
	printf 'Dear Ola,\r\nthank you for the letter.\r\n' > "$X/card/DOCUMENTS/Letter to Ola.txt"
	"$X/vfile" card --portfile "$X/ports" --log "$X/card.log" --once > "$X/card.out" 2>&1 &
	PIDS="$PIDS $!"
	for _ in $(seq 50); do [ -s "$X/ports" ] && break; sleep 0.1; done
	read -r CPORT HPORT < "$X/ports"
	$PY tools/wikishots/share_x16.py "$HPORT" > "$X/session.log" 2>&1 &
	SPID=$!
	(cd "$X/card" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU_NET" -rom "$R49" -prg VERANDA.PRG -run \
		-sound none -echo -rtc -ram 512 -uartclock 14.7456 -uart 9FE0 "tcp:127.0.0.1:$CPORT" > ../console.txt 2>&1) || true
	wait $SPID || { cat "$X/session.log"; fail "the session"; }
	[ -f "$X/card/SHARE.RAW" ] || fail "no SHARE.RAW (the test build's screen)"
	$PY tests/ftp_shot.py "$X/card/SHARE.RAW" "$X/share.png" || fail "share.png"
	$PY -c "from PIL import Image; import sys; im = Image.open(sys.argv[1]).convert('RGB'); im.quantize(min(256, len(im.getcolors(1 << 16)))).save(sys.argv[2], optimize=True)" \
		"$X/share.png" "$IMG/share.png"
	ok "$IMG/share.png" ;;
flash)
	[ -n "$VFILE_SRC" ] || fail "no veranda-zimodem (VFILE_SRC): parttable.py's lines"
	# parttable.py's own lines, on the release's merged image (Zimodem's
	# usual layout, as a card that came with Zimodem)
	F=$OUT/flash
	mkdir -p "$F"
	sed '/^@PARTTABLE@$/,$d' tools/wikishots/flash-backup.txt > "$F/flash-backup.txt"
	$PY "$VFILE_SRC/tools/parttable.py" "$VFILE_SRC/dist/$FW-merged.bin" "$VFILE_SRC/dist/$FW.bin" >> "$F/flash-backup.txt"
	for n in port write; do cp tools/wikishots/flash-$n.txt "$F/"; done
	for n in port backup write; do
		$PY tools/pcshot.py term "$F/flash-$n.txt" "$IMG/flash-$n.png" --cols 100
		ok "$IMG/flash-$n.png"
	done ;;
release)
	R=$OUT/release
	rm -rf "$R"
	mkdir -p "$R"
	timeout 120 "$CHROME" --headless=new --no-sandbox --disable-gpu --hide-scrollbars --user-data-dir="$R/profile" \
		--window-size=1280,3400 --virtual-time-budget=15000 --screenshot="$R/page.png" "$REL" > "$R/chrome.log" 2>&1 || fail "the release page"
	# (the title band and the Assets, found by their places on the page:
	# look at release/page.png if the page has changed)
	$PY -c "
from PIL import Image
import sys
im = Image.open(sys.argv[1]).convert('RGB')
a, b = im.crop((16, 180, 1264, 360)), im.crop((16, int(sys.argv[3]), 1264, int(sys.argv[4])))
o = Image.new('RGB', (1248, a.height + b.height), 'white')
o.paste(a, (0, 0)); o.paste(b, (0, a.height)); o.save(sys.argv[2])" "$R/page.png" "$R/comp.png" ${ASSETS_Y:-2680 3125}
	$PY tools/pcshot.py browser "$R/comp.png" "$IMG/zimodem-release.png" --url "$REL" --width 760
	ok "$IMG/zimodem-release.png" ;;
*) fail "no part $part (term, share, flash, release)" ;;
esac; done
