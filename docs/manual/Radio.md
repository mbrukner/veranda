# Veranda Radio

Veranda Radio plays stations of music from the web on the X16's own
chips, the YM2151 and VERA's sound generator (PSG), one song at a time:

- **Chip music**: VGM and VGZ files and [vgmrips.net](https://vgmrips.net)'s
  ZIP packs, arcade and computer songs for the YM2151 and the SN76489.
  The Wi-Fi card's ESP32 makes them into the X16's register writes; this
  needs the optional **Veranda Zimodem** firmware on the card (below).
- **ZSM**, the X16's own music, and **MIDI files** (played by MooingLemur's
  Melodius, MIDI Player's engine): these work with the usual Zimodem too.
- **Internet radio**: MP3 stations (Icecast, SHOUTcast, a PLS or M3U
  playlist), played on VERA's PCM with the station's titles. The card's
  ESP32 decodes the MP3; this needs Veranda Zimodem 1.2 or later, and
  its newest version for the better sound, 16 kHz (below).
  **Find stations** searches a public directory of them.

Version 1.1, MIT licence. In `/VERANDA/APPS/Music and Video` as `Veranda Radio.cvt`.

![Veranda Radio playing a track of a pack](img/radio.png)

## The window

The toolbar: Previous, Play/Pause, Stop, Next, the volume (0-10),
**Find stations** (below), **Shuffle**. The **stations** at the left: double-click one (or Return) to
tune in; at a song's end the next plays. **Now playing**: the title,
game, system and composer, the track of a pack, the time, the chips
("retuned": a 4 MHz chip's notes moved to the X16's), the buffer. Below,
a meter for each voice. The status bar says what Radio does and which
firmware the card has.

Keys: Space play/pause, Esc stop, Right/Left next/previous, + and -
volume, S shuffle, Up/Down a station, Return tune in, F or Ctrl+F find
stations, Delete remove the station from the list (it asks first),
Ctrl+Q quit. Stations > Read the stations again after you edit them.

## Find stations

**Find stations** in the toolbar (or F, or the Stations menu) opens a
window over [Radio Browser](https://www.radio-browser.info), a free
public directory of internet stations that its users keep. With nothing
playing it shows the most popular stations at once.

![Find stations: the most popular ones](img/radio-find.png)

- **Name**: any part of a station's name.
- **Country**: its two letters (PL, DE, US) or part of its name in
  English (Poland, Switz).
- **Genre**: one of the words stations are filed under: jazz, news, 80s.
- **Order**: Popular (the most votes first), Name, or Bitrate (the
  highest first).

Fill in any of them, or none, and press **Find** or Return. The list
shows each station's name, country and bitrate as they come, 25 at a
time; **More stations** adds the next 25, up to 128. Only MP3 stations that
answered the directory's last check are asked for; the few that still
cannot play here (HLS, or an address longer than Radio's lists take, 157
characters) are left out, and the status bar says how many.

Double-click a station, or Return in the list, plays it at once. Under
the list is what is playing, else the chosen station's address. **Add to
my stations** writes it into `/DOCUMENTS/STATIONS.TXT`, your own list
(below); if you have none yet it is made first, with the stations Radio
comes with. A station already in it is not added twice. The list holds
100 stations and 8 KB of text. To take one out, choose it in the Radio
window and press Delete, or Stations > Remove from the list.

The Wi-Fi card carries either a station's music or the directory's
answer, so a search stops the music; the window says so. When music
plays as the window opens, it waits for you to press Find. **Back to Radio**
(or Esc, or the close box) leaves the music playing.

Keys: Tab and Shift+Tab go through the fields, the order and the list;
Return finds, or plays from the list; Up/Down and Page Up/Page Down go
into the list from anywhere; in the list A adds, M gets more, Space plays
or stops; Ctrl+F finds, Ctrl+G more, Ctrl+A adds, Ctrl+T stops; Esc
stops a search, else goes back.

A server of the directory that does not answer is left for another one,
once; then the status bar says "The station directory does not answer".
If the answer stops half way the stations that came stay, and More asks
for the rest. Names are shown in Veranda's letters: accents Veranda
lacks are dropped, and a station whose name is in another alphabet
shows its address's host. The directory is told the program's name and
version and what you search for, nothing else; Radio does not report
which stations you play.

Searching works with the usual Zimodem too; playing a station needs
Veranda Zimodem 1.2 or later (below).

## The stations

Radio reads `/DOCUMENTS/STATIONS.TXT` when it is there, else
`/VERANDA/STATIONS.TXT` (the ones it comes with). Find stations' Add to
my stations makes your own list; or copy that file to `/DOCUMENTS` and
edit it:

    [My station]
    https://vgmrips.net/files/Arcade/Capcom/Forgotten_Worlds_%28CP_System%29.zip
    https://example.org/song.vgz
    https://example.org/tune.zsm
    https://example.org/piece.mid
    /MUSIC/MYSONG.ZSM

`[Name]` begins a station, then a song a line (an address, or a file on
the card): `.vgm`, `.vgz`, `.zip` (a pack: all its tracks) chip music;
`.zsm`; `.mid`. `list <address>` reads the songs from a text file on the
web. Lines starting `#` are notes. `.mod` modules come later.

An internet radio station is a line `radio <address>`, its stream's
address (often ending `/stream`, `.mp3` or `/mp3/128`) or a playlist's
(`.pls`, `.m3u`):

    [Radio Swiss Jazz]
    radio https://stream.srg-ssr.ch/srgssr/rsj/mp3/128

Only MP3 stations play: an AAC, Ogg or HLS (`.m3u8`) station says so.
Many stations list their stream addresses on a page for internet radios
or "other players"; pick the MP3 one, 128 kbps or less.

Its stations: Radio Swiss Jazz and Radio Swiss Classic (SRG SSR, who
give these addresses for internet radios); Capcom CP System, Sega System 16, Sharp X68000 and Tandy
1000 packs from vgmrips.net; ZSMKit's demo songs (MooingLemur, MIT, on
GitHub); classical MIDI from [The Mutopia Project](https://www.mutopiaproject.org)
(Creative Commons). The music stays on those sites and belongs to its
composers and publishers (the packs are their rippers' work): Radio
fetches a track only when it plays it, from a pack only its directory
and that track, never the whole pack.

## The firmware: Veranda Zimodem

Chip music needs Veranda Zimodem on the card (TexElec's Serial & ESP32
Network Card): Zimodem with `AT+VCHIP` (and Veranda Web's `AT+VPIC`)
added. Without it a chip-music station says "Veranda Radio needs the
optional Veranda Zimodem firmware", once; MIDI, ZSM and the card's files
still play. Get it from the latest release of
[Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem/releases);
[Flashing the modem](Flashing-the-modem.md) shows how to save the card's
own firmware first, flash it over USB and go back, and
[Veranda Zimodem](Veranda-Zimodem.md) how to tell which firmware the
card has (`AT+VCHIP?` in Term). Veranda Zimodem 1.1 and later also
check the certificates of the card's own https fetches: a refused one
is a network error (Term's `AT+VTLS?` says why).

## Internet radio

Double-click an internet station: "Tuning in..." while the card connects,
then about a second and a half of sound is gathered and it plays. Now
playing shows the song's title as the station sends it, the station's
name, "Internet radio, MP3 128 kbps", and in Chips the stream's rate and
the X16's ("44.1 kHz stereo, played at 16 kHz"). The buffer shows how much is gathered (up to about 5 seconds at
16 kHz, 11 at 8 kHz). The volume works as
for the chips; Pause mutes and the station goes on without you (a live
stream): Play takes it up from now. When the station's stream breaks the
card asks for it again by itself (the status bar says so) and the
music goes on. When data between the card and the X16 is lost or
damaged on the way, the X16 asks the card for it again; if the link to
the card breaks while a station plays, Veranda Radio asks for the
station again by itself, up to three times in a row, while what is
already gathered plays on ("Data from the modem was lost: asking
again"). A station that does not answer within a minute, or a stream
that sends nothing for 45 seconds, stops with a line in the status bar
saying so ("The station did not answer", "The stream stopped"). Esc
stops a station at any time.

The sound is mono, at one of two qualities:

- **16 kHz** when the card's firmware has the fast link (`AT+VMP3?` in
  Term shows `LINK`), at 460,800 or 230,400 baud: clearer speech, and
  cymbals and strings that 8 kHz cuts off.
- **8 kHz** without it, or when the line to the card does not keep up:
  about the quality of AM radio.

Radio chooses by itself. When the fast link does not hold it says "The
line to the modem is unsteady" and takes the next slower way, while the
gathered sound plays on. `RADIO.CFG` in Veranda's data folder keeps what
worked; after three stations played well the faster one is tried again
at the next start.

Internet radio needs **Veranda Zimodem 1.2 or later** on the card;
with older firmware the station says "Internet radio needs Veranda
Zimodem 1.2 on the modem".

## Choosing the sound

Two items in the **Radio** menu set how internet stations come over the
fast link; each click moves to the next choice, and Radio keeps them in
`RADIO.CFG`. A station that is playing is asked for again at once.

- **Internet sound**: the rate, 16 kHz (the default), 22.1, 24.4, 32,
  44.2 or 48.8 kHz. A higher rate keeps more of the treble.
- **Samples**: 4-bit (the default: compressed, so it needs the least from
  the line), 8-bit or 16-bit (plain samples: less work for the X16 per
  sample, but two or four times the bytes over the line).

Anything above 16 kHz 4-bit uses more of the X16: the desktop and other
programs may feel slower while a station plays, and the line to the card
runs at 921,600 baud where it can. Rates above 24.4 kHz and 16-bit samples
need Veranda Zimodem whose `AT+VMP3?` answer says `VMP3 1.2` (it lists
`PCM16` and `RATE128`); 8-bit and rates up to 24.4 kHz work with
`VMP3 1.1` too.

When the card does not take a choice, or the line or the X16 cannot keep
up with it, Radio says so in the status bar ("The modem did not take that
sound setting: 16 kHz 4-bit", "The X16 or the line did not keep up: 16 kHz
4-bit sound") and plays at 16 kHz 4-bit for now; your choice stays as it
is and is tried again when you next choose it or start Radio.

## Good to know

- The music goes on while a menu is open; a box (About) and Alt+Tab
  pause it until it closes or you come back. Internet radio goes on
  while the window is being drawn; at 16 kHz a box or Alt+Tab ends the
  link to the card, and Radio asks for the station again when you are back.
- Chips the X16 lacks (YM2612, samples, a second YM2151) are left out;
  a 4 MHz song's vibrato is a little slower.
- A song plays through and its loop once more. Files: MIDI up to 256 KB,
  chip music up to 112 KB.
- System sounds use PSG voices 14 and 15.
- Song tags and file names with Polish letters (and the rest of
  Veranda's characters) show in the Gate Sans font from
  `/VERANDA/FONTS`; a letter Veranda lacks shows without its accent.
