#!/usr/bin/env python3
"""imatab.py -- writes apps/radio/imatab.inc: IMA ADPCM's differences for
pcm.s (DECISIONS V960-V979). For each of the 8 magnitudes m (a code's
low 3 bits) and each of the 89 step indexes, the difference the code adds
to the predictor (step/8, + step if m&4, + step/2 if m&2, + step/4 if m&1,
at most 32767: veranda-zimodem's src/vmp3/vmp3.c and host/vmp3model.py
make the same), as two tables a magnitude, low bytes (L0-L7) and high
bytes (H0-H7), indexed by the step index.

    python3 apps/radio/imatab.py > apps/radio/imatab.inc

MIT licence (see LICENSE)."""

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
        50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
        253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
        1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
        3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
        12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]


def diff(step, m):
    d = step >> 3
    if m & 4:
        d += step
    if m & 2:
        d += step >> 1
    if m & 1:
        d += step >> 2
    return min(d, 32767)


def text():
    out = ['; imatab.inc -- written by imatab.py (IMA ADPCM\'s differences: L<m>/H<m>', ';   the low/high bytes for magnitude m, by step index 0-88). MIT licence.']
    for part, sh in (('L', 0), ('H', 8)):
        for m in range(8):
            v = [(diff(s, m) >> sh) & 255 for s in STEP]
            out.append('%s%d:' % (part, m))
            for i in range(0, 89, 16):
                out.append('\t.byte ' + ', '.join('$%02X' % x for x in v[i:i + 16]))
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    import sys
    sys.stdout.write(text())
