#!/usr/bin/env python3
"""A Zimodem 4.0.x in command mode as the firmware itself behaves, with a
Wi-Fi's latency (DECISIONS V213): the X16's UART reaches it through the
emulator's TCP back-end (-uart 9FE0 tcp:127.0.0.1:<port>), so a gate can
run a program against it in place of the emulator's own modem (which
answers at once and differs from the firmware where V211 broke on the
user's card).

    zimreal.py <folder>  (writes <folder>/zim.port; its log <folder>/zim.log)
        [--loop MS] [--write MS] [--connect MS] [--net MS] [--jitter MS]
        [--stallp P --stall MS [--stallall]] [--rxcap N] [--seed N]
        [--mlog FILE]   (the emulated modem's log= lines, for the checkers)
        [--first-id N] [--attclose N,N...] [--cutmark TEXT --cutstall MS]
        [--hosts NAME=IP[:PORT],...]   (V630-V636: gate net's review sessions; V1086: a port of its own)
        [--vtls stock|1.1] [--tlsfail NAME=CODE,...]   (V890)
        [--vmp3 PROGRAM]   (V960: Veranda Zimodem 1.1's AT+VMP3)
        [--vmp3script ITEM,ITEM...]   (V1052: what each AT+VMP3 request meets)
        [--realtls] [--rxlog]   (V1015: ATCS a real TLS connection from the
        PC; what the servers sent kept in <folder>/rx-<id>.bin)
        [--realpkt LIB]   (V1070: the firmware's own packet code answers
        XON and ATL: tests/zimpkt.py's build of zcommand.ino's)

Modelled on Zimodem's source (zcommand.ino 4.0.x: readSerialStream,
doTransmitCommand, sendNextPacket, doHangupCommand; serout.ino), not on
its manual:
- the serial line is read by the firmware's loop: an XON (ATF3) sets
  packetXOn and calls sendNextPacket at once; a CR or an LF ends a
  command line (an XON inside it is taken out, not part of it);
- sendNextPacket: nothing when the 4 KB serial buffer has less room than
  a packet (packetXOn stays set: the next pass of the loop answers it);
  the connections in turn from the one after the last; a packet, or a
  connection gone (NO CARRIER <id>), which leaves packetXOn SET: the loop
  calls sendNextPacket again on its next pass, so another answer (a
  packet, or "[ id 0 0 ]") follows without an XON; nothing: an empty
  header with the first connection's id;
- ATT<n>: with no current connection, or one that is gone, ERROR at once
  and its n bytes are NOT read (they are taken as command lines); else
  readBytes(n) (1 s), the write to the connection (--write ms: a TLS
  record over Wi-Fi), then OK. While a command runs, nothing else is
  read (an XON waits);
- ATC"host:port", ATCS"host:port": the connection made (--connect ms; a
  plain TCP one), "CONNECT <id>", current; ATC<id> selects; ATH<id>
  deletes (current becomes the first connection if it was that one),
  ATH0 the current one, ATH all; a client's node stays after its NO
  CARRIER until ATH;
- (V630) the ids count from 1 at power-on (WiFiNextClientId) and are never
  reset: --first-id starts them where a modem that has made that many
  connections is (254: past 255 soon; 1000);
- (V631) ATZ and AT&F: the saved profile and the factory one (echo on,
  flow control off: no packets for an XON) as doResetCommand and
  doFactoryReset leave the modem; a command line is run from the "at" in
  it, anywhere (doSerialCommand), so a payload read as command lines
  (ATT's ERROR) runs whatever "at" it holds;
- (gates' knobs) --attclose: an ATT<n> with that n finds its connection
  closed by the other side just then (its FIN came between the X16's
  last pull and the ATT: ERROR, and the payload run as commands), once
  each; --cutmark: the packet whose payload holds TEXT stops before it
  on the line for --cutstall ms (the loop held: a TLS record, the Wi-Fi),
  then the rest comes; --hosts: names resolved to these addresses (two
  servers on one port);
- the line paced at the rate (ATB), so the serial buffer fills as the
  firmware's does; the 4 KB buffer (TBUF) goes to the UART's 128 bytes
  only from the loop (serialOutDeque): while the loop is held (a command
  running, a stall) at most those 128 bytes go on, then the line stops,
  in the middle of a packet if one is there;
- (latency) the loop runs every --loop ms (the ESP32's Wi-Fi and TLS
  work between passes); what a server sends is there --net ms later
  (+ up to --jitter), in the pieces it came in; its close after its data;
- (--stallp, --stall) the loop held for --stall ms when a packet is read
  from a connection, that often (WiFiClientSecure waiting for a whole TLS
  record; --stallall: plain connections too, the Wi-Fi's own pauses):
  with an XON ahead (vrahead.c) the packet before it is in TBUF and stops
  half way on the line; (--rxcap) the serial receive buffer's size: more
  while the loop is held is lost;
- (V890, --vtls) the firmware's TLS: stock (the default: Zimodem 4.0.x and
  Veranda Zimodem 1.0, no AT+VTLS: an AT+ command it does not know is
  ERROR) or 1.1 (Veranda Zimodem 1.1's TLS.md): AT+VTLS? (and AT+VTLS)
  "VTLS 1.1 VERIFY=<v> CLOCK=1 ROOTS=113 2026-12-03 STARTTLS[ NEXT0]",
  "LAST ...", OK; AT+VTLS=0, =1, =NEXT0, =NEXT1; AT+VTLS=STARTTLS[,<id>]
  (the connection marked secure, still plain TCP here: OK; or "TLS ERROR
  <code> <text>", ERROR and the connection closed). --tlsfail: a TLS
  connection (ATCS, STARTTLS) to that name, as dialled, fails the check
  with that code (3 not trusted, 5 expired ...): "TLS ERROR <code> <text>"
  then NO ANSWER (ATCS); unless checking is off (AT+VTLS=0) or an
  AT+VTLS=NEXT0 is waiting, which the next ATCS (or STARTTLS) uses up
  whether it connects or not (a plain ATC leaves it waiting). Every TLS
  connection is logged (--mlog) "VTLS <host> <checked|unchecked|fail
  <code>>", each AT+VTLS command as any other (@<baud> AT+VTLS...).
- (V960, --vmp3) Veranda Zimodem 1.1's internet radio (its MP3.md):
  AT+VMP3? the identify line ("PROGRAM info"), OK; AT+VMP3"?:0" a
  connection with that line, closed after it; AT+VMP3"<vrate>,<fmt>:<n>"
  (CONNECT <id> at once, as the firmware's internal connection): the n
  bytes the X16 then writes (ATT) are the station's address, and
  "PROGRAM fetch <address> <vrate>,<fmt>" (veranda-zimodem's host/vmp3:
  the firmware's own code built for the PC) makes the reply, read into
  the connection while it holds less than the firmware's 16 KB ring (so
  the station's TCP waits as on the card); its end closes the
  connection, ATH stops it. Every reply is kept in <folder>/vmp3-<id>.bin
  (what the X16 was sent, for the gate's sums), the program's log in
  <folder>/vmp3.log. Without --vmp3 an AT+VMP3 is ERROR (stock Zimodem).
  (V1052) --vmp3script: the station requests (not "?") in turn meet: ok
  (as above), silent (no answer to the command at all), error (ERROR),
  stall=N (N bytes of the reply, then nothing more: the connection stays
  open), cut=N (N bytes, then the connection closed with no end record),
  damage=N (from the reply's Nth packet on, 4 % of its packets with a
  byte changed and 4 % with a byte lost on the line); (V1070) rt=N (after
  the reply's first N bytes and its header the rest at the rate the X16
  plays it, four records at a time: a station paced in real time, the
  firmware's ring empty between records, so that XONs get empty answers
  between packets, as on the card); ITEM+ITEM: both (damage=30+rt=0);
  ITEM*K: K times;
  after the list, ok. The modem log's "VMP3 SCRIPT <item>" lines.
- (V1070, --realpkt) the packets made by Zimodem's own code, not by this
  file's model of it (send_next, header, resend below): sendNextPacket,
  packetOut, reSendLastPacket, headerOut, doLastPacket copied out of the
  firmware's zcommand.ino and built for the PC (tests/zimpkt.py,
  tests/zimpkt.cpp), called where the firmware calls them (an XON, each
  pass of the loop, ATL), the connections' bytes this file's. Found with
  it: the model differed from the firmware on packets with numbers (ATS45=4):
  an empty answer is "[ id num 0 0 ]" and uses up a number (the model:
  "[ id 0 0 ]", none), and ATL after one is that empty header again, not
  the last data (the model: always the last data). The line's damage,
  stalls and cut marks, the logs and counts as before, on its bytes.

- (V1095, --vmlink) VMP3 1.1's fast link: AT+VMP3=<rate> (veranda-zimodem's
  MP3.md), the session answered by the firmware's own code
  (src/vmp3/vmlink.c as host/vmlink.so, through ctypes), its stream's ring
  fed by "PROGRAM fetch" as above; the reply kept in <folder>/vmp3-L<n>.bin.
  Without it AT+VMP3? says VMP3 1.0 (no LINK) and AT+VMP3= is ERROR, as a
  modem with the older firmware. --linkscript: the sessions in turn meet
  (ITEM+ITEM both, ITEM*K K times; after the list, ok): ok; max=R (a line
  that does not hold above R baud: the session's frames all lost both ways
  when its rate is faster); lose=P, hurt=P (P % of the frames lost, or
  damaged: a byte changed, a few lost, the rest cut off; both ways);
  late=MS (every answer that late), latep=MS (one in 40); mute=S,
  muteback=S (S seconds after the hello the modem says nothing more: for
  good, or for 8 s, its loop held by the Wi-Fi; the X16's bytes wait);
  slow=B (the answers B ms a byte-hundred later: a line too slow for 16
  kHz); stall=N (the stream's N bytes, then nothing); cut=N (then its end
  without an end record); nobye (the goodbye unheard: back by itself after
  5 s); busy=K (AT+VMP3= ERROR K times first). The modem log: "LINK ..."
  lines; a line of the X16's that is no AT command is logged "JUNK".

MIT licence (see LICENSE)."""
import argparse
import os
import subprocess
import random
import re
import socket
import ssl
import sys
import time

XON, XOFF, CR, LF = 0x11, 0x13, 13, 10
TBUF = 4096


def crc8(data):
    crc = 0
    for b in data[:255] if len(data) < 256 else b'':
        for _ in range(8):
            s = (crc ^ b) & 1
            crc >>= 1
            if s:
                crc ^= 0x8C
            b >>= 1
    return crc


class Node:
    def __init__(self, cid, sock, host):
        self.id = cid
        self.sock = sock
        self.host = host
        self.rx = bytearray()           # available()
        self.tx = bytearray()           # written, not sent yet
        self.later = []                 # (when, bytes or None: the close)
        self.connected = True           # isConnected()
        self.was = True                 # wasConnected
        self.eof_read = False
        self.pnum = 1                   # (V677) nextPacketNum (WiFiClientNode's: from 1)
        self.last = [None, None]        # lastPacket[1], [2]: (num, bytes)
        self.blank = 0                  # (V1070) blankPackets: empty answers since its last packet


class Zim:
    def __init__(self, ser, a, log, mlog):
        self.mlog = mlog
        self.ser = ser
        self.a = a
        self.log = log
        self.rnd = random.Random(a.seed)
        self.t0 = time.monotonic()
        self.sin = bytearray()          # from the X16, not read yet
        self.out = bytearray()          # TBUF: to the X16
        self.hw = bytearray()           # the UART's own 128 bytes: what goes on while the loop is held
        self.out_t = time.monotonic()
        self.baud = 115200
        self.echo = True
        self.verbose = True
        self.longr = True
        self.quiet = False
        self.flow = 0
        self.psize = 127
        self.bintype = 0
        self.lastpid = 0
        self.conns = []
        self.current = None
        self.nextc = None
        self.xon = False
        self.next_id = a.first_id
        self.attclose = [int(x) for x in a.attclose.split(',')] if a.attclose else []
        self.cutmark = a.cutmark.encode('latin-1') if a.cutmark else None
        self.hosts = dict(x.split('=', 1) for x in a.hosts.split(',')) if a.hosts else {}
        # (V890) Veranda Zimodem 1.1's TLS (--vtls 1.1)
        self.vtls = a.vtls == '1.1'
        self.verify = True
        self.nextoff = False
        self.tlslast = None             # (code, host, note) of the last TLS connection
        self.tlsfail = {k: int(v) for k, v in (x.split('=', 1) for x in a.tlsfail.split(','))} if a.tlsfail else {}
        self.nbuf = bytearray()
        self.busy_until = 0.0
        self.then = None                # what a command does when its time is up
        self.want = 0                   # ATT: bytes still to read
        self.want_t = 0.0
        self.tx = bytearray()
        self.next_loop = 0.0
        self.stats = {}
        self.vscript = []               # (V1052) --vmp3script, expanded
        self.rp = None                  # (V1070) --realpkt: the firmware's packet code
        if a.realpkt:
            sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
            from zimpkt import RealPkt
            self.rp = RealPkt(a.realpkt, self.rp_avail, self.rp_read, self.rp_conn, self.rp_drain)
        self.vl = None                  # (V1095) the fast link's session
        self.vln = 0
        self.lscript = []
        self.lbusy = 0
        for it in (a.linkscript.split(',') if getattr(a, 'linkscript', None) else []):
            it, _, k = it.partition('*')
            self.lscript += [it] * (int(k) if k else 1)
        for it in (a.vmp3script.split(',') if a.vmp3script else []):
            it, _, k = it.partition('*')
            self.vscript += [it] * (int(k) if k else 1)

    def M(self, s):
        # (the emulated modem's log= lines, which the gates' checkers read)
        if self.mlog:
            self.mlog.write(s + '\n')
            self.mlog.flush()

    def L(self, s):
        if self.log:
            self.log.write('%9.3f %s\n' % (time.monotonic() - self.t0, s))
            self.log.flush()

    def count(self, k):
        self.stats[k] = self.stats.get(k, 0) + 1

    # ---- the serial line -------------------------------------------------
    def put(self, b):
        self.out += b

    def prints(self, s):
        self.put(s.encode('latin-1'))

    def room(self):
        return TBUF - 1 - len(self.out)

    def pace(self):
        now = time.monotonic()
        n = int((now - self.out_t) * self.baud / 10)
        if n <= 0:
            return
        self.out_t = now if n >= len(self.hw) else self.out_t + n * 10 / self.baud
        if self.hw:
            k = min(n, len(self.hw))
            try:
                self.ser.sendall(bytes(self.hw[:k]))
            except OSError:
                sys.exit(0)
            del self.hw[:k]

    def deque(self):
        # (serialOutDeque: TBUF to the UART, from the loop only; V1070: and
        # only while isSerialOut, the firmware's XON_STATE with ATF3)
        if self.rp and not self.rp.serial_out():
            return
        k = min(len(self.out), 128 - len(self.hw))
        if k > 0:
            self.hw += self.out[:k]
            del self.out[:k]

    def response(self, word, cid=0):
        if self.quiet:
            return
        if cid and self.longr:
            self.prints('\r\n%s %d\r\n' % (word, cid))
        else:
            self.prints('\r\n%s\r\n' % word)

    # ---- the connections -------------------------------------------------
    def service(self):
        now = time.monotonic()
        for c in self.conns:
            if c.sock is not None and not c.eof_read:
                while True:
                    try:
                        d = c.sock.recv(4096)
                    except (BlockingIOError, ssl.SSLWantReadError, ssl.SSLWantWriteError):
                        break
                    except OSError:
                        d = b''
                    lat = (self.a.net + self.rnd.random() * self.a.jitter) / 1000.0
                    last = c.later[-1][0] if c.later else 0
                    c.later.append((max(now + lat, last), d if d else None))
                    if not d:
                        c.eof_read = True
                        break
            while c.later and c.later[0][0] <= now:
                d = c.later.pop(0)[1]
                if d is None:
                    c.connected = False
                    self.L('closed %d (by the other side)' % c.id)
                    self.M('CLOSED %d (by the other side)' % c.id)
                else:
                    c.rx += d
                    if self.a.rxlog:
                        with open(os.path.join(self.a.folder, 'rx-%d.bin' % c.id), 'ab') as f:
                            f.write(d)
            if getattr(c, 'vmp3', False):
                self.vmp3_service(c)
            if c.tx and c.sock is not None:
                try:
                    n = c.sock.send(c.tx)
                    del c.tx[:n]
                except (BlockingIOError, ssl.SSLWantReadError, ssl.SSLWantWriteError):
                    pass
                except OSError:
                    c.tx.clear()
                    c.connected = False

    def delete(self, c):
        if self.rp:
            self.rp.drop(c.id)
        if getattr(c, 'proc', None) is not None:
            try:
                c.proc.terminate()
                c.proc.wait(5)
            except (OSError, subprocess.TimeoutExpired):
                c.proc.kill()
            c.proc = None
            self.M('VMP3 STOP %d' % c.id)
        if c.sock is not None:
            try:
                c.sock.close()
            except OSError:
                pass
        self.conns.remove(c)

    def nxt(self, c):
        i = self.conns.index(c)
        return self.conns[i + 1] if i + 1 < len(self.conns) else None

    # ---- sendNextPacket (zcommand.ino) ----------------------------------
    def send_next(self):
        if self.rp:
            self.rp_call(self.rp.loop)
            return
        if self.room() < self.psize:
            if self.xon:
                self.count('deferred')
            return
        first = self.nextc
        if self.nextc not in self.conns:
            self.nextc = None
        if self.nextc is None or self.nxt(self.nextc) is None:
            first = None
            self.nextc = self.conns[0] if self.conns else None
        else:
            self.nextc = self.nxt(self.nextc)
        while self.nextc is not None and self.xon:
            c = self.nextc
            if c.rx:
                n = min(len(c.rx), self.psize)
                d = bytes(c.rx[:n])
                del c.rx[:n]
                self.xon = False
                self.count('packets')

                num = c.pnum
                c.pnum = (c.pnum + 1) & 255
                # (V1070) after empty answers lastPacket[2] is an empty one numbered
                # nextPacketNum - 1: the firmware's, this packet's own number
                c.last = [(num, d), ((c.pnum - 1) & 255, b'') if c.blank else c.last[0]]
                c.blank = 0
                self.lastpid = c.id

                c.npk = getattr(c, 'npk', 0) + 1

                def emit():
                    # (V1070) packetOut(uint8_t id, ...): a packet's header has the id's low
                    # byte only (empty answers, CONNECT, NO CARRIER the whole id)
                    self.header(c.id & 255, num, n, crc8(d))
                    dmg = getattr(c, 'dmg_after', None)
                    self.put(self.line_damage(c.id, d, 0.04 if dmg is not None and c.npk >= dmg else None))
                    self.L('packet %d %d #%d' % (c.id, n, num))
                if self.cutmark and self.cutmark in d:
                    # (the line stops in this packet, before the mark, for --cutstall ms)
                    k = d.index(self.cutmark)
                    self.cutmark = None
                    self.header(c.id & 255, num, n, crc8(d))
                    self.put(d[:k])
                    self.deque()
                    self.L('CUT packet %d %d at %d' % (c.id, n, k))
                    self.M('CUT %d %d %d' % (c.id, n, k))
                    self.wait(self.a.cutstall, lambda: self.put(d[k:]))
                elif (c.secure or self.a.stallall) and self.rnd.random() < self.a.stallp:
                    # (WiFiClientSecure's read waiting for a whole TLS record:
                    # the loop held, TBUF not drained: a packet before this
                    # one stops half way on the line)
                    self.L('TLS read stall %g ms' % self.a.stall)
                    self.count('stalls')
                    self.wait(self.a.stall, emit)
                else:
                    emit()
                return
            elif not c.connected:
                if c.was:
                    c.was = False
                    self.response('NO CARRIER', c.id)
                    self.L('NO CARRIER %d (packetXOn left set)' % c.id)
                    self.M('NO CARRIER %d' % c.id)
                    return                      # (packetXOn still set)
            self.nextc = self.nxt(c)
            if self.nextc is first:
                break
        if self.xon:
            # (V1070) as the firmware: the first connection's number used up (ATS45=4:
            # "[ id num 0 0 ]"), every connection's blankPackets counted
            self.xon = False
            if self.conns:
                f = self.conns[0]
                self.header(f.id, f.pnum, 0, 0)
                self.L('empty %d #%d' % (f.id, f.pnum))
                f.pnum = (f.pnum + 1) & 255
            else:
                self.header(0, 0, 0, 0)
            for c in self.conns:
                if not c.blank:
                    c.last[1] = c.last[0]
                c.blank += 1
            self.count('empties')

    # ---- (V1070) --realpkt: the firmware's own code ----------------------
    def rp_node(self, cid):
        for c in self.conns:
            if c.id == cid:
                return c
        for c in self.conns:            # (a packet's header: the id's low byte, packetOut's uint8_t)
            if c.id & 255 == cid:
                return c
        return None

    def rp_avail(self, cid):
        c = self.rp_node(cid)
        return len(c.rx) if c else 0

    def rp_read(self, cid, n):
        c = self.rp_node(cid)
        if not c:
            return b''
        d = bytes(c.rx[:n])
        del c.rx[:n]
        return d

    def rp_conn(self, cid):
        c = self.rp_node(cid)
        if c and not c.connected and c.was:
            c.was = False               # (what sendNextPacket's NO CARRIER uses: logged below)
            self.L('NO CARRIER %d (packetXOn left set)' % c.id)
            self.M('NO CARRIER %d' % c.id)
        return bool(c and c.connected)

    def rp_drain(self, cap):
        # (packetOut's wait for room: drainForXonXoff reads what the X16 sent, and drops it)
        d = bytes(self.sin[:cap])
        del self.sin[:cap]
        self.L('DRAIN %d bytes from the X16 dropped (drainForXonXoff)' % len(d))
        self.M('DRAIN %d' % len(d))
        return d

    def rp_call(self, f, *a):
        """f (a zp_ function) with TBUF's room; what it made onto the line
        as the model's packets go (damage, stalls, the cut mark, the logs)"""
        self.rp.room(self.room())
        r = f(*a)
        o = self.rp.take()
        n0 = self.rp.count(2)
        if n0 != getattr(self, 'rp_nulls', 0):
            self.rp_nulls = n0
            self.L('NULL nextConn in reSendLastPacket: the ESP32 would panic here')
            self.M('PANIC null nextConn')
        i = 0
        while i < len(o):
            j = o.find(b'\n', i)
            if j < 0:
                self.put(o[i:])
                break
            ln = o[i:j + 1]
            i = j + 1
            f2 = ln.strip().decode('latin-1')
            if not (f2.startswith('[') and f2.endswith(']')):
                self.put(ln)
                continue
            v = [int(x) for x in f2[1:-1].split()]
            cid, n = v[0], (v[2] if len(v) == 4 else v[1])
            num = v[1] if len(v) == 4 else 0
            d = o[i:i + n]
            i += n
            if not n:
                self.count('empties')
                self.put(ln)
                self.L('empty %d #%d' % (cid, num))
                continue
            c = self.rp_node(cid)
            self.count('packets')
            self.lastpid = cid
            if c is not None:
                c.npk = getattr(c, 'npk', 0) + 1
            resend = f == self.rp.last

            def emit(ln=ln, d=d, c=c, cid=cid, n=n, num=num, resend=resend):
                self.put(ln)
                dmg = getattr(c, 'dmg_after', None) if c is not None and not resend else None
                self.put(self.line_damage(cid, d, 0.04 if dmg is not None and c.npk >= dmg else None) if not resend else d)
                self.L('%s %d %d #%d' % ('RESEND packet' if resend else 'packet', cid, n, num))
            if self.cutmark and self.cutmark in d and not resend:
                k = d.index(self.cutmark)
                self.cutmark = None
                self.put(ln)
                self.put(d[:k])
                self.deque()
                self.L('CUT packet %d %d at %d' % (cid, n, k))
                self.M('CUT %d %d %d' % (cid, n, k))
                rest = d[k:] + o[i:]
                self.wait(self.a.cutstall, lambda: self.put(rest))
                return r
            if not resend and c is not None and (getattr(c, 'secure', False) or self.a.stallall) \
                    and self.rnd.random() < self.a.stallp:
                self.L('TLS read stall %g ms' % self.a.stall)
                self.count('stalls')
                rest = o[i:]
                self.wait(self.a.stall, lambda: (emit(), self.put(rest)))
                return r
            emit()
        return r

    def header(self, cid, num, n, crc):
        # (V677) ATS45=4 (BTYPE_NORMAL_PLUS): the packet's number too
        if self.bintype == 4:
            self.prints('[ %d %d %d %d ]\r\n' % (cid, num, n, crc))
        else:
            self.prints('[ %d %d %d ]\r\n' % (cid, n, crc))

    def line_damage(self, cid, d, p=None):
        # (V677, --corrupt, --lose) what the X16 receives of a packet: a byte
        # changed (noise), or a byte lost (its UART's receive FIFO overrun);
        # (V1052) p: both at this rate (--vmp3script's damage)
        corrupt, lose = (p, p) if p is not None else (self.a.corrupt, self.a.lose)
        if len(d) > 8 and corrupt and self.rnd.random() < corrupt:
            k = self.rnd.randrange(len(d))
            self.L('CORRUPT packet %d byte %d' % (cid, k))
            self.M('DAMAGE %d corrupt' % cid)
            self.count('corrupt')
            return d[:k] + bytes([d[k] ^ 0x20]) + d[k + 1:]
        if len(d) > 8 and lose and self.rnd.random() < lose:
            k = self.rnd.randrange(len(d))
            self.L('LOSE packet %d byte %d' % (cid, k))
            self.M('DAMAGE %d lose' % cid)
            self.count('lose')
            return d[:k] + d[k + 1:]
        return d

    def resend(self, v, zeros):
        # (V677) ATL<id> (doLastPacket, reSendLastPacket): the connection's last
        # packet again (a 0 before the id: the one before it), as it was
        # (its number, its CRC); no OK after it
        if self.rp:
            return
        if v == 0:
            v = self.lastpid
        k = [n for n in self.conns if n.id == v]
        if not k:
            self.response('ERROR')
            return
        c = k[0]
        w = zeros + 1                   # (reSendLastPacket's which)
        self.count('resends')
        self.M('RESEND %d' % c.id)
        if w > 2:
            self.header(c.id, 0, 0, 0)
            return
        if c.blank >= w:                # (V1070: the last ones were empty answers: one again; an int,
            self.header(c.id, c.pnum - w, 0, 0)     # -1 for a connection whose empties were not numbered)
            return
        p = c.last[w - 1]
        if p is None or not p[1]:
            self.header(c.id, p[0] if p else 0, 0, 0)
            return
        self.L('RESEND packet %d %d #%d' % (c.id, len(p[1]), p[0]))
        self.header(c.id & 255, p[0], len(p[1]), crc8(p[1]))
        self.put(p[1])

    # ---- commands ---------------------------------------------------------
    def wait(self, ms, then):
        self.busy_until = time.monotonic() + ms / 1000.0
        self.then = then

    def command(self, s):
        self.L('@ %s' % s)
        self.M('@%d %s' % (self.baud, s[s.upper().find('AT'):] if 'AT' in s.upper() else s))
        i = s.upper().find('AT')
        if i < 0:
            self.L('not a command')
            self.M('JUNK %r' % s[:40])
            self.response('ERROR')
            return
        s = s[i + 2:]
        u = s.upper()
        i = 0

        def num():
            nonlocal i
            j = i
            while i < len(s) and s[i].isdigit():
                i += 1
            return int(s[j:i]) if i > j else None
        while i < len(s):
            c = u[i]
            i += 1
            if c == ' ':
                continue
            if c in 'EVXQF':
                v = num() or 0
                if c == 'E':
                    self.echo = v != 0
                elif c == 'V':
                    self.verbose = v != 0
                elif c == 'X':
                    self.longr = v != 0
                elif c == 'Q':
                    self.quiet = v != 0
                else:
                    self.flow = v
                    if self.rp:
                        self.rp.flow(v)
            elif c == '&':
                if i < len(s) and u[i] == 'F':
                    self.reset('AT&F')
                i += 1
                if i < len(s) and s[i] == '"':
                    j = s.find('"', i + 1)
                    i = len(s) if j < 0 else j + 1
                else:
                    num()
            elif c == 'S':
                r = num()
                if r is None or i >= len(s) or s[i] != '=':
                    self.response('ERROR')
                    return
                i += 1
                v = num()
                if r == 40 and v:
                    self.psize = v
                    if self.rp:
                        self.rp.psize(v)
                if r == 45:
                    self.bintype = v
                    if self.rp:
                        self.rp.bintype(v)
            elif c == 'B':
                v = num()
                self.response('OK')
                self.pace_flush()
                self.baud = v or self.baud
                return
            elif c == 'L' and self.rp:
                j = i
                while i < len(s) and s[i].isdigit():
                    i += 1
                v = int(s[j:i] or '0')
                if v:
                    self.count('resends')
                    self.M('RESEND %d' % v)
                if self.rp_call(self.rp.last, s[j:i]) == 1:
                    self.response('ERROR')
                return
            elif c == 'L':
                j = i
                while i < len(s) and s[i] == '0':
                    i += 1
                zeros = i - j
                v = num() or 0
                if v == 0:
                    zeros = 0
                self.resend(v, zeros)
                return
            elif c == 'I':
                num()
                self.prints('\r\nZIMODEM ESP32 FIRMWARE V4.0.2 (zimreal)\r\n')
            elif c == 'Z':
                self.reset('ATZ')
            elif c == 'C':
                sec = False
                while i < len(s) and s[i].isalpha():
                    sec = sec or s[i] in 'Ss'
                    i += 1
                if i < len(s) and s[i] == '"':
                    j = s.find('"', i + 1)
                    t = s[i + 1:j if j > 0 else len(s)]
                    self.sec = sec
                    if sec:
                        self.M('SECURE %s (%s)' % (t, 'real TLS' if self.a.realtls else 'plain TCP here: no TLS'))
                    self.connect(t)
                    return
                v = num()
                k = [n for n in self.conns if n.id == v]
                if not k:
                    self.response('ERROR')
                    return
                self.current = k[0]
                if self.rp:
                    self.rp.current(v)
            elif c == 'T':
                v = num()
                if v in self.attclose and self.current is not None:
                    self.attclose.remove(v)
                    self.current.connected = False
                    self.L('ATT%d: connection %d closed by the other side just now' % (v, self.current.id))
                    self.M('ATTCLOSE %d %d' % (self.current.id, v))
                if self.current is None or self.current not in self.conns or not self.current.connected:
                    self.L('ATT%s: no connection: ERROR, its bytes not read' % v)
                    self.count('att_error')
                    self.response('ERROR')
                    return
                if v:
                    self.want = v
                    self.want_t = time.monotonic() + 1.0
                    self.tx = bytearray()
                    return
            elif c == '+' and self.a.vmp3 and u[i:i + 4] == 'VMP3':
                self.vmp3_command(s[i + 4:])
                return
            elif c == '+' and self.vtls and u[i:i + 4] == 'VTLS':
                self.vtls_command(s[i + 4:])
                return
            elif c == 'H':
                v = num()
                if v is None:
                    for n in list(self.conns):
                        self.delete(n)
                    self.current = self.nextc = None
                    if self.rp:
                        self.rp.del_all()
                elif v == 0:
                    if self.current is None:
                        self.response('ERROR')
                        return
                    self.delete(self.current)
                    self.current = self.conns[0] if self.conns else None
                    self.nextc = self.current
                else:
                    k = [n for n in self.conns if n.id == v]
                    if not k:
                        self.response('ERROR')
                        return
                    n = k[0]
                    if self.current is n:
                        self.current = self.conns[0] if self.conns[0] is not n else (self.conns[1] if len(self.conns) > 1 else None)
                    if self.nextc is n:
                        self.nextc = self.conns[0] if self.conns[0] is not n else None
                    self.delete(n)
                    self.L('hung up %d' % v)
                    self.M('HANGUP %d' % v)
            else:
                self.L('unknown %s' % c)
                self.response('ERROR')
                return
        self.response('OK')

    # ---- (V960) Veranda Zimodem 1.1's AT+VMP3 ------------------------------
    def vmp3_ident(self):
        if not hasattr(self, '_vmp3_ident'):
            self._vmp3_ident = subprocess.run([self.a.vmp3, 'info'], capture_output=True, text=True).stdout.strip()
            if not self.a.vmlink:       # (V1095: the older firmware)
                self._vmp3_ident = re.sub(r'VMP3 1\.[0-9]', 'VMP3 1.0', self._vmp3_ident).partition(' LINK')[0]
        return self._vmp3_ident

    def vmp3_command(self, rest):
        rest = rest.strip()
        if rest.startswith('=') and self.a.vmlink:
            self.link_command(rest[1:])
            return
        if rest == '?':
            self.prints('\r\n%s\r\n' % self.vmp3_ident())
            self.response('OK')
            return
        if len(rest) < 5 or rest[0] != '"' or rest[-1] != '"' or ':' not in rest:
            self.response('ERROR')
            return
        a, _, n = rest[1:-1].rpartition(':')
        item = ''
        if a != '?' and not any(getattr(k, 'proc', None) is not None or (getattr(k, 'vmp3', False) and k.want)
                                for k in self.conns):
            # (V1052: not while another stream is busy: that is ERROR below, the item kept)
            item = self.vscript.pop(0) if self.vscript else 'ok'
            self.M('VMP3 SCRIPT %s' % item)
            self.L('VMP3 SCRIPT %s' % item)
            if item == 'silent':
                return                  # (no answer at all: the X16's own deadline)
            if item == 'error':
                self.response('ERROR')
                return
        c = Node(self.next_id, None, 'vmp3')
        c.stall_at = c.cut_at = c.dmg_after = c.rt_at = None
        for part in item.split('+'):            # (V1070: damage=30+rt=0)
            kind, _, num = part.partition('=')
            if kind in ('stall', 'cut', 'rt'):
                setattr(c, kind + '_at', int(num))
            elif kind == 'damage':
                c.dmg_after = int(num)
        c.fed = 0
        c.secure = False
        c.vmp3 = True
        c.proc = None
        c.url = bytearray()
        c.params = a
        if a == '?':
            c.want = 0
            c.rx += (self.vmp3_ident() + '\r\n').encode('latin-1')
            c.later.append((time.monotonic() + 0.01, None))
        else:
            try:
                c.want = int(n)
                v, f = (int(x) for x in a.split(','))
            except ValueError:
                self.response('ERROR')
                return
            if not (16 <= v <= 128 and f in (1, 2, 3) and 8 <= c.want <= 1024) or \
                    any(getattr(k, 'proc', None) is not None or (getattr(k, 'vmp3', False) and k.want) for k in self.conns):
                self.response('ERROR')
                return
        self.next_id += 1
        self.conns.append(c)
        self.current = c
        if self.rp:
            self.rp.add(c.id)
        self.L('CONNECT %d vmp3 %s' % (c.id, rest))
        self.M('CONNECT %d vmp3 %s' % (c.id, rest))
        self.response('CONNECT', c.id)

    def vmp3_service(self, c):
        if c.proc is None and c.want and c.tx:
            c.url += c.tx
            c.tx.clear()
            if len(c.url) >= c.want:
                url = c.url[:c.want].decode('latin-1')
                c.save = open(os.path.join(self.a.folder, 'vmp3-%d.bin' % c.id), 'wb')
                c.plog = open(os.path.join(self.a.folder, 'vmp3.log'), 'a')
                c.proc = subprocess.Popen([self.a.vmp3, 'fetch', url, c.params], stdout=subprocess.PIPE,
                                          stderr=c.plog, stdin=subprocess.DEVNULL)
                os.set_blocking(c.proc.stdout.fileno(), False)
                c.t0 = time.monotonic()
                try:
                    v, f = (int(x) for x in c.params.split(','))
                    # (V1070) the reply's bytes a second as the X16 plays them: 257 a block of 504 (IMA4) or 256 (PCM8) samples
                    c.rate = 390625.0 * v / 1024 * 257 / (504 if f == 1 else 256)
                except ValueError:
                    c.rate = 4085.0
                self.L('VMP3 %d %s %s' % (c.id, url, c.params))
                self.M('VMP3 %d %s %s' % (c.id, url, c.params))
        if c.proc is not None:
            while len(c.rx) < 16384:
                lim = 16384 - len(c.rx)
                stop = c.stall_at if c.stall_at is not None else c.cut_at
                if c.rt_at is not None:
                    # (V1070) rt=N: after N bytes the reply comes at the rate it plays, four records
                    # at a time (a station's TCP over Wi-Fi comes in bursts), as from a real station
                    # after its first burst: the firmware's ring is empty between them, and an XON
                    # then gets an empty answer
                    # (the header's 32 bytes at once: the firmware sends it when the station's
                    # HTTP head is read, before the first MP3 frame is decoded)
                    ok = c.rt_at + 32 + int((time.monotonic() - c.t0) * c.rate / 1028) * 1028
                    lim = min(lim, ok - c.fed)
                    if lim <= 0:
                        break
                if stop is not None:
                    lim = min(lim, stop - c.fed)
                    if lim <= 0:
                        if c.cut_at is not None and c.connected:
                            # (V1052) cut: the connection closed, no end record
                            c.proc.terminate()
                            c.proc.wait()
                            c.proc = None
                            c.connected = False
                            c.save.close()
                            self.L('VMP3 CUT %d' % c.id)
                            self.M('VMP3 CUT %d' % c.id)
                        elif not getattr(c, 'stalled', False):
                            c.stalled = True
                            self.L('VMP3 STALL %d' % c.id)
                            self.M('VMP3 STALL %d' % c.id)
                        break
                try:
                    d = os.read(c.proc.stdout.fileno(), lim)
                except BlockingIOError:
                    break
                if not d:
                    c.proc.wait()
                    c.proc = None
                    c.connected = False
                    c.save.close()
                    self.L('VMP3 END %d' % c.id)
                    self.M('VMP3 END %d' % c.id)
                    break
                c.fed += len(d)
                c.rx += d
                c.save.write(d)
                c.save.flush()

    # ---- (V1095) AT+VMP3=<rate>: the fast link ------------------------------
    def link_command(self, rate):
        import ctypes as C
        if not hasattr(self, 'vlib'):
            l = self.vlib = C.CDLL(os.path.abspath(self.a.vmlink))
            l.vlh_new.restype = C.c_void_p
            l.vlh_url.restype = C.c_char_p
            for f in ('vlh_ready', 'vlh_feed', 'vlh_out'):
                getattr(l, f).restype = C.c_size_t
        rate = int(rate) if rate.isdigit() else 0
        if self.lbusy == 0 and self.lscript and 'busy=' in self.lscript[0]:
            self.lbusy = int(self.lscript[0].split('busy=')[1].split('+')[0])
            self.lscript[0] = '+'.join(x for x in self.lscript[0].split('+') if not x.startswith('busy=')) or 'ok'
        if not 9600 <= rate <= 921600 or self.lbusy or any(getattr(k, 'proc', None) is not None for k in self.conns):
            self.lbusy = max(0, self.lbusy - 1)
            self.M('LINK BUSY')
            self.response('ERROR')
            return
        k = self.vl = type('Link', (), {})()
        self.vln += 1
        k.n, k.proc, k.save, k.old, k.baud = self.vln, None, None, self.baud, rate
        k.t0, k.began, k.hold, k.fed, k.out, k.quiet = time.monotonic(), None, 0.0, 0, [], False
        k.got = k.ans = 0
        k.item = self.lscript.pop(0) if self.lscript else 'ok'
        k.o = {}
        for part in k.item.split('+'):
            a, _, v = part.partition('=')
            k.o[a] = float(v) if v else 1.0
        self.M('LINK %d %d SCRIPT %s' % (k.n, rate, k.item))
        self.response('OK')
        self.pace_flush()
        time.sleep(0.020)
        self.sin.clear()
        k.h = C.c_void_p(self.vlib.vlh_new(self.ms()))
        k.buf = C.create_string_buffer(16384)
        self.baud = rate

    def ms(self):
        return int(time.monotonic() * 1000) & 0xFFFFFFFF

    def link_line(self, b, way):
        """a frame on the link's line: b, or what is left of it"""
        k = self.vl
        if k.o.get('max', 1e9) < k.baud:
            return b''
        r = self.rnd.random() * 100
        if r < k.o.get('lose', 0):
            self.M('LINK %d LOST %s' % (k.n, way))
            return b''
        if r < k.o.get('lose', 0) + k.o.get('hurt', 0):
            self.M('LINK %d HURT %s' % (k.n, way))
            at, w = self.rnd.randrange(len(b)), self.rnd.randrange(3)
            if w == 0:
                return b[:at] + bytes([b[at] ^ 0x10]) + b[at + 1:]
            if w == 1:
                return b[:at] + b[at + self.rnd.randrange(1, 12):]
            return b[:at]
        return b

    def link_loop(self):
        import ctypes as C
        k, l = self.vl, self.vlib
        now = time.monotonic()
        if k.proc is not None:                  # the stream into the ring
            while True:
                room = 16384 - l.vlh_ready(k.h)
                for x in ('stall', 'cut'):
                    if x in k.o:
                        room = min(room, int(k.o[x]) - k.fed)
                if room <= 0:
                    if 'cut' in k.o and k.fed >= k.o['cut']:
                        l.vlh_end(k.h)
                    break
                try:
                    d = os.read(k.proc.stdout.fileno(), min(room, 4096))
                except BlockingIOError:
                    break
                if not d:
                    l.vlh_end(k.h)
                    break
                l.vlh_feed(k.h, d, C.c_size_t(len(d)))
                k.fed += len(d)
                k.save.write(d)
                k.save.flush()
        mute = k.o.get('mute', k.o.get('muteback'))
        if mute is not None and k.began and k.began + mute <= now < k.began + mute + (8 if 'muteback' in k.o else 1e9):
            if not k.quiet:
                k.quiet = True
                self.M('LINK %d MUTE' % k.n)
            if 'mute' in k.o and now > k.began + mute + 8:      # (it was dead; then its watchdog: commands again. V1104: 8 s, not 9: the X16 asks again some 9.1 s after the silence began, and 9 raced it)
                self.link_back('restarted')
            return
        if self.sin:
            d = bytes(self.sin)
            self.sin.clear()
            # (the frames one by one on the bad line)
            while d:
                n = 9 + (d[3] | d[4] << 8) if len(d) >= 5 and d[0] == 0x56 else len(d)
                f, d = d[:n], d[n:]
                if 'nobye' in k.o and len(f) > 1 and f[1] == 0x42:
                    continue
                k.got += 1
                f = self.link_line(f, 'X16')
                if f:
                    l.vlh_serial(k.h, f, C.c_size_t(len(f)), self.ms())
                n = l.vlh_out(k.h, k.buf, C.c_size_t(16384))
                if n:
                    late = k.o.get('late', 0) / 1000.0 + k.o.get('slow', 0) * n / 100000.0
                    if 'latep' in k.o and self.rnd.random() < 1 / 80.0:
                        late = k.o['latep'] / 1000.0
                        self.M('LINK %d LATE' % k.n)
                    k.out.append((now + late, k.buf.raw[:n]))
                    k.ans += 1
        if k.proc is None and k.began is None and l.vlh_starts(k.h):
            k.began = now
            url = l.vlh_url(k.h).decode('latin-1')
            par = '%d,%d' % (l.vlh_vrate(k.h), l.vlh_fmt(k.h))
            k.save = open(os.path.join(self.a.folder, 'vmp3-L%d.bin' % k.n), 'wb')
            k.plog = open(os.path.join(self.a.folder, 'vmp3.log'), 'a')
            k.proc = subprocess.Popen([self.a.vmp3, 'fetch', url, par], stdout=subprocess.PIPE, stderr=k.plog,
                                      stdin=subprocess.DEVNULL)
            os.set_blocking(k.proc.stdout.fileno(), False)
            self.M('LINK %d %d HELLO %s %s' % (k.n, k.baud, url, par))
            self.L('LINK %d %d HELLO %s %s' % (k.n, k.baud, url, par))
        while k.out and k.out[0][0] <= now:
            f = self.link_line(k.out.pop(0)[1], 'MODEM')
            if f:
                self.ser.sendall(f)             # (the emulator's UART paces it at the X16's divisor)
        r = l.vlh_poll(k.h, self.ms())
        if r and not k.out:
            self.link_back('goodbye' if l.vlh_session(k.h) == 2 else 'by itself')

    def link_back(self, how):
        import ctypes as C
        k = self.vl
        v = (C.c_uint32 * 5)()
        self.vlib.vlh_stats(k.h, v)
        self.M('LINK %d OVER %s frames %d bad %d again %d empty %d bytes %d' % ((k.n, how) + tuple(v)))
        self.L('LINK %d OVER %s after %.1f s, frames %d bad %d again %d empty %d bytes %d'
               % ((k.n, how, time.monotonic() - (k.began or k.t0)) + tuple(v)))
        if k.proc is not None:
            k.proc.terminate()
            k.proc.wait()
            k.save.close()
        self.vlib.vlh_free(k.h)
        time.sleep(0.020)
        self.baud = k.old
        self.out_t = time.monotonic()
        self.sin.clear()
        self.vl = None

    # ---- (V890) Veranda Zimodem 1.1's AT+VTLS ------------------------------
    TLS_TEXT = {1: 'no connection', 2: 'TLS handshake failed', 3: 'certificate not trusted',
                4: 'certificate is for another name', 5: 'certificate expired',
                6: 'certificate not valid yet', 7: 'TLS handshake timed out',
                8: 'not enough memory for TLS', 9: 'no plain connection to secure', 10: 'connection closed'}

    def tls_check(self, host):
        """a TLS connection to host (its name as dialled): 0, or the code
        it fails with; NEXT0 used up"""
        once = self.nextoff
        self.nextoff = False
        checked = self.verify and not once
        code = self.tlsfail.get(host, 0) if checked else 0
        note = 'OK' if checked else ('OK, not checked (one connection)' if once else 'OK, not checked')
        self.tlslast = (code, host, self.TLS_TEXT[code] if code else note)
        self.M('VTLS %s %s' % (host, 'fail %d' % code if code else ('checked' if checked else 'unchecked')))
        return code

    def tls_error(self, code):
        if not self.quiet and self.verbose:
            self.prints('\r\nTLS ERROR %d %s\r\n' % (code, self.TLS_TEXT[code]))

    def vtls_command(self, rest):
        r = rest.strip().upper()
        if r in ('', '?'):
            self.prints('\r\nVTLS 1.1 VERIFY=%d CLOCK=1 ROOTS=113 2026-12-03 STARTTLS%s\r\n'
                        % (1 if self.verify else 0, ' NEXT0' if self.nextoff else ''))
            if self.tlslast is None:
                self.prints('LAST 0 - no TLS connection yet\r\n')
            else:
                self.prints('LAST %d %s %s\r\n' % self.tlslast)
            self.response('OK')
            return
        if r in ('=0', '=1'):
            self.verify = r == '=1'
        elif r in ('=NEXT0', '=NEXT1'):
            self.nextoff = r == '=NEXT0'
        elif r.startswith('=STARTTLS'):
            arg = r[9:]
            c = self.current
            if arg.startswith(','):
                k = [n for n in self.conns if str(n.id) == arg[1:]]
                c = k[0] if k else None
            elif arg:
                self.response('ERROR')
                return
            if c is None or c not in self.conns or not c.connected or getattr(c, 'secure', False):
                self.tls_error(9)
                self.M('STARTTLS %s refused: no plain connection' % (c.id if c else '-'))
                self.response('ERROR')
                return
            code = self.tls_check(c.host.rpartition(':')[0])
            if code:
                self.tls_error(code)
                c.connected = False         # (closed: the X16 sees NO CARRIER)
                self.M('STARTTLS %d fail %d' % (c.id, code))
                self.response('ERROR')
                return
            c.secure = True
            self.M('STARTTLS %d' % c.id)
        else:
            self.response('ERROR')
            return
        self.response('OK')

    def reset(self, what):
        # (doResetCommand, doFactoryReset: the profile Veranda sends undone)
        self.echo = True
        self.flow = 0
        self.verbose = True
        self.quiet = False
        self.psize = 127
        self.bintype = 0
        if self.rp:
            self.rp.reset(0)
            self.rp.psize(127)
        self.L('%s: echo on, flow control off' % what)
        self.M('RESET %s' % what)

    def pace_flush(self):
        while self.out or self.hw:
            self.deque()
            self.pace()
            time.sleep(0.001)

    def connect(self, t):
        host, _, port = t.rpartition(':')
        if self.vtls and self.sec:          # (V890: the check, before the connection is made)
            code = self.tls_check(host)
            if code:
                self.L('connect %s: TLS ERROR %d' % (t, code))

                def refused():
                    self.tls_error(code)
                    self.prints('\r\nNO ANSWER\r\n')
                self.wait(self.a.connect, refused)
                return
        host, _, p2 = self.hosts.get(host, host).partition(':')
        port = p2 or port                   # (V1086: NAME=IP:PORT)
        try:
            so = socket.create_connection((host, int(port)), timeout=5)
            so.setblocking(False)
            so.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        except (OSError, ValueError) as e:
            self.L('connect %s: %s' % (t, e))
            self.M('ERROR connect %s: %s' % (t, e))
            self.wait(self.a.connect, lambda: self.prints('\r\nNO ANSWER\r\n'))
            return
        if self.sec and self.a.realtls:
            # (V1015) the handshake made here, blocking, as the firmware's ATCS waits for it
            ctx = ssl.create_default_context()
            checked = self.vtls and self.verify and self.tlslast is not None and 'not checked' not in self.tlslast[2]
            if not checked:
                ctx.check_hostname = False
                ctx.verify_mode = ssl.CERT_NONE
            try:
                so.setblocking(True)
                so.settimeout(10)
                so = ctx.wrap_socket(so, server_hostname=host)
                so.setblocking(False)
                self.L('TLS %s %s %s %s' % (t, so.version(), so.cipher()[0], 'checked' if checked else 'unchecked'))
                self.M('TLS %s %s %s' % (t, so.version(), 'checked' if checked else 'unchecked'))
            except (OSError, ssl.SSLError) as e:
                self.L('connect %s: TLS %s' % (t, e))
                self.M('ERROR TLS %s: %s' % (t, e))
                code = 3 if isinstance(e, ssl.SSLCertVerificationError) else 0

                def bad():
                    if code and self.vtls:
                        self.tls_error(code)
                    self.prints('\r\nNO ANSWER\r\n')
                self.wait(self.a.connect, bad)
                return
        c = Node(self.next_id, so, t)
        c.secure = self.sec
        self.next_id += 1

        def done():
            self.conns.append(c)
            self.current = c
            if self.rp:
                self.rp.add(c.id)
            self.L('CONNECT %d %s' % (c.id, t))
            self.M('CONNECT %d %s' % (c.id, t))
            self.response('CONNECT', c.id)
        self.wait(self.a.connect, done)

    def payload_done(self):
        c = self.current
        d = bytes(self.tx)
        self.want = 0
        self.L('ATT payload %d to %d: %r' % (len(d), c.id, d[:80]))

        def ok():
            if c in self.conns and c.connected:
                c.tx += d
                self.response('OK')
            else:
                self.response('ERROR')
        self.wait(self.a.write, ok)

    # ---- readSerialStream + serialIncoming + loop ------------------------
    def loop(self):
        if self.vl is not None:
            self.link_loop()
            return
        now = time.monotonic()
        self.service()
        if self.then is not None:
            if now < self.busy_until:
                return
            f, self.then = self.then, None
            f()
        self.deque()
        if self.want:
            k = min(self.want, len(self.sin))
            self.tx += self.sin[:k]
            del self.sin[:k]
            self.want -= k
            if not self.want:
                self.payload_done()
                return
            if now > self.want_t:
                self.L('ATT: readBytes timed out')
                self.want = 0
                self.response('ERROR')
            return
        cr = False
        while self.sin and not cr:
            b = self.sin.pop(0)
            if b in (CR, LF):
                cr = True
                break
            if self.rp and b in (XON, XOFF) and self.flow in (1, 2, 3):
                if b == XON:
                    self.count('xons')
                self.rp_call(self.rp.xon if b == XON else self.rp.xoff)
            elif b == XON and self.flow in (2, 3):
                self.xon = True
                self.count('xons')
                if self.flow == 3:
                    self.send_next()
            elif b == XOFF:
                self.xon = False
            else:
                if self.echo:
                    self.put(bytes([b]))
                if b in (8, 127):
                    if self.nbuf:
                        self.nbuf.pop()
                else:
                    self.nbuf.append(b)
        if cr and self.nbuf:
            s = self.nbuf.decode('latin-1').strip()
            self.nbuf = bytearray()
            if s:
                self.command(s)
            return
        self.send_next()                # (loop: if(serial.isSerialOut()) sendNextPacket())


def main():
    p = argparse.ArgumentParser()
    p.add_argument('folder')
    p.add_argument('--loop', type=float, default=2.0)
    p.add_argument('--write', type=float, default=40.0)
    p.add_argument('--connect', type=float, default=400.0)
    p.add_argument('--net', type=float, default=60.0)
    p.add_argument('--jitter', type=float, default=80.0)
    p.add_argument('--stall', type=float, default=300.0)
    p.add_argument('--stallp', type=float, default=0.0, help='a TLS read held this often (0..1)')
    p.add_argument('--stallall', action='store_true', help='stalls on plain connections too (the loop held by the Wi-Fi)')
    p.add_argument('--seed', type=int, default=213)
    p.add_argument('--rxcap', type=int, default=0, help='the serial receive buffer (0: no limit)')
    p.add_argument('--mlog', help='the emulated modem\'s log= lines here')
    p.add_argument('--first-id', type=int, default=1, help='the first connection\'s id (WiFiNextClientId + 1)')
    p.add_argument('--attclose', help='ATT<n> with these n: the connection closed just then (n,n,...)')
    p.add_argument('--cutmark', help='the packet holding this text stops before it on the line')
    p.add_argument('--cutstall', type=float, default=4000.0, help='for this many ms')
    p.add_argument('--hosts', help='name=address[:port],... (a host table)')
    p.add_argument('--vtls', default='stock', choices=('stock', '1.1'), help='(V890) the firmware\'s TLS: stock, or Veranda Zimodem 1.1\'s')
    p.add_argument('--tlsfail', help='(V890) name=code,...: a TLS connection to that name fails the check (1.1)')
    p.add_argument('--corrupt', type=float, default=0.0, help='(V677) a packet with a byte changed on the line, this often')
    p.add_argument('--lose', type=float, default=0.0, help='(V677) a packet with a byte lost on the line, this often')
    p.add_argument('--realtls', action='store_true', help='(V1015) ATCS: a real TLS connection (the public servers, by hand)')
    p.add_argument('--rxlog', action='store_true', help='(V1015) each connection\'s bytes from the server kept in <folder>/rx-<id>.bin')
    p.add_argument('--vmp3', help='(V960) veranda-zimodem\'s host/vmp3: AT+VMP3 as Veranda Zimodem 1.1\'s')
    p.add_argument('--realpkt', help='(V1070) tests/zimpkt.py\'s build of the firmware\'s packet code: it answers XON and ATL')
    p.add_argument('--vmp3script', help='(V1052) what each AT+VMP3 station request meets: ok, silent, error, stall=N, cut=N, damage=N; ITEM*K')
    p.add_argument('--vmlink', help='(V1095) veranda-zimodem\'s host/vmlink.so: AT+VMP3=<rate>, the fast link')
    p.add_argument('--linkscript', help='(V1095) what each AT+VMP3=<rate> session meets: ok, max=, lose=, hurt=, late=, ...')
    a = p.parse_args()
    ls = socket.socket()
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(('127.0.0.1', 0))
    ls.listen(1)
    log = open(os.path.join(a.folder, 'zim.log'), 'w')
    with open(os.path.join(a.folder, 'zim.port.tmp'), 'w') as f:
        f.write('%d\n' % ls.getsockname()[1])
    os.rename(os.path.join(a.folder, 'zim.port.tmp'), os.path.join(a.folder, 'zim.port'))
    ser, _ = ls.accept()
    ser.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    ser.setblocking(False)
    z = Zim(ser, a, log, open(a.mlog, 'w') if a.mlog else None)
    z.L('START loop %g write %g connect %g net %g+%g ms' % (a.loop, a.write, a.connect, a.net, a.jitter))
    try:
        while True:
            try:
                d = ser.recv(4096)
                if not d:
                    break
                if a.rxcap and len(z.sin) + len(d) > a.rxcap:
                    # (the ESP32's serial receive buffer full while the loop is held: lost)
                    k = max(0, a.rxcap - len(z.sin))
                    z.L('RX LOST %d bytes' % (len(d) - k))
                    z.count('rxlost')
                    d = d[:k]
                z.sin += d
            except BlockingIOError:
                pass
            z.pace()
            now = time.monotonic()
            if now >= z.next_loop:
                z.next_loop = now + a.loop * (0.5 + z.rnd.random()) / 1000.0
                z.loop()
            time.sleep(0.0005)
    except (ConnectionResetError, BrokenPipeError):
        pass
    # (V633) what the X16 sent last, before its line closed (net_stop's ATH), still read
    for _ in range(200):
        if not z.sin and z.then is None:
            break
        z.loop()
        time.sleep(0.002)
    z.L('END %r' % z.stats)


if __name__ == '__main__':
    main()
