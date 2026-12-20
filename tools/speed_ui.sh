#!/bin/bash
# (V920) The window operations' times alone: gate shell's speed session
# (DECISIONS V81, tests/shell_speed_script.py) without the rest of the gate,
# for before and after a change. Not a gate: no limits, it prints the times.
#   tools/speed_ui.sh [<out>]            (default build/speed-ui)
# The card's layout on the host folder, the desktop's picture (Dusk), 30
# notes in /DOCUMENTS; R49's ROM (else the built one), 8 MHz; each line
# "<what> <cycles> <ms>" from the shell's "TIME <what> <cycles>" (testing
# mode): a click's or a drag's work, from the press or the release to the
# shell's main loop again. RAM (default 512; V1030: at 1024 or more the
# kernel's bank GF draws the rectangles).
set -e
cd "$(dirname "$0")/.."
OUT=${1:-build/speed-ui}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
[ -f "$R49" ] || R49=$HOME/Projects/x16-rom/build/x16/rom.bin
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py --out "$OUT/k" >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
cp -r shell "$OUT/src"
rm -f "$OUT/src"/*.cvt "$OUT/src"/*.bin "$OUT/src"/*.map "$OUT/src"/*.o
make -s -C "$OUT/src" SDK="$SDK" >"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "the shell does not build"; }
SP=$OUT/run
mkdir -p "$SP/VERANDA/WALLPAPERS" "$SP/VERANDA/.SYSTEM" "$SP/DOCUMENTS"
cp "$OUT/src/SHELL.cvt" "$SP/VERANDA/"
cp "$OUT/k/VERANDA.SYS" "$OUT/k/VERANDA.PRG" "$SP/"
$PY "$SDK/tools/mkwall.py" -o "$SP/VERANDA/WALLPAPERS/Dusk.cvt" --dusk >/dev/null 2>&1 || fail "mkwall --dusk"
$PY tests/shell_speed_script.py make "$SP" || fail "the speed fixtures"
$PY tests/shell_speed_script.py script "$SP" || fail "the speed script"
(cd "$SP" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$R49" -ram "${RAM:-512}" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
$PY tests/shell_speed_script.py times "$SP/console.txt"
