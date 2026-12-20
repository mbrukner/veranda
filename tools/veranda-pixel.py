#!/usr/bin/env python3
"""Pixel Editor's files from PNG pictures (DECISIONS V860-V863): sprite
sheets, tile sets and whole levels drawn on a PC, made into the files
Pixel Editor opens and gamekit loads (docs/PIXELFMT.md).

usage:
  veranda-pixel.py sprite <sheet.png> [options]   name.spr .pal .ani
  veranda-pixel.py tiles <tileset.png> [options]  name.til .pal .mhd
  veranda-pixel.py level <level.png> [options]    name.til .pal .map .att .mhd

sprite: the sheet's frames, left to right and top to bottom, each
  --size W x H (8, 16, 32 or 64 each way; a frame of another size is
  padded to the next one). Empty frames at the end are left out.
    --size 16x16        a frame's size (default 16x16)
    --frames N          only the first N frames
    --anim NAME:FIRST-LAST[:FPS[:loop|ping-pong|once]]
                        an animation (up to 8; FPS default 8, loop)
    --hitbox X,Y,W,H | auto | none
                        the part that collides (default auto: the box
                        round every frame's opaque pixels)
    --row R             the palette row of a 16-colour sprite (default 1)

tiles: the picture cut into tiles of --size (8 or 16 each way), the same
  tile kept once (--keep-all: every one); tile 0 the first. The .mhd has
  a 32 x 32 map (an empty one is written: Pixel Editor paints it).

level: a picture of a whole level, cut into cells of --size; each cell's
  tile kept once (also flipped across or down: --no-flips keeps those
  apart), tile 0 the commonest (the background: what a picked-up thing
  leaves); the map VERA's (32, 64, 128 or 256 cells each way: the picture's
  size, the rest filled with tile 0).
    --attributes att.png
                        what each cell is: a picture of the level's size
                        (or a pixel a cell), a colour a value (below); a
                        cell takes the colour most of its pixels have
    --legend RRGGBB=V,...
                        the attributes' colours (default: see-through or
                        white 0 empty, black 1 solid, green 00FF00 2
                        ladder, red FF0000 3 hurt, blue 0000FF 4 water,
                        yellow FFFF00 5 (a thing to pick up: the game
                        template's berry), magenta FF00FF 6 goal, cyan
                        00FFFF 7 start); other colours: the nearest
    --names 5=berry,6=goal,...
                        the attributes' names in the .mhd

the colours (all three):
    --colours 16|256    16 (4 bits a pixel, one palette row: 15 colours
                        and see-through; default) or 256 (8 bits: 255)
    --row R             the 16 colours' palette row (tiles, level: default 0)
    --key RRGGBB        this colour is see-through too (besides alpha < 128);
                        for tiles and a level also the backdrop, palette
                        entry 0 (VERA shows it where no layer has a colour)
    --dither            spread the error when there are more colours than
                        fit (Floyd-Steinberg); default: the nearest
  VERA has 4096 colours (4 bits each of red, green and blue): every colour
  is rounded to them. The .pal is VERA's 256 entries: the X16's own, with
  the row (or the 255 colours) put in.

other options:
    -o, --out NAME      the files' name, a path without extension
                        (default: the picture's name, small letters)
    --preview           also NAME-preview.png: the files read back, 4 times
                        as big (a level: twice)
    -q, --quiet         only the errors

Pillow is needed:  python3 -m pip install pillow
MIT licence (see LICENSE).
"""
import argparse
import os
import sys

try:
    from PIL import Image
except ImportError:
    Image = None

# the X16's palette at start-up (entries 0-255, 12 bits each)
DEFAULT = [int(x, 16) for x in (
    '000 fff 800 afe c4c 0c5 00a ee7 d85 640 f77 333 777 af6 08f bbb 000 111 222 333 444 555 666 777 888 999 '
    'aaa bbb ccc ddd eee fff 211 433 644 866 a88 c99 fbb 211 422 633 844 a55 c66 f77 200 411 611 822 a22 c33 '
    'f33 200 400 600 800 a00 c00 f00 221 443 664 886 aa8 cc9 feb 211 432 653 874 a95 cb6 fd7 210 431 651 862 '
    'a82 ca3 fc3 210 430 640 860 a80 c90 fb0 121 343 564 786 9a8 bc9 dfb 121 342 463 684 8a5 9c6 bf7 120 241 '
    '461 582 6a2 8c3 9f3 120 240 360 480 5a0 6c0 7f0 121 343 465 686 8a8 9ca bfc 121 242 364 485 5a6 6c8 7f9 '
    '020 141 162 283 2a4 3c5 3f6 020 041 061 082 0a2 0c3 0f3 122 344 466 688 8aa 9cc bff 122 244 366 488 5aa '
    '6cc 7ff 022 144 166 288 2aa 3cc 3ff 022 044 066 088 0aa 0cc 0ff 112 334 456 668 88a 9ac bcf 112 224 346 '
    '458 56a 68c 79f 002 114 126 238 24a 35c 36f 002 014 016 028 02a 03c 03f 112 334 546 768 98a b9c dbf 112 '
    '324 436 648 85a 96c b7f 102 214 416 528 62a 83c 93f 102 204 306 408 50a 60c 70f 212 434 646 868 a8a c9c '
    'fbe 211 423 635 847 a59 c6b f7d 201 413 615 826 a28 c3a f3c 201 403 604 806 a08 c09 f0b').split()]

LEGEND = {(255, 255, 255): 0, (0, 0, 0): 1, (0, 255, 0): 2, (255, 0, 0): 3, (0, 0, 255): 4,
          (255, 255, 0): 5, (255, 0, 255): 6, (0, 255, 255): 7}
NAMES = ['empty', 'solid', 'ladder', 'hurt', 'water', 'berry', 'goal', 'start']
SPRITE_SIZES = (8, 16, 32, 64)
TILE_SIZES = (8, 16)
MAP_SIZES = (32, 64, 128, 256)
HOW = {'loop': 'loop', 'ping-pong': 'ping-pong', 'pingpong': 'ping-pong', 'once': 'once'}

PIL_HELP = """veranda-pixel: this tool needs Pillow, Python's picture library.
Install it with:
    python3 -m pip install pillow        (macOS, Linux)
    py -m pip install pillow             (Windows)
then run it again."""


class Fail(Exception):
    pass


def need_pil():
    if Image is None:
        sys.exit(PIL_HELP)


def rgb12(c):
    return ((c >> 8 & 15) * 17, (c >> 4 & 15) * 17, (c & 15) * 17)


def to12(r, g, b):
    return (r * 15 + 127) // 255 << 8 | (g * 15 + 127) // 255 << 4 | (b * 15 + 127) // 255


def pixels(img):
    f = getattr(img, 'get_flattened_data', None)
    return list(f() if f else img.getdata())


def hexcolour(s):
    s = s.strip().lstrip('#')
    if len(s) != 6:
        raise Fail('a colour is RRGGBB (6 hex digits): %s' % s)
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


def size_arg(s, allowed, what):
    try:
        w, h = (int(x) for x in s.lower().split('x'))
    except ValueError:
        raise Fail('%s: W x H, as 16x16' % what)
    if w < 1 or h < 1 or w > allowed[-1] or h > allowed[-1]:
        raise Fail('%s: each way at most %d' % (what, allowed[-1]))
    return w, h


def up(v, allowed):
    for a in allowed:
        if v <= a:
            return a
    raise Fail('%d is more than %d' % (v, allowed[-1]))


# ------------------------------------------------------------------ colours
class Colours:
    """the picture's colours made VERA's: index 0 see-through, 1.. the colours"""

    def __init__(self, img, n, key=None, dither=False):
        self.n = n                      # 16 or 256
        self.key = key
        px = pixels(img)
        self.opaque = [p[3] >= 128 and (key is None or p[:3] != key) for p in px]
        cols = {}
        for p, o in zip(px, self.opaque):
            if o:
                c = to12(*p[:3])
                cols[c] = cols.get(c, 0) + 1
        room = n - 1
        self.reduced = len(cols) > room
        if not self.reduced:
            self.pal = sorted(cols, key=lambda c: (-cols[c], c))
            self.index = {c: i + 1 for i, c in enumerate(self.pal)}
            self.img = None
        else:
            # more colours than fit: Pillow's median cut over the opaque pixels
            rgb = Image.new('RGB', img.size)
            rgb.putdata([p[:3] if o else (0, 0, 0) for p, o in zip(px, self.opaque)])
            # (the see-through pixels take the commonest opaque colour, so they cost none)
            common = rgb12(max(cols, key=cols.get))
            rgb.putdata([p[:3] if o else common for p, o in zip(px, self.opaque)])
            q = rgb.quantize(colors=room, method=Image.Quantize.MEDIANCUT,
                             dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
            pal = q.getpalette()[:room * 3]
            self.pal = []
            remap = {}
            for i in range(room):
                c = to12(*pal[i * 3:i * 3 + 3])
                if c not in self.pal:
                    self.pal.append(c)
                remap[i] = self.pal.index(c) + 1
            self.qpx = [remap.get(v, 1) for v in pixels(q)]
            self.index = None
        self.width = img.size[0]

    def value(self, i, p):
        """pixel i (its RGBA p) as a palette value"""
        if not self.opaque[i]:
            return 0
        if self.index is not None:
            return self.index[to12(*p[:3])]
        return self.qpx[i]

    def values(self, img):
        return [self.value(i, p) for i, p in enumerate(pixels(img))]

    def palette(self, row, backdrop=False):
        """VERA's 256 entries: the X16's own with these put in; backdrop:
        entry 0 the --key colour (what VERA shows where nothing is)"""
        pal = list(DEFAULT)
        if backdrop and self.key is not None:
            pal[0] = to12(*self.key)
        if self.n == 16:
            for i, c in enumerate(self.pal):
                pal[row * 16 + 1 + i] = c
        else:
            for i, c in enumerate(self.pal):
                pal[1 + i] = c
        return pal


def pal_bytes(entries):
    return b''.join(bytes((c & 0xFF, c >> 8)) for c in entries)


def pack(vals, bpp):
    out = bytearray()
    per = 8 // bpp
    for i in range(0, len(vals), per):
        b = 0
        for v in vals[i:i + per]:
            b = b << bpp | v
        out.append(b)
    return bytes(out)


def unpack(data, bpp, n):
    out = []
    for b in data:
        for s in range(8 - bpp, -1, -bpp):
            out.append(b >> s & ((1 << bpp) - 1))
    return out[:n]


# ------------------------------------------------------------------ sprites
def parse_anim(s, nframes):
    try:
        parts = s.split(':')
        name = parts[0]
        a, b = (int(x) for x in parts[1].split('-')) if '-' in parts[1] else (int(parts[1]),) * 2
        fps = int(parts[2]) if len(parts) > 2 and parts[2] else 8
        how = HOW[parts[3].lower()] if len(parts) > 3 else 'loop'
    except (ValueError, IndexError, KeyError):
        raise Fail('--anim NAME:FIRST-LAST[:FPS[:loop|ping-pong|once]]: %s' % s)
    name = name.replace(' ', '_')[:8]
    if not name or not 0 <= a <= b < nframes or not 1 <= fps <= 60:
        raise Fail('--anim %s: frames 0-%d, 1-60 a second' % (s, nframes - 1))
    return name, a, b, fps, how


def sprite(a, img):
    fw, fh = size_arg(a.size or '16x16', SPRITE_SIZES, '--size')
    sw, sh = up(fw, SPRITE_SIZES), up(fh, SPRITE_SIZES)
    cols, rows = img.size[0] // fw, img.size[1] // fh
    if not cols or not rows:
        raise Fail('the sheet (%d x %d) is smaller than a frame (%d x %d)' % (img.size + (fw, fh)))
    frames = []
    for r in range(rows):
        for c in range(cols):
            f = Image.new('RGBA', (sw, sh), (0, 0, 0, 0))
            f.paste(img.crop((c * fw, r * fh, c * fw + fw, r * fh + fh)), (0, 0))
            frames.append(f)
    if a.frames:
        frames = frames[:a.frames]
    while len(frames) > 1 and frames[-1].getchannel('A').getbbox() is None:
        frames.pop()
    n = 16 if a.colours == 16 else 256
    # one palette for all frames: the frames side by side
    sheet = Image.new('RGBA', (sw * len(frames), sh))
    for i, f in enumerate(frames):
        sheet.paste(f, (i * sw, 0))
    key = hexcolour(a.key) if a.key else None
    co = Colours(sheet, n, key, a.dither)
    vals = co.values(sheet)
    bpp = 4 if n == 16 else 8
    row = 1 if a.row is None else a.row
    data = bytearray()
    for i in range(len(frames)):
        for y in range(sh):
            data += pack(vals[y * sheet.size[0] + i * sw:y * sheet.size[0] + i * sw + sw], bpp)
    # the hitbox
    hb = a.hitbox or 'auto'
    if hb == 'none':
        box = None
    elif hb == 'auto':
        box = None
        for i in range(len(frames)):
            for y in range(sh):
                for x in range(sw):
                    if vals[y * sheet.size[0] + i * sw + x]:
                        box = (x, y, x, y) if box is None else (min(box[0], x), min(box[1], y),
                                                                max(box[2], x), max(box[3], y))
        if box and box == (0, 0, sw - 1, sh - 1):
            box = None
        if box:
            box = (box[0], box[1], box[2] - box[0] + 1, box[3] - box[1] + 1)
    else:
        try:
            box = tuple(int(v) for v in hb.split(','))
            assert len(box) == 4 and box[2] > 0 and box[3] > 0 and box[0] + box[2] <= sw and box[1] + box[3] <= sh
        except (ValueError, AssertionError):
            raise Fail('--hitbox X,Y,W,H inside the %d x %d frame, auto or none' % (sw, sh))
    anims = [parse_anim(s, len(frames)) for s in (a.anim or [])][:8]
    ani = ["# Pixel Editor's animations (docs/PIXELFMT.md); veranda-pixel.py",
           'sprite %d %d %d %d' % (sw, sh, bpp, row if n == 16 else 0)]
    if box:
        ani.append('hitbox %d %d %d %d' % box)
    ani += ['anim %s %d %d %d %s' % x for x in anims]
    files = {'.spr': bytes(data), '.pal': pal_bytes(co.palette(row)), '.ani': ('\n'.join(ani) + '\n').encode()}
    info = '%d frame(s) of %d x %d at %d bpp, %d colour(s)%s%s' % (
        len(frames), sw, sh, bpp, len(co.pal), ' (reduced)' if co.reduced else '',
        ', hitbox %d,%d %dx%d' % box if box else '')
    return files, info, ('sprite', sw, sh, bpp, row if n == 16 else 0, len(frames))


# ------------------------------------------------------------------ tiles and levels
def cut(vals, width, tw, th, cx, cy):
    return tuple(vals[(cy * th + y) * width + cx * tw + x] for y in range(th) for x in range(tw))


def flipped(t, tw, th, h, v):
    return tuple(t[(th - 1 - y if v else y) * tw + (tw - 1 - x if h else x)] for y in range(th) for x in range(tw))


def tiles_of(a, img, level):
    tw, th = size_arg(a.size or '8x8', TILE_SIZES, '--size')
    if tw not in TILE_SIZES or th not in TILE_SIZES:
        raise Fail('--size: tiles are 8 or 16 pixels each way')
    cw, ch = (img.size[0] + tw - 1) // tw, (img.size[1] + th - 1) // th
    if level:
        if cw > 256 or ch > 256:
            raise Fail('the level is %d x %d cells: VERA\'s maps are 256 x 256 at most' % (cw, ch))
    full = Image.new('RGBA', (cw * tw, ch * th), (0, 0, 0, 0))
    full.paste(img, (0, 0))
    n = 16 if a.colours == 16 else 256
    key = hexcolour(a.key) if a.key else None
    co = Colours(full, n, key, a.dither)
    vals = co.values(full)
    bpp = 4 if n == 16 else 8
    row = 0 if a.row is None else a.row
    flips = level and not a.no_flips
    cells = [[cut(vals, full.size[0], tw, th, x, y) for x in range(cw)] for y in range(ch)]
    order = [c for r in cells for c in r]
    if level:
        count = {}
        for c in order:
            count[c] = count.get(c, 0) + 1
        first = max(order, key=lambda c: (count[c], -order.index(c)))
        order = [first] + order
    tiles, where = [], {}
    keep_all = getattr(a, 'keep_all', False) and not level
    for c in order:
        if c in where and not keep_all:
            continue
        hit = None
        if flips:
            for h, v in ((1, 0), (0, 1), (1, 1)):
                f = flipped(c, tw, th, h, v)
                if f in where and where[f][1] == 0:
                    hit = (where[f][0], (4 if h else 0) | (8 if v else 0))
                    break
        if hit:
            where[c] = hit
        else:
            where[c] = (len(tiles), 0)
            tiles.append(c)
    if len(tiles) > 1024:
        raise Fail('%d different tiles: VERA has 1024 at most' % len(tiles))
    til = b''.join(pack(list(t), bpp) for t in tiles)
    return co, tiles, til, cells, where, (tw, th, bpp, row, cw, ch)


def attributes(a, cw, ch, tw, th):
    att = [[0] * cw for _ in range(ch)]
    if not a.attributes:
        return att
    legend = dict(LEGEND)
    if a.legend:
        legend = {}
        for part in a.legend.split(','):
            try:
                c, v = part.split('=')
                legend[hexcolour(c)] = int(v)
                assert 0 <= int(v) <= 255
            except (ValueError, AssertionError):
                raise Fail('--legend RRGGBB=V,...: %s' % part)
    im = Image.open(a.attributes).convert('RGBA')
    if im.size == (cw, ch):
        sx, sy = 1, 1
    else:
        sx, sy = tw, th
        if (im.size[0] + tw - 1) // tw != cw or (im.size[1] + th - 1) // th != ch:
            raise Fail('--attributes: the picture is %d x %d: the level\'s size (%d x %d pixels) or a pixel a cell '
                       '(%d x %d)' % (im.size + (cw * tw, ch * th, cw, ch)))
    px = im.load()

    def val(p):
        if p[3] < 128:
            return 0
        best = min(legend, key=lambda c: sum((c[i] - p[i]) ** 2 for i in range(3)))
        return legend[best]
    for cy in range(ch):
        for cx in range(cw):
            votes = {}
            for y in range(cy * sy, min(cy * sy + sy, im.size[1])):
                for x in range(cx * sx, min(cx * sx + sx, im.size[0])):
                    v = val(px[x, y])
                    votes[v] = votes.get(v, 0) + 1
            att[cy][cx] = max(votes, key=lambda v: (votes[v], v)) if votes else 0
    return att


def names(a):
    nm = list(NAMES)
    if a.names:
        for part in a.names.split(','):
            try:
                k, v = part.split('=')
                k = int(k)
                assert 0 <= k <= 15 and v.strip()
            except (ValueError, AssertionError):
                raise Fail('--names V=NAME,...: %s' % part)
            while len(nm) <= k:
                nm.append('')
            nm[k] = v.strip().replace(' ', '_')[:11]
    return nm


def mhd(mw, mh, tw, th, bpp, row, nm):
    s = ("# Pixel Editor's tile map (docs/PIXELFMT.md): .map VERA's entries, .att a byte a cell; veranda-pixel.py\n"
         'map %d %d\ntiles %d %d %d%s\n' % (mw, mh, tw, th, bpp, ' %d' % row if row else ''))
    s += ''.join('attribute %d %s\n' % (i, n) for i, n in enumerate(nm) if n)
    return s.encode()


def tileset(a, img):
    co, tiles, til, cells, where, (tw, th, bpp, row, cw, ch) = tiles_of(a, img, False)
    files = {'.til': til, '.pal': pal_bytes(co.palette(row, True)),
             '.mhd': mhd(32, 32, tw, th, bpp, row, names(a)),
             '.map': bytes(32 * 32 * 2), '.att': bytes(32 * 32)}
    info = '%d tile(s) of %d x %d at %d bpp (%d cut, the same kept once), %d colour(s)%s' % (
        len(tiles), tw, th, bpp, cw * ch, len(co.pal), ' (reduced)' if co.reduced else '')
    return files, info, ('tiles', tw, th, bpp, row, len(tiles))


def level(a, img):
    co, tiles, til, cells, where, (tw, th, bpp, row, cw, ch) = tiles_of(a, img, True)
    mw, mh = up(cw, MAP_SIZES), up(ch, MAP_SIZES)
    pb = (row << 4) if bpp < 8 else 0
    m = bytearray(mw * mh * 2)
    for i in range(mw * mh):
        m[2 * i + 1] = pb
    for y in range(ch):
        for x in range(cw):
            t, f = where[cells[y][x]]
            m[2 * (y * mw + x)] = t & 255
            m[2 * (y * mw + x) + 1] = pb | f | (t >> 8)
    att = attributes(a, cw, ch, tw, th)
    ab = bytearray(mw * mh)
    for y in range(ch):
        for x in range(cw):
            ab[y * mw + x] = att[y][x]
    files = {'.til': til, '.pal': pal_bytes(co.palette(row, True)), '.map': bytes(m), '.att': bytes(ab),
             '.mhd': mhd(mw, mh, tw, th, bpp, row, names(a))}
    info = 'a map of %d x %d cells (the picture: %d x %d), %d tile(s) of %d x %d at %d bpp, %d colour(s)%s' % (
        mw, mh, cw, ch, len(tiles), tw, th, bpp, len(co.pal), ' (reduced)' if co.reduced else '')
    if len(tiles) > 256:
        info += '; more than 256 tiles: Pixel Editor edits only the first 256'
    return files, info, ('level', tw, th, bpp, row, len(tiles), mw, mh)


# ------------------------------------------------------------------ preview
def preview(base, kind, out):
    """the written files read back, drawn"""
    pal = open(base + '.pal', 'rb').read()
    rgb = [rgb12(pal[2 * i] | pal[2 * i + 1] << 8) for i in range(256)]
    bg = (64, 64, 80)
    if kind[0] == 'sprite':
        _, sw, sh, bpp, row, n = kind
        data = open(base + '.spr', 'rb').read()
        fb = sw * sh * bpp // 8
        s = 4
        im = Image.new('RGB', ((sw + 2) * n * s, (sh + 2) * s), bg)
        px = im.load()
        for k in range(n):
            v = unpack(data[k * fb:(k + 1) * fb], bpp, sw * sh)
            for y in range(sh):
                for x in range(sw):
                    c = v[y * sw + x]
                    if c:
                        if bpp == 4:
                            c += row * 16
                        for j in range(s):
                            for i in range(s):
                                px[((sw + 2) * k + 1 + x) * s + i, (1 + y) * s + j] = rgb[c]
        im.save(out)
        return
    tw, th, bpp, row = kind[1:5]
    data = open(base + '.til', 'rb').read()
    tb = tw * th * bpp // 8
    tiles = [unpack(data[i:i + tb], bpp, tw * th) for i in range(0, len(data) - tb + 1, tb)]
    if kind[0] == 'tiles':
        per = 16
        mw, mh = per, (len(tiles) + per - 1) // per
        m = [(i, row << 4) if i < len(tiles) else None for i in range(mw * mh)]
        s = 4
    else:
        mw, mh = kind[6], kind[7]
        raw = open(base + '.map', 'rb').read()
        m = [(raw[2 * i] | (raw[2 * i + 1] & 3) << 8, raw[2 * i + 1]) for i in range(mw * mh)]
        s = 2
    im = Image.new('RGB', (mw * tw, mh * th), bg)
    px = im.load()
    for cy in range(mh):
        for cx in range(mw):
            e = m[cy * mw + cx]
            if e is None:
                continue
            t, b1 = e
            v = tiles[t] if t < len(tiles) else [0] * (tw * th)
            for y in range(th):
                for x in range(tw):
                    sx = tw - 1 - x if b1 & 4 else x
                    sy = th - 1 - y if b1 & 8 else y
                    c = v[sy * tw + sx]
                    if c and bpp < 8:
                        c += (b1 >> 4) * 16
                    px[cx * tw + x, cy * th + y] = rgb[c] if c else (rgb[0] if kind[0] == 'level' else bg)
    im.resize((im.size[0] * s, im.size[1] * s), Image.NEAREST).save(out)


# ------------------------------------------------------------------ main
def parse(argv):
    p = argparse.ArgumentParser(prog='veranda-pixel.py', add_help=False)
    p.add_argument('kind', nargs='?')
    p.add_argument('picture', nargs='?')
    p.add_argument('-o', '--out')
    p.add_argument('--size')
    p.add_argument('--frames', type=int)
    p.add_argument('--anim', action='append')
    p.add_argument('--hitbox')
    p.add_argument('--row', type=int)
    p.add_argument('--colours', '--colors', type=int, default=16)
    p.add_argument('--key')
    p.add_argument('--dither', action='store_true')
    p.add_argument('--keep-all', action='store_true')
    p.add_argument('--no-flips', action='store_true')
    p.add_argument('--attributes')
    p.add_argument('--legend')
    p.add_argument('--names')
    p.add_argument('--preview', action='store_true')
    p.add_argument('-q', '--quiet', action='store_true')
    p.add_argument('-h', '--help', action='store_true')
    a = p.parse_args(argv)
    if a.help or a.kind not in ('sprite', 'tiles', 'level') or not a.picture:
        sys.exit(__doc__)
    return a


def main(argv=None):
    a = parse(sys.argv[1:] if argv is None else argv)
    need_pil()
    try:
        if a.colours not in (16, 256):
            raise Fail('--colours 16 or 256')
        if a.row is not None and not 0 <= a.row <= 15:
            raise Fail('--row 0-15')
        try:
            img = Image.open(a.picture)
            img.load()
        except OSError as e:
            raise Fail('%s: %s' % (a.picture, e))
        img = img.convert('RGBA')
        files, info, kind = {'sprite': sprite, 'tiles': tileset, 'level': level}[a.kind](a, img)
        base = a.out or os.path.splitext(os.path.basename(a.picture))[0].lower().replace(' ', '-')
        if os.path.splitext(base)[1].lower() in ('.spr', '.til', '.map', '.mhd', '.ani', '.pal', '.att'):
            base = os.path.splitext(base)[0]
        d = os.path.dirname(base)
        if d:
            os.makedirs(d, exist_ok=True)
        for ext, data in files.items():
            with open(base + ext, 'wb') as f:
                f.write(data)
            if not a.quiet:
                print('veranda-pixel: wrote %s%s (%d bytes)' % (base, ext, len(data)))
        if a.preview:
            preview(base, kind, base + '-preview.png')
            if not a.quiet:
                print('veranda-pixel: wrote %s-preview.png' % base)
        if not a.quiet:
            print('veranda-pixel: %s' % info)
    except Fail as e:
        sys.exit('veranda-pixel: %s' % e)
    return 0


if __name__ == '__main__':
    sys.exit(main())
