#!/usr/bin/env python3
"""Gate fujinet (DECISIONS V1220-V1239): Sea Battle's game server played on
localhost, for tests/fujinet_fake.py (which loads this file and serves it
beside its lobby, 5 Card Stud and Fujitzee stand-ins). Never the public
server (battleship.carr-designs.com): real people play there.

Written for the gate from the protocol (docs/FUJINET.md "Sea Battle"), as
read from the server's source (FujiNetWIFI/servers,
fujinet-game-system/battleship; no licence file: nothing of it copied):

  /tables                  1 + 36 a table (id 8 + NUL, name 20 + NUL,
                           "p / m" 5 + NUL)
  /state                   a seat taken at a first call; the game moved on
                           (the start countdown, the bots, a player's turn
                           out of time: skipped)
  /ready/1, /ready/0       ready or not before a game (/ready alone: toggled)
  /place/A,B,C,D,E         the five ships (sizes 5 4 3 3 2): the top left
                           cell 0-99 across, 100-199 down
  /attack/P                a shot at cell P (0-99) on every opponent still
                           afloat who has no shot there yet
  /leave                   the seat given up (bin=1: an empty answer)
  /view                    the state as it is (a player needed, as the
                           server's code has it)

The state with bin=1 (v=2: ten ship bytes, at the game's end the winner
as the active player; v=1: five, the active player -1):
  0 players n, 1 prompt 32 + NUL, 34 status (0 lobby, 1 placing, 10 game
  on, 11 miss, 12 hit, 13 sunk, 99 over), 35 our status (0 playing, 1
  defeated, 2 watching, 3 ready, 10 placing), 36 the active player
  (relative to us, -1 none), 37 seconds left;
  status 0: 38 the table's name 20 + NUL, then each player name 8 + NUL
  and status (10 bytes);
  else: 38 the last shot's cell, 39 our ships (5 or 10 with v=2), then
  each player name 8 + NUL, status and, once the game is on, the 100
  cells shot at on their grid (0, 1 hit, 2 miss) and 5 ships afloat
  (1) or sunk (0): 115 bytes.
Watchers are not in the list. MIT licence (see LICENSE).
"""
import random
import time

SIZES = (5, 4, 3, 3, 2)
MAXP = 4
LOBBY, PLACING, GAMESTART, MISS, HIT, SUNK, OVER = 0, 1, 10, 11, 12, 13, 99
PLAYING, DEFEATED, VIEWING, READY, PLACE = 0, 1, 2, 3, 10
BOTS = ('Clyd', 'Meg', 'Kirk')
WINS = ('won the sea battle!', 'rules the waves!', 'is the last afloat!')
SINGLE_S = 250                  # (one person against bots: the server's 250 s)
OPT = {'bot': 0.6, 'move': 45.0, 'end': 4.0, 'start': 3.0}
RNG = random.Random(5220)


def now():
    return time.time()


def fixstr(s, n):
    b = s.encode('latin-1', 'replace')[:n].lower()
    return b + bytes(n + 1 - len(b))


def ship_cells(code, size):
    d, p = divmod(code, 100)
    if d > 1 or code < 0:
        return None
    x, y = p % 10, p // 10
    if (d == 0 and x + size > 10) or (d == 1 and y + size > 10):
        return None
    return [p + (k if d == 0 else 10 * k) for k in range(size)]


def layout(codes):
    """the five ships' cells, or None if one is off the grid or two overlap"""
    if len(codes) != 5:
        return None
    seen, out = set(), []
    for code, size in zip(codes, SIZES):
        c = ship_cells(code, size)
        if c is None or seen & set(c):
            return None
        seen |= set(c)
        out.append(c)
    return out


class Player:
    def __init__(self, name, bot):
        self.name, self.bot = name, bot
        self.status = READY if bot else PLAYING
        self.ping = now()
        self.penal = False
        self.leaving = False
        self.reset()

    def reset(self):
        self.codes = None       # the five placement codes
        self.ships = None       # their cells
        self.field = None       # 100 cells: 0, 1 hit, 2 miss
        self.left = None        # 5: 1 afloat, 0 sunk


class Table:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [Player(BOTS[i] + ' Bot', True) for i in range(bots)]
        self.bench = []         # bots stood down for people
        self.status, self.active, self.last = LOBBY, -1, 0
        self.counting = False
        self.notready = 0
        self.over = False
        self.expires = now()
        self.prompt = ''
        self.reset()

    # --- seats
    def find(self, name):
        for i, p in enumerate(self.players):
            if p.name.lower() == name.lower():
                return i
        return -1

    def seat(self, name):
        if not name:
            return -1
        i = self.find(name)
        if i >= 0:
            p = self.players[i]
            if self.status == LOBBY and p.status == VIEWING and len(self.players) < MAXP:
                p.status = PLAYING
            return i
        cutoff = now() - 300
        self.players = [p for p in self.players if p.bot or (p.ping > cutoff and not p.leaving)]
        p = Player(name, False)
        if self.status != LOBBY:
            p.status = VIEWING
            self.players.append(p)
        else:
            at = next((k for k, q in enumerate(self.players) if q.bot), len(self.players))
            self.players.insert(at, p)
            self.bots()
        return self.find(name)

    def bots(self):
        if self.status != LOBBY:
            return
        while len(self.players) > MAXP and any(p.bot for p in self.players):
            k = max(k for k, p in enumerate(self.players) if p.bot)
            self.bench.append(self.players.pop(k))
        while len(self.players) < MAXP and self.bench:
            self.players.append(self.bench.pop())

    def humans(self):
        cur = sum(1 for p in self.players if not p.bot and p.ping > now() - 300 and not p.leaving)
        slots = cur if LOBBY < self.status < OVER else MAXP
        return slots, min(cur, slots)

    # --- the game
    def reset(self):
        self.status, self.active, self.last = LOBBY, -1, 0
        self.over = False
        self.counting = False
        self.bots()
        for p in self.players:
            p.status = READY if p.bot else PLAYING
            p.reset()
        self.prompt = 'Waiting for players' if len(self.players) < 2 else 'Waiting for everyone to ready up'

    def counts(self):
        ready = sum(1 for p in self.players if not p.bot and p.status == READY)
        notready = sum(1 for p in self.players if not p.bot and p.status != READY)
        bots = sum(1 for p in self.players if p.bot)
        return ready > 1 or (ready > 0 and bots > 0), ready, notready

    def start(self):
        if len(self.players) < 2:
            return
        play, watch = [], []
        self.status = PLACING
        for p in self.players:
            if len(play) < MAXP and (p.bot or p.status == READY):
                p.status = PLACE
                if p.bot:
                    self.place_random(p)
                play.append(p)
            else:
                p.status = VIEWING
                watch.append(p)
        self.players = play + watch
        self.prompt = 'Waiting on others to place'

    def place_random(self, p):
        while True:
            codes = [RNG.randrange(200) for _ in SIZES]
            if layout(codes):
                self.place(p, codes)
                return

    def place(self, p, codes):
        if self.status != PLACING or p.status != PLACE:
            return False
        lay = layout(codes)
        if lay is None:
            return False
        p.codes, p.ships, p.status = list(codes), lay, PLAYING
        return True

    def timer(self):
        p = self.players[self.active]
        if p.bot:
            t = OPT['bot']
        elif self.humans()[1] == 1:
            t = SINGLE_S
        else:
            t = 15.0 if p.penal else OPT['move']
        self.expires = now() + t

    def next_player(self):
        cur, n = self.active, len(self.players)
        k = cur
        for _ in range(n):
            k = (k + 1) % n
            if k != cur and self.players[k].status == PLAYING:
                self.active = k
                self.timer()
                return
        self.end(False)     # (no one else afloat: cur won)

    def attack(self, pos):
        if not 0 <= pos < 100:
            return False
        shot, result = 0, MISS
        for k, p in enumerate(self.players):
            if k == self.active or p.status != PLAYING or p.field[pos]:
                continue
            shot += 1
            hit = next((s for s, c in enumerate(p.ships) if pos in c), -1)
            if hit < 0:
                p.field[pos] = 2
                continue
            p.field[pos] = 1
            result = max(result, HIT)
            if all(p.field[c] == 1 for c in p.ships[hit]):
                p.left[hit] = 0
                result = SUNK
                if not any(p.left):
                    p.status = DEFEATED
        if not shot:
            return False
        self.prompt = ''
        self.status, self.last = result, pos
        self.next_player()
        return True

    def end(self, abort):
        if self.status == LOBBY:
            return
        self.over, self.status, self.active = True, OVER, -1
        self.prompt = 'The game was aborted early'
        if not abort:
            for k, p in enumerate(self.players):
                if p.status not in (VIEWING,) and p.left and any(p.left):
                    self.prompt = '%s %s' % (p.name, WINS[RNG.randrange(len(WINS))])
                    self.active = k
            self.expires = now() + OPT['end']
        elif any(not p.bot and p.status != VIEWING for p in self.players):
            self.expires = now() + OPT['end']
        else:
            self.reset()

    def bot_move(self):
        """a bot's shot (the stand-in's own: next to an unsunk hit, else a
        checkerboard cell, else any open cell)"""
        me = self.active
        foes = [p for k, p in enumerate(self.players) if k != me and p.status == PLAYING]
        open_ = [c for c in range(100) if any(not p.field[c] for p in foes)]
        near = []
        for p in foes:
            sunk = set()
            for s, c in enumerate(p.ships):
                if not p.left[s]:
                    sunk |= set(c)   # (a bot may know what sank: the server says which ship)
            for c in range(100):
                if p.field[c] == 1 and c not in sunk:
                    x, y = c % 10, c // 10
                    for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                        if 0 <= nx < 10 and 0 <= ny < 10 and not p.field[ny * 10 + nx]:
                            near.append(ny * 10 + nx)
        pick = near or [c for c in open_ if (c + c // 10) % 2 == 0] or open_
        self.attack(RNG.choice(pick))

    def step(self, who):
        if who >= 0:
            self.players[who].ping = now()
            self.players[who].penal = False
        if self.status == LOBBY:
            can, ready, notready = self.counts()
            if can:
                if not self.counting or notready > self.notready:
                    self.counting = True
                    self.expires = now() + (OPT['start'] if ready == 1 and notready == 0 else 31)
                self.notready = notready
                left = int(self.expires - now())
                if left > 6 and notready == 0:
                    self.expires = now() + 6
                    left = 6
                if left < 1:
                    self.start()
                else:
                    self.prompt = 'Starting in %d' % left
            else:
                self.counting = False
                self.prompt = 'Waiting for everyone to ready up' if len(self.players) > 1 else 'Waiting for players'
            return
        if self.status == PLACING:
            if any(p.status != VIEWING and p.ships is None for p in self.players):
                return
            for p in self.players:
                if p.status == PLAYING:
                    p.field, p.left = [0] * 100, [1] * 5
            self.status, self.active, self.prompt = GAMESTART, -1, ''
            self.next_player()
            return
        if self.over:
            if now() > self.expires:
                cutoff = now() - 300
                self.players = [p for p in self.players if p.bot or (p.ping > cutoff and not p.leaving)]
                self.reset()
            return
        if self.active < 0 or now() < self.expires:
            return
        p = self.players[self.active]
        if p.bot:
            self.bot_move()
        else:
            p.penal = True      # (out of time: the turn skipped, as the server does)
            self.next_player()

    def ready(self, who, how):
        if self.status != LOBBY or len(self.players) < 2:
            return
        p = self.players[who]
        if how == '0' or (how == '' and p.status == READY):
            p.status = PLAYING
        else:
            p.status = READY

    def leave(self, who):
        p = self.players[who]
        others = [q for k, q in enumerate(self.players) if k != who and q.status != VIEWING]
        act = self.players[self.active].name if self.active >= 0 else None
        old = self.active
        p.leaving = True
        self.players = [q for q in self.players if not q.leaving]
        self.bots()
        if act is not None:
            self.active = self.find(act)
            if self.active < 0 and not self.over and self.status >= GAMESTART:
                self.active = old - 1
                self.next_player()
        if len(others) < 2 or not any(not q.bot for q in others):
            self.end(True)

    def client(self, who, version):
        viewing = who < 0 or self.players[who].status == VIEWING
        start = 0 if viewing else who
        n = len(self.players)
        out = [self.players[(start + k) % n] for k in range(n)]
        out = [p for p in out if p.status != VIEWING]
        act = self.players[self.active] if self.active >= 0 else None
        rel = out.index(act) if act in out else -1
        mt = int(self.expires - now())
        if self.active >= 0:
            mt -= 4
        mt = max(0, mt)
        mine = VIEWING if viewing else self.players[who].status
        prompt = self.prompt
        if not viewing and self.status == PLACING and mine == PLACE:
            prompt = 'Place your five ships'
        if out and prompt.startswith(out[0].name + ' ') and not viewing:
            prompt = 'You ' + prompt[len(out[0].name) + 1:]
            for a, b in ((' is ', ' are '), (' rules ', ' rule '), (' has ', ' have ')):
                if a in prompt:
                    prompt = prompt.replace(a, b, 1)
                    break
        if self.status == OVER and version < 2:
            rel = -1
        js = {'Status': self.status, 'ActivePlayer': rel, 'PlayerStatus': mine, 'MoveTime': mt,
              'LastAttackPos': self.last, 'Prompt': prompt,
              'Players': [{'Name': p.name, 'Gamefield': p.field, 'ShipsLeft': p.left} for p in out]}
        b = bytes([len(out)]) + fixstr(prompt, 32) + bytes([self.status, mine, rel & 255, min(mt, 255)])
        if self.status == LOBBY:
            b += fixstr(self.name, 20)
        else:
            b += bytes([self.last])
            ships = [0] * 10
            if not viewing and out and out[0].codes:
                ships[:5] = out[0].codes
            if self.status == OVER and 0 <= rel < len(out) and out[rel].codes:
                ships[5:] = out[rel].codes
            b += bytes(ships[:10 if version >= 2 else 5])
        for p in out:
            b += fixstr(p.name, 8) + bytes([p.status])
            if self.status != LOBBY and p.field and p.left:
                b += bytes(p.field) + bytes(p.left)
        return js, b


TABLES = {}


def init():
    # (the server's tables, in its order: /tables lists them last made first)
    for name, tid, bots, public in (('AI - 1 on 1', 'ai1', 1, True), ('AI - 2 Bots', 'ai2', 2, True),
                                    ('AI - 3 Bots', 'ai3', 3, True), ('Cape Fuji', 'r1', 0, True),
                                    ('High Seas', 'r2', 0, True), ('test', 'test', 0, False)):
        TABLES[tid] = Table(tid, name, bots, public)


# the lobby's ids for the tables (the public lobby's, 2026-12-13: its
# registration order)
LOBBY_IDS = {'ai1': 1, 'ai2': 2, 'ai3': 3, 'r1': 4, 'r2': 5}


def get(h, path, q):
    """a request to the stand-in (h: fujinet_fake.py's handler)"""
    if path == '/tables':
        dev = q.get('dev') == '1'
        lst = []
        for t in reversed(list(TABLES.values())):
            if t.public != dev:
                slots, cur = t.humans()
                lst.append((t.tid, t.name, cur, slots))
        b = bytes([len(lst)])
        for a, n, c, m in lst:
            b += fixstr(a, 8) + fixstr(n, 20) + fixstr('%d / %d' % (c, m), 5)
        h.answer([{'Table': a, 'Name': n, 'CurPlayers': c, 'MaxPlayers': m} for a, n, c, m in lst], b, q)
        return
    t = TABLES.get((q.get('table') or 'default').lower())
    player = q.get('player', '')
    if t is None:
        h.answer(None, b'', q)
        return
    who = t.seat(player)
    version = 2 if q.get('v') == '2' else 1
    if path == '/leave':
        if who >= 0:
            t.leave(who)
        h.answer('bye', b'', q)
        return
    if who < 0:
        # (the server's code indexes its players with -1 here: a 500)
        h.send(500, b'', 'text/plain')
        return
    if path == '/state':
        t.step(who)
    elif path == '/ready' or path.startswith('/ready/'):
        t.ready(who, path[7:])
    elif path.startswith('/place/'):
        t.players[who].ping = now()
        try:
            codes = [int(x) for x in path[7:].split(',')]
        except ValueError:
            codes = []
        if len(codes) == 5:
            t.place(t.players[who], codes)
    elif path.startswith('/attack/'):
        t.players[who].ping = now()
        if who == t.active and t.status >= GAMESTART and t.status != OVER:
            try:
                t.attack(int(path[8:]))
            except ValueError:
                pass
    elif path != '/view':
        h.send(404, '404 page not found', 'text/plain')
        return
    who = t.find(player)
    js, b = t.client(who, version)
    h.answer(js, b, q)
