#!/bin/bash
# Gate pixelconv (DECISIONS V860-V863): tools/veranda-pixel.py, Pixel
# Editor's files from PNG pictures, on the PC only (Python 3 and Pillow;
# no emulator).
#
#   tools/gate_pixelconv.sh
#
# 1. pictures made here: the game template's level drawn whole (512 x 256,
#    tools/gameart.py's tiles and map, the sky opaque) and its attributes
#    as a picture of a pixel a cell (the default legend's colours); the fox
#    as a sheet of 4 x 2 frames of 16 x 16 (the last one empty); a
#    256-colour sprite (a gradient with see-through corners); a tile set of
#    16 tiles, 6 of them the same as others; a level of 40 x 20 cells; an
#    attribute picture at the level's size with a legend of its own
# 2. level: the files read back draw the picture pixel for pixel (the sky
#    see-through: --key, the backdrop, palette entry 0); 12 tiles (the
#    soil's flips found again), tile 0 the sky; the .att is the template's
#    level.att byte for byte; the .mhd its size, tiles and names
# 3. sprite: 7 frames (the empty one left out), the frames read back the
#    sheet's pixels exactly on palette row 1; the .ani's format, hitbox
#    (auto: every frame's opaque pixels) and animations; --hitbox none
# 4. 256 colours: 8 bpp, 1,024 bytes a frame, at most 255 colours, each
#    pixel near its source; see-through stays 0
# 5. tiles: 10 kept of 16 (--keep-all: 16); 40 x 20 cells: a 64 x 32 map,
#    the rest tile 0; the legend's colours and the names
# 6. refused: tiles of 12 x 12, a level over 256 cells, --anim past the
#    frames; the SDK installs veranda-pixel.py (tools/mksdk.sh's list)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/pixelconv
PY="python3 -I -B"
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY -c 'import PIL' 2>/dev/null || fail "Pillow is not installed (python3 -m pip install pillow)"
VP="$PY $(pwd)/tools/veranda-pixel.py"

# 1. the pictures
$PY - "$OUT" <<'EOF' || fail "the test pictures"
import sys
sys.path.insert(0, 'tools')
from PIL import Image
import gameart
o = sys.argv[1]
gameart.pictures(o)                      # hill.png, hill-att.png, fox.png
g = Image.new('RGBA', (32, 32))
g.putdata([(0, 0, 0, 0) if (x < 4 and y < 4) or (x > 27 and y > 27) else (x * 8, y * 8, (x * y) % 256, 255)
           for y in range(32) for x in range(32)])
g.save(o + '/grad.png')
ts = Image.new('RGBA', (32, 32), (0, 0, 0, 0))
for i in range(16):
    k = i if i < 10 else i - 10              # tiles 10-15 repeat 0-5
    for y in range(8):
        for x in range(8):
            if (x + y + k) % (k + 2) == 0 or y == k % 8:
                ts.putpixel(((i % 4) * 8 + x, (i // 4) * 8 + y), (40 + k * 20, 200 - k * 10, 90, 255))
ts.save(o + '/tiles.png')
lv = Image.new('RGB', (320, 160), (20, 30, 60))
for x in range(320):
    for y in range(144, 160):
        lv.putpixel((x, y), (120, 80, 40) if (x // 8 + y // 8) % 3 else (90, 60, 30))
lv.save(o + '/small.png')
la = Image.new('RGB', (320, 160), (250, 250, 250))
for x in range(320):
    for y in range(144, 160):
        la.putpixel((x, y), (10, 10, 10))
for y in range(100, 144):
    for x in range(80, 88):
        la.putpixel((x, y), (200, 100, 0))
la.save(o + '/small-att.png')
EOF
ok "the pictures: the template's level (512 x 256) and its attributes, the fox's sheet, a 256-colour gradient, a tile set, a small level"

# 2. the level
$VP level "$OUT/hill.png" --key 443366 --attributes "$OUT/hill-att.png" --names 5=berry,6=goal,7=start \
	-o "$OUT/lv/hill" --preview > "$OUT/level.log" || { cat "$OUT/level.log"; fail "level"; }
$PY - "$OUT" <<'EOF' || fail "the level read back"
import sys
sys.path.insert(0, 'tools')
from PIL import Image
o = sys.argv[1]
src = Image.open(o + '/hill.png').convert('RGB').load()
til = open(o + '/lv/hill.til', 'rb').read()
mp = open(o + '/lv/hill.map', 'rb').read()
pal = open(o + '/lv/hill.pal', 'rb').read()
rgb = [((pal[2 * i + 1] & 15) * 17, (pal[2 * i] >> 4) * 17, (pal[2 * i] & 15) * 17) for i in range(256)]
assert len(til) == 12 * 32, len(til)
assert len(mp) == 64 * 32 * 2
assert rgb[0] == (0x44, 0x33, 0x66), rgb[0]           # the backdrop: the key colour
assert til[:32] == bytes(32), 'tile 0 is not the empty sky'
bad = 0
for cy in range(32):
    for cx in range(64):
        t, b = mp[2 * (cy * 64 + cx)], mp[2 * (cy * 64 + cx) + 1]
        for y in range(8):
            for x in range(8):
                sx = 7 - x if b & 4 else x
                sy = 7 - y if b & 8 else y
                v = til[t * 32 + sy * 4 + sx // 2] >> (4 if sx % 2 == 0 else 0) & 15
                c = rgb[v + (b >> 4) * 16 if v else 0]
                if c != src[cx * 8 + x, cy * 8 + y]:
                    bad += 1
assert bad == 0, '%d pixels differ' % bad
assert open(o + '/lv/hill.att', 'rb').read() == open('sdk/template/game/level.att', 'rb').read(), 'the attributes'
h = open(o + '/lv/hill.mhd').read()
for ln in ('map 64 32', 'tiles 8 8 4', 'attribute 5 berry', 'attribute 7 start'):
    assert ln + '\n' in h, ln
EOF
[ -s "$OUT/lv/hill-preview.png" ] || fail "level: no preview"
ok "level: the files read back draw the picture pixel for pixel; 12 tiles (flips found), tile 0 the sky, the backdrop the --key colour; the .att the template's byte for byte; the .mhd's size, tiles and names; a preview"

# 3. the sprite
$VP sprite "$OUT/fox.png" --size 16x16 --anim idle:0-1:3 --anim walk:2-5:12 --anim jump:6:8:once \
	-o "$OUT/sp/fox" --preview > "$OUT/sprite.log" || { cat "$OUT/sprite.log"; fail "sprite"; }
$VP sprite "$OUT/fox.png" --hitbox none -o "$OUT/sp/nobox" -q || fail "sprite --hitbox none"
$PY - "$OUT" <<'EOF' || fail "the sprite read back"
import sys
sys.path.insert(0, 'tools')
from PIL import Image
o = sys.argv[1]
src = Image.open(o + '/fox.png').convert('RGBA').load()
spr = open(o + '/sp/fox.spr', 'rb').read()
pal = open(o + '/sp/fox.pal', 'rb').read()
rgb = [((pal[2 * i + 1] & 15) * 17, (pal[2 * i] >> 4) * 17, (pal[2 * i] & 15) * 17) for i in range(256)]
assert len(spr) == 7 * 128, len(spr)
for k in range(7):
    for y in range(16):
        for x in range(16):
            v = spr[k * 128 + y * 8 + x // 2] >> (4 if x % 2 == 0 else 0) & 15
            s = src[(k % 4) * 16 + x, (k // 4) * 16 + y]
            if s[3] < 128:
                assert v == 0, (k, x, y)
            else:
                assert v and rgb[16 + v] == s[:3], (k, x, y, v, s)
ani = open(o + '/sp/fox.ani').read().split('\n')
assert ani[1] == 'sprite 16 16 4 1', ani
assert ani[2] == 'hitbox 0 0 15 16', ani[2]
assert ani[3:6] == ['anim idle 0 1 3 loop', 'anim walk 2 5 12 loop', 'anim jump 6 6 8 once'], ani
assert 'hitbox' not in open(o + '/sp/nobox.ani').read()
EOF
ok "sprite: 7 frames (the empty last one left out), read back exactly on palette row 1; .ani: the format, the hitbox (auto: 0,0 15 x 16), idle, walk, jump; --hitbox none writes none"

# 4. 256 colours
$VP sprite "$OUT/grad.png" --size 32x32 --colours 256 -o "$OUT/sp/grad" -q || fail "256 colours"
$PY - "$OUT" <<'EOF' || fail "the 256-colour sprite"
import sys
from PIL import Image
o = sys.argv[1]
src = Image.open(o + '/grad.png').convert('RGBA').load()
spr = open(o + '/sp/grad.spr', 'rb').read()
pal = open(o + '/sp/grad.pal', 'rb').read()
rgb = [((pal[2 * i + 1] & 15) * 17, (pal[2 * i] >> 4) * 17, (pal[2 * i] & 15) * 17) for i in range(256)]
assert len(spr) == 1024
assert 'sprite 32 32 8 0' in open(o + '/sp/grad.ani').read()
err = 0
for y in range(32):
    for x in range(32):
        v, s = spr[y * 32 + x], src[x, y]
        if s[3] < 128:
            assert v == 0
        else:
            assert v != 0
            err += sum(abs(a - b) for a, b in zip(rgb[v], s[:3]))
mean = err / (32 * 32 - 32)
assert mean < 40, mean
print('mean error %.1f' % mean)
EOF
ok "256 colours: 8 bpp, 1,024 bytes a frame, see-through 0, the rest near the source"

# 5. tiles, a small level, the legend
$VP tiles "$OUT/tiles.png" -o "$OUT/ts/set" -q || fail "tiles"
$VP tiles "$OUT/tiles.png" --keep-all -o "$OUT/ts/all" -q || fail "tiles --keep-all"
[ "$(stat -c %s "$OUT/ts/set.til")" = 320 ] || fail "tiles: $(stat -c %s "$OUT/ts/set.til") bytes, not 10 tiles"
[ "$(stat -c %s "$OUT/ts/all.til")" = 512 ] || fail "tiles --keep-all: not 16 tiles"
grep -q '^map 32 32$' "$OUT/ts/set.mhd" || fail "tiles: the .mhd"
$VP level "$OUT/small.png" --attributes "$OUT/small-att.png" --legend 0A0A0A=1,C86400=2,FAFAFA=0 -o "$OUT/lv/small" -q \
	|| fail "the small level"
$PY - "$OUT" <<'EOF' || fail "the small level read back"
import sys
o = sys.argv[1]
mp = open(o + '/lv/small.map', 'rb').read()
at = open(o + '/lv/small.att', 'rb').read()
assert len(mp) == 64 * 32 * 2 and len(at) == 64 * 32
assert 'map 64 32' in open(o + '/lv/small.mhd').read()
assert all(mp[2 * (y * 64 + x)] == 0 for y in range(32) for x in range(40, 64)), 'the padding is not tile 0'
assert all(mp[2 * (y * 64 + x)] == 0 for y in range(20, 32) for x in range(64))
assert all(at[18 * 64 + x] == 1 for x in range(40)), 'solid ground'
assert all(at[y * 64 + 10] == 2 for y in range(13, 18)), 'the ladder'
assert at[5 * 64 + 5] == 0
EOF
ok "tiles: 10 of 16 kept (16 with --keep-all), a 32 x 32 map in the .mhd; a level of 40 x 20 cells: a 64 x 32 map, the rest tile 0; the attributes from a picture at the level's size by a legend of its own"

# 6. refused; the SDK
$VP tiles "$OUT/tiles.png" --size 12x12 -o "$OUT/bad" -q 2>/dev/null && fail "tiles of 12 x 12 taken"
$PY -c "from PIL import Image; Image.new('RGB', (2100, 64)).save('$OUT/wide.png')"
$VP level "$OUT/wide.png" -o "$OUT/bad" -q 2>/dev/null && fail "a level of 263 cells across taken"
$VP sprite "$OUT/fox.png" --anim walk:2-9 -o "$OUT/bad" -q 2>/dev/null && fail "--anim past the frames taken"
grep -q 'tools/veranda-pixel.py "\$DEST/tools/"' tools/mksdk.sh || fail "tools/mksdk.sh does not install veranda-pixel.py"
ok "refused: tiles of 12 x 12, a level of 263 cells across, an animation past the frames; tools/mksdk.sh installs it"
echo "GATE pixelconv: PASS"
