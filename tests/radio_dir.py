#!/usr/bin/env python3
"""A stand-in for the public station directory (radio-browser.info) for
gate radio's find session (DECISIONS V1080-V1089): HTTP/1.0 answers to
/csv/stations/search with the directory's own 37 columns, the connection
closed after the answer, as the directory's servers do for HTTP/1.0: a
short answer (here: any page but the first) has its Content-Length, a
long one none, and no station at all is an empty body of length 0.

    radio_dir.py --stream BASE --portfile F --log F

BASE is the stations' server (veranda-zimodem's host/vmp3serve.py). The
stations: 37, popular first. What "name=" asks for:
  (nothing)   the 37 of them, limit and offset kept
  nothing     no station (an empty body, its length 0)
  cut         6 stations; asked from the first, the answer ends in the
              middle of the fourth's line
  edge        as cut, but the length given and the end between two lines
  busy        the first server (Host: de1...) answers 503, the other one well
  stall       two stations and a half, then nothing; the connection stays open
  silent      no answer from either server
  anything else   those whose name holds it
Every request is logged: "<host> <path> ua=<agent>". MIT licence (see
LICENSE)."""
import argparse
import csv
import io
import socketserver
import threading
import time
import urllib.parse

COLS = ('changeuuid,stationuuid,serveruuid,name,url,url_resolved,homepage,favicon,tags,country,countrycode,iso_3166_2,'
        'state,language,languagecodes,votes,lastchangetime,lastchangetime_iso8601,codec,bitrate,hls,lastcheckok,'
        'lastchecktime,lastchecktime_iso8601,lastcheckoktime,lastcheckoktime_iso8601,lastlocalchecktime,'
        'lastlocalchecktime_iso8601,clicktimestamp,clicktimestamp_iso8601,clickcount,clicktrend,ssl_error,geo_lat,'
        'geo_long,geo_distance,has_extended_info').split(',')
LONG = 'http://stream.example.org/' + 'a-very-long-address/' * 9 + 'live.mp3'       # 214 characters


def stations(base):
    st = [
        ('Gate Radio One', base + '/quiet128.mp3', base + '/quiet128.mp3', 'Poland', 128, 0),
        ('  Radio [Łódź], "Ola"\tżółć\n', base + '/tune64m.mp3', base + '/tune64m.mp3', 'Poland', 64, 0),
        ('Радио Москва – главные новости дня', 'http://radio.example.net:8000/live', 'http://radio.example.net:8000/live', 'The Russian Federation', 192, 0),
        ('Too long to keep', LONG, LONG, 'Germany', 128, 0),
        ('Long, but it led somewhere', LONG, 'http://short.example.org/a.mp3', 'The United States Of America', 320, 0),
        ('An HLS station', 'http://hls.example.org/live.m3u8', 'http://hls.example.org/live.m3u8', 'France', 128, 1),
        ('The station with the longest name of them all, which goes on and on — naïve café',
         'http://example.org/' + 'x' * 138, '', 'The United Kingdom Of Great Britain And Northern Ireland', 0, 0),
    ]
    for i in range(len(st) + 1, 38):
        st.append(('Station number %d' % i, 'http://s%d.example.org/stream' % i, 'http://s%d.example.org/stream' % i,
                   ('Germany', 'France', 'Switzerland', '')[i % 4], (128, 192, 320, 96)[i % 4], 0))
    return st


def line(s):
    d = dict.fromkeys(COLS, '')
    d.update(changeuuid='e466fcba-9d11-45f5-bc14-73dd20daae45', stationuuid='78012206-1aa1-11e9-a80b-52543be04c81',
             name=s[0], url=s[1], url_resolved=s[2], homepage='https://example.org/', tags='jazz,"smooth",80s',
             country=s[3], countrycode='XX', language='english,german', votes='834447',
             lastchangetime='2026-12-11 10:52:50', codec='MP3', bitrate=s[4], hls=s[5], lastcheckok='1',
             clickcount='5843', ssl_error='0', has_extended_info='false')
    o = io.StringIO()
    csv.writer(o, lineterminator='\n').writerow([d[c] for c in COLS])
    return o.getvalue().encode('utf-8')


class H(socketserver.StreamRequestHandler):
    def handle(self):
        a = self.server.args
        req = self.rfile.readline(4096).decode('latin-1').split()
        h = {}
        while True:
            l = self.rfile.readline(2048).decode('latin-1').strip()
            if not l:
                break
            k, _, v = l.partition(':')
            h[k.strip().lower()] = v.strip()
        host = h.get('host', '?')
        with self.server.lock, open(a.log, 'a') as f:
            f.write('%s %s ua=%s\n' % (host, req[1] if len(req) > 1 else '?', h.get('user-agent', '')))
        u = urllib.parse.urlsplit(req[1])
        q = {k: v[0] for k, v in urllib.parse.parse_qs(u.query).items()}
        w = self.wfile
        name = q.get('name', '')
        try:
            if name == 'silent':
                time.sleep(60)
                return
            if u.path != '/csv/stations/search' or (name == 'busy' and host.startswith('de1')):
                w.write(b'HTTP/1.0 503 Service Unavailable\r\nContent-Type: text/plain; charset=utf-8\r\n'
                        b'Content-Length: 20\r\n\r\nno available server\n')
                return
            st = stations(a.stream)
            if name == 'nothing':
                st = []
            elif name in ('cut', 'edge', 'stall'):
                st = [st[0]] + st[7:12]
            elif name and name != 'busy':
                st = [s for s in st if name.lower() in s[0].lower()]
            off, lim = int(q.get('offset', 0)), int(q.get('limit', 25))
            b = (','.join(COLS) + '\n').encode() + b''.join(line(s) for s in st[off:off + lim])
            if not st:
                b = b''
            length = b'Content-Length: %d\r\n' % len(b) if off or name == 'edge' or not st else b''
            if name == 'cut' and not off:
                b = b'\n'.join(b.split(b'\n')[:5])[:-200]
            if name == 'edge':
                b = b'\n'.join(b.split(b'\n')[:4]) + b'\n'
            if name == 'stall':
                b = b'\n'.join(b.split(b'\n')[:4])[:-200]
            w.write(b'HTTP/1.0 200 OK\r\nAccess-Control-Allow-Origin: *\r\n' + length +
                    b'Content-Type: text/csv; charset=utf-8\r\n\r\n' + b)
            w.flush()
            if name == 'stall':
                time.sleep(60)
        except OSError:
            pass


class S(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--stream', required=True)
    p.add_argument('--portfile', required=True)
    p.add_argument('--log', required=True)
    a = p.parse_args()
    s = S(('127.0.0.1', 0), H)
    s.args = a
    s.lock = threading.Lock()
    with open(a.portfile, 'w') as f:
        f.write('%d\n' % s.server_address[1])
    s.serve_forever()


if __name__ == '__main__':
    main()
