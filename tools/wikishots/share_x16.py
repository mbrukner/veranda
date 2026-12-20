#!/usr/bin/env python3
"""tools/wiki_shots.sh sharex16: a short, ordinary session of Veranda File
Share for its picture (the test build snaps its screen when the session
ends): a folder listed, a letter fetched, a picture and a song sent, then
/SHARE.END (the test build's end). Plain HTTP to the Wi-Fi card's stand-in
(host/vfile card), as a browser's page does it.

    share_x16.py <http port>

MIT licence (see LICENSE)."""
import http.client
import sys
import time
import urllib.parse
import zlib

PIN = '123456'          # (the test build's PIN)


def req(port, method, path, body=None):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=300)
    c.request(method, path, body=body, headers={'X-PIN': PIN})
    r = c.getresponse()
    d = r.read()
    c.close()
    return r.status, d


def main():
    port = int(sys.argv[1])
    end = time.time() + 240
    while time.time() < end:
        try:
            if req(port, 'GET', '/api/info')[0] == 200:
                break
        except OSError:
            pass
        time.sleep(0.5)
    else:
        sys.exit('the X16 never got ready')
    q = urllib.parse.quote
    steps = [('GET', '/api/ls?path=/DOCUMENTS', None),
             ('GET', '/api/get?path=' + q('/DOCUMENTS/Letter to Ola.txt'), None)]
    for name, size in (('/PICTURES/Garden.vpi', 9000), ('/MUSIC/Harbour walk.zsm', 12000)):
        data = bytes((i * 7) & 0xFF for i in range(size))
        steps.append(('PUT', '/api/put?path=%s&crc=%08x' % (q(name), zlib.crc32(data)), data))
    steps.append(('GET', '/api/ls?path=/MUSIC', None))
    for m, p, b in steps:
        st, d = req(port, m, p, b)
        if st != 200:
            sys.exit('%s %s: %d %r' % (m, p, st, d[:200]))
        time.sleep(0.3)
    req(port, 'PUT', '/api/put?path=/SHARE.END', b'end')


if __name__ == '__main__':
    main()
