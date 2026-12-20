#!/bin/bash
# (V920) the speed bench's program starts: tools/speed_bench.sh with
# BENCHLAUNCH for each program of shell/bench.c's list (or the numbers
# given), one emulator run each; prints "a program starts: ..." lines.
#
#   tools/speed_launch.sh [<out>] [n ...]      (default build/bench-launch, 0-7)
set -e
cd "$(dirname "$0")/.."
OUT=${1:-build/bench-launch}
shift || true
NAMES=("Veranda Edit" "Veranda Write" "Veranda Calc" "Paint" "Colour Paint" "Veranda Composer" "Veranda Gemini" "Preferences")
for n in ${*:-0 1 2 3 4 5 6 7}; do
	r=$(BENCHDEFS="-DBENCHLAUNCH=$n" SECS=${SECS:-25} NOIO=1 tools/speed_bench.sh "$OUT/$n" 2>&1 | grep -a 'a program starts' || true)
	printf '%-18s %s\n' "${NAMES[$n]}" "${r:-(no @S @L @I: see $OUT/$n/console.txt)}"
done
