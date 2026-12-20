#!/usr/bin/env python3
"""A stand-in for FujiBarrage's game server (DECISIONS V1240-V1259), for
gate fujinet: written for Veranda from the protocol (docs/FUJINET.md,
"FujiBarrage"), not from the server's code. Raw TCP on 127.0.0.1: COBS
frames with a Fletcher-16 sum, the 192-byte credit window, the HELLO, the
room list, the STATE as patches and a commit, the CATALOG, the TERRAIN as
column entries and every shot as a SCRIPT in the client's pixels and
frames, cut into segments of its buffer, the next sent only after the
client's D. A small game: a world of 640 x 400 cells, the tanks (people
and bots filling the empty seats), the shop with the 48 items, turns,
rounds, the game's end; shells on the very integers the client runs.

    barrage_fake.py <folder> [options]

writes <folder>/ready (the port) once listening and <folder>/barrage.log
(what happened, for tests/check_fujinet.py). Options:
    --tanks N      tanks in a game (default 3: the person and 2 bots)
    --rounds N     rounds in a game (default 2)
    --bot-ms N     a bot's thinking before it fires (default 800)
    --shop-s S     the shop's time (default 45)
    --aim-s S      a turn's time (default 30)
    --end-s S      the round's end (default 3), the game's end (x2)
    --delay-ms N   every byte held N ms each way (an internet's round trip)
    --pad N        N bytes more in every script (OP_SHAKE: read, not shown): a long segment
    --seed N
MIT licence (see LICENSE)."""
import math
import os
import random
import socket
import sys
import threading
import time

# ------------------------------------------------------------------ the protocol's numbers
VERSION, MAXFRAME, WINDOW, SEATS, NO_SEAT = 1, 128, 192, 10, 0xFF
MAXPAY = MAXFRAME - 3
HELLO_LEN, ROOM_REC = 30, 24
WORLD_W, WORLD_H = 640, 400
PH_WAIT, PH_SHOP, PH_DEFENSE, PH_AIM, PH_SHOT, PH_ROUNDEND, PH_GAMEOVER = range(7)
KIND_EMPTY, KIND_HUMAN, KIND_BOT = range(3)
(ACT_NONE, ACT_AIM, ACT_WEAPON, ACT_FIRE, ACT_USE, ACT_DRIVE, ACT_BUY, ACT_SELL, ACT_DONE, ACT_SET,
 ACT_START, ACT_LEAVE) = range(12)
ERR_NO_ROOM, ERR_VERSION, ERR_FULL, ERR_CAPS = 1, 2, 3, 4
G_LAST, S_LAST_FRAME, S_LAST_SEG = 1, 1, 2
N_ITEMS, N_WEAPONS, I_NONE = 48, 33, 0xFF
I_FUEL, I_PARACHUTE, I_BATTERY, I_DEFLECTOR, I_SHIELD, I_HEAVY_SHIELD, I_SUPER_DEFLECTOR, I_DEFENSE, I_FUSE = \
    38, 39, 40, 41, 42, 44, 45, 46, 47
OFF_SETTINGS, OFF_SEATS, SEAT_SIZE = 32, 72, 25
OFF_CASH = OFF_SEATS + SEATS * SEAT_SIZE
OFF_FUEL, OFF_GUIDE, OFF_TARGET, OFF_INV = OFF_CASH + 4, OFF_CASH + 6, OFF_CASH + 7, OFF_CASH + 8
STATE_SIZE = OFF_INV + N_ITEMS
PF_ALIVE, PF_CONN, PF_CHUTE, PF_FUSE, PF_DONE, PF_FIRING, PF_DEFENSE = 1, 2, 4, 8, 16, 32, 64
(OP_END, OP_WAIT, OP_ARC, OP_PATH, OP_STOP, OP_EXPLODE, OP_DIRT, OP_BEAM, OP_FLOW, OP_SETTLE, OP_TALK,
 OP_SOUND, OP_SHIELD, OP_DAMAGE, OP_FALL, OP_DEATH, OP_TANK, OP_WIND, OP_SHAKE, OP_FLASH, OP_FIRE) = (
    0x00, 0x01, 0x10, 0x11, 0x12, 0x20, 0x21, 0x23, 0x24, 0x25, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36,
    0x37, 0x38, 0x39, 0x3A)
ST_SHELL, ST_TRACER, ST_SMOKE, ST_ROLLER, ST_DIGGER, ST_BOMBLET = range(6)
EX_FIRE, EX_NUKE, EX_CLEAR, EX_PLASMA, EX_PUFF, EX_DEATH = range(6)
SH_HIT, SH_BREAK, SH_DEFLECT, SH_UP = 0, 1, 2, 3
SND_FIRE, SND_BOOM, SND_NUKE, SND_NAPALM, SND_LASER, SND_PLASMA, SND_DIG, SND_ROLL, SND_DIRT = range(9)
HZ = 60

OPT = {'trace': os.environ.get('BAR_TRACE'), 'tanks': 3, 'rounds': 2, 'bot': 0.8, 'shop': 45.0, 'aim': 30.0, 'end': 3.0, 'delay': 0.0, 'seed': 7, 'pad': 0}
LOG = None
LOCK = threading.RLock()


def log(*a):
    with LOCK:
        LOG.write('%.3f ' % time.time() + ' '.join(str(x) for x in a) + '\n')
        LOG.flush()


# ------------------------------------------------------------------ frames
def fletcher(b):
    s1 = s2 = 0
    for c in b:
        s1 = (s1 + c) % 255
        s2 = (s2 + s1) % 255
    return s1, s2


def cobs(b):
    out, code, ci = bytearray([0]), 1, 0
    for c in b:
        if c:
            out.append(c)
            code += 1
        if not c or code == 0xFF:
            out[ci] = code
            code, ci = 1, len(out)
            out.append(0)
    out[ci] = code
    return bytes(out)


def uncobs(b):
    out, i = bytearray(), 0
    while i < len(b):
        code = b[i]
        if not code or i + code > len(b):
            return None
        out += b[i + 1:i + code]
        i += code
        if code < 0xFF and i < len(b):
            out.append(0)
    return bytes(out)


def frame(typ, payload=b''):
    raw = bytes([typ]) + bytes(payload)
    assert len(raw) + 2 <= MAXFRAME, (chr(typ), len(raw))
    return cobs(raw + bytes(fletcher(raw))) + b'\0'


def unframe(enc):
    raw = uncobs(enc)
    if raw is None or len(raw) < 3:
        return None
    if bytes(fletcher(raw[:-2])) != raw[-2:]:
        return None
    return raw[0], raw[1:-2]


def le16(v):
    v &= 0xFFFF
    return bytes([v & 255, v >> 8])


def le24(v):
    v &= 0xFFFFFF
    return bytes([v & 255, (v >> 8) & 255, v >> 16])


def patches(prev, cur):
    """the CS_PATCH payloads turning prev into cur (None: all of it)"""
    out, p, i, n = [], bytearray(), 0, len(cur)
    while i < n:
        if prev is not None and prev[i] == cur[i]:
            i += 1
            continue
        j = last = i
        while j < n and j - i < MAXPAY - 3:
            if prev is None or prev[j] != cur[j]:
                last = j
            elif j - last >= 4:
                break
            j += 1
        run = cur[i:last + 1]
        if len(p) + 3 + len(run) > MAXPAY:
            out.append(bytes(p))
            p = bytearray()
        p += le16(i) + bytes([len(run)]) + run
        i = last + 1
    if p:
        out.append(bytes(p))
    return out


# ------------------------------------------------------------------ the CATALOG (the game's own facts: names, prices)
ITEMS = [  # name, price a bundle, bundle, arms level
    ('MINI MISSILE', 400, 10, 0), ('MISSILE', 1875, 5, 0), ('MINI NUKE', 10000, 3, 0), ('NUKE', 12000, 1, 1),
    ('HOPPER', 10000, 2, 3), ('CLUSTER BOMB', 7000, 2, 4), ('MIRV', 10000, 3, 2), ('MEGA MIRV', 20000, 1, 4),
    ('NAPALM', 10000, 10, 2), ('INFERNO', 20000, 2, 4), ('TRACER', 10, 20, 0), ('SMOKE TRACER', 500, 10, 0),
    ('LIGHT ROLLER', 5000, 10, 2), ('ROLLER', 6000, 5, 2), ('HEAVY ROLLER', 6750, 2, 3),
    ('SHOVEL CHARGE', 2000, 10, 2), ('SHOVEL BLAST', 5000, 5, 3), ('DIRT BUSTER', 5000, 5, 3),
    ('HEAVY BUSTER', 7500, 2, 3), ('LIGHT DRILL', 3000, 10, 0), ('DRILL', 5000, 5, 0), ('HEAVY DRILL', 6750, 2, 1),
    ('LIGHT MOLE', 10000, 10, 0), ('MOLE', 16750, 5, 0), ('HEAVY MOLE', 25000, 2, 1), ('DIRT CLUMP', 5000, 10, 0),
    ('DIRT HEAP', 7500, 5, 0), ('LANDSLIDE', 6750, 2, 1), ('MUDSLIDE', 5000, 5, 2), ('DIRT GEYSER', 5000, 10, 1),
    ('QUAKE', 5000, 10, 0), ('PLASMA BURST', 9000, 5, 3), ('LASER', 5000, 5, 2),
    ('HEAT SEEKER', 10000, 6, 2), ('BALLISTIC COMPUTER', 10000, 2, 2), ('LEVEL SEEKER', 15000, 5, 1),
    ('DROP SEEKER', 20000, 5, 1), ('AUTOPILOT', 20000, 2, 3), ('FUEL', 10000, 20, 3), ('PARACHUTE', 10000, 8, 2),
    ('BATTERY', 5000, 10, 2), ('DEFLECTOR', 10000, 2, 2), ('SHIELD', 20000, 3, 3), ('BOUNCE SHIELD', 25000, 3, 3),
    ('HEAVY SHIELD', 30000, 2, 4), ('SUPER DEFLECTOR', 40000, 2, 4), ('DEFENSE COMPUTER', 1500, 1, 3),
    ('IMPACT FUSE', 1000, 25, 3)]
# what each weapon does here (a stand-in's version): behaviour, radius (client pixels)
WEAPON = ['blast:5', 'blast:10', 'blast:20', 'nuke:37', 'hop:12', 'mirv:8', 'mirv:9', 'mirv:14', 'fire:15',
          'fire:24', 'tracer:0', 'smoke:0', 'roller:6', 'roller:10', 'roller:20', 'clear:12', 'clear:24',
          'clear:15', 'clear:22', 'drill:10', 'drill:20', 'drill:35', 'mole:10', 'mole:20', 'mole:35',
          'dirt:10', 'dirt:17', 'dirt:30', 'mud:20', 'dirt:12', 'quake:60', 'plasma:22', 'laser:2']
PAGES = ['FIELD', 'WALLS', 'GAME']
# settings: page, label, (names) or (min, step, count, decimals), default
SETTINGS = [
    (0, 'SKY', ['PLAIN', 'GRADIENT', 'STARS', 'STORM', 'SUNSET', 'CAVERN', 'BLACK', 'RANDOM'], 7),
    (0, 'BUMPINESS', (0, 5, 21, 0), 4), (0, 'SLOPES', (0, 5, 21, 0), 4), (0, 'FLATTEN PEAKS', ['OFF', 'ON'], 0),
    (0, 'RANDOM LAND', ['OFF', 'ON'], 0), (0, 'MAX WIND', (0, 25, 21, 0), 8), (0, 'CHANGING WIND', ['OFF', 'ON'], 0),
    (0, 'GRAVITY', (5, 5, 40, 2), 3), (0, 'AIR THICKNESS', (0, 1, 21, 0), 0), (0, 'DIRT STAYS UP %', (0, 10, 11, 0), 0),
    (0, 'TANKS FALL', ['OFF', 'ON'], 1), (0, 'FALLS HURT', ['OFF', 'ON'], 1), (0, 'TUNNELLING', ['OFF', 'ON'], 1),
    (0, 'BLAST SIZE', ['SMALL', 'MEDIUM', 'LARGE'], 2), (1, 'EDGES EXTEND', (0, 25, 9, 0), 3),
    (1, 'WALLS', ['NONE', 'WRAP', 'PADDED', 'RUBBER', 'SPRING', 'CONCRETE', 'RANDOM', 'ERRATIC'], 0),
    (2, 'TANKS', (2, 1, 9, 0), 8), (2, 'ROUNDS', (1, 1, 100, 0), 9),
    (2, 'PLAY', ['TAKE TURNS', 'ALL AT ONCE', 'AIM TOGETHER'], 0),
    (2, 'TURN ORDER', ['RANDOM', 'LOSERS FIRST', 'WINNERS FIRST', 'ROUND ROBIN'], 0),
    (2, 'TURN TIMER', ['OFF', '10 S', '15 S', '20 S', '30 S', '45 S', '60 S', '90 S'], 4),
    (2, 'TALKING TANKS', ['OFF', 'BOTS', 'ALL'], 2), (2, 'TALK %', (0, 10, 11, 0), 6), (2, 'ARMS LEVEL', (0, 1, 5, 0), 4),
    (2, 'STARTING CASH', (0, 25000, 41, 0), 8), (2, 'INTEREST %', (0, 5, 7, 0), 2), (2, 'BOTS SHOP', ['OFF', 'ON'], 1)]
SET_TANKS, SET_ROUNDS, SET_MODE, SET_ARMS, SET_CASH, SET_SKY = 16, 17, 18, 23, 24, 0
TIERS = ['ROOKIE', 'GUNNER', 'RICOCHET', 'LOBBER', 'TACTICIAN', 'SNIPER', 'DEADEYE', 'WILDCARD']
BOTNAMES = ['TINCAN', 'MORTAR', 'PEBBLES', 'GRAVEL', 'SPROUT', 'CANNON', 'BRASS', 'DUSTY', 'PISTOL', 'BUCKET']
PHRASES = ['Incoming!', 'Duck!', 'This one has your name on it.', 'Fore!', 'Special delivery.',
           'Hold still.', 'Oops.', 'Catch!']


def lstr(s):
    return bytes([len(s)]) + s.encode()


def catalog():
    b = bytearray([VERSION, N_ITEMS, len(SETTINGS), len(PAGES)])
    for p in PAGES:
        b += lstr(p)
    for i, (name, price, bundle, arms) in enumerate(ITEMS):
        b += bytes([0 if i < N_WEAPONS else 1, arms, bundle]) + le24(price) + lstr(name)
    for page, label, form, _ in SETTINGS:
        if isinstance(form, list):
            b += bytes([page, 0]) + lstr(label) + bytes([len(form)])
            for n in form:
                b += lstr(n)
        else:
            mn, step, count, dec = form
            b += bytes([page, 1]) + lstr(label) + le16(mn) + le16(step) + bytes([count, dec])
    b += bytes([len(TIERS)])
    for t in TIERS:
        b += lstr(t)
    return bytes(b)


CAT = catalog()
CAT_SUM = fletcher(CAT)


# ------------------------------------------------------------------ the field
class Terrain:
    """640 x 400 cells, a bytearray a column (1: dirt)"""

    def __init__(self, rng):
        self.c = [bytearray(WORLD_H) for _ in range(WORLD_W)]
        a, b, ph = rng.uniform(30, 60), rng.uniform(10, 30), rng.uniform(0, 6.28)
        for x in range(WORLD_W):
            top = int(250 + a * math.sin(x / 90.0 + ph) + b * math.sin(x / 31.0 + 2 * ph))
            top = max(80, min(370, top))
            col = self.c[x]
            for y in range(top, WORLD_H):
                col[y] = 1
        # a cave under the middle: columns of two spans
        for x in range(290, 350):
            for y in range(330, 352):
                self.c[x][y] = 0

    def surface(self, x):
        col = self.c[max(0, min(WORLD_W - 1, x))]
        for y in range(WORLD_H):
            if col[y]:
                return y
        return WORLD_H

    def clone(self):
        t = Terrain.__new__(Terrain)
        t.c = [bytearray(col) for col in self.c]
        return t


def client_col(t, cx, w, h):
    """client column cx's cells: dirt where most of the world cells are"""
    if (w, h) == (320, 200):
        a, b = t.c[2 * cx], t.c[2 * cx + 1]
        return [a[y] + a[y + 1] + b[y] + b[y + 1] >= 3 for y in range(0, 400, 2)]
    x0, x1 = cx * WORLD_W // w, max((cx + 1) * WORLD_W // w, cx * WORLD_W // w + 1)
    out = []
    for cy in range(h):
        y0, y1 = cy * WORLD_H // h, max((cy + 1) * WORLD_H // h, cy * WORLD_H // h + 1)
        n = sum(t.c[x][y] for x in range(x0, x1) for y in range(y0, y1))
        out.append(2 * n > (x1 - x0) * (y1 - y0))
    return out


def entry(col):
    sp, y, h = [], 0, len(col)
    while y < h:
        if not col[y]:
            y += 1
            continue
        top = y
        while y < h and col[y]:
            y += 1
        sp.append((top, y))
    if not sp:
        return bytes([0xF0])
    if len(sp) == 1 and sp[0][1] == h:
        return bytes([sp[0][0]])
    while len(sp) > 15:
        sp[0] = (sp[0][0], sp[1][1])
        del sp[1]
    out = bytearray([0xF0 + len(sp)])
    for a, b in sp:
        out += bytes([a, b])
    return bytes(out)


def entries(t, w, h):
    return [entry(client_col(t, x, w, h)) for x in range(w)]


def terrain_frames(have, want, base, tv):
    if have is None:
        base = 0xFF
    same = (lambda x: have is not None and have[x] == want[x])
    frames, n, x = [], len(want), 0
    while x < n:
        if same(x):
            x += 1
            continue
        p = bytearray([base, tv, 0]) + le16(x)
        while x < n and len(p) + len(want[x]) <= MAXPAY:
            if same(x):
                g = 0
                while x + g < n and same(x + g) and g < 4:
                    g += 1
                if g >= 4 or x + g >= n:
                    break
            p += want[x]
            x += 1
        frames.append(p)
    if not frames:
        frames.append(bytearray([base, tv, 0, 0, 0]))
    frames[-1][2] |= G_LAST
    return [bytes(f) for f in frames]


# ------------------------------------------------------------------ the game
class Seat:
    def __init__(self):
        self.kind, self.name, self.tier, self.conn = KIND_EMPTY, '', 0, False
        self.cash, self.inv, self.wins, self.score = 0, [0] * N_ITEMS, 0, 0
        self.angle, self.power, self.weapon, self.done = 90, 200, 0, False
        self.x = self.y = 0.0
        self.alive, self.energy, self.shield, self.shp = False, 100, I_NONE, 0
        self.chute, self.fuse = True, False
        self.fire_at = None
        self.played = 0


class Shot:
    def __init__(self, sid, pre, pretv):
        self.sid, self.pre, self.pretv = sid, pre, pretv
        self.ops = []           # (frame, seq, bytes)
        self.end = 0
        self.before = None
        self.scripts = {}
        self.post = None
        self.posttv = 0


class Room:
    def __init__(self, rid, name, people=False):
        self.id, self.name, self.people = rid, name, people
        self.rng = random.Random(OPT['seed'] + len(rid))
        self.set = [d for _, _, _, d in SETTINGS]
        self.set[SET_TANKS] = OPT['tanks'] - 2
        self.set[SET_ROUNDS] = OPT['rounds'] - 1
        self.set[SET_SKY] = 1
        self.p = [Seat() for _ in range(SEATS)]
        self.phase, self.round, self.rounds, self.turn, self.host = PH_WAIT, 0, 0, NO_SEAT, NO_SEAT
        self.dead_t, self.result, self.wind = 0, NO_SEAT, 0
        self.tv, self.sid, self.epoch, self.seq, self.pal, self.sky = 0, 0, 0, 0, 0, 1
        self.t = None
        self.shot = None
        self.order, self.turn_i = [], -1
        self.conns = set()

    # ---------------------------------------------------------- seats
    def seat_of(self, name):
        for i, s in enumerate(self.p):
            if s.kind != KIND_EMPTY and s.name.upper() == name.upper():
                return i
        return -1

    def join(self, name):
        i = self.seat_of(name)
        if i >= 0:
            if self.p[i].kind == KIND_BOT:
                return -1
            self.p[i].conn = True
            return i
        if self.phase != PH_WAIT:
            return -1
        for i, s in enumerate(self.p):
            if s.kind == KIND_EMPTY:
                s.__init__()
                s.kind, s.name, s.conn, s.played = KIND_HUMAN, name, True, self.sid
                self.fix_host()
                return i
        return -1

    def fix_host(self):
        self.host = next((i for i, s in enumerate(self.p) if s.kind == KIND_HUMAN), NO_SEAT)

    def humans(self):
        return sum(1 for s in self.p if s.kind == KIND_HUMAN)

    def leave(self, i):
        if i < 0 or self.p[i].kind != KIND_HUMAN:
            return
        s = self.p[i]
        if self.phase == PH_WAIT:
            s.__init__()
        else:
            s.kind, s.conn = KIND_BOT, False
            s.name = self.bot_name()
        log('LEAVE', i)
        self.fix_host()
        if self.humans() == 0 and self.phase != PH_WAIT:
            self.reset()

    def bot_name(self):
        for n in self.rng.sample(BOTNAMES, len(BOTNAMES)):
            if self.seat_of(n) < 0:
                return n
        return 'BOT'

    def reset(self):
        for s in self.p:
            if s.kind == KIND_BOT:
                s.__init__()
            elif s.kind == KIND_HUMAN:
                n, c = s.name, s.conn
                s.__init__()
                s.kind, s.name, s.conn, s.played = KIND_HUMAN, n, c, self.sid
        self.phase, self.round, self.turn, self.result = PH_WAIT, 0, NO_SEAT, NO_SEAT
        self.t, self.shot = None, None
        self.fix_host()
        log('PHASE', self.phase, self.round)

    # ---------------------------------------------------------- the course
    def start(self):
        n = 2 + self.set[SET_TANKS]
        for s in self.p:
            if sum(1 for q in self.p if q.kind != KIND_EMPTY) >= n:
                break
            if s.kind == KIND_EMPTY:
                s.__init__()
                s.kind, s.tier, s.name = KIND_BOT, self.rng.randrange(8), self.bot_name()
        for s in self.p:
            if s.kind != KIND_EMPTY:
                s.cash, s.wins, s.score, s.inv = self.set[SET_CASH] * 25000, 0, 0, [0] * N_ITEMS
                s.weapon, s.angle, s.power = 0, 90, 200
        self.round, self.rounds = 0, 1 + self.set[SET_ROUNDS]
        self.epoch = (self.epoch + 1) & 255
        log('START tanks', n, 'rounds', self.rounds)
        self.enter_shop()

    def enter_shop(self):
        self.phase, self.turn = PH_SHOP, NO_SEAT
        self.dead_t = time.time() + OPT['shop']
        for s in self.p:
            s.done = s.kind != KIND_HUMAN
            if s.kind == KIND_BOT:
                self.bot_shop(s)
        log('PHASE', self.phase, self.round)

    def bot_shop(self, s):
        for _ in range(3):
            w = self.rng.choice([1, 2, 12, 13, 25, 31])
            name, price, bundle, arms = ITEMS[w]
            if arms <= self.set[SET_ARMS] and s.cash >= price and s.inv[w] + bundle <= 99:
                s.cash -= price
                s.inv[w] += bundle

    def start_round(self):
        self.round += 1
        self.seq = (self.seq + 1) & 255
        self.result = NO_SEAT
        self.sky = self.rng.randrange(7)
        self.pal = self.rng.randrange(8)
        self.wind = self.rng.randrange(-20, 21)
        self.t = Terrain(self.rng)
        seats = [i for i, s in enumerate(self.p) if s.kind != KIND_EMPTY]
        self.rng.shuffle(seats)
        gap = WORLD_W // (len(seats) + 1)
        for k, i in enumerate(seats):
            s = self.p[i]
            s.x = float(gap * (k + 1) + self.rng.randrange(-gap // 4, gap // 4 + 1))
            s.y = float(self.t.surface(int(s.x)))
            s.alive, s.energy, s.shield, s.shp = True, 100, I_NONE, 0
            s.angle, s.power, s.weapon = 90, 200, 0
            s.played = self.sid
        self.flatten_under_tanks()
        self.tv = (self.tv + 1) % 255
        self.shot = None
        self.order = sorted(seats)
        self.rng.shuffle(self.order)
        self.turn_i = -1
        log('ROUND', self.round, 'of', self.rounds, 'tanks', len(seats))
        self.begin_aim()

    def flatten_under_tanks(self):
        for s in self.p:
            if s.kind == KIND_EMPTY or not s.alive:
                continue
            y = int(s.y)
            for x in range(int(s.x) - 14, int(s.x) + 15):
                if 0 <= x < WORLD_W:
                    col = self.t.c[x]
                    for yy in range(0, y):
                        col[yy] = 0
                    for yy in range(y, WORLD_H):
                        if yy < y + 30:
                            col[yy] = 1

    def alive(self):
        return [i for i in self.order if self.p[i].alive]

    def begin_aim(self):
        live = self.alive()
        if len(live) <= 1:
            self.end_round()
            return
        self.phase = PH_AIM
        self.dead_t = time.time() + OPT['aim']
        n = len(self.order)
        for k in range(1, n + 1):
            i = self.order[(self.turn_i + k) % n]
            if self.p[i].alive:
                self.turn_i = (self.turn_i + k) % n
                self.turn = i
                break
        s = self.p[self.turn]
        s.power = min(s.power, s.energy * 10)
        if s.kind == KIND_BOT:
            s.fire_at = time.time() + OPT['bot']
            self.bot_aim(self.turn)
        log('PHASE', self.phase, self.round, 'turn', self.turn)

    def end_round(self):
        self.phase, self.turn = PH_ROUNDEND, NO_SEAT
        self.dead_t = time.time() + OPT['end']
        live = self.alive()
        for i in live:
            self.p[i].wins += 1
            self.p[i].score += 5000
            self.p[i].cash += 5000
        self.result = live[0] if len(live) == 1 else NO_SEAT
        log('ROUNDEND', self.round, 'winner', self.result)

    def game_over(self):
        self.phase, self.turn = PH_GAMEOVER, NO_SEAT
        self.dead_t = time.time() + 2 * OPT['end']
        best = max((i for i, s in enumerate(self.p) if s.kind != KIND_EMPTY),
                   key=lambda i: (self.p[i].wins, self.p[i].score))
        self.result = best
        log('GAMEOVER winner', best)

    def tick(self):
        now = time.time()
        for i, s in enumerate(self.p):
            if s.kind == KIND_HUMAN and not s.conn and self.phase != PH_WAIT:
                pass
        if self.phase == PH_SHOP:
            if now >= self.dead_t or all(s.done for s in self.p if s.kind == KIND_HUMAN and s.conn):
                self.start_round()
        elif self.phase == PH_AIM:
            s = self.p[self.turn]
            if s.kind == KIND_BOT and s.fire_at and now >= s.fire_at:
                s.fire_at = None
                self.resolve(self.turn)
            elif now >= self.dead_t:
                self.resolve(self.turn)
        elif self.phase == PH_SHOT:
            if now >= self.dead_t or all(s.played == self.sid for s in self.p if s.kind == KIND_HUMAN and s.conn):
                if len(self.alive()) <= 1:
                    self.end_round()
                else:
                    self.begin_aim()
        elif self.phase == PH_ROUNDEND:
            if now >= self.dead_t:
                if self.round >= self.rounds:
                    self.game_over()
                else:
                    self.enter_shop()
        elif self.phase == PH_GAMEOVER:
            if now >= self.dead_t:
                self.reset()

    # ---------------------------------------------------------- actions
    def act(self, i, act, a):
        def arg(k):
            return a[k] if k < len(a) else 0
        if act == ACT_LEAVE:
            self.leave(i)
            return
        if i < 0 or self.p[i].kind != KIND_HUMAN:
            return
        s = self.p[i]
        if act == ACT_START:
            if self.phase == PH_WAIT and i == self.host:
                self.start()
        elif act == ACT_DONE:
            s.done = True
            log('DONE', i, 'phase', self.phase)
        elif act == ACT_BUY:
            it = arg(0)
            ok = False
            if self.phase == PH_SHOP and it < N_ITEMS and it != 0:
                name, price, bundle, arms = ITEMS[it]
                for _ in range(max(arg(1), 1)):
                    if arms > self.set[SET_ARMS] or s.cash < price or s.inv[it] + bundle > 99:
                        break
                    s.cash -= price
                    s.inv[it] += bundle
                    ok = True
            log('BUY', i, it, 'ok' if ok else 'refused', 'cash', s.cash)
        elif act == ACT_SELL:
            it = arg(0)
            if self.phase == PH_SHOP and 0 < it < N_ITEMS:
                name, price, bundle, arms = ITEMS[it]
                n = min(max(arg(1), 1), s.inv[it])
                s.inv[it] -= n
                s.cash += n * price * 8 // 10 // bundle
                log('SELL', i, it, n)
        elif act == ACT_AIM:
            if self.can_aim(i):
                s.angle = min(arg(0), 180)
                s.power = min(arg(1) | arg(2) << 8, s.energy * 10)
        elif act == ACT_WEAPON:
            w = arg(0)
            if w < N_WEAPONS and (w == 0 or s.inv[w] > 0):
                s.weapon = w
        elif act == ACT_FIRE:
            if self.can_aim(i):
                s.angle = min(arg(0), 180)
                s.power = min(arg(1) | arg(2) << 8, s.energy * 10)
                w = arg(3)
                if w < N_WEAPONS and (w == 0 or s.inv[w] > 0):
                    s.weapon = w
                self.resolve(i)
        elif act == ACT_USE:
            it = arg(0)
            if s.inv[it] > 0 and (self.phase in (PH_AIM, PH_DEFENSE)):
                if it == I_BATTERY and s.energy < 100:
                    s.inv[it] -= 1
                    s.energy = min(100, s.energy + 10)
                elif I_DEFLECTOR <= it <= I_SUPER_DEFLECTOR:
                    s.inv[it] -= 1
                    s.shield, s.shp = it, 100
                elif it == I_PARACHUTE:
                    s.chute = not s.chute
                elif it == I_FUSE:
                    s.fuse = not s.fuse
                log('USE', i, it)
        elif act == ACT_DRIVE:
            if self.can_aim(i) and s.inv[I_FUEL] > 0:
                nx = s.x + (4 if arg(0) else -4)
                if 12 <= nx <= WORLD_W - 12:
                    s.inv[I_FUEL] -= 1
                    s.x = nx
                    s.y = float(self.t.surface(int(nx)))

    def can_aim(self, i):
        return self.phase == PH_AIM and self.turn == i and self.p[i].alive

    # ---------------------------------------------------------- bots
    def bot_aim(self, i):
        s = self.p[i]
        foes = [j for j in self.alive() if j != i]
        j = self.rng.choice(foes)
        f = self.p[j]
        w = next((w for w in (2, 1, 13, 12, 31, 25) if s.inv[w] > 0), 0)
        s.weapon = w
        best = None
        cols = [client_col(self.t, x, *CL) for x in range(CL[0])]
        for ang in (45, 55, 65, 35) if f.x > s.x else (135, 125, 115, 145):
            for pw in range(100, min(1000, s.energy * 10) + 1, 25):
                hx, hy, n, hit = self.trace(i, ang, pw, CL, cols)
                d = abs(hx - f.x / 2)
                if best is None or d < best[0]:
                    best = (d, ang, pw)
        d, ang, pw = best
        miss = self.rng.choice([0, 0, 25, -25, 50])     # (not always a hit)
        s.angle, s.power = ang, max(50, min(s.energy * 10, pw + miss))

    # ---------------------------------------------------------- shots
    def barrel(self, s, caps):
        w, h = caps
        x = s.x * w / WORLD_W
        y = s.y * h / WORLD_H - 4
        return x + 4 * math.cos(math.radians(s.angle)), y - 4 * math.sin(math.radians(s.angle))

    def trace(self, i, ang, pw, caps, cols=None):
        """the shell from seat i's barrel on the client's integers: (x, y, steps, seat hit or -1)"""
        w, h = caps
        if cols is None:
            cols = [client_col(self.t, x, w, h) for x in range(w)]
        s = self.p[i]
        sv = (s.angle, s.power)
        s.angle, s.power = ang, pw
        bx, by = self.barrel(s, caps)
        s.angle, s.power = sv
        X, Y = int(round(bx * 16)) << 8, int(round(by * 16)) << 8
        v = pw / 1000.0 * 5.0 * w / 320.0
        VX = int(round(v * math.cos(math.radians(ang)) * 4096))
        VY = int(round(-v * math.sin(math.radians(ang)) * 4096))
        AX, AY = int(self.wind * 0.6), 205 * h // 200
        n = 0
        while n < 1200:
            X += VX
            Y += VY
            VX += AX
            VY += AY
            n += 1
            px, py = X >> 12, Y >> 12
            if px < 0 or px >= w:
                return px, py, n, -2
            if py >= h:
                return px, h - 1, n, -1
            if py >= 0 and cols[px][py]:
                return px, py, n, -1
            for j, q in enumerate(self.p):
                if j != i and q.alive and q.kind != KIND_EMPTY:
                    tx, ty = q.x * w / WORLD_W, q.y * h / WORLD_H
                    if abs(px - tx) <= 6 and ty - 6 <= py < ty:
                        return px, py, n, j
        return X >> 12, Y >> 12, n, -2

    def resolve(self, i):
        s = self.p[i]
        w = s.weapon
        if w and s.inv[w] <= 0:
            w = 0
        if w:
            s.inv[w] -= 1
        s.power = min(s.power, s.energy * 10)
        pre, pretv = self.t.clone(), self.tv
        sid = 1 if self.sid >= 255 else self.sid + 1
        shot = Shot(sid, pre, pretv)
        shot.before = [(q.alive, q.x, q.y, q.energy, q.shield, q.shp, q.angle) for q in self.p]
        log('FIRE', i, 'kind', s.kind, 'weapon', w, ITEMS[w][0], 'angle', s.angle, 'power', s.power)
        sc = Script(self, shot, i, w)
        sc.make()
        for _ in range(OPT['pad'] // 2):       # (--pad: bytes the client reads and does not show: a long script)
            sc.op(0, OP_SHAKE, 1)
        self.tv = (self.tv + 1) % 255
        self.sid = sid
        shot.post, shot.posttv = self.t, self.tv
        self.shot = shot
        self.shot_t = time.time()
        self.phase = PH_SHOT
        self.dead_t = time.time() + shot.end / HZ + 4.0
        log('SHOT', sid, 'frames', shot.end, 'ops', len(shot.ops))

    # ---------------------------------------------------------- the STATE
    def state(self, seat, played, caps):
        w, h = caps
        st = bytearray(STATE_SIZE)
        gated = self.shot is not None and played != self.shot.sid
        st[0] = PH_SHOT if gated else self.phase
        st[1], st[2], st[3], st[4] = self.round, self.rounds, self.host, self.turn
        if self.phase != PH_WAIT:
            st[5] = max(0, min(255, int(math.ceil(self.dead_t - time.time()))))
        st[6], st[7] = self.set[SET_MODE], sum(1 for s in self.p if s.kind != KIND_EMPTY)
        st[8:10] = le16(self.wind)
        st[10], st[11] = 0, self.sky
        st[12] = self.shot.pretv if gated else self.tv
        st[13], st[14], st[15] = self.sid, self.epoch, self.seq
        st[16] = sum(1 for c in self.conns if c.seat < 0)
        st[17], st[18], st[19] = self.result, seat if seat >= 0 else NO_SEAT, self.pal
        st[20:22] = le16(len(CAT))
        st[22], st[23] = CAT_SUM
        st[24] = 1 if self.people else 0
        for k in range(len(SETTINGS)):
            st[OFF_SETTINGS + k] = self.set[k]
        for i, s in enumerate(self.p):
            o = OFF_SEATS + i * SEAT_SIZE
            nm = s.name.upper().encode()[:8]
            st[o:o + len(nm)] = nm
            st[o + 8], st[o + 9], st[o + 10] = i, s.kind, s.tier
            alive, x, y, en, sh, shp, ang = s.alive, s.x, s.y, s.energy, s.shield, s.shp, s.angle
            if gated:
                alive, x, y, en, sh, shp, ang = self.shot.before[i]
            st[o + 11], st[o + 12], st[o + 13], st[o + 14] = max(0, int(en)), sh, shp, ang
            st[o + 15:o + 17] = le16(s.power)
            if s.kind != KIND_EMPTY and self.t is not None:
                st[o + 17:o + 19] = le16(int(x * w / WORLD_W))
                st[o + 19] = min(h - 1, int(y * h / WORLD_H))
            st[o + 20] = s.weapon
            fl = (PF_ALIVE if alive and s.kind != KIND_EMPTY else 0) | (PF_CONN if s.conn else 0)
            fl |= (PF_CHUTE if s.chute else 0) | (PF_FUSE if s.fuse else 0) | (PF_DONE if s.done else 0)
            fl |= PF_DEFENSE if s.inv[I_DEFENSE] else 0
            st[o + 21], st[o + 22] = fl, min(255, s.wins)
            st[o + 23:o + 25] = le16(max(0, s.score // 10))
        if 0 <= seat < SEATS:
            s = self.p[seat]
            st[OFF_CASH:OFF_CASH + 4] = max(0, s.cash).to_bytes(4, 'little')
            st[OFF_FUEL] = min(255, s.inv[I_FUEL])
            st[OFF_GUIDE], st[OFF_TARGET] = I_NONE, NO_SEAT
            for k in range(N_ITEMS):
                st[OFF_INV + k] = min(99, s.inv[k])
            st[OFF_INV] = 99
        else:
            st[OFF_GUIDE], st[OFF_TARGET] = I_NONE, NO_SEAT
        return bytes(st)


CL = (320, 200)                 # (the stand-in plays every script at the gate's shape)


class Script:
    """one shot as ops in client frames and pixels (for the 320 x 200 shape)"""

    def __init__(self, room, shot, i, w):
        self.r, self.shot, self.i, self.w = room, shot, i, w
        self.seq = 0
        self.slot = 0
        self.dmg = {}

    def op(self, f, *parts):
        b = bytearray()
        for p in parts:
            b += bytes(p) if isinstance(p, (bytes, bytearray)) else bytes([p & 255])
        self.seq += 1
        self.shot.ops.append((f, self.seq, bytes(b)))
        self.shot.end = max(self.shot.end, f + 1)

    def cols(self):
        w, h = CL
        return [client_col(self.r.t, x, w, h) for x in range(w)]

    def settle(self, f, x0, x1, frames):
        w, h = CL
        x0, x1 = max(0, x0 - 2), min(w, x1 + 3)
        x = x0
        while x < x1:
            b = bytearray()
            n = 0
            while x < x1 and n < 255 and len(b) < 180:
                b += entry(client_col(self.r.t, x, w, h))
                x += 1
                n += 1
            self.op(f, OP_SETTLE, le16(x - n), n, frames, b)

    def cut(self, cx, cy, rad):
        """a crater: world cells in the circle made air; columns' dirt falls"""
        wx, wy, wr = cx * 2, cy * 2, rad * 2
        for x in range(max(0, wx - wr), min(WORLD_W, wx + wr + 1)):
            d = int(math.sqrt(max(0, wr * wr - (x - wx) ** 2)))
            col = self.r.t.c[x]
            for y in range(max(0, wy - d), min(WORLD_H, wy + d + 1)):
                col[y] = 0

    def fill(self, cx, cy, rad):
        wx, wy, wr = cx * 2, cy * 2, rad * 2
        for x in range(max(0, wx - wr), min(WORLD_W, wx + wr + 1)):
            d = int(math.sqrt(max(0, wr * wr - (x - wx) ** 2)))
            col = self.r.t.c[x]
            for y in range(max(0, wy - d), min(WORLD_H, wy + d + 1)):
                col[y] = 1

    def fall(self, x0, x1):
        """the dirt in these client columns falls to rest (above the first air-dirt boundary from below)"""
        for x in range(max(0, x0 * 2), min(WORLD_W, x1 * 2 + 2)):
            col = self.r.t.c[x]
            n = sum(col)
            # keep any cave in the bedrock below 330: only the part above it falls
            for y in range(WORLD_H):
                col[y] = 1 if y >= WORLD_H - n else 0

    def damage(self, f, cx, cy, rad, mult=1.0):
        w, h = CL
        for j, q in enumerate(self.r.p):
            if not q.alive or q.kind == KIND_EMPTY:
                continue
            tx, ty = q.x * w / WORLD_W, q.y * h / WORLD_H - 3
            d = math.hypot(tx - cx, ty - cy)
            if d > rad + 4:
                continue
            amt = int(min(100, (1.0 - d / (rad + 5)) * 70 * mult + 15))
            if q.shield != I_NONE and q.shp > 0:
                take = min(q.shp, amt)
                q.shp -= take
                amt -= take
                self.op(f, OP_SHIELD, j, SH_BREAK if q.shp <= 0 else SH_HIT, q.shp)
                if q.shp <= 0:
                    q.shield = I_NONE
            if amt <= 0:
                continue
            q.energy = max(0, q.energy - amt)
            by = self.r.p[self.i]
            if j != self.i:
                by.score += amt * 30
                by.cash += amt * 30
            self.op(f, OP_DAMAGE, j, amt, q.energy)
            if q.energy <= 0:
                q.alive = False
                self.op(f + 1, OP_DEATH, j, self.r.rng.randrange(8))
                self.op(f + 1, OP_EXPLODE, le16(int(tx)), le16(int(ty)), 9, 9, EX_DEATH, 20)
                self.op(f + 1, OP_SOUND, 12, 2)
                if j != self.i:
                    by.score += 500
                    by.cash += 500

    def tanks_fall(self, f):
        w, h = CL
        for j, q in enumerate(self.r.p):
            if not q.alive or q.kind == KIND_EMPTY:
                continue
            ny = float(self.r.t.surface(int(q.x)))
            if ny > q.y + 1:
                fr = max(4, int((ny - q.y) / 4))
                q.y = ny
                self.op(f, OP_FALL, j, le16(int(q.x * w / WORLD_W)), min(h - 1, int(ny * h / WORLD_H)), fr,
                        1 if q.chute else 0)

    def arc(self, f0, ang, pw, style, x=None, y=None, vx=None, vy=None):
        """an OP_ARC from the barrel (or a given keyframe): where it ends"""
        w, h = CL
        cols = self.cols()
        s = self.r.p[self.i]
        if x is None:
            bx, by = self.r.barrel(s, CL)
            X, Y = int(round(bx * 16)) << 8, int(round(by * 16)) << 8
            v = pw / 1000.0 * 5.0
            VX = int(round(v * math.cos(math.radians(ang)) * 4096))
            VY = int(round(-v * math.sin(math.radians(ang)) * 4096))
        else:
            X, Y, VX, VY = x, y, vx, vy
        X, Y = (X >> 8) << 8, (Y >> 8) << 8     # (the start goes as 12.4)
        AX, AY = int(self.r.wind * 0.6), 205
        X0, Y0, VX0, VY0 = X, Y, VX, VY
        n, hit, apex = 0, -1, None
        while n < 1200:
            X += VX
            Y += VY
            VX += AX
            VY += AY
            n += 1
            if apex is None and VY >= 0:
                apex = (n, X, Y, VX, VY)
            px, py = X >> 12, Y >> 12
            if px < 0 or px >= w:
                hit = -2
                break
            if py >= h:
                py = h - 1
                break
            if py >= 0 and cols[px][py]:
                break
            stop = False
            for j, q in enumerate(self.r.p):
                if j != self.i and q.alive and q.kind != KIND_EMPTY:
                    tx, ty = q.x * w / WORLD_W, q.y * h / WORLD_H
                    if abs(px - tx) <= 6 and ty - 6 <= py < ty:
                        hit, stop = j, True
            if stop:
                break
        slot = self.slot
        self.slot = (self.slot + 1) % 16
        self.op(f0, OP_ARC, slot, style, le16(X0 >> 8), le16(Y0 >> 8), le24(VX0), le24(VY0), le16(AX), le16(AY),
                le16(n))
        self.last_slot = slot
        return f0 + n, X >> 12, Y >> 12, hit, apex

    def path(self, f, x, y, steps, style):
        """an OP_PATH from (x, y): steps of (dx, dy)"""
        b = bytes([(dx & 15) << 4 | (dy & 15) for dx, dy in steps])
        slot = self.slot & 3
        self.op(f, OP_PATH, slot, style, le16(x), le16(y), len(b), b)
        return f + len(b)

    def make(self):
        r, s, w = self.r, self.r.p[self.i], self.w
        beh, rad = WEAPON[w].split(':')
        rad = int(rad)
        f = 0
        if r.p[self.i].kind == KIND_BOT and r.rng.random() < 0.5:
            t = r.rng.choice(PHRASES)
            self.op(0, OP_TALK, self.i, len(t), t.encode())
        self.op(0, OP_FIRE, self.i, s.angle, le16(s.power), w)
        self.op(0, OP_SOUND, SND_FIRE, 1)
        if beh == 'laser':
            cx, cy = r.barrel(s, CL)
            dx, dy = math.cos(math.radians(s.angle)), -math.sin(math.radians(s.angle))
            cols = self.cols()
            x, y, k = cx, cy, 0
            while 0 <= x < 320 and y < 200 and k < 400:
                if y >= 0 and cols[int(x)][int(y)] and k > 6:
                    break
                x, y, k = x + dx, y + dy, k + 1
            self.op(2, OP_BEAM, le16(int(cx)), le16(int(cy)), le16(int(x)), le16(int(y)), 0, 30)
            self.op(2, OP_SOUND, SND_LASER, 2)
            self.cut(int(x), int(y), 4)
            self.damage(32, x, y, 6, 1.5)
            self.settle(32, int(x) - 5, int(x) + 5, 0)
            self.shot.end = max(self.shot.end, 40)
            return
        style = ST_SMOKE | (self.i << 4) if beh == 'smoke' else ST_TRACER if beh == 'tracer' else ST_SHELL
        f, x, y, hit, apex = self.arc(1, s.angle, s.power, style)
        main = self.last_slot
        if beh == 'mirv' and apex and hit == -1:
            n0, X, Y, VX, VY = apex
            ends = []
            for k in range(-2, 3):
                fe, xe, ye, he, _ = self.arc(1 + n0, 0, 0, ST_BOMBLET, X, Y, VX + k * 700, VY)
                ends.append((fe, xe, ye))
            self.op(1 + n0, OP_STOP, main)
            for fe, xe, ye in ends:
                if 0 <= xe < 320:
                    self.blast(fe, xe, ye, rad, EX_FIRE)
            return
        if hit == -2:                   # (out past the edge)
            return
        if beh in ('tracer', 'smoke'):
            return
        if beh in ('blast', 'nuke', 'mirv', 'hop'):
            self.blast(f, x, y, rad, EX_NUKE if beh == 'nuke' else EX_FIRE)
            if beh == 'hop':
                self.blast(f + 25, min(319, x + 12), y, rad - 3, EX_FIRE)
            return
        if beh == 'plasma':
            self.op(f, OP_EXPLODE, le16(x), le16(y), rad, rad, EX_PLASMA, 24)
            self.op(f, OP_SOUND, SND_PLASMA, 2)
            self.damage(f + 24, x, y, rad, 1.2)
            return
        if beh == 'clear':
            self.op(f, OP_EXPLODE, le16(x), le16(y), rad, rad, EX_CLEAR, 16)
            self.op(f, OP_SOUND, SND_BOOM, 1)
            self.cut(x, y, rad)
            self.settle(f + 16, x - rad, x + rad, 0)
            self.fall(x - rad, x + rad)
            self.settle(f + 17, x - rad, x + rad, 12)
            self.tanks_fall(f + 18)
            return
        if beh in ('dirt', 'mud'):
            if beh == 'mud':
                cells = []
                for k in range(rad * 3):
                    cx2 = max(0, min(319, x + r.rng.randrange(-rad, rad + 1)))
                    cy2 = max(0, min(199, y - r.rng.randrange(0, rad // 2 + 1)))
                    cells.append((cx2, cy2))
                b = b''.join(le16(cx2) + bytes([cy2]) for cx2, cy2 in cells)
                self.op(f, OP_FLOW, 1, 30, 0, len(cells), b)
                for cx2, cy2 in cells:
                    self.fill(cx2, cy2, 1)
            else:
                self.op(f, OP_DIRT, le16(x), le16(y), rad, rad, 20)
                self.fill(x, y, rad)
            self.op(f, OP_SOUND, SND_DIRT, 1)
            self.settle(f + 20, x - rad, x + rad, 0)
            self.fall(x - rad, x + rad)
            self.settle(f + 21, x - rad, x + rad, 10)
            self.tanks_fall(f + 22)
            return
        if beh == 'fire':
            cells = []
            cols = self.cols()
            for k in range(rad * 2):
                cx2 = max(0, min(319, x + r.rng.randrange(-rad, rad + 1)))
                top = next((yy for yy in range(200) if cols[cx2][yy]), 200)
                for yy in (top - 1, top - 2):
                    if 0 <= yy < 200:
                        cells.append((cx2, yy))
            for k in range(0, len(cells), 50):
                part = cells[k:k + 50]
                b = b''.join(le16(cx2) + bytes([cy2]) for cx2, cy2 in part)
                self.op(f + k // 50 * 10, OP_FLOW, 0, 20, 40, len(part), b)
            self.op(f, OP_SOUND, SND_NAPALM, 2)
            self.damage(f + 40, x, y, rad, 0.8)
            self.shot.end = max(self.shot.end, f + 80)
            return
        if beh == 'roller':
            cols = self.cols()
            steps, px, py = [], x, y - 1
            for k in range(120):
                best = None
                for dx in (-1, 1):
                    nx = px + dx
                    if 0 <= nx < 320:
                        top = next((yy for yy in range(200) if cols[nx][yy]), 200) - 1
                        if top > py or (best is None and top == py and k < 3):
                            best = (dx, max(-8, min(7, top - py)))
                if not best:
                    break
                steps.append(best)
                px, py = px + best[0], py + best[1]
            fe = self.path(f, x, y - 1, steps, ST_ROLLER)
            self.op(f, OP_SOUND, SND_ROLL, 1)
            self.blast(fe, px, py, rad, EX_FIRE)
            return
        if beh in ('drill', 'mole'):
            steps = [(0, 1)] * rad
            if beh == 'mole':
                steps = [(1 if s.angle < 90 else -1, 1)] * (rad // 2) + [(1 if s.angle < 90 else -1, 0)] * (rad // 2)
            fe = self.path(f, x, y, steps, ST_DIGGER)
            self.op(f, OP_SOUND, SND_DIG, 1)
            px, py = x, y
            for dx, dy in steps:
                px, py = px + dx, py + dy
                self.cut(px, py, 1)
            self.settle(fe, min(x, px) - 2, max(x, px) + 2, 0)
            if beh == 'mole':
                self.blast(fe + 1, px, py, rad // 2, EX_FIRE)
            return
        if beh == 'quake':
            self.op(f, OP_SHAKE, 30)
            self.op(f, OP_SOUND, SND_BOOM, 3)
            self.fall(0, 319)
            self.settle(f + 2, 0, 319, 30)
            self.tanks_fall(f + 32)
            self.shot.end = max(self.shot.end, f + 40)
            return
        self.blast(f, x, y, rad, EX_FIRE)

    def blast(self, f, x, y, rad, kind):
        fr = 12 + rad
        self.op(f, OP_EXPLODE, le16(x), le16(y), rad, rad, kind, fr)
        self.op(f, OP_SOUND, 2 if kind == EX_NUKE else 1, min(3, rad // 8))
        if kind == EX_NUKE:
            self.op(f, OP_FLASH, 1, 8)
        self.cut(x, y, rad)
        self.damage(f + fr, x, y, rad, 1.0)
        self.settle(f + fr, x - rad, x + rad, 0)
        self.fall(x - rad, x + rad)
        self.settle(f + fr + 1, x - rad, x + rad, 12)
        self.tanks_fall(f + fr + 2)


def script_segments(shot, buf):
    """the ops in frame order, WAITs between frames, cut into segments of at most buf bytes"""
    ops = sorted(shot.ops, key=lambda o: (o[0], o[1]))
    segs, cur, f = [], bytearray(), 0
    room = buf - 1

    def put(b):
        nonlocal cur
        if len(cur) + len(b) > room and cur:
            segs.append(bytes(cur) + b'\0')
            cur = bytearray()
        cur += b

    def wait(to):
        nonlocal f
        while to > f:
            n = min(to - f, 256)
            put(bytes([OP_WAIT, n & 255]))
            f += n
    for fr, _, b in ops:
        wait(fr)
        put(b)
    wait(shot.end)
    segs.append(bytes(cur) + b'\0')
    return segs


def script_frames(sid, seg, last, b):
    out, off = [], 0
    while True:
        n = min(len(b) - off, MAXPAY - 5)
        p = bytearray([sid, seg, 0]) + le16(off) + b[off:off + n]
        off += n
        if off >= len(b):
            p[2] |= S_LAST_FRAME | (S_LAST_SEG if last else 0)
        out.append(bytes(p))
        if off >= len(b):
            return out


# ------------------------------------------------------------------ the connections
ROOMS = []


def room(rid):
    for r in ROOMS:
        if r.id.lower() == rid.lower():
            return r
    return None


class Conn:
    def __init__(self, sock, addr):
        self.s, self.addr = sock, addr
        self.room, self.seat, self.name, self.watch = None, -1, '', False
        self.caps, self.buf, self.plat, self.flags = CL, 1024, 0, 0
        self.last, self.q = None, []
        self.sent = self.taken = 0
        self.acked, self.ack, self.ack_seq, self.last_seq = False, False, 0, 0
        self.cat_sent, self.tv, self.have = 0, -1, None
        self.seg, self.seg_sent, self.played = 0, False, 0
        self.alive = True
        self.total = 0
        self.t0 = time.time()
        self.seg_t = None
        self.wlock = threading.Lock()
        self.outq = []          # (due, bytes) for --delay-ms
        self.maxflight = 0
        self.kick = threading.Event()   # (the server's own writer runs on every frame received, as its poke)

    # -------------------------------------------------- the line (with the delay)
    def write(self, b):
        if OPT['delay']:
            with self.wlock:
                self.outq.append((time.time() + OPT['delay'], b))
        else:
            self.s.sendall(b)

    def delayed_writer(self):
        while self.alive:
            with self.wlock:
                now = time.time()
                due = [x for x in self.outq if x[0] <= now]
                self.outq = [x for x in self.outq if x[0] > now]
            for _, b in due:
                try:
                    self.s.sendall(b)
                except OSError:
                    self.alive = False
            time.sleep(0.002)

    def reader(self):
        buf = bytearray()
        pend = []               # (due, frame) for the delay
        self.s.settimeout(0.005 if OPT['delay'] else 0.05)
        last_rx = time.time()
        while self.alive:
            try:
                d = self.s.recv(512)
                if not d:
                    break
                last_rx = time.time()
            except socket.timeout:
                d = b''
                if time.time() - last_rx > 35:
                    log('IDLE drop', self.name)
                    break
            except OSError:
                break
            if d and OPT.get('trace'):
                log('RX', d.hex())
            for c in d:
                if c:
                    if len(buf) < 2 * MAXFRAME:
                        buf.append(c)
                    continue
                f = unframe(bytes(buf))
                if f is None:
                    log('BADFRAME from client', bytes(buf).hex())
                buf = bytearray()
                if f is None:
                    continue
                pend.append((time.time() + OPT['delay'], f))
            now = time.time()
            while pend and pend[0][0] <= now:
                typ, p = pend.pop(0)[1]
                if not self.frame(typ, p):
                    self.alive = False
                    break
                self.kick.set()
        self.alive = False

    def queue(self, f):
        self.q.append(f)

    def frame(self, typ, p):
        with LOCK:
            return self._frame(typ, p)

    def _frame(self, typ, p):
        if typ == ord('H'):
            if len(p) < HELLO_LEN:
                return False
            if self.room:
                self.part()
            w = p[18] | p[19] << 8
            h, par, hz = p[20], p[21], p[22]
            self.buf = p[25] | p[26] << 8
            self.flags, self.plat = p[28], p[29]
            rid = p[2:10].split(b'\0')[0].decode('latin-1').strip()
            self.name = p[10:18].split(b'\0')[0].decode('latin-1').strip().upper()
            log('HELLO version', p[0], 'flags', p[1], 'room', rid, 'name', self.name, 'w', w, 'h', h, 'par', par,
                'hz', hz, 'tankw', p[23], 'tankh', p[24], 'buf', self.buf, 'bands', p[27], 'caps', p[28],
                'plat', p[29])
            self.last, self.q, self.acked, self.ack = None, [], False, False
            self.cat_sent, self.tv, self.have, self.seg, self.seg_sent = 0, -1, None, 0, False
            if p[0] != VERSION:
                self.queue(frame(ord('E'), [ERR_VERSION]))
                return True
            if not (16 <= w <= 1024 and 16 <= h <= 240 and hz in (50, 60) and self.buf >= 128):
                self.queue(frame(ord('E'), [ERR_CAPS]))
                return True
            if (w, h) != CL:
                log('NOTE the stand-in draws its scripts for 320 x 200 only')
            r = room(rid)
            if r is None:
                self.queue(frame(ord('E'), [ERR_NO_ROOM]))
                log('ERROR no room', rid)
                return True
            self.caps = (w, h)
            self.room = r
            self.watch = bool(p[1] & 1) or not self.name
            r.conns.add(self)
            self.seat = -1 if self.watch else r.join(self.name)
            self.played = r.sid
            if r.shot and self.seat >= 0:
                r.p[self.seat].played = r.sid
            log('JOIN', rid, 'seat', self.seat)
        elif typ == ord('T'):
            lst = [r for r in ROOMS]
            for i, r in enumerate(lst):
                rec = r.id.encode().ljust(8, b'\0') + r.name.encode()[:12].ljust(12, b'\0') + \
                    bytes([r.humans(), SEATS, r.phase, r.round])
                self.queue(frame(ord('T'), bytes([i, len(lst)]) + rec))
            log('ROOMS', len(lst))
        elif typ == ord('A'):
            if len(p) < 2 or not self.room:
                return True
            again = self.acked and p[0] == self.last_seq
            self.last_seq, self.acked, self.ack, self.ack_seq = p[0], True, True, p[0]
            log('ACT seq', p[0], 'act', p[1], 'args', ' '.join('%d' % x for x in p[2:]), 'again' if again else '')
            if not again:
                self.room.act(self.seat, p[1], p[2:])
                if p[1] == ACT_LEAVE:
                    self.seat, self.watch = -1, True
        elif typ == ord('D'):
            if len(p) < 3:
                return False
            self.done3(p[0], p[1], p[2])
        elif typ == ord('W'):
            self.queue(frame(ord('Z')))
        elif typ == ord('R'):
            if len(p) < 8:
                return False
            log('RESYNC taken', p[0], 'tv', p[1], 'sid', p[2], 'seg', p[3], 'cat', p[6] | p[7] << 8)
            self.last, self.q = None, []
            self.sent = self.taken = p[0]
            if p[1] == 0xFF or p[1] != self.tv:
                self.tv, self.have = -1, None
            self.seg_sent = False
            self.cat_sent = min(p[6] | p[7] << 8, self.cat_sent)
        elif typ == ord('C'):
            if p:
                self.taken = p[0]
                if (self.sent - self.taken) & 255 > WINDOW:
                    log('CREDIT past what was sent: reset')
                    self.taken = self.sent
        elif typ == ord('B'):
            log('BYE', self.name)
            if self.room:
                self.room.act(self.seat, ACT_LEAVE, b'')
            return False
        elif typ == ord('P'):
            self.ack, self.ack_seq = True, 0
            log('PING')
        return True

    def done3(self, sid, seg, taken):
        with LOCK:
            r = self.room
            if self.seg_t is not None:
                log('DONE sid', sid, 'seg', seg, 'taken', taken, 'after %.3f s' % (time.time() - self.seg_t))
            else:
                log('DONE sid', sid, 'seg', seg, 'taken', taken)
            self.sent = self.taken = taken
            if not r or sid == 0 or not r.shot or sid != r.shot.sid or seg != self.seg or self.played == sid:
                return
            segs = self.segments(r.shot)
            if self.seg + 1 < len(segs):
                self.seg += 1
                self.seg_sent = False
                return
            self.played = sid
            self.seg, self.seg_sent = 0, False
            if self.seat >= 0:
                r.p[self.seat].played = sid
            log('PLAYED', sid, 'whole after %.3f s' % (time.time() - r.shot_t) if hasattr(r, 'shot_t') else '')
            post = entries(r.shot.post, *self.caps)
            if self.tv == r.shot.pretv:
                for f in terrain_frames(post, post, r.shot.pretv, r.shot.posttv):
                    self.queue(frame(ord('G'), f))
                self.have, self.tv = post, r.shot.posttv

    def segments(self, shot):
        k = self.buf
        if k not in shot.scripts:
            shot.scripts[k] = script_segments(shot, k)
        return shot.scripts[k]

    def part(self):
        r = self.room
        if r:
            r.conns.discard(self)
            if self.seat >= 0 and not any(c.seat == self.seat for c in r.conns):
                r.p[self.seat].conn = False
                if r.phase != PH_WAIT:
                    r.leave(self.seat)
                else:
                    r.p[self.seat].__init__()
                    r.fix_host()
        self.room = None

    def build(self):
        r = self.room
        if r.shot and self.played != r.shot.sid and r.phase != PH_SHOT:
            self.played, self.seg, self.seg_sent = r.shot.sid, 0, False
            if self.seat >= 0:
                r.p[self.seat].played = self.played
            log('SKIPPED to the end of shot', self.played)
        gated = r.shot is not None and self.played != r.shot.sid
        while self.cat_sent < len(CAT):
            n = min(len(CAT) - self.cat_sent, MAXPAY - 2)
            self.queue(frame(ord('K'), le16(self.cat_sent) + CAT[self.cat_sent:self.cat_sent + n]))
            self.cat_sent += n
        if r.t is not None:
            t, tv = (r.shot.pre, r.shot.pretv) if gated else (r.t, r.tv)
            if self.tv != tv:
                want = entries(t, *self.caps)
                have = self.have if self.tv >= 0 else None
                fr = terrain_frames(have, want, self.tv & 255, tv)
                for f in fr:
                    self.queue(frame(ord('G'), f))
                log('TERRAIN', 'whole' if have is None else 'changes', 'tv', tv, 'frames', len(fr))
                self.have, self.tv = want, tv
        st = r.state(self.seat, self.played, self.caps)
        if self.ack or st != self.last:
            for p in patches(self.last, st):
                self.queue(frame(ord('Q'), p))
            self.queue(frame(ord('C'), [self.ack_seq if self.ack else 0]))
            self.last, self.ack = st, False
        if gated and r.phase == PH_SHOT and not self.seg_sent:
            segs = self.segments(r.shot)
            if self.seg < len(segs):
                b = segs[self.seg]
                for f in script_frames(r.shot.sid, self.seg, self.seg == len(segs) - 1, b):
                    self.queue(frame(ord('S'), f))
                self.seg_sent = True
                self.seg_t = time.time()
                log('SEG sid', r.shot.sid, 'seg', self.seg, 'of', len(segs), 'bytes', len(b))

    def flush(self):
        inflight = (self.sent - self.taken) & 255
        out = bytearray()
        while self.q and inflight + len(out) + len(self.q[0]) <= WINDOW:
            out += self.q.pop(0)
        if not out and self.q and inflight == 0:
            out += self.q.pop(0)
        if out:
            self.sent = (self.sent + len(out)) & 255
            self.total += len(out)
            self.maxflight = max(self.maxflight, inflight + len(out))
            self.write(bytes(out))

    def writer(self):
        while self.alive:
            with LOCK:
                if self.room:
                    self.room.tick()
                behind = (self.sent - self.taken) & 255 > WINDOW // 2
                if self.room and not self.q and (self.ack or not behind):
                    self.build()
                try:
                    self.flush()
                except OSError:
                    self.alive = False
            self.kick.wait(0.05)
            self.kick.clear()

    def run(self):
        log('CONNECT', self.addr)
        if OPT['delay']:
            threading.Thread(target=self.delayed_writer, daemon=True).start()
        threading.Thread(target=self.writer, daemon=True).start()
        self.reader()
        with LOCK:
            self.part()
        secs = time.time() - self.t0
        log('CLOSED out', self.total, 'bytes in %.1f s' % secs, '(%.0f B/s)' % (self.total / max(secs, 0.1)),
            'most in flight', self.maxflight)
        try:
            self.s.close()
        except OSError:
            pass


def ticker():
    while True:
        with LOCK:
            for r in ROOMS:
                if not r.conns:
                    r.tick()
        time.sleep(0.05)


def main(argv):
    global LOG
    if not argv:
        sys.exit(__doc__)
    d = argv[0]
    a = argv[1:]
    while a:
        k = a.pop(0)
        if k == '--tanks':
            OPT['tanks'] = int(a.pop(0))
        elif k == '--rounds':
            OPT['rounds'] = int(a.pop(0))
        elif k == '--bot-ms':
            OPT['bot'] = int(a.pop(0)) / 1000.0
        elif k == '--shop-s':
            OPT['shop'] = float(a.pop(0))
        elif k == '--aim-s':
            OPT['aim'] = float(a.pop(0))
        elif k == '--end-s':
            OPT['end'] = float(a.pop(0))
        elif k == '--delay-ms':
            OPT['delay'] = int(a.pop(0)) / 1000.0
        elif k == '--pad':
            OPT['pad'] = int(a.pop(0))
        elif k == '--seed':
            OPT['seed'] = int(a.pop(0))
        else:
            sys.exit('barrage_fake.py: what is %s?' % k)
    os.makedirs(d, exist_ok=True)
    LOG = open(os.path.join(d, 'barrage.log'), 'w')
    ROOMS.extend([Room('room1', 'OPEN RANGE'), Room('room2', 'BOUNCE HOUSE'), Room('room5', 'PEOPLE ONLY', True)])
    ls = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(('127.0.0.1', 0))
    ls.listen(4)
    port = ls.getsockname()[1]
    threading.Thread(target=ticker, daemon=True).start()
    with open(os.path.join(d, 'ready.tmp'), 'w') as f:
        f.write('%d\n' % port)
    os.rename(os.path.join(d, 'ready.tmp'), os.path.join(d, 'ready'))
    log('LISTEN', port)
    try:
        while True:
            s, addr = ls.accept()
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            threading.Thread(target=Conn(s, addr).run, daemon=True).start()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
