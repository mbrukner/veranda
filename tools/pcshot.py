#!/usr/bin/env python3
"""The manual's pictures of the PC's side (the wiki, 1.1.0): a browser's
screenshot framed as a browser window with its address, and a terminal's
text drawn as a terminal window. Both made small: indexed colours, as the
emulator's screenshots in docs/manual/img.

    pcshot.py browser <page.png> <out.png> [--url URL] [--width W] [--height H]
    pcshot.py term <text.txt> <out.png> [--title TITLE] [--cols N]

browser: the page (headless Chromium's --screenshot) scaled to W pixels
wide (default 720), cut to H (default: all of it), under a title bar with
the address (default http://192.168.1.23/: a home network's address, as
the X16 shows it).

term: each line of the text as it is; a line starting "$ " is a command
(the prompt green, the command bold); a line starting "# " a note (grey);
long lines wrapped at N columns (default 92) with an indent.

MIT licence (see LICENSE)."""
import sys
import textwrap

from PIL import Image, ImageDraw, ImageFont

FONTS = '/usr/share/fonts/'
SANS = [FONTS + 'noto/NotoSans-Regular.ttf', FONTS + 'TTF/DejaVuSans.ttf']
MONO = [FONTS + 'TTF/DejaVuSansMono.ttf', FONTS + 'noto/NotoSansMono-Regular.ttf']
MONOB = [FONTS + 'TTF/DejaVuSansMono-Bold.ttf', FONTS + 'noto/NotoSansMono-Bold.ttf']


def font(paths, size):
    for p in paths:
        try:
            return ImageFont.truetype(p, size)
        except OSError:
            pass
    return ImageFont.load_default()


def save(im, out, colours=48):
    im.convert('RGB').quantize(colours, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(out, optimize=True)


def opt(args, name, default):
    if name in args:
        i = args.index(name)
        v = args[i + 1]
        del args[i:i + 2]
        return v
    return default


def chrome(w, h, title_h, title, url=None):
    """a window: its frame, the three buttons, the title or the address"""
    im = Image.new('RGB', (w + 2, h + title_h + 2), (0x9A, 0xA0, 0xAC))
    d = ImageDraw.Draw(im)
    d.rectangle((1, 1, w, title_h), fill=(0xE4, 0xE7, 0xEC))
    for i in range(3):
        d.ellipse((12 + 20 * i, title_h // 2 - 5, 24 + 20 * i, title_h // 2 + 7), fill=(0xA8, 0xAE, 0xB8))
    if url:
        d.rounded_rectangle((84, 7, w - 16, title_h - 7), radius=10, fill=(0xFF, 0xFF, 0xFF), outline=(0xC4, 0xC8, 0xD0))
        d.text((98, title_h // 2), url, font=font(SANS, 15), fill=(0x22, 0x22, 0x22), anchor='lm')
    else:
        d.text((w // 2, title_h // 2), title, font=font(SANS, 14), fill=(0x33, 0x33, 0x33), anchor='mm')
    return im


def browser(args):
    url = opt(args, '--url', 'http://192.168.1.23/')
    w = int(opt(args, '--width', '720'))
    h = opt(args, '--height', None)
    src, out = args
    pg = Image.open(src).convert('RGB')
    pg = pg.resize((w, round(pg.height * w / pg.width)), Image.LANCZOS)
    if h:
        pg = pg.crop((0, 0, w, int(h)))
    bar = 40
    im = chrome(w, pg.height, bar, '', url)
    im.paste(pg, (1, bar + 1))
    save(im, out, 64)


def term(args):
    title = opt(args, '--title', 'Terminal')
    cols = int(opt(args, '--cols', '92'))
    src, out = args
    f, fb = font(MONO, 14), font(MONOB, 14)
    lines = []
    for raw in open(src, encoding='utf-8').read().rstrip('\n').split('\n'):
        kind = 'cmd' if raw.startswith('$ ') else 'note' if raw.startswith('# ') else 'out'
        parts = textwrap.wrap(raw, cols, subsequent_indent='    ', break_long_words=True,
                              break_on_hyphens=False, drop_whitespace=False) or ['']
        for i, p in enumerate(parts):
            lines.append((kind, p, i == 0))
    cw = f.getlength('M')
    lh = 19
    w = int(cw * cols) + 30
    h = lh * len(lines) + 20
    bar = 28
    im = chrome(w, h, bar, title)
    d = ImageDraw.Draw(im)
    d.rectangle((1, bar + 1, w, bar + h), fill=(0x1E, 0x22, 0x2A))
    y = bar + 11
    for kind, t, first in lines:
        if kind == 'cmd':
            if first:
                d.text((15, y), '$', font=fb, fill=(0x7C, 0xD3, 0x7C))
                d.text((15 + 2 * cw, y), t[2:], font=fb, fill=(0xF2, 0xF2, 0xF2))
            else:
                d.text((15, y), t, font=fb, fill=(0xF2, 0xF2, 0xF2))
        elif kind == 'note':
            d.text((15, y), t, font=f, fill=(0x8A, 0x93, 0xA3))
        else:
            d.text((15, y), t, font=f, fill=(0xC8, 0xCC, 0xD2))
        y += lh
    save(im, out, 32)


def main():
    a = sys.argv[1:]
    if not a or a[0] not in ('browser', 'term'):
        sys.exit(__doc__)
    {'browser': browser, 'term': term}[a[0]](a[1:])


if __name__ == '__main__':
    main()
