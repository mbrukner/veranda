#!/usr/bin/env python3
"""gate fujinet (DECISIONS V1000-V1019): checks for tools/gate_fujinet.sh.

usage:
  check_fujinet.py host <folder>
      tests/fujinet_fake.py started in <folder>; its binary answers read
      with the layouts Veranda Games Lobby, Five Card Stud and Fujitzee
      read them with (docs/FUJINET.md), and compared with its JSON
      answers: the lobby's /games, /games/<appkey>, /games/<appkey>/<id>,
      the platform filter ("x16" not listed without --x16); the game
      servers' /tables, /state (a seat taken), /ready, /leave
  check_fujinet.py session <name> <folder>
      a session of the gate (<folder>/log.txt, the emulator's console;
      <folder>/srv/requests.log, the stand-in's): what it asked, how
      often, and what it reached (the session's name says what to expect)

MIT licence (see LICENSE)."""
import json
import os
import re
import subprocess
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
H_OK = 1
POLL_MIN = 88           # (frames: the clients poll a game's state every 90 frames, 1.5 s)
LOBBY_MIN = 1700        # (the lobby's own refresh: every 1800 frames, 30 s)


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def ok(msg):
    print('ok    ' + msg)


def cstr(b, at, n):
    s = b[at:at + n]
    z = s.find(b'\0')
    return (s if z < 0 else s[:z]).decode('latin-1')


# ---------------------------------------------------------------- host
def get(port, path, binary=True):
    with urllib.request.urlopen('http://127.0.0.1:%d%s' % (port, path), timeout=5) as r:
        b = r.read()
    return b if binary else json.loads(b.decode('utf-8'))


def get_status(port, path):
    try:
        get(port, path)
    except urllib.error.HTTPError as e:
        return e.code
    return 200


def host(folder):
    os.makedirs(folder, exist_ok=True)
    rd = os.path.join(folder, 'ready')
    if os.path.exists(rd):
        os.remove(rd)
    p = subprocess.Popen([sys.executable, '-I', '-B', os.path.join(HERE, 'fujinet_fake.py'), folder, '--bot-ms', '100'],
                         stdout=open(os.path.join(folder, 'server.log'), 'w'), stderr=subprocess.STDOUT)
    try:
        for _ in range(50):
            if os.path.exists(rd):
                break
            time.sleep(0.1)
        lp, sp, fp = (int(x) for x in open(rd).read().split())
        host_lobby(lp, sp, fp)
        host_stud(sp)
        host_tzee(fp)
        host_sea(lp, int(open(os.path.join(folder, 'port.seabattle')).read()))
    finally:
        p.terminate()
        p.wait()


def host_lobby(lp, sp, fp):
    # the platform filter: no game server lists "x16" (as the real lobby today)
    if get_status(lp, '/games?platform=x16&bin=1') != 404:
        fail('lobby: "x16" listed without --x16')
    if get_status(lp, '/games?bin=1') != 400:
        fail('lobby: /games without a platform answered')
    b = get(lp, '/games?platform=atari&bin=1')
    n = b[0]
    if len(b) != 3 + 19 * n:
        fail('lobby: /games: %d bytes for %d games (3 + 19 each)' % (len(b), n))
    games = {b[3 + 19 * i]: (cstr(b, 4 + 19 * i, 17), b[21 + 19 * i]) for i in range(n)}
    # (V1018) the public lobby's 15 games (more than the Lobby's old 12 rows),
    # 5 Card Stud third and Fujitzee tenth in its order
    keys = [b[3 + 19 * i] for i in range(n)]
    if n != 15 or keys.index(1) != 2 or keys.index(3) != 9:
        fail('lobby: /games: %d games, the appkeys in the order %r (15; 1 third, 3 tenth)' % (n, keys))
    js = {g['t']: (g['g'], g['p']) for g in get(lp, '/games?platform=atari', False)}
    if games != js or games.get(1, ('',))[0] != '5 Card Stud' or games.get(3, ('',))[0] != 'Fujitzee':
        fail('lobby: /games: %r (JSON %r)' % (games, js))
    for key, port in ((1, sp), (3, fp)):
        b = get(lp, '/games/%d?platform=atari&bin=1' % key)
        n = b[0]
        if len(b) != 3 + 36 * n or n < 2:
            fail('lobby: /games/%d: %d bytes for %d tables (3 + 36 each)' % (key, len(b), n))
        rows = [(b[3 + 36 * i], cstr(b, 4 + 36 * i, 33), b[37 + 36 * i], b[38 + 36 * i]) for i in range(n)]
        js = [(s['i'], s['s'], s['m'], s['p']) for s in get(lp, '/games/%d?platform=atari' % key, False)]
        if rows != js:
            fail('lobby: /games/%d: %r (JSON %r)' % (key, rows, js))
        if rows[0][1] != 'AI Room - 2 bots' or rows[0][0] != (5 if key == 1 else 2):
            fail('lobby: /games/%d: the first table %r (the gate joins "AI Room - 2 bots"; its id the public '
                 'lobby\'s, not its place)' % (key, rows[0][:2]))
        b = get(lp, '/games/%d/%d?platform=atari&bin=1' % (key, rows[0][0]))
        if len(b) != 130:
            fail('lobby: /games/%d/<id>: %d bytes (65 + 65)' % (key, len(b)))
        url = cstr(b, 0, 65)
        if url != 'http://127.0.0.1:%d/?table=ai2' % port:
            fail('lobby: /games/%d/<id>: %r' % (key, url))
    ok('host: the lobby stand-in\'s binary answers (15 games, /games 19-byte games, /games/<appkey> 36-byte tables, '
       '/games/<appkey>/<id> two 65-byte addresses) as the JSON ones; "x16" filtered out; a platform needed')


def host_stud(sp):
    b = get(sp, '/tables?bin=1')
    n = b[0]
    if len(b) != 1 + 36 * n:
        fail('stud: /tables: %d bytes for %d tables (1 + 36 each)' % (len(b), n))
    tabs = [(cstr(b, 1 + 36 * i, 9), cstr(b, 10 + 36 * i, 21), cstr(b, 31 + 36 * i, 6)) for i in range(n)]
    if 'ai2' not in [t[0] for t in tabs]:
        fail('stud: /tables: %r' % tabs)
    q = '?table=ai2&player=Ann+Lee'
    b = get(sp, '/state' + q + '&bin=1')
    js = get(sp, '/state' + q, False)
    n = b[153]
    if len(b) != 154 + 33 * n:
        fail('stud: /state: %d bytes for %d players (154 + 33 each)' % (len(b), n))
    if cstr(b, 154, 9) != 'ann lee' or n != 3:
        fail('stud: /state: the first player %r of %d (us: the name lower-cased; 2 bots)' % (cstr(b, 154, 9), n))
    pot = b[82] | b[83] << 8
    purse = b[154 + 20] | b[154 + 21] << 8
    if not 0 <= b[81] <= 5 or pot > 3 * 200 or purse > 200:
        fail('stud: /state: round %d, pot %d, purse %d' % (b[81], pot, purse))
    if js.get('pl', [{}])[0].get('n', '').lower() != 'ann lee':
        fail('stud: /state JSON: %r' % js)
    for i in range(b[87]):
        code = cstr(b, 88 + 13 * i, 3)
        if code.upper() not in ('FO', 'CH', 'BB', 'BL', 'BH', 'CA', 'RA'):
            fail('stud: /state: a move %r' % code)
    if get(sp, '/leave' + q + '&bin=1') != b'' or get(sp, '/leave' + q) != b'"bye"':
        fail('stud: /leave (bin=1 an empty answer, as the public server\'s; JSON "bye")')
    ok('host: Five Card Stud\'s stand-in: /tables 36-byte tables, /state 154 + 33 a player (a seat, 2 bots, the '
       'moves), /leave')


def host_tzee(fp):
    q = '?table=ai2&player=Ann+Lee'
    b = get(fp, '/state' + q + '&bin=1')
    n = b[0]
    if len(b) != 95 + 42 * n:
        fail('fujitzee: /state: %d bytes for %d players (95 + 42 each)' % (len(b), n))
    names = [cstr(b, 95 + 42 * i, 9) for i in range(n)]
    if 'ann lee' not in names or n != 3:
        fail('fujitzee: /state: the players %r (us and 2 bots)' % names)
    me = names.index('ann lee')
    if cstr(b, 1, 21).lower() != 'ai room - 2 bots':
        fail('fujitzee: /state: the table\'s name %r' % cstr(b, 1, 21))
    b = get(fp, '/ready' + q + '&bin=1')
    sc0 = int.from_bytes(b[95 + 42 * me + 10:95 + 42 * me + 12], 'little', signed=True)
    if b[63] == 0 and sc0 != 1:
        fail('fujitzee: /ready: our ready mark %d' % sc0)
    js = get(fp, '/state' + q, False)
    if 'pl' not in js or 'd' not in js:
        fail('fujitzee: /state JSON: %r' % js)
    if get(fp, '/leave' + q + '&bin=1') != b'' or get(fp, '/leave' + q) != b'"bye"':
        fail('fujitzee: /leave (bin=1 an empty answer; JSON "bye")')
    if get_status(fp, '/view?table=ai2') != 500:
        fail('fujitzee: /view not the public server\'s 500')
    ok('host: Fujitzee\'s stand-in: /state 95 + 42 a player (the table\'s name, a seat, 2 bots), /ready (the mark in '
       'score 0), /leave')


def host_sea(lp, bp):
    """(V1220) Sea Battle's stand-in: the layouts sea/main.c reads (docs/FUJINET.md "Sea Battle"), a
    game placed and played to its end, the lobby's entry for appkey 5"""
    b = get(bp, '/tables?bin=1')
    n = b[0]
    tabs = [cstr(b, 1 + 36 * i, 9) for i in range(n)]
    if len(b) != 1 + 36 * n or tabs != ['r2', 'r1', 'ai3', 'ai2', 'ai1']:
        fail('sea: /tables: %d bytes, %r (1 + 36 each; the server\'s order, last made first)' % (len(b), tabs))
    rows = get(lp, '/games/5?platform=atari&bin=1')
    if rows[0] != 5 or cstr(rows, 4, 33) != 'AI - 1 on 1' or rows[3] != 1:
        fail('sea: the lobby\'s /games/5: %r' % rows[:40])
    if cstr(get(lp, '/games/5/1?platform=atari&bin=1'), 0, 65) != 'http://127.0.0.1:%d/?table=ai1' % bp:
        fail('sea: the lobby\'s address for ai1')
    q = '?table=ai1&player=Ann+Lee&bin=1&v=2'
    b = get(bp, '/state' + q)
    if b[34] != 0 or len(b) != 59 + 10 * b[0] or b[0] != 2 or cstr(b, 59, 9) != 'ann lee':
        fail('sea: /state before a game: %d bytes, status %d, %d players (59 + 10 each; us first, a bot)'
             % (len(b), b[34], b[0]))
    if cstr(b, 38, 21) != 'ai - 1 on 1':
        fail('sea: /state: the table\'s name %r' % cstr(b, 38, 21))
    b = get(bp, '/ready/1' + q)
    if b[59 + 9] != 3:
        fail('sea: /ready/1: our status %d (3 ready)' % b[59 + 9])
    for _ in range(80):
        b = get(bp, '/state' + q)
        if b[34] == 1:
            break
        time.sleep(0.1)
    if b[34] != 1 or b[35] != 10 or len(b) != 49 + 10 * b[0]:
        fail('sea: no placing: status %d, ours %d, %d bytes' % (b[34], b[35], len(b)))
    if get(bp, '/place/0,120,40,67,199' + q)[35] != 10:
        fail('sea: /place took ships off the sea or on each other')
    b = get(bp, '/place/0,119,40,66,98' + q)
    if b[35] != 0 or list(b[39:44]) != [0, 119, 40, 66, 98]:
        fail('sea: /place: ours %d, the ships %r' % (b[35], list(b[39:49])))
    shots = 0
    for _ in range(3000):
        b = get(bp, '/state' + q)
        n = b[0]
        if b[34] == 99:
            break
        if b[34] >= 10 and len(b) != 49 + 115 * n:
            fail('sea: /state in a game: %d bytes for %d players (49 + 115 each)' % (len(b), n))
        if b[34] >= 10 and b[36] == 0:
            f = b[49 + 115 + 10:49 + 115 + 110]
            c = next(i for i in range(100) if not f[i])
            a = get(bp, '/attack/%d' % c + q)
            if a[49 + 115 + 10 + c] not in (1, 2) or a[38] != c or a[34] not in (11, 12, 13, 99):
                fail('sea: /attack/%d: the cell %d, the last shot %d, status %d' % (c, a[49 + 125 + c], a[38], a[34]))
            shots += 1
        time.sleep(0.02)
    if b[34] != 99 or not 0 <= b[36] < b[0]:
        fail('sea: no game\'s end (status %d, the winner %d)' % (b[34], b[36]))
    v1 = get(bp, '/state' + q.replace('&v=2', ''))
    if v1[36] != 255 or len(v1) != 44 + 115 * v1[0]:
        fail('sea: v=1 at the game\'s end: the active player %d (-1), %d bytes (44 + 115 each)' % (v1[36], len(v1)))
    js = get(bp, '/state' + q.replace('&bin=1&v=2', ''), False)
    if js.get('Status') != 99 or len(js.get('Players', [])) != 2:
        fail('sea: /state JSON: %r' % js)
    if get(bp, '/leave' + q) != b'':
        fail('sea: /leave (bin=1 an empty answer)')
    if get_status(bp, '/state?table=ai1&bin=1') != 500:
        fail('sea: /state without a player not the server\'s 500')
    ok('host: Sea Battle\'s stand-in: /tables 36-byte tables (r2 r1 ai3 ai2 ai1), the lobby\'s appkey 5; /state 59 + 10 '
       'a player before a game, 49 + 10 while placing, 49 + 115 in a game; /ready/1, /place (a bad fleet refused), '
       '%d shots to the game\'s end ("%s"), v=1\'s -1 there; /leave' % (shots, cstr(b, 1, 33)))


# ---------------------------------------------------------------- sessions
def lines(path):
    return open(path, 'rb').read().decode('latin-1').splitlines()


def gets(log):
    """[(frame, url, result)] of the client's requests, in order"""
    out, at, cur = [], None, None
    for l in log:
        if 'FJ AT ' in l:
            at = int(l[l.find('FJ AT ') + 6:].split()[0])
        elif 'FJ GET ' in l:
            cur = [at, l[l.find('FJ GET ') + 7:], None]
            out.append(cur)
        elif 'FJ RES ' in l and cur is not None:
            cur[2] = int(l[l.find('FJ RES ') + 7:].split()[0])
            cur = None
    return out


def spacing(reqs, word, least, what):
    """polls of `word` (in the path) at least `least` frames apart, per program run"""
    prev, n, worst = None, 0, None
    for f, u, r in reqs:
        path = urllib.parse.urlsplit(u).path
        if word not in path:
            if '/leave' in path or '/tables' in path:
                prev = None
            continue
        if prev is not None:
            d = (f - prev) & 0xFFFF
            worst = d if worst is None else min(worst, d)
            if d < least:
                fail('%s: two requests %d frames apart (at least %d)' % (what, d, least))
            n += 1
        prev = f
    return n, worst


def session(name, folder):
    log = lines(os.path.join(folder, 'log.txt'))
    srv = [l.split(' ', 3) for l in lines(os.path.join(folder, 'srv', 'requests.log'))]
    reqs = gets(log)
    if not reqs:
        fail('%s: no request made' % name)
    # (a line may follow the DOS channel's echo, which has no line end)
    has = lambda p: any(p in l for l in log)
    find = lambda p: [l[l.find(p) + len(p):] for l in log if p in l]
    game = [(t, urllib.parse.urlsplit(p)) for _, t, _, p in srv if t in ('S', 'F', 'B')]
    for t, u in game:
        q = urllib.parse.parse_qs(u.query)
        if u.path == '/tables':
            if q.get('bin') != ['1']:
                fail('%s: %s without bin=1' % (name, u.path))
            continue
        if q.get('player') != ['Vera'] or q.get('bin') != ['1'] or not q.get('table'):
            fail('%s: %s?%s: not table=, player=Vera, bin=1' % (name, u.path, u.query))
    for f, u, r in reqs:
        if 'bin=1' not in u:
            fail('%s: %s without bin=1' % (name, u))
    if name == 'stud':
        if find('LOBBY PLATFORM ') != ['atari']:
            fail('stud: the lobby did not fall back to "atari"')
        lob = [p for _, t, _, p in srv if t == 'L']
        if not lob or 'platform=x16' not in lob[0] or not any('platform=atari' in p for p in lob):
            fail('stud: the lobby\'s requests %r' % lob[:4])
        if not any(sy.startswith('15 games') for sy in find('SAY ')):
            fail('stud: the lobby did not list all 15 games: %r' % [sy for sy in find('SAY ') if 'games' in sy][:2])
        j = find('LOBBY JOIN ')
        if not j or not re.match(r'http://127\.0\.0\.1:\d+/\?table=ai2$', j[0]):
            fail('stud: joined %r' % j)
        if find('LOBBY START ') != ['Five Card Stud']:
            fail('stud: the lobby did not start Five Card Stud')
        hands = find('STUD HAND ')
        if len(hands) < 2:
            fail('stud: %d hands to their end (2)' % len(hands))
        moves = [u.path for t, u in game if t == 'S' and u.path.startswith('/move/')]
        if not moves or any(m[6:].upper() == 'FO' for m in moves):
            fail('stud: our moves %r (some, never a fold)' % moves)
        if not has('STUD LEAVE') or not any(u.path == '/leave' for t, u in game):
            fail('stud: the table not left (/leave)')
        n, worst = spacing(reqs, '/state', POLL_MIN, 'stud: the state polls')
        for f in ('LOBBY.RAW', 'TABLE.RAW', 'STUD1.RAW', 'STUD2.RAW', 'STUDT.RAW'):
            if not os.path.exists(os.path.join(folder, f)):
                fail('stud: no %s' % f)
        ok('stud: the lobby ("x16", then "atari"), "AI Room - 2 bots" joined, Five Card Stud started by the lobby; '
           '%d hands to their end (%s), %d moves (no fold), the table left; %d state polls, %d frames apart at '
           'the least' % (len(hands), '; '.join(h.strip() for h in hands[:2]), len(moves), n + 1, worst or 0))
    elif name == 'tzee':
        if find('LOBBY START ') != ['Fujitzee']:
            fail('tzee: the lobby did not start Fujitzee')
        over = find('TZEE OVER ')
        if not over:
            fail('tzee: the game did not end (round 99)')
        scores = [u.path for t, u in game if t == 'F' and u.path.startswith('/score/')]
        rolls = [u.path for t, u in game if t == 'F' and u.path.startswith('/roll/')]
        if len(scores) != 13:
            fail('tzee: %d scores put (13)' % len(scores))
        if not rolls or not all(re.match(r'/roll/[01]{5}$', r) for r in rolls):
            fail('tzee: the rolls %r' % rolls[:5])
        if not any(u.path == '/ready' for t, u in game) or not any(u.path == '/leave' for t, u in game):
            fail('tzee: /ready or /leave not sent')
        n, worst = spacing(reqs, '/state', POLL_MIN, 'tzee: the state polls')
        for f in ('TZEE0.RAW', 'TZEE1.RAW', 'TZEE2.RAW'):
            if not os.path.exists(os.path.join(folder, f)):
                fail('tzee: no %s' % f)
        ok('tzee: Fujitzee started by the lobby; ready, a whole game (13 scores, %d rolls: "%s"), the table left; '
           '%d state polls, %d frames apart at the least' % (len(rolls), over[0].strip(), n + 1, worst or 0))
    elif name in ('sea', 'sea4'):
        # (V1220) Sea Battle: the ships placed by clicks, a whole game (sea) or a few shots at 3 bots (sea4)
        sea = [u for t, u in game if t == 'B' and u.path != '/tables']
        if any(urllib.parse.parse_qs(u.query).get('v') != ['2'] for u in sea if u.path != '/leave'):
            fail('%s: a request without v=2' % name)
        if name == 'sea':
            if find('LOBBY START ') != ['Sea Battle']:
                fail('sea: the lobby did not start Sea Battle')
            j = find('LOBBY JOIN ')
            if not j or not re.match(r'http://127\.0\.0\.1:\d+/\?table=ai1$', j[0]):
                fail('sea: joined %r ("AI - 1 on 1")' % j)
        places = [u.path for u in sea if u.path.startswith('/place/')]
        if len(places) != 1 or places[0] != '/place/0,119,40,66,98':
            fail('%s: the fleet sent %r (once, /place/0,119,40,66,98: the second ship turned)' % (name, places))
        if not any(u.path == '/ready/1' for u in sea) or not any(u.path == '/leave' for u in sea):
            fail('%s: /ready/1 or /leave not sent' % name)
        shots = [int(u.path[8:]) for u in sea if u.path.startswith('/attack/')]
        if len(set(shots)) != len(shots) or not all(0 <= s < 100 for s in shots):
            fail('%s: the shots %r (each cell once, 0-99)' % (name, shots))
        # (V1282, V1283) a click made while the placing screen drew put the Flagship down; Return with the
        # last ship in hand (on a placed ship, then nowhere) changed nothing
        if not has('SEA EARLY CLICK PLACED'):
            fail('%s: the click made while the placing screen drew was lost (%s)'
                 % (name, 'SEA EARLY CLICK LOST' if has('SEA EARLY CLICK LOST') else 'not tried'))
        if not has('SEA RETURN IN HAND KEPT'):
            fail('%s: Return with a ship in hand changed the fleet or was not tried' % name)
        states = find('SEA STATE ')
        if not any(s.strip().startswith('s=1 p=10 ') for s in states):
            fail('%s: the placing not seen' % name)
        n, worst = spacing(reqs, '/state', POLL_MIN, '%s: the state polls' % name)
        if name == 'sea':
            over = find('SEA OVER ')
            if not over or len(shots) < 17:
                fail('sea: the game did not end (%d shots)' % len(shots))
            for f in ('SEA0.RAW', 'SEA1.RAW', 'SEA2.RAW'):
                if not os.path.exists(os.path.join(folder, f)):
                    fail('sea: no %s' % f)
            # (V1281) the fleet list (SEA0: the patrol boat in hand, the others put down after being in hand):
            # no ink between the list's cleared area and the help (x 424-439, the rows of the list), where
            # the old lines' ends were left
            bits = open(os.path.join(folder, 'SEA0.RAW'), 'rb').read()[:38400]
            stray = [y for y in range(64, 240) if bits[y * 80 + 53] or bits[y * 80 + 54]]
            if stray:
                fail('sea: the fleet list has ink at x 424-439, rows %d-%d (SEA0.RAW)' % (stray[0], stray[-1]))
            ok('sea: Sea Battle started by the lobby at "AI - 1 on 1"; ready, the fleet placed (four by clicks, one turned, '
               'the first a click made while the placing screen drew; Return with the last ship in hand on a placed ship '
               'and nowhere changed nothing; the fifth by the arrow keys and Return), '
               'a whole game (%d shots of ours: "%s"), the table left; %d state polls, %d frames apart at the least'
               % (len(shots), over[0].strip(), n + 1, worst or 0))
        else:
            if len(shots) < 4 or not any(' n=4 ' in s for s in states):
                fail('sea4: %d shots, four players %r' % (len(shots), states[-1:]))
            if not os.path.exists(os.path.join(folder, 'SEA3.RAW')):
                fail('sea4: no SEA3.RAW')
            ok('sea4: Sea Battle alone at "AI - 3 Bots": four seas, %d shots of ours, the table left' % len(shots))
    elif name == 'x16':
        if has('LOBBY PLATFORM '):
            fail('x16: the lobby fell back to another platform')
        lob = [p for _, t, _, p in srv if t == 'L']
        if not lob or 'platform=x16' not in lob[0] or any('platform=atari' in p for p in lob):
            fail('x16: the lobby\'s requests %r' % lob)
        t = find('LOBBY TABLES ')
        if not t or int(t[0]) < 2:
            fail('x16: the tables %r' % t)
        ok('x16: the lobby asked for "x16" and listed its tables (%s)' % t[0])
    elif name in ('down', 'nogame'):
        bad = [(f, r) for f, u, r in reqs if r is not None and r != H_OK]
        if len(bad) < 2:
            fail('%s: %d failed requests (2)' % (name, len(bad)))
        d = (bad[1][0] - bad[0][0]) & 0xFFFF
        if d < 120:
            fail('%s: a retry %d frames after a failure (at least 120)' % (name, d))
        says = find('SAY ')
        if not any('server' in s.lower() for s in says):
            fail('%s: the error not said: %r' % (name, says[-3:]))
        if not os.path.exists(os.path.join(folder, 'ERR.RAW')):
            fail('%s: no ERR.RAW' % name)
        ok('%s: the failure said ("%s"), the retry %d frames later' % (name, says[-1].strip(), d))
    else:
        fail('no session %s' % name)


def main(a):
    if len(a) == 2 and a[0] == 'host':
        host(a[1])
    elif len(a) == 3 and a[0] == 'session':
        session(a[1], a[2])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
