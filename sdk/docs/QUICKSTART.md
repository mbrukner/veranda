# Quick start: a Veranda program in C

From nothing to your own program on the X16's desktop: a window, a menu
bar (About, Quit, New, Open, Save), something drawn, the standard Open
and Save dialog and its own icons.

## 1. Install the tools

- **cc65** (the C compiler and assembler for the 6502): version 2.19 or
  later, from [cc65.github.io](https://cc65.github.io) or your system's
  packages. `cl65` must be on the `PATH`. If it cannot find `string.h`,
  set `CC65_HOME` to the folder that holds cc65's `include/` and
  `asminc/` (for example `export CC65_HOME=$HOME/cc65`).
- **Python 3** and **make**. For icons made from a picture
  (`veranda-icon.py`, section 7) also Pillow: `python3 -m pip install pillow`.
- **git**, to get Veranda.
- For `make run` only: **x16emu** and the X16's `rom.bin` (set `EMU` and
  `ROM` to their paths).

## 2. Make the SDK

    git clone https://github.com/veranda-x16/veranda
    cd veranda
    make sdk

`build/sdk` is the SDK: the headers, the library, the tools, the
template and these documents. It does not need the rest of the
checkout: copy it anywhere you like.

## 3. Start a program

    python3 build/sdk/tools/newapp.py "My App"

This copies the template into a new folder `my-app`, puts the name, a
class (`MyApp`) and you as the author into it, and builds `My App.cvt`.
Options: a folder after the name, `--class`, `--author`,
`--description`, `--sdk <folder>`, `--no-build`.

(By hand: copy `build/sdk/template/c` to a folder of your own and run
`make VSDK=<the SDK's folder>` there.)

## 4. What is in the folder

| File | What it is |
|---|---|
| `main.c` | the program, commented: change it |
| `app.hdr` | its header: name, class, version, author, description, screen mode, API level, the icons |
| `icon.txt` | its colour icon, 32 x 32 |
| `small.txt` | its small icon, 16 x 16 (the desktop's list) |
| `icon.pbm` | its black and white icon, 24 x 21 (GEOS's own file icon) |
| `tile.txt` | its tile on the Veranda Look 2 desktop |
| `Makefile` | `make`, `make run`, `make test`, `make clean` |

A Veranda program's `main()` sets things up and **returns**; Veranda
then calls the functions it gave for its menu items, clicks and keys.
`main.c` shows this with comments; [GUIDE.md](GUIDE.md) explains it.

## 5. Build and check

    cd my-app
    make

`make` compiles, packs `My App.cvt` and checks it with
`vpack.py --check`, which says in plain words what Veranda will find:

    My App.cvt:
      ok       name "My App"
      ok       colour icon (32 x 32), 15 tiles
      ok       small icon (16 x 16), 4 tiles
      ok       class "MyApp", version 1.0
      ...
      good: no errors, no warnings

An **error** is something Veranda refuses or reads wrongly (the program
too big for `$0801-$87FF`, an API level newer than Veranda's, an icon in
the wrong place); `make` stops there. A **warning** works but looks
wrong or missing (no author, no colour icon). A **note** is fine and
only worth knowing. You can check any `.cvt`, yours or another's:

    python3 <the SDK>/tools/vpack.py --check "My App.cvt"

It exits with 1 when a file has an error. `make run` starts the program
in the emulator.

## 6. Copy it to the card

Copy `My App.cvt` to the X16's SD card as it is: into a category folder
of `/VERANDA/APPS` (`Office`, `Tools`, `Games` ...) or any folder you
like. Open it from the desktop with a double click. A file it saves (the
template's `.dot` files) goes to `/DOCUMENTS` first.

## 7. Icons

The icons are text files, so any text editor draws them.

**`icon.txt`, the colour icon:** a line `icon <name>`, then 32 rows of
32 characters. `.` is nothing (the desktop shows through), `K` the ink
(the outline and details), and `a` to `o` the icons' 15 colours:

| | | | | |
|---|---|---|---|---|
| `a` white | `b` pale grey | `c` grey | `d` dark grey | `e` sky |
| `f` blue | `g` navy | `h` yellow | `i` amber | `j` brown |
| `k` red | `l` light green | `m` green | `n` lilac | `o` purple |

Lines starting with `#` are comments. Each 8 x 8 square of the icon
with a colour in it uses one of 16 tiles, so any 32 x 32 drawing fits.

**`small.txt`, the small icon:** the same letters, 16 rows of 16. Leave
it out (and its `icon16` line in `app.hdr`) and `vpack.py` makes one
by shrinking `icon.txt`.

**`icon.pbm`, the black and white icon:** a plain PBM picture, 24 x 21:
`P1`, the size `24 21`, then 21 rows of 24 digits, `1` ink and `0`
paper. A PNG of 24 x 21 works too (with Python's Pillow).

**`tile.txt`, the tile:** `colour <name>` (one of paper, chrome,
sidebar, select, title, yellow, red, green, purple, orange, cyan, sky,
sky2, hill, dusk), then 32 rows of 32 characters, `#` ink and `.`
nothing.

Check the colour icons before you build:

    python3 <the SDK>/tools/mkicons3.py check icon.txt small.txt

On the X16 itself, Pixel Editor (Programming) draws the same files.

### Your own icon from a picture

`tools/veranda-icon.py` makes all three icons from any picture: PNG,
JPEG, GIF, BMP, WebP (SVG too, with `cairosvg` installed). It needs
Pillow, Python's picture library:

    python3 -m pip install pillow        (Windows: py -m pip install pillow)

In your program's folder:

    python3 <the SDK>/tools/veranda-icon.py logo.png

writes `icon.txt` (32 x 32), `small.txt` (16 x 16, made from the
picture, not shrunk from the 32 x 32), `icon.pbm` (24 x 21) and
`icon-preview.png`, the three 8 times as big in Veranda's colours, to
look at before you build. The colours are matched to the icons' 15 and
the ink; see-through parts of the picture stay see-through.

- `--fit cover` fills the square and cuts the sides off (default
  `contain`: the whole picture); `--trim` cuts a see-through border off
  first.
- `--dither` mixes colours for photos and gradients; `--outline` draws
  the silhouette's edge in the ink, as Veranda's own icons have.
- Pixel art at 32 x 32 (or 64 x 64, 96 x 96 ...) is kept pixel for
  pixel; a drawing in only the icons' colours comes back exactly.
- `--apply "My App.cvt"` puts the icons straight into a built program
  and checks it (`vpack.py --check`); `--basic` writes VeraBASIC
  `ICON DATA` lines; `--help` lists the rest.

Run it with no arguments (or double-click it) for a small window: open
a picture, see the three icons side by side, try the options, then
*Save icon files...* or *Put into a .cvt...*. To start a new program
with your picture as its icon: `newapp.py "My App" --icon logo.png`.

## 8. A game

```
python3 build/sdk/tools/newapp.py "Fox Trail" --template game
cd fox-trail
make run
```

`--template game` starts from the game template instead: a fox on a
scrolling hillside, with tiles, a hardware sprite, jumping, ladders,
water, berries and a score. It uses **gamekit**, the SDK's game library
([GAMEKIT.md](GAMEKIT.md)). The level and the fox are Pixel Editor's
files beside the program ([PIXELFMT.md](PIXELFMT.md)). Change them on
the X16 in Pixel Editor, or draw them on the PC and convert them with
`tools/veranda-pixel.py`:

```
python3 build/sdk/tools/veranda-pixel.py level my-level.png --attributes my-att.png -o level
python3 build/sdk/tools/veranda-pixel.py sprite my-hero.png --size 16x16 --anim walk:0-3 -o hero
```

Copy the program and its files into one folder on the card. The
folder also has `Berry Hill.bas`, the same game in VeraBASIC. The
manual's lesson "Your first game" goes through it all.

## Next

- [GAMEKIT.md](GAMEKIT.md): the game library's calls.
- [GUIDE.md](GUIDE.md): how a program runs, drawing, menus, icons,
  dialog boxes, files, memory, the interrupt, the clipboard, fonts.
- [API.md](API.md): every call, variable and constant.
- [README.md](README.md): the SDK's folders, memory, C and assembly.
