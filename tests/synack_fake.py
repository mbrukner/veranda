#!/usr/bin/env python3
"""Gate fujinet, session synack (DECISIONS V1260-V1279): a Syn-Ack Wire
table played on localhost, for Veranda's Syn-Ack Wire client. Written for
Veranda from the game's published wire protocol (docs/protocol.md, v3, in
github.com/michaelsternberg/syn-ack-wire) and the game's rules as its
theme names them; nothing of that project's code is in it (it is GPL-3:
read for the protocol only). The public servers (syn-ack-wire.fly.dev,
ports 6502-6505) are where real players sit: the gates never go there.

    synack_fake.py <dir> [--clock S] [--bot-ms N] [--keepalive S]
                         [--end-size N] [--safe-size N] [--bot-end N]
                         [--region NAME] [--demo] [--seed N]

One table on 127.0.0.1, its port written to <dir>/ready. Raw TCP,
little-endian binary frames: one ASCII letter, client to server upper
case and of fixed length, server to client lower case, a, i, l, p and x
with a length byte (the protocol page's table names four; its own `i`
row has a length too). The table: a lobby whose first player hosts (the
`S` prompt) and starts with 2-6 seats, bots in the empty ones; the Grid
of 12 x 9 nodes, an exploit kit of 6 for each seat, the seven syndicates
in three price tiers, founding (`F`), spreading, the hivejack with its
ROOT and SUDO payouts (`K` for ties, `D` for each holder), buying up to
3 crypto (`B`, with the null-route when a hive has --end-size nodes or
every hive is Black ICE at --safe-size), the final count and `e`. Every
prompt carries the shot clock (--clock s): when it runs out the seat's
bot answers that prompt; an answer after that gets "TOO LATE" and fault
4, an illegal one its reason and fault 4 and the same prompt again.
Keepalives (`u`) every --keepalive s. `I` watches the table's status
(`a`, `i`); `R` resyncs; `Q` hands the seat to a bot and closes.

--demo: the gate's game. The first human's kit starts with C0, between a
Ghost//Modem hive (A0, B0) and a Rat King hive (D0, E0) of the same size,
so the first move is a tied hivejack (`K`, then `D`: that seat holds both
syndicates' crypto), and H5, beside a lone spike on H4 (a founding, `F`);
bots call the null-route only from turn --bot-end.

<dir>/frames.log: one line a frame, seconds since the start, the
direction (C client, S server), the seat, the letter and the bytes in hex;
lines starting "#" say what the table did (GAME START, GAME OVER winners
..., LATE, ILLEGAL ...). MIT licence (see LICENSE).
"""
import os
import random
import socket
import sys
import threading
import time

LOCK = threading.RLock()
T0 = time.time()
OPT = {'clock': 30, 'bot': 0.25, 'keepalive': 10.0, 'end': 41, 'safe': 11, 'bot_end': 0, 'region': 'VERANDA-LAN',
       'demo': False, 'seed': 6502}
LOG = None
RNG = random.Random(6502)

ROWS, COLS, NODES = 9, 12, 108
EMPTY, SPIKE = 0, 1
NSYN = 7
TIER = [0, 0, 1, 1, 1, 2, 2]                    # price tiers of the syndicates 0-6 (low, mid, high)
SHORT = ['GHOSTMDM', 'RATKING', 'DAEMON', 'IRONVEC', 'BRATVA', 'LOTUS-12', 'OBSIDIAN']
BOTS = ['NULLPTR', 'WIREWOLF', 'R00TKIT', 'SEGFAULT', 'H0NEYP0T', 'GL1TCH']
START_CASH, KIT, MAXBUY, SUPPLY = 60, 6, 3, 25  # (money in units of 100 new yen)
CLIENT_LEN = {'I': 2, 'H': 14, 'S': 1, 'P': 1, 'F': 1, 'K': 1, 'D': 2, 'B': 3, 'R': 0, 'Q': 0}
VAR = set('ailpx')
VERSION = 3


def log(line):
    with LOCK:
        LOG.write('%.3f %s\n' % (time.time() - T0, line))
        LOG.flush()


def name(n):
    return 'ABCDEFGHIJKL'[n % COLS] + str(n // COLS)


def nbrs(n):
    r, c = divmod(n, COLS)
    out = []
    if r:
        out.append(n - COLS)
    if r < ROWS - 1:
        out.append(n + COLS)
    if c:
        out.append(n - 1)
    if c < COLS - 1:
        out.append(n + 1)
    return out


def price(syn, size):
    """a coin's price in units of 100 (2-12): by the hive's size, plus the tier"""
    if size < 2:
        return 0
    if size <= 5:
        b = size
    elif size <= 10:
        b = 6
    else:
        b = min(10, 7 + (size - 11) // 10)
    return b + TIER[syn]


def text(s, n=255):
    out = bytearray()
    for ch in s.upper():
        o = ord(ch)
        out.append(0x5C if ch == '¥' else o if 0x20 <= o <= 0x5F else ord('?'))
    return bytes(out[:n])


def money(v):
    return '¥{:,}'.format(v * 100)


def frame(t, payload=b''):
    if t in VAR:
        return t.encode() + bytes([len(payload)]) + payload
    return t.encode() + payload


def handle(s):
    return text(s, 8).ljust(8, b' ')


# ====================================================================== the clients
class Client:
    def __init__(self, sock, table):
        self.sock, self.table = sock, table
        self.seat = None          # the seat (a Seat) once joined
        self.watching = False
        self.alive = True
        self.answers = []         # (kind, payload) waiting for the game thread
        self.cv = threading.Condition(LOCK)

    def send(self, data):
        if not self.alive:
            return
        try:
            self.sock.sendall(data)
        except OSError:
            self.alive = False
        p = 0
        while p < len(data):                    # (the log: one line a frame)
            t = chr(data[p])
            if t in VAR:
                n = 2 + data[p + 1]
            else:
                n = 1 + {'w': 5, 'n': 10, 's': 116, 'h': 6, 't': 1, 'r': 2, 'z': 2, 'm': 3, 'k': 3, 'e': 1,
                         'f': 1, 'u': 0}[t]
            log('S %s %s %s' % (self.seat.idx if self.seat else '-', t, data[p + 1:p + n].hex()))
            p += n

    def run(self):
        buf = b''
        self.sock.settimeout(0.5)
        first = time.time()
        while self.alive:
            try:
                d = self.sock.recv(256)
            except socket.timeout:
                if self.seat is None and not self.watching and time.time() - first > 10:
                    log('# NO HELLO in 10 s: closed')
                    break
                continue
            except OSError:
                break
            if not d:
                break
            buf += d
            while buf:
                t = chr(buf[0])
                if t not in CLIENT_LEN:
                    log('# BAD FRAME %r: closed' % buf[:8])
                    self.alive = False
                    break
                n = 1 + CLIENT_LEN[t]
                if len(buf) < n:
                    break
                payload, buf = buf[1:n], buf[n:]
                log('C %s %s %s' % (self.seat.idx if self.seat else '-', t, payload.hex()))
                self.table.got(self, t, payload)
        self.alive = False
        self.table.gone(self)
        try:
            self.sock.close()
        except OSError:
            pass


class Seat:
    def __init__(self, idx, nm, kind):
        self.idx, self.name, self.kind = idx, nm, kind     # kind: 1 human, 2 away, 3 bot
        self.client = None
        self.token = bytes(RNG.randrange(256) for _ in range(4))
        self.cash = START_CASH
        self.coins = [0] * NSYN
        self.kit = []
        self.prompted = 0         # (when its last prompt's clock ran out ...)
        self.late = None          # (... and that prompt's kind)


# ====================================================================== the table
class Table:
    def __init__(self):
        self.clients = []
        self.lobby = []           # Seats waiting in the lobby (humans)
        self.host = None
        self.seats = []           # the game's seats (6 at most)
        self.game = False
        self.over = False
        self.board = [EMPTY] * NODES
        self.size = [0] * NSYN
        self.turn = 0xFF
        self.winners = None
        self.pool = []
        self.pending = None       # (seat, kind, params) the prompt out
        self.turns = 0

    # -------------------------------------------------------------- frames
    def all(self, data):
        for c in self.clients:
            if c.seat is not None:
                c.send(data)

    def say(self, s, to=None):
        f = frame('l', text(s, 38))
        if to is not None:
            to.send(f)
        else:
            self.all(f)

    def status(self):
        if not self.game:
            return 0, 'LOBBY OPEN: %d WAITING' % len(self.lobby)
        if any(s.kind == 3 for s in self.seats):
            return 1, 'IN PROGRESS: TAKE OVER A BOT'
        return 2, 'TABLE FULL'

    def send_status(self, c):
        code, s = self.status()
        c.send(frame('i', bytes([code]) + text(s, 28)))

    def watchers(self):
        for c in self.clients:
            if c.watching and c.seat is None:
                self.send_status(c)

    def snapshot(self):
        b = bytearray(54)
        for i in range(NODES):
            b[i >> 1] |= (self.board[i] & 15) << (4 * (i & 1))
        b += bytes(self.size)
        seats = self.seats if self.game or self.over else []
        for i in range(6):
            b += (seats[i].cash if i < len(seats) else 0).to_bytes(2, 'little')
        for i in range(6):
            b += bytes(seats[i].coins if i < len(seats) else [0] * NSYN)
        b.append(self.turn if self.game else 0xFF)
        return frame('s', bytes(b))

    def seat_frames(self):
        lst = self.seats if self.game or self.over else self.lobby
        out = b''
        for i in range(6):
            s = lst[i] if i < len(lst) else None
            out += frame('n', bytes([i, s.kind if s else 0]) + (handle(s.name) if s else b' ' * 8))
        return out

    def kit_frame(self, s):
        b = bytes(n | (0x80 if self.status_of(n) else 0) for n in s.kit)
        return frame('h', b + b'\xff' * (KIT - len(b)))

    def resync(self, c):
        s = c.seat
        out = frame('w', bytes([s.idx]) + s.token) + frame('a', text(OPT['region'], 12)) + self.seat_frames()
        out += self.snapshot()
        if self.game:
            out += self.kit_frame(s) + frame('t', bytes([self.turn]))
        elif self.over and self.winners is not None:
            out += frame('e', bytes([self.winners]))
        c.send(out)
        if self.game and self.pending and self.pending[0] is s:
            self.send_prompt(s, self.pending[1], self.pending[2], max(1, int(self.pending[3] - time.time())))
        elif not self.game and s is self.host:
            c.send(frame('p', b'S\x00'))

    # -------------------------------------------------------------- the clients' frames
    def got(self, c, t, p):
        with LOCK:
            if t == 'I':
                if p[0] != VERSION:
                    return
                c.watching = True
                c.send(frame('a', text(OPT['region'], 12)))
                self.send_status(c)
            elif t == 'H':
                self.hello(c, p)
            elif c.seat is None:
                log('# %s before H: ignored' % t)
            elif t == 'R':
                self.resync(c)
            elif t == 'Q':
                self.quit(c)
            elif t == 'S':
                self.start(c, p[0])
            elif self.pending and self.pending[0] is c.seat and (t == self.pending[1] or t != c.seat.late):
                c.answers.append((t, p, time.time()))
                c.cv.notify_all()
            else:
                late = self.game and t == c.seat.late and time.time() - c.seat.prompted < 30
                c.seat.late = None
                log('# %s %s: no prompt waiting' % ('LATE' if late else 'UNASKED', t))
                self.say('[-] TOO LATE: YOUR BOT ANSWERED' if late else '[-] NO DECISION IS WAITING', c)
                c.send(frame('f', b'\x04'))

    def hello(self, c, p):
        ver, tok, nm = p[0], p[2:6], p[6:14].decode('latin-1').strip()
        if ver != VERSION:
            c.send(frame('f', b'\x01'))
            return
        if c.seat is not None:
            return
        if tok != bytes(4):
            for s in self.seats + self.lobby:
                if s.token == tok:
                    break
            else:
                c.send(frame('f', b'\x03'))
                return
        else:
            s = next((s for s in self.seats if s.kind == 2 and s.name == nm), None)
            if s is None:
                taken = [x.name for x in (self.seats if self.game else self.lobby)]
                if nm in taken or nm in BOTS:
                    c.send(frame('f', b'\x05'))
                    c.watching = True
                    self.send_status(c)
                    return
                if self.game:
                    s = next((s for s in self.seats if s.kind == 3), None)
                    if s is None:
                        c.send(frame('f', b'\x02'))
                        c.watching = True
                        self.send_status(c)
                        return
                    log('# %s JACKS IN FOR %s' % (nm, s.name))
                    old, s.name = s.name, nm
                    self.say('[*] GAME IN PROGRESS: TAKING OVER BOT', c)
                    self.say('[+] %s JACKS IN FOR %s' % (nm, old))
                else:
                    if len(self.lobby) >= 6:
                        c.send(frame('f', b'\x02'))
                        return
                    s = Seat(len(self.lobby), nm, 1)
                    self.lobby.append(s)
                    if self.host is None:
                        self.host = s
        if s.client is not None and s.client is not c:
            s.client.alive = False
        s.client, c.seat, c.watching = c, s, False
        if s.kind in (2, 3):
            s.kind = 1
        log('# JOIN %s seat %d' % (s.name, s.idx))
        self.resync(c)
        self.all(self.seat_frames())
        self.watchers()

    def quit(self, c):
        s = c.seat
        if self.game:
            nm = BOTS[(s.idx + 3) % len(BOTS)]
            self.say('[-] %s TAKES OVER FROM %s' % (nm, s.name))
            s.name, s.kind, s.client = nm, 3, None
            s.token = bytes(RNG.randrange(256) for _ in range(4))
        else:
            if s in self.lobby:
                self.lobby.remove(s)
            for i, x in enumerate(self.lobby):
                x.idx = i
            if self.host is s:
                self.host = self.lobby[0] if self.lobby else None
                if self.host:
                    self.say('[*] %s IS THE HOST NOW' % self.host.name)
                    self.host.client.send(frame('p', b'S\x00'))
        log('# QUIT %s' % s.name)
        c.seat = None
        c.alive = False
        self.all(self.seat_frames())
        self.watchers()
        try:
            c.sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass

    def gone(self, c):
        with LOCK:
            if c in self.clients:
                self.clients.remove(c)
            s = c.seat
            if s is None or s.client is not c:
                return
            s.client = None
            if self.game:
                s.kind = 2
                log('# AWAY %s' % s.name)
            else:
                self.quit_lobby(s)
            self.all(self.seat_frames())
            for x in self.clients:
                x.cv.notify_all()

    def quit_lobby(self, s):
        if s in self.lobby:
            self.lobby.remove(s)
        for i, x in enumerate(self.lobby):
            x.idx = i
        if self.host is s:
            self.host = self.lobby[0] if self.lobby else None

    def start(self, c, n):
        if self.game or c.seat is not self.host:
            self.say('[-] NO DECISION IS WAITING', c)
            c.send(frame('f', b'\x04'))
            return
        if not 2 <= n <= 6 or n < len(self.lobby):
            self.say('[-] START WITH %d-6 SEATS' % max(2, len(self.lobby)), c)
            c.send(frame('f', b'\x04'))
            c.send(frame('p', b'S\x00'))
            return
        self.seats = list(self.lobby)
        for i, s in enumerate(self.seats):      # (after a game: the seats numbered again)
            if s.idx != i:
                s.idx = i
                s.client.send(frame('w', bytes([i]) + s.token))
            s.cash, s.coins, s.kit = START_CASH, [0] * NSYN, []
        self.size = [0] * NSYN
        k = 0
        while len(self.seats) < n:
            self.seats.append(Seat(len(self.seats), BOTS[k], 3))
            k += 1
        self.lobby = []
        self.game, self.over = True, False
        threading.Thread(target=self.play, daemon=True).start()

    # -------------------------------------------------------------- the rules
    def hive_at(self, n):
        v = self.board[n]
        return v - 2 if v >= 2 else None

    def on_grid(self):
        return [s for s in range(NSYN) if self.size[s] > 0]

    def status_of(self, n):
        """0 runnable, 1 blocked (an 8th hive), 2 patched out (two Black ICE hives)"""
        hs = {self.hive_at(m) for m in nbrs(n)} - {None}
        if len([h for h in hs if self.size[h] >= OPT['safe']]) >= 2:
            return 2
        if not hs and any(self.board[m] == SPIKE for m in nbrs(n)) and len(self.on_grid()) == NSYN:
            return 1
        return 0

    def supply(self, syn):
        return SUPPLY - sum(s.coins[syn] for s in self.seats)

    def can_end(self):
        g = self.on_grid()
        return bool(g) and (any(self.size[s] >= OPT['end'] for s in g) or all(self.size[s] >= OPT['safe'] for s in g))

    def deal(self, s):
        while len(s.kit) < KIT and self.pool:
            s.kit.append(self.pool.pop())

    def group(self, n):
        """n and the lone spikes joined to it"""
        seen, todo = {n}, [n]
        while todo:
            for m in nbrs(todo.pop()):
                if m not in seen and self.board[m] == SPIKE:
                    seen.add(m)
                    todo.append(m)
        return sorted(seen)

    def set_cells(self, val, nodes):
        for n in nodes:
            self.board[n] = val
        self.all(frame('x', bytes([val]) + bytes(nodes)))

    def set_size(self, syn, v):
        self.size[syn] = v
        self.all(frame('z', bytes([syn, min(v, 255)])))

    def set_cash(self, s, v):
        s.cash = v
        self.all(frame('m', bytes([s.idx]) + v.to_bytes(2, 'little')))

    def set_coins(self, s, syn, v):
        s.coins[syn] = v
        self.all(frame('k', bytes([s.idx, syn, v])))

    def payout(self, syn):
        """ROOT (10 x the price) and SUDO (5 x) to the largest holders of syn"""
        p = price(syn, self.size[syn])
        held = sorted({s.coins[syn] for s in self.seats if s.coins[syn]}, reverse=True)
        if not held:
            return
        first = [s for s in self.seats if s.coins[syn] == held[0]]
        if len(first) > 1 or len(held) == 1:
            pay = [(first, 'ROOT', (15 * p + len(first) - 1) // len(first))]
        else:
            second = [s for s in self.seats if s.coins[syn] == held[1]]
            pay = [(first, 'ROOT', 10 * p), (second, 'SUDO', (5 * p + len(second) - 1) // len(second))]
        for who, word, amt in pay:
            for s in who:
                self.set_cash(s, s.cash + amt)
                self.say('[$] %s %s +%s' % (word, s.name, money(amt)))

    # -------------------------------------------------------------- prompts
    def send_prompt(self, s, kind, params, timeout):
        if s.client:
            s.client.send(frame('p', kind.encode() + bytes([min(timeout, 255)]) + bytes(params)))

    def ask(self, s, kind, params, check, bot):
        """the seat's answer (checked); its bot's when the clock runs out or nobody is there"""
        if s.kind != 1 or s.client is None:
            time.sleep(OPT['bot'])
            return bot()
        deadline = time.time() + OPT['clock']
        with LOCK:
            self.pending = (s, kind, params, deadline)
            s.client.answers.clear()
            self.send_prompt(s, kind, params, OPT['clock'])
            while True:
                c = s.client
                if c is None or s.kind != 1:
                    break
                left = deadline - time.time()
                if not c.answers:
                    if left <= 0:
                        break
                    c.cv.wait(min(left, 0.2))
                    continue
                t, p, at = c.answers.pop(0)
                if t != kind:
                    self.say('[-] NOT YOUR DECISION', c)
                    c.send(frame('f', b'\x04'))
                    continue
                why = check(p)
                if why:
                    log('# ILLEGAL %s %s: %s' % (kind, p.hex(), why))
                    self.say(why, c)
                    c.send(frame('f', b'\x04'))
                    self.send_prompt(s, kind, params, max(1, int(deadline - time.time())))
                    continue
                self.pending = None
                return p
            self.pending = None
            s.prompted, s.late = time.time(), kind
            log('# CLOCK %s %s: the bot answers' % (kind, s.name))
        return bot()

    # -------------------------------------------------------------- the game
    def play(self):
        try:
            self.game_loop()
        except Exception:                       # (a stand-in's own fault: said, not hidden)
            import traceback
            traceback.print_exc()
            log('# CRASH')

    def game_loop(self):
        with LOCK:
            self.board = [EMPTY] * NODES
            self.size = [0] * NSYN
            self.pool = [n for n in range(NODES)]
            RNG.shuffle(self.pool)
            self.turns = 0
            self.winners = None
            first = 0
            if OPT['demo']:
                me = self.seats[0]
                fixed = {0: 2, 1: 2, 3: 3, 4: 3, 55: SPIKE}
                for n, v in fixed.items():
                    self.board[n] = v
                self.size[0] = self.size[1] = 2
                self.pool = [n for n in self.pool if n not in fixed and n not in (2, 67)]
                me.kit = [2, 67]
                me.coins[0], me.coins[1] = 2, 3
                for s in self.seats[1:]:
                    s.coins[0] = 1
            else:
                for s in self.seats:            # (one lone spike each to start)
                    n = self.pool.pop()
                    if all(self.board[m] == EMPTY for m in nbrs(n)):
                        self.board[n] = SPIKE
            for s in self.seats:
                self.deal(s)
            log('# GAME START %d seats' % len(self.seats))
            self.turn = first
            self.all(self.seat_frames())
            for s in self.seats:
                if s.client:
                    s.client.send(self.snapshot() + self.kit_frame(s))
            self.watchers()
        while True:
            with LOCK:
                s = self.seats[self.turn]
                self.all(frame('t', bytes([self.turn])))
            if self.one_turn(s):
                break
            with LOCK:
                self.turns += 1
                self.turn = (self.turn + 1) % len(self.seats)
        with LOCK:
            self.finish()

    def one_turn(self, s):
        """a turn: an exploit run, the buys; True when the game ends"""
        with LOCK:
            if not self.pool and not any(self.status_of(n) == 0 for x in self.seats for n in x.kit):
                self.say('[!] GRID STALLED: %s SEALED' % OPT['region'])
                return True
            if not any(self.status_of(n) == 0 for n in s.kit):
                self.say('[-] %s BURNS THE KIT' % s.name)
                self.pool[:0] = s.kit
                s.kit = []
                self.deal(s)
                if s.client:
                    s.client.send(self.kit_frame(s))
            if not any(self.status_of(n) == 0 for n in s.kit):
                self.say('[-] %s HAS NO EXPLOIT TO RUN' % s.name)
                node = None
            else:
                node = 0
                if s.client:
                    s.client.send(self.kit_frame(s))    # (the kit's marks as the Grid is now)
        if node is not None:
            def chk(p):
                n = p[0]
                if n not in s.kit:
                    return '[-] %s IS NOT IN YOUR KIT' % (name(n) if n < NODES else '??')
                if self.status_of(n):
                    return "[-] %s CAN'T BE RUN NOW" % name(n)
                return None
            node = self.ask(s, 'P', b'', chk, lambda: bytes([RNG.choice([n for n in s.kit if not self.status_of(n)])]))[0]
            self.run_exploit(s, node)
        return self.buy(s)

    def run_exploit(self, s, n):
        with LOCK:
            s.kit.remove(n)
            self.say('[+] %s SPIKES %s' % (s.name, name(n)))
            hs = sorted({self.hive_at(m) for m in nbrs(n)} - {None})
            spikes = any(self.board[m] == SPIKE for m in nbrs(n))
            self.set_cells(SPIKE, [n])
        if not hs and not spikes:
            return
        if not hs:                              # a founding
            avail = [x for x in range(NSYN) if not self.size[x]]
            m = sum(1 << x for x in avail)
            syn = self.ask(s, 'F', bytes([m]), lambda p: None if p[0] < NSYN and m >> p[0] & 1 else
                           '[-] %s ALREADY HAS A HIVE' % (SHORT[p[0]] if p[0] < NSYN else '??'),
                           lambda: bytes([max(avail, key=lambda x: (TIER[x], -x))]))[0]
            with LOCK:
                g = self.group(n)
                self.set_cells(syn + 2, g)
                self.set_size(syn, len(g))
                self.say('[*] INFILTRATION! %s HIVE UP' % SHORT[syn])
                if self.supply(syn):
                    self.set_coins(s, syn, s.coins[syn] + 1)
                    self.say("[$] %s FINDER'S CUT 1 %s" % (s.name, SHORT[syn]))
            return
        if len(hs) == 1:                        # a spread
            with LOCK:
                syn = hs[0]
                g = self.group(n)
                self.set_cells(syn + 2, g)
                self.set_size(syn, self.size[syn] + len(g))
                self.say('[*] %s HIVE SPREADS: %d NODES' % (SHORT[syn], self.size[syn]))
                if self.size[syn] >= OPT['safe'] and self.size[syn] - len(g) < OPT['safe']:
                    self.say('[#] %s HIVE WRAPPED IN BLACK ICE' % SHORT[syn])
            return
        self.hivejack(s, n, hs)

    def pick(self, s, ctx, opts):
        m = sum(1 << x for x in opts)
        return self.ask(s, 'K', bytes([ctx, m]), lambda p: None if p[0] < NSYN and m >> p[0] & 1 else
                        '[-] PICK ONE OF THE OFFERED HIVES', lambda: bytes([min(opts)]))[0]

    def hivejack(self, s, n, hs):
        big = max(self.size[h] for h in hs)
        top = [h for h in hs if self.size[h] == big]
        surv = top[0] if len(top) == 1 else self.pick(s, 0, top)
        rest = [h for h in hs if h != surv]
        order = []
        while rest:
            b = max(self.size[h] for h in rest)
            tied = [h for h in rest if self.size[h] == b]
            nxt = tied[0] if len(tied) == 1 else self.pick(s, 1, tied)
            order.append(nxt)
            rest.remove(nxt)
        for a in order:
            with LOCK:
                self.say('[!] HIVEJACK: %s SEIZES %s' % (SHORT[surv], SHORT[a]))
                self.payout(a)
                pa = price(a, self.size[a])
                holders = [self.seats[(s.idx + i) % len(self.seats)] for i in range(len(self.seats))]
                holders = [h for h in holders if h.coins[a]]
            for h in holders:
                with LOCK:
                    held, sup = h.coins[a], self.supply(surv)

                def chk(p, held=held, sup=sup):
                    sell, swap = p[0], p[1]
                    if swap & 1:
                        return '[-] SWAP AN EVEN AMOUNT OF CRYPTO'
                    if sell + swap > held:
                        return '[-] YOU ONLY HOLD %d CRYPTO' % held
                    if swap // 2 > sup:
                        return '[-] DARKPOOL HAS ONLY %d %s LEFT' % (sup, SHORT[surv])
                    return None

                def bot(held=held, sup=sup):
                    swap = min(held // 2 * 2, sup * 2)
                    return bytes([held - swap, swap])
                p = self.ask(h, 'D', bytes([a, surv, held, sup]), chk, bot)
                with LOCK:
                    sell, swap = p[0], p[1]
                    if sell:
                        self.set_cash(h, h.cash + sell * pa)
                        self.say('[$] %s CASHES OUT %d %s' % (h.name, sell, SHORT[a]))
                    if swap:
                        self.set_coins(h, surv, h.coins[surv] + swap // 2)
                        self.say('[$] %s SWAPS %d %s' % (h.name, swap, SHORT[a]))
                    if held - sell - swap:
                        self.say('[*] %s HODLS %d %s' % (h.name, held - sell - swap, SHORT[a]))
                    self.set_coins(h, a, held - sell - swap)
            with LOCK:
                self.all(frame('r', bytes([a + 2, surv + 2])))
                for i in range(NODES):
                    if self.board[i] == a + 2:
                        self.board[i] = surv + 2
                grown = self.size[surv] + self.size[a]
                self.set_size(a, 0)
                self.size[surv] = grown
        with LOCK:
            g = self.group(n)
            self.set_cells(surv + 2, g)
            self.set_size(surv, self.size[surv] + len(g))

    def buy(self, s):
        """the buys, and the null-route; True when it is called"""
        with LOCK:
            prices = [price(x, self.size[x]) for x in range(NSYN)]
            sup = [self.supply(x) for x in range(NSYN)]
            can_buy = any(prices[x] and sup[x] and prices[x] <= s.cash for x in range(NSYN))
            end = self.can_end()
        if not can_buy and not end:
            with LOCK:
                self.say('[-] %s HAS NOTHING TO BUY' % s.name)
                self.after_turn(s)
            return False
        flags = (1 if end else 0) | (0 if can_buy else 2)
        params = s.cash.to_bytes(2, 'little') + bytes([flags]) + bytes(prices) + bytes(sup)

        def chk(p):
            if p[0] & 0x80 and not end:
                return "[-] NULL-ROUTE CAN'T BE CALLED YET"
            cost, want = 0, [0] * NSYN
            for b in (p[0] & 0x7F, p[1], p[2]):
                if b == 7:
                    continue
                if b >= NSYN or not prices[b]:
                    return '[-] THAT SYNDICATE HAS NO HIVE'
                want[b] += 1
                if want[b] > sup[b]:
                    return '[-] DARKPOOL IS OUT OF %s' % SHORT[b]
                cost += prices[b]
            if cost > s.cash:
                return '[-] NOT ENOUGH YEN'
            return None

        def bot():
            got, cash = [], s.cash
            left = list(sup)
            for _ in range(MAXBUY):
                ok = [x for x in range(NSYN) if prices[x] and left[x] and prices[x] <= cash]
                if not ok:
                    break
                x = max(ok, key=lambda x: (self.size[x], -prices[x]))
                got.append(x)
                cash -= prices[x]
                left[x] -= 1
            got += [7] * (MAXBUY - len(got))
            if end and self.turns >= OPT['bot_end']:
                got[0] |= 0x80
            return bytes(got)
        p = self.ask(s, 'B', params, chk, bot)
        with LOCK:
            n = {}
            for b in (p[0] & 0x7F, p[1], p[2]):
                if b != 7:
                    n[b] = n.get(b, 0) + 1
            for b, k in n.items():
                self.set_coins(s, b, s.coins[b] + k)
                self.set_cash(s, s.cash - k * prices[b])
                self.say('[$] %s BUYS %d %s' % (s.name, k, SHORT[b]))
            if p[0] & 0x80:
                self.say('[!] %s CALLS THE NULL-ROUTE' % s.name)
                return True
            self.after_turn(s)
        return False

    def after_turn(self, s):
        self.deal(s)
        if s.client:
            s.client.send(self.kit_frame(s))

    def finish(self):
        self.say('[!] NULL-ROUTE %s: UNJACK!' % OPT['region'])
        for syn in self.on_grid():
            self.payout(syn)
        for s in self.seats:
            v = s.cash + sum(s.coins[x] * price(x, self.size[x]) for x in range(NSYN))
            self.set_cash(s, v)
        best = max(s.cash for s in self.seats)
        for s in self.seats:
            self.say('[$] %s FINAL %s' % (s.name, money(s.cash)))
        win = [s for s in self.seats if s.cash == best]
        for s in win:
            self.say('[!] TOP NETRUNNER: %s' % s.name)
        self.winners = sum(1 << s.idx for s in win)
        self.all(frame('e', bytes([self.winners])))
        log('# GAME OVER winners %d %s' % (self.winners, ' '.join('%s=%d' % (s.name, s.cash) for s in self.seats)))
        self.game, self.over, self.turn, self.pending = False, True, 0xFF, None
        # back to the lobby: the humans still here, the host asked again
        self.lobby = [s for s in self.seats if s.kind == 1 and s.client]
        if self.host not in self.lobby:
            self.host = self.lobby[0] if self.lobby else None
        if self.host:
            self.host.client.send(frame('p', b'S\x00'))
        self.watchers()


def keepalive(table):
    while True:
        time.sleep(OPT['keepalive'])
        with LOCK:
            for c in list(table.clients):
                c.send(frame('u'))


def main(argv):
    global LOG, RNG
    if not argv:
        sys.exit(__doc__)
    d = argv[0]
    a = argv[1:]
    while a:
        k = a.pop(0)
        if k == '--clock':
            OPT['clock'] = int(a.pop(0))
        elif k == '--bot-ms':
            OPT['bot'] = int(a.pop(0)) / 1000.0
        elif k == '--keepalive':
            OPT['keepalive'] = float(a.pop(0))
        elif k == '--end-size':
            OPT['end'] = int(a.pop(0))
        elif k == '--safe-size':
            OPT['safe'] = int(a.pop(0))
        elif k == '--bot-end':
            OPT['bot_end'] = int(a.pop(0))
        elif k == '--region':
            OPT['region'] = a.pop(0)
        elif k == '--demo':
            OPT['demo'] = True
        elif k == '--seed':
            OPT['seed'] = int(a.pop(0))
        else:
            sys.exit('synack_fake.py: what is %s?' % k)
    RNG = random.Random(OPT['seed'])
    os.makedirs(d, exist_ok=True)
    LOG = open(os.path.join(d, 'frames.log'), 'w')
    table = Table()
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(('127.0.0.1', 0))
    srv.listen(8)
    with open(os.path.join(d, 'ready.tmp'), 'w') as f:
        f.write('%d\n' % srv.getsockname()[1])
    os.rename(os.path.join(d, 'ready.tmp'), os.path.join(d, 'ready'))
    threading.Thread(target=keepalive, args=(table,), daemon=True).start()
    try:
        while True:
            s, _ = srv.accept()
            c = Client(s, table)
            with LOCK:
                table.clients.append(c)
            log('# CONNECT')
            threading.Thread(target=c.run, daemon=True).start()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
