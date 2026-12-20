#!/usr/bin/env python3
"""gate radio (DECISIONS V430-V439): Veranda Radio's sessions read back.

  check_radio.py sizes <rel> <test>               the builds' room
  check_radio.py main|nofw|nocard <dir> <vchip> <server.log>
  check_radio.py inet|inet8 <dir> <veranda-zimodem's host> <server.log>   (V960; V1090: 16 and 8 kHz)
  check_radio.py hq|hqdown <dir> <veranda-zimodem's host>          (V1096)
  check_radio.py find <dir>                                       (V1086)

<dir>/log.txt the console ("RD ..." lines), <dir>/chip.log the emulator's
-chiplog (every YM2151 and PSG write: "<frame> Y|P <reg> <value>"),
<vchip>/<song>.ref the reference replies (veranda-zimodem's host/vchip
convert, 5952,1,0), its vchipmodel.py to read them (VCHIP_SRC).
A mark: PSG register $34 written with the session's step (tests/radio_play.c).
MIT licence (see LICENSE)."""
import os, re, sys

FRAME = 134409          # cycles in a frame at 8 MHz (59.52 Hz)
fails = []


def bad(m):
    fails.append(m)
    print('FAIL  ' + m)


def good(m):
    print('ok    ' + m)


def sizes(rel, test):
    def seg(d):
        m = open(os.path.join(d, 'radio.map')).read()
        return {g[0]: (int(g[1], 16), int(g[2], 16)) for g in
                re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}', m, re.M)}
    out = []
    for name, d, stack in (('release', rel, 0x600), ('test', test, 0x5A0)):
        s = seg(d)
        end = max(s[k][1] for k in ('CODE', 'RODATA', 'DATA', 'BSS') if k in s)
        free = 0x8800 - stack - end - 1
        ov = {}
        for n in range(1, 9):
            e = [s[k][1] for k in s if k in ('OVERLAY%d' % n, 'OVL%dBSS' % n, 'OVL%dDATA' % n)]
            if e:
                ov[n] = max(e) - 0x9FFF
        out.append('%s: main RAM $0801-$%04X (%d free below the C stack of %d), overlays %s'
                   % (name, end, free, stack, ', '.join('%d: %d' % kv for kv in sorted(ov.items()))))
        if free < 0 or any(v > 8192 for v in ov.values()):
            bad(name + ': out of room')
        if ov.get(4, 0) > 0xA00:            # (V960) pcm.s's decoder below the ring's first page ($AA00)
            bad(name + ': the PCM decoder (overlay 4) runs into the ring')
    cvt = os.path.getsize(os.path.join(rel, 'Radio.cvt'))
    good('the sizes: Radio.cvt %d bytes; %s' % (cvt, '; '.join(out)))


def u8(v):
    """a console line's bytes above $7F: the emulator writes each as its
    Latin-1 character in UTF-8 (\\XNN in some builds)"""
    try:
        return v.encode('latin-1').decode('utf-8')
    except UnicodeError:
        return v


def console(d):
    return [l.strip() for l in open(os.path.join(d, 'log.txt'), encoding='latin-1') if l.startswith('RD')]


def chiplog(d):
    ev = []
    for l in open(os.path.join(d, 'chip.log')):
        p = l.split()
        if len(p) == 4:
            ev.append((int(p[0]), p[1], int(p[2], 16), int(p[3], 16)))
    return ev


def marks(ev):
    m = {}
    for i, e in enumerate(ev):
        if e[1] == 'P' and e[2] == 0x34 and e[3] not in m:
            m[e[3]] = i
    return m


def model():
    sys.path.insert(0, os.path.join(os.environ.get('VCHIP_SRC', os.path.expanduser('~/Projects/veranda-zimodem-vchip')), 'host'))
    import vchipmodel
    return vchipmodel


def window(ev, mk, a, b):
    return ev[mk[a] + 1:mk[b]] if a in mk and b in mk else []


def player(w):
    """the writes the stream made: after eng_reset's (its last: P 00 00),
    without the marks and the system sounds' voices 14 and 15"""
    last = None
    for i, e in enumerate(w):
        if e[1:] == ('P', 0, 0):
            last = i
    if last is not None:
        w = w[last + 1:]
    return [e for e in w if not (e[1] == 'P' and e[2] >= 0x34)]


def compare(name, w, ref, minev):
    """the X16's writes against the reference's, each at its tick (frames
    from the first write)"""
    mine = player(w)
    if not mine:
        bad('%s: no writes' % name)
        return
    f0, t0 = mine[0][0], ref[0][0]
    span = mine[-1][0] - f0
    want = [e for e in ref if e[0] - t0 <= span - 1]
    n = 0
    late = 0
    ds = [(x[0] - f0) - (r[0] - t0) for x, r in zip(mine, want)]
    base = max(set(ds), key=ds.count) if ds else 0       # (the first write may be logged a frame off)
    for x, r in zip(mine, want):
        d = (x[0] - f0) - (r[0] - t0) - base
        late += d != 0
        if (x[1], x[2], x[3]) != (r[1], r[2], r[3]) or d not in (-1, 0, 1):
            bad('%s: write %d: %s %02X %02X at frame +%d, the reference %s %02X %02X at tick +%d'
                % (name, n, x[1], x[2], x[3], x[0] - f0, r[1], r[2], r[3], r[0] - t0))
            return
        n += 1
    if n < len(want) or n < minev:
        bad('%s: %d writes matched of %d' % (name, n, len(want)))
        return
    good('%s: %d writes (%d YM2151, %d PSG) over %d frames, in the reference\'s order, each at its tick '
         'within a frame (%d logged in the next or previous frame: a tick across the log\'s frame boundary)'
         % (name, n, sum(1 for e in want if e[1] == 'Y'), sum(1 for e in want if e[1] == 'P'), span, late))


def keyons(w):
    return [e for e in w if e[1] == 'Y' and e[2] == 8 and e[3] & 0x78]


def val(log, key):
    v = [l[len(key):].strip() for l in log if l.startswith(key)]
    return v


def session(kind, d, vdir, slog):
    log = console(d)
    ev = chiplog(d)
    mk = marks(ev)
    srv = open(slog).read().splitlines() if slog and os.path.exists(slog) else []
    if kind == 'main':
        vm = model()
        fwv = val(log, 'RD T FW ')
        if not fwv or not fwv[0].startswith('VCHIP 1.0'):
            bad('the firmware not found: %s' % fwv)
        else:
            good('the firmware found: "%s"' % fwv[0])
        und = val(log, 'RD T UNDER ')
        gap = val(log, 'RD T GAP ')
        if not und or und[0] != '0':
            bad('underruns in the first song: %s' % und[:1])
        g = int(gap[0]) if gap else 0
        if g > 1.03 * FRAME:
            bad('a tick %.3f frames after the one before' % (g / FRAME))
        good('ym4m.vgz 65 s with the window drawn again every 40 frames: underruns %s, the longest gap '
             'between ticks %.3f frames' % (und[:1], g / FRAME))
        for song, a, b in (('ym4m.vgz', 1, 2), ('sn.vgm', 2, 3)):
            ref = vm.parse(open(os.path.join(vdir, song + '.ref'), 'rb').read())
            compare(song, window(ev, mk, a, b), ref['events'], 50)
        tr = val(log, 'RD T TRACK ')
        trs = val(log, 'RD T TRACKS ')
        if tr[2:5] != ['1', '2', '3'] or trs[2:5] != ['3', '3', '3']:
            bad('the pack\'s tracks: %s of %s' % (tr, trs))
        else:
            good('the pack: tracks 1, 2, 3 of 3 by Next')
        zr = [l for l in srv if 'pack.zip' in l]
        if not zr or len(zr) > 9 or any('range=-' in l for l in zr):
            bad('the pack\'s requests: %s' % zr)
        else:
            good('the pack fetched by parts, %d requests for 3 tracks, each with a Range' % len(zr))
        ua = set(re.findall(r'ua=(.*?) ->', '\n'.join(srv)))
        if not any('chip music by the modem' in u for u in ua) or not any(u.startswith('VerandaRadio/1.1 (Commander X16)') for u in ua):
            bad('the User-Agents: %s' % ua)
        mid = [l for l in srv if 'tune.mid' in l]
        if len(mid) != 1:
            bad('tune.mid fetched %d times' % len(mid))
        p = window(ev, mk, 7, 8)
        loud = keyons(p) + [e for e in p if e[1] == 'P' and e[2] < 0x34 and e[2] % 4 == 2 and e[3] & 0x3F]
        if loud:
            bad('sound while paused: %s' % loud[:6])
        r = window(ev, mk, 8, 9)
        if not any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in r) and not keyons(r):
            bad('nothing after resuming')
        s = window(ev, mk, 9, 10)
        if keyons(s) or any(e[1] == 'P' and e[2] < 0x34 and e[2] % 4 == 2 and e[3] & 0x3F for e in s):
            bad('sound after Stop')
        good('pause (no key-on, the PSG silent), resume, stop (silent)')
        for nm, a, b in (('MIDI from the web', 10, 11), ('the card\'s ZSM', 11, 12), ('the card\'s MIDI', 12, 13)):
            w = window(ev, mk, a, b)
            if not (keyons(w) or any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in w)):
                bad(nm + ': silent')
            else:
                good('%s: %d key-ons' % (nm, len(keyons(w))))
        t = val(log, 'RD T TITLE ')
        good('tags: %s; composers %s' % (t[:2], val(log, 'RD T COMPOSER ')[:1]))
        # (V503) Gate Sans from /VERANDA/FONTS, and the tune's composer
        # ("\u0141ucja Pi\u00f3ro" in its GD3 tags) as Veranda's set's bytes
        want = '\u0141ucja Pi\u00f3ro'.encode('iso8859_16').decode('latin-1')
        if 'RD FONT GATE SANS' not in open(os.path.join(d, 'log.txt'), encoding='latin-1').read():   # (the ROM's bytes before it)
            bad('Gate Sans not loaded (RD FONT GATE SANS)')
        elif not any(want in u8(re.sub(r'\\X([0-9A-F]{2})', lambda m: chr(int(m.group(1), 16)), v))
                     for v in val(log, 'RD T COMPOSER ')):
            bad('the composer tag with Polish letters: %s' % [ascii(v) for v in val(log, 'RD T COMPOSER ')[:2]])
        else:
            good('(V503) the tags in Gate Sans 12; the composer %s as the set\'s bytes' % ascii(want))
    elif kind == 'nofw':
        if not any(l.startswith('RD BOX FIRMWARE') for l in log):
            bad('no box without the firmware')
        elif not os.path.exists(os.path.join(d, 'box.gif')) or not any(l.startswith('RD BOX CLOSED') for l in log):
            bad('the box: no picture, or not closed by Return')
        else:
            good('stock Zimodem: the box "Veranda Radio needs the optional Veranda Zimodem firmware"; %s'
                 % val(log, 'RD T MSG ')[:1])
        for nm, a, b in (('MIDI with stock Zimodem', 2, 3), ('a ZSM fetched by the X16', 3, 4)):
            w = window(ev, mk, a, b)
            if not (keyons(w) or any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in w)):
                bad(nm + ': silent')
            else:
                good('%s: %d key-ons' % (nm, len(keyons(w))))
        if any('VCHIP' in l and 'CONNECT' in l for l in open(os.path.join(d, 'modem.log'), errors='replace')):
            bad('stock Zimodem connected an AT+VCHIP')
    else:
        w = window(ev, mk, 1, 2)
        if not keyons(w):
            bad('the card\'s songs: silent')
        m = val(log, 'RD T MSG ')
        if not m or 'No Wi-Fi card' not in m[0]:
            bad('the web without a card: %s' % m)
        else:
            good('no card: the card\'s ZSM plays (%d key-ons); the web: "%s"' % (len(keyons(w)), m[0]))
    return not fails


def wav_mono(p):
    import wave
    from array import array
    w = wave.open(p, 'rb')
    ch, sw, fs, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    if sw != 2:
        raise ValueError('a %d-byte WAV' % sw)
    a = array('h', w.readframes(n))
    if sys.byteorder == 'big':
        a.byteswap()
    return list(a[::ch]), fs


def inet(d, hdir, slog, khz):
    """(V960) the internet radio session: what the log says, the requests,
    and the emulator's WAV against what the firmware sent; khz 16 over the
    fast link (V1090), 8 in vrnet's packets"""
    import math
    log = console(d)
    ev = chiplog(d)
    mk = marks(ev)
    srv = open(slog).read().splitlines() if slog and os.path.exists(slog) else []
    sys.path.insert(0, hdir)
    import vmp3model as M
    hdrs = val(log, 'RD VMP3 HEADER ')
    if not hdrs or hdrs[0] != 'Internet radio, MP3 128 kbps':
        bad('the station\'s header: %s' % hdrs[:1])
    else:
        good('the station: "%s"; %s' % (hdrs[0], val(log, 'RD T CHIPS ')[:1]))
    if 'RD STREAM GO' not in log:
        bad('the stream never played')
    if val(log, 'RD T CHIPS ')[:1] != ['44.1 kHz stereo, played at %d kHz' % khz]:
        bad('the quality shown: %s' % val(log, 'RD T CHIPS ')[:1])
    mlog = open(os.path.join(d, 'modem.log')).read().splitlines()
    junk = [l for l in mlog if l.startswith('JUNK')]
    if junk:
        bad('the modem was sent what is no command: %s' % junk[:3])
    if khz == 16:
        over = [l for l in mlog if ' OVER ' in l]
        if len(over) < 4 or any('goodbye' not in l for l in over):
            bad('the fast link\'s sessions not ended by a goodbye: %s' % over)
        else:
            good('%d fast link sessions, each ended by a goodbye; the first: %s' % (len(over), over[0]))
        cfg = open(os.path.join(d, 'VERANDA', '.SYSTEM', 'RADIO.CFG'), 'rb').read()
        rates = sorted(set(l.split()[2] for l in mlog if ' HELLO ' in l))
        if rates != ['460800'] or cfg != b'RE\1\0*\1':
            bad('RADIO.CFG said 230,400 and three stations played well: %s used, now %r' % (rates, cfg))
        else:
            good('RADIO.CFG: 230,400 played three stations well, so 460,800 tried again, and kept')
    elif any(l.startswith('LINK') for l in mlog):
        bad('the fast link used with the older firmware')
    dry = val(log, 'RD T PCM DRY ')
    emp = val(log, 'RD T PCM EMPTY ')
    if not emp or emp[0] != '0':
        bad('(V1104) VERA\'s FIFO found empty while it played, in the first 65 s: %s' % emp[:1])
    else:
        good('(V1104) VERA\'s FIFO never empty while it played in the first 65 s')
    if not dry or dry[0] != '0':
        bad('the ring ran dry in the first 65 s: %s' % dry[:1])
    else:
        good('65 s with the window drawn again every 300 frames: the ring never dry (lowest %s of its %s blocks, %s at the end)'
             % (val(log, 'RD T RING LOWEST ')[0], val(log, 'RD T RING PAGES ')[0], val(log, 'RD T PCM BUF ')[0]))
    titles = [u8(re.sub(r'\\X([0-9A-F]{2})', lambda m: chr(int(m.group(1), 16)), v)) for v in val(log, 'RD TITLE ')]
    want = 'Ola Pióro - Łódź o świcie (żółć i jaźń)'.encode('iso8859_16').decode('latin-1')
    if len(set(titles)) < 3:
        bad('the titles (ICY StreamTitle): %s' % [ascii(t) for t in titles[:4]])
    elif want not in titles:
        bad('the Polish title as the set\'s bytes: %s' % [ascii(t) for t in titles[:4]])
    else:
        good('%d titles shown (%d different), the Polish one as Veranda\'s set\'s bytes: %s'
             % (len(titles), len(set(titles)), ascii(want)))
    if len(hdrs) < 2 or hdrs[1] != 'Internet radio, MP3 64 kbps':
        bad('the playlist\'s station: %s' % hdrs[1:2])
    elif not any('/tune64m.pls' in l for l in srv) or not any('/tune64m.mp3' in l for l in srv):
        bad('the playlist and its stream not asked for: %s' % srv[:6])
    else:
        good('the PLS station: its playlist, then its stream (MP3 64 kbps, 22.05 kHz mono)')
    again = sum(1 for l in log if l.startswith('RD VMP3 AGAIN'))
    drops = sum(1 for l in srv if '/drop/' in l and l.startswith('GET'))
    if not again or drops < 2:
        bad('the dropping stream not asked again: %d R records, %d requests' % (again, drops))
    else:
        good('the stream closed after 96 KB: asked again by the firmware %d times (%d requests), playing on' % (again, drops))
    msg = val(log, 'RD T MSG ')
    if not msg or msg[0] != 'An AAC station: only MP3 stations play':
        bad('AAC: %s' % msg[:1])
    else:
        good('AAC refused: "%s"' % msg[0])
    w = window(ev, mk, 7, 8)
    if not keyons(w):
        bad('the card\'s ZSM after the internet radio: silent')
    else:
        good('the card\'s ZSM on the chips after it: %d key-ons' % len(keyons(w)))
    # the line: tests/zimreal.py's packets to the X16 in the first 40 s
    pk = [(float(l.split()[0]), int(l.split()[3])) for l in open(os.path.join(d, 'zim.log')) if ' packet ' in l]
    if khz == 8 and len(pk) > 20:
        iv = sorted((b[0] - a[0]) * 1000 for a, b in zip(pk, pk[1:]))
        t0 = pk[0][0]
        got = sum(n for t, n in pk if t - t0 < 40)
        good('the line: %d packets, %.0f ms apart (median; 90%% within %.0f ms), %.0f bytes a second in the first 40 s'
             % (len(pk), iv[len(iv) // 2], iv[len(iv) * 9 // 10], got / 40.0))
    # the WAV: the first station's reply (what tests/zimreal.py sent) decoded as
    # pcm.s does (vmp3model.play16), found in the emulator's output
    reps = sorted((int(f[6 if khz == 16 else 5:-4]), f) for f in os.listdir(d)
                  if re.match(r'vmp3-%s\d+\.bin$' % ('L' if khz == 16 else ''), f))
    if not reps:
        bad('no reply kept by tests/zimreal.py')
        return not fails
    raw = open(os.path.join(d, reps[0][1]), 'rb').read()
    # (the reply as kept may end inside a record: parse what is whole)
    i, recs = 32, []
    while i < len(raw):
        t = raw[i]
        if t == M.R_AUDIO:
            if i + 257 > len(raw):
                break
            recs.append((t, raw[i + 1:i + 257]))
            i += 257
        elif t in (M.R_TITLE, M.R_NAME):
            if i + 2 > len(raw) or i + 2 + raw[i + 1] > len(raw):
                break
            i += 2 + raw[i + 1]
        else:
            i += 2
    h, _ = M.parse(raw[:32])
    r = M.play16(h, recs)
    fr = M.out_centihz(h['vrate']) / 100.0
    x, fs = wav_mono(os.path.join(d, 'inet.wav' if khz == 16 else 'inet8.wav'))
    # the emulator holds each PCM sample for fs/fr of its own (6.1): its runs
    # back to the X16's samples (0 where the FIFO was empty)
    seq = []
    j = int(fs * 2.5)                   # (past the start's chime)
    while j < len(x):
        v, k = x[j], j
        while j < len(x) and x[j] == v:
            j += 1
        seq += [v] * max(1, int(round((j - k) * fr / fs)))
    # where the stream begins: the first 24 samples equal to the decoder's
    # (the emulator's PCM path doubles a sample: x 2; above 30,000 it limits
    # it, so there only the sign and the level are checked)
    def em(v):
        return max(-32768, min(32767, 2 * v))
    nz = next((i for i, v in enumerate(r) if abs(v) >= 8), None)
    want = [em(v) for v in r[nz:nz + 24]] if nz is not None else []
    st = next((i for i in range(len(seq) - 24) if seq[i:i + 24] == want), None) if want else None
    if st is None:
        bad('the decoder\'s first samples (x 2) not found in the emulator\'s output: %s' % want[:8])
        return not fails
    # (V1104) before them (after the start's chime) silence: nothing but the
    # decoder's own first quiet samples reaches VERA while the ring fills
    noise = [v for v in seq[:st] if abs(v) > 16]
    if noise:
        bad('(V1104) sound before the station\'s first samples: %d of %d, e.g. %s' % (len(noise), st, noise[:8]))
    else:
        good('(V1104) silence until the station\'s first samples (%.2f s after the chime)' % (st / fr))
    # then sample for sample: an empty FIFO's zeros are a gap, the next sample
    # must be the decoder's next one
    p, same, diff, gaps, gapn, ing = nz, 0, 0, 0, 0, False
    for v in seq[st:]:
        if p >= len(r) or same >= int(fr * 62):
            break                       # (62 s: the pause after 65 s drops blocks on purpose)
        e = 2 * r[p]
        if v == e or (abs(e) >= 30000 and v * e > 0 and abs(v) >= 25000):
            same += 1
            p += 1
            ing = False
        elif v == 0:
            gapn += 1
            if not ing:
                gaps += 1
            ing = True
        else:
            diff += 1
            p += 1
            if diff == 1:
                print('      (the first difference: sample %d, %s against %s)' % (p - 1, seq[st + same + gapn + diff - 3:st + same + gapn + diff + 6], [em(v) for v in r[p - 3:p + 6]]))
            if diff > 2000:
                break
    secs = same / fr
    line = ('the emulator\'s output (%d Hz) against the X16\'s decoder (host/vmp3model.py) on the %d blocks the firmware sent: '
            '%d samples (%.1f s) the same (x 2, the emulator\'s PCM gain; limited above 30,000), %d different, %d gaps (%.2f s of silence)'
            % (fs, len(recs), same, secs, diff, gaps, gapn / fr))
    # (what the X16 played, as a WAV at VERA's rate beside the emulator's: the gate's own)
    import wave
    from array import array
    o = wave.open(os.path.join(d, 'x16.wav'), 'wb')
    o.setnchannels(1)
    o.setsampwidth(2)
    o.setframerate(int(round(fr)))
    o.writeframes(array('h', r).tobytes())
    o.close()
    if diff > same // 1000 or same < int(fr * 62) or gaps:
        bad(line)
    else:
        good(line)
    return not fails


def ihang(d):
    """(V1052) internet radio when things go wrong: what each station's
    request met (tests/zimreal.py --vmp3script) and what the window said"""
    log = console(d)
    mlog = open(os.path.join(d, 'modem.log')).read().splitlines()
    msgs = val(log, 'RD T MSG ')
    want = ['The modem did not answer the request',
            'Internet radio needs Veranda Zimodem 1.2 on the modem',
            'The stream stopped']
    for i, (w, what) in enumerate(zip(want, ('no answer to AT+VMP3', 'ERROR five times', 'a stream that stops'))):
        if len(msgs) <= i or msgs[i] != w:
            bad('%s: the window said %r, not %r' % (what, msgs[i] if len(msgs) > i else None, w))
        else:
            good('%s: "%s"' % (what, w))
    errs = sum(1 for l in mlog if l == 'VMP3 SCRIPT error')
    if errs != 5:
        bad('ERROR: asked %d times, not 5' % errs)
    w = val(log, 'RD T WAITED ')
    if not w or not 2700 <= int(w[0]) <= 4200:
        bad('the stopped stream: said after %s frames (45 s after its last byte expected)' % w[:1])
    else:
        good('the stopped stream said so %.1f s after it was tuned (45 s after its last byte)' % (int(w[0]) / 60.0))
    rl = val(log, 'RD VMP3 RELINK ')
    if not rl or not rl[0].startswith("The modem's reply was cut short"):
        bad('the cut stream: no relink (%s)' % rl[:1])
    elif 'RD T PLAYING AGAIN' not in log:
        bad('the cut stream: not playing again after the relink')
    elif not any(l.startswith('VMP3 CUT') for l in mlog):
        bad('the cut stream: the stand-in never cut it')
    else:
        good('the cut stream: "%s", asked again, playing on' % rl[0])
    if len(msgs) > 3 and msgs[3].endswith('asking again'):
        good('the window said "%s"' % msgs[3])
    elif len(msgs) > 3:
        bad('the relink\'s words: %r' % msgs[3])
    res = val(log, 'RD T RESENDS ')
    dmg = sum(1 for l in mlog if l.startswith('DAMAGE'))
    rs = sum(1 for l in mlog if l.startswith('RESEND'))
    if len(rl) > 1:
        bad('the damaged line relinked: %s' % rl[1:])
    elif not res or int(res[0]) == 0 or not dmg:
        bad('the damaged line: %s packets damaged, %s asked again' % (dmg, res[:1]))
    elif 'RD T MARK 6' not in log or \
            [l for l in log[:log.index('RD T MARK 6')] if l.startswith('RD T STATE ')][-1:] != ['RD T STATE 2']:
        bad('the damaged line: not playing after 30 s')
    else:
        good('the damaged line: %d packets damaged on the line, %d asked again (ATL), 30 s played, no relink, %s ring dry'
             % (dmg, rs, val(log, 'RD T PCM DRY ')[-1:]))
    # (V1070) the firmware's numbered empty answers between packets (tests/zimreal.py --realpkt,
    # the stations paced in real time: rt=): met and taken, no relink for them
    pend, between = {}, 0
    for l in open(os.path.join(d, 'zim.log'), errors='replace'):
        f = l.split()
        if len(f) >= 4 and f[1] == 'packet':
            between += pend.get(f[2], 0)
            pend[f[2]] = 0
        elif len(f) >= 3 and f[1] == 'empty' and f[2] in pend:
            pend[f[2]] += 1
    if between < 10:
        bad('empty answers between packets: only %d (the real-time stations should meet many)' % between)
    elif len(rl) > 1:
        bad('empty answers between packets: relinked %s' % rl[1:])
    else:
        good('%d empty answers between packets (numbered, as the firmware\'s own code sends them: --realpkt), '
             'no relink for them' % between)
    st = val(log, 'RD T STOPPED AFTER ')
    if not st or int(st[0]) > 30:
        bad('Esc while playing: %s' % ('ignored' if 'RD T ESC IGNORED' in log else st[:1]))
    elif 'RD T VECTOR SERIRQ' not in log or val(log, 'RD T OP ')[:1] != ['0']:
        bad('Esc: the interrupt or the operation not put back')
    else:
        stops = [l for l in mlog if l.startswith('VMP3 STOP')]
        last_c = [l for l in mlog if l.startswith('CONNECT') and 'vmp3' in l][-1:]
        cid = last_c[0].split()[1] if last_c else '?'
        if 'VMP3 STOP %s' % cid not in stops:
            bad('Esc: the modem\'s stream %s not stopped (ATH): %s' % (cid, stops))
        else:
            good('Esc while playing: stopped in %s frames, the modem\'s stream ended (ATH %s), the interrupt vrnet\'s'
                 % (st[0], cid))
    if 'RD T MARK 7' not in log:
        bad('the session did not reach its end')
    return not fails


def hq(d, down):
    """(V1096) the fast link's sessions: each step's lines ("RD T STEP
    <what><station>", tests/radio_play.c's hq_t, hqd_t), the modem's log
    and RADIO.CFG"""
    log = console(d)
    mlog = open(os.path.join(d, 'modem.log')).read().splitlines()
    if val(log, 'RD T TIMEOUT ') or val(log, 'RD T LINE ')[-1:] != ['0']:
        bad('the session did not go through: %s' % [l for l in log if l.startswith(('RD T STEP', 'RD T TIMEOUT', 'RD T MSG', 'RD T LINE'))][-4:])
        return False
    junk = [l for l in mlog if l.startswith('JUNK')]
    if junk:
        bad('the modem was sent what is no command: %s' % junk[:3])
    else:
        good('nothing but commands reached the modem outside a session')
    st = []                             # [(step, its lines)]
    for l in log:
        if l.startswith('RD T STEP '):
            st.append((int(l[10:]), []))
        elif st:
            st[-1][1].append(l)
    play = {}                           # a station's number: its H_PLAY steps' lines, in turn
    cur = None
    for k, ls in st:
        if k // 100 == 1:
            cur = k % 100
            play.setdefault(cur, []).append(ls)
        elif cur is not None:
            play[cur][-1].extend(ls)

    def v(ls, what):
        return [l[len(what):] for l in ls if l.startswith(what)]

    def fine(n, i, what, hz, dry=0, lost=0):
        ls = play[n][i]
        dr, lo, h, pg = (v(ls, 'RD T ' + x) for x in ('PCM DRY ', 'RING LOWEST ', 'PCM HZ ', 'RING PAGES '))
        rl = v(ls, 'RD HQ LOST ') + v(ls, 'RD VMP3 RELINK ')
        t = '%s: %s Hz, the ring dry %s times (lowest %s of %s blocks)%s' % (what, '/'.join(h), dr[-1:], lo[:1], pg[:1],
                                                                             '; said: %s' % rl if rl else '')
        if not h or h[-1] != str(hz) or (dry is not None and int(dr[-1]) > dry) or len(rl) != lost:
            bad(t)
        else:
            good(t)
    over = [l for l in mlog if ' OVER ' in l]
    for l in over:
        print('      ' + l)
    stats = list(zip(val(log, 'RD HQ FRAMES '), val(log, 'RD HQ RESENT '), val(log, 'RD HQ WORST ')))
    print('      the X16\'s answers, questions sent again, longest wait (frames), a session: %s' % ' '.join('/'.join(x) for x in stats))
    cfg = os.path.join(d, 'VERANDA', '.SYSTEM', 'RADIO.CFG')
    cfg = open(cfg, 'rb').read() if os.path.exists(cfg) else None
    if not down:
        fine(0, 0, '4 % of the frames lost and 4 % damaged, both ways', 16021)
        fine(1, 0, 'an answer in 80 a second late', 16021)
        m = v(play[2][0], 'RD T MSG ')
        if m != ['The stream stopped'] or any('230400' in l for l in mlog):
            bad('a station that stalls: %s' % m)
        else:
            good('a station that stalls: "%s", the rate kept' % m[0])
        fine(3, 0, 'the modem silent for 8 s while it plays', 16021, None, 1)
        fine(4, 0, 'a goodbye unheard', 16021)
        fine(5, 0, 'a stream cut without its end record', 16021, 1, 1)
        fine(0, 1, 'after the modem busy three times, and Alt+Tab, a box, a pause', 16021, None)
        a = v(play[0][1], 'RD T PCM BUF ')
        if len(a) < 4:
            bad('Alt+Tab, a box, a pause: not playing after each')
        if [l for l in mlog if 'by itself' in l and 'OVER' in l] == []:
            bad('no session ended by itself (the goodbye unheard)')
        c = [x for x in val(log, 'RD T CPU ') if x.isdigit()]
        e = val(log, 'RD T CPU DECODER ')
        if not c or not e or int(c[0]) > 70 or int(e[0]) > 40:
            bad('the CPU\'s share while a station plays: %s, the interrupt\'s alone %s' % (c, e))
        else:
            good('the CPU\'s share while a station plays at 16 kHz: %s %% (the interrupt\'s alone, nothing fetched: %s %%)' % (c[0], e[0]))
        if cfg not in (None, b'RE\1\0*\1'):
            bad('RADIO.CFG: %r' % cfg)
    else:
        fine(0, 0, 'a line that holds no more than 230,400 baud', 16021, 0, 1)
        fine(1, 0, 'the modem gone mid-play, back 8 s later', 16021, None, 1)
        fine(2, 0, 'every answer a second late', 8010, None, 1)
        fine(3, 0, 'the next station by vrnet at once', 8010)
        rates = [l.split()[2] for l in mlog if ' HELLO ' in l]
        if sorted(set(rates)) != ['230400'] or len(rates) != 4 or cfg != b'RE\3\1*\1':
            bad('the rates %s, RADIO.CFG %r' % (rates, cfg))
        else:
            good('the sessions at 230,400 after the first; RADIO.CFG: 8 kHz, one station played well with it')
    s = val(log, 'RD T STOPPED AFTER ')
    if not s or int(s[0]) > 30:
        bad('Esc: %s' % s)
    else:
        good('Esc: stopped in %s frames, the line vrnet\'s again' % s[0])
    return not fails


def find(d):
    """(V1086) Find stations: the window's words, the rows, the directory's
    log (tests/radio_dir.py) and the user's STATIONS.TXT, byte for byte"""
    from urllib.parse import urlsplit, parse_qs
    log = console(d)
    asks = [l.split(' ', 2) for l in open(os.path.join(d, 'dir.log')).read().splitlines()]
    qs = [{k: v[0] for k, v in parse_qs(urlsplit(a[1]).query).items()} for a in asks]
    text = lambda v: u8(re.sub(r'\\X([0-9A-F]{2})', lambda m: chr(int(m.group(1), 16)), v))

    def want(what, got, exp):
        if got != exp:
            bad('%s: %s, not %s' % (what, ascii(got), ascii(exp)))
        else:
            good('%s: %s' % (what, ascii(exp)))
    if not asks:
        bad('the directory was never asked')
        return False
    if any(q.get('codec') != 'MP3' or q.get('hidebroken') != 'true' or q.get('limit') != '25' or q.get('order') != 'votes'
           or q.get('reverse') != 'true' for q in qs):
        bad('a request without codec=MP3, hidebroken, the limit or the order: %s' % [a[1] for a in asks])
    elif {a[2] for a in asks} != {'ua=VerandaRadio/1.1'}:
        bad('the User-Agent: %s' % {a[2] for a in asks})
    else:
        good('%d requests, each for MP3 stations that work, 25 at a time; User-Agent VerandaRadio/1.1' % len(asks))
    seq = [(a[0].split('.')[0], q.get('name', ''), q.get('offset')) for a, q in zip(asks, qs)]
    # (a server that worked is asked first the next time: after "busy" it is all, after "silent" either)
    want('the requests', seq[:9], [('de1', '', '0'), ('de1', '', '25'), ('de1', 'nothing', '0'), ('de1', 'cut', '0'),
                                   ('de1', 'cut', '3'), ('de1', 'busy', '0'), ('all', 'busy', '0'), ('all', 'edge', '0'),
                                   ('all', 'stall', '0')])
    sil = [s for s in seq if s[1] == 'silent']
    if {s[0] for s in sil[:2]} != {'de1', 'all'} or len(sil) != 3:
        bad('the silent directory: %s' % sil)
    else:
        good('the silent directory: each server asked once, then once more for the search Esc ended')
    rows = {}
    for i, l in enumerate(log):
        if l.startswith('RD T ROW '):
            n, _, r = l[9:].partition(' ')
            rows.setdefault(int(n), (text(r), log[i + 1][len('RD T URL '):]))
    l1 = 'Radio (Łódź), "Ola" żółć'.encode('iso8859_16').decode('latin-1')
    for n, r in ((0, 'Gate Radio One|Poland|128'), (1, l1 + '|Poland|64'), (2, 'radio.example.net|Russian Federation|192'),
                 (3, 'Long, but it led somewhere|United States|320'),
                 (4, 'The station with the longest name of th|United Kingdom|0'), (5, 'Station number 8|Germany|128'),
                 (34, 'Station number 37|France|192')):
        want('row %d' % n, rows.get(n, ('',))[0], r)
    if rows.get(3, ('', ''))[1] != 'http://short.example.org/a.mp3':
        bad('an address too long: the one it led to not taken: %s' % rows.get(3, ('', ''))[1])
    said = [text(v) for v in val(log, 'RD T SAID ')]
    want('the window said', said, [
        '23 stations (2 left out: not playable). More: the next.',
        '35 stations. That is all of them.',
        'There are no more stations to get.',
        'No stations found. Try fewer or shorter words.',
        '3 stations. The answer was cut short: More asks for the rest.',
        '6 stations. That is all of them.',
        '23 stations (2 left out: not playable). More: the next.',
        '3 stations. The answer was cut short: More asks for the rest.',
        '2 stations. The answer was cut short: More asks for the rest.',
        'The station directory does not answer. Try again later.',
        'Search stopped. 0 stations',
        '23 stations (2 left out: not playable). More: the next.',
        'Added to your stations: Gate Radio One',
        'This station is in your list already.',
        'Added to your stations: ' + l1,
        '35 stations. That is all of them.',
        'Removed from your stations.'])
    want('typed', val(log, 'RD T TYPED '), ['nothing'])
    took = [int(v) for v in val(log, 'RD T TOOK ')]
    if not took or max(took) > 3600:
        bad('a search took %s frames' % took)
    else:
        good('the longest wait (two silent servers) %.0f s, the first page %.1f s' % (max(took) / 60.0, took[0] / 60.0))
    esc = val(log, 'RD T ESC AFTER ')
    if val(log, 'RD T ASKING ') != ['3'] or not esc or int(esc[0]) > 30 or val(log, 'RD T OP ') != ['0']:
        bad('Esc while asking: %s' % esc)
    else:
        good('Esc while the directory is asked: stopped in %s frames' % esc[0])
    want('the list\'s stations (2 at first, one added, another, one removed)', val(log, 'RD T LIST '), ['3', '4', '3'])
    st = val(log, 'RD T STATE ')
    want('the search stopped the music (0), the radio\'s window did not (2)', st[:2], ['0', '2'])
    want('the radio\'s window back, the sound on', val(log, 'RD T WINDOW ') + val(log, 'RD T PLAYS '), ['1', '1'])
    now = [text(v) for v in val(log, 'RD T NOW ')]
    if len(now) != 2 or not now[0] or now[1] != 'Veranda Test Radio':
        bad('now playing: %s' % now)
    else:
        good('played from the results ("%s"), later from the list' % ascii(now[0])[1:-1])
    # the files: the list it came with untouched, the user's the same and the second station's two lines
    ship = open(os.path.join(d, 'VERANDA', 'STATIONS.TXT'), 'rb').read()
    docs = os.path.join(d, 'DOCUMENTS')
    mine = open(os.path.join(docs, 'STATIONS.TXT'), 'rb').read() if os.path.exists(os.path.join(docs, 'STATIONS.TXT')) else b''
    base = rows.get(1, ('', ''))[1].encode()
    if mine != ship + b'\n\n[' + l1.encode('latin-1') + b']\nradio ' + base + b'\n':
        bad('/DOCUMENTS/STATIONS.TXT: %r' % mine)
    elif sorted(os.listdir(docs)) != ['STATIONS.TXT']:
        bad('left in /DOCUMENTS: %s' % os.listdir(docs))
    else:
        good('/DOCUMENTS/STATIONS.TXT: the list Radio comes with and the station added after the one removed, '
             'byte for byte; no temporary file left')
    return not fails


def cpu(d):
    """(V1100) gate radio's hqcpu: the CPU's share while a station plays on a
    clean line, and where the radio's passes spend it (tests/radio_play.c's
    H_CPU: the emulator's cycle counter over 90 frames; hqlink.s's wait for
    an answer's first byte and its bytes with the interrupts off, lk_send;
    the passes whole, so their rest is inet.c's and hq.c's C, the copies, and
    the interrupts that came during it)"""
    log = console(d)
    c = [int(x) for x in val(log, 'RD T CPU ') if x.isdigit()]
    e = [int(x) for x in val(log, 'RD T CPU DECODER ') if x.isdigit()]
    k = {n: [int(x) for x in val(log, 'RD T TM %s ' % n[0])] for n in ('CYCLES', 'POLL', 'WAIT', 'RX', 'FRAMES')}
    if not c or not e or not k['CYCLES']:
        bad('no measure: %s' % [l for l in log if l.startswith(('RD T STEP', 'RD T TIMEOUT', 'RD T CPU'))][-6:])
        return False
    print('      played: %s %s; said: %s; dry %s, FIFO empty %s' % (val(log, 'RD T PCM HZ ')[-1:], val(log, 'RD T CHIPS ')[-1:],
          val(log, 'RD HQ LOST ') + val(log, 'RD HQ RATE ') + val(log, 'RD VMP3 RATE '), val(log, 'RD T PCM DRY ')[-1:],
          val(log, 'RD T PCM EMPTY ')[-1:]))
    for i, w in enumerate(k['CYCLES']):
        pc = lambda n: 100.0 * k[n][i] / w
        rest = pc('POLL') - pc('WAIT') - pc('RX')
        fps = k['FRAMES'][i] * 8e6 / w
        good('the CPU\'s share %d %% (the interrupt alone %d %%); the radio\'s passes %.1f %%: waiting for answers %.1f, '
             'their bytes %.1f, the rest %.1f (sending, the C, the copies, interrupts within); %.1f answers a second, '
             '%d cycles' % (c[i], e[0], pc('POLL'), pc('WAIT'), pc('RX'), rest, fps, w))
    return not fails


if __name__ == '__main__':
    if sys.argv[1] == 'sizes':
        sizes(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == 'find':
        find(sys.argv[2])
    elif sys.argv[1] == 'ihang':
        ihang(sys.argv[2])
    elif sys.argv[1] == 'cpu':
        cpu(sys.argv[2])
    elif sys.argv[1] in ('hq', 'hqdown'):
        hq(sys.argv[2], sys.argv[1] == 'hqdown')
    elif sys.argv[1] in ('inet', 'inet8'):
        inet(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else '', 8 if sys.argv[1] == 'inet8' else 16)
    else:
        session(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else '')
    sys.exit(1 if fails else 0)
