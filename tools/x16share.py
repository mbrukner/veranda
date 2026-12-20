#!/usr/bin/env python3
"""x16share: copy files between a PC and the Commander X16's SD card over
the network, while Veranda File Share runs on the X16 (DECISIONS
V940-V959; the Wi-Fi card's firmware: Veranda Zimodem 1.2, FILES.md).

    x16share.py --host 192.168.1.23 --pin 123456 ls /DOCUMENTS
    x16share.py get /DOCUMENTS/Letter.txt [local file or folder]
    x16share.py put Letter.txt /DOCUMENTS/          (a folder: ends with /)
    x16share.py mkdir /DOCUMENTS/New
    x16share.py mv /DOCUMENTS/Old.txt New.txt       (a new name in the same folder)
    x16share.py rm /DOCUMENTS/New.txt               (a file, or an empty folder)
    x16share.py sum /DOCUMENTS/Letter.txt           (its size and CRC-32, read on the card)
    x16share.py backup <folder> [--from /]          the whole card (or a folder of it) into
                                                    <folder>: run it again to go on where it
                                                    stopped; each file checked against the card
    x16share.py push <package folder> [--to /] [--dry-run] [--no-verify]
                                                    a folder (a test package: VERANDA/,
                                                    DOCUMENTS/ ...) onto the card: only the
                                                    files that differ, each read back and checked

The address and the PIN are on the X16's screen. --host and --pin, or
X16SHARE_HOST and X16SHARE_PIN; without a PIN it asks. Names on the card
are in Veranda's character set, ISO-8859-16 (Polish, Romanian and the other
Latin letters Veranda types; DECISIONS V950): a name with other letters is
skipped and said. Nothing is deleted from the card by push or backup.

Copyright (c) 2026 Marcin Spoczynski. MIT licence (see LICENSE).
"""
import getpass
import http.client
import json
import os
import sys
import time
import urllib.parse
import zlib

STATE = '.x16share.json'        # backup: what is already here and checked
PART = '.x16part'               # backup: a file still coming


class ShareError(Exception):
    pass


def quote(p):
    return urllib.parse.quote(p, safe='/')


def card_ok(name):
    """a name the card can take (the firmware says so too; this skips early)"""
    try:
        b = name.encode('iso8859_16')
    except UnicodeEncodeError:
        return False
    return (0 < len(b) <= 63 and name not in ('.', '..') and not name.endswith((' ', '.'))
            and name[0] not in '$@# ' and not any(c in '"*,:<=>?\\|/' or ord(c) < 32 or 0x7F <= ord(c) <= 0xA0 for c in name))


def crc_file(path, upto=None):
    c, n = 0, 0
    with open(path, 'rb') as f:
        while True:
            b = f.read(65536 if upto is None else min(65536, upto - n))
            if not b:
                break
            c, n = zlib.crc32(b, c), n + len(b)
    return c, n


def human(n):
    for u in ('B', 'KB', 'MB', 'GB'):
        if n < 1024 or u == 'GB':
            return ('%d %s' % (n, u)) if u == 'B' else ('%.1f %s' % (n, u))
        n /= 1024.0


class Share:
    def __init__(self, host, port, pin, quiet=False):
        self.host, self.port, self.pin, self.quiet = host, port, pin, quiet

    def _conn(self, timeout):
        return http.client.HTTPConnection(self.host, self.port, timeout=timeout)

    def _req(self, method, path, body=None, headers=None, timeout=120, raw=False):
        h = {'X-PIN': self.pin}
        h.update(headers or {})
        for attempt in range(3):
            c = self._conn(timeout)
            try:
                c.request(method, path, body=body, headers=h)
                r = c.getresponse()
                if raw:
                    return r, c
                data = r.read()
                c.close()
                break
            except (ConnectionError, http.client.HTTPException, OSError) as e:
                c.close()
                if body is not None and not isinstance(body, (bytes, bytearray)):
                    raise ShareError('the X16 stopped answering: %s' % e)
                if attempt == 2:
                    raise ShareError('the X16 does not answer at %s:%d: %s' % (self.host, self.port, e))
                time.sleep(1 + attempt)
        try:
            j = json.loads(data.decode('utf-8'))
        except ValueError:
            j = {'ok': False, 'error': 'not an answer of Veranda File Share (HTTP %d)' % r.status}
        if r.status == 401:
            raise ShareError('wrong PIN: type the one on the X16\'s screen')
        if r.status == 429:
            raise ShareError(j.get('error', 'too many wrong PINs: wait a while'))
        if not j.get('ok'):
            msg = j.get('error', 'HTTP %d' % r.status)
            if j.get('message'):
                msg += ' (%s)' % j['message']
            if j.get('dos'):
                msg += ' [card status %d]' % j['dos']
            raise ShareError(msg)
        return j

    def info(self):
        return self._req('GET', '/api/info')

    def ls(self, path):
        return self._req('GET', '/api/ls?path=' + quote(path))

    def sum(self, path):
        j = self._req('GET', '/api/sum?path=' + quote(path), timeout=900)
        return int(j['crc'], 16), j['size']

    def mkdir(self, path):
        return self._req('POST', '/api/mkdir?path=' + quote(path))

    def rm(self, path):
        return self._req('POST', '/api/rm?path=' + quote(path))

    def mv(self, path, to):
        return self._req('POST', '/api/mv?path=%s&to=%s' % (quote(path), quote(to, )))

    def put(self, local, path, replace=True, progress=None):
        size = os.path.getsize(local)
        crc, _ = crc_file(local)

        class Body:
            def __init__(self, f):
                self.f, self.n, self.t = f, 0, 0

            def read(self, k=-1):
                b = self.f.read(min(k, 16384) if k and k > 0 else 16384)
                self.n += len(b)
                if progress and time.time() - self.t > 0.5:
                    self.t = time.time()
                    progress(self.n, size)
                return b

        with open(local, 'rb') as f:
            j = self._req('PUT', '/api/put?path=%s&crc=%08x%s' % (quote(path), crc, '' if replace else '&replace=0'),
                          body=Body(f), headers={'Content-Length': str(size)}, timeout=600)
        if int(j['crc'], 16) != crc or j['size'] != size:
            raise ShareError('the card has another copy than sent (%08x %d, sent %08x %d)' % (int(j['crc'], 16), j['size'], crc, size))
        return crc, size

    def get(self, path, local, offset=0, progress=None):
        """into local (appended from offset); the file's whole size"""
        r, c = self._req('GET', '/api/get?path=%s%s' % (quote(path), '&offset=%d' % offset if offset else ''), raw=True, timeout=600)
        try:
            if r.status != 200:
                data = r.read()
                try:
                    j = json.loads(data.decode())
                    raise ShareError(j.get('error', 'HTTP %d' % r.status) + (' (%s)' % j['message'] if j.get('message') else ''))
                except ValueError:
                    raise ShareError('HTTP %d' % r.status)
            total = int(r.getheader('X-Veranda-Size', '0'))
            want = int(r.getheader('Content-Length', '0'))
            got, t = 0, 0
            with open(local, 'ab' if offset else 'wb') as f:
                while True:
                    b = r.read(16384)
                    if not b:
                        break
                    f.write(b)
                    got += len(b)
                    if progress and time.time() - t > 0.5:
                        t = time.time()
                        progress(offset + got, total)
            if got != want:
                raise ShareError('%s: %d of %d bytes came' % (path, got, want))
            return total
        finally:
            c.close()

    def walk(self, top):
        """(folder, [entries]) for top and each folder in it, top first"""
        todo = [top]
        while todo:
            d = todo.pop(0)
            j = self.ls(d)
            yield d, j['entries']
            for e in sorted(j['entries'], key=lambda e: e['name'].lower()):
                if e['dir']:
                    todo.append(join(d, e['name']))


def join(a, b):
    return '/' + b if a == '/' else a + '/' + b


def say(*a):
    print(*a, flush=True)


def bar(label):
    t0 = time.time()

    def p(n, total):
        if not sys.stderr.isatty():
            return
        dt = max(time.time() - t0, 0.001)
        sys.stderr.write(('\r  %s: %s of %s, %.1f KB/s   ' % (label[-60:], human(n), human(total), n / 1024.0 / dt))[:108])
        sys.stderr.flush()
    return p


def done_bar():
    if sys.stderr.isatty():
        sys.stderr.write('\r' + ' ' * 110 + '\r')


#---------------------------------------------------------------- backup
def backup(sh, dest, top='/'):
    os.makedirs(dest, exist_ok=True)
    sp = os.path.join(dest, STATE)
    state = json.load(open(sp)) if os.path.exists(sp) else {}
    files = got = skipped = 0
    t0, nbytes = time.time(), 0

    def save():
        tmp = sp + '.tmp'
        json.dump(state, open(tmp, 'w'), indent=0, sort_keys=True)
        os.replace(tmp, sp)
    for d, entries in sh.walk(top):
        ld = os.path.join(dest, *[c for c in d.split('/') if c])
        os.makedirs(ld, exist_ok=True)
        for e in entries:
            if e['dir']:
                continue
            files += 1
            path = join(d, e['name'])
            local = os.path.join(ld, e['name'])
            known = state.get(path)
            if known and os.path.exists(local) and os.path.getsize(local) == known['size'] \
                    and known.get('date') == e['date'] and (not e['exact'] or e['size'] == known['size']):
                skipped += 1
                continue
            if not known and os.path.exists(local) and e['exact'] and os.path.getsize(local) == e['size']:
                crc, n = crc_file(local)            # (here from before, not in the list: checked)
                if sh.sum(path) == (crc, n):
                    state[path] = {'size': n, 'crc': '%08x' % crc, 'date': e['date']}
                    save()
                    skipped += 1
                    continue
            part = local + PART
            off = os.path.getsize(part) if os.path.exists(part) else 0
            for attempt in (1, 2):
                total = sh.get(path, part, off, progress=bar(path))
                done_bar()
                crc, n = crc_file(part)
                ccrc, csize = sh.sum(path)
                if (crc, n) == (ccrc, csize):
                    break
                say('  %s: not the same as on the card%s' % (path, ', again from its start' if attempt == 1 else ''))
                os.remove(part)
                off = 0
            else:
                raise ShareError('%s: could not be copied the same twice' % path)
            os.replace(part, local)
            state[path] = {'size': n, 'crc': '%08x' % crc, 'date': e['date']}
            save()
            got += 1
            nbytes += n - (off if attempt == 1 else 0)
            say('  %s  %s%s' % (path, human(n), ' (went on from %s)' % human(off) if off and attempt == 1 else ''))
    dt = max(time.time() - t0, 0.001)
    say('backup: %d files, %d copied (%s, %.1f KB/s), %d already here and unchanged' % (files, got, human(nbytes), nbytes / 1024.0 / dt, skipped))


#---------------------------------------------------------------- push
def push(sh, src, to='/', dry=False, verify=True):
    if not os.path.isdir(src):
        raise ShareError('%s is not a folder' % src)
    listings = {}

    def listing(d):
        if d not in listings:
            try:
                listings[d] = {e['name'].lower(): e for e in sh.ls(d)['entries']}
            except ShareError as e:
                if 'not found' not in str(e):
                    raise
                listings[d] = None
        return listings[d]

    def ensure(d):
        if d == '/' or listing(d) is not None:
            return
        parent = d.rsplit('/', 1)[0] or '/'
        ensure(parent)
        say('  new folder %s' % d)
        if not dry:
            sh.mkdir(d)
        listings[d] = {}
        if listings.get(parent) is not None:
            listings[parent][d.rsplit('/', 1)[1].lower()] = {'name': d.rsplit('/', 1)[1], 'dir': True}

    files = sent = same = skipped = 0
    t0, nbytes = time.time(), 0
    for root, dirs, names in os.walk(src):
        dirs.sort()
        rel = os.path.relpath(root, src)
        parts = [] if rel == '.' else rel.split(os.sep)
        bad = [p for p in parts if not card_ok(p)]
        if bad:
            say('  skipped %s: the card cannot take the name %r' % (root, bad[0]))
            skipped += 1
            dirs[:] = []
            continue
        d = to.rstrip('/') or '/'
        for p in parts:
            d = join(d, p)
        for n in sorted(names):
            local = os.path.join(root, n)
            if not card_ok(n):
                say('  skipped %s: the card cannot take the name' % local)
                skipped += 1
                continue
            files += 1
            path = join(d, n)
            size = os.path.getsize(local)
            lst = listing(d)
            e = lst.get(n.lower()) if lst else None
            if e and not e['dir'] and (not e.get('exact', True) or e['size'] == size):
                crc, _ = crc_file(local)
                ccrc, csize = sh.sum(path)
                if (ccrc, csize) == (crc, size):
                    same += 1
                    continue
            if e and e['dir']:
                raise ShareError('%s is a folder on the card' % path)
            say('  %s  %s' % (path, human(size)))
            if dry:
                continue
            ensure(d)
            crc, _ = sh.put(local, path, progress=bar(path))
            done_bar()
            if verify:
                ccrc, csize = sh.sum(path)
                if (ccrc, csize) != (crc, size):
                    raise ShareError('%s: the card\'s copy does not read back the same (%08x %d)' % (path, ccrc, csize))
            sent += 1
            nbytes += size
            if listings.get(d) is not None:
                listings[d][n.lower()] = {'name': n, 'dir': False, 'size': size, 'exact': True}
    dt = max(time.time() - t0, 0.001)
    say('push: %d files, %d %s (%s, %.1f KB/s%s), %d already the same%s' % (
        files, sent, 'would be copied' if dry else 'copied', human(nbytes), nbytes / 1024.0 / dt,
        ', each read back' if verify and not dry else '', same, ', %d skipped' % skipped if skipped else ''))


#---------------------------------------------------------------- the commands
def main(argv):
    host = os.environ.get('X16SHARE_HOST', '')
    port = int(os.environ.get('X16SHARE_PORT', '80'))
    pin = os.environ.get('X16SHARE_PIN', '')
    opts, args = {}, []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a in ('--host', '--pin', '--port', '--from', '--to'):
            if i + 1 >= len(argv):
                raise SystemExit('%s needs a value' % a)
            opts[a] = argv[i + 1]
            i += 2
            continue
        if a in ('--dry-run', '--no-verify', '-h', '--help'):
            opts[a] = True
        else:
            args.append(a)
        i += 1
    if '-h' in opts or '--help' in opts or not args:
        print(__doc__)
        return 0
    host = opts.get('--host', host)
    if host.startswith('http://'):
        host = host[7:].rstrip('/')
    if ':' in host:
        host, port = host.split(':', 1)[0], int(host.split(':', 1)[1])
    port = int(opts.get('--port', port))
    pin = opts.get('--pin', pin)
    if not host:
        raise SystemExit('the X16\'s address: --host (it is on the X16\'s screen)')
    if not pin:
        pin = getpass.getpass('PIN shown on the X16: ').strip()
    sh = Share(host, port, pin)
    cmd = args[0]
    try:
        if cmd == 'info':
            j = sh.info()
            say('%s, %d baud, frames of %d bytes' % (j['firmware'], j['baud'], j['maxpay']))
        elif cmd == 'ls':
            path = args[1] if len(args) > 1 else '/'
            j = sh.ls(path)
            for e in sorted(j['entries'], key=lambda e: (not e['dir'], e['name'].lower())):
                say('%-40s %12s  %s' % (e['name'] + ('/' if e['dir'] else ''), '' if e['dir'] else ('' if e['exact'] else '~') + str(e['size']), e['date']))
            if j.get('free'):
                say(j['free'])
        elif cmd == 'get':
            path = args[1]
            local = args[2] if len(args) > 2 else os.path.basename(path)
            if os.path.isdir(local):
                local = os.path.join(local, path.rsplit('/', 1)[1])
            t0 = time.time()
            n = sh.get(path, local, progress=bar(path))
            done_bar()
            crc, size = crc_file(local)
            ccrc, csize = sh.sum(path)
            if (crc, size) != (ccrc, csize):
                raise ShareError('%s: the copy is not the same as on the card' % path)
            say('%s -> %s: %s, %.1f KB/s, checked' % (path, local, human(n), n / 1024.0 / max(time.time() - t0, 0.001)))
        elif cmd == 'put':
            local, path = args[1], args[2] if len(args) > 2 else '/'
            if path.endswith('/'):
                path = path + os.path.basename(local)
            t0 = time.time()
            crc, size = sh.put(local, path, progress=bar(path))
            done_bar()
            say('%s -> %s: %s, %.1f KB/s, CRC %08x' % (local, path, human(size), size / 1024.0 / max(time.time() - t0, 0.001), crc))
        elif cmd == 'mkdir':
            sh.mkdir(args[1])
        elif cmd == 'rm':
            sh.rm(args[1])
        elif cmd == 'mv':
            sh.mv(args[1], args[2])
        elif cmd == 'sum':
            c, n = sh.sum(args[1])
            say('%08x %d %s' % (c, n, args[1]))
        elif cmd == 'backup':
            backup(sh, args[1], opts.get('--from', '/'))
        elif cmd == 'push':
            push(sh, args[1], opts.get('--to', '/'), '--dry-run' in opts, '--no-verify' not in opts)
        else:
            raise SystemExit('x16share: %s? (ls, get, put, mkdir, mv, rm, sum, backup, push, info)' % cmd)
    except ShareError as e:
        done_bar()
        print('x16share: %s' % e, file=sys.stderr)
        return 1
    except IndexError:
        raise SystemExit('x16share: %s needs more (x16share.py --help)' % cmd)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
