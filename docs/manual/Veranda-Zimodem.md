# Veranda Zimodem

**Veranda Zimodem** is firmware for the Wi-Fi card of the X16. It makes
some of Veranda's network programs work, and others work better. This
page says what it is, which programs need it, how to see which firmware
your card has, and where to get it. [Flashing the
modem](Flashing-the-modem.md) shows, step by step, how to put it on the
card and how to go back.

The newest version is **Veranda Zimodem 1.2**. Use it.

## In short

- **What it is**: Zimodem, the firmware the card came with, plus a few
  new commands for Veranda. Everything Zimodem did, it still does.
- **Do you need it?** For [Veranda File Share](Veranda-File-Share.md)
  and for internet radio in [Veranda Radio](Radio.md): yes. For
  everything else: no, but pictures come faster and secure connections
  are checked.
- **Where to get it**: the release page,
  [https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2](https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2).
- **How to put it on the card**: from a PC, over a USB cable, with
  Espressif's free `esptool` program. See [Flashing the
  modem](Flashing-the-modem.md).
- **Can you go back?** Yes. You save the card's old firmware first, and
  write it back whenever you want.

## The card and its firmware

Veranda goes online through **TexElec's Serial & ESP32 Network Card**,
a card for the X16's expansion slot. On the card is an **ESP32**, a
small computer with Wi-Fi. It works as a **modem**: the X16 sends it
text commands (AT commands, as for an old telephone modem), and the
ESP32 does the networking.

The program inside the ESP32 is its **firmware**. From the factory it is
**Zimodem**, Bo Zimmerman's Wi-Fi modem firmware. Veranda works with it.

**Veranda Zimodem** is Zimodem 4.0.3 with five commands added. They let
the ESP32 do work that is too big or too slow for the X16:

| Command | What the ESP32 does | Version |
|---|---|---|
| `AT+VPIC` | fetches a picture (GIF, JPEG, PNG, BMP), decodes it, makes it the right size, and sends the X16 the finished picture | since 1.0 |
| `AT+VCHIP` | fetches a chip-music song (VGM, VGZ, ZSM, or one song from a ZIP) and sends it for the X16's own YM2151 and PSG | since 1.0 |
| `AT+VTLS` | checks the certificate of every secure connection; also STARTTLS for mail | since 1.1 |
| `AT+VFILE` | shares the X16's SD card on your home network: a web page for a PC or phone | since 1.2 |
| `AT+VMP3` | fetches an MP3 internet radio station, decodes it, and sends the X16 the sound | since 1.2 |

All other commands are Zimodem's own and work as before: `ATI`,
`AT+CONFIG`, `ATDT`, `ATCS` and the rest.

## Why it is useful

- **File sharing.** Veranda File Share puts the X16's SD card on your
  home network. You copy files from a PC's web browser, no more carrying
  the SD card. Only Veranda Zimodem 1.2 can do this.
- **Internet radio.** Veranda Radio plays MP3 stations from the
  internet. An MP3 is far too much work for the X16's 8 MHz CPU, so the
  ESP32 decodes it. This needs Veranda Zimodem 1.2.
- **Safe secure connections (TLS).** The X16 cannot encrypt a
  connection. The card does it. A server proves who it is with its
  **certificate**. Stock Zimodem encrypts, but it never checks the
  certificate, so someone on your network could pose as the server and
  read what you send, your passwords and API keys too. Veranda Zimodem
  1.1 and later check every certificate against the same list of
  authorities that Firefox uses.
- **Faster, nicer pictures.** In Veranda Web and Veranda Maps the
  ESP32 decodes the pictures. They come much sooner, and in more
  colours.
- **Chip music from the web.** Veranda Radio's chip-music stations play
  songs that the ESP32 fetches and prepares.

## Which programs need it

| Program | With stock Zimodem | With Veranda Zimodem 1.2 |
|---|---|---|
| [Veranda File Share](Veranda-File-Share.md) | does not work: "File sharing needs the Wi-Fi card's Veranda Zimodem 1.2 or later." | shares the SD card |
| [Veranda Radio](Radio.md), internet (MP3) stations | do not play: "Internet radio needs Veranda Zimodem 1.2 on the modem" | play |
| Veranda Radio, chip-music stations | do not play: "Veranda Radio needs the optional Veranda Zimodem firmware" | play |
| Veranda Radio, MIDI, ZSM and the card's own files | play | play |
| [Veranda Web](Web.md) | the X16 decodes each picture itself, in 15 colours | pictures much sooner, up to 135 colours in the page, 236 in the full view |
| [Veranda Maps](Maps.md) | the X16 decodes each map tile | the ESP32 decodes the tiles, up to 225 colours |
| Secure connections: Web (https), Maps, Update, Shop, Claude, Ask, Gemini | encrypted, but the certificate is not checked | encrypted and checked |
| Everything else | works | works the same |

Each program finds out by itself what the card has. There is nothing to
set in Veranda.

Without Veranda Zimodem, the programs that need it say so:

![Veranda File Share on a card with stock Zimodem](img/zimodem-share-nofw.png)

![Veranda Radio: a chip-music station on a card with stock Zimodem](img/zimodem-radio-nofw.png)

## Which firmware does my card have?

`ATI` alone does not tell you. Stock Zimodem and Veranda Zimodem both
answer `ATI` with Zimodem's banner and version. Use one of these ways.

### In Term

Start [Term](Term.md). Do not connect anywhere. Type each command and
press Return. Veranda Zimodem 1.2 answers like this:

![Term: the answers of Veranda Zimodem 1.2](img/zimodem-term-12.png)

Stock Zimodem answers `ERROR` to all five:

![Term: the answers of stock Zimodem](img/zimodem-term-stock.png)

The answers, version by version:

| Type | Stock Zimodem | Veranda Zimodem 1.0 | 1.1 | 1.2 |
|---|---|---|---|---|
| `AT+VPIC?` | `ERROR` | `VPIC 1.1 GIF JPEG PNG BMP T4 T8` | the same | the same |
| `AT+VCHIP?` | `ERROR` | `VCHIP 1.0 VGM VGZ ZSM ZIP YM2151 SN76489` | the same | the same |
| `AT+VTLS?` | `ERROR` | `ERROR` | `VTLS 1.1 VERIFY=1 CLOCK=1 ...` and a `LAST` line | the same |
| `AT+VFILE?` | `ERROR` | `ERROR` | `ERROR` | `VFILE 1.0 921600` |
| `AT+VMP3?` | `ERROR` | `ERROR` | `ERROR` (a test build: `VMP3 1.0` or `VMP3 1.1`) | `VMP3 1.2 MP3 ICY PLS M3U ...` |

Each answer ends with `OK` (or is `ERROR`). **If `AT+VFILE?` answers
`VFILE 1.0 ...`, your card has Veranda Zimodem 1.2.** An early test
build of the picture command answers `VPIC 1.0 ...`: update it.

### In Veranda Radio

Radio's status line, at the bottom right, says what it found:
"Modem: Veranda Zimodem (chip music)" or "Modem: Zimodem (MIDI and
ZSM)".

![Veranda Radio: the modem line at the bottom right](img/radio.png)

### In About this X16

[About this X16](About-this-X16.md) has **Ask the modem**. It sends only
`AT` and `ATI`, and shows the first line of the answer: the Zimodem
version. That shows the card answers, but not whether it has Veranda's
commands. Use Term for that.

## Where to get it

From the release page of Veranda Zimodem 1.2:
[https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2](https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2)

![The release page and its files](img/zimodem-release.png)

The files, under **Assets**:

| File | What it is |
|---|---|
| `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2.bin` | the firmware itself (the usual way) |
| `boot_app0.bin` | a small file that makes the ESP32 start the firmware (the usual way) |
| `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2-merged.bin` | everything in one file (the second way) |
| `bootloader.bin`, `partitions.bin` | the parts of the merged file; you do not need them |
| `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2.sha256` | checksums, to check the downloads |
| `FLASHING.md` | the flashing steps, for developers |

The long name lists what is inside: Zimodem 4.0.3, VPIC 1.1, VCHIP 1.0,
VTLS 1.1, VFILE 1.0 and VMP3 1.2.

Then follow [Flashing the modem](Flashing-the-modem.md).

## Certificates (Veranda Zimodem 1.1 and later)

A secure connection (TLS: https, Gemini) is made by the card, not by the
X16. The card now checks three things:

- the certificate is signed by an authority the card knows (113
  authorities, Mozilla's list, the same as in Firefox);
- it is for the name you dialled;
- it is in date.

A connection that fails the check is refused, and the program says why.

To check dates, the card sets its own clock from the internet (NTP) as
soon as it is on Wi-Fi. This is not the X16's clock, and there is
nothing to set. For the first few seconds after the card starts,
`AT+VTLS?` says `CLOCK=0`.

**Your own server with a self-signed certificate** (a BBS or mail server
at home) is refused while checking is on. Type `AT+VTLS=0` in Term,
connect, and type `AT+VTLS=1` afterwards. With checking off the
connection is encrypted but not checked, as with stock Zimodem: use this
only for servers you run, on a network you trust.

**Veranda Gemini**: Gemini capsules usually make their own certificates,
which the check would refuse. So Veranda Gemini turns the check off for
each capsule's connection only (`AT+VTLS=NEXT0`). Nothing else loses its
check.

### The AT+VTLS commands

You need them only for a server of your own. Veranda's programs need
nothing typed.

| Type | What it does |
|---|---|
| `AT+VTLS?` | shows the setting and the last connection's result |
| `AT+VTLS=0` | stops checking certificates, until the card restarts |
| `AT+VTLS=0` then `AT&W` | stops checking for good |
| `AT+VTLS=1` | checks them again (the default) |
| `AT+VTLS=NEXT0` | the next secure connection alone is not checked |
| `AT+VTLS=NEXT1` | cancels `NEXT0` |
| `AT+VTLS=STARTTLS` | makes a plain connection secure (mail programs) |

`AT&F` (Zimodem's factory settings) turns checking back on.

### When the card refuses a connection

The card says `TLS ERROR` and a code. The programs show the reason in
words ("certificate not trusted"), or as "the modem's TLS error" and the
number. In Term, `AT+VTLS?` shows the last one on its `LAST` line.

| Code | The card says | In plain words |
|---|---|---|
| 1 | no connection | The server was not found or did not answer. Check the name and the Wi-Fi. |
| 2 | TLS handshake failed | The server speaks only an old kind of TLS, or none the card knows. |
| 3 | certificate not trusted | No authority the card knows signed it: a private server, or someone posing as the server. |
| 4 | certificate is for another name | The certificate is for another server. Dial the name, not an IP address. |
| 5 | certificate expired | The server's certificate is out of date, or the card's clock is wrong. |
| 6 | certificate not valid yet | Almost always the card's clock. |
| 7 | TLS handshake timed out | The network or the server is slow: try again. |
| 8 | not enough memory for TLS | Each secure connection needs about 40 KB of the card's memory: close another, or restart the card. |
| 9 | no plain connection to secure | STARTTLS without a plain connection (mail programs). |
| 10 | connection closed | The server closed the connection. |

More in [Troubleshooting](Troubleshooting.md#secure-connections-refused-veranda-zimodem-11).

## Privacy

- **Pictures, songs and radio stations**: the card fetches them itself,
  from the address in the page or the station. The same server sees the
  same request it would see without Veranda Zimodem. Nothing goes
  anywhere else.
- **File sharing**: the card answers only computers on your local
  network, only while Veranda File Share runs on the X16, and only with
  the PIN the X16 shows. Nothing goes out to the internet.

## FAQ

**Do I have to install it?** No. Veranda works with the card as it came.
You need Veranda Zimodem 1.2 only for Veranda File Share and for
internet radio.

**Does it change how Zimodem works?** No. Every Zimodem command works as
before. The one difference: secure connections are now checked (see
above). `AT+VTLS=0` turns that off.

**Will I lose my Wi-Fi settings?** Not with the usual way of flashing:
the card keeps its settings. With the second way (the merged file) you
may have to set up Wi-Fi again. See [Flashing the
modem](Flashing-the-modem.md#6-wi-fi-if-it-was-lost).

**Can I flash it from the X16?** No. You flash it from a PC (Linux, macOS
or Windows) over USB.

**Can I update it with Zimodem's AT&U command?** No. `AT&U` asks
Zimodem's own web site. `AT&U` alone only shows the versions, but
`AT&U6502` installs **stock** Zimodem over Veranda Zimodem. To update
Veranda Zimodem, flash the new release (step 4a of [Flashing the
modem](Flashing-the-modem.md)).

**Can flashing break the card?** It is very unlikely. The ESP32's loader
is in the chip itself, not in the flash, so a failed write can always be
written again. And with your saved backup, the card goes back exactly as
it was.

**I have an older Veranda Zimodem. Do I need 1.2?** For File Share and
internet radio, yes. Update with step 4a of [Flashing the
modem](Flashing-the-modem.md#updating-to-a-newer-veranda-zimodem): it keeps
the card's settings.

**Where is the source?** In
[https://github.com/veranda-x16/veranda-zimodem](https://github.com/veranda-x16/veranda-zimodem),
under the Apache License 2.0, as Zimodem itself; much of the new code
(the picture, music, TLS, file and radio parts) is under the MIT
licence. Its own documents explain each command:
`VPIC.md`, `VCHIP.md`, `TLS.md`, `FILES.md`, `MP3.md` and `FLASHING.md`.

## See also

- [Flashing the modem](Flashing-the-modem.md): save the card's
  firmware, put Veranda Zimodem on it, check it, go back.
- [Network setup](Network-setup.md): the card, Wi-Fi, security.
- [Troubleshooting](Troubleshooting.md#the-modem-does-not-answer): when
  the modem does not answer.
