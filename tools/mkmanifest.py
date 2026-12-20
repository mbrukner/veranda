#!/usr/bin/env python3
"""Veranda Update's manifest (DECISIONS V130): UPDATE.LST, the list of a
package's files that apps/update reads.

    mkmanifest.py <pkg-dir> --build <hash> --date <YYYY-MM-DD>
                  [--note TEXT ...] [--notes-file FILE] [--min PATH=DATE ...]
                  [--tag TAG] [--version N.M[.P]] [-o OUT]

<pkg-dir> is a package as tools/mkdist.sh makes it (VERANDA/, PC/,
DOCUMENTS/ at its top). The manifest goes to <pkg-dir>/VERANDA/UPDATE.LST
(or OUT): plain text, one item a line, LF line ends:

    VERANDA-UPDATE 1                     the format and its version
    build <id> <date>                    the build: git short hash, date
    version <N.M[.P]>                    Veranda's version (the file VERSION;
                                         docs/RELEASING.md); a Veranda Update
                                         from before it skips the line
    tag <tag>                            (a release's: its GitHub tag)
    note <text>                          "what's new", up to 8 lines of 76
    pack <asset> <size>                  (a release's, V210) its pack: every
                                         file deflated, one after another
    file <size> <crc32> <kind> <min> <asset> <path>
    z <offset> <zsize>                   (V210, after a file of the pack)
                                         where its deflated bytes are in it
    opt <size> <crc32> <kind> <min> <asset> <path>
                                         (V482) a file of an optional
                                         program (Veranda Shop's catalogue,
                                         VERANDA/SHOP.LST: tools/mkshop.py):
                                         Veranda Update brings it up to date
                                         only on a card that has it; never in
                                         the pack; an Update from before
                                         V482 skips the line
    doc <size> <crc32> doc-sample <min> <asset> <path>
    docopt <size> <crc32> doc-sample <min> <asset> <path>
                                         (V1110) a doc-sample (DOCUMENTS/:
                                         an example the user may have
                                         changed), the main package's or an
                                         optional program's: never written
                                         by Veranda Update, which skips the
                                         line (a word it does not know), so
                                         it does not count against its
                                         limit; the release's asset and the
                                         public zips still have the file
    ...
    end <files>                          (a manifest cut short has none;
                                         the file lines alone counted)

(V1110) A Veranda Update refuses the whole list with more than ENT_MAX
file and opt lines together: 150 up to 1.0.x (every X16 that has it), 250
from 1.1.0 (apps/update/up.h). A list of more than OLD_ENT_MAX (150) is
refused here: an X16 must be able to update to a list's Update first.

size in bytes; crc32 eight lower-case hex digits (zlib's CRC-32); kind
system, app, font, help, wallpaper, pc or doc-sample; min the oldest
build date the file may be put over ("-": any); asset the file's name in
a release and on the PC's update server: its CRC-32 and ".bin" (the same
bytes, the same asset: VERANDA.PRG and AUTOBOOT.X16 share one); path from
the card's top, "/" between folders, spaces allowed (the line's rest).

(V210) A release also has a pack (tools/mkrelease.py; pack()): each
file but the doc-samples, once for each asset, deflated (RFC 1951, raw,
zlib's level 9) and put one after another, in the list's order, its name
its own CRC-32 and ".pak". A Veranda Update from V210 on fetches the
files it needs from it, each with an HTTP Range of its z line, through
one address it asked GitHub for (GitHub's 302 and its 5.7 KB of headers
once, not for every file), and inflates them as they come: about half
the bytes. It checks each file's own CRC-32 as before, and fetches the
file's own asset when the pack does not give it whole. An older Veranda
Update skips the pack and z lines (words it does not know) and fetches
the files' own assets, which a release still has.

Only VERANDA/, PC/ and DOCUMENTS/ are listed (anything else in the folder
is left out with a warning), never VERANDA/.SYSTEM (the user's settings)
nor the manifest itself. Two files of one asset name but other bytes, or
two updatable files of one name in different folders (Veranda Update
keeps the replaced ones side by side in /VERANDA/.SYSTEM/OLD/<build>/),
are refused.

MIT licence (see LICENSE)."""
import argparse
import os
import re
import sys
import textwrap
import zlib

FORMAT = 'VERANDA-UPDATE 1'
SYSTEM = ('VERANDA/VERANDA.PRG', 'VERANDA/AUTOBOOT.X16', 'VERANDA/VERANDA.SYS', 'VERANDA/RBOOT', 'VERANDA/SHELL.cvt')
NOTE_LINES, NOTE_WIDTH = 8, 76
OLD_ENT_MAX = 150       # (V1110: the file + opt lines an Update from before 1.1.0 takes; apps/update/up.h's ENT_MAX was)
PATH_MAX = 63           # (the X16's paths: Veranda's 64-byte path buffers)
BUILD_RE = re.compile(r'^[0-9A-Za-z._+-]{1,15}$')
DATE_RE = re.compile(r'^\d{4}-\d\d-\d\d$')
VERSION_RE = re.compile(r'^\d{1,3}\.\d{1,3}(\.\d{1,3})?(-[0-9A-Za-z]{1,6})?$')


class ManifestError(Exception):
    pass


def kind_of(path):
    """the kind of a file at path (from the card's top), None: not listed"""
    if path in SYSTEM:
        return 'system'
    top, _, rest = path.partition('/')
    if top == 'PC':
        return 'pc'
    if top == 'DOCUMENTS':
        return 'doc-sample'
    if top != 'VERANDA' or not rest:
        return None
    sub, _, name = rest.partition('/')
    if not name:                        # (a file in /VERANDA itself)
        if rest in ('UPDATE.LST',):
            return None
        if rest.endswith('.cvt'):
            return 'app'                # (Veranda Setup)
        return 'help'                   # (README.txt)
    if sub.startswith('.'):
        return None                     # (.SYSTEM: the user's)
    # (V228: SAMPLES, Veranda Composer's Veranda Kit, as the programs' own files)
    return {'APPS': 'app', 'DICT': 'app', 'TEMPLATES': 'app', 'SAMPLES': 'app', 'FONTS': 'font', 'HELP': 'help', 'WALLPAPERS': 'wallpaper'}.get(sub)


def crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def asset_name(crc):
    return '%08x.bin' % crc


SPLIT = 'SHOP'          # (V482: a split package's optional programs, <pkg>/SHOP/<path>: tools/mkshop.py)


def scan(pkg):
    """[(path, bytes)] of a package folder, sorted; warnings for what is
    left out. (V482) The files of a split package's SHOP/ folder are
    listed at the paths they have on the card (SHOP/ taken off)"""
    out, left, seen = [], [], set()
    for root, dirs, files in os.walk(pkg):
        dirs.sort()
        for f in sorted(files):
            full = os.path.join(root, f)
            rel = os.path.relpath(full, pkg).replace(os.sep, '/')
            if rel.startswith(SPLIT + '/SHOTS/'):
                continue                # (V502: the Shop's pictures, assets of a release, not card files)
            if rel.startswith(SPLIT + '/'):
                rel = rel[len(SPLIT) + 1:]
                if rel in seen:
                    raise ManifestError('%s: in the package and in its %s/ folder' % (rel, SPLIT))
            if kind_of(rel) is None:
                left.append(rel)
                continue
            seen.add(rel)
            with open(full, 'rb') as fh:
                out.append((rel, fh.read()))
    return out, left


def shop_owned(pkg):
    """(V482) the paths the optional programs of a package's catalogue
    (VERANDA/SHOP.LST, tools/mkshop.py) name: listed "opt" (Veranda
    Update brings them up to date only on a card that has them); (V1014)
    not the files of a program marked "package main" (the main package's
    too: file lines, in the pack)"""
    f = os.path.join(pkg, 'VERANDA', 'SHOP.LST')
    if not os.path.isfile(f):
        return set()
    out, main = set(), False
    with open(f, encoding='latin-1') as fh:
        for l in fh:
            l = l.rstrip('\n').rstrip('\r')
            if l.startswith('program '):
                main = False
            elif l == 'package main':
                main = True
            elif l.startswith('file ') and not main:
                out.add(l[5:].split(' ', 5)[5])
    return out


def entries(files, mins=None, opt=()):
    """the manifest's file lines' fields from [(path, bytes)]; (V482) a path
    in opt: an optional program's file, an "opt" line"""
    mins = mins or {}
    by_asset, by_base, ents = {}, {}, []     # (asset: (bytes, path))
    for path, data in files:
        k = kind_of(path)
        if k is None:
            raise ManifestError('%s: not a file Veranda Update may list' % path)
        if len(path) > PATH_MAX or '\n' in path or '\r' in path or '//' in path or '..' in path.split('/'):
            raise ManifestError('%s: a path the X16 cannot take (at most %d characters, no "..")' % (path, PATH_MAX))
        # (Veranda Update's okpath, apps/update/man.c: CMDR-DOS's separators
        # and wildcards in a name refuse the whole list on the X16; V139)
        bad = [c for c in path if ord(c) < 32 or c in '"*?:=,'] + (['/.'] if '/.' in path else [])
        if bad:
            raise ManifestError('%s: a name Veranda Update refuses (%s): the X16 would refuse the whole list'
                                % (path, ' '.join(repr(c) for c in bad)))
        c = crc32(data)
        a = asset_name(c)
        if a in by_asset and by_asset[a][0] != data:
            raise ManifestError('%s and %s: one CRC-32, other bytes' % (path, by_asset[a][1]))
        by_asset.setdefault(a, (data, path))
        if k != 'doc-sample':
            base = path.rsplit('/', 1)[-1].lower()
            if base in by_base:
                raise ManifestError('%s and %s: one name in two folders' % (path, by_base[base]))
            by_base[base] = path
        m = mins.get(path, '-')
        if m != '-' and not DATE_RE.match(m):
            raise ManifestError('%s: --min wants a date YYYY-MM-DD' % path)
        ents.append({'size': len(data), 'crc': c, 'kind': k, 'min': m, 'asset': a, 'path': path, 'opt': path in opt})
    return ents


def wrap_notes(notes):
    lines = []
    for n in notes:
        n = ' '.join(n.split())
        if n:
            lines += textwrap.wrap(n, NOTE_WIDTH)
    lines = [''.join(ch if 32 <= ord(ch) < 127 else '?' for ch in l) for l in lines]
    return lines[:NOTE_LINES]


def pack(ents, data_of):
    """(V210) the pack's bytes and {asset: (offset, zsize)}: each listed
    file but the doc-samples, once for each asset, deflated raw at level
    9, in the list's order; data_of(entry) gives its bytes"""
    out, where = bytearray(), {}
    for e in ents:
        if e['kind'] == 'doc-sample' or e.get('opt') or e['asset'] in where:
            continue
        c = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        z = c.compress(data_of(e)) + c.flush()
        where[e['asset']] = (len(out), len(z))
        out += z
    return bytes(out), where


def pack_name(data):
    return '%08x.pak' % crc32(data)


def render(build, date, ents, notes=(), tag=None, version=None, pak=None, where=None):
    if version is not None and (len(version) > 15 or not VERSION_RE.match(version)):
        raise ManifestError('version %r: N.M or N.M.P (digits; a -suffix of up to 6 letters and digits)' % version)
    if not BUILD_RE.match(build):
        raise ManifestError('build %r: 1-15 of letters, digits and ._+-' % build)
    if not DATE_RE.match(date):
        raise ManifestError('date %r: YYYY-MM-DD' % date)
    out = [FORMAT, 'build %s %s' % (build, date)]
    if version:
        out.append('version %s' % version)
    if tag:
        out.append('tag %s' % tag)
    n = sum(1 for e in ents if e['kind'] != 'doc-sample')
    if n > OLD_ENT_MAX:
        raise ManifestError('%d file and opt lines: a Veranda Update from before 1.1.0 refuses more than %d '
                            '("too many files"), so no X16 could update to this list (V1110)' % (n, OLD_ENT_MAX))
    out += ['note ' + l for l in wrap_notes(notes)]
    if pak:
        out.append('pack %s %d' % pak)
    for e in ents:
        # (V482) an optional program's file: "opt", never a z line after it
        # (an Update from before V482 skips the opt line and would give its
        # z line to the file before)
        # (V1110) a doc-sample: "doc" or "docopt", a word every Veranda
        # Update skips (it never writes one), so not one of its ENT_MAX
        w = ('doc' if e['kind'] == 'doc-sample' else '') + ('opt' if e.get('opt') else '') or 'file'
        out.append('%s %d %08x %s %s %s %s' % (w, e['size'], e['crc'], e['kind'], e['min'], e['asset'], e['path']))
        if where and e['kind'] != 'doc-sample' and not e.get('opt') and e['asset'] in where:
            out.append('z %d %d' % where[e['asset']])
    out.append('end %d' % sum(1 for e in ents if not e.get('opt') and e['kind'] != 'doc-sample'))
    return '\n'.join(out) + '\n'


def parse(text):
    """(header dict, [entries]) of a manifest; ManifestError if it is not one"""
    lines = text.split('\n')
    if not lines or lines[0].strip() != FORMAT:
        raise ManifestError('not a %s manifest' % FORMAT)
    head, ents, ended = {'notes': []}, [], False
    for l in lines[1:]:
        l = l.rstrip('\r')
        if not l:
            continue
        w, _, rest = l.partition(' ')
        if w == 'build':
            head['build'], head['date'] = rest.split(' ', 1)
        elif w == 'tag':
            head['tag'] = rest
        elif w == 'version':
            head['version'] = rest
        elif w == 'note':
            head['notes'].append(rest)
        elif w == 'pack':
            n, sz = rest.split(' ')
            head['pack'] = (n, int(sz))
        elif w == 'z':
            if not ents or ents[-1]['opt'] or ents[-1]['doc']:
                raise ManifestError('a z line before any file, or after an opt or doc line')
            o, z = rest.split(' ')
            ents[-1]['z'] = (int(o), int(z))
        elif w in ('file', 'opt', 'doc', 'docopt'):
            f = rest.split(' ', 5)
            # (a list from before V1110 has its doc-samples on file and opt lines)
            if w.startswith('doc') and f[2] != 'doc-sample':
                raise ManifestError('a %s line of kind %s: a doc or docopt line is a doc-sample\'s' % (w, f[2]))
            ents.append({'size': int(f[0]), 'crc': int(f[1], 16), 'kind': f[2], 'min': f[3], 'asset': f[4], 'path': f[5],
                         'opt': w.endswith('opt'), 'doc': w.startswith('doc')})
        elif w == 'end':
            if int(rest) != sum(1 for e in ents if not e['opt'] and not e['doc']):
                raise ManifestError('end %s, %d files' % (rest, len(ents)))
            ended = True
    if not ended:
        raise ManifestError('no end line: cut short')
    return head, ents


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('pkg')
    ap.add_argument('--build', required=True)
    ap.add_argument('--date', required=True)
    ap.add_argument('--note', action='append', default=[])
    ap.add_argument('--notes-file')
    ap.add_argument('--min', action='append', default=[], help='PATH=DATE')
    ap.add_argument('--tag')
    ap.add_argument('--version')
    ap.add_argument('-o', '--out')
    a = ap.parse_args()
    notes = list(a.note)
    if a.notes_file:
        with open(a.notes_file, encoding='utf-8') as f:
            notes += f.read().split('\n')
    mins = dict(m.split('=', 1) for m in a.min)
    try:
        files, left = scan(a.pkg)
        text = render(a.build, a.date, entries(files, mins, shop_owned(a.pkg)), notes, a.tag, a.version or None)
    except ManifestError as e:
        sys.exit('mkmanifest: %s' % e)
    for l in left:
        print('mkmanifest: left out (not a Veranda folder): %s' % l, file=sys.stderr)
    out = a.out or os.path.join(a.pkg, 'VERANDA', 'UPDATE.LST')
    with open(out, 'w', newline='\n') as f:
        f.write(text)
    print('mkmanifest: %s: %d files, build %s %s' % (out, len(files), a.build, a.date))


if __name__ == '__main__':
    main()
