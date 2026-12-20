# Flashing the modem

This page puts [Veranda Zimodem](Veranda-Zimodem.md) 1.2 on the ESP32 of
TexElec's Serial & ESP32 Network Card. You do it from a PC (Linux, macOS
or Windows) over a USB cable. It takes about 15 minutes, most of it
reading.

It is optional: Veranda works with the card as it came. You need it for
[Veranda File Share](Veranda-File-Share.md) and for internet radio in
[Veranda Radio](Radio.md).

First get the tools and the files (What you need, below). Then:

1. Find the card's port.
2. **Save the card's firmware first.** This copy takes the card back at
   any time.
3. A short check before you write.
4. Write Veranda Zimodem (4a, the usual way, or 4b).
5. Check it on the X16.
6. Set up Wi-Fi again, only if it was lost.

The examples are typed in a terminal (Linux, macOS) or in Command Prompt
or PowerShell (Windows). Type one command per line, then press Return.

## What you need

- **The card**, and a way to connect it to the PC by USB. If the card
  has a USB socket, use it. If it has none, a USB-to-serial adapter
  (3.3 V) on the ESP32's RX0, TX0 and GPIO0 pins does the same, as for
  any ESP32 board. TexElec's product page does not describe the card's
  USB wiring.
- **A USB cable** that carries data. Some cables only charge.
- **Python 3** on the PC. Windows: from
  [python.org](https://www.python.org/); tick "Add Python to PATH" when
  you install it.
- **esptool**, Espressif's free flashing program. Install it with:

      python3 -m pip install esptool

  On Windows, type `python` or `py` where this page says `python3`.
  Then check it:

      esptool.py version

  It should say 4.x. (Newer esptool versions are called `esptool`,
  without `.py`: type that instead.)
- **The firmware files**, from the release page:
  [https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2](https://github.com/veranda-x16/veranda-zimodem/releases/tag/v1.2).
  Under **Assets**, download:
  - `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2.bin`:
    the firmware;
  - `boot_app0.bin`: a small file that makes the ESP32 start it;
  - `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2-merged.bin`:
    everything in one file, for step 4b only;
  - `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2.sha256`:
    checksums.
- **`parttable.py`**, a small helper from the firmware's repository:
  [tools/parttable.py](https://github.com/veranda-x16/veranda-zimodem/blob/v1.2/tools/parttable.py)
  (on that page: the download button, "Download raw file").

![The release page: the files are under Assets](img/zimodem-release.png)

Put all the files in **one folder**, and open the terminal in that
folder. On Linux you can check the downloads (macOS: `shasum -a 256 -c`
in place of `sha256sum -c`):

    sha256sum -c *.sha256

Each file should say `OK`. (A file you did not download says it is
missing: that is fine.) On Windows, `certutil -hashfile boot_app0.bin
SHA256` prints a file's checksum: compare it with the line in the
`.sha256` file.

**Then give the two firmware files short names**, in your file manager
(right-click, Rename). The names are long, and short ones are easier to
type:

| Downloaded as | Rename to |
|---|---|
| `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2.bin` | `vz12.bin` |
| `veranda-zimodem-4.0.3-vpic1.1-vchip1.0-vtls1.1-vfile1.0-vmp31.2-merged.bin` | `vz12-merged.bin` |

The commands on this page use the short names.

## 1. Find the port

Plug the card's USB into the PC. The card shows up as a serial port:

| System | The port |
|---|---|
| Linux | `/dev/ttyUSB0` or `/dev/ttyACM0`. Run `ls /dev/ttyUSB* /dev/ttyACM*` before and after plugging in: the new name is the card. |
| macOS | `/dev/cu.usbserial-...` or `/dev/cu.SLAB_USBtoUART`. Run `ls /dev/cu.*` before and after plugging in. |
| Windows | `COM3`, `COM4`... Open Device Manager, "Ports (COM & LPT)", and look for the new one. |

The examples below use `/dev/ttyUSB0`. **Type your own port in its
place**, for example `COM3` on Windows.

Now check that esptool can talk to the ESP32:

    esptool.py -p /dev/ttyUSB0 flash_id

`-p` is the port. Look for two lines: "Detecting chip type... **ESP32**"
and "Detected flash size: **4MB**" (the usual size). Your numbers in
the other lines will differ.

![An example: checking the files, finding the port, and flash_id](img/flash-port.png)

If esptool says "Failed to connect to ESP32: No serial data received",
put the ESP32 into its loader by hand: hold the card's **BOOT** button
(GPIO0), press and let go of its **RESET** (EN) button, then let go of
BOOT. Run the command again.

## 2. Save the card's firmware first

Do not skip this step. It copies the card's whole flash: its firmware
and its settings (your Wi-Fi network and password among them). **Keep
this file safe**: it takes the card back exactly as it was. Do not share
it: it holds your Wi-Fi password.

    esptool.py -p /dev/ttyUSB0 -b 460800 read_flash 0 0x400000 backup.bin

`-b 460800` is the speed. It takes one or two minutes. The file
`backup.bin` is 4 MB (4,194,304 bytes).

- If `flash_id` said 8MB, type `0x800000` in place of `0x400000`; for
  16MB, `0x1000000`.
- If 460800 gives errors, leave `-b 460800` out. It is slower, but works.

Then ask `parttable.py` which way to flash (step 4a or 4b):

    python3 parttable.py backup.bin vz12.bin

It lists the card's partitions. Read its **last line**:

- "**write the app at 0x10000 and boot_app0.bin at 0xe000**; the card
  keeps its settings": use **step 4a**. This is what a card with
  Zimodem's usual layout says.
- "no app slot at 0x10000 large enough ...: write the merged image at
  0x0": use **step 4b**.

![An example: saving the firmware, then parttable.py](img/flash-backup.png)

## 3. Before you write

- Close every other program that may use the port: a terminal program,
  the Arduino IDE, a serial monitor.
- Do not unplug the cable while esptool writes.
- Check again that `backup.bin` is there and is 4 MB.

## 4a. Write the firmware, keeping the settings (the usual way)

This is **one command**. It is too long for this page, so it is shown
on two lines: type it on one line, with a space where the line breaks.

    esptool.py -p /dev/ttyUSB0 -b 460800 write_flash
        0xe000 boot_app0.bin 0x10000 vz12.bin

This writes only two things: `boot_app0.bin` at `0xe000` and the
firmware at `0x10000`. The card's bootloader, its partitions and its
settings stay as they were, so it keeps its Wi-Fi network.

esptool says "Hash of data verified." after each file. At the end it
says "Hard resetting via RTS pin..." and the ESP32 restarts.

![An example of step 4a: esptool writes the two files (your numbers differ)](img/flash-write.png)

## 4b. Write everything in one file (only if parttable.py said so)

    esptool.py -p /dev/ttyUSB0 -b 460800 write_flash 0x0 vz12-merged.bin

The card's settings may be lost: set up Wi-Fi again afterwards
(step 6).

If the card does not restart after 4a or 4b, press its RESET button,
or switch the X16 off and on.

## 5. Check it

Put the card back in the X16 if you took it out. Start Veranda, then
[Term](Term.md). Do not connect anywhere. Type:

    AT+VFILE?

and press Return. Veranda Zimodem 1.2 answers `VFILE 1.0 921600` and
`OK`. The old firmware answered `ERROR`. Try the others too:

![Term: Veranda Zimodem 1.2 answers](img/zimodem-term-12.png)

`ATI` still shows Zimodem's banner, now version 4.0.3. The full list of
answers is in [Veranda Zimodem](Veranda-Zimodem.md#which-firmware-does-my-card-have).

Then try a program: start [Veranda File Share](Veranda-File-Share.md),
or play an internet station in [Veranda Radio](Radio.md).

## 6. Wi-Fi, if it was lost

After step 4b, or if `ATI2` in Term shows no IP address, set up Wi-Fi
again in Term:

    AT+CONFIG

and follow Zimodem's menu. Or type your network's name and password in
one command, then save it:

    ATW"YOUR-NETWORK,YOUR-PASSWORD"
    AT&W

(Type your own network's name and password in place of
`YOUR-NETWORK` and `YOUR-PASSWORD`.) See [Network
setup](Network-setup.md#3-join-your-wi-fi-network).

## Updating to a newer Veranda Zimodem

A card that already has Veranda Zimodem (any version) is updated in the
same way: **step 4a**, with the newer release's files. It keeps its
settings and its Wi-Fi network. A backup first (step 2) is still a good
idea.

Coming from a version before 1.1: secure connections are now checked.
A server of your own with a self-signed certificate is refused until
you type `AT+VTLS=0` (see
[Veranda Zimodem](Veranda-Zimodem.md#the-atvtls-commands)).

## Going back

**To exactly what the card had**: write your whole backup back, at
`0x0`:

    esptool.py -p /dev/ttyUSB0 -b 460800 write_flash 0x0 backup.bin

This puts back the old firmware and its settings, as they were.

**To stock Zimodem, without a backup**: flash Zimodem from TexElec's or
Zimodem's own downloads
([https://github.com/bozimmerman/Zimodem](https://github.com/bozimmerman/Zimodem)).
The card needs a build for the Commander X16 (`INCLUDE_CMDRX16`).

**To an older Veranda Zimodem**: step 4a with the older release's files
(the v1.0 release on the same releases page).

## Troubleshooting

**The port is not found** (no new `/dev/ttyUSB...`, no new COM port):
- Try another USB cable. Many cables only charge.
- Try another USB socket on the PC, without a hub.
- Windows and macOS may need the driver for the USB chip (often a CP210x
  or a CH340). Look in Device Manager for an unknown device.
- Linux: you may need to be in the `dialout` group (Debian, Ubuntu) or
  `uucp` (Arch). Add yourself, then log out and in again.

**"Failed to connect to ESP32"**:
- Another program has the port open: close it.
- Use the BOOT and RESET buttons (step 1).
- Check that you typed the right port.

**esptool finds another chip** (for example "ESP32-S3", not "ESP32"):
you are talking to another device, not the card's ESP32.
Unplug the other USB devices and find the port again. The card's chip
is a plain ESP32 (an ESP32-WROOM-32U module), not an ESP32-S2, S3 or C3.

**The flash size is not 4MB**: change the size in step 2 (`0x800000`
for 8MB, `0x1000000` for 16MB). Then `parttable.py` tells you the way.

**Errors while reading or writing**: leave `-b 460800` out (slower). Try
another cable or socket.

**The card does not answer in Term after flashing**: press its RESET
button, or switch the X16 off and on (Zimodem keeps its speed until it
is powered off). Try About this X16 > **Ask the modem**. Then see
[Troubleshooting](Troubleshooting.md#the-modem-does-not-answer).

**It answers, but has no network**: set up Wi-Fi again (step 6).

**`AT+VFILE?` still says `ERROR`**: the old firmware is still running.
Check that you wrote the 1.2 file (its name, as downloaded, ends in
`vmp31.2.bin`), and
that esptool said "Hash of data verified.". Then press RESET and try
again.

**Secure connections are refused** after flashing: see
[Troubleshooting](Troubleshooting.md#secure-connections-refused-veranda-zimodem-11).

**Something else is wrong**: write `backup.bin` back (Going back). The
ESP32's loader is in its chip, not in the flash, so a failed write never
stops you from writing again.

## FAQ

**Do I need to take the card out of the X16?** Only if you cannot reach
its USB socket. Switch the X16 off before you take the card out or put
it back.

**Is the backup the same for every card?** No. It holds your card's own
settings, with your Wi-Fi password. Keep it for your card, and do not
share it.

**Can I use another flashing program?** This page uses esptool, as the
firmware's own `FLASHING.md` does. Another ESP32 flasher can work too,
if it writes each file at the address given here, but this manual does
not describe one.

**I am a developer. How do I build the firmware?** See `FLASHING.md` and
`README.md` in
[https://github.com/veranda-x16/veranda-zimodem](https://github.com/veranda-x16/veranda-zimodem):
`./build.sh` with `arduino-cli` and the esp32 core 2.0.17.
