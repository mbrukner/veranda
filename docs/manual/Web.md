# Veranda Web

**Veranda Web** reads the simple web: text-first sites such as FrogFind,
68k.news, CNN Lite and text.npr.org, their text in Veranda's fonts,
headings, lists, tables, quotes, links, forms and small pictures. It works
through the Wi-Fi modem (see [Network setup](Network-setup.md)), over http
and https. Its home is **FrogFind**, a search site that also turns big
modern pages into simple ones the X16 can read.

![Veranda Web: FrogFind's results](img/web.png)

## Start it

Double-click **Veranda Web** in `/VERANDA/APPS/Internet`. Its start page is its
help (`/VERANDA/HELP/WEB.HTM`): the keys, what pages can do, what to do
when one does not come. **F1** (or **Veranda Web > Help**, or the address
`veranda:Help`) shows it again. Home (the house, or **Go > Home**) is
FrogFind.

## Go somewhere

- **The address field** in the toolbar: press Ctrl+L, click it, or just
  start typing. Type an address (`frogfind.com`, `http://68k.news`) and
  press Return: a host name alone gets `http://`. Words that are not an
  address are searched with FrogFind. Esc leaves the field.
- **The search field** at the right of the toolbar (Ctrl+E, or **Go >
  Search**): type words and press Return. The results are FrogFind's, or
  wiby.me's when Settings says so.
- **Links** are underlined; one you have visited has a dotted
  underline. Click one to follow it. Or press **Tab** and **Shift+Tab**
  to go from link to link (and field to field) on the screen, and
  **Return** to follow it.
- **Back** and **Forward**: the toolbar's arrows, **Go > Back** and
  **Go > Forward**, Left (or Backspace) and Right. The last two pages
  are kept in memory, so going back to them is at once.
- **Reload** (Ctrl+R) fetches the page again. **Stop** (Esc, the
  toolbar's red button while a page or its pictures come) stops it.
- **Scrolling**: Up and Down a line, Page Up and Page Down, Home, End,
  the wheel, or the scroll bar.

The title band shows the page's title. The status bar at the bottom
shows what is happening, the address under the pointer, and the page's
size.

A page that moves on by itself (a *refresh*) shows "This page moves on
to:" and the address, a link. When it moves within 5 seconds Veranda Web
follows it after that time (the status bar says so); Esc stays. Back to
such a page does not move on again.

## When a page does not come

A panel over the page says why, with **Try again** (or Return); Esc or
**Back** closes it and leaves the page that was shown.

- **Not connected**: the Wi-Fi modem does not answer (or there is no
  network card). Check the card, and its Wi-Fi in [Term](Term.md)
  (`AT+CONFIG`). **Bookmarks** and **Help** still open.
- **... didn't answer**: there is no such host, the server refused, the
  modem's secure connection (TLS) failed, or nothing answered in 15
  seconds. A refused connection is tried once more by itself first.
  **Open simplified** asks FrogFind for a simple copy instead.
- **... stopped sending** (nothing came for 30 seconds) and **... closed
  the connection**: what came is on the page; Try again asks for all of
  it.

## Open simplified

Many modern pages are too big or need JavaScript. **Go > Open
simplified** (Ctrl+O, or the leaf in the toolbar) opens the page shown
through FrogFind's reader: the article's text alone. FrogFind first
shows its own page with a **Continue** link: click it.

**View > Always simplified (this site)** adds the site to a list: its
pages then always open through FrogFind's reader. Choose it again to
take the site off. `lite.cnn.com` is on the list at first.

A page bigger than the limit in Settings (128 KB at first) is not read
at once: Veranda Web says how big it is and how long it would take, and
offers **Open it simplified** and **Open it anyway**.

## Forms

Search boxes and simple forms work. Click a text field (or Tab to it)
and type; click radio buttons, check boxes and buttons. Return in a
text field or a click on a submit button sends the form. Forms are sent
with GET; a form that needs POST is not sent.

## Find

**Edit > Find** (Ctrl+F): type words in the status bar and press Return.
The page moves to the first place they are, lit up, and the status bar
says the line. **Edit > Find again** (Ctrl+G) finds the next one. Case
does not matter, and words wrapped across lines are found. Esc closes
Find.

## Bookmarks

- **Bookmarks > Show bookmarks** (Ctrl+B) shows the bookmarks page: each
  bookmark a tile with its name, address and note, and under them
  **Recent**, the pages you opened, the newest first. Click one to open
  it.
- **The star** at the right end of the toolbar (or **Bookmarks >
  Bookmark this page**, Ctrl+D) adds the page shown; it turns yellow.
  Click it again to take the bookmark away.

At first the page has a few: FrogFind, 68k.news, NPR's text page, CNN
Lite, wiby.me and Veranda Web's help. Up to 9 bookmarks. They are kept
in `/VERANDA/.SYSTEM/WEB.MARKS`, a line each (the address, the name,
a note, a picture, a colour, apart by TABs).

## Pages in other languages

Pages in UTF-8, windows-1252 (and ISO-8859-1, the default when a page
names none), ISO-8859-2, windows-1250 and ISO-8859-16 are read right, as
the header or the page's `<meta>` names them: Polish letters too. Every
named character of HTML 4 (`&eacute;`, `&mdash;`, `&alpha;` ...) and
HTML 5's Latin letters (`&aogon;`, `&lstrok;` ...) are known; what
Veranda's characters lack is shown as the nearest (`...` for an
ellipsis, the letter without its accent) or `?`.

## Tables

A table of two to four columns is laid out in columns, each a quarter,
a third or half of the page; a heading cell (`<th>`) is bold, and a long
cell goes on below in its own column. A wider table is read across, its
cells a gap apart. **Save as text** keeps a table's cells a TAB apart.

## Pictures

GIF, JPEG and PNG pictures in a page come after its text, one at a
time, those near the part you see first. Each is shown in a row of its
own, centred, with its caption under it, in 15 colours of its own (with
the modem's firmware 1.1, up to 135: see below); one taller than 512
pixels is made smaller.

- A picture of up to 32 KB is shown in the page. Until it is, a frame
  says what it is doing: waiting, loading, drawing, or why it is
  missing.
- A bigger one shows **Click to show it**: a click opens **the full
  view**, the picture as large as the window allows. Clicking a picture
  shown in the page (one that is not a link) opens it there too.
- In the full view, **S** (or **File > Save picture**) keeps the picture
  in `/DOCUMENTS`; Esc, Backspace or a click goes back to the page.
- **Stop** (Esc) stops the pictures; a click on a stopped one fetches
  it.
- Progressive JPEGs and interlaced PNGs are not shown yet (but see
  below): their frame says so.

### Pictures made by the modem (optional)

Decoding a picture on the X16 takes time: a few seconds for a small
one, half a minute for a large photograph. The Wi-Fi card's ESP32 can do
that work instead with the optional **Veranda Zimodem** firmware:
Zimodem with one command added (`AT+VPIC`). The card then fetches the
picture itself, decodes it (GIF, JPEG including progressive, PNG
including interlaced, BMP), makes it the size shown and sends the
finished picture. Pictures appear much sooner, files up to 96 KB are
shown in the page, progressive JPEGs and interlaced PNGs too. When the
card finds a picture damaged, of a kind it does not read, or over
16,384 pixels, its frame says exactly that; when the card cannot make
one for another reason (too little memory), the X16 decodes it.

Veranda Web finds out by itself whether the card has it, at the first
picture. **File > Settings**, *Pictures made by the modem*:
**Automatic** (the default) or **Off** (always the X16's own decoders).

### Three levels, chosen by themselves

What the pictures look like depends on the card's firmware; Veranda Web
asks the card and uses what it has, with nothing to set:

| the card has | a picture in a page | the full view |
|--------------|---------------------|---------------|
| Zimodem itself (the card as it came) | decoded on the X16, 15 colours | decoded on the X16, 15 colours, in the window |
| an early test build (`AT+VPIC?`: `VPIC 1.0`) | made by the card, 15 colours | made by the card, 15 colours, in the window |
| Veranda Zimodem 1.0 and later (`VPIC 1.1`) | made by the card, up to 9 palettes of 15 colours (135) | made by the card: the whole screen, 320 x 240 in 236 colours |

With VPIC 1.1 each 8 x 8 block of a picture has the palette of 15 colours
that suits it best, out of up to 9 the card makes for the picture. The 9
palettes are shared by the pictures on the screen: a picture alone gets
all 9; several share them, each at least one. A picture scrolled out of
sight gives its palettes back when another needs them, and is fetched
again when it comes back.

The VPIC 1.1 full view fills the screen with the picture alone (the
320 x 240 mode Veranda Pictures uses), without the menus or the status
bar. **Esc**, Backspace or a click goes back to the page as it was (its
pictures come again). **S** goes back to the window's full view and
keeps the picture in `/DOCUMENTS` as before. With Zimodem itself or VPIC 1.0
the full view stays in the window with 15 colours: the X16 has no room
for a 236-colour view of its own beside Veranda Web's pages.

**Where to get it**: the latest release of
[Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem/releases).
[Flashing the modem](Flashing-the-modem.md) shows step by step how to
save the card's firmware, flash the new one over USB, check it and go
back; [Veranda Zimodem](Veranda-Zimodem.md) says what it adds and how to
tell which firmware the card has (in Term, `AT+VPIC?` answers
`VPIC 1.1 ...`; Zimodem itself answers `ERROR`). The card fetches each
picture from the address Veranda Web would have used, and nothing else.

## Save as text and Download

- **File > Save as text** keeps the page as plain text (UTF-8) in
  `/DOCUMENTS`, named by its title: paragraphs, lists, a field's value
  in brackets, each link's text with a number, and the links' addresses
  at the end. Veranda Write and Veranda Edit open it.
- **File > Download** keeps the page's address as it comes (the page's
  HTML, or a file) in `/DOCUMENTS`. An address that is not a page (a
  file, a picture) asks whether to keep it there.

## Settings

**File > Settings** opens a page of settings:

- **FrogFind** over http (faster) or https.
- **The search field** searches with FrogFind or wiby.me.
- **Ask first** before a page of more than this many KB (0: never).
- **Always simplified**: the sites that open through FrogFind's reader.
- **Pictures made by the modem**: Automatic or Off (above).

Click **Save**. They are kept in `/VERANDA/.SYSTEM/WEB.SET`.

**View > Dark mode** (Ctrl+K) shows the pages light on dark.

## Alt+Tab

Alt+Tab puts Veranda Web aside like any program. When it comes back
the page is as it was; pictures that were coming are fetched again. A
page that was coming goes on; if its connection was lost meanwhile, it
is asked for again.

## Limits

- No JavaScript, no style sheets, no frames: pages are shown as their
  text.
- Pages of up to about 64 KB of text; a longer page is cut (the status
  bar says "cut (too long)").
- https uses the modem's TLS (Zimodem's `ATCS`). Stock Zimodem and the
  Veranda Zimodem 1.0 (and its test builds) do not check the site's
  certificate; [Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem)
  with certificate checking (`AT+VTLS?` answers `VTLS 1.1`) does, and a
  site whose certificate is refused fails to connect ("The modem could
  not make the secure connection"; Term's `AT+VTLS?` shows why: see
  [Troubleshooting](Troubleshooting.md#secure-connections-refused-veranda-zimodem-11)).
- Forms are sent with GET only; no cookies, no logins.
- Pictures: up to 32 KB in the page (96 KB made by the modem), up to
  368 x 512 there; the full view up to 624 x 408 on the screen (a larger
  one is made smaller; with the firmware's 1.1, 320 x 240).

## See also

- [Veranda Gemini](Veranda-Gemini.md): Gemini, web pages through a
  proxy, Wikipedia.
- [Network setup](Network-setup.md): the card, Wi-Fi and TLS.
- [Veranda Zimodem](Veranda-Zimodem.md) and
  [Flashing the modem](Flashing-the-modem.md): the picture firmware.
- [View](View.md) opens the pictures and texts you keep.
