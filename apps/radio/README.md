# Veranda Radio

Stations of music from the web on the X16's own chips (DECISIONS
V430-V439; the manual: `docs/manual/Radio.md`):

- **chip music** (VGM, VGZ, vgmrips.net's ZIP packs; YM2151 and SN76489)
  through the Wi-Fi card's optional Veranda Zimodem firmware: its
  `AT+VCHIP` (veranda-zimodem's `VCHIP.md`) fetches the file, retimes the
  writes to VERA's frame (59.52 Hz), retunes a 4 MHz YM2151 to the X16's
  3.58 MHz, maps the SN76489 to the PSG, and sends ZSM's commands;
- **ZSM**: the firmware's stream, or fetched by the X16 (HTTP/1.0 through
  vrnet, https by the modem's ATCS) straight into the ring;
- **MIDI**: fetched whole into RAM banks and played by MooingLemur's
  Melodius (MIDI Player's copy in `apps/midiplay/vendor/melodius`,
  assembled from there: one source for both programs);
- files on the card (ZSM, MIDI);
- **internet radio** (V960-V979, V1090-V1099): an MP3 station that the
  firmware's `AT+VMP3` (veranda-zimodem's `MP3.md`) fetches, decodes,
  mixes to mono, resamples to VERA's rate and sends as IMA ADPCM;
  `pcm.s` decodes it into VERA's PCM FIFO from the interrupt. Rate 42
  (16,021.7 Hz) over the fast link of VMP3 1.1, else rate 21 (8,010.9 Hz)
  over vrnet.

## How it fits

- **Main RAM**: `main.c` (the start; everything that maps another RAM bank:
  the ring, the stations' text, MIDI files into banks; the doors into the
  overlays), `play.s` (the players, ticked by `intTopVector`), Melodius,
  `../sysui/sysui.c`, vrnet. The C stack is 1.5 KB (the test build's 1 KB).
- **Overlay 1** (appBank): `ui.c`, the window (MIDI Player's toolbar keys,
  signs and slider).
- **Overlay 2**: `net.c`, the stations and their songs, the firmware's
  stream, the card's files.
- **Overlay 3**: `http.c`, HTTP and the firmware's question; `inet.c`,
  internet radio (AT+VMP3, its reply's records into the PCM ring).
- **Overlay 4**: `pcm.s`'s decoder (2.4 KB with `imatab.inc`, made by
  `imatab.py`), copied to `$A000` of each of the PCM ring's 8 banks.
- **Overlay 5**: `find.c`, the Find stations window (appBank while it is
  shown; `share.c` in main RAM is what both windows draw with).
- **Overlay 6**: `finddata.c`, the station directory's requests and its
  CSV answers, the user's `STATIONS.TXT` written; `vrcommit.s`.
- **Overlay 7**: `hq.c` and `hqlink.s`, the modem's fast link, its
  buffers and the CRC's table; a station's status in words.
- **Overlay 8** (test build only): `tests/radio_play.c`.
- **RAM banks**: the records, 2 for the ring (16 KB: a few seconds to
  minutes of music), 1 for the stations' text, 1 for a station's list,
  a MIDI file's own (up to 32), 8 for the PCM ring while a station
  plays (pages `$AA-$BF` of each: 176 blocks, 5.5 s at 16 kHz, 11 s at 8;
  4 banks when memory is short), 4 for the stations
  found (from the first search; 2 or 1 when memory is short: 32 a bank).

## Internet radio (pcm.s, inet.c)

`pcm_irq` is the program's `intFirstVector` while a station plays: vrnet's
`SerIrq`, then (the ring's bank mapped) the decoder: samples until the
FIFO is full, at most 32 an interrupt at 16 kHz and 10 at 8, so the FIFO
(128 ms at 16 kHz) is kept full and carries the sound over the link's
12 ms with the interrupts off. A line or frame interrupt that came while
it decoded is served before it returns (V1091). 16-bit samples (IMA's
predictor). The main loop (`inet.c`) reads the reply only when the ring
has a free page; over vrnet it turns on the one XON ahead while a
station plays (the stream then comes at the line's rate; off again at
the stop).

**The fast link** (`hq.c`, `hqlink.s`; V1090-V1095): `AT+VMP3?` must
say `LINK`; then `AT+VMP3=460800`, the line at that rate, and the X16
asks for each 512 bytes with a frame, reads the answer with the
interrupts off, its CRC-32 worked out as the bytes come. `hq_on` is 1
while the line is the link's: vrnet rests, and whatever needs the modem
(a search, the next station, Alt+Tab, the end) says goodbye first. A
rate that does not hold is left for the next one: 460,800, 230,400,
vrnet at 8 kHz. `RADIO.CFG` in the system's data folder keeps the one
that worked; after three stations played well the next faster one is
tried again.

## Find stations (find.c, finddata.c; V1080-V1086)

radio-browser.info's `/csv/stations/search` over plain HTTP/1.0
(`codec=MP3&hidebroken=true`, 25 a page): de1, else all, once. The CSV is
half the JSON's size; its first line says which column is which. Parsed
a byte at a time into a 256-byte record (`struct fstation`), the records
in RAM banks. `op` is `OP_FIND` meanwhile, so net.c leaves the socket
alone. A station found is played as a station of one song whose text is
in `list_bank` (`cur_st` `ST_FOUND`). `STATIONS.TXT` is written whole as
`~RADIO.TMP`, its size read back, then `vr_commit`.

## The players (play.s)

`eng_mode` chooses: `E_STREAM` (ZSM version 1's commands from the ring,
the YM2151 and the PSG written directly; a step of 8.8 ticks a frame for
a ZSM's own rate) or `E_MIDI` (Melodius). The main loop reads the socket
only when the ring has room, so the modem sends no faster than the music
plays. An underrun (the ring short of the next command) holds the music
for that frame and is counted.

**Stage 2 (MOD)** would be a third mode: the module fetched whole into
RAM banks as a MIDI file is (`K_MOD` entries are recognised already),
MOD Player's engine (x16-mod, `make veranda`) beside Melodius.

## Building

    make          Radio.cvt (against ../../build/sdk)
    make test     the test build (RD_TEST)

Gate: `tools/gate_radio.sh`.
