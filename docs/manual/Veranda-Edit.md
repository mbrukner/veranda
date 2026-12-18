# Veranda Edit

Veranda Edit is a **plain text editor**. Use it for text files: notes,
lists, BASIC listings, configuration files, README files. It keeps a
file exactly as it is: no fonts, no styles. For letters and documents
with styles, use [Veranda Write](Veranda-Write.md).

![Veranda Edit with a selection](img/edit.png)

## Start it

- Double-click **Veranda Edit** in `/VERANDA/APPS/Office`.
- Double-click a `.TXT` file: Veranda Edit opens it.

## The window

The menu bar; a title bar with the file's name and folder; the text in
79 columns and 54 lines; a scroll bar; and a status bar: at its left the
line, the column, the size and the selection, at its right the kind of
line ends, the encoding and "Modified" (or a short message, until the
next key). The menus show each command's key at the right.

## Features

- Plain text in Veranda's character set (ISO-8859-16) or in UTF-8. A
  UTF-8 file always opens as UTF-8, whatever characters it has, and is
  saved as UTF-8 again: open it and save it, and the file stays byte for
  byte the same. A file that is not UTF-8 opens as ISO-8859-16 and is
  kept byte by byte. **File > Encoding** (Ctrl+E) switches how the text
  is saved. See "Other alphabets" below.
- Line ends **LF**, **CR LF** or **CR**: the file keeps the kind it had.
- Files up to about **320 KB** on a 512 KB X16. The text is kept in RAM
  banks.
- Select with the keys (Shift and a move) or with the mouse (drag).
- Undo.
- Find and replace, find next, go to line.
- Cut, copy and paste through Veranda's clipboard, so text moves to and
  from other programs.

## Menus

| Menu | Items |
|---|---|
| Veranda Edit | About Veranda Edit, Desk accessory... |
| File | New, Open..., Save, Save as..., Encoding, Quit |
| Edit | Undo, Cut, Copy, Paste, Select all |
| Search | Find and replace..., Find next, Replace, find next, Go to line... |

![Find and replace](img/edit-find.png)

## Keys

| Key | Action |
|---|---|
| Arrows | move; with **Shift**: select |
| Ctrl+Left, Ctrl+Right | a word left, right |
| Home, End | start, end of the line |
| Shift+Home | select to the start of the line |
| PgUp, PgDn | a page up, down |
| Ctrl+PgUp (or Ctrl+Home), Ctrl+End | start, end of the file |
| Backspace, Delete | delete left, right (or the selection) |
| Return | a new line |
| Tab | a tab character |
| Esc | remove the selection |
| Ctrl+N, Ctrl+O, Ctrl+S | New, Open, Save |
| Ctrl+Shift+S | Save as |
| Ctrl+E | the encoding the text is saved in |
| Ctrl+Q | Quit |
| Ctrl+Z | Undo |
| Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A | Cut, Copy, Paste, Select all |
| Ctrl+F | Find and replace |
| F3 | Find next |
| Ctrl+R | Replace, then find the next |
| Ctrl+L (or Ctrl+G) | Go to line |
| Alt + the same letters | the same as Ctrl |

## Other alphabets

Veranda's character set has the letters of Polish, German, French and
most other Western and Central European languages. A UTF-8 file can
hold any other character too: the Norwegian and Danish a with a ring
and o with a stroke, Russian, Greek, symbols, an emoji.

- Veranda Edit keeps **up to 31 different characters** outside the set
  in one document. Each shows with the X16's own letter where its
  character sets have one (Latin-1 letters, Cyrillic, some Greek letters
  and symbols, box lines, half-width katakana), else as a small box.
  They are saved as they were.
- A file with **more than 31** such characters opens with a message:
  the first 30 are kept, the rest show as a reversed **?** and are saved
  as the Unicode replacement character (U+FFFD). A long Russian or Greek
  text uses more than 31 different letters, so part of it changes.
- Saved as ISO-8859-16 (Ctrl+E), such characters are written as **?**;
  the status bar says so after saving.
- Copy and paste inside Veranda Edit keeps them, also into another
  document opened later (up to about 3,000 of them in one copy). Other
  programs get a **?** for each, since Veranda's clipboard holds the
  set only. Pasted into a file that opened as ISO-8859-16 they become
  **?** too.
- They cannot be typed, and Find cannot look for them: the keyboard
  types Veranda's set.

## Files

- Open and Save use Veranda's standard box (see
  [Files and folders](Files-and-folders.md)). The first Open and Save
  go to `/DOCUMENTS`.
- While saving, Veranda Edit writes `~VEDIT.TMP` first. If a save is
  cut short (for example the power goes off), this file may be left on
  the card. It may hold your text: open it in Veranda Edit before you
  delete it. [Disk Tools](Disk-Tools.md) can find and delete such files.

## Limits

- About 320 KB of text on a 512 KB machine.
- Up to 31 different characters outside Veranda's set in one document.
- One file at a time.
- No redo.
