# Veranda File Share

Veranda File Share puts the X16's SD card on your home network for as
long as it runs, so a PC, a Mac or a phone on the same Wi-Fi can copy
files to and from it: open a web page, or use `x16share.py` on a PC for
backups and for copying a whole folder. No more carrying the SD card
between the X16 and the PC.

It needs the Wi-Fi card's **Veranda Zimodem 1.2** firmware or later
([Veranda Zimodem](Veranda-Zimodem.md), [Flashing the modem](Flashing-the-modem.md)).
With stock Zimodem it says "File sharing needs the Wi-Fi card's Veranda
Zimodem 1.2 or later." and does nothing.

Version 1.0, MIT licence. In `/VERANDA/APPS/Tools` as `Veranda File Share.cvt`.

![Veranda File Share sharing the card](img/share.png)

## Sharing the card

Open Veranda File Share. It asks the Wi-Fi card for the fastest serial
speed that works (460800, 230400, 115200 or 57600 baud), then shows:

- the **address** to type into the PC's browser, for example
  `http://192.168.1.23/`
- the **PIN**, six digits, new each time
- the **log**: each file sent or fetched, folders made, names refused,
  wrong PINs
- the file being copied, how far along, and the speed

If the link turns out to be unreliable at that speed, the log says so
and Veranda File Share changes to the next slower speed by itself and
goes on sharing; a copy that was under way stops cleanly and can simply
be done again (reload the page). It starts at the speed that worked last
time, and after a few good sessions it tries one step faster again.

The card is shared until you click **Stop**, close the window, or press
Esc or Ctrl+Q. Then the Wi-Fi card goes back to being a modem. If the X16
stops answering (it was reset or switched off), the Wi-Fi card stops
sharing by itself after 10 seconds.

While Veranda File Share runs, the X16 does nothing else: it waits for
the PC. It cannot be set aside with Alt+Tab (Veranda asks whether to
quit it instead), so a copy is never cut off by another program.

## In a web browser

Type the address into the browser of any computer or phone on the same
network, and the PIN when the page asks ("Type the PIN shown on the
X16's screen", then **Open**). The page shows the card's folders:

- click a folder to open it; click `..`, or a folder's name in the line
  at the top, to go back
- click a file to download it
- **Upload files**, or drag files onto the page, to send them into the
  folder shown; a bar shows the progress
- **New folder**, **Rename** and **Delete** (Delete asks first)
- **Refresh** reads the folder again

![The card's top folder in a PC's browser](img/share-browser.png)

The address and the PIN in these pictures are examples: type the ones
your X16 shows.

## x16share.py on a PC

`x16share.py` is in the `PC` folder of the Veranda package (and in
Veranda's source, `tools/`). It needs Python 3, nothing else. Give it the address and
the PIN from the X16's screen:

    python3 x16share.py --host 192.168.1.23 --pin 482913 ls /DOCUMENTS

Or set them once, `X16SHARE_HOST=192.168.1.23` and `X16SHARE_PIN=482913`,
and leave them out:

    python3 x16share.py get /DOCUMENTS/Letter.txt
    python3 x16share.py put Letter.txt /DOCUMENTS/

Without a PIN it asks for one.

| command | what it does |
|---|---|
| `ls <folder>` | lists a folder of the card |
| `get <file> [where]` | copies a file to the PC |
| `put <file> <folder>/` | copies a file to the card (a folder name ends with `/`) |
| `mkdir <folder>` | makes a folder |
| `mv <file> <new name>` | renames, in the same folder |
| `rm <file>` | deletes a file or an empty folder |
| `sum <file>` | the file's size and CRC-32, read on the card |
| `backup <folder> [--from /]` | copies the whole card (or one folder of it) into a folder on the PC |
| `push <folder> [--to /]` | copies a folder from the PC onto the card: only the files that differ |

**backup** checks each file it copies against the card. Run it again
and it goes on where it stopped, and copies only files that are new or
changed; a file cut off halfway goes on from where it was cut off.

**push** is for a test package or a new version of Veranda: point it at
a folder with `VERANDA`, `DOCUMENTS` and so on in it. It compares each
file with the card's copy first, sends only the ones that differ, and
reads each one back. `--dry-run` only says what it would copy.

## Your files are safe

- A file sent to the card is written under a temporary name first. Only
  when it is all there and its checksum (CRC-32) is right does it get its
  name, replacing the old one. If the network or the X16 stops halfway,
  the old file is still there.
- Every piece of data on the serial line carries its own checksum; a
  damaged piece is sent again.
- Nothing outside the card can be named (no `..`).
- Veranda's own working files, and programs set aside with Alt+Tab,
  cannot be changed or deleted from the PC.
- The PIN is needed for every file. After five wrong PINs the card waits
  30 seconds before it listens again, then longer each time; the X16's
  log says so.
- Only computers on your own network are answered, even if your router
  forwards a port to the Wi-Fi card.
- The PIN keeps out other people on your network, but the files travel
  unencrypted, like FTP. Share the card on a network you trust, and stop
  when you are done.

## Names

Names use the same letters as everywhere else in Veranda: Polish
(`Żółw w ogródku.txt`), French, German, Spanish, Romanian and the other
letters Veranda's programs save names with all work, both ways. A file you saved
on the X16 as `Łódź.txt` appears on the PC as `Łódź.txt`, and a file
sent from the PC as `zły.txt` opens on the X16 as `zły.txt`. A name with
a letter Veranda has no place for, such as Czech ř, is refused, and
`x16share.py push` skips it and says so. Names may be up to 63
characters; `* ? : < > = , | "` and `\` are not allowed.

If you put the SD card itself into a PC, names with Polish letters that
were made on the X16 look different there (`zły.txt` shows as
`z³y.txt`): the X16's disk system stores them its own way. Copy such
files with Veranda File Share instead, and their names stay right.

## How fast

The serial line between the X16 and the Wi-Fi card sets the speed, not
the Wi-Fi. At 460800 baud the line carries about 46 KB a second; files
move at roughly half that, because each piece is checked and written to
the card before the next. A full card of a few megabytes takes minutes,
not hours. If the X16 shows a slower speed, the Wi-Fi card's serial line
did not work at the faster ones; it still works, just slower.

## If it does not work

- **"File sharing needs ... Veranda Zimodem 1.2"**: the card has stock
  Zimodem or an older Veranda Zimodem. [Veranda Zimodem](Veranda-Zimodem.md)
  shows how to check, and [Flashing the modem](Flashing-the-modem.md)
  how to update the card.
- **"The Wi-Fi card is not on Wi-Fi"**: set it up in [Network setup](Network-setup.md).
- **The page does not open**: check that the PC is on the same network
  as the X16 and that the address is typed exactly; some guest networks
  keep their devices apart.
- **"Link lost"**: the X16 stopped hearing the Wi-Fi card. Close Veranda
  File Share and open it again.
