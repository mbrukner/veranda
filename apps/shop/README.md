# Veranda Shop

Installs, updates and removes Veranda's optional programs, one by one
(DECISIONS V480-V489; the manual's page: docs/manual/Shop.md). All of
them are free.

## Using it

- **The tabs**: All, the catalogue's categories (Games, Music and video,
  Internet, Programming), Installed; **Refresh** fetches the catalogue
  again (F5).
- **The list**: each program with its version, its size and what the
  card has (Not installed, Installed, Update ready, Partly installed),
  and the first line of what it is. Click one for its page.
- **A program's page**: what it is, what it needs, what the card has,
  its files; **Install** or **Update** (I), **Remove...** (R), **Back**
  (Esc); for an installed program with settings or examples, the box
  **Also remove its settings and documents**.

## How it works

- **The catalogue**, `SHOP.LST` (tools/mkshop.py from tools/shop.def;
  its format: docs/SHOP.md), from Veranda Update's source (its
  `UPDATE.CFG`, only read here): GitHub's
  `releases/latest/download/SHOP.LST` (the Test channel:
  `releases/download/test/SHOP.LST`) or the PC's `/SHOP.LST`. The one
  fetched last is kept in `/VERANDA/.SYSTEM/SHOP.LST`; before any, the
  package's `/VERANDA/SHOP.LST`. At the start the card is looked at
  first (each file's size: the list is known at once), then the catalogue
  is fetched; the CRC-32 of each file of the right size is read in the
  background (Install reads its own program's first); a catalogue the same as the one
  shown (its build, date and tag) is not read again.
- **Install / Update**: each file the card lacks, or has another of,
  fetched to `/VERANDA/.SYSTEM/SHOPDL/DL.TMP` (the SDK's vrhttp.c:
  Veranda Update's HTTP), its CRC-32 computed as it comes, its size and
  CRC-32 checked, then named after its asset; a file fetched whole
  before is kept and not fetched again. A dropped connection, Esc, a
  404, a wrong size or CRC-32: the card as it was. When every file is
  there, `SHOPDL/SHOP.ON` lists the moves (written as SHOP.NEW, renamed
  when whole), then each: the card's version to `SHOPDL/B<n>.OLD`, the
  new one into place (a rename, or a copy to UP.TMP read back, then
  renamed). Each step looks before it moves: a swap cut short by the
  power is finished at the next start; a step that fails puts back the
  ones before. Then SHOPDL is removed. A doc-sample (an example in
  /DOCUMENTS) is written only by Install and only when missing. The
  card needs room for the files and 64 KB more. Refused while Veranda
  Update's own swap is not finished (`.SYSTEM/UPD/SWAP.ON`).
- **Remove**: the program's own files (its list's); its doc-samples and
  `data` paths (settings, a documents folder) only with the box ticked;
  its pins taken off the dock (the desktop's `SHELL.DSK`: V501).
- **Pictures** (V502): a program's page fetches its picture (the
  catalogue's `shot` line: tools/mkshot.py's VSH1, 160 x 120, 1 bit)
  into a RAM bank of its own and draws it at the bottom right.
  A program put aside (Alt+Tab) is neither removed nor updated.
- **Offline**: the list kept is shown with "Offline (why)"; Remove works.
- **The desktop**: quitting (Ctrl+Q) goes back to it, which reads
  `/VERANDA/APPS` again: a program installed is in the Apps window.

**Security:** the modem makes the TLS connection to GitHub (Zimodem's
`ATCS`). Stock Zimodem and Veranda Zimodem 1.0 do not check the
certificate; [Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem)
1.1 and later do, and a connection whose certificate is refused stops with
"the modem refused the secure connection (TLS)". Each file's CRC-32 in the
catalogue (which came over the same connection) catches a cut or garbled
transfer, not a forged one; with an unchecked certificate it is the only
check.

## Building

    make SDK=../../build/sdk           # Shop.cvt
    make test SDK=../../build/sdk      # the test build (gate shop)

Main RAM: `main.c` (the overlays' wrappers, the tables' banks, the
menus), the SDK's `src/net/vrhttp.c` (with `-DHTTP_NUM=ui_num`) and
`src/pic/crc32.s`, vrnet and sysui; overlay 1 (appBank) `job.c` (the
card, the catalogue's fetch, Install's fetches; `hurl`); overlay 2
`cat.c` (the catalogue, the settings); overlay 3 `ui.c` (the window);
overlay 4 `swap.c` with the SDK's `src/net/vrcard.inc` (the moves,
Remove, the room). RAM banks: the overlays' 4, the programs' 1, the
files' 2, the texts' 2, the CRC table's 1, the journal's 1, a program's
picture 1 (V502), vrnet's 2
while the modem is on. Its gate: `tools/gate_shop.sh`.

MIT licence (see LICENSE).
