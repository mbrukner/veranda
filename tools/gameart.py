#!/usr/bin/env python3
"""The game template's sample data (DECISIONS V852): Berry Hill, a little
fox in a green scarf who gathers wild raspberries on a dusk hillside and
goes home to his den. Original art, drawn here as text, written in Pixel
Editor's own formats (docs/PIXELFMT.md), so that Pixel Editor opens and
changes every file and the template (sdk/template/game) and the
VeraBASIC starter (Berry Hill.bas) load them.

  hero.spr .pal .ani    the fox, 16 x 16 at 4 bpp on palette row 1, 7 frames:
                        0-1 idle (a blink), 2-5 walk, 6 jump; .ani: the
                        hitbox (x 4-11, y 2-15) and the animations idle,
                        walk and jump
  level.til .pal        8 x 8 tiles at 4 bpp on palette row 0 (entry 0 the
                        dusk sky): sky, soil, moss, moss edge, stone,
                        ladder, water, cloud, raspberry, thorns, the den's
                        arch and its dark inside
  level.map .att .mhd   the hillside, 64 x 32 cells (512 x 256 pixels):
                        attributes 0 empty, 1 solid, 2 ladder, 3 hurt
                        (thorns), 4 water, 5 berry, 6 goal (the den),
                        7 start; .mhd names them

  python3 tools/gameart.py <folder>            write the files
  python3 tools/gameart.py --check <folder>    the files there are these (exit 1 if not)
  python3 tools/gameart.py --preview <folder>  also hero.png and level.png (Pillow)
  python3 tools/gameart.py --pictures <folder> hill.png, hill-att.png, fox.png: the
                                               level and the fox as a PC paints them, for
                                               tools/veranda-pixel.py (gates pixelconv, game)
  python3 tools/gameart.py --ascii             the map as text

The fox's drawing is the 1.0.8 video's (tools/video4/gameart.py, original
art), with a jump frame added. MIT licence (see LICENSE).
"""
import os
import sys

# the X16's default palette (entries 16-255 stay as the X16 starts)
DEFAULT = [int(x, 16) for x in (
    '000 fff 800 afe c4c 0c5 00a ee7 d85 640 f77 333 777 af6 08f bbb 000 111 222 333 444 555 666 777 888 999 '
    'aaa bbb ccc ddd eee fff 211 433 644 866 a88 c99 fbb 211 422 633 844 a55 c66 f77 200 411 611 822 a22 c33 '
    'f33 200 400 600 800 a00 c00 f00 221 443 664 886 aa8 cc9 feb 211 432 653 874 a95 cb6 fd7 210 431 651 862 '
    'a82 ca3 fc3 210 430 640 860 a80 c90 fb0 121 343 564 786 9a8 bc9 dfb 121 342 463 684 8a5 9c6 bf7 120 241 '
    '461 582 6a2 8c3 9f3 120 240 360 480 5a0 6c0 7f0 121 343 465 686 8a8 9ca bfc 121 242 364 485 5a6 6c8 7f9 '
    '020 141 162 283 2a4 3c5 3f6 020 041 061 082 0a2 0c3 0f3 122 344 466 688 8aa 9cc bff 122 244 366 488 5aa '
    '6cc 7ff 022 144 166 288 2aa 3cc 3ff 022 044 066 088 0aa 0cc 0ff 112 334 456 668 88a 9ac bcf 112 224 346 '
    '458 56a 68c 79f 002 114 126 238 24a 35c 36f 002 014 016 028 02a 03c 03f 112 334 546 768 98a b9c dbf 112 '
    '324 436 648 85a 96c b7f 102 214 416 528 62a 83c 93f 102 204 306 408 50a 60c 70f 212 434 646 868 a8a c9c '
    'fbe 211 423 635 847 a59 c6b f7d 201 413 615 826 a28 c3a f3c 201 403 604 806 a08 c09 f0b').split()]

# ---------------------------------------------------------------- the fox
# palette row 1: . see-through, o outline, f fur, F its shade, w white (the
# muzzle, the tail's tip), k eye and nose, p the ears' inside, g scarf, G its
# shade, l legs, c the chest
HERO_PAL = {'.': 0x000, 'o': 0x312, 'f': 0xE82, 'F': 0xB52, 'w': 0xFFE, 'k': 0x112, 'p': 0xF9A,
            'g': 0x4B5, 'G': 0x273, 'l': 0x423, 'c': 0xFDB}
HERO_KEYS = '.ofFwkpgGlc'
HERO_ROW = 1
HEAD = [
    '......o...o.....',
    '.....opo.opo....',
    '.....offoffo....',
    '....offffffo....',
    '....offffffoo...',
    '....offffkfwwo..',
    '....offffwwwwko.',
    '.....offwwwwoo..',
    '......oooooo....',
]
BLINK = '....offffofwwo..'
BODY = [
    '.oo..ogggggo....',
    'owwo.oGggGgo....',
    'offoooffccfo....',
    '.offfffffffo....',
]
BODY_C = [                      # (the scarf's end the other way)
    '.oo..ogggggo....',
    'owwo.oGgggGgo...',
    'offoooffccfogo..',
    '.offfffffffo....',
]
BODY_J = [                      # (the scarf flies up behind, the tail high)
    'oo...ogggggo....',
    'wwo.ogGggGgo....',
    'ffoooffccffo....',
    '.offffffffo.....',
]
LEGS_STAND = ['.....olo.olo....', '.....olo.olo....', '.....ooo.ooo....']
LEGS_A = ['....olo...olo...', '...olo.....olo..', '...oo.......oo..']
LEGS_C = ['......olool.....', '......oloolo....', '......oooooo....']
LEGS_J = ['....oolo.oloo...', '.....ooo.ooo....', '................']
HITBOX = (4, 2, 8, 14)          # x, y, width, height: the body without the ears' tips
ANIMS = [('idle', 0, 1, 3, 'loop'), ('walk', 2, 5, 12, 'loop'), ('jump', 6, 6, 8, 'once')]


def hero_frames():
    f0 = HEAD + BODY + LEGS_STAND                           # idle
    f1 = HEAD[:5] + [BLINK] + HEAD[6:] + BODY + LEGS_STAND   # idle, a blink
    f2 = HEAD + BODY_C + LEGS_A                             # walk: a stride
    f3 = ['.' * 16] + HEAD + BODY[:3] + LEGS_STAND           # passing, down a pixel (a bob)
    f4 = HEAD + BODY + LEGS_C                               # the other stride
    f5 = HEAD + BODY_C + LEGS_STAND
    f6 = HEAD + BODY_J + LEGS_J                             # in the air
    out = [f0, f1, f2, f3, f4, f5, f6]
    for f in out:
        assert len(f) == 16 and all(len(r) == 16 for r in f), f
    return out


# ---------------------------------------------------------------- the tiles
# palette row 0 (hex digits), a dusk: 0 sky, 1 dark, 2-4 soil, 5-7 moss,
# 8-a stone, b-c wood (the ladder), d light, e raspberry (and the clouds'
# shade), f water
LEVEL_PAL = [0x436, 0x213, 0x322, 0x533, 0x754, 0x264, 0x396, 0x6C8,
             0x445, 0x778, 0xAAB, 0x742, 0xB74, 0xFCB, 0xC57, 0x37B]
TILES = {
    'sky': ['00000000'] * 8,
    'dirt': ['33333333', '33433323', '32333333', '33332334', '34333333', '33323343', '33333333', '23334332'],
    'grass': ['00700000', '07670070', '66666766', '56565665', '55555555', '25352532', '33343333', '33333233'],
    'edge': ['00000000', '00000767', '00076666', '00656565', '05555555', '02535253', '00334333', '00033332'],
    'brick': ['aaaaaaa8', 'a9999998', 'a9a99998', 'a9999998', 'a99999a8', 'a9999998', 'a9999998', '88888881'],
    'ladder': ['0b0000b0', '0b0000b0', '0bccccb0', '0b0000b0', '0b0000b0', '0b0000b0', '0bccccb0', '0b0000b0'],
    'water': ['dfffdfff', 'feeffeef', 'ffffffff', 'ffffffff', 'ffefffff', 'ffffffff', 'fffffeff', 'ffffffff'],
    'cloud': ['00000000', '00000dd0', '000ddddd', '00dddddd', '0ddddddd', 'dddddddd', 'eedddddd', '0eeeeeee'],
    'berry': ['00066000', '00065000', '001ee100', '01edee10', '01eeee10', '01eeee10', '001ee100', '00011000'],
    'thorns': ['00001000', '01001010', '00101100', '10161001', '01156110', '00155101', '01555510', '15555551'],
    'arch': ['00000888', '00089aa9', '0089a111', '089a1111', '08a11111', '89a11111', '8a111111', '8a111111'],
    'hole': ['8a111111', '8a111111', '8a111111', '89a11111', '8a111111', '8a111111', '8a111111', '89a11111'],
}
ORDER = ['sky', 'dirt', 'grass', 'edge', 'brick', 'ladder', 'water', 'cloud', 'berry', 'thorns', 'arch', 'hole']
T = {n: i for i, n in enumerate(ORDER)}
H, V = 4, 8                     # the map entry's flips (byte 1)

MW, MH = 64, 32
GROUND = 26                     # the grass's row
EMPTY, SOLID, LADDER, HURT, WATER, BERRY, GOAL, START = range(8)
ATTR_NAMES = ['empty', 'solid', 'ladder', 'hurt', 'water', 'berry', 'goal', 'start']


def level():
    """(cells: [[(tile, flips)]], attributes: [[v]])"""
    m = [[(T['sky'], 0)] * MW for _ in range(MH)]
    a = [[EMPTY] * MW for _ in range(MH)]
    seed = [8]

    def rnd(n):                 # (a small fixed sequence: the same files on every PC)
        seed[0] = (seed[0] * 1103515245 + 12345) & 0x7FFFFFFF
        return (seed[0] >> 16) % n

    def put(x, y, t, f=0, at=EMPTY):
        m[y][x] = (T[t], f)
        a[y][x] = at

    def box(x0, y0, x1, y1, t, at, f=0):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(x, y, t, f, at)

    def platform(x0, x1, y, bricks=0):
        put(x0, y, 'edge', 0, SOLID)
        put(x1, y, 'edge', H, SOLID)
        for x in range(x0 + 1, x1):
            put(x, y, 'grass', 0, SOLID)
        if bricks:
            box(x0, y + 1, x1, y + bricks, 'brick', SOLID)

    # the ground: grass, soil flipped at random so that it does not repeat
    for x in range(MW):
        put(x, GROUND, 'grass', 0, SOLID)
        for y in range(GROUND + 1, MH):
            put(x, y, 'dirt', (0, H, V, H | V)[rnd(4)], SOLID)
    # clouds
    for x, y in ((5, 3), (19, 6), (31, 2), (44, 5), (57, 3), (11, 10), (38, 9), (52, 11)):
        put(x, y, 'cloud')
        put(x + 1, y, 'cloud', H)
    # the first pond, a berry over it
    box(12, GROUND, 15, GROUND + 1, 'water', WATER)
    # stone steps up
    box(19, 25, 21, 25, 'brick', SOLID)
    box(20, 24, 21, 24, 'brick', SOLID)
    put(21, 23, 'brick', 0, SOLID)
    # the tower and its ladder
    platform(26, 29, 16, bricks=GROUND - 17)
    box(25, 14, 25, GROUND - 1, 'ladder', LADDER)      # (two cells over the top: off it at the top)
    # thorns on the ground
    box(33, GROUND - 1, 35, GROUND - 1, 'thorns', HURT)
    # a ledge over them
    platform(37, 41, 23)
    # the second pond
    box(44, GROUND, 47, GROUND + 1, 'water', WATER)
    # the high platform and its ladder
    platform(50, 54, 18, bricks=1)
    box(49, 16, 49, GROUND - 1, 'ladder', LADDER)
    # the den: the arch over its dark inside, 2 x 2 (the right half flipped)
    put(59, 24, 'arch', 0, GOAL)
    put(60, 24, 'arch', H, GOAL)
    put(59, 25, 'hole', 0, GOAL)
    put(60, 25, 'hole', H, GOAL)
    # the berries
    for x, y in ((7, 24), (9, 23), (13, 22), (14, 22), (21, 21), (27, 14), (28, 14), (38, 21),
                 (40, 21), (45, 22), (51, 16), (53, 16), (57, 24)):
        put(x, y, 'berry', 0, BERRY)
    # the fox starts here
    a[25][3] = START
    return m, a


# ---------------------------------------------------------------- the files
def pal_bytes(entries):
    out = bytearray()
    for c in entries:
        out += bytes((c & 0xFF, c >> 8))
    return bytes(out)


def pack4(rows, keys):
    out = bytearray()
    for r in rows:
        v = [keys.index(ch) if keys else int(ch, 16) for ch in r]
        for i in range(0, len(v), 2):
            out.append(v[i] << 4 | v[i + 1])
    return bytes(out)


def files():
    """{name: bytes}"""
    out = {}
    hp = list(DEFAULT)
    hp[:16] = LEVEL_PAL
    for i, k in enumerate(HERO_KEYS):
        hp[16 * HERO_ROW + i] = HERO_PAL[k]
    out['hero.pal'] = pal_bytes(hp)
    out['hero.spr'] = b''.join(pack4(f, HERO_KEYS) for f in hero_frames())
    ani = ["# Pixel Editor's animations (docs/PIXELFMT.md)", 'sprite 16 16 4 %d' % HERO_ROW,
           'hitbox %d %d %d %d' % HITBOX]
    ani += ['anim %s %d %d %d %s' % x for x in ANIMS]
    out['hero.ani'] = ('\n'.join(ani) + '\n').encode()
    out['level.pal'] = pal_bytes(hp)        # (the same 256: the tiles' row 0 and the fox's row 1)
    out['level.til'] = b''.join(pack4(TILES[n], None) for n in ORDER)
    m, a = level()
    out['level.map'] = bytes(b for row in m for t, f in row for b in (t, f))
    out['level.att'] = bytes(v for row in a for v in row)
    out['level.mhd'] = ("# Pixel Editor's tile map (docs/PIXELFMT.md): .map VERA's entries, .att a byte a cell\n"
                        'map %d %d\ntiles 8 8 4\n' % (MW, MH)
                        + ''.join('attribute %d %s\n' % (i, n) for i, n in enumerate(ATTR_NAMES))).encode()
    return out


def rgb(c):
    return tuple(((c >> s) & 15) * 17 for s in (8, 4, 0))


def preview(folder):
    """hero.png: the frames at 8x; level.png: the whole map at 2x, the fox at the start"""
    from PIL import Image
    fr = hero_frames()
    im = Image.new('RGB', (len(fr) * 18 * 8, 18 * 8), rgb(LEVEL_PAL[0]))
    for k, f in enumerate(fr):
        for y, r in enumerate(f):
            for x, ch in enumerate(r):
                if ch != '.':
                    im.paste(rgb(HERO_PAL[ch]), ((k * 18 + 1 + x) * 8, (1 + y) * 8, (k * 18 + 2 + x) * 8, (2 + y) * 8))
    im.save(os.path.join(folder, 'hero.png'))
    m, a = level()
    lv = Image.new('RGB', (MW * 8, MH * 8))
    px = lv.load()
    for cy in range(MH):
        for cx in range(MW):
            t, f = m[cy][cx]
            rows = TILES[ORDER[t]]
            for y in range(8):
                for x in range(8):
                    sx = 7 - x if f & H else x
                    sy = 7 - y if f & V else y
                    px[cx * 8 + x, cy * 8 + y] = rgb(LEVEL_PAL[int(rows[sy][sx], 16)])
    for y, r in enumerate(fr[0]):
        for x, ch in enumerate(r):
            if ch != '.':
                px[3 * 8 + x - 4, 25 * 8 + y - 8] = rgb(HERO_PAL[ch])
    lv.resize((MW * 16, MH * 16), Image.NEAREST).save(os.path.join(folder, 'level.png'))


# the attributes' colours in veranda-pixel.py's default legend
LEGEND = {0: (255, 255, 255, 255), 1: (0, 0, 0, 255), 2: (0, 255, 0, 255), 3: (255, 0, 0, 255),
          4: (0, 0, 255, 255), 5: (255, 255, 0, 255), 6: (255, 0, 255, 255), 7: (0, 255, 255, 255)}


def pictures(folder):
    """hill.png: the level drawn whole (512 x 256, the sky opaque); hill-att.png:
    its attributes, a pixel a cell in LEGEND's colours; fox.png: the frames as a
    sheet of 4 x 2 frames of 16 x 16 (the last one empty)"""
    from PIL import Image
    os.makedirs(folder, exist_ok=True)
    m, a = level()
    im = Image.new('RGB', (MW * 8, MH * 8))
    px = im.load()
    at = Image.new('RGBA', (MW, MH))
    for cy in range(MH):
        for cx in range(MW):
            t, f = m[cy][cx]
            rows = TILES[ORDER[t]]
            at.putpixel((cx, cy), LEGEND[a[cy][cx]])
            for y in range(8):
                for x in range(8):
                    sx = 7 - x if f & H else x
                    sy = 7 - y if f & V else y
                    px[cx * 8 + x, cy * 8 + y] = rgb(LEVEL_PAL[int(rows[sy][sx], 16)])
    im.save(os.path.join(folder, 'hill.png'))
    at.save(os.path.join(folder, 'hill-att.png'))
    fr = hero_frames()
    sh = Image.new('RGBA', (64, 32), (0, 0, 0, 0))
    for k, f in enumerate(fr):
        for y, r in enumerate(f):
            for x, ch in enumerate(r):
                if ch != '.':
                    sh.putpixel(((k % 4) * 16 + x, (k // 4) * 16 + y), rgb(HERO_PAL[ch]) + (255,))
    sh.save(os.path.join(folder, 'fox.png'))


def ascii_map():
    m, a = level()
    ch = '.#HTw*bg^S'
    sym = {EMPTY: '.', SOLID: '#', LADDER: 'H', HURT: '^', WATER: '~', BERRY: '*', GOAL: 'G', START: 'S'}
    del ch
    return '\n'.join(''.join(sym[v] for v in row) for row in a)


def main(argv):
    if argv[:1] == ['--ascii']:
        print(ascii_map())
        return 0
    if argv[:1] == ['--pictures'] and len(argv) == 2:
        pictures(argv[1])
        return 0
    check = argv[:1] == ['--check']
    pv = argv[:1] == ['--preview']
    if check or pv:
        argv = argv[1:]
    if len(argv) != 1:
        sys.exit(__doc__)
    folder = argv[0]
    bad = []
    for n, b in files().items():
        p = os.path.join(folder, n)
        if check:
            if not os.path.isfile(p) or open(p, 'rb').read() != b:
                bad.append(n)
        else:
            os.makedirs(folder, exist_ok=True)
            open(p, 'wb').write(b)
    if check:
        if bad:
            print('gameart: not what tools/gameart.py writes: ' + ', '.join(bad))
            return 1
        print('gameart: the %d files are the same' % len(files()))
        return 0
    if pv:
        preview(folder)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
