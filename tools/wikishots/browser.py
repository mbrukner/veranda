#!/usr/bin/env python3
"""tools/wiki_shots.sh share: headless Chromium's picture of the page the
Wi-Fi card serves (veranda-zimodem's host/vfile card), through a small
proxy that only fills in the PIN the way the page keeps it
(sessionStorage 'vpin', as if typed: tools/video5/browser5.py's way).

    browser.py <the card's http port> <PIN> <out.png>

MIT licence (see LICENSE)."""
import http.client
import http.server
import os
import socketserver
import subprocess
import sys
import threading

CHROME = os.environ.get('CHROME', '/usr/bin/chromium')


def main():
    hport, pin, out = int(sys.argv[1]), sys.argv[2], sys.argv[3]

    class P(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            c = http.client.HTTPConnection('127.0.0.1', hport, timeout=60)
            h = {k: v for k, v in self.headers.items() if k.lower() not in ('host', 'accept-encoding')}
            c.request('GET', self.path, headers=h)
            r = c.getresponse()
            b = r.read()
            if self.path == '/' and b'<head>' in b:
                b = b.replace(b'<head>', b'<head><script>sessionStorage.setItem("vpin","%s")</script>' % pin.encode(), 1)
            self.send_response(r.status)
            for k, v in r.getheaders():
                if k.lower() not in ('content-length', 'transfer-encoding', 'connection'):
                    self.send_header(k, v)
            self.send_header('Content-Length', str(len(b)))
            self.end_headers()
            self.wfile.write(b)

    class S(socketserver.ThreadingMixIn, http.server.HTTPServer):
        daemon_threads = True
    s = S(('127.0.0.1', 0), P)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    prof = os.path.join(os.path.dirname(os.path.abspath(out)), 'chrome-profile')
    r = subprocess.run([CHROME, '--headless=new', '--no-sandbox', '--disable-gpu', '--hide-scrollbars',
                        '--user-data-dir=' + prof, '--window-size=1000,640', '--virtual-time-budget=15000',
                        '--screenshot=' + out, 'http://127.0.0.1:%d/' % s.server_address[1]],
                       capture_output=True, text=True, timeout=120)
    s.shutdown()
    sys.exit(r.returncode)


if __name__ == '__main__':
    main()
