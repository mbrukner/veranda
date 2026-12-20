#!/usr/bin/env python3
"""Gate share (DECISIONS V1040-V1045): a bad serial line between the X16
(the emulator's -uart ... tcp:) and the stand-in for the Wi-Fi card
(host/vfile card), for the fall-back to a slower rate.

    share_proxy.py <card's serial port> <portfile> <log> [--bad <rate> --big <n>] [--silent <rate>] [--slowd <ms>] [--frames <file>]

It follows the X16's commands: "AT+VFILE=<rate>" starts the mode at that
rate, any other AT command (the X16 back at the modem's command rate)
ends it. In the mode it reads the frames ('V', type, seq, length (2),
payload, CRC (4)) both ways and
  --bad R --big N   damages (one payload byte changed) every frame with a
                    payload over N bytes at a rate of R or more, either way:
                    big frames never arrive whole, small ones (hello,
                    polls, results, goodbye) do
  --silent R        at a rate of R or more, from the card's first 'q' (an
                    operation) on: nothing passes either way until the mode
                    ends (the modem stops answering in the middle of it)
  --frames FILE     (V1062) every frame either way into FILE, as it passed:
                    "<time> <x16|card> <rate> <hex>" (tests/share_frames.py
                    checks them); bytes outside frames in the mode as junk
  --slowd MS        (V1060) the card's first answer to each D (a listing's
                    or a GET's piece) held MS ms, nothing read either way
                    meanwhile: an ESP32 busy writing to the PC's connection
                    (its copies for the D sent again pass at once)
The emulator connects here; this connects to the card's port. Exits when
either side closes.

MIT licence (see LICENSE)."""
import select
import socket
import sys
import time


def main():
    cport, portfile, logname = int(sys.argv[1]), sys.argv[2], sys.argv[3]
    a = sys.argv[4:]
    bad = int(a[a.index('--bad') + 1]) if '--bad' in a else 0
    big = int(a[a.index('--big') + 1]) if '--big' in a else 64
    silent = int(a[a.index('--silent') + 1]) if '--silent' in a else 0
    slowd = int(a[a.index('--slowd') + 1]) / 1000 if '--slowd' in a else 0
    log = open(logname, 'w')
    frames = open(a[a.index('--frames') + 1], 'w') if '--frames' in a else None

    def lg(s):
        log.write('%10.3f %s\n' % (time.time(), s))
        log.flush()

    ls = socket.socket()
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(('127.0.0.1', 0))
    ls.listen(1)
    with open(portfile + '.tmp', 'w') as f:
        f.write('%d\n' % ls.getsockname()[1])
    import os
    os.rename(portfile + '.tmp', portfile)
    x16, _ = ls.accept()
    card = socket.create_connection(('127.0.0.1', cport))
    for s in (x16, card):
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    lg('connected')
    st = {'rate': 0, 'mode': False, 'mute': False, 'line': b''}
    damaged = {'x16': 0, 'card': 0}
    dropped = [0]
    # per direction: the bytes of a frame being collected and when it began
    pend = {'x16': [bytearray(), 0.0], 'card': [bytearray(), 0.0]}

    def deliver(frm, data):
        if st['mute']:
            dropped[0] += len(data)
            return
        (card if frm == 'x16' else x16).sendall(bytes(data))

    def frame_done(frm, fr):
        n = fr[3] | fr[4] << 8
        if frm == 'x16':
            st['last'] = fr[1]
        elif slowd and st.get('last') == ord('D') and fr[1] == ord('k') and fr[2] != st.get('held'):
            st['held'] = fr[2]              # (its copies, for the D sent again, at once)
            lg('the answer to a D held %d ms' % (slowd * 1000))
            time.sleep(slowd)               # (nothing read either way meanwhile)
        if frm == 'card' and fr[1] == ord('q') and silent and st['rate'] >= silent and not st['mute']:
            st['mute'] = True
            lg('silent from here (the operation %r at %d)' % (bytes(fr[7:7 + 40]), st['rate']))
        if bad and st['rate'] >= bad and n > big and not st['mute']:
            fr[5 + n // 2] ^= 0x41
            damaged[frm] += 1
            lg('damaged a %c frame of %d bytes from the %s at %d' % (fr[1], n, frm, st['rate']))
        if frames and not st['mute']:
            frames.write('%.4f %s %d %s\n' % (time.time(), frm, st['rate'], bytes(fr).hex()))
            frames.flush()
        deliver(frm, fr)

    def feed(frm, data):
        p = pend[frm]
        for c in data:
            if p[0]:
                p[0].append(c)
                if len(p[0]) >= 5:
                    n = p[0][3] | p[0][4] << 8
                    if n > 1024:            # (not a frame: as it came)
                        if frames:
                            frames.write('%.4f %s %d junk %s\n' % (time.time(), frm, st['rate'], bytes(p[0]).hex()))
                        deliver(frm, p[0])
                        p[0] = bytearray()
                    elif len(p[0]) == 9 + n:
                        frame_done(frm, p[0])
                        p[0] = bytearray()
                continue
            if st['mode'] and c == 0x56:
                p[0] = bytearray([c])
                p[1] = time.time()
                continue
            deliver(frm, bytes([c]))
            if frames and st['mode']:
                frames.write('%.4f %s %d junk %02x\n' % (time.time(), frm, st['rate'], c))
            if frm == 'x16':
                if c == 13:
                    ln = st['line'].upper()
                    st['line'] = b''
                    i = ln.find(b'AT')
                    if i >= 0:
                        if ln[i:].startswith(b'AT+VFILE='):
                            st['rate'] = int(ln[i + 9:].split(b',')[0] or b'0')
                            st['mode'] = True
                            st['mute'] = False
                            lg('the mode at %d' % st['rate'])
                        elif st['mode'] or st['mute']:
                            st['mode'] = False
                            st['mute'] = False
                            lg('the mode over (%r): damaged x16 %d card %d, dropped %d' %
                               (ln[i:], damaged['x16'], damaged['card'], dropped[0]))
                elif c != 10:
                    st['line'] = (st['line'] + bytes([c]))[-64:]

    while True:
        r, _, _ = select.select([x16, card], [], [], 0.05)
        for s in r:
            d = s.recv(65536)
            if not d:
                lg('closed')
                return 0
            feed('x16' if s is x16 else 'card', d)
        for frm, p in pend.items():          # (a frame cut short: as it came)
            if p[0] and time.time() - p[1] > 0.3:
                if frames:
                    frames.write('%.4f %s %d cut %s\n' % (time.time(), frm, st['rate'], bytes(p[0]).hex()))
                deliver(frm, p[0])
                p[0] = bytearray()


if __name__ == '__main__':
    sys.exit(main())
