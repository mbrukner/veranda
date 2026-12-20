# gamekit: a scrolling game from Pixel Editor's files

gamekit is the SDK's game library (DECISIONS V850-V859). It is in the
SDK's `lib/veranda.lib`, and its header is `include/gamekit.h`. It loads a
level and a hero that Pixel Editor made, or that `tools/veranda-pixel.py`
made from PNG pictures. While the game runs it owns the screen:

- the level's tile map is on VERA's layer 0 and scrolls with a camera;
- a line of text (the score) is on layer 1;
- the hero and up to five more things are hardware sprites.

Each frame it reads the keys and joysticks, and it writes everything to
VERA in the vertical blank. When the game ends, the screen is put back the
way it was.

The game template uses it: `newapp.py "My Game" --template game` (see the
manual's "Your first game"). Pixel Editor's file formats are in
[PIXELFMT.md](PIXELFMT.md).

## A frame

```c
#include <veranda.h>
#include <gamekit.h>

unsigned char e = gk_load("level", "hero");     /* level.til .pal .map .att .mhd, hero.spr .pal .ani */
if (e) { /* gk_error_text(e): a line for an alert */ }
gk_begin();                                      /* the game's screen */
for (;;) {
    gk_wait();                                   /* the next frame (1/60 s) */
    k = gk_input();
    if (k & GK_QUIT) break;                      /* Esc */
    /* move x, y: gk_hits(x + 1, y, GK_SOLID) is a wall to the right */
    gk_camera(x + 8, y + 8);
    gk_sprite(0, x, y, gk_anim(&p, walking ? walk : idle), facing_left);
}
gk_end();                                        /* the screen as it was */
EnterDeskTop();
```

`gk_wait` writes what was set during the last frame (the camera, the
sprites) at the start of the vertical blank. One frame's work should
therefore take less than 1/60 s. `gk_nslow` counts the frames that took
longer.

## The files

| File | What it is | Where it goes |
|---|---|---|
| `level.til` | the tiles, 8 x 8 or 16 x 16, 4 or 8 bpp | VRAM $04000 |
| `level.pal` | the palette (up to 256 colours) | VERA's palette, row 0 up |
| `level.map` | VERA's tile map, 2 bytes a cell, 32 to 256 cells each way | VRAM, after the tiles |
| `level.att` | a byte a cell: what the cell is to the game | RAM banks |
| `level.mhd` | the map's size, the tiles' format, the attributes' names | read |
| `hero.spr` | the hero's frames | VRAM, after the map |
| `hero.pal` | the hero's palette row (a 16-colour sprite) | its row of VERA's palette |
| `hero.ani` | the frames' size and format, the hitbox, the animations | read |

These are the names the template uses. `gk_load` takes any two names, up
to 58 characters each, without the extension. The tiles, the map and the
frames together must fit in 69 KB of VRAM. A 64 x 32 map of 8 x 8 tiles
at 4 bpp, 200 tiles and a 16 x 16 hero of 30 frames all fit with room to
spare; a 256 x 256 map (128 KB) does not.

### Attributes

Pixel Editor paints the attributes over the map. The template gives the
numbers these meanings:

| | Name | In the template |
|---|---|---|
| 0 | `GK_EMPTY` | air: the hero passes |
| 1 | `GK_SOLID` | ground, walls, platforms (outside the map counts as solid) |
| 2 | `GK_LADDER` | Up and Down climb; no gravity |
| 3 | `GK_HURT` | thorns: back to the start |
| 4 | `GK_WATER` | the hero sinks slowly |
| 5 | `GK_BERRY` | a thing to pick up (`gk_take`) |
| 6 | `GK_GOAL` | the level's end |
| 7 | `GK_START` | where the hero starts (`gk_find`) |

These meanings are only names: a game can use 0-255 any way it likes.

## The calls

### Loading

- `gk_load(level, hero)` reads the files from the current folder. It
  returns `GK_OK` or one of these errors:
  - `GK_ENOFILE`: `gk_errname` holds the file that is missing;
  - `GK_EFORMAT`: a file that is not Pixel Editor's;
  - `GK_EBIG`: it does not fit in VRAM;
  - `GK_EBANKS`: there are not enough RAM banks.

  Called before `gk_begin`, it first hides the pointer and fills the
  screen with the ink's colour, so the seconds the files take show a dark
  screen instead of the 320 x 240 mode's white paper and a double-size
  arrow; if it returns an error, the pointer is shown again for your
  alert.

  `gk_load` can be called again for another level. After it,
  `gk_mapw`/`gk_maph` (cells), `gk_pixw`/`gk_pixh` (pixels), `gk_tw`/`gk_th`,
  `gk_sw`/`gk_sh` (a frame), `gk_frames`, the hitbox `gk_hx gk_hy gk_hw gk_hh`
  and the animations `gk_anims[]` describe what it read.
- `gk_reload_map()` reads the map and its attributes again, which undoes
  every `gk_set_cell` and `gk_take`. Call `gk_sync()` after it.
- `gk_error_text(e)` gives the error as a line for an alert.

### The screen

- `gk_begin()` turns the pointer and the screen saver off and saves the
  palette, both layers, the scale and the sprites. It then shows the game
  at 320 x 240.
- `gk_end()` puts all of that back. The program's own back screen is not
  kept: draw the program's window again, or quit.
- `gk_wait()` waits for the next frame and writes the camera and the
  sprites. `gk_sync()` goes after long work (such as loading a level), so
  that the time is not counted as slow.
- `gk_camera(x, y)` puts the camera's middle at a map pixel, kept inside
  the map. `gk_camx`/`gk_camy` hold its top left corner.
- `gk_sprite(n, x, y, frame, flip)` places sprite `n` (0-5) at a map pixel
  and shows `frame`, flipped across when `flip` is set. `gk_hide(n)` takes
  it off.
- `gk_text(col, row, s)` and `gk_number(col, row, n, digits)` write on a
  40 x 30 grid. The letters are A-Z, the digits 0-9 and `. , : ! ? - / ' ( ) +`.
  `gk_clear_text()` clears the grid. The ink is `gk_ink` and the paper is
  `gk_paper`; they are the level's lightest and darkest colours in row 0.
  A paper of 0 is see-through, and spaces are always see-through.

### The map

- `gk_attr(x, y)` gives the attribute at a map pixel. `gk_cell(cx, cy)`
  gives the attribute of a cell.
- `gk_hits(x, y, a)` is 1 when the hero's hitbox, with the frame's top
  left at x, y, touches a cell of attribute `a`. Collisions are made of
  this one call: try the move, and keep it when `gk_hits(..., GK_SOLID)`
  is 0.
- `gk_take(x, y, a, tile)` turns every cell of attribute `a` under the
  hitbox into `tile` and `GK_EMPTY`. It returns how many there were (the
  berries picked).
- `gk_set_cell(cx, cy, tile, a)` changes one cell: a door that opens, a
  bridge that falls.
- `gk_find(a)` finds the first cell of attribute `a`. Its place is in
  `gk_fx`/`gk_fy`.

### Animations, input, sound

- `gk_anim_find("walk")` gives the number of an animation in the `.ani`
  file, or 0xFF if there is none.
- `gk_anim(&p, an)` gives the frame to show now. Call it once a frame
  with a `struct gk_player p` that starts as `{0xFF}`. A change of `an`
  starts the new animation from its first frame.
- `gk_input()` reads the keys and both joysticks:
  - `GK_LEFT RIGHT UP DOWN`: the arrows or the pad;
  - `GK_JUMP`: Space, Z, X, or B and A on the pad;
  - `GK_PAUSE`: P or START;
  - `GK_QUIT`: Esc;
  - `GK_ACTION`: Y, or the key in `gk_action_key`.

  PAUSE, QUIT and ACTION come once for each press.
- `gk_sfx(id)` plays a short sound on PSG voice 0: `GK_SFX_JUMP PICK HURT
  GOAL STEP`. It is silent when Veranda's settings turn sounds off, and it
  follows their volume.

## What it uses

- **VRAM** $02800-$153FF holds the text font, the text map, the tiles,
  the map and the frames. This is the 320 x 240 mode's back screen and
  save-under. The kernel does not draw there while the game runs.
- **Sprites:** VERA's sprites 2-7. Sprite 0 is the pointer and sprite 1
  is the text cursor.
- **RAM banks:** the attributes, one byte a cell (4 KB for 64 x 64). The
  banks come from `BankAlloc`.
- **Main RAM:** in the template, 9.5 KB of code and constants and 2 KB of
  variables (the palette's copy, a file buffer). The template is 26 KB in all.
- **The program** must say `mode = 320x240` in its `app.hdr`.

## In VeraBASIC

VeraBASIC has no words for VERA's layers, so gamekit is C only.
`Berry Hill.bas` in the template plays the same game from the same files
with POKE and PEEK on VERA's registers. It uses a few bytes of machine
code for the joystick and the clock. See the manual's "Your first game".
