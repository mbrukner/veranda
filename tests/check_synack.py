#!/usr/bin/env python3
"""gate fujinet (DECISIONS V1260-V1279): Syn-Ack Wire's checks, for
tools/gate_fujinet.sh.

usage:
  check_synack.py host <folder>
      tests/synack_fake.py started in <folder> and played from here as a
      client would, every frame read with the protocol page's lengths
      (docs/FUJINET.md "Syn-Ack Wire"): I (a, i), H (w, a, n x 6, s, the
      host's S), S 3 (two bots), each prompt answered (P from the kit, F,
      K, D, B), an illegal answer (its reason, fault 4, the same prompt
      again), a game to its end (e) with --end-size 6; a late answer (TOO
      LATE, fault 4) with a 1-second clock; Q
  check_synack.py session <name> <folder>
      a session of the gate (<folder>/log.txt, the emulator's console;
      <folder>/srv/frames.log, the stand-in's frames): synack (the Lobby,
      Syn-Ack Wire started by it, a game to its end), swalone (started
      alone, the region clicked), swerr (no server: the error said, the
      retry 2 s or more later)

MIT licence (see LICENSE)."""
import os
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
FIX = {'w': 5, 'n': 10, 's': 116, 'h': 6, 't': 1, 'r': 2, 'z': 2, 'm': 3, 'k': 3, 'e': 1, 'f': 1, 'u': 0}
VAR = set('ailpx')


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def ok(msg):
    print('ok    ' + msg)


# ---------------------------------------------------------------- host
class Conn:
    def __init__(self, port):
        self.s = socket.create_connection(('127.0.0.1', port), timeout=5)
        self.buf = b''

    def send(self, b):
        self.s.sendall(b)

    def frame(self, wait=10.0):
        """the next frame (type, payload), checked against the lengths"""
        end = time.time() + wait
        while True:
            if self.buf:
                t = chr(self.buf[0])
                if t in VAR:
                    if len(self.buf) >= 2 and len(self.buf) >= 2 + self.buf[1]:
                        n = 2 + self.buf[1]
                        p, self.buf = self.buf[2:n], self.buf[n:]
                        return t, p
                elif t in FIX:
                    n = 1 + FIX[t]
                    if len(self.buf) >= n:
                        p, self.buf = self.buf[1:n], self.buf[n:]
                        return t, p
                else:
                    fail('host: a frame of type %r from the stand-in' % t)
            if time.time() > end:
                fail('host: no frame in %.0f s' % wait)
            self.s.settimeout(max(0.1, end - time.time()))
            d = self.s.recv(512)
            if not d:
                return None, b''
            self.buf += d

    def until(self, kinds, wait=20.0):
        """frames up to one whose type is in kinds: (that frame, the ones before)"""
        seen = []
        end = time.time() + wait
        while time.time() < end:
            t, p = self.frame(end - time.time())
            if t is None:
                fail('host: closed waiting for %s' % kinds)
            if t in kinds:
                return (t, p), seen
            seen.append((t, p))
        fail('host: no %s in %.0f s' % (kinds, wait))


def standin(folder, *opts):
    os.makedirs(folder, exist_ok=True)
    rd = os.path.join(folder, 'ready')
    if os.path.exists(rd):
        os.remove(rd)
    p = subprocess.Popen([sys.executable, '-I', '-B', os.path.join(HERE, 'synack_fake.py'), folder] + list(opts),
                         stdout=open(os.path.join(folder, 'server.log'), 'w'), stderr=subprocess.STDOUT)
    for _ in range(50):
        if os.path.exists(rd):
            break
        time.sleep(0.1)
    return p, int(open(rd).read())


def host(folder):
    p, port = standin(os.path.join(folder, 'a'), '--bot-ms', '20', '--end-size', '6', '--clock', '20', '--demo')
    try:
        host_game(port)
    finally:
        p.terminate()
        p.wait()
    p, port = standin(os.path.join(folder, 'b'), '--bot-ms', '4000', '--clock', '1')
    try:
        host_late(port)
    finally:
        p.terminate()
        p.wait()


def hello(c, name=b'HOSTTEST'):
    c.send(b'H\x03\x00' + bytes(4) + name.ljust(8))


def host_game(port):
    c = Conn(port)
    c.send(b'I\x03\x00')
    (t, p), _ = c.until('i')
    if p[0] != 0 or not p[1:].startswith(b'LOBBY OPEN'):
        fail('host: I: the status %r' % p)
    hello(c)
    (t, p), seen = c.until('p')
    kinds = [x[0] for x in seen]
    if kinds[:2] != ['w', 'a'] or kinds.count('n') != 6 or 's' not in kinds or p[:2] != b'S\x00':
        fail('host: H: %r, then %r (w, a, n x 6, s, the host\'s S)' % (kinds, p[:2]))
    c.send(b'S\x07')                    # (7 seats: refused)
    (t, p), seen = c.until('p')
    if not any(x == ('f', b'\x04') for x in seen) or p[:1] != b'S':
        fail('host: S 7 not refused (fault 4, S again): %r' % seen)
    c.send(b'S\x03')
    kit, got, illegal, over = [], {}, False, None
    while over is None:
        (t, p), seen = c.until('ph e'.replace(' ', ''), 60)
        for x in seen:
            if x[0] == 'h':
                kit = list(x[1])
        if t == 'h':
            kit = list(p)
            continue
        if t == 'e':
            over = p[0]
            break
        k, tm, par = chr(p[0]), p[1], p[2:]
        if tm != 20:
            fail('host: the prompt %s\'s clock %d (20)' % (k, tm))
        got[k] = got.get(k, 0) + 1
        if k == 'P':
            if not illegal:             # (a node not in the kit: its reason, fault 4, P again)
                bad = next(n for n in range(108) if n not in [x & 0x7F for x in kit])
                c.send(bytes([ord('P'), bad]))
                (t2, p2), seen2 = c.until('p')
                if not any(x[0] == 'l' and b'NOT IN YOUR KIT' in x[1] for x in seen2) or \
                        ('f', b'\x04') not in seen2 or p2[0] != ord('P'):
                    fail('host: an illegal P: %r, then %r' % (seen2, p2))
                illegal = True
            c.send(bytes([ord('P'), next(x for x in kit if x != 0xFF and not x & 0x80)]))
        elif k in 'FK':
            m = par[0] if k == 'F' else par[1]
            c.send(bytes([ord(k), next(i for i in range(7) if m >> i & 1)]))
        elif k == 'D':
            held, sup = par[2], par[3]
            sw = min(held // 2 * 2, 2 * sup)
            c.send(bytes([ord('D'), held - sw, sw]))
        elif k == 'B':
            if len(par) != 17:
                fail('host: B with %d parameters (17)' % len(par))
            cash, fl, pr, sp = par[0] | par[1] << 8, par[2], par[3:10], par[10:17]
            ok_ = [i for i in range(7) if pr[i] and sp[i] and pr[i] <= cash]
            b0 = ok_[0] if ok_ and not fl & 2 else 7
            if fl & 1 and got.get('P', 0) >= 3:
                b0 |= 0x80
            c.send(bytes([ord('B'), b0, 7, 7]))
    for k in 'PKDBF':
        if not got.get(k):
            fail('host: no %s prompt in the demo game (%r)' % (k, got))
    c.send(b'Q')
    if c.frame(5)[0] not in (None, 'l', 'n', 'u', 'i', 'p'):
        pass
    ok('host: the Syn-Ack Wire stand-in: I (a, i: "LOBBY OPEN"), H (w, a, n x 6, s, S), S 7 refused, S 3; '
       'a game to its end (e, winners %d) with the prompts %s; an illegal P (its reason, fault 4, P again); '
       'every frame of the protocol\'s length' % (over, ', '.join('%s %d' % kv for kv in sorted(got.items()))))


def host_late(port):
    c = Conn(port)
    hello(c, b'LATE')
    c.until('p')
    c.send(b'S\x02')
    (t, p), _ = c.until('p', 20)
    if p[0] != ord('P') or p[1] != 1:
        fail('host: the 1-second clock: %r' % p)
    time.sleep(2.5)                     # (the clock runs out: the seat's bot answers)
    c.send(bytes([ord('P'), 0]))
    end = time.time() + 10
    while time.time() < end:
        t, p = c.frame(10)
        if t == 'l' and b'TOO LATE' in p:
            t, p = c.frame(5)
            if (t, p) != ('f', b'\x04'):
                fail('host: TOO LATE without fault 4: %r' % ((t, p),))
            ok('host: an answer after the shot clock: "[-] TOO LATE: YOUR BOT ANSWERED", fault 4')
            c.send(b'Q')
            return
    fail('host: a late answer was not called late')


# ---------------------------------------------------------------- sessions
def lines(path):
    return open(path, 'rb').read().decode('latin-1').splitlines()


def session(name, folder):
    log = lines(os.path.join(folder, 'log.txt'))
    find = lambda p: [l[l.find(p) + len(p):] for l in log if p in l]
    has = lambda p: any(p in l for l in log)
    if name == 'swerr':
        at = [int(x.split()[0]) for x in find('SW AT ')]
        downs = find('SW DOWN ')
        if len(at) < 2 or not downs:
            fail('swerr: %d connections tried, %d failures said (2, 1)' % (len(at), len(downs)))
        d = (at[1] - at[0]) & 0xFFFF
        if d < 120:
            fail('swerr: a retry %d frames after the first try (at least 120: 2 s)' % d)
        if not any('connect' in x.lower() or 'closed' in x.lower() for x in downs):
            fail('swerr: the error not said: %r' % downs[:2])
        if not os.path.exists(os.path.join(folder, 'ERR.RAW')):
            fail('swerr: no ERR.RAW')
        ok('swerr: no server: "%s", the retry %d frames later' % (downs[0].strip(), d))
        return
    fr = [l.split(' ', 4) for l in lines(os.path.join(folder, 'srv', 'frames.log'))]
    sent = [(f[2], f[3], bytes.fromhex(f[4]) if len(f) > 4 else b'') for f in fr if len(f) > 3 and f[1] == 'C']
    notes = [' '.join(f[1:]) for f in fr if len(f) > 1 and f[1] == '#']
    hs = [p for _, t, p in sent if t == 'H']
    if not hs or hs[0][0] != 3 or hs[0][1] != 0 or hs[0][6:14] != b'VERA    ':
        fail('%s: the hello %r (version 3, table 0, the handle "VERA" padded)' % (name, hs[:1]))
    if not any(n.startswith('# GAME OVER') for n in notes) or not has('SW OVER'):
        fail('%s: the game did not reach its end (%r)' % (name, notes[-3:]))
    bad = [n for n in notes if n.startswith(('# ILLEGAL', '# LATE', '# UNASKED', '# CLOCK', '# BAD', '# CRASH'))]
    if bad:
        fail('%s: %r (every prompt answered, legally, in time)' % (name, bad[:4]))
    if [t for _, t, _ in sent][-1:] != ['Q'] or not has('SW LEAVE'):
        fail('%s: the table not left with Q (%r)' % (name, [t for _, t, _ in sent][-3:]))
    kinds = {}
    for _, t, _ in sent:
        kinds[t] = kinds.get(t, 0) + 1
    over = [n for n in notes if n.startswith('# GAME OVER')][0]
    shots = ['SW1.RAW', 'SW2.RAW', 'SW4.RAW', 'SW5.RAW', 'SWT.RAW']
    if name == 'synack':
        if find('LOBBY START ') != ['Syn-Ack Wire']:
            fail('synack: the lobby did not start Syn-Ack Wire (%r)' % find('LOBBY START '))
        j = find('LOBBY JOIN ')
        if not j or not j[0].startswith('TCP://127.0.0.1:'):
            fail('synack: joined %r' % j)
        for k in 'SPKDBF':
            if not kinds.get(k):
                fail('synack: no %s answered (%r): the demo game has a tied hivejack and a founding' % (k, kinds))
        b = [p for _, t, p in sent if t == 'B']
        if not any(p[0] & 0x80 for p in b) or not any((p[0] & 0x7F) < 7 for p in b):
            fail('synack: no buy or no null-route called: %r' % b)
        shots.append('SW3.RAW')
        what = 'the Lobby joined "CHIBA-GRID-7" (%s), Syn-Ack Wire started by it' % j[0]
    elif name == 'swalone':
        if not has('SW REGION 0') or has('LOBBY START'):
            fail('swalone: not started alone with the region clicked')
        what = 'started alone, the region clicked'
    else:
        fail('no session %s' % name)
    for f in shots:
        if not os.path.exists(os.path.join(folder, f)):
            fail('%s: no %s' % (name, f))
    ok('%s: %s; H (version 3, "VERA"), a game to its end (%s), the answers %s, none illegal, late or left to '
       'the clock; Q' % (name, what, over[12:].strip(), ', '.join('%s %d' % kv for kv in sorted(kinds.items()))))


def main(a):
    if len(a) == 2 and a[0] == 'host':
        host(a[1])
    elif len(a) == 3 and a[0] == 'session':
        session(a[1], a[2])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
