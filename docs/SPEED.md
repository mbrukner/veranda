# Veranda: speed measurements

How fast the desktop and the kernel are in the emulator, how to measure
them again, and what changed in 1.0.9 (DECISIONS V920-V925) and 1.1.0
(V980-V987 and V1020-V1031, at the end).

All times are x16emu's cycle counter at 8 MHz (8,000 cycles a millisecond),
R49's ROM, 512 KB of banked RAM, the card image built from the 1.0.9 test
package (pkg-1.0.9-test-ae32b36). They are emulator times: the SD card's
own timing on a real X16 is different, so file-heavy rows (loads, folder
reads) will not match a real machine; the drawing rows should be close.

## How to measure

| Script | What it prints |
|---|---|
| `tools/speed_bench.sh [<out>]` | Part 1-2: a desk accessory and back, folders in window 0, a program quitting to the desktop (with and without the kept copy, V561), Alt+Tab to the desktop and back; `STAGES=1` adds the desktop start's stages. Part 3 (skip with `NOIO=1`): file calls in microseconds. Builds a bench kernel (`KBUILD_DEFS=BENCH`) and shell (`-DBENCH`) that print `@<letter><4 hex bytes>` marks |
| `tools/speed_launch.sh [<out>]` | One emulator run a program (`BENCHLAUNCH=0..7`: Edit, Write, Calc, Paint, Colour Paint, Composer, Gemini, Preferences): the desktop starts it, time to its first idle pass, split into the load and its own start |
| `tools/speed_ui.sh [<out>]` | Gate shell's speed session alone (tests/shell_speed_script.py): window select, open, move, close, resize, front, list view, header sort, scroll, icon view, zoom, page |
| `tests/speed_prof.py` | Two `-memorystats` runs diffed: which ROM and kernel code ran most between them (the profiles behind the findings below) |

Do not edit `shell/` or `kernel/` while a measurement runs: the scripts
build from the working tree.

## Before and after (1.0.9)

Before: main ae32b36 with only the bench repairs (V920). After: this
branch. Milliseconds.

| What | Before | After |
|---|---:|---:|
| a program quits: the desktop again (the load + its start) | 1,748 (212 + 1,536) | 1,707 (172 + 1,535) |
| the same without the kept copy | 1,942 | 1,902 |
| Alt+Tab: the desktop (put aside 662) | 2,444 | 2,404 |
| Alt+Tab back: the program again | 408 | 368 |
| a desk accessory and back, first / again | 3,780 / 2,739 | 3,756 / 2,719 |
| window 0 shows APPS | 817 | 798 |
| one of its folders (Internet, 8 programs) | 979 | 951 |
| /DOCUMENTS again | 598 | 588 |
| Veranda Edit starts | 1,055 | 1,007 |
| Veranda Write starts | 2,902 | 2,853 |
| Veranda Calc starts | 2,954 | 2,906 |
| Paint starts | 936 | 888 |
| Colour Paint starts | 1,500 | 1,453 |
| Veranda Composer starts | 4,342 | 4,296 |
| Veranda Gemini starts | 1,493 | 1,445 |
| Preferences starts | 2,104 | 2,097 |
| SetVideoMode's clear of both screens (gate fx) | 53.8 | 14.3 |
| window ops (speed_ui: open 490, move 435, close 505, resize 814, zoom 976) | | the same |

What made the difference:

- **SetVideoMode clears with VERA FX** (V921): 32-bit cache writes, 4
  bytes a write, instead of one byte a write: about 40 ms less for every
  mode set, which every program start, quit and Alt+Tab does.
- **Fewer CD commands** (V922): the shell no longer goes back to its
  folder between steps that go to the same place next (a window's folder
  that is already current, the recent list's read while a program
  starts, programs in /VERANDA/APPS), and the trash path is found once a
  shell start (V923). Each CD is 4-15 ms in the emulator, more on a slow
  card; 10-30 ms less on folder opens.

A faster kernel moves timing. Gate web caught one case: Veranda Web left
a red Stop button after a picture's full view (V925, fixed in the app).

## Where the time goes (findings)

- **Loading is the SD card**: about 11 ms a KB. For Write, the ROM's
  sdcard_read_sector takes 567 ms and x16_banked_copy 308 ms of its 1.8 s
  load. Writes during a start (the desk and recent files) cost about
  107 ms of sector writes.
- **A desktop start sends about 22 CDs**; ChDir costs 4 ms (/DOCUMENTS)
  to 15 ms (/VERANDA/.SYSTEM), FOpen+FClose 12 ms, GetFHdrInfo 15 ms.
- **The desktop start is 1.5 s**, of which the redraw is 770 ms (window
  frames, icons, names: bank G's span fills and WPutString), the pins'
  icons 315 ms (6 pins: each a file open and a 508-byte read plus its
  colour icon), the picture's file and the wallpaper 176 ms.
- **Window operations** are drawing-bound (0.4-1 s); the kernel's text and
  span paths are already in bank G, which has no free space.

## Considered and left

- **The desktop kept whole across Alt+Tab** (the shell put aside like a
  program): about 0.66 s more on every program start, and the kernel has
  no space for it. The kept copy (V561) already skips the shell's load.
- **MACPTR with a = 0** (let the ROM pick the block size): 8-28 ms less a
  launch, not worth a change in the load path.
- **Lending banks before the first desk accessory** at 512 KB: the first
  one's pack fails once (about 1 s); a threshold would depend on the card,
  and gate wall expects no lending.
- **A same-folder check in the kernel's ChDir**: kCwd is not kept for every
  path (programs can send CD themselves), so a skipped CD could be wrong.
- **Faster redraws**: the hot spots (fb_span_off, WPutString) are in bank G,
  which is full; a later pass needs bank space first (the optimisation
  queue's far-call stubs).

## 1.1.0: the desktop's start after a program (V980-V987)

The goal was the 1.5 s from a program's end to the desktop. Same bench
as above, but the card is built from pkg-1.0.9-test-dfdd6c0 (the package
of main dfdd6c0); before and after were measured on that card the same
day. Milliseconds.

| What | Before (dfdd6c0) | After |
|---|---:|---:|
| a program quits: the desktop again (the load + its start) | 1,710 (172 + 1,538) | 1,702 (172 + 1,530) |
| the same without the kept copy | 1,904 | 1,896 |
| Alt+Tab: the desktop (put aside 662) | 2,407 | 2,399 |
| Alt+Tab back | 368 | 368 |
| a desk accessory and back, first / again | 3,757 / 2,719 | 3,757 / 2,719 |
| window 0 shows APPS / Internet / /DOCUMENTS | 798 / 952 / 589 | 798 / 952 / 588 |
| start stage: the menus (the test hook and the menus' widths) | 50 | 44 |
| start stages unchanged: front window 6, desk file 56, picture's file 98, wallpaper 79, pins' icons 317, folders 74, menu bar 36, redraw 770, start request 30 | | the same |
| window ops (speed_ui: open 490, move 435, close 505, resize 814, zoom 976) | | the same (not touched) |

What changed (in the shell; main RAM untouched):

- **The menus' widths** (V980): look3_menus asked the kernel for the
  width of every character of every menu text, a far call each; now each
  character once, kept in buf while the menus are laid out: 6 ms.

### Where the start's 1.5 s goes (dfdd6c0)

The card's calls of one start, in order (`-DBENCHCD`, a bench-only
wrapper, not kept): about 25 CDs and 12 opens, 0.6 s of the start.

| Stage | ms | What it is |
|---|---:|---|
| test hook + menus | 39 | CD /, SHELL.TST looked for, CD back; the menus' widths |
| desk file | 58 | CD .SYSTEM, MODS.CFG, SHELL.DSK, CD / (window 1's folder checked), CD back |
| picture's settings | 24 | CD .SYSTEM, WALLPAPER.CFG, CD back |
| picture's file | 76-98 | its .cvt read into banks |
| wallpaper | 79 | its tiles to VRAM, the chrome's art, palettes |
| pins' icons | 317 | per pin: CD to its folder (12-14), open and 508 bytes (15), colour icon (seek and read), close: ~50 each |
| folders | 69-74 | CD, /DOCUMENTS' long listing and info blocks |
| redraw | 728-770 | trash look (CD .SYSTEM, CD back, CD TRASH, CD back: 43), then drawing: bank G's span rows (fb_span_off ~105 ms, ~1,900 rows), WPutString ~76 ms, the shell's C, colours |
| start request | 30 | CD .SYSTEM, START.REQ looked for, CD back |

Other costs found: cc65's memcpy copies about 32 KB a start (bget/bput of
pins, entries, icons: ~31 ms); the loader clears every overlay's bank
after its bytes at every start (V260's Clr, a BankCopy that carries one
zero forward: about 18 cycles a byte, ~12.7 KB, ~29 ms).

### Room (the reason most of this stayed)

Kernel (release build, free bytes): bank G 3 usable (the last 194 bytes
are IDX_COPY's), G2 21, T 38 (RBIMG fixed at $BC00), C 24, F 3, W 0,
S 33, U 0, X 0, P 48; the resident core 9; JUMPTAB 2. Shell overlays
(bench build): 1: 4, 2: 128, 3: 5, 4: 6, 5: 162, 6: 66 (after V980),
7: 14, 8: 137, 9: 7, 10: 84, 11: 0, 12: 9, 16: 17, 17: 42 before its
small icons, 19: 4; main RAM a few bytes (V981's longer start overflowed gate start's SPLSHOT shell by 3).

### Tried and left (measured)

- **No CD for the front window at the start** (V981): dir_read leaves
  its folder current, so shell_front's ChDir is the same CD again: 6 ms,
  but the copy of the path in its place made main RAM 3 bytes too full
  in gate start's SPLSHOT shell. Left.
- **The start's card calls in a new overlay 20** (V983): pins in the
  folder of the pin before read without a CD again, the trash looked for
  at /VERANDA/.SYSTEM/TRASH first, START.REQ looked for through its path
  (VR_DATAPATH) instead of CD there and back; pins_icons and trash_full
  moved there for room. With V980-V981 the start went 1,527 to 1,501 ms
  (pins 317 to 304, a start request 30 to 22, the trash's look one CD
  less, two with a trash folder). But a new record costs the loader's
  clear of its bank tail at every start, kept copy or not: the load 172
  to 187 ms. A program's end 1,699 to 1,688: 11 ms, and the desktop takes
  one bank more (one less for desk accessories at 512 KB). Left.
- **The screen from a bank copy instead of the redraw** (V984): the redraw
  is not only pixels. A run that compared RAM before and after it
  (`-DBENCHSIDE`) found it changes 4 data banks (the icon caches), the
  BSS of overlays 7-12 and 16, main RAM's BSS, kernel state and VRAM's
  tiles. Skipping it would leave the shell's state behind the screen; a
  copy of everything is about 14 banks. A redraw that only computes
  (no drawing) saves about 130 ms.
- **Kernel fast paths for rectangles and text** (V985): rows wholly
  inside the clip skipping the clip, narrow and wide rectangles each
  their own loop, a middle part through the FX cache: about 130 bytes
  over bank G's room, and bank T would overflow RBIMG. Not built.

### What would cut it (each needs a decision; all three done in pass 3 below)

- **An 11th kernel bank** (programs get one bank less, 43 to 42 at
  512 KB): room for V564's row loop (the FX cache on across rows, edge
  masks: about 50 ms a redraw, more for window moves and zooms) and
  glyph fast paths.
- **A card-change count in bank F** (writes, deletes, renames, commands)
  and the desktop's pins' icons kept with the kept copy (V564's idea):
  the pins' 317 ms and the picture's 98 ms not read again when nothing
  changed. Bank F has 3 bytes.
- **The loader's tail clear done as a fill** (a bank fill in the core):
  about 25 of its 29 ms every start, and it would make a new shell
  overlay (above) cost nothing at the start.

## 1.1.0, pass 3: the card-change count, the pins kept, the fill, bank GF (V1020-V1031)

The three things above, done. Same bench and card (pkg-1.0.9-test-dfdd6c0),
before = main dfdd6c0 as in the tables above, after = this pass.
Milliseconds.

### 512 KB (bank GF off: the rectangles are bank G's)

| What | Before | After |
|---|---:|---:|
| a program quits: the desktop again (the load + its start) | 1,702 (172 + 1,530) | 1,423 (175 + 1,248) |
| the same without the kept copy | 1,896 | 1,617 |
| Alt+Tab: the desktop (put aside 662) | 2,399 | 2,121 |
| Alt+Tab back | 368 | 370 |
| a desk accessory and back, first / again | 3,757 / 2,719 | 3,736 / 2,697 |
| window 0 shows APPS / Internet / /DOCUMENTS | 797 / 952 / 588 | 798 / 953 / 588 |
| start stage: the pins' icons | 317 | 86 |
| start stage: the redraw | 769 | 725 |
| start stage: a start request | 30 | 21 |
| window ops (speed_ui: open, move, close, resize, zoom) | 489, 435, 505, 814, 976 | 489, 434, 504, 813, 976 |
| program starts (speed_launch: Edit, Write, Calc, Paint, Composer) | 1,238, 2,853, 2,906, 888, 4,293 | 1,233, 2,847, 2,885, 887, 4,290 |

### 2 MB (bank GF on)

| What | Before | After |
|---|---:|---:|
| a program quits: the desktop again (the load + its start) | 1,714 (174 + 1,540) | 1,405 (177 + 1,227) |
| Alt+Tab: the desktop | 2,424 | 2,114 (put aside 675) |
| Alt+Tab back | 368 | 370 |
| a desk accessory and back, first / again | 2,069 / 1,965 | 2,072 / 1,965 |
| window 0 shows APPS / Internet / /DOCUMENTS | 800 / 954 / 590 | 776 / 931 / 566 |
| start stage: the pins' icons | 316 | 86 |
| start stage: the redraw | 769 | 696 |
| window ops (speed_ui: open, move, close, resize, zoom) | as 512 KB | 473, 421, 492, 784, 921 |
| program starts (speed_launch: Edit, Write, Calc, Paint, Composer) | 1,243, 2,867, 2,227, 898, 4,302 | 1,242, 2,862, 2,209, 897, 4,167 |

What changed:

- **cardChanges** (V1020): the kernel counts the card's changes since it
  started (`$89FE`, after the jump table: api/veranda.api). Bank F adds 1
  for every file opened to be written and every command that changes
  the card (scratch, rename, make or remove a folder), through any of
  the kernel's file calls, Alt+Tab's task files included. Not counted:
  files written by name (no path) while the current folder is
  /VERANDA/.SYSTEM itself, the desktop's own RECENT and SHELL.DSK. A
  program that writes through the ROM itself adds 1 (the API says so;
  the kernel cannot see it). Room in bank F came from moving Hex8 to
  bank P and sharing the "x:" prefix code (V1021).
- **The pins kept** (V1024, V1026): the kept desktop's first bank is
  free from DK_SPARE ($A400). The shell keeps each pin's entry there (the
  pin, the bytes of its file it reads, its colour icon) with cardChanges.
  At the next start, while the count is the same, a pin whose entry
  holds the same pin is not read again, nor its colour icon. The kernel
  zeroes the mark when the desktop comes from the card. 317 to 86 ms.
- **The trash and START.REQ** (V1027): the trash's "anything in it?"
  kept with the count too (the redraw's 43 ms look, once); START.REQ
  looked for through its path (VR_DATAPATH), the CD there and back only
  when there is one.
- **The loader's fill** (V1022): the overlay banks' tails zeroed by the
  ROM's memory_fill (about 11 cycles a byte, BankCopy carried a zero at
  about 18). It paid for a new shell record 20 (V1024's code), whose bank
  tail is cleared at every start too: the load 172 to 175 ms. V1025 took
  the loader's extra bank for the last record's padding away when the
  padding fits, so record 20 costs the desktop no bank.
- **Bank GF** (V1030): an 11th kernel bank, at 1 MB or more only. It
  holds bank G's rectangle and row code again (the same sources, `-D
  FASTG`) with two row loops of its own: a fill's rows and a recover's
  or imprint's rows, each row set up once instead of going through
  fb_span_off's general path. The loader puts it in the top bank and
  points the eight rectangle and row stubs at it (DispF). The redraw 725
  to 696 ms, window operations 2-6 % faster. Text (WPutString) is still
  bank G's: its font tables are copied into bank G (IDX_COPY), so moving
  it needs bank T to write both banks.

### The RAM rule for bank GF

Bank GF is loaded when the machine has 128 banks or more (1 MB, 2 MB):
programs there have at least 107 banks and lose one. At 512 KB they keep
their 43 and the kernel works as before. The loader decides once, from
MEMTOP's bank count (after Veranda kept in memory, from the descriptor
the exit left), before the kernel starts. Both paths are tested by gate
rects (tools/gate_rects.sh): the same drawing at 512 KB, 1 MB and 2 MB,
the same sums of both screens, and WRectangle's stub checked to go to
bank G's dispatcher at 512 KB and to DispF above.

### What the count does not see

A program that writes through the ROM without adding 1 to cardChanges,
or a card changed for another while a program runs: the desktop would
show the pins it kept. Writes by name in /VERANDA/.SYSTEM itself are not
counted by design; nothing the desktop keeps lives there (the trash is a
folder below it, START.REQ is always looked for).
