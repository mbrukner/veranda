#!/usr/bin/env python3
"""gate fujinet, FujiBarrage (DECISIONS V1240-V1259).

    check_barrage.py host <folder>
        the stand-in (tests/barrage_fake.py) started, and a client written
        here from the protocol plays it: the room list, an unknown room
        (E 1), a HELLO the server cannot serve (E 4), then room1 as the X16
        sits down (320 x 200, 60 Hz, a 4096-byte script buffer, platform
        0x58): the game started, a shop purchase, every frame's COBS and
        sum, the credit, the CATALOG's sum and its 48 items, the STATE's
        size, every TERRAIN entry, every SCRIPT segment read op by op to
        its OP_END (no segment past the buffer), the D after each, two
        rounds to the game's end; the window (192 bytes) never passed
    check_barrage.py session <folder>
        after the emulator's session: the stand-in's log (barrage.log) and
        the console (log.txt): the HELLO's values, the purchase, the X16's
        own shots played to their end (a D for every segment), two rounds
        and the game's end, the frames whole, the leaving
    check_barrage.py real <host> <port> [rounds]
        (by hand, never in a gate) the same client at the public server:
        a room with nobody in it, as "VERA X16" with platform 1 (atari)
MIT licence (see LICENSE)."""
import os
import re
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import barrage_fake as bf  # noqa: E402  (the framing and the numbers)

HERE = os.path.dirname(os.path.abspath(__file__))
SCR_FIELD = 4                   # (barrage/bar.h's screen)
OPLEN = {0x01: 1, 0x10: 18, 0x12: 1, 0x20: 8, 0x21: 7, 0x22: 9, 0x23: 10, 0x31: 2, 0x32: 3, 0x33: 3, 0x34: 6,
         0x35: 2, 0x36: 5, 0x37: 2, 0x38: 1, 0x39: 2, 0x3A: 5}


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def decode_entry(b, i, h):
    v = b[i]
    if v < 0xF0:
        if v > h:
            raise ValueError('a column top %d past the field' % v)
        return i + 1
    n = v - 0xF0
    for k in range(n):
        a, e = b[i + 1 + 2 * k], b[i + 2 + 2 * k]
        if not (a < e <= h):
            raise ValueError('a span %d-%d' % (a, e))
    return i + 1 + 2 * n


def read_script(seg, h):
    """the segment's ops to OP_END: the op names seen"""
    seen, i = {}, 0
    while True:
        op = seg[i]
        seen[op] = seen.get(op, 0) + 1
        i += 1
        if op == 0:
            if i != len(seg):
                raise ValueError('OP_END before the segment\'s end')
            return seen
        if op == 0x11:
            i += 7 + seg[i + 6]
        elif op == 0x24:
            i += 4 + 3 * seg[i + 3]
        elif op == 0x25:
            n = seg[i + 2]
            i += 4
            for _ in range(n):
                i = decode_entry(seg, i, h)
        elif op == 0x30:
            i += 2 + seg[i + 1]
        elif op in OPLEN:
            i += OPLEN[op]
        else:
            raise ValueError('op %02X' % op)


class Client:
    def __init__(self, host, port, delay=0):
        self.s = socket.create_connection((host, port), timeout=10)
        self.s.settimeout(0.05)
        self.buf = bytearray()
        self.taken = self.reported = 0
        self.st = bytearray(bf.STATE_SIZE)
        self.stb = bytearray(bf.STATE_SIZE)
        self.have_state = False
        self.cat = bytearray()
        self.tv = 0xFF
        self.seg = {}
        self.segs = 0
        self.ops = {}
        self.rooms = []
        self.errors = []
        self.seq = 0
        self.pend = 0
        self.frames = self.bytes = 0
        self.t_last = time.time()
        self.columns = 0
        self.seglens = []

    def send(self, typ, p=b''):
        self.s.sendall(bf.frame(typ, p))
        self.t_last = time.time()

    def act(self, a, args=b''):
        self.seq = self.seq % 255 + 1
        self.send(ord('A'), bytes([self.seq, a]) + bytes(args))
        self.pend = self.seq

    def hello(self, room, name, w=320, h=200, par=64, hz=60, buf=4096, plat=0x58):
        p = bytearray(30)
        p[0] = 1
        p[2:2 + len(room)] = room.encode()
        p[10:10 + len(name)] = name.upper().encode()
        p[18:20] = bf.le16(w)
        p[20], p[21], p[22], p[23], p[24] = h, par, hz, 12, 6
        p[25:27] = bf.le16(buf)
        p[29] = plat
        self.w, self.h, self.bufsize = w, h, buf
        self.send(ord('H'), p)

    def poll(self, secs=0.05):
        """the frames that came: [(type, payload)]"""
        out = []
        t0 = time.time()
        while True:
            try:
                d = self.s.recv(4096)
                if not d:
                    raise EOFError('the server closed')
            except socket.timeout:
                d = b''
            for c in d:
                self.taken = (self.taken + 1) & 255
                self.bytes += 1
                if (self.taken - self.reported) & 255 >= 48:
                    self.reported = self.taken
                    self.send(ord('C'), bytes([self.taken]))
                if c:
                    self.buf.append(c)
                    continue
                if not self.buf:
                    continue
                f = bf.unframe(bytes(self.buf))
                self.buf = bytearray()
                if f is None:
                    raise ValueError('a damaged frame')
                self.frames += 1
                out.append(f)
                self.on(*f)
            if time.time() - t0 >= secs:
                break
        if self.taken != self.reported:
            self.reported = self.taken
            self.send(ord('C'), bytes([self.taken]))
        return out

    def on(self, typ, p):
        t = chr(typ)
        if t == 'Q':
            i = 0
            while i < len(p):
                off, n = p[i] | p[i + 1] << 8, p[i + 2]
                if off + n > bf.STATE_SIZE:
                    raise ValueError('a patch past the STATE')
                self.stb[off:off + n] = p[i + 3:i + 3 + n]
                i += 3 + n
        elif t == 'C':
            self.st = bytearray(self.stb)
            self.have_state = True
            if p[0] and p[0] == self.pend:
                self.pend = 0
        elif t == 'T':
            if p[1]:
                self.rooms.append((p[2:10].rstrip(b'\0').decode(), p[10:22].rstrip(b'\0').decode(), p[22], p[24]))
        elif t == 'E':
            self.errors.append(p[0])
        elif t == 'K':
            off = p[0] | p[1] << 8
            if off != len(self.cat):
                raise ValueError('a CATALOG frame out of order')
            self.cat += p[2:]
        elif t == 'G':
            base, tv, fl, x = p[0], p[1], p[2], p[3] | p[4] << 8
            if base != 0xFF and base != self.tv:
                raise ValueError('a TERRAIN frame on version %d, we have %d' % (base, self.tv))
            i = 5
            while i < len(p):
                i = decode_entry(p, i, self.h)
                x += 1
                self.columns += 1
            if x > self.w:
                raise ValueError('columns past the field')
            if fl & 1:
                self.tv = tv
        elif t == 'S':
            sid, seg, fl, off = p[0], p[1], p[2], p[3] | p[4] << 8
            b = self.seg.setdefault((sid, seg), bytearray())
            if off != len(b):
                raise ValueError('a SCRIPT frame out of order')
            b += p[5:]
            if len(b) > self.bufsize:
                raise ValueError('a segment past the buffer')
            if fl & 1:
                for k, v in read_script(bytes(b), self.h).items():
                    self.ops[k] = self.ops.get(k, 0) + v
                self.segs += 1
                self.seglens.append(len(b))
                self.send(ord('D'), bytes([sid, seg, self.taken]))
                self.reported = self.taken
                del self.seg[(sid, seg)]

    def seat(self, s, k):
        return self.st[bf.OFF_SEATS + s * bf.SEAT_SIZE + k]


def play(c, rounds, buys, log=print, secs=600, early=False):
    """sit, start, buy, fire on our turns: until the game's end"""
    t0 = time.time()
    shopped = set()
    fired = 0
    last_turn = None
    rounds_seen = set()
    over = False
    while time.time() - t0 < secs:
        c.poll(0.05)
        if not c.have_state:
            continue
        ph, me, rd = c.st[0], c.st[18], c.st[1]
        if ph == bf.PH_WAIT and me < 10 and c.st[3] == me and not c.pend:
            if over:
                return fired, rounds_seen
            c.act(bf.ACT_START)
            log('start')
        elif ph == bf.PH_SHOP and me < 10 and rd not in shopped and not c.pend:
            shopped.add(rd)
            if buys:
                it = buys.pop(0)
                c.act(bf.ACT_BUY, [it, 1])
                log('buy %d' % it)
                time.sleep(0.2)
                c.poll(0.2)
            c.act(bf.ACT_DONE)
        elif ph == bf.PH_AIM and me < 10 and c.st[4] == me and last_turn != (rd, c.st[13]) and not c.pend:
            last_turn = (rd, c.st[13])
            mx = c.seat(me, 17) | c.seat(me, 18) << 8
            foes = [s for s in range(10) if s != me and c.seat(s, 9) and c.seat(s, 21) & 1]
            fx = c.seat(foes[0], 17) | c.seat(foes[0], 18) << 8 if foes else 160
            ang = 50 if fx > mx else 130
            pw = min(c.seat(me, 11) * 10, 200 + 2 * abs(fx - mx))
            w = next((i for i in (1, 25, 12) if c.st[bf.OFF_INV + i]), 0)
            c.act(bf.ACT_FIRE, [ang, pw & 255, pw >> 8, w, 0xFF, 0xFF])
            fired += 1
            log('fire %d %d weapon %d' % (ang, pw, w))
        elif ph == bf.PH_ROUNDEND:
            rounds_seen.add(rd)
            if early and len(rounds_seen) >= rounds:
                return fired, rounds_seen
        elif ph == bf.PH_GAMEOVER:
            over = True
            if len(rounds_seen) >= rounds:
                return fired, rounds_seen
        if time.time() - c.t_last > 10:
            c.send(ord('P'))
    raise TimeoutError('the game did not end')


def start_fake(d, *opts):
    os.makedirs(d, exist_ok=True)
    rd = os.path.join(d, 'ready')
    if os.path.exists(rd):
        os.remove(rd)
    p = subprocess.Popen([sys.executable, '-I', '-B', os.path.join(HERE, 'barrage_fake.py'), d] + list(opts),
                         stdout=open(os.path.join(d, 'server.out'), 'w'), stderr=subprocess.STDOUT)
    for _ in range(100):
        if os.path.exists(rd):
            return p, int(open(rd).read())
        time.sleep(0.05)
    p.kill()
    fail('host: the stand-in does not start')


def host(d):
    p, port = start_fake(d, '--bot-ms', '100', '--shop-s', '5', '--aim-s', '10', '--end-s', '0.5')
    try:
        # the rooms; an unknown room; a screen the server cannot serve
        c = Client('127.0.0.1', port)
        c.send(ord('T'))
        c.poll(0.5)
        if [r[0] for r in c.rooms][:2] != ['room1', 'room2']:
            fail('host: the room list %r' % c.rooms)
        c.hello('nosuch', 'vera')
        c.poll(0.5)
        if c.errors != [1]:
            fail('host: an unknown room: %r, not E 1' % c.errors)
        c.hello('room1', 'vera', hz=55)
        c.poll(0.5)
        if c.errors != [1, 4]:
            fail('host: 55 Hz: %r, not E 4' % c.errors)
        c.s.close()
        # the game
        c = Client('127.0.0.1', port)
        c.hello('room1', 'vera')
        fired, rounds = play(c, 2, [1, 25], log=lambda s: None, secs=240)
        cat = bytes(c.cat)
        if len(c.st) != 378 or c.st[20] | c.st[21] << 8 != len(cat) or bytes(c.st[22:24]) != bytes(bf.fletcher(cat)):
            fail('host: the CATALOG\'s length or sum against the STATE')
        if cat[1] != 48:
            fail('host: the CATALOG\'s items')
        c.send(ord('B'))
        time.sleep(0.3)
        c.s.close()
    finally:
        time.sleep(0.3)
        p.kill()
    lg = open(os.path.join(d, 'barrage.log')).read()
    m = [int(x) for x in re.findall(r'most in flight (\d+)', lg)]
    if not m or max(m) > 192:
        fail('host: the window: %r bytes in flight' % m)
    if not re.search(r'BUY \d+ 1 ok', lg):
        fail('host: no purchase')
    if len(re.findall(r'^\S+ ROUNDEND', lg, re.M)) < 2 or 'GAMEOVER' not in lg:
        fail('host: two rounds and the game\'s end')
    need = {0x10, 0x20, 0x25, 0x3A}
    if not need <= set(c.ops):
        fail('host: the scripts\' ops %r' % sorted(c.ops))
    print('ok    host: FujiBarrage\'s stand-in: rooms, E 1 and E 4, %d shots of ours, %d segments read to OP_END '
          '(ops %s), %d TERRAIN columns, the CATALOG (%d bytes, its sum), %d rounds and the game\'s end, at most '
          '%d bytes in flight' % (fired, c.segs, ' '.join('%02X' % k for k in sorted(c.ops)), c.columns, len(cat),
                                  len(rounds), max(m)))


def session(d):
    lg = open(os.path.join(d, 'srv', 'barrage.log')).read()
    con = open(os.path.join(d, 'log.txt'), errors='replace').read()
    h = re.search(r'HELLO version (\d+) flags (\d+) room (\S+) name (\S+) w (\d+) h (\d+) par (\d+) hz (\d+) '
                  r'tankw (\d+) tankh (\d+) buf (\d+) bands (\d+) caps (\d+) plat (\d+)', lg)
    if not h:
        fail('session: no HELLO')
    v = [h.group(i) for i in range(1, 15)]
    v[2] = 'room1' if v[2].startswith('room') else v[2]
    if v != ['1', '0', 'room1', 'VERA', '320', '200', '64', '60', '12', '6', '4096', '0', '0', '88']:
        fail('session: the HELLO %r' % v)
    if 'BADFRAME' in lg:
        fail('session: a damaged frame came from the X16')
    if not re.search(r'BUY \d+ \d+ ok', lg):
        fail('session: no purchase in the shop')
    ours = re.findall(r'FIRE (\d+) kind 1 weapon (\d+)', lg)
    if not ours:
        fail('session: the X16 never fired')
    segs = re.findall(r'SEG sid (\d+) seg (\d+)', lg)
    dones = set(re.findall(r'DONE sid (\d+) seg (\d+)', lg))
    missing = [s for s in segs if s not in dones]
    if missing[:-1]:
        fail('session: segments sent and never played (no D): %r' % missing)
    if len(re.findall(r'ROUNDEND', lg)) < 2 or 'GAMEOVER' not in lg:
        fail('session: two rounds and the game\'s end')
    if 'BYE' not in lg:
        fail('session: the X16 did not say goodbye')
    if 'RESYNC' in lg:
        print('      (a resync was asked for: %d)' % lg.count('RESYNC'))
    for k in ('BAR CATALOG', 'BAR SEG', 'BAR PLAYED', 'BAR BUY', 'BAR FIRE'):
        if k not in con:
            fail('session: the console has no "%s"' % k)
    # (V1280) the pointer: hidden on the field (screen 4), the arrow inside the screen on the others (the messages, the game's end; the test's shop has no calm half second)
    spr = open(os.path.join(HERE, '..', 'tools', 'mkpointers.py')).read()
    arrow = (0x16C00 + int(re.search(r'^SLOT_OFFSET = (\d+)', spr, re.M).group(1))) >> 5
    ptr = [tuple(int(v) for v in m) for m in re.findall(r'BAR POINTER (\d+) (\d+) (\d+) (\d+) (\d+)', con)]
    field = [p for p in ptr if p[0] == SCR_FIELD]
    lists = [p for p in ptr if p[0] != SCR_FIELD]
    if not field or any(p[1] for p in field):
        fail('session: the pointer on the field %r (hidden wanted)' % field)
    if not lists or any(not p[1] or p[4] != arrow or not 0 <= p[2] < 312 or not 0 <= p[3] < 232 for p in lists):
        fail('session: the pointer off the field %r (the arrow, %d, inside 320 x 240 wanted)'
             % (lists, arrow))
    after = [float(x) for x in re.findall(r'DONE sid \d+ seg \d+ taken \d+ after ([\d.]+) s', lg)]
    print('ok    session: the HELLO (320 x 200, PAR 64, 60 Hz, buffer 4096, platform 88), a purchase, %d shots '
          'of ours, %d segments each played and D\'d (%.1f s at most from sending to D), %d rounds, the game\'s '
          'end, goodbye; the pointer hidden on the field (%d times), the arrow on the lists (%d)'
          % (len(ours), len(segs), max(after) if after else 0, len(re.findall('ROUNDEND', lg)), len(field), len(lists)))


def real(hostname, port, rounds):
    c = Client(hostname, port)
    c.send(ord('T'))
    c.poll(2)
    print('rooms:', c.rooms)
    free = [r for r in c.rooms if r[2] == 0 and r[3] == 0 and not r[0].startswith('room5')
            and not r[0].startswith('room6')]
    if not free:
        print('no room with nobody in it, waiting: no real check')
        return
    c.hello(free[0][0], 'VERA X16', w=320, h=200, par=64, hz=60, buf=4096, plat=1)
    fired, rs = play(c, rounds, [1], log=print, secs=300, early=True)
    c.send(ord('B'))
    time.sleep(0.5)
    sl = sorted(c.seglens)
    cat = bytes(c.cat)
    print('real: %d shots, rounds %r, %d segments, ops %r, %d bytes, %d frames' % (
        fired, sorted(rs), c.segs, sorted('%02X' % k for k in c.ops), c.bytes, c.frames))
    print('segments: median %d, 90%% %d, largest %d bytes; over 1 KB %d, over 2 KB %d' % (
        sl[len(sl) // 2], sl[len(sl) * 9 // 10], sl[-1], sum(1 for x in sl if x > 1024), sum(1 for x in sl if x > 2048)))
    print('catalog %d bytes, its sum %s the STATE\'s; STATE %d bytes' % (
        len(cat), 'matches' if bytes(c.st[22:24]) == bytes(bf.fletcher(cat)) and c.st[20] | c.st[21] << 8 == len(cat)
        else 'does NOT match', len(c.st)))


def png(raw, out):
    """a screen of the test build (canvas, palette, 1 bpp screen) as a 640 x 480 PNG"""
    from PIL import Image
    b = open(raw, 'rb').read()
    if len(b) != 76800 + 512 + 9600 + 160 + 1792:
        fail('the screen %s: %d bytes' % (raw, len(b)))
    can, pal, ink = b[:76800], b[76800:77312], b[77312:86912]
    attr, pics = b[86912:87072], b[87072:]
    rgb = []
    for i in range(256):
        lo, hi = pal[2 * i], pal[2 * i + 1]
        rgb.append((((hi & 15) * 17), ((lo >> 4) * 17), ((lo & 15) * 17)))
    im = Image.new('RGB', (320, 240))
    px = im.load()
    for y in range(240):
        for x in range(320):
            if ink[y * 40 + (x >> 3)] & (0x80 >> (x & 7)):
                px[x, y] = rgb[1]
            else:
                px[x, y] = rgb[can[y * 320 + x]]
    for n in range(20):                 # the sprites (z 2: under the 1 bpp screen's ink)
        a = attr[8 * n:8 * n + 8]
        if not a[6] & 0x0C:
            continue
        addr = (a[0] << 5) | ((a[1] & 15) << 13)
        x, y = a[2] | (a[3] & 3) << 8, a[4] | (a[5] & 3) << 8
        x, y = (x - 1024 if x >= 512 else x), (y - 1024 if y >= 512 else y)
        off = addr - 0x15600
        if not 0 <= off < len(pics):
            continue
        row = (a[7] & 15) << 4
        for v in range(16):
            for u in range(16):
                byte = pics[off + v * 8 + u // 2]
                c = (byte >> 4) if u % 2 == 0 else (byte & 15)
                if c and 0 <= x + u < 320 and 0 <= y + v < 240 and \
                        not ink[(y + v) * 40 + ((x + u) >> 3)] & (0x80 >> ((x + u) & 7)):
                    px[x + u, y + v] = rgb[row + c]
    im.resize((640, 480), Image.NEAREST).save(out)


def main(a):
    if len(a) >= 3 and a[0] == 'png':
        png(a[1], a[2])
    elif len(a) >= 2 and a[0] == 'host':
        host(a[1])
    elif len(a) >= 2 and a[0] == 'session':
        session(a[1])
    elif len(a) >= 3 and a[0] == 'real':
        real(a[1], int(a[2]), int(a[3]) if len(a) > 3 else 1)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
