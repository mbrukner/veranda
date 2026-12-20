#!/usr/bin/env python3
"""Veranda Shop's catalogue (DECISIONS V480-V489): SHOP.LST, the list of
the optional programs that apps/shop reads, made from tools/shop.def and
a package; and the main package split from them.

    mkshop.py make <pkg-dir> --build <id> --date <YYYY-MM-DD> [--def FILE]
                   [--tag TAG] [-o OUT]
    mkshop.py split <pkg-dir>
    mkshop.py check <SHOP.LST>

make    writes <pkg-dir>/VERANDA/SHOP.LST (or OUT) from the definitions
        (tools/shop.def) and the files of the package: each file's size
        and CRC-32, a program's version from its first .cvt's class
        ("VerandaUpd  V1.0": 1.0) unless the definition gives one. A
        program whose first file the package lacks is left out (said);
        one with another file missing is refused. Files already split
        off (<pkg-dir>/SHOP/<path>) count as the package's.
split   moves every file SHOP.LST names (but SHOP.LST itself and the
        files of a program marked "package main", V1014) from
        <pkg-dir>/<path> to <pkg-dir>/SHOP/<path>: the main package
        without the optional programs, and beside it their files, at
        the paths they have on the card (tools/mkmanifest.py lists them
        as "opt"; tools/update_server.py serves them; tools/mkrelease.py
        makes them assets of the release)
check   reads a SHOP.LST as the X16 does and prints its programs

The format (docs/SHOP.md; plain text, LF, one item a line, at most 127
characters a line):

    VERANDA-SHOP 1                       the format and its version
    build <id> <date>                    the build it was made with
    tag <tag>                            (a release's: where its files are)
    category <id> <name>                 a tab, in order (before the programs)
    program <id>                         an entry starts: a-z 0-9 -, 15
    name <text>                          (31)
    version <text>                       (15: letters, digits, . + - _)
    in <category id>
    by <text>                            (31)
    size <bytes>                         its files' bytes together
    package main                         (optional; V1014) its files are the
                                         main package's too: split leaves
                                         them in place, UPDATE.LST lists
                                         them as file lines, not opt (the
                                         X16 skips the word)
    about <text>                         1-4 lines of 76
    needs <text>                         0-3 lines of 76
    data <path>                          0-4: its settings and documents
                                         ("/" at the end: a folder), only
                                         removed when the user asks
    base <url>                           (optional; another release's
                                         download folder, "https://.../",
                                         where its assets are: a later
                                         catalogue's programs of other
                                         developers)
    file <size> <crc32> <kind> <min> <asset> <path>
                                         as in UPDATE.LST (mkmanifest.py):
                                         the first one the program itself
    shot <size> <crc32> <asset>          (optional; V502) its picture for its
                                         page (tools/mkshot.py's .vsh), an
                                         asset fetched when the page opens
    end <programs> <files>

shop.def's "shot <file>" names the picture in this repository
(tools/shots/<id>.vsh); make copies it into <pkg-dir>/SHOP/SHOTS/<asset>,
where tools/mkrelease.py and tools/update_server.py find it.

The X16 refuses the whole list if anything is not as above: a path
outside VERANDA/, PC/ and DOCUMENTS/ (DOCUMENTS/ only for doc-sample
files), a dot folder, "..", a *.CFG, a system file, Veranda Shop or
Veranda Update themselves, a data path outside VERANDA/.SYSTEM/ and
DOCUMENTS/, no end line, more than 40 programs or 160 files.

MIT licence (see LICENSE)."""
import argparse
import os
import re
import shutil
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkmanifest  # noqa: E402

FORMAT = 'VERANDA-SHOP 1'
HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_DEF = os.path.join(HERE, 'shop.def')
SPLIT = 'SHOP'                  # (a split package's optional files: <pkg>/SHOP/<path>)
SHOTS = 'SHOP/SHOTS'            # (V502: the programs' pictures, <pkg>/SHOP/SHOTS/<asset>: not card files)
SHOT_MAX = 8000                 # (one RAM bank of the Shop's)
MAX_PROGRAMS, MAX_FILES = 40, 160
ID_RE = re.compile(r'^[a-z0-9-]{1,15}$')
CAT_RE = re.compile(r'^[a-z]{1,15}$')
VER_RE = re.compile(r'^[0-9A-Za-z.+_-]{1,15}$')
LINE_MAX = 127
TEXT_MAX = 76
NEVER = ('VERANDA/APPS/Tools/Veranda Shop.cvt', 'VERANDA/APPS/Veranda Shop.cvt', 'VERANDA/APPS/Veranda Update.cvt', 'VERANDA/SHOP.LST',
         'VERANDA/UPDATE.LST')


class ShopError(Exception):
    pass


def ascii_text(s, what):
    if any(ord(c) < 32 or ord(c) > 126 for c in s):
        raise ShopError('%s: %r: plain ASCII only' % (what, s))
    return s


def read_def(path):
    """(categories [(id, name)], programs [dict]) of a definitions file"""
    cats, progs, cur = [], [], None
    with open(path, encoding='utf-8') as f:
        for n, l in enumerate(f, 1):
            l = l.rstrip('\n').rstrip('\r')
            if not l.strip() or l.lstrip().startswith('#'):
                continue
            w, _, rest = l.partition(' ')
            rest = rest.strip()
            where = '%s:%d' % (path, n)
            if w == 'category':
                cid, _, name = rest.partition(' ')
                if cur or not CAT_RE.match(cid) or not name:
                    raise ShopError('%s: category <id a-z> <name>, before the programs' % where)
                cats.append((cid, ascii_text(name, where)))
            elif w == 'program':
                if not ID_RE.match(rest):
                    raise ShopError('%s: a program id is a-z 0-9 -, 15 at most' % where)
                cur = {'id': rest, 'about': [], 'needs': [], 'data': [], 'files': [], 'where': where}
                progs.append(cur)
            elif cur is None:
                raise ShopError('%s: %s before any program' % (where, w))
            elif w in ('name', 'in', 'by', 'version', 'base', 'shot'):
                cur[w] = ascii_text(rest, where)
            elif w == 'package':
                if rest != 'main':
                    raise ShopError('%s: package main (its files the main package\'s too), nothing else' % where)
                cur['package'] = rest
            elif w in ('about', 'needs', 'data', 'file'):
                cur['files' if w == 'file' else w].append(ascii_text(rest, where))
            else:
                raise ShopError('%s: %r is not a word of shop.def' % (where, w))
    ids = [p['id'] for p in progs]
    if len(set(ids)) != len(ids):
        raise ShopError('%s: a program id twice' % path)
    for p in progs:
        for k in ('name', 'in', 'by'):
            if k not in p:
                raise ShopError('%s: program %s has no %s' % (p['where'], p['id'], k))
        if p['in'] not in [c for c, _ in cats]:
            raise ShopError('%s: program %s: no category %s' % (p['where'], p['id'], p['in']))
        if not 1 <= len(p['about']) <= 4 or len(p['needs']) > 3 or len(p['data']) > 4 or not p['files']:
            raise ShopError('%s: program %s: 1-4 about, 0-3 needs, 0-4 data, 1 file or more' % (p['where'], p['id']))
        for t in p['about'] + p['needs']:
            if len(t) > TEXT_MAX:
                raise ShopError('%s: program %s: a line longer than %d: %r' % (p['where'], p['id'], TEXT_MAX, t))
        if len(p['name']) > 31 or len(p['by']) > 31:
            raise ShopError('%s: program %s: name and by 31 characters at most' % (p['where'], p['id']))
        if p['files'][0].endswith('*'):
            raise ShopError('%s: program %s: its first file is the program itself, not a folder' % (p['where'], p['id']))
    return cats, progs


def pkg_file(pkg, path):
    """a file of a package at its card path: in place, or split off into SHOP/"""
    for f in (os.path.join(pkg, *path.split('/')), os.path.join(pkg, SPLIT, *path.split('/'))):
        if os.path.isfile(f):
            return f
    return None


def pkg_folder(pkg, folder):
    """the names of the files in a package's folder (both places)"""
    out = set()
    for d in (os.path.join(pkg, *folder.split('/')), os.path.join(pkg, SPLIT, *folder.split('/'))):
        if os.path.isdir(d):
            out.update(f for f in os.listdir(d) if os.path.isfile(os.path.join(d, f)))
    return sorted(out)


def cvt_version(data):
    """the version in a .cvt's class ("VerandaUpd  V1.0": "1.0"), None if none"""
    if len(data) < 508 or b'PRG formatted GEOS file' not in data[30:60]:
        return None
    info = bytes(2) + data[254:508]
    cls = info[77:97].split(b'\0')[0].decode('latin-1')
    m = re.search(r'V(\d+\.\d+)\s*$', cls)
    return m.group(1) if m else None


def data_ok(path):
    """a data path the X16 may delete when asked: under VERANDA/.SYSTEM/ or DOCUMENTS/"""
    if len(path) > 63 or '..' in path.split('/') or '//' in path or path.startswith('/'):
        return False
    if any(ord(c) < 32 or c in '"*?:=,' for c in path):
        return False
    if path.startswith('VERANDA/.SYSTEM/'):
        rest = path[len('VERANDA/.SYSTEM/'):].rstrip('/')
        return bool(rest) and '/' not in rest and not rest.startswith('.')
    if path.startswith('DOCUMENTS/'):
        rest = path[len('DOCUMENTS/'):].rstrip('/')
        return bool(rest) and '/.' not in '/' + rest
    return False


def make(pkg, build, date, defs=DEFAULT_DEF, tag=None, log=print):
    """the SHOP.LST text for a package"""
    cats, progs = read_def(defs)
    if not mkmanifest.BUILD_RE.match(build) or not mkmanifest.DATE_RE.match(date):
        raise ShopError('build %r / date %r' % (build, date))
    owner, keep = {}, []
    for p in progs:
        paths = []
        for f in p['files']:
            if f.endswith('/*'):
                d = f[:-2]
                names = pkg_folder(pkg, d)
                paths += ['%s/%s' % (d, n) for n in names]
            else:
                paths.append(f)
        if not pkg_file(pkg, paths[0]):
            log('mkshop: left out %s (%s): the package has no %s' % (p['id'], p['name'], paths[0]))
            continue
        ents, datas = [], []
        for path in paths:
            fp = pkg_file(pkg, path)
            if not fp:
                raise ShopError('program %s: the package has %s but not %s' % (p['id'], paths[0], path))
            if path in NEVER or mkmanifest.kind_of(path) in (None, 'system'):
                raise ShopError('program %s: %s may not be a Shop program\'s file' % (p['id'], path))
            if path in owner:
                raise ShopError('%s is %s\'s and %s\'s' % (path, owner[path], p['id']))
            owner[path] = p['id']
            with open(fp, 'rb') as fh:
                ents.append((path, fh.read()))
        for d in p['data']:
            if not data_ok(d):
                raise ShopError('program %s: data %s: only under VERANDA/.SYSTEM/ or DOCUMENTS/' % (p['id'], d))
            datas.append(d)
        version = p.get('version') or cvt_version(ents[0][1]) or '1.0'
        if not VER_RE.match(version):
            raise ShopError('program %s: version %r' % (p['id'], version))
        fl = mkmanifest.entries(ents)
        for e in fl:
            if e['kind'] == 'system':
                raise ShopError('program %s: %s is a system file' % (p['id'], e['path']))
        shot = None
        if p.get('shot'):
            shot = shot_file(pkg, p['shot'], p['id'])
        keep.append({'id': p['id'], 'name': p['name'], 'version': version, 'in': p['in'], 'by': p['by'],
                     'about': p['about'], 'needs': p['needs'], 'data': datas, 'base': p.get('base'), 'files': fl,
                     'shot': shot, 'package': p.get('package')})
    return render({'build': build, 'date': date, 'categories': cats}, keep, tag)


def shot_ok(data):
    """(V502) a picture the X16 draws: tools/mkshot.py's VSH1, 160 x 120"""
    return 8 < len(data) <= SHOT_MAX and data[:4] == b'VSH1' and data[4] == 20 and data[5] == 120


def shot_file(pkg, src, pid):
    """(V502) shop.def's picture (a path in this repository, or absolute)
    copied to <pkg>/SHOP/SHOTS/<asset>: {'size', 'crc', 'asset'}"""
    f = src if os.path.isabs(src) else os.path.join(HERE, '..', src)
    with open(f, 'rb') as fh:
        data = fh.read()
    if not shot_ok(data):
        raise ShopError('program %s: %s is not a picture of tools/mkshot.py (VSH1, 160 x 120, %d bytes at most)'
                        % (pid, src, SHOT_MAX))
    crc = zlib.crc32(data) & 0xFFFFFFFF
    asset = '%08x.bin' % crc
    d = os.path.join(pkg, *SHOTS.split('/'))
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, asset), 'wb') as fh:
        fh.write(data)
    return {'size': len(data), 'crc': crc, 'asset': asset}


def render(head, progs, tag=None):
    """a catalogue's text: head (build, date, categories), its programs
    (parse()'s dicts), the release's tag"""
    out = [FORMAT, 'build %s %s' % (head['build'], head['date'])]
    if tag:
        out.append('tag %s' % tag)
    out += ['category %s %s' % c for c in head['categories']]
    nfile = 0
    for p in progs:
        fl = p['files']
        out += ['program %s' % p['id'], 'name %s' % p['name'], 'version %s' % p['version'], 'in %s' % p['in'],
                'by %s' % p['by'], 'size %d' % sum(e['size'] for e in fl)]
        if p.get('package'):
            out.append('package %s' % p['package'])
        out += ['about %s' % t for t in p['about']]
        out += ['needs %s' % t for t in p['needs']]
        out += ['data %s' % d for d in p['data']]
        if p.get('base'):
            out.append('base %s' % p['base'])
        for e in fl:
            out.append('file %d %08x %s %s %s %s' % (e['size'], e['crc'], e['kind'], e['min'], e['asset'], e['path']))
        if p.get('shot'):
            out.append('shot %d %08x %s' % (p['shot']['size'], p['shot']['crc'], p['shot']['asset']))
        nfile += len(fl)
    if len(progs) > MAX_PROGRAMS or nfile > MAX_FILES:
        raise ShopError('%d programs, %d files: the X16 takes %d and %d' % (len(progs), nfile, MAX_PROGRAMS, MAX_FILES))
    out.append('end %d %d' % (len(progs), nfile))
    for l in out:
        if len(l) > LINE_MAX:
            raise ShopError('a line longer than %d: %r' % (LINE_MAX, l))
    return '\n'.join(out) + '\n'


def parse(text):
    """{'build', 'date', 'tag', 'categories': [(id, name)], 'programs': [dict]}"""
    lines = text.split('\n')
    if not lines or lines[0].rstrip('\r') != FORMAT:
        raise ShopError('not a %s catalogue' % FORMAT)
    head = {'categories': [], 'programs': []}
    cur, ended = None, False
    for l in lines[1:]:
        l = l.rstrip('\r')
        if not l:
            continue
        if ended:
            raise ShopError('lines after its end')
        w, _, rest = l.partition(' ')
        if w == 'build':
            head['build'], head['date'] = rest.split(' ', 1)
        elif w == 'tag':
            head['tag'] = rest
        elif w == 'category' and cur is None:
            cid, _, name = rest.partition(' ')
            head['categories'].append((cid, name))
        elif w == 'program':
            cur = {'id': rest, 'about': [], 'needs': [], 'data': [], 'files': []}
            head['programs'].append(cur)
        elif w in ('name', 'version', 'in', 'by', 'base', 'package') and cur is not None:
            cur[w] = rest
        elif w == 'size' and cur is not None:
            cur['size'] = int(rest)
        elif w in ('about', 'needs', 'data') and cur is not None:
            cur[w].append(rest)
        elif w == 'file' and cur is not None:
            f = rest.split(' ', 5)
            cur['files'].append({'size': int(f[0]), 'crc': int(f[1], 16), 'kind': f[2], 'min': f[3],
                                 'asset': f[4], 'path': f[5]})
        elif w == 'shot' and cur is not None:
            f = rest.split(' ')
            cur['shot'] = {'size': int(f[0]), 'crc': int(f[1], 16), 'asset': f[2]}
        elif w == 'end':
            n = rest.split(' ')
            if int(n[0]) != len(head['programs']) or int(n[1]) != sum(len(p['files']) for p in head['programs']):
                raise ShopError('end %s: %d programs' % (rest, len(head['programs'])))
            ended = True
    if not ended:
        raise ShopError('no end line: cut short')
    return head


def owned(pkg):
    """{path: program id} of a package's VERANDA/SHOP.LST ({} without one):
    the Shop's own programs (V1014: not one marked "package main", whose
    files stay in the main package)"""
    f = os.path.join(pkg, 'VERANDA', 'SHOP.LST')
    if not os.path.isfile(f):
        return {}
    with open(f, encoding='latin-1') as fh:
        head = parse(fh.read())
    return {e['path']: p['id'] for p in head['programs'] if not p.get('package') for e in p['files']}


def split(pkg, log=print):
    """the optional programs' files moved to <pkg>/SHOP/<path>: their number"""
    n = 0
    for path in sorted(owned(pkg)):
        src = os.path.join(pkg, *path.split('/'))
        if not os.path.isfile(src):
            continue
        dst = os.path.join(pkg, SPLIT, *path.split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.move(src, dst)
        n += 1
    # (folders left empty by the move: DOCUMENTS/Composer Songs ...)
    for top in ('VERANDA', 'DOCUMENTS', 'PC'):
        for root, dirs, files in os.walk(os.path.join(pkg, top), topdown=False):
            if not os.listdir(root) and root != os.path.join(pkg, top):
                os.rmdir(root)
    log('mkshop: %d files of the optional programs moved to %s/' % (n, os.path.join(pkg, SPLIT)))
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    m = sub.add_parser('make')
    m.add_argument('pkg')
    m.add_argument('--build', required=True)
    m.add_argument('--date', required=True)
    m.add_argument('--def', dest='defs', default=DEFAULT_DEF)
    m.add_argument('--tag')
    m.add_argument('-o', '--out')
    s = sub.add_parser('split')
    s.add_argument('pkg')
    c = sub.add_parser('check')
    c.add_argument('lst')
    a = ap.parse_args()
    try:
        if a.cmd == 'make':
            text = make(a.pkg, a.build, a.date, a.defs, a.tag)
            out = a.out or os.path.join(a.pkg, 'VERANDA', 'SHOP.LST')
            with open(out, 'w', newline='\n') as f:
                f.write(text)
            h = parse(text)
            print('mkshop: %s: %d programs, %d files, %d bytes' % (
                out, len(h['programs']), sum(len(p['files']) for p in h['programs']),
                sum(p['size'] for p in h['programs'])))
        elif a.cmd == 'split':
            split(a.pkg)
        else:
            with open(a.lst, encoding='latin-1') as f:
                h = parse(f.read())
            for p in h['programs']:
                print('%-14s %-22s %-8s %-12s %8d bytes, %d files' % (p['id'], p['name'], p['version'], p['in'],
                                                                   p['size'], len(p['files'])))
    except (ShopError, mkmanifest.ManifestError, OSError) as e:
        sys.exit('mkshop: %s' % e)


if __name__ == '__main__':
    main()
