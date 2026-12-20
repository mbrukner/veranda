#!/usr/bin/env python3
"""gate fujinet (DECISIONS V1200-V1219): checks for Texas Hold'em,
Blackjack and Fujirkle (tools/gate_fujinet_x.sh, sourced by
tools/gate_fujinet.sh), as tests/check_fujinet.py is the others'.

usage:
  check_fujinet_x.py host <folder>
      tests/fujinet_fake_x.py started in <folder>; its binary answers read
      with the layouts the three programs read them with (docs/FUJINET.md)
      and compared with its JSON answers: /tables, /state (a seat taken,
      the bots), /move, /ready, /roll, /bank, /leave; Fujirkle's scoring
      against the server readme's examples; a game of each played to its
      end by this script (the stand-in's rules end)
  check_fujinet_x.py session <name> <folder>
      a session of the gate (<folder>/log.txt, the emulator's console;
      <folder>/srv/requests.log, the stand-in's): what it asked, how
      often, and what it reached (holdem, bj, fk, fkerr)

MIT licence (see LICENSE)."""
import importlib.util
import json
import os
import subprocess
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('check_fujinet', os.path.join(HERE, 'check_fujinet.py'))
C = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(C)
fail, ok, cstr, lines, gets, spacing = C.fail, C.ok, C.cstr, C.lines, C.gets, C.spacing
H_OK, POLL_MIN = C.H_OK, C.POLL_MIN


def get(port, path, binary=True):
    with urllib.request.urlopen('http://127.0.0.1:%d%s' % (port, path), timeout=5) as r:
        b = r.read()
    return b if binary else json.loads(b.decode('utf-8'))


def u16(b, at):
    return b[at] | b[at + 1] << 8


# ---------------------------------------------------------------- host
def host(folder):
    os.makedirs(folder, exist_ok=True)
    rd = os.path.join(folder, 'ready')
    if os.path.exists(rd):
        os.remove(rd)
    p = subprocess.Popen([sys.executable, '-I', '-B', os.path.join(HERE, 'fujinet_fake_x.py'), folder,
                          '--bot-ms', '0', '--end-s', '0.2', '--fk-target', '1500'],
                         stdout=open(os.path.join(folder, 'server.log'), 'w'), stderr=subprocess.STDOUT)
    try:
        for _ in range(50):
            if os.path.exists(rd):
                break
            time.sleep(0.1)
        hp, bp, kp = (int(x) for x in open(rd).read().split())
        for port, name in ((hp, 'holdem'), (bp, 'blackjack'), (kp, 'fujirkle')):
            tables(port, name)
        host_holdem(hp)
        host_bj(bp)
        host_fk(kp)
    finally:
        p.terminate()
        p.wait()


def tables(port, name):
    b = get(port, '/tables?bin=1')
    n = b[0]
    if len(b) != 1 + 36 * n or n < 4:
        fail('%s: /tables: %d bytes for %d tables (1 + 36 each)' % (name, len(b), n))
    tabs = [(cstr(b, 1 + 36 * i, 9), cstr(b, 10 + 36 * i, 21), cstr(b, 31 + 36 * i, 6)) for i in range(n)]
    js = [(t['t'], t['n'].lower(), '%d / %d' % (t['p'], t['m'])) for t in get(port, '/tables', False)]
    if tabs != js or 'ai2' not in [t[0] for t in tabs]:
        fail('%s: /tables %r (JSON %r)' % (name, tabs, js))


def host_holdem(hp):
    q = '?table=ai2&player=Ann+Lee'
    b = get(hp, '/state' + q + '&bin=1')
    n = b[164]
    if len(b) != 165 + 33 * n or n != 3:
        fail('holdem: /state: %d bytes for %d players (165 + 33 each; us and 2 bots)' % (len(b), n))
    js = get(hp, '/state' + q, False)
    if cstr(b, 165, 9) != 'ann lee' or js['pl'][0]['n'].lower() != 'ann lee':
        fail('holdem: /state: the first player %r' % cstr(b, 165, 9))
    if b[81] != 1 or len(cstr(b, 165 + 22, 11)) != 4 or cstr(b, 165 + 33 + 22, 11) != '????':
        fail('holdem: /state: round %d, our hand %r, a bot\'s %r (2 cards each, theirs hidden)'
             % (b[81], cstr(b, 165 + 22, 11), cstr(b, 165 + 33 + 22, 11)))
    if u16(b, 82) != 15:
        fail('holdem: /state: the pot %d (the blinds 5 and 10)' % u16(b, 82))
    hands = 0
    for _ in range(4000):
        time.sleep(0.005)
        b = get(hp, '/state' + q + '&bin=1')
        if b[81] == 5:
            res = cstr(b, 0, 81)
            if 'won' not in res:
                fail('holdem: a hand ended with %r' % res)
            hands += 1
            if hands == 3:
                break
            while get(hp, '/state' + q + '&bin=1')[81] == 5:
                time.sleep(0.05)
            continue
        if b[84] == 0 and b[98]:
            codes = [cstr(b, 99 + 13 * i, 3) for i in range(b[98])]
            if any(c.upper() not in ('FO', 'CH', 'CA', 'BL', 'BH', 'RL', 'RH', 'AI') for c in codes) or 'fo' not in codes:
                fail('holdem: the moves %r' % codes)
            c = 'ch' if 'ch' in codes else 'ca' if 'ca' in codes else codes[-1]
            b = get(hp, '/move/%s%s&bin=1' % (c.upper(), q))
            if len(b) != 165 + 33 * b[164]:
                fail('holdem: /move: %d bytes' % len(b))
        comm = cstr(b, 87, 11)
        if len(comm) not in (0, 6, 8, 10):
            fail('holdem: the community cards %r' % comm)
    if hands < 3:
        fail('holdem: %d hands to their end' % hands)
    if get(hp, '/leave' + q + '&bin=1') != b'' or get(hp, '/leave' + q) != b'"bye"':
        fail('holdem: /leave (bin=1 an empty answer; JSON "bye")')
    ok('host: Texas Hold\'em\'s stand-in: /tables 36-byte tables, /state 165 + 33 a player (the blinds, 2 hole '
       'cards, the community cards at 87), the moves; 3 hands played to their end; /leave')


def host_bj(bp):
    q = '?table=ai2&player=Ann+Lee'
    b = get(bp, '/state' + q + '&bin=1')
    n = b[135]
    if len(b) != 136 + 65 * n or n != 3:
        fail('blackjack: /state: %d bytes for %d players (136 + 65 each; us and 2 bots)' % (len(b), n))
    js = get(bp, '/state' + q, False)
    if cstr(b, 136, 9) != 'ann lee' or js['pl'][0]['n'].lower() != 'ann lee' or js['r'] != b[41]:
        fail('blackjack: /state: %r, round %d' % (cstr(b, 136, 9), b[41]))
    hands = 0
    for _ in range(4000):
        time.sleep(0.005)
        b = get(bp, '/state' + q + '&bin=1')
        if b[41] == 5:
            hands += 1
            me = 136 + 21
            if b[136 + 20] and not 1 <= b[me + 4] <= 5:
                fail('blackjack: a hand ended without our result (%d)' % b[me + 4])
            d = cstr(b, 46, 21)
            if '?' in d or len(d) < 4:
                fail('blackjack: the dealer\'s cards at the end %r' % d)
            if hands == 3:
                break
            while get(bp, '/state' + q + '&bin=1')[41] == 5:
                time.sleep(0.05)
            continue
        if b[42] == 0 and b[69]:
            codes = [cstr(b, 70 + 13 * i, 3) for i in range(b[69])]
            if b[41] == 1:
                if 'b1' not in codes:
                    fail('blackjack: the bets %r' % codes)
                c = 'B1'
            else:
                if 'hi' not in codes or 'st' not in codes:
                    fail('blackjack: the moves %r' % codes)
                if '??' not in cstr(b, 46, 21):
                    fail('blackjack: the hole card shown in the players\' round: %r' % cstr(b, 46, 21))
                c = 'HI' if b[136 + 21 + 2] < 15 else 'ST'
            b = get(bp, '/move/%s%s&bin=1' % (c, q))
            if len(b) != 136 + 65 * b[135]:
                fail('blackjack: /move: %d bytes' % len(b))
    if hands < 3:
        fail('blackjack: %d hands to their end' % hands)
    if get(bp, '/leave' + q + '&bin=1') != b'':
        fail('blackjack: /leave')
    ok('host: Blackjack\'s stand-in: /state 136 + 65 a player (2 hands of 22), the bets B1-B4, hit and stand, the '
       'hole card hidden until the dealer\'s turn; 3 hands played to their end; /leave')


def host_fk(kp):
    spec = importlib.util.spec_from_file_location('fujinet_fake_x', os.path.join(HERE, 'fujinet_fake_x.py'))
    X = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(X)
    # the server readme's examples
    for dice, want in (([1, 5], 150), ([1, 1, 1], 1000), ([1, 5, 2], -1), ([1, 2, 3, 4, 5, 6], 1500),
                       ([2, 2, 3, 3, 4, 4], 1500), ([4, 4, 4, 4], 800), ([6, 6, 6, 6, 6, 6], 4800),
                       ([5, 5, 5, 1], 600)):
        if X.fk_score_all(dice) != want:
            fail('fujirkle: the score of %r is %d (%d)' % (dice, X.fk_score_all(dice), want))
    if X.fk_selectable([1, 5, 2, 3, 4, 6]) != '111111' or X.fk_selectable([1, 5, 2, 3, 4, 4]) != '110000':
        fail('fujirkle: the selectable masks')
    q = '?table=ai2&player=Ann+Lee'
    b = get(kp, '/state' + q + '&bin=1')
    n = b[0]
    if len(b) != 99 + 13 * n or n != 3:
        fail('fujirkle: /state: %d bytes for %d players (99 + 13 each)' % (len(b), n))
    if cstr(b, 99, 9) != 'ann lee' or cstr(b, 1, 21) != 'ai room - 2 bots':
        fail('fujirkle: /state: %r at %r' % (cstr(b, 99, 9), cstr(b, 1, 21)))
    b = get(kp, '/ready' + q + '&bin=1')
    if b[99 + 10] != 1:
        fail('fujirkle: /ready: our mark %d' % b[99 + 10])
    js = get(kp, '/state' + q, False)
    if 'x' not in js or 'pl' not in js or js['pl'][0]['y'] != 1:
        fail('fujirkle: /state JSON %r' % js)
    over, refused, turns = '', False, 0
    for _ in range(20000):
        b = get(kp, '/state' + q + '&bin=1')
        if b[63] == 99:
            over = cstr(b, 22, 41)
            break
        if b[67] == 3 and b[64] == 0:
            d, x = cstr(b, 71, 7), cstr(b, 85, 7)
            if len(x) != len(d) or not d:
                fail('fujirkle: dice %r, selectable %r' % (d, x))
            if not refused and '0' in x:
                bad = x.replace('0', '2').replace('1', '0').replace('2', '1')
                b2 = get(kp, '/roll/%s%s&bin=1' % (bad, q))
                if cstr(b2, 71, 7) != d or u16(b2, 69) != u16(b, 69):
                    fail('fujirkle: a mask with a die that does not score changed the state')
                refused = True
            t = u16(b, 69) + X.fk_score_all([int(d[i]) for i in range(len(d)) if x[i] == '1'])
            what = 'bank' if t >= 300 and x.count('1') < len(d) else 'roll'
            get(kp, '/%s/%s%s&bin=1' % (what, x, q))
            turns += 1
    if not over or 'won' not in over and 'tied' not in over:
        fail('fujirkle: the game did not end (%r)' % over)
    if get(kp, '/leave' + q + '&bin=1') != b'':
        fail('fujirkle: /leave')
    ok('host: Fujirkle\'s stand-in: the scoring (the readme\'s examples), /state 99 + 13 a player, /ready, a '
       'refused mask, a game to 1500 played to its end (%d throws and banks: "%s"); /leave' % (turns, over))


# ---------------------------------------------------------------- sessions
def session(name, folder):
    log = lines(os.path.join(folder, 'log.txt'))
    srv = [l.split(' ', 3) for l in lines(os.path.join(folder, 'srv', 'requests.log'))]
    reqs = gets(log)
    if not reqs:
        fail('%s: no request made' % name)
    has = lambda p: any(p in l for l in log)
    find = lambda p: [l[l.find(p) + len(p):] for l in log if p in l]
    tag = {'holdem': 'H', 'bj': 'B', 'fk': 'K', 'fkerr': 'K'}[name]
    game = [urllib.parse.urlsplit(p) for _, t, _, p in srv if t == tag]
    for u in game:
        q = urllib.parse.parse_qs(u.query)
        if u.path == '/tables':
            if q.get('bin') != ['1']:
                fail('%s: /tables without bin=1' % name)
            continue
        if q.get('player') != ['Vera'] or q.get('bin') != ['1'] or q.get('table') != ['ai2']:
            fail('%s: %s?%s: not table=ai2, player=Vera, bin=1' % (name, u.path, u.query))
    for f, u, r in reqs:
        if 'bin=1' not in u:
            fail('%s: %s without bin=1' % (name, u))
    if name != 'fkerr':
        if not game or game[0].path != '/tables' or not find('FJ PICK TABLE '):
            fail('%s: the tables not listed first, or none picked' % name)
        if not any(u.path == '/leave' for u in game):
            fail('%s: the table not left (/leave)' % name)
        n, worst = spacing(reqs, '/state', POLL_MIN, '%s: the state polls' % name)
    if name == 'holdem':
        # (V1203) the name saved at the start: name= once, the other lines kept
        cfg = open(os.path.join(folder, 'VERANDA', '.SYSTEM', 'GAMES.CFG'), 'rb').read().decode('latin-1')
        keys = [l.split('=')[0] for l in cfg.replace('\r', '').split('\n') if l]
        if find('FJ SAVE ') != ['0'] or sorted(keys) != ['blackjack', 'fujirkle', 'holdem', 'name'] or 'name=Vera' not in cfg:
            fail('holdem: GAMES.CFG after a save %r (FJ SAVE %r)' % (cfg, find('FJ SAVE ')))
        hands = find('HOLDEM HAND ')
        if len(hands) < 2:
            fail('holdem: %d hands to their end (2)' % len(hands))
        moves = [u.path for u in game if u.path.startswith('/move/')]
        if not moves or any(m[6:].upper() == 'FO' for m in moves):
            fail('holdem: our moves %r (some, never a fold)' % moves)
        if not any(m[6:].upper() == 'BL' for m in moves):
            fail('holdem: no bet among our moves %r' % moves)
        boards = {l.split(' c=')[1].strip() for l in log if 'HOLDEM STATE ' in l and ' c=' in l}
        if not any(len(c) == 10 for c in boards):
            fail('holdem: no river seen (the community cards %r)' % sorted(boards)[:5])
        shots = ('HOLDEM1.RAW', 'HOLDEM2.RAW', 'HOLDEMT.RAW')
        what = '%d hands to their end (%s), %d moves (no fold, a bet)' % (
            len(hands), '; '.join(h.strip() for h in hands[:2]), len(moves))
    elif name == 'bj':
        hands = find('BJ HAND ')
        if len(hands) < 2:
            fail('bj: %d hands to their end (2)' % len(hands))
        moves = [u.path[6:].upper() for u in game if u.path.startswith('/move/')]
        if moves.count('B1') < 2 or not any(m in ('HI', 'ST', 'DD') for m in moves):
            fail('bj: our moves %r (a bet a hand, then hit, stand or double)' % moves)
        shots = ('BJ1.RAW', 'BJ2.RAW', 'BJT.RAW')
        what = '%d hands to their end (%s), our moves %s' % (len(hands), '; '.join(h.strip() for h in hands[:2]),
                                                             ' '.join(moves))
    elif name == 'fk':
        over = find('FK OVER ')
        if not over:
            fail('fk: the game did not end (round 99)')
        rolls = [u.path for u in game if u.path.startswith('/roll/')]
        banks = [u.path for u in game if u.path.startswith('/bank/')]
        if not banks or not rolls or not all(len(p) >= 7 and set(p[6:]) <= set('01') for p in rolls + banks):
            fail('fk: the throws %r and banks %r' % (rolls[:4], banks[:4]))
        if not any(u.path == '/ready' for u in game):
            fail('fk: /ready not sent')
        shots = ('FK0.RAW', 'FK1.RAW', 'FK2.RAW', 'FKT.RAW')
        what = 'ready, a whole game (%d throws, %d banks: "%s")' % (len(rolls), len(banks), over[0].strip())
    elif name == 'fkerr':
        bad = [(f, r) for f, u, r in reqs if r is not None and r != H_OK]
        if len(bad) < 2 or (bad[1][0] - bad[0][0]) & 0xFFFF < 120:
            fail('fkerr: %d failed requests, the retry too soon' % len(bad))
        if not any('server' in s.lower() for s in find('SAY ')) or not os.path.exists(os.path.join(folder, 'ERR.RAW')):
            fail('fkerr: the error not said, or no ERR.RAW')
        ok('fkerr: Fujirkle with no game server: the failure said ("%s"), the retry %d frames later'
           % (find('SAY ')[-1].strip(), (bad[1][0] - bad[0][0]) & 0xFFFF))
        return
    else:
        fail('no session %s' % name)
    for f in shots:
        if not os.path.exists(os.path.join(folder, f)):
            fail('%s: no %s' % (name, f))
    ok('%s: started alone, the tables listed, "AI Room - 2 bots" picked; %s; the table left; %d state polls, %d '
       'frames apart at the least' % (name, what, n + 1, worst or 0))


def main(a):
    if len(a) == 2 and a[0] == 'host':
        host(a[1])
    elif len(a) == 3 and a[0] == 'session':
        session(a[1], a[2])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
