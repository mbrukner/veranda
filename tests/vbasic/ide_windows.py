#!/usr/bin/env python3
"""gate vb_ide: a program's windows over one another in the editor's Run
(DECISIONS V840: V780 and V781 there too).

usage: ide_windows.py overlap CARD    tests/vbasic/ui/overlap.bas, Run
       ide_windows.py break CARD      two windows, STOP, Continue, a close

Each writes its program and IDE.PLY into CARD. overlap: the program waits
at its end (DOEVENTS) so the screen is dumped while it runs; its windows
must be VeraBASIC Run's (tests/vbasic/check_overlap.py region). break: #2
over #1, STOP (the debugger's break), F6, WINDOW CLOSE #2: #2 must be gone
(check_overlap.py break).
MIT licence (LICENSE).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ide_play import Play, RET, F6  # noqa: E402

WAIT = 'DO\n  DOEVENTS\nLOOP\n'


def overlap_text():
    """overlap.bas with its END a wait"""
    src = open(os.path.join(HERE, 'ui', 'overlap.bas')).read()
    assert src.endswith('END\n')
    return src[:-len('END\n')] + WAIT


BREAK = ('OPTION INTEGER\n'
         'WINDOW #1, 2, 3, 40, 30, "One", FRAME, SHADOW\n'
         'WINDOW #2, 30, 12, 30, 24, "Two", CLOSE, FRAME, SHADOW\n'
         'STOP\n'
         'WINDOW CLOSE #2\n' + WAIT)


def main(kind, card):
    name = {'overlap': 'Overlap.bas', 'break': 'Break.bas'}[kind]
    text = overlap_text() if kind == 'overlap' else BREAK
    open(os.path.join(card, name), 'w', newline='\n').write(text)
    p = Play()
    p.W(150)
    p.ctrl('o')
    p.W(30)
    p.K(ord(name[0]))
    p.W(10)
    p.K(RET)
    p.W(40)
    p.ctrl('r')
    p.W(300)
    if kind == 'break':
        p.K(F6)                         # Continue after STOP
        p.W(200)
    p.stop()
    open(os.path.join(card, 'IDE.PLY'), 'wb').write(p.data())
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
