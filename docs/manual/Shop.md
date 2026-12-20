# Veranda Shop

Veranda Shop installs, updates and removes Veranda's **optional
programs**, one by one. Everything in it is free: "Shop" is just its
name. Version 1.0.

The main Veranda package has the desktop and the everyday programs.
The bigger and more specialised ones are in the Shop:

| Category | Programs |
|---|---|
| Games | Lighthouse Pinball, Harbour Walls, Solitaire, geoChess, FujiNet games (Veranda Games Lobby, Five Card Stud, Fujitzee, Sea Battle, Texas Hold'em, Blackjack, Fujirkle, FujiBarrage, Syn-Ack Wire) |
| Music and video | Veranda Composer (with its drum kit and demo songs), MOD Player, MIDI Player, SID Player, VIDKIT Player |
| Internet | Veranda Chat, Veranda Claude, Veranda Ask, Veranda Gemini (with its Wikipedia launcher), Veranda Gopher |
| Programming | VeraBASIC (the editor, VeraBASIC Run, its help, the examples and Bird Watch) |

New programs appear in the Shop as they are released.

The **FujiNet games** are in both: they come with the main package and
are listed in the Shop too, so they can be removed and installed again
there. Being part of the main package, Veranda Update puts them back
if they are missing.

![Veranda Shop's list of programs](img/shop.png)

## Start it

Double-click **Veranda Shop** in `/VERANDA/APPS/Tools`. It first looks at
what the card has, then asks for the newest list of programs (over the
Wi-Fi modem). It gets the list from the same place as
[Veranda Update](Veranda-Update.md): GitHub releases, or your own PC
(Veranda Update's **Source...** sets it for both).

## The window

- **The tabs** at the top: **All**, one for each category, and
  **Installed** (the programs this card has). **Refresh** at the right
  asks for the list again.
- **The list**: each program with its version, its size and what this
  card has:
  - **Not installed**
  - **Installed** (green): every file is the list's
  - **Update ready** (yellow): a newer version is in the list
  - **Partly installed** (orange): its program file is missing but some
    of its other files are there. Install puts back what is missing;
    Remove takes away the rest.
  Up to 11 programs show at a time: **Next >** and **< Previous** (or
  the Down and Up keys) turn the pages.
- **A program's page** (click it in the list): its name and version,
  who made it, its category and size, **What it is**, **It needs**
  (for example the Wi-Fi card, or ATCS in the modem's firmware), what
  this card has, and its files. Then the buttons: **Install** (or
  **Update**), **Remove...** and **Back** (or Esc), and a small
  picture of the program (it needs the network).

## Install and update

Open the program's page and click **Install** (or **Update**, or press
I). The Shop says how much it fetches and asks first. Then:

1. Each file comes into `/VERANDA/.SYSTEM/SHOPDL`. Its size and CRC-32
   are checked against the list before it gets its own name there.
2. Only when **every file of the program** has come and passed its
   check are they moved into place (`/VERANDA/APPS` and the program's
   other folders). An older version of a file is moved aside first and
   deleted at the end.

A progress bar shows the file, the kilobytes, the speed and the time
left. **Esc** stops it.

- **A dropped connection, Esc, or a file that fails its check: nothing
  on the card changes.** The files that came whole are kept, so
  **Install again goes on** where it stopped.
- If the power goes while the files are moved into place, the Shop
  finishes the job the next time it starts (it says so).
- Before it fetches anything, the Shop checks that the card has room
  (the program and 64 KB more).
- A program that needs a newer Veranda says so: bring Veranda up to
  date with Veranda Update first.
- Update keeps the program's settings and your documents. A program's
  example documents (Composer's demo songs, VeraBASIC's examples) are
  put in `/DOCUMENTS` when you install it, but never replaced.

When it is done, the program is in the **Apps** window of the desktop
as soon as you go back to it (quit the Shop, or Alt+Tab).

Veranda Update also brings the optional programs **this card has** up
to date with everything else (it never adds one you do not have). The
Shop's **Update** does it for one program at a time.

## Remove

Open the program's page and click **Remove...** (or press R). The Shop
asks first, then deletes **only the program's own files**: the files
in its list.

Its settings (for example `/VERANDA/.SYSTEM/CLAUDE.CFG`) and documents
(for example your chats in `/DOCUMENTS/Chats/Claude`, or the examples
it put in `/DOCUMENTS`) **stay**, unless you tick **Also remove its
settings and documents** on the page first. The box lists what it would
delete.

A program that is put aside (Alt+Tab) cannot be removed or updated:
switch to it and quit it first. If the program is pinned to the dock,
Remove unpins it too.

## Without the network

Without the Wi-Fi card (or when the server does not answer) the Shop
says **Offline** and why, and shows the list it got last (it keeps it
in `/VERANDA/.SYSTEM/SHOP.LST`; before the first one, the list that
came with the package, `/VERANDA/SHOP.LST`). It still shows what the
card has and still **removes** programs. Install and Update need the
network.

Without the Wi-Fi card at all, each release also has the optional
programs in a zip of their own (`veranda-<version>-shop-programs.zip`):
copy its folders to the top of the SD card, as the main package. The
Shop then shows them as installed.

## Security

The modem makes the TLS connection to GitHub (Zimodem's `ATCS`). Stock
Zimodem and Veranda Zimodem 1.0 do **not** check the certificate;
[Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem) 1.1
and later do (see [Network setup](Network-setup.md#security-what-you-must-know)),
and a refused one stops with "the modem refused the secure connection
(TLS)". What protects the card from a
damaged file is the CRC-32 of each file in the list, which came over
the same connection: it catches a cut or garbled transfer, not a forged
one. The PC source is plain HTTP on your own network.

## Limits

- 40 programs and 160 files in the list at most.
