# Your first game

This lesson makes a small scrolling game for Veranda: a fox who walks,
jumps, climbs ladders, swims and picks up berries on a hillside. You
start from the SDK's **game template**. You change its rules, draw your
own level and hero, and put the game on the X16. The same game is also
there in VeraBASIC.

![Berry Hill, the game template: the fox at the start, the score at the top](img/game-start.png)

## What you need

- A PC (Linux, macOS or Windows) with **cc65**, **Python 3** and
  Veranda's SDK. In a Veranda checkout, `make sdk` makes the SDK in
  `build/sdk`. The SDK's [quick start](../../sdk/docs/QUICKSTART.md)
  explains how to install them.
- **Pillow** for drawing on the PC (step 5): `python3 -m pip install pillow`.
- The X16 emulator for `make run`, or an SD card for a real X16.

On the X16 itself you need nothing more. The built game, its files and
the BASIC version are in `/DOCUMENTS/Game Kit`, and
[Pixel Editor](Pixel-Editor.md) changes the level and the fox.

## 1. Make the game

```
python3 build/sdk/tools/newapp.py "Fox Trail" --template game
```

This makes a folder `fox-trail` and builds `Fox Trail.cvt` in it. The
folder holds:

| File | What it is |
|---|---|
| `main.c` | the game: the rules, the score, the loop |
| `app.hdr` | the name, the class, the icons, `mode = 320x240` |
| `level.til .pal .map .att .mhd` | the hillside: tiles, colours, map, what each cell is |
| `hero.spr .pal .ani` | the fox: frames, colours, hitbox, animations |
| `Berry Hill.bas` | the same game in VeraBASIC (step 7) |

The game is built on **gamekit**, the SDK's game library. gamekit
loads the files, scrolls the map, moves the sprites, reads the keys and
the joystick, and plays the sounds. Its calls are in
[docs/GAMEKIT.md](../GAMEKIT.md).

## 2. Play it

```
cd fox-trail
make run
```

The emulator starts Veranda with the game, as if you had opened it from
the desktop.

| Key | |
|---|---|
| Left, Right | walk |
| Space, Z, X or Up | jump |
| Up, Down | climb a ladder |
| P | pause, and go on |
| Esc | back to the desktop |

A SNES-style pad in either joystick port works too: the D-pad walks, B or A
jumps, START pauses.

Pick up the berries, mind the thorns (they send you back to the start)
and find the fox's den at the far right. Water slows your fall. To get
out of a pond, jump from its bottom.

![Paused in the pond: one berry picked up](img/game-pond.png)

## 3. Change the rules

The rules are at the top of `main.c`:

```c
#define WALK      2     /* pixels a frame, walking and climbing */
#define JUMP      72    /* the jump's first speed up (30 pixels high) */
#define GRAVITY   5     /* added to the speed down each frame */
#define FALL      64    /* the fastest fall: 4 pixels a frame */
#define SINK      16    /* ... in water: 1 pixel a frame */
#define BERRY     10    /* points a berry */
```

Speeds are in 16ths of a pixel a frame, and there are 60 frames a
second. Make `JUMP` 96 and the fox jumps about twice as high. Then
`make run` again.

A frame of the game is the function `move()`. It works in four steps:

1. It reads the keys (`gk_input`).
2. It tries each move, and keeps it when `gk_hits(x, y, GK_SOLID)` says
   the hitbox does not touch a wall.
3. It picks berries up with `gk_take`.
4. It sets the camera and the fox's sprite.

Things to try:

- Give a second hero to the second joystick.
- Make thorns cost points instead of sending the fox home.
- Use attribute 8 for a spring that throws the fox up. Paint it in Pixel
  Editor, test it with `gk_hits(x, y + 1, 8)`, and set `vy = -120`.

## 4. Change the level in Pixel Editor

On the X16, open `level.til` in [Pixel Editor](Pixel-Editor.md) from
the game's folder. The map and its attributes come with it.

- **M** shows the map. Paint with the tiles in the preview.
- **A** paints **attributes**: what a cell is to the game. They are 0
  empty, 1 solid, 2 ladder, 3 hurt and 4 water, as Pixel Editor names
  them. The template adds 5 berry, 6 goal (the den) and 7 start (where
  the fox starts). A cell can look like anything; only its attribute
  decides what it does.
- **F5** (Try it) runs your map at once with the fox.
- **File > Save** writes the files back. Start the game again to play
  your level.

Open `hero.spr` the same way to redraw the fox. Its animations, `idle`,
`walk` and `jump`, are in the **Frame** menu. **Image > Draw the
hitbox** sets the part of the fox that bumps into things.

## 5. Draw on the PC

You can also draw the level as one big picture in any paint program.
`veranda-pixel.py` in the SDK's tools cuts it into tiles and writes
Pixel Editor's files:

```
python3 build/sdk/tools/veranda-pixel.py level my-level.png \
    --attributes my-level-att.png \
    --names 5=berry,6=goal,7=start -o level
python3 build/sdk/tools/veranda-pixel.py sprite my-fox.png --size 16x16 \
    --anim idle:0-1:3 --anim walk:2-5:12 --anim jump:6 -o hero
```

- **The level picture** is cut into cells of 8 x 8 pixels (`--size
  16x16` for bigger tiles). Each different cell becomes a tile, and a
  cell that is another one flipped is kept once. Its colours are fitted
  to 16 (`--colours 256` keeps up to 256).
- **The attribute picture** has a pixel for each cell, or is the size of
  the level. White is empty, black solid, green ladder, red hurt, blue
  water, yellow 5 (berry), magenta 6 (goal) and cyan 7 (start).
  `--legend` sets other colours.
- **The sprite sheet** holds the frames left to right, then the next
  row. See-through pixels stay see-through. The hitbox is found from the
  frames (`--hitbox` sets it).
- `--preview` also writes a PNG of what the X16 will show.

Copy the files over the template's and `make run`.

## 6. On the X16

Copy the game's `.cvt` and its files into one folder on the SD card,
for example `/DOCUMENTS/Fox Trail`. Then open the game there. The game
reads its files from its own folder. Double-clicking a `.mhd` level opens
the game with that level.

## 7. The same game in VeraBASIC

`Berry Hill.bas` is the same game in [VeraBASIC](VeraBASIC.md). Open it
in VeraBASIC from the game's folder and choose **Run** (Ctrl+R). It reads
the same files, so a level you change in Pixel Editor plays in both.

![Berry Hill in VeraBASIC: the same hillside, the fox in the pond](img/game-basic.png)

VeraBASIC has no words for VERA's tile layers and hardware sprites, so
the program writes to VERA's registers itself with `POKE` and `PEEK`:
the layer's map and tiles, the scroll, the sprite's place and frame.
A few bytes of machine code read the joystick and the clock through
the X16 ROM.
The comments in the program explain each register.

BASIC is slower than C. The C game draws 60 frames a second; the BASIC
one draws about 15. It moves the fox by the time that has passed, so
the fox walks and jumps at the same speed in both. For a bigger game,
start from the C template.

## Next

- [docs/GAMEKIT.md](../GAMEKIT.md): every gamekit call.
- [docs/PIXELFMT.md](../PIXELFMT.md): Pixel Editor's file formats.
- [For developers](For-developers.md): the SDK, the API, the tools.
