#!/usr/bin/env python3
"""Veranda Shop's program pictures (DECISIONS V502): a screenshot made
small, 1 bit a pixel, for a program's page in the Shop.

    mkshot.py make <in.png> <out.vsh> [--crop X Y W H] [--levels LO HI]
    mkshot.py png <in.vsh> <out.png>          (to look at one)
    mkshot.py all                             (tools/shots/*.vsh from SOURCES below)
    mkshot.py check                           (tools/shots/ as SOURCES makes them)

The picture: a 640 x 480 screenshot (or the --crop part of one) brought
down to 160 x 120 pixels in grey (each one the average of the 4 x 4 it
covers, pulled halfway to their darkest when that is much darker: a line
of text stays a line), its levels stretched (LO .. HI to black .. white:
the pale papers of Veranda's look white), then 1 bit a pixel with
Atkinson's dither (the classic Macintosh's: flat areas stay flat). A set
bit is ink (dark), as Veranda's bitmap.

The file (.vsh, "Veranda shot"), 8000 bytes at most (one RAM bank):

    0   "VSH1"
    4   the width in bytes (cards of 8 pixels): 20
    5   the height in rows: 120
    6   0, 0
    8   the rows, top first, each row's bytes left first, packed as one
        stream: a byte n below 128 then n + 1 bytes as they are; a byte
        n of 128 or more then one byte repeated n - 126 times (2-129)

MIT licence (see LICENSE)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(HERE)
W, H = 160, 120
MAX = 8000
MAGIC = b'VSH1'

# the Shop's programs (tools/shop.def) and the emulator screenshots
# their pictures are made from (the manual's and the site's)
SOURCES = {
    'pinball': 'tools/site/img/game-pinball.png',
    'harbourwalls': 'tools/site/img/game-harbour-walls.png',
    'solitaire': 'tools/site/img/game-solitaire.png',
    'geochess': 'tools/site/img/game-geochess.png',
    'fujinet': 'docs/manual/img/games-lobby.png',          # (V1014: the Lobby; the tables' felt dithers to noise)
    'composer': 'docs/manual/img/veranda-composer.png',
    'modplayer': 'docs/manual/img/modplayer.png',
    'midiplayer': 'docs/manual/img/midi-player.png',
    'sidplayer': 'docs/manual/img/sidplayer.png',
    'vidkit': 'docs/manual/img/vidkit-player.png',
    'radio': 'docs/manual/img/radio.png',
    'chat': 'docs/manual/img/chat.png',
    'claude': 'docs/manual/img/claude.png',
    'ask': 'docs/manual/img/ask-chat.png',
    'gemini': 'docs/manual/img/gemini.png',
    'gopher': 'docs/manual/img/gopher.png',
    'maps': ('docs/manual/img/maps.png', 150, 250),       # (a pale map: its roads)
    'verabasic': 'docs/manual/img/vbasic.png',
}
OUTDIR = os.path.join(HERE, 'shots')


def pack(data):
    out, i, n = bytearray(), 0, len(data)
    lit = bytearray()

    def flush():
        while lit:
            k = lit[:128]
            out.append(len(k) - 1)
            out.extend(k)
            del lit[:128]
    while i < n:
        j = i
        while j < n and j - i < 129 and data[j] == data[i]:
            j += 1
        if j - i >= 2:
            flush()
            out.append(126 + (j - i))
            out.append(data[i])
            i = j
        else:
            lit.append(data[i])
            i += 1
    flush()
    return bytes(out)


def unpack(b, n):
    out, i = bytearray(), 0
    while len(out) < n:
        c = b[i]
        i += 1
        if c < 128:
            out.extend(b[i:i + c + 1])
            i += c + 1
        else:
            out.extend(bytes([b[i]]) * (c - 126))
            i += 1
    if len(out) != n or i != len(b):
        raise ValueError('not a whole picture')
    return bytes(out)


LO, HI = 40, 200


def grey(img, lo=LO, hi=HI):
    """a PIL image (W x H times n) to W x H grey levels, rows of floats"""
    g = img.convert('L')
    sx, sy = g.size[0] // W, g.size[1] // H
    if sx < 1 or sy < 1:
        raise SystemExit('mkshot: a picture smaller than %d x %d' % (W, H))
    p = g.load()
    out = []
    for y in range(H):
        row = []
        for x in range(W):
            v = [p[x * sx + i, y * sy + j] for i in range(sx) for j in range(sy)]
            a = sum(v) / len(v)
            m = min(v)
            if m < a - 60:
                a = (a + m) / 2
            row.append(max(0.0, min(255.0, (a - lo) * 255.0 / (hi - lo))))
        out.append(row)
    return out


def bits(px):
    """W x H grey levels (grey()) to W x H bytes of rows (a set bit: dark)"""
    rows = bytearray()
    for y in range(H):
        for x in range(W):
            old = px[y][x]
            new = 255.0 if old >= 128 else 0.0
            err = (old - new) / 8
            for dx, dy in ((1, 0), (2, 0), (-1, 1), (0, 1), (1, 1), (0, 2)):
                if 0 <= x + dx < W and y + dy < H:
                    px[y + dy][x + dx] += err
            px[y][x] = new
        for cx in range(W // 8):
            v = 0
            for b in range(8):
                if px[y][cx * 8 + b] < 128:
                    v |= 0x80 >> b
            rows.append(v)
    return bytes(rows)


def make(src, crop=None, lo=LO, hi=HI):
    from PIL import Image
    img = Image.open(src).convert('RGB')
    if crop:
        x, y, w, h = crop
        img = img.crop((x, y, x + w, y + h))
    data = MAGIC + bytes([W // 8, H, 0, 0]) + pack(bits(grey(img, lo, hi)))
    if len(data) > MAX:
        raise SystemExit('mkshot: %s: %d bytes, more than %d' % (src, len(data), MAX))
    return data


def read(b):
    if len(b) < 8 or b[:4] != MAGIC or b[4] * 8 != W or b[5] != H or len(b) > MAX:
        raise ValueError('not a VSH1 picture of %d x %d' % (W, H))
    return unpack(b[8:], b[4] * b[5])


def to_png(b, out):
    from PIL import Image
    rows = read(b)
    img = Image.new('1', (W, H), 1)
    for y in range(H):
        for x in range(W):
            if rows[y * (W // 8) + x // 8] & (0x80 >> (x & 7)):
                img.putpixel((x, y), 0)
    img.save(out)


def main():
    a = sys.argv[1:]
    if len(a) >= 3 and a[0] == 'make':
        crop = None
        if '--crop' in a:
            k = a.index('--crop')
            crop = tuple(int(v) for v in a[k + 1:k + 5])
        lv = (LO, HI)
        if '--levels' in a:
            k = a.index('--levels')
            lv = (int(a[k + 1]), int(a[k + 2]))
        with open(a[2], 'wb') as f:
            f.write(make(a[1], crop, *lv))
    elif len(a) == 3 and a[0] == 'png':
        with open(a[1], 'rb') as f:
            to_png(f.read(), a[2])
    elif a == ['all'] or a == ['check']:
        os.makedirs(OUTDIR, exist_ok=True)
        bad = 0
        for pid, src in sorted(SOURCES.items()):
            src, lo, hi = src if isinstance(src, tuple) else (src, LO, HI)
            data = make(os.path.join(TOP, src), None, lo, hi)
            out = os.path.join(OUTDIR, pid + '.vsh')
            if a == ['all']:
                with open(out, 'wb') as f:
                    f.write(data)
                print('mkshot: %s: %d bytes (from %s)' % (out, len(data), src))
            else:
                try:
                    with open(out, 'rb') as f:
                        have = f.read()
                except OSError:
                    have = b''
                if have != data:
                    print('mkshot: %s is not what %s makes' % (out, src))
                    bad = 1
                read(data)
        if a == ['check'] and not bad:
            print('mkshot: tools/shots: %d pictures as their screenshots make them' % len(SOURCES))
        sys.exit(bad)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
