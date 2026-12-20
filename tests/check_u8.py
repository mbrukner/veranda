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
from edit_utf8 import Doc, NS, l10, load_file, NORSK, RUSSKIY, MIXED, BOM, LATIN1, ALPHABET  # noqa: E402

SH = 768                        # (tests/u8host/tkapp.h's TK_U8_SH)


def copy_paste(d, doc):
    """the copy (u8_cput: a character of the set as its byte, ISO-8859-5's
    too, any other '?', what each was kept) and its paste into a new
    document (u8_pin; V901: made Cyrillic first if the copy's Cyrillic
    letters would not fit in its slots)"""
    ent, scrap, cyr = [], bytearray(), set()
    for b in doc:
        if b < 32 and b not in (9, 10):
            continue
        if 0x81 <= b < 0x81 + len(d.tab) or (d.cyr and b >= 0xA0):
            ch = d.char(b)
            lb = l10(ch)
            if lb is not None:
                scrap.append(lb)
                continue
            if b >= 0xA0:
                cyr.add(b)
            if len(ent) < SH:
                ent.append(ord(ch))
            scrap.append(ord('?'))
        else:
            if b == ord('?') and len(ent) < SH:
                ent.append(None)
            scrap.append(b)
    restore = any(e is not None for e in ent)
    nd, paste, k = Doc(), bytearray(), 0
    if restore and cyr and len(nd.tab) + len(cyr) > NS:
        nd.cyr = True
    for b in scrap:
        if restore and b == ord('?'):
            e = ent[k] if k < len(ent) else None
            k += 1
            s = nd.byte(e, load=False) if e is not None else None
            paste.append(s if s else b)
        elif 0x80 <= b < 0xA0:
            paste.append(ord('?'))
        elif b >= 0xA0 and nd.cyr:
            s = nd.byte(ord(bytes([b]).decode('iso8859_16')), load=False)
            paste.append(s if s else ord('?'))
        else:
            paste.append(b)
    return bytes(scrap), bytes(paste), nd


def model(data):
    """the lines u8_test.c must print for data"""
    d, doc, ok, text = load_file(data)
    if ok:
        bom = data.startswith(b'\xef\xbb\xbf')
        utf8 = (b'\xef\xbb\xbf' if bom else b'') + d.utf8(doc)
    else:
        utf8 = d.utf8(doc)
    iso = d.iso(doc)
    scrap, paste, nd = copy_paste(d, doc)
    out = {'ENC': '1' if ok else '0', 'CYR': '1' if d.cyr else '0', 'DOC': doc.hex().upper(),
           'UTF8': utf8.hex().upper(), 'ISO': iso.hex().upper(), 'SCRAP': scrap.hex().upper(),
           'PASTE': paste.hex().upper(), 'PUTF8': nd.utf8(paste).hex().upper()}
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
        # (V900, V901) Cyrillic: 66 letters, in ISO-8859-5 (byte by byte), more
        # Polish than Russian in the first piece but 66 Cyrillic kinds (read again)
        ('alphabet', ALPHABET.encode('utf-8')),
        ('iso5', ALPHABET.encode('iso8859_5')),
        ('pl-ru', ('zażółć gęślą jaźń ' * 10 + '\n' + ALPHABET).encode('utf-8')),
        ('bom-ru', ('\ufeff' + 'x' * 1100 + ALPHABET).encode('utf-8')),
    ]


CTRL, ESC, RET = 2, 0x1B, 13
FIELD = 0x80                    # (the key for Find's field)
KEYS = "qwertyuiop[]asdfghjkl;'zxcvbnm,.`"
RU = 'йцукенгшщзхъфывапролджэячсмитьбюё'
LATIN = 'ąćęłńóśźżĄĆĘŁŃÓŚŹŻäöüßÄÖÜéèêàçÀÉ'     # (32 kinds ISO-8859-5 lacks)


def k(text, mods=0):
    out = bytearray()
    for ch in text:
        out += bytes([ord(ch) if isinstance(ch, str) else ch, mods])
    return bytes(out)


def ctrl(letter, mods=0):
    return bytes([ord(letter) & 0x1F, CTRL | mods])


def compose(seq, mods=0):
    return ctrl('d', mods) + k(seq, mods)


def keycases():
    """(V902-V905) keys typed through u8key.c and u8.c: (name, layout,
    the file read first, the keys, what the text must save as (UTF-8),
    Cyrillic, Find's field's bytes or None, the status lines that must come)"""
    return [
        ('ru-typed', 1, b'', k('Ghbdtn? vbh!') + k([RET]) + ctrl('k') + ctrl('k') + k('ok') + k([0xB3, 0xA1]),
         'Привет, мир!\nokłĄ', 1, None, []),
        ('cycle', 0, b'', ctrl('k') + k('ntcn') + ctrl('k') + k("s]'\\") + ctrl('k') + k('ok'),
         'тестіїєґok', 0, None, []),
        ('compose', 0, b'', compose('a*') + compose('o/') + compose('AE') + compose('"u') + compose('ss')
         + compose('U+20AC ') + compose('u+1F600') + k([RET]) + compose('<<') + compose('xq') + compose('/L')
         + ctrl('d') + k([ESC]) + k('.'),
         'åøÆüß€😀«Ł.', 0, None, ['No such character']),
        ('convert', 0, NORSK.encode('utf-8'), ctrl('k') + k(KEYS), NORSK + RU, 1, None, ['UNDO CLEARED']),
        ('noconvert', 0, LATIN.encode('utf-8'), ctrl('k') + k(KEYS), LATIN + RU[:31], 0, None,
         ['No room for another kind of character']),
        ('field', 1, b'', k('vbh') + k('vbh', FIELD) + compose('o/', FIELD) + ctrl('k', FIELD) + k('x', FIELD),
         'мир', 1, 'мирч'.encode('iso8859_5')[:3] + b'\x81' + 'ч'.encode('iso8859_5'), []),
    ]


def run_keys():
    bad = 0
    for name, kbd, f, keys, want, cyr, field, msgs in keycases():
        data = b'\xff\xfeKEYS' + bytes([kbd, len(f) & 255, len(f) >> 8]) + f + keys
        r = subprocess.run(['sim65', PRG], input=data, stdout=subprocess.PIPE)
        out = r.stdout.decode('latin-1')
        open(os.path.join(FOLDER, 'keys-' + name + '.out'), 'w').write(out)
        got = {}
        for line in out.splitlines():
            a, _, v = line.partition(' ')
            got.setdefault(a, v)
        w = {'CYR': str(cyr), 'UTF8': want.encode('utf-8').hex().upper()}
        if field is not None:
            w['FIELD'] = field.hex().upper()
        for a, v in w.items():
            if got.get(a) != v:
                print('check_u8: keys %s: %s %s, want %s' % (name, a, (got.get(a) or '')[:120], v[:120]))
                bad = 1
        for m in msgs:
            if m not in out:
                print('check_u8: keys %s: no %r' % (name, m))
                bad = 1
    return bad


PRG = FOLDER = None


def main():
    global PRG, FOLDER
    prg, folder = PRG, FOLDER = sys.argv[1], sys.argv[2]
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
    bad |= run_keys()
    if bad:
        sys.exit(1)
    print('ok    textkit\'s u8.c on the host (sim65): %d files read, saved as UTF-8 and in the set, copied, '
          'pasted, as the model' % len(cases()))
    print('ok    (V900-V905) %d typing sessions: Russian and Ukrainian layouts, composing, a text made Cyrillic '
          '(and one not), Find\'s field' % len(keycases()))


if __name__ == '__main__':
    main()
