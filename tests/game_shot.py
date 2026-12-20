#!/usr/bin/env python3
"""gate game (DECISIONS V858): a gamekit game's screen as VERA shows it,
from an x16emu dump (-dump V): layer 0 the level's tile map, layer 1 the
text (1 bpp tiles: the foreground colour, colour 0 see-through), the
sprites in front, 320 x 240. tests/pixel_tryit.py draws layer 0 and the
sprites alone.

usage: game_shot.py <dump.bin> <out.png> [scale]
       prints each layer and each sprite shown, and the text's lines
       game_shot.py --regs <dump.bin>
       DC_VIDEO, the scale and both layers' registers (hex), a line
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
from vram2png import section, rgb, VRAM, COMPOSER, PALETTE   # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pixel_tryit import sprites   # noqa: E402

W, H = 320, 240


def layer(v, n):
    """(rows of palette entries, None see-through; its line; text rows)"""
    cfg, mbr, tbr, hs0, hs1, vs0, vs1 = v[VRAM + COMPOSER + PALETTE + 7 * n:][:7]
    if cfg & 4:
        raise ValueError('layer %d is a bitmap' % n)
    bpp = 1 << (cfg & 3)
    mw, mh = 32 << ((cfg >> 4) & 3), 32 << ((cfg >> 6) & 3)
    tw, th = 16 if tbr & 1 else 8, 16 if tbr & 2 else 8
    mbase, tbase = mbr << 9, (tbr >> 2) << 11
    hs, vs = hs0 | (hs1 & 15) << 8, vs0 | (vs1 & 15) << 8
    tbytes = tw * th * bpp // 8
    info = 'layer %d: map %d x %d at $%05X, tiles %d x %d at %d bpp at $%05X, scroll %d, %d' % (
        n, mw, mh, mbase, tw, th, bpp, tbase, hs, vs)
    out = []
    for y in range(H):
        row = []
        my = (y + vs) % (mh * th)
        for x in range(W):
            mx = (x + hs) % (mw * tw)
            e = mbase + 2 * ((my // th) * mw + mx // tw)
            px, py = mx % tw, my % th
            if bpp == 1:
                t = v[e]
                bit = v[tbase + t * tbytes + py] >> (7 - px) & 1
                c = (v[e + 1] & 15) if bit else (v[e + 1] >> 4)
            else:
                t = v[e] | (v[e + 1] & 3) << 8
                if v[e + 1] & 4:
                    px = tw - 1 - px
                if v[e + 1] & 8:
                    py = th - 1 - py
                bit = (py * tw + px) * bpp
                b = v[tbase + t * tbytes + bit // 8]
                c = (b >> (8 - bpp - bit % 8)) & ((1 << bpp) - 1)
                if c and c < 16:
                    c += (v[e + 1] >> 4) * 16
            row.append(c or None)
        out.append(row)
    text = []
    if bpp == 1:
        for cy in range(H // th):
            s = ''.join(chr(32 + v[mbase + 2 * (cy * mw + cx)]) if v[mbase + 2 * (cy * mw + cx)] < 64 else '?'
                        for cx in range(W // tw)).rstrip()
            if s:
                text.append('text row %d: %s' % (cy, s.strip()))
    return out, info, text


def regs(v):
    c = v[VRAM:VRAM + 4]
    r = v[VRAM + COMPOSER + PALETTE:][:14]
    return 'DC_VIDEO %02X scale %02X %02X layers %s' % (c[0] & 0x7F, c[1], c[2], ' '.join('%02X' % b for b in r))


def main():
    if sys.argv[1] == '--regs':
        print(regs(section(sys.argv[2])))
        return
    from PIL import Image
    v = section(sys.argv[1])
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    video = v[VRAM]
    if not video & 0x10:
        raise SystemExit('game_shot: layer 0 is not shown (DC_VIDEO $%02X)' % video)
    rows, info, _ = layer(v, 0)
    print(info)
    if video & 0x20:
        top, info1, text = layer(v, 1)
        print(info1)
        for y in range(H):
            for x in range(W):
                if top[y][x] is not None:
                    rows[y][x] = top[y][x]
        for t in text:
            print(t)
    if video & 0x40:
        for ln in sprites(v, rows):
            print(ln)
    img = Image.new('RGB', (W * scale, H * scale))
    px = img.load()
    for y in range(H):
        for x in range(W):
            c = rgb(v, rows[y][x] or 0)
            for j in range(scale):
                for i in range(scale):
                    px[x * scale + i, y * scale + j] = c
    img.save(sys.argv[2])


if __name__ == '__main__':
    main()
