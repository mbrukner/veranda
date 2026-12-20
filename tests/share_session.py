#!/usr/bin/env python3
"""Gate share (DECISIONS V940-V959): the PC's side of a session of Veranda
File Share, against veranda-zimodem's stand-in for the Wi-Fi card
(host/vfile card: the firmware's core with a real web server) and either
the X16's program in the emulator or host/vfilex16.py (the X16's side in
Python), with tools/x16share.py and plain HTTP.

    share_session.py <session> <http port> <card folder> <work folder> [<console log>]

session: main      every operation, push, backup, the PIN, a protected folder,
                   the speed measured; then /SHARE.END put (the end)
         fallback  the X16 at 230400 after 460800 failed: a listing, the end
         flaky     (V1040) at 460800 first, whose big frames are damaged
                   (tests/share_proxy.py) or whose modem goes silent: the
                   listing retried until the X16 has fallen back to 230400,
                   then a listing, a put and a get compared, the end
         again     (V1041) the next start at the rate remembered (230400):
                   a listing, the end
         realroot  (V1060) an SD card image like a real card (share_bigroot.py):
                   ls /, ls /GAMES, ls / again, each compared with the
                   names it was made with, a GET, a PUT got back (V1062);
                   <card folder> is its names.json
The card folder is the X16's (the emulator's host folder). Exits 1 on a
failure; prints "SPEED put <KB/s> get <KB/s>".

MIT licence (see LICENSE)."""
import http.client
import json
import os
import shutil
import subprocess
import sys
import time
import zlib

here = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(here, '..', 'tools', 'x16share.py')
bad = 0


def check(name, cond, detail=''):
    global bad
    print('%s %s%s' % ('ok   ' if cond else 'FAIL ', name, (': ' + str(detail)[-600:]) if detail and not cond else ''), flush=True)
    if not cond:
        bad += 1


def tool(port, *args, pin='123456', timeout=900):
    p = subprocess.run([sys.executable, '-I', '-B', TOOL, '--host', '127.0.0.1:%d' % port, '--pin', pin] + list(args),
                       capture_output=True, text=True, timeout=timeout)
    return p.returncode, p.stdout + p.stderr


def req(port, method, path, body=None, pin='123456'):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=300)
    c.request(method, path, body=body, headers={'X-PIN': pin} if pin else {})
    r = c.getresponse()
    d = r.read()
    c.close()
    try:
        return r.status, json.loads(d.decode())
    except ValueError:
        return r.status, d


def wait_ready(port, secs=240):
    end = time.time() + secs
    while time.time() < end:
        try:
            st, j = req(port, 'GET', '/api/info')
            if st == 200:
                return j
        except OSError:
            pass
        time.sleep(0.5)
    return None


def onhost(card, rel):
    """a card's file in the host folder: Veranda's names are ISO-8859-16 bytes
    (DECISIONS V950), which CMDR-DOS (and the emulator's host folder) keep as
    the characters ISO-8859-15 gives them: "zły" is "z³y" there"""
    return os.path.join(card, rel.encode('iso8859_16').decode('iso8859_15'))


def files_same(a, b):
    return os.path.exists(a) and os.path.exists(b) and open(a, 'rb').read() == open(b, 'rb').read()


def main_session(port, card, work):
    j = wait_ready(port)
    check('the X16 is sharing (info answered)', j is not None and j.get('ok'), j)
    if not j:
        return
    print('      (%s, %d baud, frames of %d bytes)' % (j['firmware'], j['baud'], j['maxpay']))
    check('at 460800 baud, frames of 512 (the program, V1042) or 1024 (host/vfilex16.py)', j['baud'] == 460800 and j['maxpay'] in (512, 1024), j)
    st, j = req(port, 'GET', '/', pin=None)
    check('the page', st == 200 and b'Veranda File Share' in j, st)
    st, j = req(port, 'GET', '/api/ls?path=/')
    names = [e['name'] for e in j.get('entries', [])] if isinstance(j, dict) else []
    check('ls /: the card\'s folders', st == 200 and 'VERANDA' in names and 'DOCUMENTS' in names, j)
    # a test package pushed: folders made, names with spaces and an accent
    pkg = os.path.join(work, 'pkg')
    shutil.rmtree(pkg, ignore_errors=True)
    os.makedirs(os.path.join(pkg, 'VERANDA', 'APPS', 'Tools'))
    os.makedirs(os.path.join(pkg, 'DOCUMENTS', 'Café notes'))
    big = os.urandom(100000)
    open(os.path.join(pkg, 'VERANDA', 'BIG.BIN'), 'wb').write(big)
    open(os.path.join(pkg, 'VERANDA', 'APPS', 'Tools', 'Some Program.cvt'), 'wb').write(os.urandom(5000))
    open(os.path.join(pkg, 'DOCUMENTS', 'Café notes', 'Letter one.txt'), 'wb').write(b'Dear X16,\r\n' * 300)
    open(os.path.join(pkg, 'DOCUMENTS', 'Empty.txt'), 'wb').write(b'')
    open(os.path.join(pkg, 'DOCUMENTS', 'zły.txt'), 'wb').write(b'Polish: in Veranda\'s set')
    open(os.path.join(pkg, 'DOCUMENTS', 'Dvořák.txt'), 'wb').write(b'not for the card (no r-caron in the set)')
    t0 = time.time()
    rc, out = tool(port, 'push', pkg)
    dt = time.time() - t0
    print('      ' + out.strip().split('\n')[-1])
    check('push a package: copied and each read back', rc == 0 and 'push: 5 files, 5 copied' in out and '1 skipped' in out, out.strip().split('\n')[-1])
    for rel in ('VERANDA/BIG.BIN', 'VERANDA/APPS/Tools/Some Program.cvt', 'DOCUMENTS/Café notes/Letter one.txt', 'DOCUMENTS/Empty.txt',
                'DOCUMENTS/zły.txt'):
        check('  on the card: ' + rel, files_same(os.path.join(pkg, rel), onhost(card, rel)))
    check('  Dvořák.txt not on the card', not any('Dvo' in f for f in os.listdir(os.path.join(card, 'DOCUMENTS'))))
    check('  no ~SHARE.TMP left', not any('~SHARE.TMP' in f for _, _, fs in os.walk(card) for f in fs))
    rc, out = tool(port, 'push', pkg)
    check('push again: nothing copied (CRCs read on the card)', rc == 0 and '0 copied' in out and '5 already the same' in out, out)
    open(os.path.join(pkg, 'DOCUMENTS', 'Empty.txt'), 'wb').write(b'not empty now')
    rc, out = tool(port, 'push', pkg)
    check('push one changed file: only it copied (the old one replaced)', rc == 0 and '1 copied' in out
          and files_same(os.path.join(pkg, 'DOCUMENTS', 'Empty.txt'), os.path.join(card, 'DOCUMENTS', 'Empty.txt')), out)
    # a Polish name made on the X16 (Veranda's Save box: ISO-8859-16 bytes)
    pol = b'A note from the X16\r'
    open(onhost(card, 'DOCUMENTS/Żółw w ogródku.txt'), 'wb').write(pol)
    st, j = req(port, 'GET', '/api/ls?path=/DOCUMENTS')
    names = [e['name'] for e in j.get('entries', [])] if isinstance(j, dict) else []
    check('ls: a Polish name made on the X16 as UTF-8 (Żółw w ogródku.txt, zły.txt)', 'Żółw w ogródku.txt' in names and 'zły.txt' in names, names)
    rc, out = tool(port, 'get', '/DOCUMENTS/Żółw w ogródku.txt', os.path.join(work, 'Żółw.got'))
    check('get it', rc == 0 and open(os.path.join(work, 'Żółw.got'), 'rb').read() == pol, out)
    rc, out = tool(port, 'mv', '/DOCUMENTS/Żółw w ogródku.txt', 'Łódź ŻÓŁW ĄĘ.txt')
    check('rename it to Łódź ŻÓŁW ĄĘ.txt', rc == 0 and files_same(os.path.join(work, 'Żółw.got'), onhost(card, 'DOCUMENTS/Łódź ŻÓŁW ĄĘ.txt'))
          and not os.path.exists(onhost(card, 'DOCUMENTS/Żółw w ogródku.txt')), out)
    # the speed: a file each way
    data = os.urandom(65536)
    p = os.path.join(work, 'speed.bin')
    open(p, 'wb').write(data)
    t0 = time.time()
    rc, out = tool(port, 'put', p, '/DOCUMENTS/')
    tput = time.time() - t0
    check('put 64 KB', rc == 0 and files_same(p, os.path.join(card, 'DOCUMENTS', 'speed.bin')), out)
    t0 = time.time()
    st, j = req(port, 'GET', '/api/get?path=/DOCUMENTS/speed.bin')
    tget = time.time() - t0
    check('get 64 KB', st == 200 and j == data, st)
    print('SPEED put %.1f get %.1f' % (64 / tput, 64 / tget), flush=True)
    rc, out = tool(port, 'get', '/VERANDA/BIG.BIN', os.path.join(work, 'big.got'))
    check('x16share get (checked by the card\'s CRC)', rc == 0 and 'checked' in out and open(os.path.join(work, 'big.got'), 'rb').read() == big, out)
    st, j = req(port, 'GET', '/api/sum?path=/VERANDA/BIG.BIN')
    check('sum', st == 200 and j['size'] == 100000 and int(j['crc'], 16) == zlib.crc32(big), j)
    # backup of a part of the card, then resumed
    bk = os.path.join(work, 'backup')
    shutil.rmtree(bk, ignore_errors=True)
    rc, out = tool(port, 'backup', bk, '--from', '/DOCUMENTS')
    check('backup /DOCUMENTS (the Polish names as UTF-8 on the PC)', rc == 0
          and files_same(os.path.join(bk, 'DOCUMENTS', 'Café notes', 'Letter one.txt'),
                         os.path.join(card, 'DOCUMENTS', 'Café notes', 'Letter one.txt'))
          and files_same(os.path.join(bk, 'DOCUMENTS', 'Łódź ŻÓŁW ĄĘ.txt'), os.path.join(work, 'Żółw.got'))
          and files_same(os.path.join(bk, 'DOCUMENTS', 'zły.txt'), os.path.join(pkg, 'DOCUMENTS', 'zły.txt')), out)
    rc, out = tool(port, 'backup', bk, '--from', '/DOCUMENTS')
    check('backup again: nothing copied', rc == 0 and ' 0 copied' in out, out)
    os.remove(os.path.join(bk, 'DOCUMENTS', 'speed.bin'))
    open(os.path.join(bk, 'DOCUMENTS', 'speed.bin' + '.x16part'), 'wb').write(data[:20000])
    rc, out = tool(port, 'backup', bk, '--from', '/DOCUMENTS')
    check('backup resumed (a file half there)', rc == 0 and 'went on from' in out and files_same(p, os.path.join(bk, 'DOCUMENTS', 'speed.bin')), out)
    # folders, names, deletion
    st, j = req(port, 'POST', '/api/mkdir?path=/DOCUMENTS/New%20folder')
    check('mkdir', st == 200 and os.path.isdir(os.path.join(card, 'DOCUMENTS', 'New folder')), j)
    st, j = req(port, 'POST', '/api/mkdir?path=/DOCUMENTS/New%20folder')
    check('mkdir again: 409', st == 409, j)
    st, j = req(port, 'POST', '/api/mv?path=/DOCUMENTS/speed.bin&to=Speed%20test.bin')
    check('mv', st == 200 and os.path.exists(os.path.join(card, 'DOCUMENTS', 'Speed test.bin')), j)
    st, j = req(port, 'POST', '/api/rm?path=/DOCUMENTS/Speed%20test.bin')
    check('rm a file', st == 200 and not os.path.exists(os.path.join(card, 'DOCUMENTS', 'Speed test.bin')), j)
    st, j = req(port, 'POST', '/api/rm?path=/DOCUMENTS')
    check('rm a folder not empty: refused', st == 409, j)
    st, j = req(port, 'POST', '/api/rm?path=/DOCUMENTS/New%20folder')
    check('rm an empty folder', st == 200 and not os.path.exists(os.path.join(card, 'DOCUMENTS', 'New folder')), j)
    st, j = req(port, 'GET', '/api/get?path=/DOCUMENTS/Nothing.txt')
    check('get a file not there: 404', st == 404, j)
    st, j = req(port, 'PUT', '/api/put?path=/VERANDA/.SYSTEM/TASKS/T1', b'x')
    check('a task file: refused (403), nothing written', st == 403 and not os.path.exists(os.path.join(card, 'VERANDA', '.SYSTEM', 'TASKS', 'T1')), j)
    st, j = req(port, 'PUT', '/api/put?path=/DOCUMENTS/Bad.bin&crc=00000000', b'y' * 3000)
    check('a wrong CRC: refused, no file', st == 422 and not os.path.exists(os.path.join(card, 'DOCUMENTS', 'Bad.bin')), j)
    rc, out = tool(port, 'ls', '/', pin='999999')
    check('a wrong PIN: refused', rc == 1 and 'wrong PIN' in out, out)
    # the end: the test build quits after this put
    st, j = req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')
    check('the end put', st == 200, j)


def fallback_session(port, card, work):
    j = wait_ready(port, 400)
    check('fallback: sharing', j is not None and j.get('ok'), j)
    if not j:
        return
    check('fallback: at 230400 (460800 did not work)', j['baud'] == 230400, j)
    st, j = req(port, 'GET', '/api/ls?path=/')
    check('fallback: a listing', st == 200 and j['ok'], j)
    st, j = req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')
    check('fallback: the end put', st == 200, j)


def flaky_session(port, card, work):
    j = wait_ready(port, 400)
    check('flaky: sharing', j is not None and j.get('ok'), j)
    if not j:
        return
    check('flaky: at 460800 first', j['baud'] == 460800, j)
    tries, end = 0, time.time() + 300
    while time.time() < end:
        tries += 1
        try:
            st, j = req(port, 'GET', '/api/ls?path=/')
            if st == 200 and isinstance(j, dict) and j.get('ok'):
                break
        except OSError as e:
            st, j = None, e
        time.sleep(1)
    check('flaky: a listing once fallen back (%d tries)' % tries, st == 200 and tries > 1, j)
    st, j = req(port, 'GET', '/api/info')
    check('flaky: at 230400 now', st == 200 and j['baud'] == 230400, j)
    data = bytes((i * 7 + (i >> 8)) & 255 for i in range(40000))
    st, j = req(port, 'PUT', '/api/put?path=/DOCUMENTS/flaky.bin&crc=%08x' % zlib.crc32(data), data)
    check('flaky: put 40 KB', st == 200 and open(os.path.join(card, 'DOCUMENTS', 'flaky.bin'), 'rb').read() == data, j)
    st, j = req(port, 'GET', '/api/get?path=/DOCUMENTS/flaky.bin')
    check('flaky: get it back', st == 200 and j == data, st)
    check('flaky: no ~SHARE.TMP left', not any(n.upper() == '~SHARE.TMP' for n in os.listdir(card)))
    st, j = req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')
    check('flaky: the end put', st == 200, j)


def again_session(port, card, work):
    j = wait_ready(port, 400)
    check('again: sharing', j is not None and j.get('ok'), j)
    if not j:
        return
    check('again: at 230400, the rate remembered', j['baud'] == 230400, j)
    st, j = req(port, 'GET', '/api/ls?path=/DOCUMENTS')
    check('again: a listing', st == 200 and j['ok'] and any(e['name'] == 'flaky.bin' for e in j['entries']), j)
    st, j = req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')
    check('again: the end put', st == 200, j)


def realroot_session(port, card, work):
    """(V1060) an SD card image like a real one (tests/share_bigroot.py):
    the listings through CMDR-DOS's directory code; card is names.json"""
    want = json.load(open(card))
    j = wait_ready(port, 400)
    check('realroot: sharing', j is not None and j.get('ok'), j)
    if not j:
        return
    print('      (%s, %d baud, frames of %d bytes)' % (j['firmware'], j['baud'], j['maxpay']), flush=True)
    # (V1062) as a browser did it on the hardware: the page, /api/info with
    # an old PIN (the X16 logs "Wrong PIN from"), a favicon, a connection opened
    # and left idle (a browser's spare), then the PIN and the listing with a
    # browser's headers
    import socket
    spare = socket.create_connection(('127.0.0.1', port))
    hdr = {'User-Agent': 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) '
                         'Chrome/131.0.0.0 Safari/537.36', 'Accept': '*/*', 'Accept-Encoding': 'gzip, deflate',
           'Accept-Language': 'pl-PL,pl;q=0.9,en-US;q=0.8,en;q=0.7', 'Referer': 'http://127.0.0.1:%d/' % port,
           'Connection': 'keep-alive'}

    def breq(path, pin):
        c = http.client.HTTPConnection('127.0.0.1', port, timeout=300)
        h = dict(hdr)
        if pin is not None:
            h['X-PIN'] = pin
        c.request('GET', path, headers=h)
        r = c.getresponse()
        d = r.read()
        c.close()
        return r.status, d
    st, d = breq('/', None)
    check('realroot: the page, as a browser', st == 200 and b'Veranda File Share' in d, st)
    st, d = breq('/favicon.ico', None)
    check('realroot: no favicon (404)', st == 404, st)
    st, d = breq('/api/info', '111111')
    check('realroot: /api/info with an old PIN: 401', st == 401, st)
    time.sleep(2)           # (the PIN typed: the X16's polls bring the news)
    st, d = breq('/api/info', '123456')
    check('realroot: /api/info with the PIN', st == 200, st)
    t0 = time.time()
    st, d = breq('/api/ls?path=%2F', '123456')
    j = json.loads(d.decode()) if st == 200 else {}
    check('realroot: ls / as a browser (%.1f s)' % (time.time() - t0), st == 200 and j.get('ok')
          and len(j.get('entries', [])) == len(want['/']), (st, d[-200:]))
    spare.close()
    for path in ('/', '/GAMES', '/'):
        t0 = time.time()
        st, j = req(port, 'GET', '/api/ls?path=' + path.replace(' ', '%20'))
        dt = time.time() - t0
        got = [e['name'] for e in j.get('entries', [])] if isinstance(j, dict) else []
        miss = sorted(set(want[path]) - set(got))
        extra = sorted(set(got) - set(want[path]))
        check('realroot: ls %s: %d entries, all there (%.1f s)' % (path, len(got), dt),
              st == 200 and j.get('ok') and not miss and not extra and len(got) == len(want[path]),
              'status %s ok %s missing %s extra %s' % (st, j.get('ok') if isinstance(j, dict) else j, miss, extra))
        if path == '/' and isinstance(j, dict):
            print('      (free: %s)' % j.get('free'), flush=True)
    # (V1062) a GET and a PUT on the image: a file made with it, one sent and got back
    st, j = req(port, 'GET', '/api/get?path=/robots.dat')
    check('realroot: get /robots.dat (166,000 bytes)', st == 200 and len(j) == 166000, st)
    data = bytes((i * 13 + (i >> 9)) & 255 for i in range(30000))
    st, j = req(port, 'PUT', '/api/put?path=/DOCUMENTS/rr%%20test.bin&crc=%08x' % zlib.crc32(data), data)
    check('realroot: put 30,000 bytes', st == 200 and isinstance(j, dict) and j.get('ok'), j)
    st, j = req(port, 'GET', '/api/get?path=/DOCUMENTS/rr%20test.bin')
    check('realroot: got it back the same', st == 200 and j == data, st)
    st, j = req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')
    check('realroot: the end put', st == 200, j)


def main():
    session, port, card, work = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
    os.makedirs(work, exist_ok=True)
    {'main': main_session, 'fallback': fallback_session, 'flaky': flaky_session,
     'again': again_session, 'realroot': realroot_session}[session](port, card, work)
    print('share_session %s: %s' % (session, 'ok' if not bad else '%d FAILED' % bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
