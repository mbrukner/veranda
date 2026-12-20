# Veranda Maps

**Veranda Maps** shows OpenStreetMap's maps on the X16: move around with
the arrow keys or the mouse, zoom in and out, search for a place by its
name, go to a latitude and longitude, and keep the places you like. It
works through the Wi-Fi modem (see [Network setup](Network-setup.md)).

The map is OpenStreetMap's standard map, drawn by its volunteers' tile
server, or OpenTopoMap's map with contour lines (Settings). Its data is
© OpenStreetMap contributors, and the bottom bar always says so.

![Veranda Maps: Warsaw](img/maps.png)

## Start it

Double-click **Veranda Maps** in `/VERANDA/APPS/Internet`. It opens where you left
it the last time (at first: Warsaw). The screen is 320 x 240 in colour:

- **The top bar**: **Menu**, the place's name, **Search**, and the zoom
  level between **-** and **+**.
- **The map.** Each piece (a *tile*, 256 x 256 pixels) comes from the
  tile server; until it is there you see the plain ground.
- **The bottom bar**: the scale (a bar and its length, "500 m", "2 km"),
  what is loading or the latitude and longitude of the middle, and the
  map's attribution.

## Move around

| | |
|---|---|
| Arrow keys | move the map (64 pixels) |
| Drag with the mouse | move the map with the pointer |
| **+** / **-**, the wheel, the bar's buttons | zoom in and out (levels 2-19; OpenTopoMap 2-17) |
| **/** or **F**, or **Search** | search for a place |
| **G** | go to a latitude and longitude |
| **H** | home |
| **Shift+H** | make this place home |
| **B** | keep this place (it asks for a name) |
| **P** | the places kept |
| **S** | settings |
| **M** or **Tab**, or **Menu** | the menu: everything above |
| **Esc** | close a list; else quit |

Zooming keeps the middle of the map where it is.

## Search for a place

Press **/** (or **Search**), type a name ("Krakow", "Eiffel Tower",
"Main Street, Springfield") and press Return. The search is
OpenStreetMap's **Nominatim**; it finds towns, streets, buildings,
mountains and more. A list of up to 8 places comes: choose one with the
arrow keys and Return, or click it. The map goes there at a zoom that
shows the whole place.

Nominatim is a free service run by volunteers. Veranda Maps asks it only
when you press Return (never while you type) and at most once a second.

## Go to a latitude and longitude

Press **G**. The box shows where you are, as `latitude, longitude,
zoom`; type another place in the same way, for example
`52.2297, 21.0122, 12` or `40.7484 N 73.9857 W`. South and west are
negative numbers, or S and W after them. The zoom may be left out.

## Home and places

**H** goes home; **Shift+H** makes the place shown home. **B** keeps the
place shown under a name you type (the place's name from a search is
offered). **P** lists home and up to 8 places kept: Return goes to one,
Delete (or Backspace) forgets one. They are kept in the settings file.

## Settings

Press **S** (or **Menu > Settings**). Return (or a click) changes the line
chosen; Esc closes the list.

- **Map**: OpenStreetMap or OpenTopoMap (or a tile server of your own,
  see below). Each has its own attribution in the bottom bar.
- **Tiles made by the modem: Automatic / Off.** With the optional
  Veranda Zimodem firmware on the Wi-Fi card (see below), the modem
  fetches each tile and makes it ready for the X16. Automatic uses it
  when it is there; Off never does.
- **Cache on the card**: 2, 4, 8 (at first), 16 or 32 MB.
- **Keep tiles for**: 7, 14 (at first) or 30 days.
- **Empty the cache** deletes every tile kept.

## Tiles made by the modem

Veranda Maps asks the Wi-Fi card once whether it has the optional
**Veranda Zimodem** firmware (`AT+VPIC`, the same that makes Veranda Web's
pictures fast). With it, the card's ESP32 fetches each tile and decodes
it, and the X16 only stores and draws it: a tile takes a few seconds,
mostly the serial line. A tile has up to 225 colours (15 palettes of
15); an early test build of the firmware (`VPIC 1.0`) makes 15. See
[Veranda Zimodem](Veranda-Zimodem.md) and [Flashing the
modem](Flashing-the-modem.md).

[Veranda Zimodem](https://github.com/veranda-x16/veranda-zimodem) 1.1
and later also check the tile server's certificate, whether the card or
the X16 fetches the tile; a custom tile server with a self-signed
certificate is refused (see
[Troubleshooting](Troubleshooting.md#secure-connections-refused-veranda-zimodem-11)
for `AT+VTLS=0`).

Without it (the card's own Zimodem), the X16 fetches the PNG file and
decodes it itself. That is slower (some half a minute a tile); the
status line says "(X16: slower)" and the map is hidden while a tile is
decoded, then drawn again. Either way each tile is kept in the cache, so
the next time it comes straight from the card.

## The cache

Tiles are kept in `/VERANDA/.SYSTEM/MAPS` (each a `.vmt` file of about
10-60 KB). A tile shown again comes from there, without the network. A
tile older than the days kept (14 at first) is shown and fetched again.
When the cache is larger than its size, the oldest tiles are deleted.
The settings file is `/VERANDA/.SYSTEM/MAPS/MAPS.SET`.

## A tile server of your own

`MAPS.SET` is a text file, a setting a line. For another tile server
add, for example:

    tiles=custom
    custom=https://tile.example.org/{z}/{x}/{y}.png
    custom.name=Example
    custom.attrib=(c) OpenStreetMap contributors, (c) Example
    custom.zoom=18

`{z}`, `{x}` and `{y}` are the tile's zoom and numbers; the tiles must be
256 x 256 PNG pictures. Use only servers whose rules allow it, and give
their attribution.

## The rules of OpenStreetMap's servers

OpenStreetMap's tile server and Nominatim are run by volunteers with
donated money. Veranda Maps follows their usage policies: it says who it
is (`VerandaMaps/1.0 (Commander X16)`), fetches only the tiles you look
at, keeps them for a week or more, and searches at most once a second.
Please do not use it to download areas in bulk.

## Limits

- The map is 320 x 200 pixels of 256 x 256 tiles at their own size;
  there is no rotation and no route finding.
- Only PNG tile servers.
- A view needs up to 6 tiles; the first time a place is shown they come
  one after another.
- The places' names show Veranda's characters (ISO-8859-16: Polish,
  German, French and more) in the Gate Sans font from
  `/VERANDA/FONTS`; a letter Veranda lacks shows without its accent.
  Without Gate Sans the names show without accents.
