#!/usr/bin/env python3
"""gate edit (DECISIONS V833-V836): textkit's u8.c on the host (cc65's
sim65: tests/u8host/u8_test.c) against tests/edit_utf8.py's model of it.

usage: check_u8.py <u8.prg> <folder>

Each case is a file fed to the test program, which reads it as Veranda
Edit does (pieces of 1,023 bytes: sequences split between pieces), saves
it as UTF-8 and in the set, copies it whole and pastes it into a new
document; every line must be the model's: the buffer's bytes (one a
character; $81-$9F the document's own, in the order they come; past 31
kinds U+FFFD), UTF-8 byte for byte the file (but past 30 kinds), the
set with '?', the Text Scrap's text with '?', the paste with the
characters back (the new document's own slots; past the copy's first
768 '?' a '?'). Files that are not UTF-8 (a stray continuation byte, an
overlong form, a surrogate, past U+10FFFF, a sequence cut short, at the
end too) are read byte by byte.
"""
import os
import random
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from edit_utf8 import Doc, NORSK, RUSSKIY, MIXED, BOM, LATIN1  # noqa: E402

SH = 768                        # (tests/u8host/tkapp.h's TK_U8_SH)


def model(data):
    """the lines u8_test.c must print for data"""
    try:
        text = data.decode('utf-8')
        ok = not any(0xD800 <= ord(ch) < 0xE000 for ch in text)
    except UnicodeDecodeError:
        ok = False
    d = Doc()
    if ok:
        bom = text.startswith('﻿')
        doc = d.load(text[1:] if bom else text)
        utf8 = (b'\xef\xbb\xbf' if bom else b'') + d.utf8(doc)
    else:
        bom = False
        doc = data
        utf8 = d.utf8(doc)
    iso = d.iso(doc)
    # the copy: what each '?' was (a slot's code point, None a '?')
    ent, scrap = [], bytearray()
    for b in doc:
        if b < 32 and b not in (9, 10):
            continue
        if 0x81 <= b < 0x81 + len(d.tab):
            if len(ent) < SH:
                ent.append(d.tab[b - 0x81])
            scrap.append(ord('?'))
        else:
            if b == ord('?') and len(ent) < SH:
                ent.append(None)
            scrap.append(b)
    restore = any(e is not None for e in ent)
    nd, paste, k = Doc(), bytearray(), 0
    for b in scrap:
        if restore and b == ord('?'):
            e = ent[k] if k < len(ent) else None
            k += 1
            s = nd.slot(e, load=False) if e is not None else None
            paste.append(s if s else b)
        elif 0x80 <= b < 0xA0:
            paste.append(ord('?'))
        else:
            paste.append(b)
    out = {'ENC': '1' if ok else '0', 'DOC': doc.hex().upper(), 'UTF8': utf8.hex().upper(),
           'ISO': iso.hex().upper(), 'SCRAP': bytes(scrap).hex().upper(), 'PASTE': bytes(paste).hex().upper(),
           'PUTF8': nd.utf8(bytes(paste)).hex().upper()}
    if d.lost:
        out['MSG'] = "Over 30 kinds of characters are not in Veranda's set: some will save as U+FFFD."
    return out


def cases():
    big = []
    rnd = random.Random(8)
    pool = 'abc xyz\n' + 'ąćęłńóśźż' + 'åøÅØ' + 'люблю тебя' + '½€„”' + '😀中' + '\u0085�'
    for _ in range(3000):
        big.append(rnd.choice(pool))
    return [
        ('norsk', NORSK.encode('utf-8')),
        ('russkiy', RUSSKIY.encode('utf-8')),
        ('mixed', MIXED.encode('utf-8')),
        ('bom', BOM.encode('utf-8')),
        ('latin1', LATIN1),
        ('ascii', b'plain ASCII\n'),
        ('empty', b''),
        ('c1', 'C1 \u0085 and \u009f, U+FFFD �, NBSP  \n'.encode('utf-8')),
        ('big', ''.join(big).encode('utf-8')),            # (pieces split sequences)
        ('raw-big', b'x' * 1022 + 'ł'.encode('utf-8') + b'y' * 100 + b'\xff'),  # bad past a piece
        ('stray', b'a\x80b'),
        ('overlong', b'a\xc0\xafb'),
        ('overlong3', b'a\xe0\x80\xafb'),
        ('surrogate', b'a\xed\xa0\x80b'),
        ('past10ffff', b'a\xf4\x90\x80\x80b'),
        ('f5', b'a\xf5\x80\x80\x80b'),
        ('cut', b'a\xc5b'),
        ('cut-end', b'abc\xe2\x82'),
        ('questions', 'å? ø?? ?\n'.encode('utf-8')),
    ]


def main():
    prg, folder = sys.argv[1], sys.argv[2]
    os.makedirs(folder, exist_ok=True)
    bad = 0
    for name, data in cases():
        open(os.path.join(folder, name + '.in'), 'wb').write(data)
        r = subprocess.run(['sim65', prg], input=data, stdout=subprocess.PIPE)
        got = {}
        for line in r.stdout.decode('latin-1').splitlines():
            k, _, v = line.partition(' ')
            got[k] = v
        open(os.path.join(folder, name + '.out'), 'w').write(r.stdout.decode('latin-1'))
        want = model(data)
        for k, v in want.items():
            if got.get(k) != v:
                print('check_u8: %s: %s %s, want %s' % (name, k, (got.get(k) or '')[:120], v[:120]))
                bad = 1
        if 'MSG' in got and 'MSG' not in want:
            print('check_u8: %s: an unexpected message: %s' % (name, got['MSG']))
            bad = 1
    if bad:
        sys.exit(1)
    print('ok    textkit\'s u8.c on the host (sim65): %d files read, saved as UTF-8 and in the set, copied, '
          'pasted, as the model' % len(cases()))


if __name__ == '__main__':
    main()
