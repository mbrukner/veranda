#!/usr/bin/env python3
"""Gate share (DECISIONS V1062): every frame of a session between Veranda
File Share (the X16, in the emulator) and the firmware's real core (host/
vfile card), as tests/share_proxy.py --frames logged them, checked against
the protocol as the firmware's Python model of the X16 (host/vfilex16.py)
and FILES.md give it:

    share_frames.py <vfilex16.py's folder> <frames log> [<pin>]

  - each frame, re-made by vfilex16.frame(type, seq, payload), byte for
    byte the same (layout, length, CRC-32)
  - the X16's frames and the card's answers alternate; an answer carries
    the seq of the frame it answers; the X16's seq goes up by one, or a
    frame is sent again byte for byte (the same seq and type)
  - the payloads: H (version 1, payload max, the PIN), P and B empty, S 9
    bytes, G 3, W 1, R 3 or more; a listing's D frames hold whole records
    [length, blocks (2), text] and nothing else; h, k, n, q (an id, a kind
    of lgpsmrn, a path ending in 0), d (id, D data | W | E crc size), x
  - each answer one the X16's frame may get (H: h; P: k n q; S, D, W: k x;
    G: d x; R: k; B: b)
  - no bytes outside frames between the hello and the goodbye
Prints a summary line; exits 1 on the first few problems (each said).

MIT licence (see LICENSE)."""
import importlib.util
import os
import struct
import sys

ANS = {'H': 'h', 'P': 'knq', 'S': 'kx', 'D': 'kx', 'W': 'kx', 'G': 'dx', 'R': 'k', 'B': 'b'}


def main():
    spec = importlib.util.spec_from_file_location('vfilex16', os.path.join(sys.argv[1], 'vfilex16.py'))
    model = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(model)
    pin = sys.argv[3].encode() if len(sys.argv) > 3 else b'123456'
    bad = []
    n = {'x16': 0, 'card': 0, 'again': 0, 'records': 0}
    rates = set()
    last = None             # the X16's last frame (type, seq, bytes)
    waiting = False         # an X16 frame without its answer yet
    op = None               # the operation under way: its kind
    over = True             # (no frames yet: AT+VFILE='s OK and the like are not junk)

    def err(s):
        bad.append(s)
        print('FAIL  ' + s, flush=True)

    for ln in open(sys.argv[2]):
        f = ln.split()
        if len(f) < 4:
            continue
        frm, rate = f[1], int(f[2])
        if f[3] in ('junk', 'cut'):
            if not over:
                err('%s at %d: bytes outside a frame (%s): %s' % (frm, rate, f[3], f[4][:40]))
            continue
        b = bytes.fromhex(f[3])
        rates.add(rate)
        if b[1] == ord('H'):
            over = False
        t, seq, ln_ = chr(b[1]), b[2], b[3] | b[4] << 8
        p = b[5:5 + ln_]
        if len(b) != 9 + ln_ or model.frame(t, seq, p) != b:
            err('%s %s seq %d at %d: not as vfilex16.frame makes it (%s)' % (frm, t, seq, rate, f[3][:60]))
            continue
        n[frm] += 1
        if frm == 'x16':
            if last and seq == last[1]:
                if b != last[2]:
                    err('X16 %s seq %d sent again, not the same bytes' % (t, seq))
                n['again'] += 1
            elif last and seq != (last[1] + 1) & 255:
                err('X16 %s seq %d after seq %d' % (t, seq, last[1]))
            elif waiting and t != 'H':
                pass            # (an answer lost: the X16 went on after its tries; the next frame's seq is new)
            last = (t, seq, b)
            waiting = True
            if t == 'H':
                if not (len(p) >= 4 and p[0] == 1 and p[3:] == pin):
                    err('H payload %s (version 1, payload max, PIN %s)' % (p.hex(), pin.decode()))
            elif t in 'PB' and p:
                err('%s with a payload %s' % (t, p.hex()))
            elif t == 'S' and len(p) != 9 or t == 'G' and len(p) != 3 or t == 'W' and len(p) != 1:
                err('%s payload of %d bytes' % (t, len(p)))
            elif t == 'R' and len(p) < 3:
                err('R payload of %d bytes' % len(p))
            elif t == 'D' and op == 'l':
                at = 1
                while at < len(p):
                    if at + 3 > len(p) or at + 3 + p[at] > len(p) or p[at] == 0:
                        err('a listing D seq %d: a record past its end at %d (%s)' % (seq, at, p[at:at + 20].hex()))
                        break
                    at += 3 + p[at]
                    n['records'] += 1
            elif t not in ANS:
                err('X16 frame of type %r' % t)
            if t == 'R':
                op = None
        else:
            if not last or seq != last[1]:
                err('card %s seq %d: not the seq of the X16\'s last frame (%s)' % (t, seq, last and last[1]))
            elif t not in ANS.get(last[0], ''):
                err('card %s to the X16\'s %s' % (t, last[0]))
            waiting = False
            if t == 'q':
                if len(p) < 3 or chr(p[1]) not in 'lgpsmrn' or p[-1] != 0:
                    err('q payload %s' % p.hex())
                else:
                    op = chr(p[1])
            elif t == 'h' and (len(p) < 6 or p[0] != 1):
                err('h payload %s' % p.hex())
            elif t == 'd' and not (len(p) >= 2 and chr(p[1]) in 'DWE'):
                err('d payload %s' % p[:12].hex())
            elif t == 'b':
                over = True
        if len(bad) >= 8:
            break
    print('frames: X16 %d, card %d, sent again %d, listing records %d, rates %s: %s' %
          (n['x16'], n['card'], n['again'], n['records'], ','.join(map(str, sorted(rates))),
           'as the model' if not bad else '%d problems' % len(bad)))
    return 1 if bad or not n['x16'] else 0


if __name__ == '__main__':
    sys.exit(main())
