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
line ends, the encoding, the keyboard layout ("Keys: Latin", "Keys:
Russian" or "Keys: Ukrainian") and "Modified" (or a short message, until the
next key). The menus show each command's key at the right.

## Features

- Plain text in Veranda's character set (ISO-8859-16), in Cyrillic
  ISO-8859-5 or in UTF-8. A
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
| Ctrl+K | the next keyboard layout: Latin, Russian, Ukrainian |
| Ctrl+D | compose a letter with an accent, or a character by its code |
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

### Cyrillic documents

A UTF-8 file that is mostly Cyrillic (Russian, Ukrainian, Bulgarian,
Serbian) opens with Cyrillic as the document's second half, as in
**ISO-8859-5**: every Cyrillic letter, capital and small, fits, however
long the text. The status bar shows "UTF-8" and File > Encoding shows
ISO-8859-5 as the other choice: Ctrl+E saves the text as ISO-8859-5
bytes instead of UTF-8. A file that is not UTF-8 and is mostly
ISO-8859-5's letters opens that way too, and is kept byte by byte.

A new document starts Cyrillic when the keyboard is in a Cyrillic
layout. A Latin document turns Cyrillic by itself when you type or
paste more Cyrillic letters than it has room for (see below); undo then
starts again from that point.

### Other characters

- Veranda Edit keeps **up to 31 different characters** outside the
  document's set (Latin or Cyrillic) in one document. Each shows with
  the X16's own letter where its character sets have one (Veranda's
  own letters, so Polish in a Cyrillic document looks as it does
  anywhere else; Latin-1 letters, Cyrillic, some Greek letters and
  symbols, box lines, half-width katakana), else as a small box. They
  are saved as they were.
- A file with **more than 31** such characters is read again with the
  other set: a Russian text with some Latin words opens Cyrillic, a
  Latin text with some Russian stays Latin. Only if that does not fit
  either does it open with a message: the first 30 are kept, the rest
  show as a reversed **?** and are saved as the Unicode replacement
  character (U+FFFD).
- Saved in the document's set (Ctrl+E), such characters are written as
  **?**; the status bar says so after saving.
- Copy and paste inside Veranda Edit keeps them, also into another
  document opened later (up to about 3,000 of them in one copy). Other
  programs get Veranda's set only: a **?** for each such character and
  for each Cyrillic letter. Pasted into a file that opened byte by byte
  (not UTF-8) they become **?** too.

### Typing other alphabets

- **Ctrl+K** switches the keyboard layout: Latin (the keys as printed),
  **Russian** (ЙЦУКЕН on the same keys: Q is Й, W is Ц, A is Ф, and so
  on; Shift gives the capitals; the grave key is ё) and **Ukrainian**
  (Russian with і, ї, є, ґ and the apostrophe in place of ы, ъ, э and
  ё). The status bar shows the layout. Ctrl and Alt shortcuts work the
  same in every layout.
- **Ctrl+D** composes one character from two keys, in either order: a
  letter and a mark. The status bar shows what you have typed; Esc
  cancels.

| Mark | Gives | Example |
|---|---|---|
| ` (grave key) | grave | Ctrl+D a ` = à |
| ' | acute | Ctrl+D e ' = é |
| ^ | circumflex | Ctrl+D o ^ = ô |
| ~ | tilde | Ctrl+D n ~ = ñ |
| " | diaeresis | Ctrl+D u " = ü |
| o or * | ring | Ctrl+D a o = å |
| / | stroke | Ctrl+D o / = ø |
| , | cedilla or comma below | Ctrl+D c , = ç |
| < | caron | Ctrl+D z < = ž |
| - | macron (stroke for d, h, t) | Ctrl+D a - = ā |
| ( | breve | Ctrl+D g ( = ğ |
| ; | ogonek | Ctrl+D u ; = ų |
| . | dot | Ctrl+D z . = ż |
| = | double acute | Ctrl+D o = = ő |

  A capital letter gives the capital: Ctrl+D A o = Å. Also: a e = æ,
  o e = œ, s s = ß, d h = ð, t h = þ, and the pairs << «, >> »,
  -- (em dash), ?? ¿, !! ¡, o o °, e = €, ,, „, two grave keys “, '' ”, l - £,
  x x ×, c o ©, r o ®, s o §, 1 2 ½, 1 4 ¼, 3 4 ¾.
- **Ctrl+D U + code, then Space** types any character by its Unicode
  code in hexadecimal: Ctrl+D U+2665 Space types ♥.

### Finding other alphabets

Find and replace's two fields take the same keys: Ctrl+K for the
layout, Ctrl+D to compose or type a code. Ignoring case works for
Cyrillic letters too (Find "москва" finds "Москва").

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
  A larger file is not opened: Veranda Edit says "There is not enough
  memory" and gives you an empty text; the file on the card is not
  touched.
- Up to 31 different characters outside the document's set (Latin or
  Cyrillic) in one document.
- One file at a time.
- No redo.
