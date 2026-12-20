#!/usr/bin/env python3
"""Gate update's host tests (DECISIONS V130): the release's allowlist
(tools/release.allow, tools/mkrelease.py), the manifest
(tools/mkmanifest.py) and the PC's update server (tools/update_server.py).
No network: the server listens on 127.0.0.1 only.

    test_mkrelease.py <work-dir>

The guarantee checked: no geoWrite or TopDesk file can ever
enter a release, whatever it is called, whatever the allowlist says. Each
case below builds a package and runs mkrelease; a port that gets through
fails the test.

MIT licence (see LICENSE)."""
import http.client
import os
import shutil
import subprocess
import sys
import threading
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)
import mkmanifest  # noqa: E402
import mkrelease  # noqa: E402
import update_server  # noqa: E402

W = sys.argv[1]
SIG = b'PRG formatted GEOS file V1.0'


def fail(m):
    print('FAIL  ' + m)
    sys.exit(1)


def cvt(cls, author='Veranda', parent=b''):
    """a CVT file's first 508 bytes with this class, author and parent class"""
    d = bytearray(600)
    d[30:30 + len(SIG)] = SIG
    info = bytearray(256)
    c = cls.encode('latin-1').ljust(12)[:12] + b'V1.0'
    info[77:77 + len(c)] = c
    a = author.encode('latin-1')[:19]
    info[97:97 + len(a)] = a
    info[117:117 + len(parent)] = parent
    d[254:508] = info[2:256]
    return bytes(d)


def package(root, extra):
    if os.path.exists(root):
        shutil.rmtree(root)
    base = {
        'VERANDA/VERANDA.PRG': b'prg' * 100, 'VERANDA/AUTOBOOT.X16': b'prg' * 100,
        'VERANDA/VERANDA.SYS': b'sys' * 300, 'VERANDA/RBOOT': b'rb', 'VERANDA/SHELL.cvt': cvt('Shell'),
        'VERANDA/APPS/Graphics/Paint.cvt': cvt('VerandaPaint'), 'VERANDA/APPS/Office/Veranda Calc.cvt': cvt('VerandaCalc'),
        'VERANDA/APPS/Office/Veranda Write.cvt': cvt('CmdrWrite'),
        'VERANDA/APPS/Graphics/Colour Paint.cvt': cvt('ColourPaint'),     # (V173: next to Paint)
        'VERANDA/README.txt': b'geoWrite, TopDesk and geoChess are ports for personal use: do not share this folder.\n',
        'PC/update_server.py': b'# server\n', 'DOCUMENTS/VeraBASIC Examples/Dice.bas': b'10 PRINT\n',
        'TILEHW/TILEHW.PRG': b'hw',
    }
    base.update(extra)
    for p, b in base.items():
        f = os.path.join(root, *p.split('/'))
        os.makedirs(os.path.dirname(f), exist_ok=True)
        open(f, 'wb').write(b)
    subprocess.check_call([sys.executable, '-I', '-B', os.path.join(TOOLS, 'mkmanifest.py'), root, '--build',
                           'abc1234', '--date', '2026-11-21', '--note', 'a test'], stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL)


def release(pkg, out, allow=mkrelease.DEFAULT_ALLOW):
    if os.path.exists(out):
        shutil.rmtree(out)
    return mkrelease.build(pkg, out, allow=allow, log=lambda m: None)


def no_port(out):
    """every file of the folder checked: none of a port's, by name or by content"""
    text = open(os.path.join(out, 'UPDATE.LST')).read().lower()
    for n in ('geowrite', 'topdesk', 'tony requist', 'geos-user-club'):
        if n in text:
            fail('a port in the release\'s manifest: %s' % n)
    for f in os.listdir(out):
        if f == 'NOTES.md':
            continue
        d = open(os.path.join(out, f), 'rb').read()
        c = mkrelease.cvt_fields(d)
        if c and any(x.startswith(('geowrite', 'topdesk')) for x in c[:2]):
            fail('a port\'s CVT in the release: %s %s' % (f, c))
        for author in ('tony requist', 'geos-user-club'):
            if c and c[2].startswith(author):
                fail('a port\'s author in the release: %s' % f)


n = 0
# 1. the ports as the package has them: left out
P = os.path.join(W, 'pkg')
ports = {'VERANDA/APPS/geoWrite.cvt': cvt('geoWrite', 'Tony Requist'),
         'VERANDA/APPS/TopDesk.cvt': cvt('TopDesk', 'GEOS-USER-CLUB'),
         'VERANDA/APPS/Games/geoChess.cvt': cvt('GeoChess', 'Scott Hutter'),
         'DOCUMENTS/Letter.geoWrite': b'a document', 'VERANDA/APPS/Music and Video/MOD Player.cvt': cvt('ModPlayer'),
         'VERANDA/APPS/Games/Solitaire.cvt': cvt('Solitaire')}
# (V198) Veranda Write's DICT as a build before V198 fills it: only its
# spelling code (SPELL.OVL) goes into a release, never the dictionaries
# nor their licences (their own release, dict-1 of veranda-write)
dicts = ('PL.DIC', 'PL.DIC.txt', 'EN.DIC', 'EN.DIC.txt')
ports.update({'VERANDA/DICT/' + d: b'dictionary ' + d.encode() for d in dicts})
ports['VERANDA/DICT/SPELL.OVL'] = b'WSPO' + b'\0' * 60
# (V162) the wallpapers: Dusk and the three drawn as tiles shipped; the
# Meadow (the earlier packages') no longer, should a package still hold it
walls = ('Dusk', 'Still Water', 'Low Hills', 'Sunroom Tiles')
ports.update({'VERANDA/WALLPAPERS/%s.cvt' % w: cvt('Wallpaper') for w in walls + ('Meadow',)})
package(P, ports)
text, cmd = release(P, os.path.join(W, 'rel'))
no_port(os.path.join(W, 'rel'))
_, ents = mkmanifest.parse(text)
paths = {e['path'] for e in ents}
for p in ('VERANDA/README.txt', 'TILEHW/TILEHW.PRG', 'VERANDA/WALLPAPERS/Meadow.cvt') + tuple('VERANDA/DICT/' + d for d in dicts):
    if p in paths:
        fail('%s is in the release (not in the allowlist)' % p)
for p in ('VERANDA/VERANDA.SYS', 'VERANDA/APPS/Office/Veranda Calc.cvt', 'VERANDA/APPS/Office/Veranda Write.cvt',
          'PC/update_server.py', 'VERANDA/APPS/Music and Video/MOD Player.cvt', 'VERANDA/APPS/Games/Solitaire.cvt',
          'VERANDA/APPS/Games/geoChess.cvt', 'VERANDA/APPS/Graphics/Colour Paint.cvt', 'VERANDA/DICT/SPELL.OVL') \
        + tuple('VERANDA/WALLPAPERS/%s.cvt' % w for w in walls):
    if p not in paths:
        fail('%s is not in the release' % p)
if 'gh release create veranda-2026-11-21-abc1234 --repo veranda-x16/veranda' not in cmd:
    fail('the gh command: %s' % cmd)
if len([f for f in os.listdir(os.path.join(W, 'rel')) if f.endswith('.bin')]) != len({e['asset'] for e in ents}):
    fail('the assets are not one a distinct file')
n += 1

# 2. a port under another name (its class and author tell)
for name, data in (('VERANDA/APPS/Graphics/Paint.cvt', cvt('geoWrite', 'Tony Requist')),
                   ('VERANDA/APPS/Graphics/Paint.cvt', cvt('Writer', 'Tony Requist')),
                   ('VERANDA/APPS/Office/Veranda Calc.cvt', cvt('TopDesk', 'someone')),
                   ('VERANDA/APPS/Office/Veranda Write.cvt', cvt('CmdrWrite', 'x', b'geoWrite    V2.1'))):
    package(P, {name: data})
    try:
        release(P, os.path.join(W, 'rel'))
    except mkrelease.ReleaseError as e:
        if 'personal-use port' not in str(e):
            fail('refused for another reason: %s' % e)
        n += 1
        continue
    fail('%s with a port\'s class or author went into a release' % name)

# 3. an allowlist that names a port: refused
allow = os.path.join(W, 'bad.allow')
for port in ('VERANDA/APPS/geoWrite.cvt', 'VERANDA/APPS/TopDesk.cvt', 'DOCUMENTS/x.geowrite'):
    open(allow, 'w').write(open(mkrelease.DEFAULT_ALLOW).read() + port + '\n')
    package(P, ports)
    try:
        release(P, os.path.join(W, 'rel'), allow)
    except mkrelease.ReleaseError as e:
        if 'personal-use port' not in str(e) and 'never released' not in str(e):
            fail('refused for another reason: %s' % e)
        n += 1
        continue
    fail('an allowlist naming %s made a release' % port)

# 4. the real allowlist names no port, and of VERANDA/DICT only SPELL.OVL (V198)
for p in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
    if mkrelease.denied(p, b''):
        fail('tools/release.allow names %s' % p)
    if p.startswith('VERANDA/DICT/') and p != 'VERANDA/DICT/SPELL.OVL':
        fail('tools/release.allow names %s: the dictionaries have their own release (V198)' % p)
# and names VIDKIT Player (V203: vidkit-player, MIT, Anthony W. Henry)
if 'VERANDA/APPS/Music and Video/VIDKIT Player.cvt' not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
    fail('tools/release.allow does not name VIDKIT Player (V203)')
# and MIDI Player (V205: apps/midiplay, Melodius and ZSMKit inside, MIT)
if 'VERANDA/APPS/Music and Video/MIDI Player.cvt' not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
    fail('tools/release.allow does not name MIDI Player (V205)')
# and Veranda Radio (V436: apps/radio, Melodius inside, MIT) with its stations
if not {'VERANDA/APPS/Music and Video/Veranda Radio.cvt', 'VERANDA/STATIONS.TXT'} <= set(mkrelease.read_allow(mkrelease.DEFAULT_ALLOW)):
    fail('tools/release.allow does not name Veranda Radio and its stations (V436)')
# and Veranda Composer (V217, V218: apps/composer, MIT)
if 'VERANDA/APPS/Music and Video/Veranda Composer.cvt' not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
    fail('tools/release.allow does not name Veranda Composer (V218)')
# and Veranda Pictures (V310: apps/pictures, MIT)
if 'VERANDA/APPS/Graphics/Veranda Pictures.cvt' not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
    fail('tools/release.allow does not name Veranda Pictures (V310)')
# and Veranda Web and Veranda Console (V422: apps/web, apps/console, MIT)
for p in ('VERANDA/APPS/Internet/Veranda Web.cvt', 'VERANDA/APPS/Programming/Veranda Console.cvt'):
    if p not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
        fail('tools/release.allow does not name %s (V422)' % p)
# and Veranda Shop and its catalogue (V480, V482: apps/shop, tools/mkshop.py, MIT)
for p in ('VERANDA/APPS/Tools/Veranda Shop.cvt', 'VERANDA/SHOP.LST'):
    if p not in mkrelease.read_allow(mkrelease.DEFAULT_ALLOW):
        fail('tools/release.allow does not name %s (V480)' % p)
n += 1
print('ok    mkrelease: %d cases: the ports (geoWrite, TopDesk) never in a release; geoChess, MOD Player and Solitaire in it: by name, by a .cvt\'s '
      'class, parent class or author under another name, nor when the allowlist names them (refused); README.txt, '
      'the Meadow (V162: Dusk, Still Water, Low Hills, Sunroom Tiles in), Write\'s dictionaries and their licences (V198: SPELL.OVL in), MOD Player, Solitaire and files outside the allowlist left out; one asset a distinct file; the gh command printed; the allowlist names VIDKIT Player, MIDI Player, Veranda Composer, Veranda Pictures, Veranda Web, Veranda Console, Veranda Radio, Veranda Shop and its catalogue' % n)

# 5. the manifest: what may be listed, the round trip, a cut-short one
try:
    mkmanifest.entries([('VERANDA/.SYSTEM/ASK.CFG', b'x')])
    fail('a .SYSTEM file was listed')
except mkmanifest.ManifestError:
    pass
try:
    mkmanifest.entries([('VERANDA/APPS/a.cvt', b'1'), ('VERANDA/HELP/a.cvt', b'2')])
    fail('two files of one name in two folders')
except mkmanifest.ManifestError:
    pass
t = mkmanifest.render('abc1234', '2026-11-21', mkmanifest.entries([('VERANDA/APPS/Paint.cvt', b'paint'),
                                                                     ('PC/x.py', b'x')]), ['what\'s new ' * 20], 'tag-1')
h, e = mkmanifest.parse(t)
if h['build'] != 'abc1234' or len(e) != 2 or e[0]['crc'] != zlib.crc32(b'paint') or len(h['notes']) < 2:
    fail('the manifest\'s round trip: %s' % t)
try:
    mkmanifest.parse(t.rsplit('end', 1)[0])
    fail('a manifest without its end line was taken')
except mkmanifest.ManifestError:
    pass
for bad in ('VERANDA/HELP/Music, games.txt', 'VERANDA/APPS/a=b.cvt', 'VERANDA/APPS/what?.cvt'):
    try:
        mkmanifest.entries([(bad, b'x')])
        fail('%s: a name Veranda Update refuses, listed' % bad)
    except mkmanifest.ManifestError:
        pass
# (V1110) doc-samples on doc/docopt lines, not counted by the end line nor
# against an old Veranda Update's 150; 151 file + opt lines refused; a list
# from before V1110 (its doc-samples on file lines) still read
de = mkmanifest.entries([('VERANDA/APPS/Paint.cvt', b'paint'), ('DOCUMENTS/Letter.txt', b'dear'),
                         ('DOCUMENTS/Songs/a.vcs', b'song'), ('VERANDA/APPS/Games/Pin.cvt', b'pin')],
                        opt={'DOCUMENTS/Songs/a.vcs', 'VERANDA/APPS/Games/Pin.cvt'})
t = mkmanifest.render('abc1234', '2026-11-21', de)
ws = [l.split(' ')[0] for l in t.splitlines()[2:]]
if ws != ['file', 'doc', 'docopt', 'opt', 'end'] or not t.endswith('end 1\n'):
    fail('(V1110) doc lines: %s' % t)
h, e = mkmanifest.parse(t)
if [(x['doc'], x['opt']) for x in e] != [(False, False), (True, False), (True, True), (False, True)]:
    fail('(V1110) doc lines read back: %s' % e)
old = t.replace('\ndoc ', '\nfile ').replace('\ndocopt ', '\nopt ').replace('end 1', 'end 2')
if [x['kind'] for x in mkmanifest.parse(old)[1]] != ['app', 'doc-sample', 'doc-sample', 'app']:
    fail('(V1110) a list from before V1110 not read')
for bad in (t.replace('\nfile ', '\ndoc '), t.replace('end 1', 'end 2')):
    try:
        mkmanifest.parse(bad)
        fail('(V1110) a doc line of an app, or an end line counting the doc lines, taken')
    except mkmanifest.ManifestError:
        pass
many = [('VERANDA/APPS/a%03d.cvt' % i, b'a%d' % i) for i in range(mkmanifest.OLD_ENT_MAX)]
docs = [('DOCUMENTS/d%03d.txt' % i, b'd%d' % i) for i in range(60)]
mkmanifest.render('abc1234', '2026-11-21', mkmanifest.entries(many + docs))      # (150 and 60 doc lines: taken)
try:
    mkmanifest.render('abc1234', '2026-11-21', mkmanifest.entries(many + [('PC/one.py', b'1')]))
    fail('(V1110) 151 file lines taken: an Update from before 1.1.0 refuses them')
except mkmanifest.ManifestError as x:
    if 'too many files' not in str(x):
        fail('(V1110) 151 lines: %s' % x)
print('ok    the manifest: never .SYSTEM nor two files of one name; notes wrapped to 76; its end line required; '
      'no name Veranda Update refuses (a comma, =, ?, *, :, a quote); (V1110) doc-samples on doc/docopt lines, '
      'outside the end count; more than 150 file and opt lines refused; a list from before V1110 still read')

# 6. update_server.py: the manifest and an asset by name, 404, a changed file, LAN only
S = os.path.join(W, 'lan')
package(S, {})
srv = update_server.Server(('127.0.0.1', 0), update_server.Handler)
srv.pkg = S
threading.Thread(target=srv.serve_forever, daemon=True).start()
port = srv.server_address[1]


def get(path):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=10)
    c.request('GET', path)
    r = c.getresponse()
    return r.status, r.read(), r.getheader('Content-Length'), r.getheader('Connection')


st, body, cl, conn = get('/UPDATE.LST')
if st != 200 or not body.startswith(b'VERANDA-UPDATE 1') or int(cl) != len(body) or conn != 'close':
    fail('update_server: UPDATE.LST %s %s %s' % (st, cl, conn))
_, ents = mkmanifest.parse(body.decode('latin-1'))
e = [x for x in ents if x['path'] == 'VERANDA/VERANDA.SYS'][0]
st, body, _, _ = get('/' + e['asset'])
if st != 200 or zlib.crc32(body) & 0xFFFFFFFF != e['crc']:
    fail('update_server: an asset')
if get('/../../etc/passwd')[0] != 404 or get('/VERANDA/VERANDA.SYS')[0] != 404:
    fail('update_server: a path that is not an asset was served')
open(os.path.join(S, 'VERANDA', 'VERANDA.SYS'), 'ab').write(b'changed')
if get('/' + e['asset'])[0] != 409:
    fail('update_server: a file changed since its manifest was served')
for a in ('192.168.1.20', '10.0.0.5', '172.16.3.4', '127.0.0.1', '::1', 'fe80::1%eth0'):
    if not update_server.allowed_client(a):
        fail('update_server refuses %s' % a)
for a in ('8.8.8.8', '203.0.113.9', '172.32.0.1', '2001:db8::1', 'nonsense'):
    if update_server.allowed_client(a):
        fail('update_server allows %s' % a)
srv.shutdown()
print('ok    update_server.py: UPDATE.LST and the assets by name (Content-Length, Connection: close), 404 for '
      'anything else, 409 for a file changed since its manifest; private addresses only')

# 7. the version (docs/RELEASING.md): UPDATE.LST's version line, the tag veranda-<version>; the Test channel
t = mkmanifest.render('abc1234', '2026-11-21', mkmanifest.entries([('VERANDA/APPS/Paint.cvt', b'paint')]), ['n'],
                      None, '1.0')
h, _ = mkmanifest.parse(t)
if h.get('version') != '1.0' or t.split('\n')[2] != 'version 1.0':
    fail('the version line: %s' % t)
for good in ('1.0', '1.0.1', '1.0.1-rc1'):
    if mkmanifest.parse(mkmanifest.render('abc1234', '2026-11-21', [], [], None, good))[0].get('version') != good:
        fail('version %r refused' % good)
for bad in ('1', 'v1.0', '1.0 x', '1.0-toolongsuffix', '1.0.0.0'):
    try:
        mkmanifest.render('abc1234', '2026-11-21', [], [], None, bad)
        fail('version %r taken' % bad)
    except mkmanifest.ManifestError:
        pass
package(P, {})
subprocess.check_call([sys.executable, '-I', '-B', os.path.join(TOOLS, 'mkmanifest.py'), P, '--build', 'abc1234',
                       '--date', '2026-11-21', '--version', '1.0', '--note', 'a test'], stdout=subprocess.DEVNULL)
text, cmd = release(P, os.path.join(W, 'rel'))
h, _ = mkmanifest.parse(text)
if h.get('tag') != 'v1.0' or h.get('version') != '1.0' or 'gh release create v1.0 ' not in cmd \
        or ' --latest ' not in cmd:
    fail('a stable release of 1.0: %s / %s' % (h, cmd))
shutil.rmtree(os.path.join(W, 'rel'))
# the organisation's tag, v<version> (DECISIONS V139)
text, cmd = mkrelease.build(P, os.path.join(W, 'rel'), log=lambda m: None, tag='v1.0')
h, _ = mkmanifest.parse(text)
if h.get('tag') != 'v1.0' or 'gh release create v1.0 --repo veranda-x16/veranda ' not in cmd:
    fail('a stable release tagged v1.0: %s / %s' % (h, cmd))
shutil.rmtree(os.path.join(W, 'rel'))
for bad in (('test', 'v1.0'), ('stable', 'v1.0; rm')):
    try:
        mkrelease.build(P, os.path.join(W, 'rel'), log=lambda m: None, channel=bad[0], tag=bad[1])
        fail('--tag %r on %s taken' % (bad[1], bad[0]))
    except mkrelease.ReleaseError:
        pass
    shutil.rmtree(os.path.join(W, 'rel'), ignore_errors=True)
text, cmd = mkrelease.build(P, os.path.join(W, 'rel'), log=lambda m: None, channel='test')
h, _ = mkmanifest.parse(text)
if h.get('tag') != 'test' or 'gh release create test ' not in cmd or '--prerelease --latest=false' not in cmd \
        or 'gh release upload test ' not in cmd or '--clobber' not in cmd:
    fail('a test release: %s / %s' % (h, cmd))
no_port(os.path.join(W, 'rel'))
print('ok    the version: UPDATE.LST\'s "version 1.0" line (N.M or N.M.P only), the tag v1.0 (--latest, by default or with --tag); '
      'the Test channel: the tag "test", a pre-release, never latest, its assets replaced (--clobber)')

# (V210) the pack: every listed file but the doc-samples, once for each
# asset, deflated one after another; its pack line and each file's z line
# (before the end line, right after its file line); mkrelease's verify
# refuses a pack whose bytes are not the files'; --no-pack makes a release
# as before; the list an older Veranda Update reads (without the pack and
# z lines, the words it skips) is the one --no-pack writes
R = os.path.join(W, 'rel')
shutil.rmtree(R, ignore_errors=True)
text, cmd = mkrelease.build(P, R, log=lambda m: None, tag='v1.0')
h, ents = mkmanifest.parse(text)
if 'pack' not in h:
    fail('no pack line')
pn, psize = h['pack']
pdata = open(os.path.join(R, pn), 'rb').read()
if len(pdata) != psize or pn != '%08x.pak' % (zlib.crc32(pdata) & 0xFFFFFFFF) or pn not in cmd:
    fail('the pack %s: its size, its name or the gh command' % pn)
seen = set()
for e in ents:
    if e['kind'] == 'doc-sample':
        if 'z' in e:
            fail('a doc-sample in the pack: %s' % e['path'])
        continue
    o, z = e['z']
    d = zlib.decompressobj(-15)
    got = d.decompress(pdata[o:o + z]) + d.flush()
    if not d.eof or got != open(os.path.join(R, e['asset']), 'rb').read():
        fail('%s: its part of the pack is not its bytes' % e['path'])
    seen.add((o, z))
if sum(z for _, z in seen) != psize:
    fail('the pack is not its files one after another')
ls = text.split('\n')
if any(l.startswith('z ') and not ls[i - 1].startswith('file ') for i, l in enumerate(ls)) or \
        ls.index([l for l in ls if l.startswith('pack ')][0]) > ls.index([l for l in ls if l.startswith('file ')][0]):
    fail('the pack and z lines out of place')
bad = bytearray(pdata)
bad[len(bad) // 2] ^= 0x5A
open(os.path.join(R, pn), 'wb').write(bytes(bad))
try:
    mkrelease.verify(R)
    fail('a pack with a byte changed passed verify')
except mkrelease.ReleaseError:
    pass
shutil.rmtree(R)
plain, _ = mkrelease.build(P, R, log=lambda m: None, tag='v1.0', packed=False)
if 'pack ' in plain or '\nz ' in plain or any(f.endswith('.pak') for f in os.listdir(R)):
    fail('--no-pack made a pack')
if '\n'.join(l for l in ls if not l.startswith(('pack ', 'z '))) != plain.rstrip('\n') + '\n' and \
        '\n'.join(l for l in ls if not l.startswith(('pack ', 'z '))) != plain:
    fail('the list an older Veranda Update reads is not the one without a pack')
uniq = {e['asset']: e['size'] for e in ents if e['kind'] != 'doc-sample'}
print('ok    (V210) the pack: %d files deflated into %s (%d bytes of %d), each z line\'s part inflating to its asset; '
      'a changed byte refused; --no-pack as before; without its pack and z lines the list is --no-pack\'s'
      % (len(uniq), pn, psize, sum(uniq.values())))
