#!/usr/bin/env python3
"""gate edit (DECISIONS V909): files larger than Veranda Edit's text room.
A third session in the test build (tests/edit_script.py's player records
and model; tests/check_edit.py checks what it leaves), started from a test
desktop (tests/edit_desk.c) as the shell opens a document, so it ends
where a user's would: back on the desktop.

usage: edit_toobig.py <run folder> [--stop NAME]

The files, in DOCUMENTS: TOOBIG.TXT (400,000 bytes: Edit asks the kernel
for its banks and gives them back), VAST.TXT (600,000: more than the
text's 59 banks, refused at once), HUGE.TXT (237,800 bytes, as gate edit's
first session: the largest text it loads). The session: TOOBIG.TXT opened
by the desktop: the alert ("There is not enough memory for TOOBIG.TXT"),
Return; an empty Untitled text; a line typed, saved as After.txt through
the Save dialog; VAST.TXT and TOOBIG.TXT opened through the chooser: the
alert each time, an empty text after it; HUGE.TXT opened (the banks all
given back: it loads whole), edited at its end and saved; Ctrl+Q, back to
the desktop (EDESK DONE). The console: each alert's text, in order.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from edit_script import Script, Model, state, text_of, CTRL, RET, BS, CTRL_END  # noqa: E402


def open_file(s, letter):
    s.K(ord('o'), CTRL)
    s.W(20)
    s.K(ord(letter))
    s.K(RET)


def main():
    run = sys.argv[1]
    stop = sys.argv[sys.argv.index('--stop') + 1] if '--stop' in sys.argv else None
    docs = os.path.join(run, 'DOCUMENTS')
    os.makedirs(docs, exist_ok=True)
    huge = text_of(237800, 11)
    files = {'TOOBIG.TXT': text_of(400000, 13), 'VAST.TXT': text_of(600000, 17), 'HUGE.TXT': huge}
    for n, d in files.items():
        open(os.path.join(docs, n), 'wb').write(d)
    out = {}
    console = ['EDESK OPEN TOOBIG.TXT']
    empty = Model(b'')

    s = Script()
    s.W(60)
    # the desktop opened TOOBIG.TXT: the alert, Return; an empty text
    console += ['EDIT ALERT', 'There is not enough memory for TOOBIG.TXT']
    s.stop('toobig')
    s.K(RET)
    s.W(20)
    s.L(1, state(empty, '', modified=0))
    # typed, saved as After.txt (the Save dialog: its name replaced)
    m = Model(b'')
    s.T('Typed after the alert\r')
    m.type(b'Typed after the alert\n')
    s.L(2, state(m, '', modified=1))
    s.K(ord('s'), CTRL)
    s.W(20)
    for _ in range(len('Untitled.txt')):
        s.K(BS)
    s.T('After.txt\r')
    s.L(3, state(m, 'After.txt', modified=0))
    out['DOCUMENTS/After.txt'] = bytes(m.t)
    # VAST.TXT (refused at once) and TOOBIG.TXT again, through the chooser
    open_file(s, 'v')
    console += ['EDIT ALERT', 'There is not enough memory for VAST.TXT']
    s.K(RET)
    s.W(20)
    s.L(4, state(empty, '', modified=0))
    open_file(s, 't')
    console += ['EDIT ALERT', 'There is not enough memory for TOOBIG.TXT']
    s.K(RET)
    s.W(20)
    s.L(5, state(empty, '', modified=0))
    # HUGE.TXT: every bank given back, so the largest text loads whole
    open_file(s, 'h')
    s.W(20)
    m = Model(huge)
    s.L(6, state(m, 'HUGE.TXT', modified=0))
    s.K(CTRL_END, CTRL)
    s.T('\rAFTER TOOBIG')
    m.move(len(m.t))
    m.type(b'\nAFTER TOOBIG')
    s.K(ord('s'), CTRL)
    s.L(7, state(m, 'HUGE.TXT', modified=0))
    out['DOCUMENTS/HUGE.TXT'] = bytes(m.t)
    # quit: back to the desktop
    s.K(ord('q'), CTRL)
    console += ['EDESK DONE']
    s.stop('end')
    if stop:
        s.b = s.b[:s.names[stop]] + b'W\x1eS'
    s.b += b'W\xffW\xff'                # (the desktop stops the emulator first)
    if len(s.b) > 2048:
        sys.exit('edit_toobig: the session is %d bytes (2048 at most)' % len(s.b))
    open(os.path.join(docs, 'EDIT.PLY'), 'wb').write(s.b)
    exp = {'states': s.states, 'files': {k: v.decode('latin-1') for k, v in out.items()}, 'scrap': None, 'stop': stop, 'vrf': [], 'blink': False,
           'console': console}
    json.dump(exp, open(os.path.join(run, 'expect.json'), 'w'))


if __name__ == '__main__':
    main()
