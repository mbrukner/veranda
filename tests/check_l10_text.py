#!/usr/bin/env python3
"""(DECISIONS V143) text in Veranda's set (ISO-8859-16) on a screen dump,
drawn in the X16 ROM's 8 x 8 glyphs: ASCII from the ROM's ISO set (or
CP437 with --cp437), $A0-$FF from its ISO-8859-16 upper half (ROM bank 6,
found by its A ogonek), as Veranda Edit, Note Pad, Chat and FTP draw it.

usage: check_l10_text.py [--raw] [--u8] <dump.bin> <rom.bin> [--cp437] <text> ...
       (--raw: a test build's screen, 480 rows of 80 bytes first;
       --u8: (DECISIONS V835) a character the set lacks drawn as Veranda
       Edit draws a slot's: the ROM's ISO-8859-15 glyph for Latin-1, its
       ISO-8859-5 for Cyrillic, its CP437 or JIS X 0201 glyph, U+FFFD a
       reversed '?', else a box; worked out here from the ROM, not from
       textkit's u8.c)

Each text (UTF-8 on the command line) must appear somewhere on the 1 bpp
screen as whole cards in a row (any pixel row, any card column), in ink
on paper or reversed; prints ok/FAIL lines.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
from vram2png import section, VRAM, COMPOSER, PALETTE  # noqa: E402

SIG0 = bytes([0xC3, 0x99, 0x91, 0x91, 0x91, 0x9F, 0xC1, 0xFF])
SIGA = bytes([0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x66, 0x00])
SIGL10 = bytes([0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x0C, 0x06])
SMILEY = bytes([0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E])


def rom_glyphs(rom, cp437=False):
    b6 = open(rom, 'rb').read()[6 * 16384:7 * 16384]
    base = None
    for a in range(0, 16384, 0x800):
        if cp437 and b6[a + 8:a + 16] == SMILEY:
            base = a
            break
        if not cp437 and b6[a:a + 8] == SIG0 and b6[a + 0x41 * 8:a + 0x42 * 8] == SIGA:
            base = a
            break
    i = next(i for i in range(8, 16384, 8) if b6[i:i + 8] == SIGL10)
    low, hi = b6[base:base + 1024], b6[i - 8:i - 8 + 768]
    return lambda c: low[c * 8:c * 8 + 8] if c < 0x80 else hi[(c - 0xA0) * 8:(c - 0xA0) * 8 + 8]


SIGCYR = bytes([0x7E, 0x30, 0x30, 0x3E, 0x33, 0x33, 0x33, 0x06])
SIGKAT = bytes([0x7F, 0x01, 0x12, 0x14, 0x10, 0x20, 0x40, 0x00])
BOX = bytes([0x00, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x00])
KAT2 = '☹♥♦♣♠\0\0\0大中小百千万♪土金木水火月日時分秒年円人生〒'


def u8_glyphs(rom):
    """the glyph of any character, as Veranda Edit shows it (V835)"""
    b6 = open(rom, 'rb').read()[6 * 16384:7 * 16384]
    iso = next(a for a in range(0, 16384, 0x800) if b6[a:a + 8] == SIG0 and b6[a + 0x41 * 8:a + 0x42 * 8] == SIGA)
    ansi = next((a for a in range(0, 16384, 0x800) if b6[a + 8:a + 16] == SMILEY), None)
    cyr = next((i - 16 for i in range(0, 16384, 8) if b6[i:i + 8] == SIGCYR), None)
    kat = next((i - 0x88 for i in range(0, 16384, 8) if b6[i:i + 8] == SIGKAT), None)
    g = rom_glyphs(rom)

    def at(base, n):
        return b6[base + n * 8:base + n * 8 + 8]

    def glyph(ch):
        o = ord(ch)
        if o < 0x80 or o >= 0xA0:
            try:
                return g(ch.encode('iso8859_16')[0])
            except UnicodeEncodeError:
                pass
        if 0xA0 <= o < 0x100 and bytes([o]).decode('iso8859_15') == ch:
            return at(iso, o)
        if cyr is not None and 0x400 < o < 0x460 and o not in (0x40D, 0x450, 0x45D):
            return at(cyr, o - 0x400)
        if cyr is not None and o == 0x2116:
            return at(cyr, 0x50)
        if ansi is not None:
            for c in range(1, 256):
                d = bytes([c]).decode('cp437') if c >= 32 else '☺☻♥♦♣♠•◘○◙♂♀♪♫☼►◄↕‼¶§▬↨↑↓→←∟↔▲▼'[c - 1]
                if c == 127:
                    d = '⌂'
                if (c < 32 or c >= 127) and d == ch:
                    return at(ansi, c)
        if kat is not None:
            if 0xFF61 <= o < 0xFFA0:
                return at(kat, o - 0xFF60)
            if ch in KAT2:
                return at(kat, 0x42 + KAT2.index(ch))
        if o == 0xFFFD:
            return bytes(x ^ 0xFF for x in g(ord('?')))
        return BOX
    return glyph


def screen(dump):
    v = section(dump)
    layers = [v[VRAM + COMPOSER + PALETTE + 7 * i:][:7] for i in range(2)]
    video = v[VRAM]
    on = [bool(video & 0x10), bool(video & 0x20)]
    b = [i for i in range(2) if on[i] and layers[i][0] & 0x04][-1]
    base = (layers[b][2] >> 2) << 11
    return v[base:base + 80 * 480]


def find(scr, rows):
    n = len(rows[0])
    for inv in (0, 0xFF):
        want = [bytes(x ^ inv for x in r) for r in rows]
        for y in range(0, 480 - 7):
            line = scr[y * 80:(y + 1) * 80]
            for x in range(0, 81 - n):
                if line[x:x + n] == want[0] and all(scr[(y + k) * 80 + x:(y + k) * 80 + x + n] == want[k]
                                                    for k in range(1, 8)):
                    return x, y
    return None


def main():
    a = sys.argv[1:]
    cp = '--cp437' in a
    raw = '--raw' in a
    u8 = '--u8' in a
    a = [x for x in a if x not in ('--cp437', '--raw', '--u8')]
    dump, rom, texts = a[0], a[1], a[2:]
    g = rom_glyphs(rom, cp)
    ug = u8_glyphs(rom) if u8 else None
    scr = open(dump, 'rb').read()[:38400] if raw else screen(dump)
    bad = 0
    for t in texts:
        if u8:
            gl = [ug(ch) for ch in t]
            rows = [bytes(x[k] for x in gl) for k in range(8)]
        else:
            bts = t.encode('iso8859_16')
            rows = [bytes(g(c)[k] for c in bts) for k in range(8)]
        at = find(scr, rows)
        if at:
            print('ok    "%s" on the screen in the ROM\'s glyphs (card %d, row %d)' % (t, at[0], at[1]))
        else:
            print('FAIL  "%s" not on the screen in the ROM\'s glyphs' % t)
            bad = 1
    sys.exit(bad)


if __name__ == '__main__':
    main()
