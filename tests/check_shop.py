#!/usr/bin/env python3
"""Gate shop (DECISIONS V489): Veranda Shop's fixtures and checks.

    check_shop.py fixture <fx>             the made-up releases and cards
    check_shop.py snap <card> <json>       every file's size and CRC-32
    check_shop.py dsk <card>               (V501) the desktop's desk file
                                           with three pins: Veranda
                                           Composer, Paint, Composer again
                                           (another case)
    check_shop.py check <session> <fx> <card> <log> [<requests.log>]
    check_shop.py host <fx>                the tools on the PC: mkshop,
                                           mkmanifest's opt lines, mkrelease,
                                           mkpubzip, update_server

The fixture (<fx>): a made-up Veranda (its system files only bytes: the
Shop never boots them) with two core programs and four of the Shop's
(tests' own definitions, shop.def: pinball 1 file, claude 2 files and
data, composer 4 files with a doc-sample, verabasic 3 files, one with a
path too long for a rename), made by the real tools: tools/mkshop.py
make and split, tools/mkmanifest.py, tools/mkrelease.py (its own
allowlist). Packages pkgA (build A) and pkgB (pinball changed), each
split; releases relA (tag v1.0.6) and relB (v1.0.7); card0, the main
package of A on a card with the user's own files (a letter, Claude's
settings and chats, Ask's chats, a program of the user's); cardfull, the
full package of A (every program in place, as a card from before the
Shop), for Veranda Update.

MIT licence (see LICENSE)."""
import json
import os
import random
import shutil
import subprocess
import sys
import zlib

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(TOP, 'tools'))
import mkmanifest  # noqa: E402
import mkshop  # noqa: E402

PY = [sys.executable, '-I', '-B']
LONG = 'VERANDA/HELP/VeraBASIC reference card for the X16 long.pdf'   # (58: a rename's command would be past 70)

DEF = '''# gate shop's catalogue (tests/check_shop.py)
category games Games
category music Music and video
category internet Internet
category programming Programming

program pinball
name Lighthouse Pinball
in games
by Marcin Spoczynski
about An original pinball table in full colour: a harbour at night.
data VERANDA/.SYSTEM/Lighthouse Pinball Scores
file VERANDA/APPS/Lighthouse Pinball.cvt

program composer
name Veranda Composer
in music
by Marcin Spoczynski
about A music sketchpad: eight tracks on the YM2151, a piano roll and a
about step drum machine. Its drum kit and demo songs come with it.
file VERANDA/APPS/Veranda Composer.cvt
file VERANDA/SAMPLES/VKIT/*
file DOCUMENTS/Composer Songs/*

program claude
name Veranda Claude
in internet
by Marcin Spoczynski
shot tools/shots/claude.vsh
about A conversation with Claude, Anthropic's AI model.
needs The Wi-Fi card, with ATCS (TLS) in its Zimodem firmware.
needs An Anthropic API key, or Claude Code on a PC on your network.
data VERANDA/.SYSTEM/CLAUDE.CFG
data DOCUMENTS/Chats/Claude/
file VERANDA/APPS/Veranda Claude.cvt
file PC/claude_bridge.py

program verabasic
name VeraBASIC
in programming
by Marcin Spoczynski
about A BASIC with Veranda's windows, menus, dialog boxes and files.
file VERANDA/APPS/VeraBASIC.cvt
file VERANDA/APPS/VeraBASIC Run.cvt
file %s

program radio
name Veranda Radio
in music
by Marcin Spoczynski
about Not built: left out of the catalogue.
file VERANDA/APPS/Veranda Radio.cvt
''' % LONG

ALLOW = '''VERANDA/VERANDA.PRG
VERANDA/AUTOBOOT.X16
VERANDA/VERANDA.SYS
VERANDA/RBOOT
VERANDA/SHELL.cvt
VERANDA/RESCUE
VERANDA/APPS/Paint.cvt
VERANDA/APPS/Veranda Update.cvt
VERANDA/APPS/Veranda Shop.cvt
VERANDA/SHOP.LST
VERANDA/APPS/Lighthouse Pinball.cvt
VERANDA/APPS/Veranda Composer.cvt
VERANDA/SAMPLES/VKIT/KICK.WAV
VERANDA/SAMPLES/VKIT/SNARE.WAV
DOCUMENTS/Composer Songs/Title.vcs
VERANDA/APPS/Veranda Claude.cvt
PC/claude_bridge.py
PC/update_server.py
VERANDA/APPS/VeraBASIC.cvt
VERANDA/APPS/VeraBASIC Run.cvt
%s
''' % LONG


def rnd(seed, n):
    r = random.Random(seed)
    return bytes(r.getrandbits(8) for _ in range(n))


def put(root, path, b):
    f = os.path.join(root, *path.split('/'))
    os.makedirs(os.path.dirname(f), exist_ok=True)
    with open(f, 'wb') as fh:
        fh.write(b)


def get(root, path):
    with open(os.path.join(root, *path.split('/')), 'rb') as fh:
        return fh.read()


def crc(b):
    return zlib.crc32(b) & 0xFFFFFFFF


def run(*a):
    subprocess.run(PY + list(a), check=True, stdout=subprocess.DEVNULL, cwd=TOP)


def package(fx, name, build, date, pinball_seed):
    p = os.path.join(fx, name)
    shutil.rmtree(p, ignore_errors=True)
    for f in ('VERANDA/VERANDA.PRG', 'VERANDA/AUTOBOOT.X16'):
        put(p, f, b'PRG ' + build.encode())
    put(p, 'VERANDA/VERANDA.SYS', b'SYS ' + build.encode())
    put(p, 'VERANDA/RBOOT', b'RBOOT')
    put(p, 'VERANDA/RESCUE', b'RESCUE')
    put(p, 'VERANDA/SHELL.cvt', rnd('shell', 3000))
    put(p, 'VERANDA/APPS/Paint.cvt', rnd('paint', 9000))
    put(p, 'VERANDA/APPS/Veranda Update.cvt', rnd('upd', 4000))
    put(p, 'VERANDA/APPS/Veranda Shop.cvt', rnd('shop', 4000))
    put(p, 'PC/update_server.py', b'# the PC source\n')
    put(p, 'VERANDA/APPS/Lighthouse Pinball.cvt', rnd(pinball_seed, 21000 if pinball_seed == 'pin1' else 23500))
    put(p, 'VERANDA/APPS/Veranda Composer.cvt', rnd('comp', 26000))
    put(p, 'VERANDA/SAMPLES/VKIT/KICK.WAV', rnd('kick', 3000))
    put(p, 'VERANDA/SAMPLES/VKIT/SNARE.WAV', rnd('snare', 2500))
    put(p, 'DOCUMENTS/Composer Songs/Title.vcs', rnd('title', 1200))
    put(p, 'VERANDA/APPS/Veranda Claude.cvt', rnd('claude', 30000))
    put(p, 'PC/claude_bridge.py', b'# the bridge\n' * 40)
    put(p, 'VERANDA/APPS/VeraBASIC.cvt', rnd('vb', 12000))
    put(p, 'VERANDA/APPS/VeraBASIC Run.cvt', rnd('vbrun' if pinball_seed == 'pin1' else 'vbrun2', 9000))   # (B: the same size, other bytes: V487's CRC-32 read later)
    put(p, LONG, rnd('pdf', 14000))
    full = p + '-full'
    shutil.rmtree(full, ignore_errors=True)
    run('tools/mkshop.py', 'make', p, '--build', build, '--date', date, '--def', os.path.join(fx, 'shop.def'))
    shutil.copytree(p, full)
    run('tools/mkmanifest.py', full, '--build', build, '--date', date, '--version', '1.0.6', '--note', 'full ' + build)
    run('tools/mkshop.py', 'split', p)
    run('tools/mkmanifest.py', p, '--build', build, '--date', date, '--version', '1.0.6', '--note', 'build ' + build)
    return p, full


def release(fx, pkg, name, tag):
    out = os.path.join(fx, name)
    shutil.rmtree(out, ignore_errors=True)
    run('tools/mkrelease.py', pkg, out, '--tag', tag, '--allow', os.path.join(fx, 'allow'))
    return out


def fixture(fx):
    os.makedirs(fx, exist_ok=True)
    with open(os.path.join(fx, 'shop.def'), 'w') as f:
        f.write(DEF)
    with open(os.path.join(fx, 'allow'), 'w') as f:
        f.write(ALLOW)
    pa, fa = package(fx, 'pkgA', 'aaaa111', '2026-11-30', 'pin1')
    pb, _ = package(fx, 'pkgB', 'bbbb222', '2026-12-01', 'pin2')
    release(fx, pa, 'relA', 'v1.0.6')
    release(fx, pb, 'relB', 'v1.0.7')
    # card0: the main package of A, the user's own files
    c = os.path.join(fx, 'card0')
    shutil.rmtree(c, ignore_errors=True)
    for top in ('VERANDA', 'PC'):
        shutil.copytree(os.path.join(pa, top), os.path.join(c, top))
    os.makedirs(os.path.join(c, 'DOCUMENTS'), exist_ok=True)
    os.makedirs(os.path.join(c, 'VERANDA', '.SYSTEM'), exist_ok=True)
    put(c, 'DOCUMENTS/letter.txt', b'Dear Ada,\r\n')
    put(c, 'DOCUMENTS/Chats/Claude/first.chat', b'a chat with Claude\n')
    put(c, 'DOCUMENTS/Chats/Ask/first.chat', b'a chat with Ask\n')
    put(c, 'VERANDA/.SYSTEM/CLAUDE.CFG', b'key=sk-ant-gate\r\n')
    put(c, 'VERANDA/.SYSTEM/ASK.CFG', b'key=sk-gate\r\n')
    put(c, 'VERANDA/APPS/My own.cvt', b'MINE')
    # cardfull: the full package of A (a card from before the Shop)
    c = os.path.join(fx, 'cardfull')
    shutil.rmtree(c, ignore_errors=True)
    for top in ('VERANDA', 'PC', 'DOCUMENTS'):
        shutil.copytree(os.path.join(fa, top), os.path.join(c, top))
    os.makedirs(os.path.join(c, 'VERANDA', '.SYSTEM'), exist_ok=True)
    put(c, 'DOCUMENTS/letter.txt', b'Dear Ada,\r\n')
    print('ok    the fixtures: releases relA (v1.0.6) and relB (v1.0.7, pinball changed), card0 (the main package), '
          'cardfull (the full one)')


DSKHDR, PINSZ = 79, 130


def dsk_pins(names):
    """a desk file of version 4 (shell/dir.c) with these pins: (folder, name)"""
    h = bytearray(DSKHDR)
    h[0:4] = b'VSD\x04'
    h[4] = 1
    h[16] = ord('/')
    h[DSKHDR - 1] = len(names)
    for d, n in names:
        pin = bytearray(PINSZ)
        pin[0:len(d)] = d.encode()
        pin[62:62 + len(n)] = n.encode()
        h += pin
    return bytes(h)


def dsk(card):
    put(card, 'VERANDA/.SYSTEM/SHELL.DSK', dsk_pins([('/VERANDA/APPS', 'Veranda Composer.cvt'),
                                                      ('/VERANDA/APPS', 'Paint.cvt'),
                                                      ('/VERANDA/APPS/Music and Video', 'VERANDA COMPOSER.CVT')]))


def snap(card, out):
    s = {}
    for root, dirs, files in os.walk(card):
        for f in files:
            full = os.path.join(root, f)
            rel = os.path.relpath(full, card).replace(os.sep, '/')
            b = open(full, 'rb').read()
            s[rel] = [len(b), crc(b)]
    with open(out, 'w') as f:
        json.dump(s, f, indent=0, sort_keys=True)


def shop(fx, rel):
    with open(os.path.join(fx, rel, 'SHOP.LST'), encoding='latin-1') as f:
        return mkshop.parse(f.read())


def prog(fx, rel, pid):
    return [p for p in shop(fx, rel)['programs'] if p['id'] == pid][0]


def fail(msg):
    sys.exit('FAIL  ' + msg)


def has(card, path):
    return os.path.isfile(os.path.join(card, *path.split('/')))


def installed(card, fx, rel, pid, docs=True):
    """every file of program pid on the card, the release's bytes"""
    for e in prog(fx, rel, pid)['files']:
        if e['kind'] == 'doc-sample' and not docs:
            continue
        if not has(card, e['path']):
            fail('%s: %s is not on the card' % (pid, e['path']))
        b = get(card, e['path'])
        if (len(b), crc(b)) != (e['size'], e['crc']):
            fail('%s: %s is not the release\'s' % (pid, e['path']))


def absent(card, fx, rel, pid, docs=False):
    for e in prog(fx, rel, pid)['files']:
        if e['kind'] == 'doc-sample' and not docs:
            continue
        if has(card, e['path']):
            fail('%s: %s is on the card' % (pid, e['path']))


def mine(card, keep=(), gone=()):
    """the user's own files as the fixture made them"""
    want = {'DOCUMENTS/letter.txt': b'Dear Ada,\r\n', 'DOCUMENTS/Chats/Ask/first.chat': b'a chat with Ask\n',
            'VERANDA/.SYSTEM/ASK.CFG': b'key=sk-gate\r\n', 'VERANDA/APPS/My own.cvt': b'MINE',
            'DOCUMENTS/Chats/Claude/first.chat': b'a chat with Claude\n',
            'VERANDA/.SYSTEM/CLAUDE.CFG': b'key=sk-ant-gate\r\n'}
    for p, b in want.items():
        if p in gone:
            if has(card, p):
                fail('%s is still on the card' % p)
            continue
        if not has(card, p) or get(card, p) != b:
            fail('the user\'s %s was changed' % p)


def clean_dl(card):
    if os.path.exists(os.path.join(card, 'VERANDA', '.SYSTEM', 'SHOPDL')):
        fail('.SYSTEM/SHOPDL left behind: %s' % os.listdir(os.path.join(card, 'VERANDA', '.SYSTEM', 'SHOPDL')))


def logged(text, *words):
    for w in words:
        if w not in text:
            fail('no "%s" in the log' % w)


def state(text, pid):
    """the last state the log gives program pid"""
    import re
    st = re.findall(r'SHOP STATE %s (\S+)' % re.escape(pid), text)   # (a line may follow the DOS's echo)
    return st[-1] if st else None


def reqs(path):
    return [json.loads(l) for l in open(path)] if path and os.path.exists(path) else []


def check(session, fx, card, log, req=None):
    text = open(log, encoding='latin-1', errors='replace').read().replace('\r', '\n')
    rq = reqs(req)
    bad = [r for r in rq if r.get('bad')]
    if bad:
        fail('%s: requests GitHub would refuse: %s' % (session, bad[:2]))
    if session == 'list':
        for pid in ('pinball', 'composer', 'claude', 'verabasic'):
            if state(text, pid) != 'none':
                fail('list: %s is %s, not none' % (pid, state(text, pid)))
        logged(text, 'SHOP LIST aaaa111', 'SHOP PAGE claude', 'SHOP SHOT claude', 'SHOP SHOT OK')
        sh = prog(fx, 'relA', 'claude').get('shot')
        if not sh or not any(r.get('name') == sh['asset'] for r in rq):
            fail('list: Veranda Claude\'s picture (%s) was not asked of GitHub' % (sh and sh['asset']))
        if 'radio' in text.split('SHOP STATE')[-1]:
            fail('list: a program not built is in the catalogue')
        if get(card, 'VERANDA/.SYSTEM/SHOP.LST') != get(fx, 'relA/SHOP.LST'):
            fail('list: the catalogue fetched is not kept in .SYSTEM/SHOP.LST')
        mine(card)
        return 'the card looked at (4 programs, none installed), the release\'s catalogue fetched (a 302 to the tag), kept in .SYSTEM/SHOP.LST, read again; a program not built left out; (V502) Veranda Claude\'s page fetched its picture (its asset, its size and CRC-32 checked) and shows it'
    if session == 'install':
        logged(text, 'SHOP SAMELIST', 'SHOP DONE claude', 'SHOP DONE composer')
        installed(card, fx, 'relA', 'claude')
        installed(card, fx, 'relA', 'composer')
        if state(text, 'claude') != 'ok' or state(text, 'composer') != 'ok':
            fail('install: the states after it')
        clean_dl(card)
        mine(card)
        names = {r.get('name') for r in rq if r.get('host') == 'github' and r.get('status') == 302}
        if 'SHOP.LST' not in names or not any(n and n.endswith('.bin') for n in names):
            fail('install: the catalogue and the files not asked of GitHub (%s)' % sorted(n for n in names if n))
        tags = {r.get('tag') for r in rq if r.get('host') == 'github' and r.get('name', '').endswith('.bin')}
        if tags != {'v1.0.6'}:
            fail('install: the files asked under the tags %s' % tags)
        return 'Veranda Claude (2 files) and Veranda Composer (4, its demo song into /DOCUMENTS) fetched from the release\'s tag, checked, in place; the catalogue the same (not read again); SHOPDL removed; the user\'s files as they were'
    if session == 'crc':
        logged(text, 'SHOP REFUSED VERANDA/APPS/Lighthouse Pinball.cvt', 'failed its CRC-32 check')
        absent(card, fx, 'relA', 'pinball')
        mine(card)
        return 'a file that fails its CRC-32 check refused: nothing put on the card'
    if session == 'drop':
        logged(text, 'SHOP FAILED', 'the connection dropped')
        absent(card, fx, 'relA', 'verabasic')
        dl = os.path.join(card, 'VERANDA', '.SYSTEM', 'SHOPDL')
        kept = os.listdir(dl) if os.path.isdir(dl) else []
        first = prog(fx, 'relA', 'verabasic')['files'][0]['asset']
        if first not in kept or 'DL.TMP' in kept:
            fail('drop: SHOPDL holds %s (the file verified before the drop kept, DL.TMP gone)' % kept)
        mine(card)
        return 'a connection dropped half way through VeraBASIC\'s third file: nothing in place, the files verified before it kept in SHOPDL'
    if session == 'resume':
        logged(text, 'SHOP DONE verabasic')
        installed(card, fx, 'relA', 'verabasic')
        first = prog(fx, 'relA', 'verabasic')['files'][0]['asset']
        if any(r.get('name') == first for r in rq):
            fail('resume: the file kept was fetched again')
        clean_dl(card)
        mine(card)
        return 'Install again: the kept file not fetched again; the file of a long path (no rename can move it) copied in by way of UP.TMP'
    if session == 'esc':
        logged(text, 'SHOP ESC', 'Stopped: nothing on the card was changed.')
        absent(card, fx, 'relA', 'pinball')
        mine(card)
        return 'Esc half way through a file: nothing put on the card'
    if session == 'offline':
        logged(text, 'SHOP OFFLINE', 'SAY Offline: ', 'offline; the list of', 'SHOP REMOVED composer',
               'SHOP UNPINNED Veranda Composer.cvt')
        want = dsk_pins([('/VERANDA/APPS', 'Paint.cvt')])
        if get(card, 'VERANDA/.SYSTEM/SHELL.DSK') != want:
            fail('offline: the desk file after Remove is not the one with Paint pinned alone')
        absent(card, fx, 'relA', 'composer')
        if not has(card, 'DOCUMENTS/Composer Songs/Title.vcs'):
            fail('offline: Remove without the box deleted the demo song (the user\'s document now)')
        mine(card)
        return 'no network: the list kept shown, "Offline (...)", and Remove works: Composer\'s files gone, its demo song in /DOCUMENTS kept; (V501) its two pins (either case) taken off the dock\'s desk file, Paint\'s kept, the rest of the file as it was'
    if session == 'tick':
        logged(text, 'SHOP REMOVED claude', 'SHOP DATA VERANDA/.SYSTEM/CLAUDE.CFG', 'SHOP DATA DOCUMENTS/Chats/Claude/')
        absent(card, fx, 'relA', 'claude')
        if os.path.exists(os.path.join(card, 'DOCUMENTS', 'Chats', 'Claude')):
            fail('tick: DOCUMENTS/Chats/Claude left')
        mine(card, gone=('VERANDA/.SYSTEM/CLAUDE.CFG', 'DOCUMENTS/Chats/Claude/first.chat'))
        return 'Remove with "Also remove its settings and documents" ticked: its files, CLAUDE.CFG and DOCUMENTS/Chats/Claude gone; Ask\'s chats and settings, the letter, the user\'s program kept'
    if session == 'pinstall':
        logged(text, 'SHOP DONE pinball')
        installed(card, fx, 'relA', 'pinball')
        return 'Lighthouse Pinball 1 installed from release A'
    if session == 'update':
        logged(text, 'SHOP LIST bbbb222', 'SHOP DONE pinball', 'SHOP ALL CHECKED', 'SHOP CHANGED VERANDA/APPS/VeraBASIC Run.cvt',
               'SHOP DONE verabasic')
        if 'SHOP STATE pinball update' not in text:
            fail('update: pinball was not shown with an update')
        installed(card, fx, 'relB', 'pinball')
        clean_dl(card)
        mine(card, gone=('VERANDA/.SYSTEM/CLAUDE.CFG', 'DOCUMENTS/Chats/Claude/first.chat'))
        installed(card, fx, 'relB', 'verabasic')
        return ('release B: its catalogue read, Lighthouse Pinball shown "Update ready" (another size), updated (the old file moved aside, the new one in place, SHOPDL removed); VeraBASIC Run of the same size, other bytes: found by the CRC-32 read in the background, VeraBASIC updated')
    if session == 'cut':
        logged(text, 'SHOP CUT')
        return 'the power cut after the second move of an install'
    if session == 'cut2':
        logged(text, 'SHOP RESUME Veranda Composer', 'An install cut short was finished: Veranda Composer')
        installed(card, fx, 'relB', 'composer')
        clean_dl(card)
        return 'the next start finished the install from SHOP.ON (each move looks before it goes): Composer\'s files in place'
    if session == 'space':
        logged(text, 'SHOP NOROOM')
        shot = (prog(fx, 'relB', 'claude').get('shot') or {}).get('asset')     # (V502: its page's picture)
        if any(r.get('name', '').endswith('.bin') and r.get('name') != shot for r in rq):
            fail('space: a file was fetched')
        absent(card, fx, 'relB', 'claude')
        return 'a card without room for the program: said, nothing fetched'
    if session == 'aside':
        logged(text, 'SHOP ASIDE pinball')
        installed(card, fx, 'relB', 'pinball')
        return 'Remove of a program put aside (Alt+Tab) refused, said'
    if session == 'shopold':
        for pid in ('pinball', 'claude', 'verabasic'):
            if state(text, pid) != 'ok':
                fail('shopold: %s is %s, not ok' % (pid, state(text, pid)))
        if state(text, 'composer') != 'none':
            fail('shopold: composer is %s, not none' % state(text, 'composer'))
        return 'on the card from before the Shop, after Veranda Update: the programs it had shown installed and up to date, the one it lacked not installed'
    fail('no check for session %s' % session)


def host(fx):
    """the tools on the PC"""
    a = shop(fx, 'relA')
    if [p['id'] for p in a['programs']] != ['pinball', 'composer', 'claude', 'verabasic']:
        fail('host: relA\'s catalogue has %s' % [p['id'] for p in a['programs']])
    if a.get('tag') != 'v1.0.6':
        fail('host: the catalogue\'s tag %s' % a.get('tag'))
    head, ents = mkmanifest.parse(open(os.path.join(fx, 'relA', 'UPDATE.LST'), encoding='latin-1').read())
    opt = {e['path'] for e in ents if e['opt']}
    want = {e['path'] for p in a['programs'] for e in p['files']}
    if opt != want:
        fail('host: UPDATE.LST\'s opt lines %s, the catalogue\'s files %s' % (sorted(opt), sorted(want)))
    text = open(os.path.join(fx, 'relA', 'UPDATE.LST'), encoding='latin-1').read()
    lines = text.splitlines()
    for i, l in enumerate(lines):
        if l.startswith('opt ') and i + 1 < len(lines) and lines[i + 1].startswith('z '):
            fail('host: a z line after an opt line')
    nfile = sum(1 for l in lines if l.startswith('file '))
    if lines[-1] != 'end %d' % nfile:
        fail('host: the end line counts %s, the file lines %d' % (lines[-1], nfile))
    # the main package without the optional programs, its SHOP/ beside it
    pkg = os.path.join(fx, 'pkgA')
    for p in want:
        if os.path.exists(os.path.join(pkg, *p.split('/'))) or not os.path.exists(os.path.join(pkg, 'SHOP', *p.split('/'))):
            fail('host: split: %s not moved to SHOP/' % p)
    full = os.path.join(fx, 'pkgA-full')
    for p in want:
        if not os.path.exists(os.path.join(full, *p.split('/'))):
            fail('host: the full package lacks %s' % p)
    # the zips: the main one without the optional programs, the Shop's with them
    import zipfile
    z1, z2 = os.path.join(fx, 'main.zip'), os.path.join(fx, 'shop.zip')
    subprocess.run(PY + ['tools/mkpubzip.py', os.path.join(fx, 'relA'), z1, '--shop', z2], check=True,
                   stdout=subprocess.DEVNULL, cwd=TOP)
    n1 = set(zipfile.ZipFile(z1).namelist())
    n2 = set(zipfile.ZipFile(z2).namelist())
    if n1 & want or n2 != want or 'VERANDA/SHOP.LST' not in n1:
        fail('host: the zips: %s / %s' % (sorted(n1 & want), sorted(n2 ^ want)))
    # the PC source (tools/update_server.py) on the split package: the
    # catalogue, and an optional program's file from its SHOP/ folder
    import time
    import urllib.request
    rd = os.path.join(fx, 'srv.ready')
    if os.path.exists(rd):
        os.remove(rd)
    srv = subprocess.Popen(PY + ['tools/update_server.py', pkg, '--port', '0', '--bind', '127.0.0.1', '--ready', rd],
                           cwd=TOP, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(50):
            if os.path.exists(rd) and open(rd).read().strip():
                break
            time.sleep(0.1)
        port = int(open(rd).read().split()[0])
        got = urllib.request.urlopen('http://127.0.0.1:%d/SHOP.LST' % port, timeout=10).read()
        if got != get(pkg, 'VERANDA/SHOP.LST'):
            fail('host: update_server.py\'s /SHOP.LST is not the package\'s')
        e = prog(fx, 'relA', 'claude')['files'][0]
        got = urllib.request.urlopen('http://127.0.0.1:%d/%s' % (port, e['asset']), timeout=10).read()
        if (len(got), crc(got)) != (e['size'], e['crc']):
            fail('host: update_server.py did not serve %s from SHOP/' % e['path'])
        sh = prog(fx, 'relA', 'claude')['shot']
        got = urllib.request.urlopen('http://127.0.0.1:%d/%s' % (port, sh['asset']), timeout=10).read()
        if (len(got), crc(got)) != (sh['size'], sh['crc']):
            fail('host: update_server.py did not serve Veranda Claude\'s picture')
    finally:
        srv.terminate()
        srv.wait()
    # (V502) the pictures: Veranda Claude's in the catalogue and an asset
    # of the release, the same bytes as tools/shots/claude.vsh
    sh = prog(fx, 'relA', 'claude').get('shot')
    want = get(TOP, 'tools/shots/claude.vsh')
    if not sh or (sh['size'], sh['crc']) != (len(want), crc(want)) or get(fx, 'relA/' + sh['asset']) != want:
        fail('host: Veranda Claude\'s picture is not in relA\'s catalogue and assets (%s)' % sh)
    if any(p.get('shot') for p in a['programs'] if p['id'] != 'claude'):
        fail('host: a picture for a program without one')
    # a bad catalogue refused by the tools as the X16 refuses it
    bad = DEF.replace('data VERANDA/.SYSTEM/CLAUDE.CFG', 'data VERANDA/APPS/Paint.cvt')
    with open(os.path.join(fx, 'bad.def'), 'w') as f:
        f.write(bad)
    r = subprocess.run(PY + ['tools/mkshop.py', 'make', pkg, '--build', 'x', '--date', '2026-11-30', '--def',
                             os.path.join(fx, 'bad.def'), '-o', os.path.join(fx, 'bad.lst')],
                       cwd=TOP, capture_output=True, text=True)
    if r.returncode == 0 or 'data' not in r.stderr:
        fail('host: a data path outside .SYSTEM and DOCUMENTS was not refused')
    main_package(fx)
    print('ok    host: mkshop (4 programs, a program not built left out, a data path outside .SYSTEM/DOCUMENTS '
          'refused), the split package (the optional programs in SHOP/), UPDATE.LST\'s opt lines (no z line after '
          'one, end counting the file lines), the release\'s SHOP.LST and tag, the zips (the main one without '
          'them, the Shop\'s with them), update_server.py (/SHOP.LST, an optional program\'s file from SHOP/)')


MAIN_GAMES = ('VERANDA/APPS/Games/Veranda Games Lobby.cvt', 'VERANDA/APPS/Games/Five Card Stud.cvt',
              'VERANDA/APPS/Games/Fujitzee.cvt', 'VERANDA/APPS/Games/Sea Battle.cvt')


def main_package(fx):
    """(V1014) a program marked "package main": in the catalogue (the word
    kept, the X16 skips it) and in the main package too: not split off,
    file lines of UPDATE.LST (in the pack), in the main zip, not the
    Shop's zip; the Shop's own programs as before"""
    d = DEF + '''
program fujinet
name FujiNet games
in games
by Veranda (FujiNet Game System)
package main
about The FujiNet project's games, in the Shop and the main package.
data VERANDA/.SYSTEM/GAMES.CFG
''' + ''.join('file %s\n' % f for f in MAIN_GAMES)
    with open(os.path.join(fx, 'main.def'), 'w') as f:
        f.write(d)
    with open(os.path.join(fx, 'main.allow'), 'w') as f:
        f.write(ALLOW + ''.join(f + '\n' for f in MAIN_GAMES))
    p = os.path.join(fx, 'pkgM')
    shutil.rmtree(p, ignore_errors=True)
    shutil.copytree(os.path.join(fx, 'pkgA-full'), p)
    os.remove(os.path.join(p, 'VERANDA', 'UPDATE.LST'))     # (the full package's manifest: made again below)
    for i, f in enumerate(MAIN_GAMES):
        put(p, f, rnd('fuji%d' % i, 5000 + 1000 * i))
    run('tools/mkshop.py', 'make', p, '--build', 'cccc333', '--date', '2026-12-13', '--def', os.path.join(fx, 'main.def'))
    lst = get(p, 'VERANDA/SHOP.LST').decode('latin-1')
    if '\npackage main\n' not in lst:
        fail('host: package main: the catalogue has no "package main" line')
    run('tools/mkshop.py', 'split', p)
    for f in MAIN_GAMES:
        if not os.path.isfile(os.path.join(p, *f.split('/'))) or os.path.exists(os.path.join(p, 'SHOP', *f.split('/'))):
            fail('host: package main: split moved %s' % f)
    if not os.path.isfile(os.path.join(p, 'SHOP', 'VERANDA', 'APPS', 'Lighthouse Pinball.cvt')):
        fail('host: package main: the Shop\'s own programs not split off')
    run('tools/mkmanifest.py', p, '--build', 'cccc333', '--date', '2026-12-13', '--version', '1.1.0', '--note', 'main')
    rel = os.path.join(fx, 'relM')
    shutil.rmtree(rel, ignore_errors=True)
    run('tools/mkrelease.py', p, rel, '--tag', 'v1.1.0', '--allow', os.path.join(fx, 'main.allow'))
    head, ents = mkmanifest.parse(open(os.path.join(rel, 'UPDATE.LST'), encoding='latin-1').read())
    kind = {e['path']: e['opt'] for e in ents}
    for f in MAIN_GAMES:
        if kind.get(f) is not False:
            fail('host: package main: %s is not a file line of UPDATE.LST (%r)' % (f, kind.get(f)))
    if kind.get('VERANDA/APPS/Lighthouse Pinball.cvt') is not True:
        fail('host: package main: Pinball is no longer an opt line')
    lines = open(os.path.join(rel, 'UPDATE.LST'), encoding='latin-1').read().splitlines()
    for i, l in enumerate(lines):
        if l.startswith('file ') and l.endswith(MAIN_GAMES[0]) and not (i + 1 < len(lines) and lines[i + 1].startswith('z ')):
            fail('host: package main: the Lobby is not in the pack')
    s = shop(fx, 'relM')
    fj = [q for q in s['programs'] if q['id'] == 'fujinet']
    if not fj or fj[0].get('package') != 'main' or [e['path'] for e in fj[0]['files']] != list(MAIN_GAMES):
        fail('host: package main: the release\'s catalogue: %s' % fj)
    import zipfile
    z1, z2 = os.path.join(fx, 'mainM.zip'), os.path.join(fx, 'shopM.zip')
    subprocess.run(PY + ['tools/mkpubzip.py', rel, z1, '--shop', z2], check=True, stdout=subprocess.DEVNULL, cwd=TOP)
    n1 = set(zipfile.ZipFile(z1).namelist())
    n2 = set(zipfile.ZipFile(z2).namelist())
    if not set(MAIN_GAMES) <= n1 or set(MAIN_GAMES) & n2 or 'VERANDA/APPS/Lighthouse Pinball.cvt' not in n2:
        fail('host: package main: the zips: main %s, the Shop\'s %s' % (sorted(set(MAIN_GAMES) - n1),
                                                                         sorted(set(MAIN_GAMES) & n2)))
    print('ok    host: package main (V1014): in the catalogue, not split off, file lines in the pack, the main zip')


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == 'fixture':
        fixture(a[1])
    elif a[0] == 'snap':
        snap(a[1], a[2])
    elif a[0] == 'dsk':
        dsk(a[1])
    elif a[0] == 'check':
        print('ok    %s: %s' % (a[1], check(a[1], a[2], a[3], a[4], a[5] if len(a) > 5 else None)))
    elif a[0] == 'host':
        host(a[1])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
