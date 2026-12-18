#!/usr/bin/env python3
"""gate edit (DECISIONS V833-V836, GitHub issue 8): UTF-8 files with
characters Veranda's set (ISO-8859-16) lacks, in Veranda Edit's test
build. A second session (tests/edit_script.py's player records and
model; tests/check_edit.py checks what it leaves).

usage: edit_utf8.py <run folder> [--stop NAME]

The files: NORSK.TXT ("norsk bokmål": å ø Å Ø, which the set lacks, and
æ, which it has), RUSSKIY.TXT ("люблю тебя"), MIXED.TXT (more kinds of
characters the set lacks than the 31 slots: Greek, Cyrillic, CJK, emoji),
BOM.TXT (a byte-order mark, an emoji past U+FFFF, CJK), LATIN1.TXT (not
UTF-8: é, å and a $85 as single bytes). The session: each opened through
the chooser and saved at once (Ctrl+S): byte for byte the same file
(MIXED.TXT: its characters past the 30th saved as U+FFFD, after the
alert, which Return closes); NORSK.TXT saved again in the set (Ctrl+E,
Save as: '?' for å ø); RUSSKIY.TXT selected whole, copied and pasted at
its end, saved (the text twice, UTF-8; the Text Scrap has '?' for its
letters); a new document, the copy pasted (the letters back: the new
document's own slots), saved as Paste.txt (UTF-8); the copy pasted into
LATIN1.TXT, a text read byte by byte: '?' there. The 'L' states: the
buffer's bytes as u8.c makes them (model below: one byte a character, a
slot $81-$9F for each kind the set lacks, in the order they come).
The stops 'norsk' and 'russian' are the screenshots (tests/check_l10_text.py
--u8 finds the lines in the ROM's glyphs).
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from edit_script import Script, Model, state, CTRL, SHIFT, RET, BS, ESC, CTRL_END  # noqa: E402

NORSK = 'Jeg snakker norsk bokmål.\nBlåbærsyltetøy på brødskiva.\nÅ, Ø og Æ.\n'
RUSSKIY = 'Я люблю тебя\nПривет, мир!\n'
MIXED = ('Ελληνικά: αβγδεζηθικλμνξοπρστυφχψω\n'
         'Русский: жщъыьэюя ЖЩЪЫЬЭЮЯ\n'
         '中文 日本語 😀 🎉 ✓\n')
BOM = '﻿BOM: 😀 中文 ½ ø\n'
LATIN1 = b'caf\xe9 \xe5 \x85 ok\n'

NS = 31


def in_set(ch):
    o = ord(ch)
    if o < 0x80:
        return True
    if o < 0xA0:
        return False
    try:
        ch.encode('iso8859_16')
        return True
    except UnicodeEncodeError:
        return False


class Doc:
    """a document's table (u8.c): the slots' code points"""

    def __init__(self):
        self.tab = []
        self.lost = False

    def slot(self, cp, load=True):
        if cp in self.tab:
            return 0x81 + self.tab.index(cp)
        if len(self.tab) < NS:
            self.tab.append(cp)
            return 0x80 + len(self.tab)
        if not load:
            return None
        self.lost = True
        if 0xFFFD in self.tab:
            return 0x81 + self.tab.index(0xFFFD)
        self.tab[NS - 1] = 0xFFFD
        return 0x81 + NS - 1

    def load(self, text):
        out = bytearray()
        for ch in text:
            out += ch.encode('iso8859_16') if in_set(ch) else bytes([self.slot(ord(ch))])
        return bytes(out)

    def utf8(self, buf):
        s = ''
        for b in buf:
            if 0x81 <= b < 0x81 + len(self.tab):
                s += chr(self.tab[b - 0x81])
            else:
                s += bytes([b]).decode('iso8859_16')
        return s.encode('utf-8')

    def iso(self, buf):
        return bytes(ord('?') if 0x81 <= b < 0x81 + len(self.tab) else b for b in buf)


def open_file(s, letter):
    s.K(ord('o'), CTRL)
    s.W(20)
    s.K(ord(letter))
    s.K(RET)
    s.W(10)


def main():
    run = sys.argv[1]
    stop = sys.argv[sys.argv.index('--stop') + 1] if '--stop' in sys.argv else None
    os.makedirs(os.path.join(run, 'VERANDA', '.SYSTEM'), exist_ok=True)
    files = {'NORSK.TXT': NORSK.encode('utf-8'), 'RUSSKIY.TXT': RUSSKIY.encode('utf-8'),
             'MIXED.TXT': MIXED.encode('utf-8'), 'BOM.TXT': BOM.encode('utf-8'), 'LATIN1.TXT': LATIN1}
    for n, d in files.items():
        open(os.path.join(run, n), 'wb').write(d)
    out = {}
    s = Script()
    s.W(60)
    s.L(1, {'line': 1, 'col': 1, 'len': 0, 'lines': 1, 'modified': 0, 'lo': 0, 'hi': 0, 'eol': 0, 'name': ''})

    # NORSK.TXT: opened as UTF-8 (å ø Å Ø in slots), saved: the same bytes
    open_file(s, 'n')
    d = Doc()
    m = Model(d.load(NORSK))
    assert len(d.tab) == 4
    s.L(2, state(m, 'NORSK.TXT', modified=0))
    s.stop('norsk')
    s.K(ord('s'), CTRL)
    s.L(3, state(m, 'NORSK.TXT', modified=0))
    out['NORSK.TXT'] = files['NORSK.TXT']
    # in the set (Ctrl+E), Save as: '?' for what it lacks
    s.K(ord('e'), CTRL)
    s.K(ord('s'), CTRL | SHIFT)
    s.W(20)
    for _ in range(len('NORSK.TXT')):
        s.K(BS)
    s.T('Norsk ISO.txt\r')
    s.L(4, state(m, 'Norsk ISO.txt', modified=0))
    out['Norsk ISO.txt'] = d.iso(m.t)

    # RUSSKIY.TXT: all of it copied, pasted at its end, saved (UTF-8)
    open_file(s, 'r')
    d = Doc()
    m = Model(d.load(RUSSKIY))
    s.K(ESC)                            # (the status line's last message cleared)
    s.L(5, state(m, 'RUSSKIY.TXT', modified=0))
    s.stop('russian')
    s.K(ord('a'), CTRL)
    s.K(ord('c'), CTRL)
    scrap = d.iso(m.t)
    s.K(CTRL_END, CTRL)
    s.K(ord('v'), CTRL)
    m.move(len(m.t))
    m.type(bytes(m.t))
    s.K(ord('s'), CTRL)
    s.L(6, state(m, 'RUSSKIY.TXT', modified=0))
    out['RUSSKIY.TXT'] = (RUSSKIY * 2).encode('utf-8')

    # a new document: the copy pasted (its own slots), saved as Paste.txt
    s.K(ord('n'), CTRL)
    s.W(10)
    s.K(ord('v'), CTRL)
    d = Doc()
    m = Model(d.load(RUSSKIY))
    m.move(len(m.t))
    s.L(7, state(m, '', modified=1))
    s.K(ord('s'), CTRL)
    s.W(20)
    for _ in range(len('Untitled.txt')):
        s.K(BS)
    s.T('Paste.txt\r')
    s.L(8, state(m, 'Paste.txt', modified=0))
    out['Paste.txt'] = RUSSKIY.encode('utf-8')

    # MIXED.TXT: more kinds than the slots: the alert (Return), saved:
    # past the 30th, U+FFFD
    open_file(s, 'm')
    s.K(RET)
    s.W(10)
    d = Doc()
    m = Model(d.load(MIXED))
    assert d.lost
    s.L(9, state(m, 'MIXED.TXT', modified=0))
    s.K(ord('s'), CTRL)
    out['MIXED.TXT'] = d.utf8(m.t)
    assert out['MIXED.TXT'] != files['MIXED.TXT'] and b'\xef\xbf\xbd' in out['MIXED.TXT']

    # BOM.TXT: the mark kept aside, an emoji past U+FFFF: the same bytes
    open_file(s, 'b')
    d = Doc()
    m = Model(d.load(BOM[1:]))
    s.L(10, state(m, 'BOM.TXT', modified=0))
    s.K(ord('s'), CTRL)
    out['BOM.TXT'] = files['BOM.TXT']

    # LATIN1.TXT: not UTF-8, byte by byte; the copy pasted there: '?'
    open_file(s, 'l')
    m = Model(LATIN1)
    s.L(11, state(m, 'LATIN1.TXT', modified=0))
    s.K(CTRL_END, CTRL)
    s.K(ord('v'), CTRL)
    m.move(len(m.t))
    m.type(scrap)
    s.K(ord('s'), CTRL)
    s.L(12, state(m, 'LATIN1.TXT', modified=0))
    out['LATIN1.TXT'] = bytes(m.t)

    s.stop('end')
    if stop:
        s.b = s.b[:s.names[stop]] + b'W\x1eS'
    s.b += b'W\x1eE'
    if len(s.b) > 1280:
        sys.exit('edit_utf8: the session is %d bytes (1280 at most: tests/edit_test.c)' % len(s.b))
    open(os.path.join(run, 'EDIT.PLY'), 'wb').write(s.b)
    exp = {'states': s.states, 'files': {k: v.decode('latin-1') for k, v in out.items()},
           'scrap': scrap.decode('latin-1'), 'stop': stop, 'blink': False}
    json.dump(exp, open(os.path.join(run, 'expect.json'), 'w'))


if __name__ == '__main__':
    main()
