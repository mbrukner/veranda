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
--u8 finds the lines in the ROM's glyphs). (V1290) DVA.TXT (Russian with
two Polish lines: ISO-8859-5, the Polish letters in slots, stop 'rupl':
their ISO-8859-16 glyphs) and JAZN.TXT (Polish with a Russian line, stop
'plru'), each opened and saved byte for byte the same.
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
# (V900) all 66 Russian letters (more kinds than the 31 slots) and a pangram
ALPHABET = ('АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ\nабвгдеёжзийклмнопрстуфхцчшщъыьэюя\n'
            'Съешь же ещё этих мягких французских булок, да выпей чаю.\n')

# (V1290) mostly Russian with Polish lines (video-5's bugs.md item 4):
# ISO-8859-5's upper half, the Polish letters in slots, drawn in their
# ISO-8859-16 glyphs; and the reverse, mostly Polish with a Russian line
RUPL = ('Съешь же ещё этих мягких французских булок.\nВ чащах юга жил бы цитрус?\n'
        'Да, но фальшивый экземпляр!\nЭх, чужак, общий съём цен шляп.\nЛюблю тебя, мой край родной.\n'
        'Po polsku też: Zażółć gęślą jaźń.\nZAŻÓŁĆ GĘŚLĄ JAŹŃ.\n')
PLRU = 'Zażółć gęślą jaźń.\nPchnąć w tę łódź jeża lub ośm skrzyń fig.\nPo rosyjsku: Привет, мир!\n'

NS = 31
PIECE = 1023                    # (file.c reads 1,023 bytes at a time)


def l10(ch):
    """ISO-8859-16's byte of ch (ASCII too), None if it has none"""
    o = ord(ch)
    if o < 0x80:
        return o
    if o < 0xA0:
        return None
    try:
        return ch.encode('iso8859_16')[0]
    except UnicodeEncodeError:
        return None


def in_set(ch):
    return l10(ch) is not None


def cyr5(ch):
    """(V900) ISO-8859-5's byte of ch (ASCII too), None if it has none"""
    o = ord(ch)
    if o < 0x80:
        return o
    try:
        b = ch.encode('iso8859_5')[0]
    except UnicodeEncodeError:
        return None
    return b if b >= 0xA0 else None


class Doc:
    """a document's set (cyr: ISO-8859-5's upper half, V900) and table
    (u8.c): the slots' code points"""

    def __init__(self, cyr=False, lock=False):
        self.tab = []
        self.lost = False
        self.cyr = cyr
        self.lock = lock

    def slot(self, cp, load=True):
        if cp in self.tab:
            return 0x81 + self.tab.index(cp)
        if self.lock:
            return None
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

    def setbyte(self, ch):
        return cyr5(ch) if self.cyr else l10(ch)

    def byte(self, cp, load=True):
        """u8.c's cbyte: the set's byte, else a slot (None: none)"""
        b = self.setbyte(chr(cp))
        return b if b is not None else self.slot(cp, load)

    def char(self, b):
        """u8.c's uni: the character of the document's byte b"""
        if 0x81 <= b < 0x81 + len(self.tab):
            return chr(self.tab[b - 0x81])
        if self.cyr and b >= 0xA0:
            return bytes([b]).decode('iso8859_5')
        return bytes([b]).decode('iso8859_16')

    def load(self, text):
        out = bytearray()
        for ch in text:
            out.append(self.byte(ord(ch)))
        return bytes(out)

    def kinds(self, text):
        """the kinds of characters of text the set lacks"""
        return len({ch for ch in text if self.setbyte(ch) is None})

    def utf8(self, buf):
        return ''.join(self.char(b) for b in buf).encode('utf-8')

    def iso(self, buf):
        return bytes(ord('?') if 0x81 <= b < 0x81 + len(self.tab) else b for b in buf)


def scrap_of(d, buf):
    """(V836, V904) the Text Scrap's text of a copy of buf: a character of
    Veranda's set as its byte, any other '?'"""
    out = bytearray()
    for b in buf:
        if b < 32 and b not in (9, 10):
            continue
        if 0x81 <= b < 0x81 + len(d.tab) or (d.cyr and b >= 0xA0):
            lb = l10(d.char(b))
            out.append(lb if lb is not None else ord('?'))
        else:
            out.append(b)
    return bytes(out)


def choose(data, raw):
    """(V900, V902) u8.c's choose: True Cyrillic, False not, None not said
    (the first piece of the file past ASCII: UTF-8 lead bytes $D0 $D1
    against the others; read byte by byte, $B0-$EF against ASCII letters)"""
    bom = not raw and data.startswith(b'\xef\xbb\xbf')
    for at in range(0, len(data), PIECE):
        piece = data[at:at + PIECE]
        if at == 0 and bom:
            piece = piece[3:]
        if raw:
            if not any(c >= 0x80 for c in piece):
                continue
            na = sum(1 for c in piece if 0xB0 <= c < 0xF0)
            nb = sum(1 for c in piece if ord('a') <= (c | 0x20) <= ord('z'))
        else:
            na = sum(1 for c in piece if c in (0xD0, 0xD1))
            nb = sum(1 for c in piece if c >= 0xC2 and c not in (0xD0, 0xD1))
        if na or nb:
            return na > nb
    return None


def load_file(data, kbd=0):
    """a file as Veranda Edit reads it: (Doc, its buffer, 1 UTF-8 / 0 not,
    the text without a byte-order mark or None)"""
    try:
        text = data.decode('utf-8')
        ok = not any(0xD800 <= ord(ch) < 0xE000 for ch in text)
    except UnicodeDecodeError:
        ok = False
    if not ok:
        c = choose(data, True)
        d = Doc(cyr=bool(kbd) if c is None else c, lock=True)
        return d, bytes(data), 0, None
    if text.startswith('\ufeff'):
        text = text[1:]
    c = choose(data, False)
    cyr = bool(kbd) if c is None else c
    if Doc(cyr).kinds(text) > NS:
        cyr = not cyr                   # (V901: read again in the other set)
    d = Doc(cyr)
    return d, d.load(text), 1, text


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
             'MIXED.TXT': MIXED.encode('utf-8'), 'BOM.TXT': BOM.encode('utf-8'), 'LATIN1.TXT': LATIN1,
             'ALPHABET.TXT': ALPHABET.encode('utf-8'), 'KEYS.TXT': NORSK.encode('utf-8'),
             'DVA.TXT': RUPL.encode('utf-8'), 'JAZN.TXT': PLRU.encode('utf-8')}
    for n, d in files.items():
        open(os.path.join(run, n), 'wb').write(d)
    out = {}
    s = Script()
    s.W(60)
    s.L(1, {'line': 1, 'col': 1, 'len': 0, 'lines': 1, 'modified': 0, 'lo': 0, 'hi': 0, 'eol': 0, 'name': ''})

    # NORSK.TXT: opened as UTF-8 (å ø Å Ø in slots), saved: the same bytes
    open_file(s, 'n')
    d, buf, _, _ = load_file(files['NORSK.TXT'])
    m = Model(buf)
    assert len(d.tab) == 4 and not d.cyr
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
    d, buf, _, _ = load_file(files['RUSSKIY.TXT'])
    m = Model(buf)
    assert d.cyr and not d.tab          # (V900: ISO-8859-5's upper half)
    s.K(ESC)                            # (the status line's last message cleared)
    s.L(5, state(m, 'RUSSKIY.TXT', modified=0))
    s.stop('russian')
    s.K(ord('a'), CTRL)
    s.K(ord('c'), CTRL)
    scrap = scrap_of(d, m.t)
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
    m = Model(d.load(RUSSKIY))          # (its 11 kinds in the new document's slots)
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
    d, buf, _, _ = load_file(files['MIXED.TXT'])
    m = Model(buf)
    assert d.lost
    s.L(9, state(m, 'MIXED.TXT', modified=0))
    s.K(ord('s'), CTRL)
    out['MIXED.TXT'] = d.utf8(m.t)
    assert out['MIXED.TXT'] != files['MIXED.TXT'] and b'\xef\xbf\xbd' in out['MIXED.TXT']

    # BOM.TXT: the mark kept aside, an emoji past U+FFFF: the same bytes
    open_file(s, 'b')
    d, buf, _, _ = load_file(files['BOM.TXT'])
    m = Model(buf)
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

    # (V900) ALPHABET.TXT: all 66 Russian letters, ISO-8859-5's upper half:
    # saved byte for byte the same
    open_file(s, 'a')
    d, buf, _, _ = load_file(files['ALPHABET.TXT'])
    assert d.cyr and not d.tab
    m = Model(buf)
    s.L(13, state(m, 'ALPHABET.TXT', modified=0))
    s.stop('alphabet')
    s.K(ord('s'), CTRL)
    out['ALPHABET.TXT'] = files['ALPHABET.TXT']
    # (V905) Find: Ctrl+K in the box (the Russian layout), "БУЛОК" typed
    # on the US keys, Return: "булок" found (capitals as small letters)
    s.K(ord('f'), CTRL)
    s.W(10)
    s.K(ord('k'), CTRL)
    s.T('<EKJR')
    s.stop('find')
    s.K(RET)
    lo = ALPHABET.index('булок')
    m.move(lo)
    m.move(lo + 5, True)
    s.L(14, state(m, 'ALPHABET.TXT', modified=0))

    # (V902, V903) a new document with the Russian layout (ISO-8859-5's):
    # Russian typed; Ctrl+K twice (Latin), Norwegian composed (Ctrl+D a *,
    # a e, o /), a heart by its code (Ctrl+D U+2665 Space); Ctrl+K
    # (Russian) and more; saved as Typed.txt
    s.K(ord('n'), CTRL)
    s.W(10)
    s.T('Ghbdtn? vbh!\r')
    s.K(ord('k'), CTRL)
    s.K(ord('k'), CTRL)
    for part in ('Bl', 'Da*', 'b', 'Dae', 'rsyltet', 'Do/', 'y p', 'Da*', ' br', 'Do/', 'dskiva.\r', 'DU+2665 ', '\r'):
        if part[0] == 'D':
            s.K(ord('d'), CTRL)
            part = part[1:]
        s.T(part)
    s.K(ord('k'), CTRL)
    s.T('Z k.,k. nt,z')
    typed = 'Привет, мир!\nBlåbærsyltetøy på brødskiva.\n♥\nЯ люблю тебя'
    d = Doc(cyr=True)
    m = Model(b'')
    m.type(d.load(typed))
    assert len(d.tab) == 4              # (å æ ø ♥)
    s.L(15, state(m, '', modified=1))
    s.stop('typed')
    s.K(ord('s'), CTRL)
    s.W(20)
    for _ in range(len('Untitled.txt')):
        s.K(BS)
    s.T('Typed.txt\r')
    s.L(16, state(m, 'Typed.txt', modified=0))
    out['Typed.txt'] = typed.encode('utf-8')

    # (V901) KEYS.TXT (Norwegian: 4 slots): the 33 small letters typed with
    # the Russian layout; the 28th finds no slot: the text made ISO-8859-5's
    # there, saved as UTF-8
    open_file(s, 'k')
    s.K(CTRL_END, CTRL)
    s.T("qwertyuiop[]asdfghjkl;'zxcvbnm,.`")
    d, buf, _, _ = load_file(files['KEYS.TXT'])
    m = Model(buf)
    m.move(len(m.t))
    ru = 'йцукенгшщзхъфывапролджэячсмитьбюё'
    d.cyr = True                        # (as tocyr leaves it: its slots the Norwegian letters')
    d.tab = []
    m.t = bytearray(d.load(NORSK + ru))
    m.move(len(m.t))
    s.L(17, state(m, 'KEYS.TXT', modified=1))
    s.K(ord('s'), CTRL)
    out['KEYS.TXT'] = (NORSK + ru).encode('utf-8')

    # (V1290) DVA.TXT: Russian with Polish lines, ISO-8859-5's upper half
    # and 18 slots (ż ó ł ć ę ś ą ź ń and capitals; ISO-8859-16's glyphs):
    # saved byte for byte the same
    open_file(s, 'd')
    d, buf, _, _ = load_file(files['DVA.TXT'])
    assert d.cyr and len(d.tab) == 18
    m = Model(buf)
    s.L(18, state(m, 'DVA.TXT', modified=0))
    s.stop('rupl')
    s.K(ord('s'), CTRL)
    out['DVA.TXT'] = files['DVA.TXT']
    # JAZN.TXT: the reverse, Polish with a Russian line: ISO-8859-16, the
    # Cyrillic letters in slots (ISO-8859-5's glyphs): the same bytes
    open_file(s, 'j')
    d, buf, _, _ = load_file(files['JAZN.TXT'])
    assert not d.cyr and len(d.tab) == 7
    m = Model(buf)
    s.L(19, state(m, 'JAZN.TXT', modified=0))
    s.stop('plru')
    s.K(ord('s'), CTRL)
    out['JAZN.TXT'] = files['JAZN.TXT']

    s.stop('end')
    if stop:
        s.b = s.b[:s.names[stop]] + b'W\x1eS'
    s.b += b'W\x1eE'
    if len(s.b) > 2048:
        sys.exit('edit_utf8: the session is %d bytes (2048 at most: tests/edit_test.c)' % len(s.b))
    open(os.path.join(run, 'EDIT.PLY'), 'wb').write(s.b)
    exp = {'states': s.states, 'files': {k: v.decode('latin-1') for k, v in out.items()},
           'scrap': scrap.decode('latin-1'), 'stop': stop, 'blink': False}
    json.dump(exp, open(os.path.join(run, 'expect.json'), 'w'))


if __name__ == '__main__':
    main()
