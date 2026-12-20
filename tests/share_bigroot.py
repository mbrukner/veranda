#!/usr/bin/env python3
"""Gate share's realroot session (DECISIONS V1060): an SD card image (FAT32,
as a real 7.3 GB card) whose root is like a real X16 user's card: about 90
entries, folders and files, long names with spaces, brackets, dots, '&',
"'", '+', names of 16 characters and longer, files over 64 KB and of
several MB, empty files, FSCK*.REC, files without an extension, a 5.9 GB
used card (a few huge files only allocated, not written), and a folder
(GAMES) of 150 entries. The listing then goes through CMDR-DOS's real
directory code (the host folder bypasses it).

    share_bigroot.py <folder with Veranda's files> <sd.img> <names.json>

names.json: {"/": [names], "/GAMES": [names]} the listing should give.

MIT licence (see LICENSE)."""
import json
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import vcard  # noqa: E402

MB = 7480               # (a "8 GB" card: 7.3 GB)
GB = 1024 ** 3

ROOT_DIRS = ['101rush', 'amiga', 'APPS', 'BASIC-DEMOS', 'BASIC-GAMES', 'BASIC-MISC', 'BEST300',
             'Betrayal at Krondor (1993)', 'bundle', 'c64', 'CORES', 'DEMOS', 'DEV', 'DOCS', 'ftp',
             'FWUPDATE', 'GAMES', 'GAMES-CARD', 'PC', 'TILEHW', 'SHOP', 'music & sound', "Tony's demos",
             'X16 Community Pack v2.1 (2024-11-03)', 'zsmkit', 'ROMS + FIRMWARE', 'old.stuff.2023',
             'Prince of Persia (X16 port) by Dusan', 'MOD files', 'a_very_long_folder_name_that_goes_on_and_on']
ROOT_FILES = [('AUTOBOOT.X16', 312), ('BURST4096.PRG', 4096), ('C64P.PRG', 22811), ('C64ROMS.BIN', 20480),
              ('CARDID.PRG', 1795), ('CORES.PRG', 9022), ('CX16U.PRG', 17408), ('DEMO.TXT', 0),
              ('drvinst.prg', 19456), ('FM.PRG', 39012), ('FSCK0000.REC', 32768), ('FSCK0001.REC', 65536),
              ('FSCK0002.REC', 0), ('README', 1200), ('LICENSE', 0), ('rom.bin', 524288),
              ('rom-r48.bin', 524288), ('ROM R47 (backup).BIN', 393216), ('x16emu-notes.txt', 17417),
              ('Read me first!.txt', 2210), ('KeyMap+Polish.BIN', 19455), ("Dad's letter.txt", 811),
              ('this.has.several.dots.prg', 4000), ('EXACTLY16CHARS.X', 16), ('SIXTEEN_CHARS_AB', 1),
              ('Seventeen chars!', 3), ('a name that is exactly forty chars long.', 77),
              ('Commander X16 User Guide (draft 3).pdf', 2621440), ('PETSCII-ROBOTS.PRG', 71680),
              ('robots.dat', 166000), ('BOOT.PRG', 2), ('AUTOEXEC', 99), ('x', 5), ('UPPER.lower.MiXeD', 100),
              ('photo 2024-06-01 12.34.56.jpg', 1048576), ('100% done.txt', 13), ('a-b_c+d=e.txt', 31),
              ('song (live) [remastered].zsm', 650000), ('wav-sample.wav', 3145728),
              ('VERY LONG NAME WITH SPACES AND CAPS FOR THE LISTING TEST.PRG', 1234),
              ('tab-free~tilde~name', 9),
              ('BASLOAD.PRG', 17408), ('BASLOAD.BAS', 19457), ('MANDEL.BAS', 0), ('KBD.PRG', 18432),
              ('NETWORK.CFG', 58), ('Wi-Fi setup (TexElec).txt', 4321)]


def main():
    src, img, out = sys.argv[1], sys.argv[2], sys.argv[3]
    rnd = random.Random(1060)
    vcard.make(img, None, MB, 32)
    fs = vcard.Fat32(img)
    t0 = 1735000000
    fs.add_tree(fs.root, src)              # (Veranda's: VERANDA.PRG ..., VERANDA/, DOCUMENTS/)
    names = {'/': sorted(os.listdir(src)), '/GAMES': []}
    dirs = {}
    for i, d in enumerate(ROOT_DIRS):
        dirs[d] = fs.mkdir(fs.root, d, t0 + 86400 * i)
        names['/'].append(d)
    for i, (n, size) in enumerate(ROOT_FILES):
        fs.add_file(fs.root, n, bytes(rnd.getrandbits(8) for _ in range(min(size, 4096))) + bytes(max(0, size - 4096)),
                    t0 + 3600 * i)
        names['/'].append(n)
    # GAMES: 150 entries, every kind of name
    g = dirs['GAMES']
    kinds = ['%s.PRG', '%s (1987).prg', '%s - Deluxe Edition v1.%d.PRG', '%s.BIN', '%s', '%s.D64', '%s_hiscore.dat']
    words = ['Asteroids', 'Chase Vault', 'Brixx', 'Crazy Comets', 'Dungeon', 'Emerald Mine', 'Frogger', 'Galaxian',
             "Hunter's Moon", 'Invaders & Aliens', 'Jupiter Lander', 'Kingdom+', 'Lode Runner', 'Mega Man X16',
             'Nibbles', 'Out Run', 'Pac.Man.Clone', 'Q-Bert', 'Rogue', 'Solitaire']
    for i in range(150):
        k = kinds[i % len(kinds)]
        w = words[i % len(words)] + ('' if i < len(words) else ' %d' % (i // len(words)))
        n = (k % (w, i % 10)) if k.count('%') == 2 else (k % w)
        if i % 11 == 0:
            fs.mkdir(g, n, t0 + 60 * i)
        else:
            size = [0, 17 * 1024, 19 * 1024 + 5, 70000, 200000, 2 * 1024 * 1024, 512][i % 7]
            fs.add_file(g, n, bytes(min(size, 1024)) + bytes(max(0, size - 1024)), t0 + 60 * i)
        names['/GAMES'].append(n)
    # 5.9 GB used: huge files allocated, not written (the image stays sparse)
    for d, n, size in (('Betrayal at Krondor (1993)', 'KRONDOR.IMG', 2 * GB - 1), ('PC', 'DOS622.IMG', 2 * GB - 1),
                       ('amiga', 'WB31-HDD.HDF', int(1.85 * GB))):
        nc = -(-size // fs.csize)
        fs.link(dirs[d], n, fs.alloc(nc), size, 0x20, t0)
    fs.fsinfo_count()
    json.dump(names, open(out, 'w'), indent=0)
    print('%s: %d entries in /, %d in /GAMES, %.1f GB free' % (img, len(names['/']), len(names['/GAMES']),
                                                             fs.free_bytes() / GB))


if __name__ == '__main__':
    main()
