#!/usr/bin/env python3
"""gates vb_ui, vb_ide, console: a program's windows over one another
(DECISIONS V780, V781) the same in VeraBASIC Run, the editor's Run and
Veranda Console (V840).

usage: check_overlap.py region DUMP...    each dump's windows as Run's
       check_overlap.py break DUMP        the debugger's Continue (below)
       check_overlap.py digest DUMP       print the region's digest

region: tests/vbasic/ui/overlap.bas's windows #1, #2 and #4 (their shadows
too) as VERA shows them (tools/vram2png.py compose(): the bitmap, the
colour map, the palette) hash to GOLDEN, which is VeraBASIC Run's (gate
vb_ui's overlap session). Window #3's own area is left out: where it
covered nothing of #1 and #2 its close gives back what was under it, the
runtime's own screen, which differs (Run's console, the editor's).

break: tests/vbasic/ide_windows.py's second program: #2 opened over #1,
STOP, Continue (F6), #2 closed. The debugger's break keeps the program's
screen on the back screen, so the back screen held #2 after Continue;
before V840's wz_flat0 the close took #2's area back from there, i.e.
left #2 where it was. Now #2's area outside #1 is the desk, one colour.
MIT licence (LICENSE).
"""
import hashlib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import vram2png  # noqa: E402

GOLDEN = '8e36b488b47bc2f02a6acf2ef773db54'

# overlap.bas: WINDOW #n, x, y, w, h (cards), all with SHADOW (4 pixels)
WINS = {1: (2, 3, 40, 30), 2: (30, 12, 30, 24), 4: (50, 40, 24, 12)}


def rect(x, y, w, h, shadow=4):
    return x * 8, y * 8, (x + w) * 8 - 1 + shadow, (y + h) * 8 - 1 + shadow


def inside(px, py, rs):
    return any(x0 <= px <= x1 and y0 <= py <= y1 for x0, y0, x1, y1 in rs)


def rows(dump):
    return vram2png.compose(vram2png.section(dump))


def region_hash(dump):
    rs = [rect(*w) for w in WINS.values()]
    px = rows(dump)
    h = hashlib.sha256()
    for y in range(480):
        for x in range(640):
            if inside(x, y, rs):
                h.update(bytes(px[y][x]))
    return h.hexdigest()[:32]


def check_break(dump):
    px = rows(dump)
    one = rect(2, 3, 40, 30)
    x0, y0, x1, y1 = rect(30, 12, 30, 24)
    desk = px[y1][x1]                     # (erased to the desk: one colour)
    left = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)
            if not inside(x, y, [one]) and px[y][x] != desk]
    if left:
        print('FAIL  break: window #2 closed after Continue left %d pixels that are not the desk %s '
              '(first at %d, %d)' % (len(left), desk, left[0][0], left[0][1]))
        return 1
    print('ok    break: window #2 opened over #1, STOP, Continue (F6), closed: its area outside #1 is the desk')
    return 0


def main(argv):
    if argv[0] == 'digest':
        print(region_hash(argv[1]))
        return 0
    if argv[0] == 'break':
        return check_break(argv[1])
    bad = 0
    for d in argv[1:]:
        got = region_hash(d)
        if got != GOLDEN:
            print('FAIL  %s: overlap.bas\'s windows differ from VeraBASIC Run\'s (%s, not %s)' % (d, got, GOLDEN))
            bad += 1
    if not bad:
        print('ok    overlap.bas\'s windows #1, #2 and #4 as VeraBASIC Run draws them (%d screen%s)'
              % (len(argv) - 1, 's' if len(argv) > 2 else ''))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
