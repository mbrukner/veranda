#!/usr/bin/env python3
"""Syn-Ack Wire's art (DECISIONS V1260-V1279): art.txt, drawn for Veranda,
as C arrays.

usage: mkart.py <art.txt> <out sart.c>

Each glyph becomes its rows as 16-bit words, the left pixel bit 15:
art_mark[8][16], the syndicates 0-6 and the lone spike (7), read by
swdraw.c in overlay 2. MIT licence (see LICENSE).
"""
import sys


def load(path):
    g, cur = {}, None
    for line in open(path):
        line = line.rstrip('\n')
        if not line or line.startswith('#') and not set(line) <= set('#.'):
            continue
        if line.startswith('glyph '):
            _, name, w, h = line.split()
            cur = g[name] = {'w': int(w), 'h': int(h), 'rows': []}
            continue
        if cur is None or len(cur['rows']) == cur['h']:
            sys.exit('mkart: a row outside a glyph: %r' % line)
        if len(line) != cur['w'] or set(line) - set('#.'):
            sys.exit('mkart: a row of %d pixels, %s, in a glyph %d wide' % (len(line), line, cur['w']))
        cur['rows'].append(sum(0x8000 >> i for i, c in enumerate(line) if c == '#'))
    for n, v in g.items():
        if len(v['rows']) != v['h']:
            sys.exit('mkart: %s has %d rows, not %d' % (n, len(v['rows']), v['h']))
    return g


def main(src, out):
    g = load(src)
    names = ['s%d' % i for i in range(7)] + ['spike']
    for n in names:
        if n not in g or g[n]['w'] != 16 or g[n]['h'] != 16:
            sys.exit('mkart: %s missing or not 16 x 16' % n)
    o = ['/* made by mkart.py from art.txt: do not edit */',
         '#pragma rodata-name ("OVL2RO")  /* (read by swdraw.c\'s overlay 2 only) */',
         'const unsigned int art_mark[8][16] = {']
    o += ['    { %s },' % ', '.join('0x%04X' % r for r in g[n]['rows']) for n in names]
    o.append('};')
    open(out, 'w').write('\n'.join(o) + '\n')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
