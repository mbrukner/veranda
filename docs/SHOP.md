# Veranda Shop's catalogue

Veranda Shop (`apps/shop`) installs, updates and removes Veranda's
optional programs. It reads one plain-text file, **`SHOP.LST`**, the
catalogue. This page describes that file, how a release makes it, and
how other developers' programs can be added to it later.

## Where the catalogue comes from

- **A release.** `tools/mkshop.py make` writes it from `tools/shop.def`
  (the programs, written by hand) and a package from `tools/mkdist.sh`
  (each file's size and CRC-32; a program's version from its `.cvt`).
  `tools/mkrelease.py` adds the release's tag and publishes it twice: as
  the asset `SHOP.LST` (what the X16 fetches) and as the file
  `VERANDA/SHOP.LST` (what a card keeps for when it is offline). Every
  file of every program is an asset of the same release, named by its
  CRC-32 (`<crc32>.bin`), as Veranda Update's files are.
- **On the X16** the Shop fetches it from the source Veranda Update
  uses (`/VERANDA/.SYSTEM/UPDATE.CFG`):
  - GitHub, the Stable channel:
    `https://github.com/<repo>/releases/latest/download/SHOP.LST`
  - GitHub, the Test channel:
    `https://github.com/<repo>/releases/download/test/SHOP.LST`
  - a PC on the home network: `http://<host:port>/SHOP.LST`
    (`tools/update_server.py`, from the package's `VERANDA/SHOP.LST`)
  The one fetched last is kept as `/VERANDA/.SYSTEM/SHOP.LST`.

## The format

Plain text, ASCII, LF line ends, one item a line, 127 characters a line
at most. A word, a space, the rest:

    VERANDA-SHOP 1                       the format and its version
    build <id> <date>                    the build it was made with (YYYY-MM-DD)
    tag <tag>                            a release's: the tag its files are under
    category <id> <name>                 a tab of the Shop, in order (before the
                                         programs; 6 at most; id a-z, name 23)
    program <id>                         a program's entry starts (a-z 0-9 -, 15)
    name <text>                          as the Shop shows it (31)
    version <text>                       (15: letters, digits, . + - _)
    in <category id>                     (one the list does not name: under All only)
    by <text>                            its author (31)
    size <bytes>                         its files' bytes together (the X16 adds
                                         them up itself)
    package main                         (optional; V1014) the program is in the
                                         main package too: its files stay there
                                         and are Veranda Update's file lines,
                                         not opt (the X16 skips the word)
    about <text>                         what it is: 1-4 lines of 76, together
    needs <text>                         what it needs beyond Veranda: 0-3 lines of 76
    data <path>                          0-4: its settings and documents, deleted
                                         only when the user ticks "Also remove its
                                         settings and documents" (a folder: "/" at
                                         its end)
    base <url>                           (optional, before its files) the folder its
                                         assets are in, "https://.../" or "http://
                                         .../": another release's download folder
    file <size> <crc32> <kind> <min> <asset> <path>
                                         a file, as in Veranda Update's UPDATE.LST:
                                         the first one is the program itself
    shot <size> <crc32> <asset>          (optional) its picture for its page, an
                                         asset like a file's (8000 bytes at most);
                                         a bad shot line is only not shown
    end <programs> <files>               (a list cut short has none and is refused)

The `file` line's fields: the size in bytes; the CRC-32 (zlib's) as 8
lower-case hex digits; the kind (`app`, `font`, `help`, `wallpaper`,
`pc`, `doc-sample`); `min`, the oldest Veranda build date the file may
go on (`-`: any; the card's is in its `VERANDA/UPDATE.LST`); the asset's
name (letters, digits and `.`, 13 at most); the path from the card's
top (spaces allowed: the rest of the line).

A word the Shop does not know is skipped (a later format's), so the
format can grow without breaking older Shops.

### What the X16 refuses

The whole list is refused, and the one kept before is used, when:

- a file's path is not under `VERANDA/` or `PC/` (`DOCUMENTS/` only for
  a `doc-sample`), has a folder starting with `.`, `..`, `//`, a `*.CFG`,
  a character CMDR-DOS takes as a separator (`" * ? : = ,`), or is a
  system file, `VERANDA/UPDATE.LST`, `VERANDA/SHOP.LST`, Veranda Shop
  or Veranda Update;
- a `data` path is not one name in `VERANDA/.SYSTEM/` (a file or a
  folder) or a path in `DOCUMENTS/`;
- a program lacks its name, version, about line or files, or its first
  file is a `doc-sample`;
- there are more than 40 programs or 160 files, or the end line does
  not count them;
- a `base` is not `http://` or `https://`, does not end in `/`, or comes
  after the program's files.

`tools/mkshop.py` refuses the same, and more: a file named by two
programs, a program's file that the package lacks.

### An example

    VERANDA-SHOP 1
    build 5d377ec 2026-11-30
    tag v1.0.6
    category games Games
    category internet Internet
    program pinball
    name Lighthouse Pinball
    version 1.0
    in games
    by Marcin Spoczynski
    size 77216
    about An original pinball table in full colour: a harbour at night with a
    about lighthouse, a ferry ramp and fog banks. The flippers on the Shift keys.
    data VERANDA/.SYSTEM/Lighthouse Pinball Scores
    file 77216 ad989d9b app - ad989d9b.bin VERANDA/APPS/Games/Lighthouse Pinball.cvt
    end 1 1

### A program's picture

`tools/shop.def`'s `shot tools/shots/<id>.vsh` names it; `tools/mkshot.py`
makes those files from 640 x 480 emulator screenshots (the manual's and
the site's, listed in its `SOURCES`; `mkshot.py all` makes them again,
`mkshot.py check` checks them, `mkshot.py png` shows one). The format,
VSH1: `"VSH1"`, the width in bytes (20), the height (120), two zero
bytes, then the rows of 160 x 120 pixels at 1 bit a pixel (a set bit
dark), packed as one stream: a byte n below 128 and n + 1 bytes as they
are, or a byte n of 128 or more and one byte repeated n - 126 times. A
picture is about 0.5-2.5 KB.

`mkshop.py make` copies each into the package's `SHOP/SHOTS/<asset>`
(not a card file: Veranda Update's manifest leaves that folder out);
`mkrelease.py` publishes them as assets of the release beside the
programs' files, and `update_server.py` serves them to the PC source.
The X16 fetches a program's picture into one RAM bank of its own when
its page opens (the catalogue came; nothing else fetching), checks its
size and CRC-32 and draws it at the page's bottom right (inverted in
dark mode); Install, Refresh and the card's look stop a picture that
is coming, which comes again when the page is shown.

## What the Shop does with it

- **What the card has:** each file compared with the list (its size,
  then its CRC-32 read whole); a `doc-sample` only looked for. A program
  whose first file is missing is *not installed* (or *partly installed*
  when some of its other files are there); one whose files are all the
  list's is *installed*; one with a file changed or missing has an
  *update*.
- **Install and Update:** each file it needs fetched from
  `<base><asset>` (or the release's `.../releases/download/<tag>/<asset>`),
  to `/VERANDA/.SYSTEM/SHOPDL/DL.TMP`, its size and CRC-32 checked,
  then named after its asset there; when all have come, `SHOPDL/SHOP.ON`
  lists the moves, the card's older file goes aside and the new one
  into place (a rename, or a copy read back before it gets its name),
  and SHOPDL is removed. A `doc-sample` is written only when the card
  does not have it, and only by Install. A swap cut short is finished
  at the next start from `SHOP.ON`.
- **Remove:** the program's files are deleted; its `doc-sample` files
  and `data` paths only when the user ticked the box. Each of its
  `.cvt` files is unpinned from the dock: the desktop's desk file
  (`/VERANDA/.SYSTEM/SHELL.DSK`, versions 2-4) loses the pins of that
  name (in any folder, any case), and the desktop shows the dock
  without them when it starts again.
- **Veranda Update** lists the optional programs' files in its
  `UPDATE.LST` as `opt` lines (`tools/mkmanifest.py`): it brings each up
  to date only on a card that has it, and never adds one. An Update from
  before the Shop skips those lines. A program marked `package main`
  (V1014: the FujiNet games) is the exception: in the main package too,
  its files are ordinary `file` lines, so Update adds them to a card
  that lacks them, even after the Shop removed them.

## Programs of other developers (later)

The catalogue is ready for programs that are not Veranda's own: a
program's `base` line names the release its files are in, so its entry
can live in a catalogue made elsewhere. The plan, not built yet:

1. A catalogue repository (for example `veranda-x16/shop`) with one
   entry file a program (`entries/<id>.txt`: the words above, with its
   `base` and its `file` lines, sizes and CRC-32s of its own release),
   added by pull request. A check on each pull request fetches the
   entry's files from its `base`, checks every size and CRC-32 (and a
   SHA-256 the entry may add as a later word), checks the rules above
   and the licence, and fails otherwise.
2. A release of that repository publishes the joined `SHOP.LST`.
3. The Shop reads it beside Veranda's own (a later `SHOP.CFG` naming
   the catalogues; their programs under their own tabs).

Until then, only Veranda's own programs, from Veranda's releases, are
in the Shop.
