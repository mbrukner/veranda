#!/bin/bash
# Install the Veranda SDK (docs/PLAN.md section 7) into a folder.
#
#   tools/mksdk.sh [dest]        default build/sdk; needs `make api` first
#
# dest/include  veranda.h veranda.inc macros.inc x16hw.inc vr.h scrap.h vrchoose.h fontpick.h theme.h vrpath.h vrwin.h wallcfg.h vrcs.h vralert.h
#               vrsave.h (saving safely: vr_commit, vr_ask_save, vr_ask_replace, vr_cvt_name; V640)
#               gamekit.h (V850: a scrolling game on VERA from Pixel Editor's files; docs/GAMEKIT.md)
#               vrser.h vrnet.h vrpic.h
#      cfg      app.cfg (assembly) app-c.cfg (C) app-c-ovl.cfg (C, banked overlays)
#      lib      veranda.lib (C bindings, crt0, the interrupt trampoline, the clipboard,
#               the Open and Save dialog, vr_dlgbox, vr_tramp, the font picker, the theme, the folders,
#               the window chrome, the application tile vr_tile; vrser, the serial
#               driver (vrprobe.s: which UART is the modem, V710), and vrnet, TCP sockets through a Zimodem modem: V98, docs/NET.md;
#               vrpic, a program's full-colour picture in the kernel's tile mode: V105)
#               vrcanvas, a picture of one byte a pixel in the kernel's canvas mode: V166;
#               gamekit: Pixel Editor's level and sprite on VERA's tile layer and sprites,
#               scrolling, collision, the keys and joysticks, sound effects: V850)
#      src      the clipboard's C sources (scrap*.c) and the Open and Save dialog's
#               (vrchoose.c), the window chrome (vrwin.c) and the tile (vrtile.c), for a program that puts
#               them into an overlay (they
#               are in lib/veranda.lib too); textkit/: the text editing parts of
#               Veranda Edit (textkit.h: the gap buffer, the view, editing, undo,
#               find, the clipboard, the files), compiled into a program;
#               vrsync.c, vrnet.c (the modem's
#               rate, the sockets: Term compiles vrsync.c into an overlay of its own);
#               vrcs.s, the character set and UTF-8 (V140; -D VRCS_OVL=n: overlay n);
#               vrcsnear.c, the nearest character (V503: cs_ascii, cs_near);
#               pic/: the shared picture decoders (V300; pixsink.h: PNG, JPEG, GIF,
#               BMP, inflate, gzip and CRC-32, compiled into a program's overlays);
#               net/: vrhttp.c (HTTP on vrnet, include/vrhttp.h) and vrcard.inc (a
#               card's files replaced safely), Veranda Update's and Veranda Shop's (V481)
#      tools    vpack.py (--check: V721) mkicons3.py vicon.py vcard.py vram2png.py mkwall.py (and wallcv.c, its C helper) vrun
#               newapp.py (a new program from template/c: V723; --icon <picture>: V776;
#               --template game: from template/game, V859)
#               veranda-icon.py (icons from any picture, a command or a small window: V770)
#               veranda-pixel.py (Pixel Editor's sprites, tiles and maps from PNG pictures: V860)
#      bin      VERANDA.PRG VERANDA.SYS (when built)
#      template c/ (V720: a window, menus, drawing, Open and Save, the icons) asm/
#               game/ (V852: Berry Hill, a scrolling platform game on gamekit, with its
#               level and hero in Pixel Editor's files)
#      docs     QUICKSTART.md (V724), README.md, GUIDE.md (the programming guide), API.md (every call),
#               GAMEKIT.md (V850: gamekit's calls), PIXELFMT.md (Pixel Editor's files),
#               NET.md (vrnet, the network: V98)
set -e
cd "$(dirname "$0")/.."
DEST=${1:-build/sdk}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
[ -f build/gen/veranda.h ] || { echo "mksdk: run make api first" >&2; exit 1; }

rm -rf "$DEST"
mkdir -p "$DEST"/{include,cfg,lib,src,tools,template,docs}
cp build/gen/veranda.h build/gen/veranda.inc inc/macros.inc inc/x16hw.inc sdk/lib/vr.h sdk/lib/scrap.h sdk/lib/vrchoose.h sdk/lib/fontpick.h sdk/lib/theme.h sdk/lib/vrpath.h sdk/lib/vrwin.h sdk/lib/wallcfg.h sdk/lib/vrser.h sdk/lib/vrnet.h sdk/lib/vrpic.h sdk/lib/vrcanvas.h sdk/lib/vrcs.h sdk/lib/vralert.h sdk/lib/vrhttp.h sdk/lib/vrprog.h sdk/lib/vrsave.h sdk/lib/gamekit/gamekit.h "$DEST/include/"
cp sdk/cfg/app.cfg sdk/cfg/app-c.cfg sdk/cfg/app-c-ovl.cfg "$DEST/cfg/"
O=$(mktemp -d)
python3 -I -B tools/splitc.py build/gen/veranda_c.s "$O/src"     # one object a call
wiz=
if [ "${WIZFI360:-0}" = 1 ]; then wiz=-DWIZFI360; fi
for s in "$O"/src/*.s sdk/lib/crt0.s sdk/lib/irq.s sdk/lib/vrfile.s sdk/lib/vrdlg.s sdk/lib/vrboxw.s sdk/lib/vrtramp.s sdk/lib/fontpick.s sdk/lib/vrser.s sdk/lib/vrserc.s sdk/lib/vrprobe.s sdk/lib/vrnetcrc.s sdk/lib/vrresend.s sdk/lib/vrnettls.s sdk/lib/vrnetstl.s sdk/lib/vrpic.s sdk/lib/vrcanvas.s sdk/lib/vrcs.s sdk/lib/vrkbd.s sdk/lib/vrkmap.s sdk/lib/vrroom.s sdk/lib/vrbusy.s sdk/lib/vrprog.s sdk/lib/vrcommit.s; do
	ca65 --cpu 65C02 -I "$DEST/include" -I "$CC65_HOME/asminc" "$s" -o "$O/$(basename "$s" .s).o"
done
for c in sdk/lib/scrapio.c sdk/lib/scraptbeg.c sdk/lib/scraptput.c sdk/lib/scraptget.c sdk/lib/scrapphoto.c sdk/lib/vrchoose.c sdk/lib/theme.c sdk/lib/themedraw.c sdk/lib/themecov.c sdk/lib/vrpath.c sdk/lib/vrhome.c sdk/lib/vrdesk.c sdk/lib/vrapp.c sdk/lib/vrwin.c sdk/lib/vrscroll.c sdk/lib/vralert.c sdk/lib/vrbar.c sdk/lib/vrtile.c sdk/lib/vrsync.c sdk/lib/vrnet.c sdk/lib/vrahead.c sdk/lib/vrnetcmd.c sdk/lib/vrnettlt.c sdk/lib/vrcsnear.c sdk/lib/vrcomtxt.c sdk/lib/vrask.c sdk/lib/vrcvtnm.c sdk/lib/gamekit/*.c; do     # the clipboard (scrap.h); gamekit (V850)
	cl65 $wiz -t none --cpu 65C02 -O -I "$DEST/include" --asm-include-dir "$DEST/include" -c -o "$O/$(basename "$c" .c).o" "$c"
done
if [ -n "$wiz" ]; then
    rm "$O"/{vrahead,vrresend,vrnettls,vrnetstl}.o    # (1.1.0: TLS choices and STARTTLS are Zimodem commands)
fi
ar65 a "$DEST/lib/veranda.lib" "$O"/*.o
rm -rf "$O"
cp sdk/lib/scrap*.c sdk/lib/vrchoose.c sdk/lib/vrwin.c sdk/lib/vrscroll.c sdk/lib/vralert.c sdk/lib/vrtile.c sdk/lib/vrsync.c sdk/lib/vrnet.c sdk/lib/vrahead.c sdk/lib/vrnetcmd.c sdk/lib/vrnettlt.c sdk/lib/vrnetp.h sdk/lib/vrcs.s sdk/lib/vrcsnear.c sdk/lib/vrprog.s sdk/lib/vrcommit.s sdk/lib/vrcomtxt.c sdk/lib/vrask.c sdk/lib/vrcvtnm.c "$DEST/src/"   # (to compile into an overlay of one's own)
mkdir -p "$DEST/src/textkit"
cp sdk/lib/textkit/*.c sdk/lib/textkit/*.s sdk/lib/textkit/textkit.h "$DEST/src/textkit/"   # (Veranda Edit's text parts: V93)
mkdir -p "$DEST/src/pic"
cp sdk/lib/pic/*.c sdk/lib/pic/*.s sdk/lib/pic/*.h sdk/lib/pic/*.inc "$DEST/src/pic/"   # (the shared picture decoders: V300)
mkdir -p "$DEST/src/gamekit"
cp sdk/lib/gamekit/*.c sdk/lib/gamekit/*.h "$DEST/src/gamekit/"   # (V850: gamekit, to change or compile into an overlay)
mkdir -p "$DEST/src/net"
cp sdk/lib/net/vrhttp.c sdk/lib/net/vrcard.inc "$DEST/src/net/"   # (V481: HTTP and the card's safe file calls, Veranda Update's and Veranda Shop's)
cp tools/vrcs.py tools/vpack.py tools/mkicons3.py tools/vicon.py tools/vcard.py tools/vram2png.py tools/mkwall.py tools/wallkit.py tools/wall_dusk.py tools/wallcv.c tools/vrun tools/newapp.py tools/veranda-icon.py "$DEST/tools/"
cp tools/veranda-pixel.py "$DEST/tools/"                 # (V860: Pixel Editor's files from PNG pictures)
if [ -f build/VERANDA.PRG ] && [ -f build/VERANDA.SYS ]; then
	mkdir -p "$DEST/bin"
	cp build/VERANDA.PRG build/VERANDA.SYS "$DEST/bin/"
fi
mkdir -p "$DEST/template/c" "$DEST/template/asm" "$DEST/template/game"
cp sdk/template/c/main.c sdk/template/c/app.hdr sdk/template/c/Makefile sdk/template/c/icon.txt sdk/template/c/small.txt \
	sdk/template/c/icon.pbm sdk/template/c/tile.txt "$DEST/template/c/"      # (its sources only: not a build made in place)
cp sdk/template/asm/main.s sdk/template/asm/app.hdr sdk/template/asm/Makefile sdk/template/asm/icon.pbm "$DEST/template/asm/"
for f in main.c app.hdr Makefile icon.txt small.txt icon.pbm tile.txt "Berry Hill.bas" level.til level.pal level.map level.att \
	level.mhd hero.spr hero.pal hero.ani; do
	cp "sdk/template/game/$f" "$DEST/template/game/"           # (V852: the game template and its level)
done
cp sdk/docs/QUICKSTART.md sdk/docs/README.md sdk/docs/GUIDE.md docs/API.md docs/NET.md docs/GAMEKIT.md docs/PIXELFMT.md "$DEST/docs/"
if [ -n "$wiz" ]; then
    # Match applications and SDK sources (including Web's overlay copy
    # of vrnetcmd.c) to this library through the installed serial header.
    { echo '#define WIZFI360 1'; cat sdk/lib/vrser.h; } > "$DEST/include/vrser.h"
    cp sdk/lib/wizfi.h "$DEST/include/"
    cp sdk/lib/vrwizfi.inc "$DEST/src/"
fi
echo "mksdk: the SDK in $DEST"
