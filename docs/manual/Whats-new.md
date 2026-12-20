# What's new

What changed in each version of Veranda, newest first. Veranda Update
brings a card up to date (see [Veranda Update](Veranda-Update.md)).

## Veranda 1.1.0

Veranda 1.0.9 was not released on its own: its changes are in 1.1.0
and in this list.

### New programs

- **[Veranda File Share](Veranda-File-Share.md)**, in Tools: puts the
  X16's SD card on your home network while it runs. Any web browser on
  the same network lists the folders, downloads and uploads files, makes
  folders, renames and deletes, after a six-digit PIN shown on the X16.
  A file sent to the card gets its own name only when it is complete and
  its checksum matches. `x16share.py`, in the package's PC folder, does
  the same from a PC's command line, with a whole-card backup and
  `push`, which copies a folder such as a new package onto the card. It
  needs Veranda Zimodem 1.2 on the Wi-Fi card.
- **[The FujiNet games](Games-Lobby.md)**: Veranda Games Lobby, Five
  Card Stud and Fujitzee play at the FujiNet Game System's tables with
  people on Atari, Apple II, CoCo, Adam and other 8-bit computers. They
  are in the main package and in Veranda Shop.

### Veranda Radio

- **Internet radio**: MP3 stations (Icecast, SHOUTcast, PLS and M3U
  playlists) on VERA's PCM, with the song's title, through Veranda
  Zimodem 1.2 on the Wi-Fi card. Mono, at 16 kHz over the card's fast
  link, else at 8 kHz. See [Internet radio](Radio.md#internet-radio).
- **[Find stations](Radio.md#find-stations)** searches Radio Browser, a
  public directory of stations, by name, country and genre. **Add to my
  stations** keeps one in `/DOCUMENTS/STATIONS.TXT`.
- A few lost bytes on the serial line, a stream that goes silent or a
  station that does not answer no longer stop Radio or keep it waiting:
  the X16 asks again, steps down to a slower speed, or says what went
  wrong.

### Veranda Edit

- Every UTF-8 file opens as UTF-8. Characters Veranda's set lacks are
  kept and saved back unchanged, shown with the X16's own letters where
  its charsets have them (Latin-1, Cyrillic, some Greek, box lines,
  katakana).
- A mostly Cyrillic file opens with Cyrillic (ISO-8859-5). **Ctrl+K**
  switches the keyboard between Latin, Russian and Ukrainian, **Ctrl+D**
  composes accented letters or types a character by its Unicode code,
  and Find and Replace take them too. See
  [Other alphabets](Veranda-Edit.md#other-alphabets).

### Games and music

- [Lighthouse Pinball](Lighthouse-Pinball.md) and
  [Harbour Walls](Harbour-Walls.md) have new full-colour art, and each
  a Christmas look: **Game > Christmas table** and **Game > Christmas
  harbour**. In December the first game starts there.
- [MOD Player](MOD-Player.md) comes back from Alt+Tab playing.

### Faster

- Program starts, quits and Alt+Tab clear the screen with VERA FX,
  about 40 ms sooner. The desktop changes folder less often, and comes
  back about a quarter of a second sooner after a program ends. With
  1 MB of memory or more, rectangles and moving windows are a little
  faster.

### The network card

- Veranda Zimodem 1.1 and later check the certificates of secure
  connections: Veranda Claude, Ask, Update and Shop say when one was
  refused, and Veranda Gemini asks the card to skip the check for
  capsules. New pages: [Veranda Zimodem](Veranda-Zimodem.md) (the
  optional modem firmware) and [Flashing the modem](Flashing-the-modem.md).

### For developers

- **The Game Kit**: `newapp.py --template game` starts a scrolling game
  in C (Berry Hill: a fox, tiles, a hardware sprite); `gamekit` loads
  Pixel Editor's levels and sprites; `veranda-pixel.py` makes them from
  PNG pictures; the same game is there in VeraBASIC. The new lesson
  [Your first game](Your-first-game.md) goes through it.
- vrnet: Veranda Zimodem's TLS errors (`NET_ETLS`), `net_nocheck_on`,
  `net_starttls`; `net_resend_on` works with `net_ahead_on`. The kernel's
  `cardChanges` counts the changes made to the card. `docs/SPEED.md`.

### Fixes

- VeraBASIC: in the editor's Run and in Veranda Console too, closing a
  window gives back the window under it.
- Pixel Editor's map view draws about twice as fast.
- Veranda Web shows Reload again after a picture's full view.
- Veranda Radio no longer crashes on a station title with accented or
  Polish letters when the Gate Sans font is not installed.

## Veranda 1.0.8

### New programs

- **[Pixel Editor](Pixel-Editor.md)**, in Programming: draws icons,
  sprites and tiles. It puts a colour icon, a small icon and a GEOS
  icon straight into a program, and saves sprites and tiles as VERA
  data with their palette, or as C arrays and BASIC DATA lines.
  - A **tile map editor**: maps of 32 to 256 cells each way (up to
    128 x 128 at 512 KB), with fill, lines, blocks, an eyedropper, copy
    and paste, flipped tiles, palette rows and 2 x 2 metatiles, and a
    collision layer (solid, ladder, hurt, water and values of your own)
    saved beside the map. See [The tile map](Pixel-Editor.md#the-tile-map).
  - Sprites get an onion skin, named animations (walk, idle and others)
    and a hitbox. See
    [Animations and the hitbox](Pixel-Editor.md#animations-and-the-hitbox).
  - **Try it** (F5) runs the map as a real VERA tile layer with the
    sprite as a real VERA sprite, moved with the arrow keys or the
    joystick. See [Try it](Pixel-Editor.md#try-it).
- **[Veranda Asm](Veranda-Asm.md)**, in Programming: assembles 65C02
  source in ca65's syntax on the X16 into a Veranda program or a .prg,
  with Veranda's routines and the X16's registers built in. It lists
  every error with its line and runs the program it made. The example
  `hello.s` is in `/DOCUMENTS/Assembly Examples`.

### For developers

- **VeraBASIC programs can be compiled**: `vbasic.py compile` and
  `vbasic.py app --compiled` add native code for integer assignments,
  IF, loops and GOTO, which run up to seven times as fast.
- **VeraBASIC applications get their own icons**: a colour icon and a
  small icon, from ICON DATA lines or the icon editor's files (APP ICON,
  APP ICON16). PICTURE$ reads such rows too.
- VeraBASIC on a 512 KB X16 checks, runs, saves and makes applications
  of programs up to about 16 KB of text.
- **The SDK is easier to start with**: a C template with a window,
  menus, drawing, the Open and Save dialog and its icons; `newapp.py`
  makes a new program from it in one command; `vpack.py --check` says
  in plain words what is wrong with a program file; a quick start
  guide. See [For developers](For-developers.md).
- **Programs can carry their own small icon** for the list and the
  small icons view (`vpack.py --icon16`); a program with only a colour
  icon gets a small one made from it.
- **veranda-icon.py**, in the SDK, makes a program's three icons from
  any picture (PNG, JPEG, GIF, BMP, WebP) in Veranda's colours, with a
  preview; without arguments it opens a small window.

### The network card

- The network programs no longer take a serial MIDI card for the
  network card: they use the modem's port you chose, else `$9FE0` (the
  factory's), else the first one found, and remember the one that
  answers. [About this X16](About-this-X16.md) shows which port is the
  modem and lists the others; **Choose modem** picks the modem's port
  for every network program. In [Term](Term.md), the card's address
  chosen in Settings becomes the modem's port too.

### Fixes

- VeraBASIC programs: closing a window over another gives back the
  window under it as it was, and drawing into a window under another no
  longer paints over the one on top.
- VeraBASIC: after Make application, Save program, Check or Format the
  pointer stays where it was.
- The desktop's list and the Open and Save boxes put a name before a
  longer name it begins: Primes before Primes compiled.
- Pixel Editor: quick clicks on the tile map all count, a menu closes at
  once when you move to the next, a file opened takes its own palette
  row, Try it no longer looks torn while it scrolls, and Export as C and
  Export as BASIC offer the document's own name.
- Veranda Asm's example Hello has Veranda's menu bar with the clock and
  its colours.

## Veranda 1.0.7

### The desktop

- **Quit Veranda asks first**: **Options > Quit Veranda** (Ctrl+Q) asks
  "Quit Veranda to BASIC?" with OK and Cancel, so a stray Ctrl+Q no
  longer leaves the desktop. See
  [Quit Veranda completely](BASIC-and-back.md#quit-veranda-completely).
- Preferences opened from the menu bar's clock: a change of theme or
  dark mode now reaches the desktop's windows and picture too, not only
  the menu bar.

### Veranda Composer

- **Samples work on an X16 with 512 KB**: the memory for them there can
  be smaller than 64 KB, and the Samples view shows how much. See
  [Samples](Veranda-Composer.md#samples).
- Importing a WAV takes about half the time it did.
- From a pack and the Veranda Kit button take the Veranda Kit's sounds
  again.
- A click on a region selects it without moving it; a region moves only
  when it is dragged a few pixels.
- Choosing a menu item no longer clicks the button under it as well.
- The Notes view follows the song as it plays, a page at a time, and the
  tempo's digits are easier to read.

### Fixes

- [Veranda Write](Veranda-Write.md): a character typed after italic text
  no longer hides inside its last letter, and the status bar says
  "Saved" once after Ctrl+S.
- [Veranda PDF](PDF.md) and [View](View.md): Return in the Find box
  finds, as OK does, and Return in Veranda PDF's Go to page box goes to
  the page.
- [Veranda Console](Console.md): DATE shows the right century, TIME with
  a new time keeps the year, the window comes back whole after a program
  with its own windows ends, and the status bar shows the new folder at
  once after CD.
- [VeraBASIC](VeraBASIC.md): the key that leaves "The program has
  ended" no longer reaches the next run's first INPUT.
- [Veranda Pictures](Pictures.md): Left and Right go round at the ends
  of the filmstrip, Return opens the chosen picture sooner, and a
  picture can be left sooner after it opens.
- [MOD Player](MOD-Player.md): loud modules no longer distort; the
  volume is set for each module from its samples.
- [Veranda Radio](Radio.md): a MIDI song shows the name inside the file
  as its title.
- [Veranda Shop](Shop.md): a click on Install, Update, Remove or Back is
  no longer missed while the Shop checks the card, and the line at the
  bottom names the program after an install.
- [Veranda Maps](Maps.md): moving the map shows plain ground where the
  new part comes until its tiles are drawn.
- [Photo and Text Manager](Photo-and-Text-Manager.md): when there is not
  enough memory to open the album, they say so instead of "The album is
  empty." Closing the Text Manager no longer shows the desktop in the
  wrong colours for a moment.

## Veranda 1.0.6

### New programs

- **[Veranda Shop](Shop.md)** installs, updates and removes Veranda's
  optional programs, one by one, free: the games, the music and video
  players and Veranda Composer, Veranda Chat, Claude, Ask, Gemini and
  Gopher, and VeraBASIC. The main package is smaller without them. A
  card that has them keeps them, and Veranda Update brings them up to
  date with the rest.
- **[Veranda Web](Web.md)**: simple web pages through the Wi-Fi modem,
  over http and https, with links, forms, pictures, FrogFind for
  searching, bookmarks, Find, Save as text and a dark mode.
- **[Veranda Console](Console.md)**: a command line in a window. Lines
  of VeraBASIC run at once, and files are handled with MS-DOS's
  commands (DIR, CD, COPY ...) or the X16's DOS command.
- **[Veranda Pictures](Pictures.md)**: JPEG, PNG, GIF and BMP pictures
  in 256 colours.
- **[Veranda PDF](PDF.md)** (in Office): the text of PDF files, a page
  at a time, with Find, Go to page and Polish letters.
- **[Veranda Composer](Veranda-Composer.md)** is in Veranda Shop: loops
  and songs on the YM2151, with its own drum kit and demo songs. New
  lesson: [Your first song](Your-first-song.md).

### The desktop

- **Shut down**: **Veranda > Shut down...** (Alt+F4 on the desktop)
  turns the X16 off, restarts it or goes to BASIC. See
  [Shut down](The-desktop.md#shut-down).
- **Start at power on**: Preferences chooses whether Veranda starts when
  you switch the X16 on. See
  [Preferences](Preferences.md#start-veranda-when-the-x16-is-switched-on).
- **A screen saver**: Pipes, Stars and Clock, over a program that keeps
  running, and Blank screen as before. See
  [The Screen saver page](Preferences.md#the-screen-saver-page).
- **Folders for the programs**: the Apps window has eight folders, each
  with its own icon: Office, Internet, AI, Graphics, Music and Video,
  Games, Programming and Tools. The desk accessories are in Office;
  Preferences and Veranda Update stay in Apps. On a card from before,
  the first start after the update moves Veranda's programs into their
  folders once. See
  [The programs' folders](Files-and-folders.md#the-programs-folders).
- **Veranda > Programs** lists every program by its folder, then
  Preferences and Veranda Update. **Recent programs** and **Recent
  documents** hold the last five of each. See
  [Programs and recent items](The-desktop.md#programs-and-recent-items).
- **Search in the Apps window** finds programs in its folders too. See
  [Search](The-desktop.md#search).
- **A start screen**: while Veranda starts, a sage-green screen with the
  word Veranda and a bar that fills. See
  [The start screen](The-desktop.md#the-start-screen).
- Pictures and web pages have their own icons on the desktop, and
  Veranda Web and Veranda Console have their small icons in the list.

### Every program

- **The same keys everywhere**: Ctrl+N New, Ctrl+O Open, Ctrl+S Save,
  Ctrl+Z Undo, Ctrl+F Find and Ctrl+Q Quit wherever a program has the
  command. Each menu shows its keys, and a key a menu shows always
  works. Ctrl+Down no longer quits a program. See
  [Keyboard shortcuts](Keyboard-shortcuts.md#everywhere).
- **An hourglass pointer** while a program reads or writes a file or
  waits for the network. Veranda Composer shows a box with a bar while
  it opens or saves a song.
- **Undo many steps in [Paint](Paint.md) and
  [Colour Paint](Colour-Paint.md)**: Edit > Undo (Ctrl+Z) goes back
  many steps and Edit > Redo (Ctrl+Y) forward again; the menu shows how
  many steps are left.
- **Shut down asks about unsaved work** in more programs: Veranda
  Write, Paint, Colour Paint, Veranda Composer and VeraBASIC now say
  when a document has changes that are not saved, as Veranda Edit does.
- **[Veranda Shop](Shop.md)** shows a small picture of each program on
  its page, and Remove also takes the program off the dock.
- **Polish letters** in [Veranda Radio](Radio.md)'s song tags and in
  [Veranda Maps](Maps.md)' place names. A letter Veranda lacks shows
  without its accent instead of "?".
- **[Veranda PDF](PDF.md)** reads most PDF files made today: those of
  office programs and web browsers, compressed object streams, Polish
  letters, ligatures and curly quotes; tables of contents, tables and
  lists keep their lines.

### Sounds

- **Robot sounds**: an optional second set of system sounds in the
  voice of a retro robot. Turn it on with **Robot** on the Sounds row of
  Preferences (it is off at first). It stays quiet while a program
  plays its own music. See
  [The Robot sound scheme](Preferences.md#the-robot-sound-scheme).
- A short click is no longer missed while a program plays music, MOD
  Player's close box among them.
- SID Player, Lighthouse Pinball, Harbour Walls and VIDKIT Player keep
  the Robot sounds quiet while they play their own.

### Speed

- **The desktop comes back sooner** when a program quits or is put
  aside with Alt+Tab: Veranda starts it from a copy it keeps in memory
  no program is using. Its start after a program also takes about a
  fifth less time.
- A desk accessory opens sooner over a desktop picture on an X16 with
  512 KB, from the second time on.
- A folder opens a little sooner, and the Apps window turns its pages
  back faster with many programs on a desktop picture.
- Veranda itself starts a little quicker.

### Fixes

- [MOD Player](MOD-Player.md) stops its music before anything else
  when it closes.
- [Veranda PDF](PDF.md): the Open box's title and its PDF button read
  properly.
- [Veranda Update](Veranda-Update.md): safer updates and undo. If
  Veranda does not start after an update cut short, see
  [Troubleshooting](Troubleshooting.md#veranda-does-not-start).

## Veranda 1.0.5

- [Veranda Update](Veranda-Update.md) is about twice as fast: it
  fetches a release's files compressed from one pack, and shows the
  download speed and the time left.
- [Term](Term.md) draws incoming text and scrolls several times faster,
  and [Veranda FTP](Veranda-FTP.md) uploads faster.
- The network programs are steadier on a slow or busy Wi-Fi
  connection.
- The [VeraBASIC](VeraBASIC.md) editor and
  [Veranda Edit](Veranda-Edit.md) scroll many times faster. A click on
  an empty line puts the cursor on that line.
- [Veranda Gopher](Veranda-Gopher.md) shows big menus whole.
- Question and message boxes grow to fit their text, in every program.
  Return answers OK or Yes, and Esc answers Cancel or No.
- New: [Veranda Composer](Veranda-Composer.md), a music program.
