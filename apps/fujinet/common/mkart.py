#!/usr/bin/env python3
"""Five Card Stud's and Fujitzee's art (DECISIONS V1003): art.txt, drawn
for Veranda, as C arrays.

usage: mkart.py <art.txt> <out art.c>
       mkart.py all <art.txt> <out .c> <prefix>   (V1220: every glyph as
           <prefix><name>[], in OVL3RO; Sea Battle's sea/art.txt)

Each glyph becomes its rows as 16-bit words, the left pixel bit 15
(art_<name>[]; ranks art_rank[13][7] in the order 2-9, T, J, Q, K, A;
suits art_small[4][7] and art_big[4][11] in the servers' order C, D, H,
S). MIT licence (see LICENSE).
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


def words(rows):
    return ', '.join('0x%04X' % r for r in rows)


def main(src, out):
    g = load(src)
    ranks = '23456789TJQKA'
    o = ['/* made by mkart.py from art.txt: do not edit */', '#pragma rodata-name ("OVL3RO")  /* (read by fjart.c\'s overlay 3 only) */']
    o.append('const unsigned int art_rank[13][7] = {')
    o += ['    { %s },' % words(g[r]['rows']) for r in ranks]
    o.append('};')
    o.append('const unsigned int art_small[4][7] = {')
    o += ['    { %s },' % words(g['s' + s]['rows']) for s in 'CDHS']
    o.append('};')
    o.append('const unsigned int art_big[4][11] = {')
    o += ['    { %s },' % words(g['b' + s]['rows']) for s in 'CDHS']
    o.append('};')
    o.append('const unsigned int art_pip[6] = { %s };' % words(g['pip']['rows']))
    open(out, 'w').write('\n'.join(o) + '\n')


def all_glyphs(src, out, prefix):
    o = ['/* made by mkart.py from %s: do not edit */' % src.replace('\\', '/').split('/')[-1],
         '#pragma rodata-name ("OVL3RO")']
    for n, v in load(src).items():
        o.append('const unsigned int %s%s[%d] = { %s };' % (prefix, n, v['h'], words(v['rows'])))
    open(out, 'w').write('\n'.join(o) + '\n')


if __name__ == '__main__':
    if len(sys.argv) == 5 and sys.argv[1] == 'all':
        all_glyphs(*sys.argv[2:])
        sys.exit(0)
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
