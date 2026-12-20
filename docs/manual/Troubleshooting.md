# Troubleshooting and FAQ

## The modem does not answer

What the programs say, and what to check:

| Message | What to check |
|---|---|
| "There is no serial card" (Term), "no network card" | The card is seated in its slot. Its DIP switches put it in one of the ten places from `$9F60` to `$9FF0` (the factory's is `$9FE0`). In Term: Settings, **P** looks for it. |
| A MIDI card taken for the modem | About this X16: **Choose modem**. |
| "The modem does not answer" | The ESP32 runs Zimodem. Turn the X16 off and on (Zimodem keeps its speed until it is powered off). Try About this X16 > **Ask the modem**. Just flashed the card? See [Flashing the modem](Flashing-the-modem.md#troubleshooting). |
| "Could not connect (refused, or no such host)" | The host's name and port. The Wi-Fi: in Term type `ATI2` to see the modem's IP address. For Gemini, Claude, Ask and Update from GitHub: your Zimodem must know `ATCS` (see [Network setup](Network-setup.md#4-tls-does-your-modem-know-atcs)). |
| "No answer in 15 seconds", a server that stops sending for 30 seconds | The network or the server is slow or down. Try again later. |
| "Is claude_bridge.py running on the PC?" | Start the bridge on the PC. Check the PC's address and port 8642, and the PC's firewall. |
| "File sharing needs the Wi-Fi card's Veranda Zimodem 1.2 or later.", "Internet radio needs Veranda Zimodem 1.2 on the modem" | The card has stock Zimodem or an older Veranda Zimodem. Check with `AT+VFILE?` in Term, then update: [Veranda Zimodem](Veranda-Zimodem.md), [Flashing the modem](Flashing-the-modem.md). |
| "certificate not trusted", "the modem's TLS refused it", "the modem refused the secure connection (TLS)", "the modem's TLS error 3" | Your modem runs Veranda Zimodem 1.1 or later, which checks the server's certificate, and the check failed: see [Secure connections refused](#secure-connections-refused-veranda-zimodem-11). |

## Secure connections refused (Veranda Zimodem 1.1)

[Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem) 1.1
and later check the certificate of every secure (TLS) connection the
modem makes (`AT+VTLS?` in Term answers `VTLS 1.1 ...`); stock Zimodem
and the earlier Veranda Zimodem builds (`vpic1.0`, `vpic1.1`, `vchip1.0`:
`AT+VTLS?` answers `ERROR`) check none (which firmware the card has, and how to change it:
[Veranda Zimodem](Veranda-Zimodem.md), [Flashing the
modem](Flashing-the-modem.md)). When the
check fails, the modem gives a code, and the programs show it in words
(Veranda Claude: "Could not connect to api.anthropic.com (certificate not
trusted)") or as a number. In Term you can see the last one: type
`AT+VTLS?` (stock Zimodem answers `ERROR`); its `LAST` line has the code,
the host and the reason.

| Code | The modem says | What to check |
|---|---|---|
| 1 | no connection | The host's name, the Wi-Fi (as "refused, or no such host"). |
| 2 | TLS handshake failed | The server speaks only old TLS (before 1.2) or no cipher the modem has. |
| 3 | certificate not trusted | The server's certificate is self-signed or not signed by a known authority: a private server, or someone on your network posing as the server. |
| 4 | certificate is for another name | The certificate is not for the name dialled. Dial the name, not an IP address. |
| 5 | certificate expired | The server's certificate has expired, or the modem's clock is wrong. |
| 6 | certificate not valid yet | Almost always the modem's clock (below). |
| 7 | TLS handshake timed out | The network or the server is slow: try again. |
| 8 | not enough memory for TLS | Each secure connection needs some 40 KB of the modem's memory: close other connections, or restart the modem. |
| 9 | no plain connection to secure | (STARTTLS, for mail programs) |
| 10 | connection closed | The server closed the connection during the handshake. |

**The modem's clock.** Certificates have dates, so the modem sets its own
clock from the Internet (NTP) as soon as it is on Wi-Fi. This is not the
X16's clock. Right after the modem starts, or on a network that blocks
NTP, the dates may not be checked yet (`AT+VTLS?` shows `CLOCK=0`); a
wrong clock gives codes 5 and 6.

**Your own server with a self-signed certificate** (a BBS or mail
server at home): in Term, `AT+VTLS=0` turns the check off until the
modem restarts (`AT+VTLS=0` then `AT&W` keeps it off; `AT+VTLS=1` turns
it back on). With the check off, connections are encrypted but not
checked, as with stock Zimodem: use it only on a network you trust.
Veranda Gemini needs none of this: it skips the check for capsules by
itself (`AT+VTLS=NEXT0` before each connection).

## Veranda Ask's sign-in

- **The helper on the PC never hears from the X16:** the PC's address
  and port 8643 are right in Settings; the PC's firewall lets port 8643
  in; the X16 and the PC are on the same home network.
- **The browser does not come back:** port 1455 must be free on the PC.
- **"Set the clock"** in the status bar: set the date, time and time
  zone (see [Date, time and time zone](Date-and-time.md)).
- **"The sign-in has ended: sign in again from your PC":** the sign-in
  was unused for 30 days, or you signed out elsewhere. Run
  `chatgpt_signin.py` again.
- **"The plan did not accept the sign-in (401). Kept.":** run the
  `--check` and look at `ASK.LOG`: see
  [Veranda Ask](Veranda-Ask.md#when-the-plan-refuses---check-and-asklog).
- **"Your ChatGPT plan can't be used in this app":** only Plus and Pro
  plans work. Use an OpenAI API key.

## The clock

- **The menu bar says "Set clock"**: the clock reads 1 January 2000
  (never set). Click it and set it. See
  [Date, time and time zone](Date-and-time.md).
- **The clock forgets the time** when the X16 is off: the X16's clock
  battery may be empty.
- **The time is one hour off** after a change to or from summer time:
  Veranda does not change it by itself. Change the clock and the time
  zone by hand.

## A program does not start

- **"Cannot start it:"** with a reason. Often the reason is memory (RAM
  banks). Veranda runs on 512 KB, but programs put aside with Alt+Tab
  keep their memory. **Right-click** them in the dock and choose
  **Quit**, then try again. [About this X16](About-this-X16.md) shows
  which programs hold how many banks.
- **"No application opens this file."**: no program in the folder,
  `/VERANDA/APPS` and its folders, `/VERANDA` or the top folder takes
  that extension. Use
  **File > View** to look at it.
- **"No memory to put it aside." / "Quit it, losing its work?"** after
  Alt+Tab: there is not enough memory to keep the program. Answer No,
  save your work, and quit other programs that are aside.
- **A program is missing**: check the folders of `/VERANDA/APPS`
  (Office, Internet, AI, Graphics, Music and Video, Games, Programming,
  Tools). Some programs (SID
  Player, Lighthouse Pinball, Harbour Walls) are not in every package.
- On a 2 MB machine, programs have more room for documents.

## The crash box

If a program stops with an error, Veranda shows a box:

- "The program **name** stopped."
- why: "It ran into a BRK at $xxxx", "It called Panic at $xxxx" or "Its
  stack was full at $xxxx", and the RAM bank.

Click **OK**. The desktop comes back with Veranda's kernel restored from
its copy in RAM. The program's unsaved work is lost.

![The crash box](img/panic.png)

**Photograph the box** before you click OK: the name, the reason and the
address help to find the bug.

## Where the logs are

| File | What is in it |
|---|---|
| `/VERANDA/.SYSTEM/ASK.LOG` | Veranda Ask's last renewal and last request (no tokens) |
| `/VERANDA/.SYSTEM/LAYOUT.LOG` | what Veranda Setup moved where |
| `/VERANDA/UPDATE.LST` | the build installed (its first lines) |
| About this X16 > **Copy** | the machine's facts on the clipboard |

## Undo an update

In [Veranda Update](Veranda-Update.md) choose **Undo last update**. It
puts back the files the last update replaced, from
`/VERANDA/.SYSTEM/OLD/<build>/`, and removes the files it added. Only the
last update can be undone.

If Veranda does not start any more after an update, see
[Veranda does not start](#veranda-does-not-start) below.

## Veranda does not start

Instead of the start screen's bar, the X16 may show one of these
messages in capital letters and stop at `READY.`:

- **VERANDA.SYS NOT FOUND**: the system file `VERANDA.SYS` is missing
  from `/VERANDA`. Copy it from the package, or copy a whole package's
  `VERANDA` folder over the card's.
- **VERANDA.PRG AND VERANDA.SYS ARE NOT OF ONE BUILD (AN UPDATE CUT
  SHORT?)**: the two system files come from different versions of
  Veranda, for example because the power went off during an update.
  Veranda does not start with them. Put the old system files back with
  RESCUE, as the message says.

**RESCUE** is a small BASIC program in `/VERANDA`. At the `READY.`
prompt type `DOS"CD:/VERANDA"`, then `LOAD"RESCUE"` and `RUN`. It puts
the system files of the last update back from
`/VERANDA/.SYSTEM/OLD/<build>/` and says which ones it put back. Then
type `BOOT`, open Veranda Update and choose **Undo** when it asks (see
[Veranda Update](Veranda-Update.md#if-veranda-does-not-start-after-an-update)).

Without RESCUE: put the card in a PC and copy the files from
`/VERANDA/.SYSTEM/OLD/<build>/` back to their places (the file
`UNDO.LST` in that folder lists where each one belongs), or copy a whole
package's `VERANDA` folder over the card's.

## How to report a bug

Please give:

1. **What you did**, step by step, and what you expected.
2. **A photo of the screen** when it goes wrong (the whole screen, sharp
   enough to read). For a crash: the crash box.
3. **About this X16**: click **Copy**, paste into [Veranda
   Edit](Veranda-Edit.md) or [Note Pad](Note-Pad.md), save, and send the
   text (or a photo of the About window). It has Veranda's build, the
   ROM, the memory and the card.
4. For network problems: the program's message, and for Veranda Ask
   `ASK.LOG`.

Report it on Veranda's public repository on GitHub.

## FAQ

**Can Veranda run my C64 GEOS programs?** No. Veranda uses GEOS's
programming interface, so GEOS programs with source code can be ported,
but it does not run C64 program files. [Archive](Archive.md) can copy
documents out of C64 GEOS disk images.

**Do I need 2 MB?** No. Veranda runs on a stock 512 KB X16. 2 MB gives
more room for documents and for programs put aside.

**Where are my files?** In `/DOCUMENTS`. **Disk > Documents** opens it.

**The screen went dark, or shows pipes, stars or a clock.** The screen
saver. Blank screen (and "Then the screen off") turns the video signal
off, so the monitor may show "no signal" or go to sleep. Move the mouse
or press a key: the program you were using comes back as it was.
Preferences sets the saver and the delay (its Screen saver page).

**How do I get back to BASIC?** **Options > BASIC (keep Veranda)**; come
back with `SYS 35328`. See [BASIC and back](BASIC-and-back.md).

**Does Veranda print?** To PDF files. See
[Files and folders](Files-and-folders.md#print-to-pdf).

**Is it safe to type passwords?** They are stored as plain text on the
card, and stock Zimodem does not check certificates (Veranda Zimodem 1.1
and later do). See
[Network setup](Network-setup.md#security-what-you-must-know).
