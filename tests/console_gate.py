#!/usr/bin/env python3
"""gate console (DECISIONS V409): Veranda Console's scripted sessions and
what they must leave (tools/gate_console.sh).

usage: console_gate.py script <session> <card>     the card's files and CON.PLY
       console_gate.py check <session> <console.txt> [<card folder or sd.img>]

The player (tests/edit_play.s, the console's test build) types the keys of
CON.PLY; the console's test build logs every finished line ("VB| ...": its
own and the runtime's) and, at each 'L' n, "CON STATE n folder |line| cursor
view selection busy" and the rows shown. check finds the expected lines in
order in the log, the states, and the files on the card.

Sessions:
  basic   BASIC at once: PRINT, variables kept from line to line, a FOR loop
          on one line, a numbered program typed, LIST, RUN (its variables
          after it), a line deleted, SAVE (the file checked), NEW, LOAD,
          errors without "in line 1", Polish letters, HELP's first lines
  keys    the history (Up twice), Tab's completion of a file and of a
          folder, Ctrl+C stopping a loop (its variable kept), a row
          selected with the pointer, Copy (Ctrl+C) and Paste (Ctrl+V): the
          pasted line runs, PgUp's view back and End
  files   (an SD card image) DIR, DIR *.tmp /W, MD, CD, COPY (to a name, into
          a folder, from a folder with a long name), REN, TYPE, DEL with a
          wildcard, RD (not empty, then empty), the X16's DOS"$",
          DOS"CD:", @CD:.., DOS"MD:", DOS"C:", DOS"R:", DOS"S:", @ (the
          status), @$, a .BAT script by its name, CLS, DIR; the image
          afterwards
  help    HELP and HELP DIR (the screenshot's)
  aside   (2 MB, the test desktop) a variable set, a line half typed,
          Alt+Tab: the desktop brings the console back, the line as it
          was, Return: the variable's value
  wins    (V681, V684, V685) DATE (the emulator's -rtc: this century), RUN
          of a program with its own window (Wins.bas), then CD ..: the end
          at once (wins.png: the console's rows drawn again after the
          window, the status bar's folder "/"; the gate looks at its pixels)

MIT licence (LICENSE)."""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'vbasic'))
from ide_play import Play, RET, TAB, ESC, UP, PGUP, END, ALT, CTRL  # noqa: E402

POLISH = 'Zażółć gęślą jaźń'
POL = POLISH.encode('iso8859_16')
HERE = os.path.dirname(os.path.abspath(__file__))


def line(p, s, w=40):
    p.T(s + '\n')
    p.W(w)


def script(session, card):
    p = Play()
    p.W(150)
    os.makedirs(os.path.join(card, 'DOCUMENTS'), exist_ok=True)
    docs = os.path.join(card, 'DOCUMENTS')
    open(os.path.join(docs, 'hello.txt'), 'w').write('hello world\n')
    if session == 'basic':
        open(os.path.join(docs, 'polski.txt'), 'w', encoding='utf-8').write(POLISH + '\n')
        open(os.path.join(docs, 'Polski.bas'), 'wb').write(b'10 PRINT "' + POL + b'"\n')
        line(p, 'PRINT 2+2')
        line(p, 'A$="Veranda": B=7')
        line(p, 'PRINT A$; B*6')
        line(p, 'FOR I=1 TO 5: PRINT I;: NEXT')
        for s in ('10 FOR I=1 TO 3', '20 PRINT "LINE";I', '30 NEXT', '40 S=I*100'):
            line(p, s, 10)
        line(p, 'LIST')
        line(p, 'RUN', 60)
        line(p, 'PRINT S')
        line(p, 'SAVE "Count test"')
        line(p, '20')
        line(p, 'LIST')
        line(p, 'NEW')
        line(p, 'LIST')
        line(p, 'LOAD "Count test"')
        line(p, 'LIST')
        line(p, 'PRINT 1/0')
        line(p, 'PRINT "x" +')
        p.T(b'PRINT "' + POL + b'"\r')       # (typed: the line comes back as the keys gave it)
        p.W(40)
        line(p, 'TYPE polski.txt')         # (UTF-8 into Veranda's set)
        line(p, 'RUN "Polski"', 60)       # (a .bas in the set)
        line(p, 'MEM')
        p.L(1)
        p.W(20)
        p.stop()
    elif session == 'keys':
        line(p, 'PRINT 2+2')
        line(p, 'PRINT 3+3')
        p.K(UP)
        p.K(UP)
        p.L(1)
        p.K(RET)
        p.W(40)
        p.T('TYPE hel')
        p.K(TAB)
        p.L(2)
        p.K(RET)
        p.W(30)
        p.T('CD /DOC')
        p.K(TAB)
        p.L(3)
        p.K(ESC)
        line(p, 'N=0: DO: N=N+1: LOOP', 90)
        p.ctrl('c')
        p.W(40)
        line(p, 'PRINT N>0')
        line(p, 'ECHO PRINT 7*6', 20)
        # the rows so far: 2 of the banner, then each line and its output
        row = 2 + 6 * 2 + 1
        y = (4 + row) * 8 + 3
        p.P(200, y)
        p.b += b'D'
        p.W(4)
        p.b += b'U'
        p.W(10)
        p.L(4)
        p.ctrl('c')
        p.W(20)
        p.ctrl('v')
        p.W(20)
        p.K(RET)
        p.W(60)
        line(p, 'CLS', 20)
        p.K(PGUP)
        p.L(5)
        p.K(END)
        p.L(6)
        p.W(20)
        p.stop()
    elif session == 'wins':
        open(os.path.join(docs, 'Wins.bas'), 'w').write(
            'WINDOW #1, 10, 6, 60, 40, "Wins", STATUS 2\nWINDOW USE #1\nTEXT 80, 27, "A window."\n'
            'FOR i = 1 TO 200: NEXT\nEND\n')
        line(p, 'PRINT "Before the window"')
        line(p, 'DATE')
        line(p, 'RUN "Wins"', 150)
        p.W(60)
        p.L(1)
        line(p, 'CD ..', 10)
        p.L(2)
        p.stop()
    elif session == 'overlap':
        # (V840) overlap.bas's windows as VeraBASIC Run draws them; dumped
        # while it waits at its end (tests/vbasic/check_overlap.py region)
        from ide_windows import overlap_text
        open(os.path.join(docs, 'Overlap.bas'), 'w').write(overlap_text())
        line(p, 'RUN "Overlap"', 300)
        p.stop()
    elif session == 'files':
        os.makedirs(os.path.join(docs, 'Old letters'), exist_ok=True)
        open(os.path.join(docs, 'Old letters', 'Letter to Anna.txt'), 'w').write('Dear Anna,\nthe veranda is ready.\n')
        open(os.path.join(docs, 'junk.tmp'), 'w').write('x' * 300)
        open(os.path.join(docs, 'junk2.tmp'), 'w').write('y' * 30)
        open(os.path.join(docs, 'hi.bat'), 'w').write('ECHO OFF\nECHO from the script\nPRINT 6*7\n')
        for s in ('DIR', 'DIR *.tmp /W', 'MD Projects', 'CD Projects', 'COPY ../hello.txt .',
                  'COPY ../hello.txt "Copy of hello.txt"', 'REN "Copy of hello.txt" renamed.txt',
                  'TYPE renamed.txt', 'CD ..', 'COPY "Old letters/Letter to Anna.txt" Projects',
                  'DEL *.tmp', 'RD Projects', 'MD Empty', 'RD Empty', 'DOS"$"', 'DOS"CD:Projects"',
                  '@CD:..', 'DOS"MD:XFOLDER"', 'DOS"C:copy2.txt=hello.txt"', 'DOS"R:moved.txt=copy2.txt"',
                  'DOS"S:moved.txt"', '@', 'DOS"RD:XFOLDER"', '@$'):
            line(p, s, 30)
        line(p, 'hi', 80)
        line(p, 'CLS', 20)
        line(p, 'DIR', 40)
        p.L(1)
        p.W(20)
        p.stop()
    elif session == 'help':
        line(p, 'HELP', 30)
        line(p, 'HELP DIR', 30)
        p.W(20)
        p.stop()
    elif session == 'aside':
        line(p, 'A=5')
        p.T('PRINT A')
        p.L(1)
        p.K(TAB, ALT)
        p.W(150)
        p.L(2)
        p.K(RET)
        p.W(40)
        p.L(3)
        p.stop()
    else:
        sys.exit('console_gate: no session %s' % session)
    open(os.path.join(card, 'CON.PLY'), 'wb').write(p.data())


# ------------------------------------------------------------------ checks
def text(b):
    """the emulator's echo writes a byte above $7F as its Latin-1 character in
    UTF-8: the console's bytes back, read as Veranda's set (ISO-8859-16)"""
    u = b.decode('utf-8', errors='replace')
    return bytes(ord(c) if ord(c) < 256 else 63 for c in u).decode('iso8859_16')


def log_lines(path):
    t = open(path, 'rb').read().replace(b'\r', b'\n')
    out = []
    for ln in t.split(b'\n'):
        i = ln.find(b'VB| ')
        if i >= 0:
            out.append(('VB', text(ln[i + 4:]).rstrip()))
            continue
        i = ln.find(b'CON STATE ')
        if i >= 0:
            out.append(('ST', text(ln[i + 10:])))
            continue
        i = ln.find(b'CON ROW ')
        if i >= 0:
            out.append(('ROW', text(ln[i + 8:])))
            continue
        for k in (b'DESK RESUME', b'TASK ASIDE', b'TASK BACK', b'HUNG', b'PANIC'):
            if k in ln:
                out.append(('K', k.decode()))
    return out


class Seq:
    def __init__(self, lines):
        self.l = lines
        self.i = 0
        self.errs = []

    def want(self, s, exact=False, kind='VB'):
        for j in range(self.i, len(self.l)):
            k, t = self.l[j]
            if k == kind and ((t == s) if exact else (s in t)):
                self.i = j + 1
                return t
        self.errs.append('not found after line %d: %r' % (self.i, s))
        return None

    def block(self, ss, upto):
        """every one of ss in the lines from here to the next line with upto"""
        j = self.i
        seen = []
        while j < len(self.l):
            k, t = self.l[j]
            if k == 'VB' and upto in t:
                break
            if k == 'VB':
                seen.append(t)
            j += 1
        for x in ss:
            if not any(x in t for t in seen):
                self.errs.append('not in the lines after %d: %r' % (self.i, x))
        self.i = j

    def none(self, s, upto):
        """s nowhere between here and the line upto"""
        j = self.i
        while j < len(self.l) and not (self.l[j][0] == 'VB' and upto in self.l[j][1]):
            if self.l[j][0] == 'VB' and s in self.l[j][1]:
                self.errs.append('found: %r (line %d)' % (self.l[j][1], j))
            j += 1

    def state(self, n):
        for j in range(self.i, len(self.l)):
            k, t = self.l[j]
            if k == 'ST' and t.split(' ')[0] == str(n):
                self.i = j + 1
                m = re.match(r'(\d+) (\S+) \|(.*)\| (\d+) (\d+) (\d+) (\d+)$', t)
                if not m:
                    self.errs.append('state %d: %r' % (n, t))
                    return None
                return m.groups()
        self.errs.append('no state %d' % n)
        return None


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def ok(msg):
    print('ok    ' + msg)


def vcard(img, *a):
    return subprocess.run([sys.executable, '-I', '-B', os.path.join(HERE, '..', 'tools', 'vcard.py')] + list(a) + [],
                          capture_output=True, text=True)


def check(session, console, where=None):
    L = log_lines(console)
    for k, t in L:
        if k == 'K' and t in ('HUNG', 'PANIC'):
            fail('%s: %s' % (session, t))
    s = Seq(L)
    P = '/DOCUMENTS> '
    if session == 'basic':
        s.want(P + 'PRINT 2+2', True)
        s.want(' 4', True)
        s.want(P + 'PRINT A$; B*6', True)
        s.want('Veranda 42', True)
        s.want(' 1  2  3  4  5', True)
        s.want(P + 'LIST', True)
        for t in ('10 FOR I=1 TO 3', '20 PRINT "LINE";I', '30 NEXT', '40 S=I*100'):
            s.want(t, True)
        s.want(P + 'RUN', True)
        for t in ('LINE 1', 'LINE 2', 'LINE 3'):
            s.want(t, True)
        s.want(P + 'PRINT S', True)
        s.want(' 400', True)
        s.want('Saved Count test.bas (', False)
        s.want(P + 'LIST', True)
        s.want('10 FOR I=1 TO 3', True)
        s.want('30 NEXT', True)
        s.want(P + 'NEW', True)
        s.want(P + 'LIST', True)
        s.want(P + 'LOAD "Count test"', True)
        s.want('Loaded Count test.bas: 4 lines.', True)
        s.want(P + 'LIST', True)
        s.want('20 PRINT "LINE";I', True)
        s.want(P + 'PRINT 1/0', True)
        s.want('Error 11, Division by zero', False)
        s.want(P + 'PRINT "x" +', True)
        s.want('Error', False)
        t = s.want(P + 'PRINT "', False)
        if t and s.want(t[len(P) + 7:-1], True) is None:
            s.errs.append('the typed letters did not come back')
        s.want(P + 'TYPE polski.txt', True)
        s.want(POLISH, True)
        s.want(P + 'RUN "Polski"', True)
        s.want(POLISH, True)
        s.want(P + 'MEM', True)
        s.want('RAM banks for programs: ', False)
        if s.errs:
            fail('basic: ' + '; '.join(s.errs))
        # ", in line 1" left out of a line's own error
        for k, t in L:
            if k == 'ROW' and ('in line 1' in t):
                fail('basic: a line\'s error shows "in line 1": %r' % t)
        got = open(os.path.join(where, 'DOCUMENTS', 'Count test.bas'), 'rb').read()
        want = b'10 FOR I=1 TO 3\n20 PRINT "LINE";I\n30 NEXT\n40 S=I*100\n'
        if got != want:
            fail('basic: Count test.bas is %r' % got)
        ok('basic: PRINT 2+2, variables kept from line to line (A$, B), FOR on one line, a program typed, '
           'LIST, RUN, its variable after it (S = 400), a line deleted, SAVE (the file as typed), NEW, LOAD, '
           'errors (no "in line 1"), Polish letters (%s), MEM' % POLISH)
    elif session == 'keys':
        st = s.state(1)
        if st and st[2] != 'PRINT 2+2':
            s.errs.append('Up twice: %r' % st[2])
        s.want(P + 'PRINT 2+2', True)
        s.want(' 4', True)
        st = s.state(2)
        if st and st[2] != 'TYPE hello.txt':
            s.errs.append('Tab: %r' % st[2])
        s.want('hello world', True)
        st = s.state(3)
        if st and st[2] != 'CD /DOCUMENTS/':
            s.errs.append('Tab on a folder: %r' % st[2])
        s.want(P + 'N=0: DO: N=N+1: LOOP', True)
        s.want('Stopped', False)
        s.want(P + 'PRINT N>0', True)
        s.want('-1', True)
        s.want('PRINT 7*6', True)
        st = s.state(4)
        if st and st[5] != '1':
            s.errs.append('the row not selected: %r' % (st,))
        s.want(P + 'PRINT 7*6', True)
        s.want(' 42', True)
        st = s.state(5)
        if st and st[4] == '0':
            s.errs.append('PgUp: no view back')
        st = s.state(6)
        if st and st[4] != '0':
            s.errs.append('End: not back')
        if s.errs:
            fail('keys: ' + '; '.join(s.errs))
        ok('keys: Up twice brings "PRINT 2+2" back, Tab completes "hel" to hello.txt and "/DOC" to /DOCUMENTS/, '
           'Ctrl+C stops DO ... LOOP ("Stopped", N kept), a row selected with the pointer, Copy and Paste: '
           'the pasted "PRINT 7*6" runs (42), PgUp shows the scrollback, End goes back')
    elif session == 'files':
        s.want(P + 'DIR', True)
        s.want(' Folder of /DOCUMENTS', True)
        s.block([' hello.txt', '<DIR>          Old letters', '   300 junk.tmp', '1 folder ', ' KB free'], P)
        for t, ex in ((P + 'DIR *.tmp /W', True), ('junk.tmp          junk2.tmp', False),
                      (P + 'CD Projects', True), ('/DOCUMENTS/Projects> COPY ../hello.txt .', True),
                      ('1 file copied.', False), ('1 file copied.', False), ('hello world', True),
                      ('/DOCUMENTS/Projects> CD ..', True), ('1 file copied.', False),
                      ('2 files deleted.', True), ('The folder could not be removed (it must be empty).', True),
                      (P + 'DOS"$"', True), ('0 "/DOCUMENTS"', True), ('"Projects" DIR', False),
                      (P + 'DOS"CD:Projects"', True), ('00, OK,00,00', True), ('/DOCUMENTS/Projects> @CD:..', True),
                      ('00, OK,00,00', True), (P + 'DOS"MD:XFOLDER"', True), ('00, OK,00,00', True),
                      (P + 'DOS"C:copy2.txt=hello.txt"', True), ('00, OK,00,00', True),
                      (P + 'DOS"R:moved.txt=copy2.txt"', True), ('00, OK,00,00', True),
                      (P + 'DOS"S:moved.txt"', True), ('01, FILES SCRATCHED,01,00', True),
                      (P + '@', True), ('01, FILES SCRATCHED,00,00', True), (P + 'DOS"RD:XFOLDER"', True),
                      (',00,00', False), (P + '@$', True), (P + 'hi', True), ('from the script', True),
                      (' 42', True), (P + 'DIR', True), (' Folder of /DOCUMENTS', True)):
            s.want(t, ex)
        if s.errs:
            fail('files: ' + '; '.join(s.errs))
        # the last DIR: no junk, no XFOLDER, Empty or moved.txt
        last = [t for k, t in L if k == 'VB']
        i = max(j for j, t in enumerate(last) if t == ' Folder of /DOCUMENTS')
        tail = '\n'.join(last[i:])
        for bad in ('junk', 'XFOLDER', 'Empty', 'moved.txt', 'copy2.txt'):
            if bad in tail:
                fail('files: the last DIR still lists %s' % bad)
        for good in ('Projects', 'Old letters', 'hello.txt', 'hi.bat'):
            if good not in tail:
                fail('files: the last DIR lacks %s' % good)
        if where and where.endswith('.img'):
            r = vcard(where, 'ls', where)
            ls = r.stdout
            for need in ('DOCUMENTS/Projects/hello.txt', 'DOCUMENTS/Projects/renamed.txt',
                         'DOCUMENTS/Projects/Letter to Anna.txt', 'DOCUMENTS/hello.txt'):
                if need not in ls:
                    fail('files: %s is not on the image:\n%s' % (need, ls))
            for gone in ('junk.tmp', 'junk2.tmp', 'copy2.txt', 'moved.txt', 'Copy of hello.txt'):
                if gone in ls:
                    fail('files: %s is still on the image' % gone)
            out = os.path.join(os.path.dirname(where), 'renamed.txt')
            vcard(where, 'get', where, 'DOCUMENTS/Projects/renamed.txt', out)
            if open(out, 'rb').read() != b'hello world\n':
                fail('files: renamed.txt on the image is not hello.txt\'s copy')
            out = os.path.join(os.path.dirname(where), 'anna.txt')
            vcard(where, 'get', where, 'DOCUMENTS/Projects/Letter to Anna.txt', out)
            if open(out, 'rb').read() != b'Dear Anna,\nthe veranda is ready.\n':
                fail('files: the letter\'s copy differs')
        ok('files: DIR (long names, sizes, dates, folders), DIR *.tmp /W, MD, CD, COPY to a name, into a folder '
           'and from a long-named folder, REN, TYPE, DEL *.tmp, RD refused then done, DOS"$", DOS"CD:", '
           '@CD:.., DOS"MD:", DOS"C:", DOS"R:", DOS"S:", @, DOS"RD:", @$, a .BAT script by its name (ECHO OFF), '
           'CLS, DIR' + (' ; the SD card image afterwards: the copies, the renamed file and the deletions' if where else ''))
    elif session == 'help':
        s.want(P + 'HELP', True)
        s.want('Veranda Console: type a command', False)
        s.want('DIR [name] [/W]', False)
        s.want(P + 'HELP DIR', True)
        s.want('DIR [folder or name] [/W]', False)
        if s.errs:
            fail('help: ' + '; '.join(s.errs))
        ok('help: HELP lists both styles, HELP DIR its page')
    elif session == 'wins':
        import datetime
        s.want(P + 'PRINT "Before the window"', True)
        s.want('Before the window', True)
        s.want(P + 'DATE', True)
        t = s.want('The date is ', False)
        y = str(datetime.date.today().year)
        if t and not t.startswith('The date is ' + y + '-'):
            s.errs.append('DATE: %r (the year %s)' % (t, y))
        s.want(P + 'RUN "Wins"', True)
        st = s.state(1)
        if st and st[1] != '/DOCUMENTS':
            s.errs.append('after the run: %r' % (st,))
        s.want(P + 'CD ..', True)
        st = s.state(2)
        if st and st[1] != '/':
            s.errs.append('after CD ..: %r' % (st,))
        if s.errs:
            fail('wins: ' + '; '.join(s.errs))
        ok('wins: DATE in this century (%s), RUN of a program with its own window, back at the prompt, CD ..' % t)
    elif session == 'overlap':
        s.want(P + 'RUN "Overlap"', True)
        if s.errs:
            fail('overlap: ' + '; '.join(s.errs))
        ok('overlap: RUN of tests/vbasic/ui/overlap.bas (its windows: below)')
    elif session == 'aside':
        st = s.state(1)
        if st and st[2] != 'PRINT A':
            s.errs.append('before: %r' % (st,))
        for k in ('TASK ASIDE', 'DESK RESUME', 'TASK BACK'):
            s.want(k, True, 'K')
        st = s.state(2)
        if st and st[2] != 'PRINT A':
            s.errs.append('after: %r' % (st,))
        s.want('/DOCUMENTS> PRINT A', True)
        s.want(' 5', True)
        if s.errs:
            fail('aside: ' + '; '.join(s.errs))
        ok('aside (2 MB): Alt+Tab puts the console aside, the desktop brings it back with the line half '
           'typed as it was; Return: A is still 5')
    else:
        fail('no session %s' % session)


def main(a):
    if a[0] == 'script':
        script(a[1], a[2])
    elif a[0] == 'check':
        check(a[1], a[2], a[3] if len(a) > 3 else None)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
