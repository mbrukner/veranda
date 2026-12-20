#!/usr/bin/env python3
"""Gate pixel (V841): the map view's cells as they should be.

pixel_mapview.py PNG SCALE [DIGEST]
  PNG is a gate shot (tools/vram2png.py --color, SCALE 1 or 2); the map's
  area (x 24-215, y 16-207 on the 320 x 240 screen) is read at one pixel a
  screen pixel and its digest printed; with DIGEST, exit 1 if it differs.
The digests below are the 1.0.8 Pixel Editor's (its map row code, before
V841's) for the gate's map and attrs shots: V841 draws the same pixels.
"""
import hashlib
import sys

from PIL import Image

GOLDEN = {
    'map': '2fb0473f265d9bbfb0a9ce15218a84a7',
    'attrs': '670eeaee93743a31af858503280140df',
}


def digest(path, scale):
    im = Image.open(path).convert('RGB')
    out = bytearray()
    for y in range(16, 208):
        for x in range(24, 216):
            out += bytes(im.getpixel((x * scale, y * scale)))
    return hashlib.md5(bytes(out)).hexdigest()


def main():
    path, scale = sys.argv[1], int(sys.argv[2])
    d = digest(path, scale)
    print(d)
    if len(sys.argv) > 3:
        want = GOLDEN.get(sys.argv[3], sys.argv[3])
        if d != want:
            print('the map view differs: %s, wanted %s' % (d, want))
            return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
