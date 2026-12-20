# The FujiNet Game System on Veranda

Veranda Games Lobby, Five Card Stud and Fujitzee (`apps/fujinet`,
DECISIONS V1000-V1019), Sea Battle (V1220-V1239), Texas Hold'em,
Blackjack and Fujirkle (V1200-V1219), FujiBarrage (V1240-V1259)
and Syn-Ack Wire (V1260-V1279)
let an X16 sit at the tables of the FujiNet community's multiplayer games, with people playing on Atari 8-bit, Apple
II, CoCo, Adam, MS-DOS and the other machines FujiNet serves. This page
is the client side of the protocol, as read from the lobby's and the
game servers' sources in December 2026, and what is and is not settled
about the X16 there.

Nothing here is FujiNet's code. The programs, their art and the test
stand-in (`tests/fujinet_fake.py`) were written for Veranda from the
protocol; see "Licences" below.

## The pieces

| Part | Where | What it does |
|---|---|---|
| The lobby | `https://lobby.fujinet.online/` (github.com/FujiNetWIFI/fujinet-lobby, Go, v5.5.7) | Game servers register there; clients ask it which games and tables there are |
| 5 Card Stud | `https://5card.carr-designs.com/` (github.com/FujiNetWIFI/servers, `5cardstud/server`) | The game: tables, bots, the deal, the bets |
| Fujitzee | `https://fujitzee.carr-designs.com/` (same repository, `fujitzee/server`) | The dice game, up to 6 players a table |
| Sea Battle | `https://battleship.carr-designs.com/` (same repository, `fujinet-game-system/battleship`; the lobby's "Battleship", appkey 5) | The naval game, up to 4 players a table (V1220-V1239) |
| Texas Hold'em | `https://th.carr-designs.com/` (same repository, `texasholdem/server`) | Hold'em poker, made from the 5 Card Stud server: up to 8 a table |
| Blackjack | `https://blackjack.carr-designs.com/` (same repository, `blackjack/server`) | Up to 5 players, each against the dealer |
| Fujirkle | `https://fujirkle.carr-designs.com/` (same repository, `fujirkle/server`) | A Farkle-style game of six dice to 10,000, up to 6 players |

All three are plain HTTP(S) GET requests with a query string; every
answer exists as JSON and, with `bin=1`, as a fixed binary record meant
for 8-bit clients. Veranda uses the binary forms only (no JSON parser in
main RAM). https:// goes through the Wi-Fi modem's TLS (vrnet,
Zimodem's ATCS), as Veranda Web and Update do.

## The lobby

AppKeys (the registry on the fujinet-firmware wiki, "AppKey Registry";
the public lobby's /viewFull of 2026-12-13): **1** 5 Card Stud, **3**
Fujitzee, **5** Battleship (Veranda's Sea Battle: the Lobby shows it by
that name; V1220), **8** Texas Hold'em, **9** Fujirkle, **12** Blackjack (others
listed there; Veranda lists them, marked "not on
the X16 yet"). The Lobby's table of the games it starts (appkey, the
program's file in the Games folder) is `progs[]` in `lobby/main.c`; the
games with a program are listed first, in that table's order.

| Request | Answer with `bin=1` |
|---|---|
| `GET /games?platform=P&bin=1` | count (1 byte), 2 reserved, then per game 19 bytes: appkey (1), name (16 + NUL), players online (1). 404 "No games available" when none |
| `GET /games/K?platform=P&bin=1` | count, 2 reserved, then per server 36 bytes: id (1), name (32 + NUL), max players (1), players now (1) |
| `GET /games/K/ID?platform=P&bin=1` | the server's address (64 + NUL) and the client's download address for P (64 + NUL) |
| `GET /viewFull` | every server as JSON (game, appkey, server, region, serverurl, status, maxplayers, curplayers, clients[{platform, url}], id) |
| `GET /version` | the lobby's version |
| `POST /server`, `DELETE /server` | (game servers only) register or drop a server with its client list |

The game server's address carries the table: `https://5card.carr-designs.com/?table=ai2`.
The Lobby writes it to `/VERANDA/.SYSTEM/GAMES.JN` and starts the game's
program, which reads and deletes it (FujiNet's own lobby passes it the
same way through an AppKey).

**The platform filter.** `platform` is required (400 without it) and is
compared, without regard to case, with the platforms in each server's
registered client list; a server without a client for P is not listed
for P. Lobby strings are not lower-cased.

One read-only `GET /viewFull` of the public lobby (2026-12-13) listed 66
servers. The platforms seen: adam, apple2, arcadia, astrocade, atari,
atari2600, atari5200, atari7800, c64, channelf, coco, coleco, h89,
intellivision, intv, lynx, model2, msdos, msx, nes, o2, pmd85, sms,
studio2, ti99. **No server lists x16.** 5 Card Stud's tables there
(ai2, ai4, ai6, basement, den) list clients for atari, apple2, adam,
msdos, coco, ti99, intv, model2, nes, atari5200 and atari2600; Fujitzee's
(ai2, ai4, kit, bar) a similar list.

So the Lobby asks for `x16` first and, when the lobby has nothing for it
(404), for `atari`. The tables are the same for every platform: the
filter only picks which client download is offered, which Veranda does
not use. For the X16 to be listed in its own right, the game servers'
operators would add `{"platform": "x16", "url": ...}` to their
registration; that is their decision (see "Open questions").

## 5 Card Stud

Every request but `/tables` names the table and the player:
`?table=ai2&player=Vera&bin=1` (spaces as `+`). The **player's name is
the seat**: the first `/state` with a new name takes a free seat; two
clients with the same name share one. Names are up to 8 characters.

| Request | What it does |
|---|---|
| `GET /tables?bin=1` | count, then per table 36 bytes: id (8 + NUL), name (20 + NUL), "p / m" (5 + NUL). `dev=1` lists the hidden dev1-dev7 tables |
| `GET /state?...` | the table as this player sees it (a seat taken on the first call) |
| `GET /move/CODE?...` | a move: FO fold, CH check, BB post (bring-in), BL bet low, BH bet high, CA call, RA raise; answers the state |
| `GET /leave?...` | leave the seat ("bye"; with `bin=1` an empty answer) |
| `GET /view?...` | watch without a seat |

The state with `bin=1` (strings lower-cased; numbers little-endian):

| Offset | Size | Field |
|---|---|---|
| 0 | 80 + NUL | the last result ("Clyd BOT won with a pair, Kings") |
| 81 | 1 | round: 0 waiting, 1-4 the streets, 5 the hand's end |
| 82 | 2 | the pot |
| 84 | 1 | the active player, relative to us (0 is us; -1 none: the round's end) |
| 85 | 1 | seconds left to move |
| 86 | 1 | 1 if watching |
| 87 | 1 | the number of valid moves |
| 88 | 5 x 13 | the moves: code (2 + NUL), its name (9 + NUL) |
| 153 | 1 | the number of players |
| 154 | n x 33 | each: name (8 + NUL), status (0 waiting, 1 playing, 2 folded, 3 left), bet (2), move (7 + NUL), purse (2), hand (10 + NUL: "KS??7H", ?? face down) |

The players are listed from us round the table. The rules as the server
plays them: ante 1, bring-in 2, low bet 5, high 10, a purse of 200; 39 s
to move (then the server moves for you), bots 3 s; a seat is dropped after
5 minutes without a request.

## Fujitzee

The same query (`table`, `player`, `bin=1`).

| Request | What it does |
|---|---|
| `GET /tables?bin=1` | as 5 Card Stud's |
| `GET /state?...` | the table (a seat taken on the first call) |
| `GET /ready?...` | before a game: ready, or not ready again |
| `GET /roll/KKKKK?...` | roll again; 5 characters, one a die: 0 keep, 1 roll |
| `GET /score/I?...` | put the dice in score row I |
| `GET /leave?...` | leave ("bye"; with `bin=1` an empty answer) |
| `GET /view?...` | watch (the public server: a 500, see "Real servers") |

The state with `bin=1`:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the number of players |
| 1 | 20 + NUL | the table's name |
| 22 | 40 + NUL | the prompt |
| 63 | 1 | round: 0 before a game, 1-13, 99 the game's end |
| 64 | 1 | rolls left (2 when a turn starts: the server makes the first roll) |
| 65 | 1 | the active player |
| 66 | 1 | seconds left |
| 67 | 1 | 1 if watching |
| 68 | 5 + NUL | the dice, "1"-"6" |
| 74 | 5 + NUL | keep or roll, as in /roll |
| 80 | 15 | the score each row would give now (signed; -1 not allowed) |
| 95 | n x 42 | each: name (8 + NUL), alias (1), 16 scores (signed 16-bit) |

Score rows: 0-5 ones to sixes, 6 the upper total, 7 the bonus, 8 three
of a kind, 9 four of a kind, 10 full house, 11 small straight (30), 12
large straight (40), 13 chance, 14 Fujitzee (50), 15 the total. -1 not
scored yet, -2 a watcher; before a game score 0 is the ready mark (1).
Up to 6 players; 45 s to move, bots 3 s.

(The JSON keys are short: n, p, r, l, a, m, v, d, k, c, pl[{n, a, s}];
the repository's README still shows older names.)

## Sea Battle

(V1220-V1239.) The upstream calls it "Battleship" (the server's
directory, its host name battleship.carr-designs.com, the lobby's game
name); Veranda's program, its file, icon and text say **Sea Battle**,
as the name is a trademark. Read from the server's source
(`fujinet-game-system/battleship`: main.go, gameLogic.go, gameState.go,
util.go) and the clients' (`fujinet-battleship`: stateclient.c,
misc.h), December 2026. The server's readme says "THIS PROJECT IS IN
PROGRESS": see "Unfinished" below.

Every request but `/tables` names the table and the player, as the
others (`?table=ai1&player=Vera&bin=1`), and Veranda adds `&v=2`, as
FujiNet's own clients do (API_CLIENT_VERSION "2").

| Request | What it does |
|---|---|
| `GET /tables?bin=1` | count, then per table 36 bytes as 5 Card Stud's; `dev=1` the hidden `test` table. The public tables: ai1 "AI - 1 on 1" (1 bot), ai2 "AI - 2 Bots", ai3 "AI - 3 Bots", r1 "Cape Fuji", r2 "High Seas" (no bots), listed last made first (r2 r1 ai3 ai2 ai1); the lobby's ids 1-5 in the order made |
| `GET /state?...` | the table as this player sees it (a seat taken on the first call; a watcher if a game is on); moves the game on (the countdown, the bots, a turn out of time) |
| `GET /ready/1?...`, `/ready/0?...` | before a game: ready, not ready (`/ready` alone toggles: "deprecated") |
| `GET /place/A,B,C,D,E?...` | the five ships, sizes 5 4 3 3 2 in that order: each its top left cell 0-99 (row x 10 + column) across, or 100 + the cell down; refused (nothing said) if a ship leaves the sea or touches another, or it is not the time to place |
| `GET /attack/P?...` | on our turn a shot at cell P (0-99): it falls on every rival still afloat who has no shot there yet; refused (the state unchanged) if no rival is open at P |
| `GET /leave?...` | leave the seat (bin=1: an empty answer, as the others) |
| `GET /view?...` | the state without moving it on |

The state with `bin=1` (strings lower-cased; the players listed from us,
watchers left out):

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the number of players n |
| 1 | 32 + NUL | the prompt ("place your five ships", "starting in 3", "clyd bot is the naval champion!": our own name becomes "you") |
| 34 | 1 | status: 0 before a game, 1 placing ships, 10 the game started, 11 the last shot missed, 12 hit, 13 sunk a ship, 99 the game's end |
| 35 | 1 | our status: 0 playing, 1 defeated, 2 watching, 3 ready, 10 still to place |
| 36 | 1 | the active player, relative to us (-1 none); at the game's end with v=2 the winner (v=1: -1) |
| 37 | 1 | seconds left to move (less the 4-second grace) |
| status 0: 38 | 20 + NUL | the table's name; then each player 10 bytes: name (8 + NUL), status |
| else: 38 | 1 | the last shot's cell |
| 39 | 10 (v=1: 5) | our five ships' codes (as /place; 0 before we placed), then at the game's end the winner's five |
| 49 (v=1: 44) | n x 10 or n x 115 | each player: name (8 + NUL), status, and once the game is on the 100 cells of their sea (0 not shot at, 1 hit, 2 miss) and their 5 ships (1 afloat, 0 sunk) |

So 59 + 10n bytes before a game, 49 + 10n while placing, 49 + 115n in a
game (509 bytes with four players). There is no "sunk" mark on a sea:
the cells of a sunk ship stay hits, and which ship sank is only in the
five flags.

The rules as the server plays them: up to 4 players, bots (Clyd, Meg,
Kirk) filling the AI tables and standing down for people; a countdown
of 31 s once one person is ready (3 s for one person alone with bots, 6
s when everyone is ready); every person must place; then the turns go
round, one shot each; 45 s to move (15 s after a turn ran out once, 250
s when one person plays bots), bots 3 s; a turn out of time is skipped,
not played; the last player with a ship afloat wins; the next game 10 s
after the end. A seat is dropped after 5 minutes without a request.

**Unfinished** (as of December 2026; the readme's "in progress"):

- The readme's state structure and example are "// TODO"; this page is
  from the code. Its `/tables` example shows the keys t, n, p, m, but
  the struct has no JSON tags (Table, Name, CurPlayers, MaxPlayers in
  JSON). The binary form, which Veranda uses, is as above.
- No time limit while placing ships: a person who never places holds
  the table (until they leave or stop asking for 5 minutes).
- `/state` and `/view` without a player index the players with -1 (a
  500), though the readme says `/view` needs only the table.
- `/place` and `/attack` that are refused answer the state as if nothing
  was asked: a client sees only that its status (10) or the turn did not
  change. Veranda checks a fleet and a shot itself first and says so
  when the server still did not take them.
- Our ships' bytes are 0 before we place, which is also a real code (a
  ship across at the top left cell): read them only once we placed.
- Leftovers of other games in the code: a countdown test against 6
  players (`totalHumansReady < 6`, with 4 seats), prompts for hits and
  turns commented out, `/updateLobby` and `/debugEndGame` routes.

**Against the public server** (developer note, 2026-12-19; V1228): from
the PC, not through the X16 or the emulator: a Python script's HTTPS
requests (the programs' User-Agent), the lobby's `/games/5` (read only:
ids 1-5 in the order above, 4 seats, 0 people), `/tables` (all five
tables 0 / 4: nobody seated), then one short sitting at ai1 ("AI - 1 on
1", the bot alone) as "Vera X16": /state, /ready/1, the countdown,
/place/0,119,40,66,98, three shots 1.5 s apart, /leave (ai1 0 / 4 after
it). Every answer was as the table above: 59 + 10n bytes before the
game (79), 49 + 10n while placing (69; the bot already placed, status
0, ours 10), 49 + 115n in the game (279); our ships' codes as sent;
our turn 245 seconds (250 for one person with bots, less the grace),
the bot's 0 (3 s less the grace); a miss 2 in the bot's cells and the
status 11. The program itself has not sat at the public server.

The stand-in (`tests/seabattle_fake.py`, loaded by
`tests/fujinet_fake.py`; its port in `port.seabattle`) plays the same
requests and layouts, with a bot of its own (it shoots next to an
unsunk hit, else a checkerboard cell). Veranda's client is
`apps/fujinet/sea`: Sea Battle.cvt in the Games folder; GAMES.CFG's
`seabattle=` points it at another server (it is read by the program
itself, and common/fjnet.c's name saving does not keep it: a test
setting).
## Texas Hold'em

The server was made from 5 Card Stud's (its readme says so) and keeps
its requests and its record, with the community cards added. The same
query (`table`, `player`, `bin=1`); `/tables`, `/state`, `/move/CODE`,
`/leave`, `/view` as 5 Card Stud's. The moves: **FO** fold, **CH**
check (the big blind's option too), **CA** call, **BL** bet 10 (the big
blind), **BH** bet 20, **RL** the smallest raise, **RH** a raise twice
as big, **AI** all-in (also a call for less); the server works out the
chips. The names it sends are cut at a word to 9 characters ("All-in
990" becomes "All-in").

The state with `bin=1` (5 Card Stud's, 11 bytes longer before the
moves):

| Offset | Size | Field |
|---|---|---|
| 0 | 80 + NUL | the last result ("Clyd BOT won with Two Pair, Kings and Eights") |
| 81 | 1 | round: 0 waiting, 1 before the flop, 2 the flop, 3 the turn, 4 the river, 5 the hand's end |
| 82 | 2 | the pot |
| 84 | 1 | the active player, relative to us (-1 none: a street's end) |
| 85 | 1 | seconds left to move |
| 86 | 1 | 1 if watching |
| 87 | 10 + NUL | the community cards ("AS5H2D" on the flop, 10 characters on the river) |
| 98 | 1 | the number of valid moves (5 at most sent) |
| 99 | 5 x 13 | the moves: code (2 + NUL), its name (9 + NUL) |
| 164 | 1 | the number of players |
| 165 | n x 33 | each as 5 Card Stud's: name, status, bet (2), move, purse (2), hand (two cards, "????" for another player's until the showdown, "??" folded) |

Status 4, all-in, is sent as 1 (still in the hand). The rules: blinds of
5 and 10, a purse of 1000, the button moving round, side pots for
all-ins; 39 s to move (a player out of time folds: the code's
`moves[0]`, though the readme says check when free), bots 3 s and one
more second for a street's first player; the bots play only while a
person is seated; a hand's result stays 12 s. Hidden tables dev1-dev7
(`/tables?dev=1`). The JSON adds `z`, a hash: `/state?hash=` answers
`1` when nothing changed (not used: the binary record is short).

## Blackjack

The same query; `/tables`, `/state`, `/move/CODE`, `/leave`, `/view`.
Up to 5 players a table, each against the dealer. A person joining a
full table waits as a watcher and takes a bot's seat at the next hand.

| Request | What it does |
|---|---|
| `GET /move/RB` | (the bets) the same bet as last time |
| `GET /move/B1` ... `B4` | bet 10, 20, 50 or 100 |
| `GET /move/HI`, `ST`, `DD`, `SP`, `SU` | hit, stand, double, split, surrender |

The state with `bin=1`:

| Offset | Size | Field |
|---|---|---|
| 0 | 40 + NUL | the last result ("Place your bets", "Dealer busts with 24") |
| 41 | 1 | round: 0 waiting, 1 the bets, 2 the players, 3 the dealer, 5 the hand's end |
| 42 | 1 | the active player, relative to us (-1 none) |
| 43 | 1 | the active player's hand (1: the second after a split) |
| 44 | 1 | seconds left (ours only) |
| 45 | 1 | 1 if watching |
| 46 | 20 + NUL | the dealer's cards ("KS??" while the hole card is down) |
| 67 | 1 | the dealer's total (of the cards shown) |
| 68 | 1 | the dealer's flags |
| 69 | 1 | the number of valid moves |
| 70 | 5 x 13 | the moves: code (2 + NUL), its name (9 + NUL) |
| 135 | 1 | the number of players |
| 136 | n x 65 | each: name (8 + NUL), status (0 waiting, 1 playing, 3 left), purse (2), move (7 + NUL: "bet 20", "hit", "+30", "push"), hands (1), then 2 hands of 22: bet (2), total, flags, result, cards (16 + NUL) |

A hand's flags: 1 soft, 2 blackjack, 4 bust, 8 doubled, 16 surrendered,
32 done; its result: 1 won, 2 lost, 3 push, 4 blackjack, 5 surrendered.
The rules: a 6-deck shoe shuffled when three quarters are dealt; the
dealer stands on soft 17 and looks for blackjack under an ace or a ten;
blackjack pays 3:2; double on any two cards, one split (split aces one
card each), late surrender, no insurance; a hand of 8 cards stands; a
purse of 1000, filled again under 10. 39 s to move (255 s when one
person plays bots, 4 s grace taken off what is sent); a bet not made in
time sits the hand out, a move not made stands; bots 2 s, the dealer
1.5 s a card, a hand's end 8 s. People act before the bots. Hidden
tables dev1-dev4.

## Fujirkle

The same query; `/tables`, `/state`, `/ready`, `/roll/MASK`,
`/bank/MASK`, `/leave`, `/view`. **The mask is the other way round from
Fujitzee's**: as long as the dice to throw, `1` sets the die aside (it
must score), `0` leaves it to be thrown. `/roll` sets the marked dice
aside and throws the rest (none left: six again, "hot dice"); `/bank`
sets them aside and adds the turn's score to the player's. A mask with a
die that does not score, or of the wrong length, is refused: the state
comes back unchanged.

The state with `bin=1` (the readme's table leaves out the status byte
and counts each string without its NUL; the serialiser is as below):

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the number of players |
| 1 | 20 + NUL | the table's name |
| 22 | 40 + NUL | the prompt ("Your turn", "AI Clyd's turn", "FUJIRKLE! No score", "HOT DICE! Roll all six again", "Starting in 3") |
| 63 | 1 | round: 0 before a game, then counting, 99 the game's end |
| 64 | 1 | the active player |
| 65 | 1 | seconds left |
| 66 | 1 | 1 if watching |
| 67 | 1 | the valid moves: 1 roll, 2 bank (3 on our turn, 0 otherwise) |
| 68 | 1 | status: 1 the throw is a Fujirkle (shown 3 s, then the next player) |
| 69 | 2 | the turn's score so far |
| 71 | 6 + NUL | the dice to throw or set aside ("152346"; fewer as dice are set aside) |
| 78 | 6 + NUL | the dice set aside this turn |
| 85 | 6 + NUL | which of them can score ("110000"): all of them together are always a legal set |
| 92 | 6 + NUL | the last mask applied |
| 99 | n x 13 | each: name (8 + NUL), alias (1), ready (1: 1 ready, 0 not, -2 watching), score (2) |

The scores: each 1 100, each 5 50, three of a kind the face x 100 (three
1s 1000), four x 2, five x 4, six x 8, a straight 1-6 or three pairs
1500 (six dice). Every die set aside must take part. The first to reach
10,000 starts a final round: the others have one more turn, and the
highest score wins. Up to 6 players; before a game, ready as in
Fujitzee (one person with bots: the game starts 3 s after the ready);
45 s to move (255 s when one person plays bots), bots 3 s; out of time
the server sets aside the best dice and banks. Bots' names carry a digit
("1ai clyd"), as Fujitzee's. Hidden tables dev1-dev3.
## Syn-Ack Wire

Syn-Ack Wire (`apps/fujinet/synack`, DECISIONS V1260-V1279) is Michael
Sternberg's cyberpunk network game: two to six netrunners run exploits
on the nodes of a 12 x 9 Grid, where touching spikes become seven crime
syndicates' hives; they trade the syndicates' crypto, a larger hive takes
a smaller one over (a hivejack) and pays its holders, and the most new
yen when the region is null-routed wins. It is not one of the HTTP games above: its server
(github.com/michaelsternberg/syn-ack-wire, Python) speaks its own binary
protocol over **raw TCP**, documented in that repository's
`docs/protocol.md` (v3, "draft"), which this section summarises from the
client's side. The lobby lists it as appkey **11**, four servers, each
one table:

| Lobby id | Server (the lobby's name) | Address |
|---|---|---|
| 2 | CHIBA-GRID-7 - relaxed pace | `TCP://syn-ack-wire.fly.dev:6502/` |
| 3 | NEO-KANSAI-1 - relaxed pace | `TCP://syn-ack-wire.fly.dev:6503/` |
| 4 | OSAKA-SPRAWL - quicker pace | `TCP://syn-ack-wire.fly.dev:6504/` |
| 1 | SEOUL-NODE-2 - fast pace | `TCP://syn-ack-wire.fly.dev:6505/` |

(From the public lobby's `/viewFull`, 2026-12-13: max 6, clients atari,
apple2, msdos, coco, nes, adam, intv; the paces are the bots' thinking
times.) The Lobby passes the address in GAMES.JN as for the others;
started alone, the program lists the four regions (GAMES.CFG's
`synack=host:port` puts one server in their place).

**Frames.** Little-endian; one ASCII letter, client to server upper case
and always of fixed length, server to client lower case. A node is one
byte, `row * 12 + col` (0-107; "C4" is row 4, column C), a syndicate id
0-6 (7 none), money 2 bytes in units of 100 new yen, text ASCII
`$20-$5F` with `\` meaning the yen sign. Every frame fits 128 bytes.

| Client | Bytes | What |
|---|---|---|
| `H` ver table token[4] handle[8] | 15 | hello: ver 3, table 0, a zero token for a new seat, the handle space-padded |
| `I` ver table | 3 | watch the table's status before `H` (Veranda does not use it) |
| `S` seats | 2 | the host starts the game with 2-6 seats; bots take the empty ones |
| `P` node, `F` syn, `K` syn | 2 | answers to those prompts |
| `D` sell swap | 3 | cash out `sell`, swap `swap` (even, 2 for 1), HODL the rest |
| `B` b0 b1 b2 | 4 | up to 3 buys (7 none); bit 7 of b0 calls the null-route |
| `R`, `Q` | 1 | resync; leave for good (the seat's bot plays on) |

| Server | Payload | What |
|---|---|---|
| `w` | seat, token[4] | welcome (the token reclaims the seat after a drop) |
| `n` | seat, kind, handle[8] | a seat: 0 empty, 1 a person, 2 away (a bot plays), 3 a bot |
| `s` | 116 | the whole table: the Grid (54, two nodes a byte, the even node in the low nibble), hive sizes (7), cash (6 x 2), crypto (6 x 7), whose turn ($FF the lobby) |
| `h` | node[6] | our kit; $FF empty; bit 7 can't be run now |
| `t` | seat | whose turn |
| `x` | len, val, nodes | set these nodes to val (0 empty, 1 a lone spike, 2-8 a hive of syndicate val - 2) |
| `r` | from, to | every node of value from becomes to (a hivejack) |
| `z`, `m`, `k` | | a hive's size; a seat's cash; a seat's crypto of a syndicate |
| `p` | len, kind, clock, params | a prompt (below); clock: seconds before the seat's bot answers it (0 none) |
| `l` | len, text | a log line (38 characters at most) |
| `a` | len, text | the region's name |
| `i` | len, code, text | the table's status (after `I`) |
| `e` | winners | game over: a bit a seat |
| `f` | code | a fault: 1 version, 2 full, 3 bad token, 4 illegal answer (a fresh prompt follows), 5 handle taken |
| `u` | | a keepalive, every 10 s |

The prompts: **P** run an exploit from the kit; **F** (avail mask) broker
a new hive; **K** (ctx, mask) which tied syndicate survives a hivejack
(0) or is absorbed next (1); **D** (absorbed, absorber, held, supply)
what to do with a hivejacked syndicate's crypto; **B** (cash, flags,
price x 7, supply x 7) buy, flags bit 0 the null-route may be called,
bit 1 nothing is affordable; **S** the host's start. An illegal answer
gets its reason as a log line, fault 4 and the same prompt; one after
the clock ran out "TOO LATE: YOUR BOT ANSWERED" and fault 4.

**What the page says and the server does differently.** The page says
only `a`, `l`, `p` and `x` carry a length byte; its own `i` row has one
too, and the server's code sends it so (`ailpx`). Veranda reads `i` with
its length. The page is marked "draft"; its open questions (tables, a
terse mode, spectators, hidden holdings) change nothing Veranda reads.

**How Veranda plays it.** One TCP connection through vrnet (the modem's
`ATC"host:port"`, as Veranda Chat's), no HTTP: vrhttp is left out (main
RAM; common/fjnet.c's calls to it go to three stubs). What comes is
gathered and taken a whole frame at a time. The client draws what it is
told and never decides what is legal: a dim node of the kit, a button
not offered, a buy the B prompt's prices and supply do not cover are not
sent. The price column of the syndicates' panel is worked out for show
from the hive's size and the syndicate's tier (the game's steps); what
may be bought and for how much is the B prompt's. The shot clock: each
prompt's seconds counted down from its arrival (on red from 10); when it
runs out the server's bot answers. Silence: the keepalive comes every
10 s, so after 20 s without a frame the status line says NO SIGNAL and
after 30 s Veranda dials again with its token, as the page asks; a drop
the same, 2, 4, then 8 s apart. Leave the table and Quit send `Q`. The
handle is the Lobby's name in capitals (the wire's character set);
"that handle is taken" (fault 5) asks for another with Your name...
Money is shown as "Y6,000": the font has no yen sign.

**Against the public server** (2026-12-19; developer note). First four
read-only `I` probes from the PC, one a region: each answered `a` and
`i` "LOBBY OPEN: 0 WAITING" (nobody waiting anywhere; `i` with its
length byte, V1268). Then the test build in the emulator, its modem
making real TCP connections, without `-warp`, at SEOUL-NODE-2 (the fast
pace) as "Vera X16": the host of the empty table, started with 2 seats
(one bot), five exploits run and three buys, then `Q`. What matched: the
join's burst (w, a, n x 6, s, the host's S), the prompts' layouts (P; B
with its 17 parameters), the 60-second clock, the prices the panel works
out (Lotus-12, a high-tier syndicate, 4 and 5 for its 2 and 3 nodes),
the keepalives. What differed: the burst also carried an `e`, the last
game's winners (the page says so for a reconnect; a new player gets it
too): the first test build took it for its own game's end and left at
once; now an `e` before any `t` is not shown (V1270). The server shows
the handle "VERA X16" as "VERAX16".

**Memory** (DECISIONS V1262): main RAM the C runtime, vrnet, sysui,
common/fjui.c and the link (synack/swnet.c), the table's state; overlay
1 the program (synack/main.c) and common/fjnet.c's settings; overlay 2
the Grid and the panels (synack/swdraw.c) with the marks (synack/art.txt
by synack/mkart.py); overlay 3 the prompt's panel and the regions
(synack/swui.c).

**Licence.** The game's repository is GPL-3.0: its protocol page was
read for the protocol and its theme for the game's own names (the
syndicates, the terms). Veranda's program, its marks and icons, and the
stand-in (`tests/synack_fake.py`, written from the protocol page) are
Veranda's own, MIT; nothing of that repository's code or art is in them.
## FujiBarrage (V1240-V1259)

FujiBarrage (appkey **19**, github.com/FujiNetWIFI/fujinet-fujibarrage,
by Thomas Cherryhomes) is an artillery game for 2 to 10 tanks, bots in the
empty seats. It is not HTTP: one raw TCP connection a client to
`tcp://fujinet.online:9913`, the lobby's address carrying the room
(`tcp://fujinet.online:9913/?table=room1`). The server plays the whole
game in a world of 640 x 400 cells and sends each client its field,
its STATE and every shot already in that client's pixels and frames, as
the client declared them in its HELLO. Read from the repository's
`docs/PROTOCOL.md` and `server/` (Go; no licence file) in December 2026.

**Framing** (`apps/fujinet/common/fjtcp.c`, reusable by FujiBlast's and
M.U.L.E.'s servers, which frame the same way): every frame COBS-encoded
and ended by a 0; decoded, `type, payload..., sum1, sum2`, a Fletcher-16
(mod 255) over type and payload; at most 128 bytes decoded. **Credit:**
the server keeps at most 192 encoded bytes on their way; the client sends
`C taken` (bytes taken off the line, mod 256) at least every 48 bytes;
fjtcp.c sends it every 48 bytes and, on a quiet line, after half a second.
A client that is more than 96 bytes behind gets no new STATE.

| Client to server | |
|---|---|
| `H` + 30 bytes | HELLO: version 1, flags, room (8), name (8), field width (2), height, pixel aspect (64ths), frame rate, tank width and height, script buffer (2), colours a band, capabilities, platform id |
| `T` | the rooms: `T index count record[24]` each (id 8, name 12, people, seats, phase, round) |
| `A seq act args` | an action: AIM angle power16, WEAPON w, FIRE angle power16 weapon guidance target, USE item, DRIVE dir, BUY item bundles, SELL item units, DONE, SET, START, LEAVE; a seq repeated is acknowledged and not applied again |
| `D sid seg taken` | a script segment played; the credit counts again from `taken` |
| `R taken tv sid seg off16 cat16` | resync: STATE whole, the field (tv FF), the segment again, the CATALOG from cat16 |
| `P`, `B` | keepalive (answered with a commit; 35 s of silence and the server hangs up), goodbye |

| Server to client | |
|---|---|
| `Q` runs (off16, len, bytes), `C ack` | the STATE (378 bytes) patched, then committed; `ack` the action's seq |
| `K off16 bytes` | the CATALOG (1,600-odd bytes: 48 items with kind, arms level, bundle, price, name; 27 settings; 3 pages; 8 bot tiers); its length and Fletcher-16 are in the STATE |
| `G base tv flags x16 entries` | TERRAIN: one entry a column (`00-EF` solid from that row down, `F0` none, `F0+n` n spans); base `FF` the whole field |
| `S sid seg flags off16 bytes` | a SCRIPT segment; flags: its last frame, the shot's last segment |
| `E code`, `Z` | no such room, version, full, capabilities; a hold granted |

**The STATE** (offsets as the server's `proto.go`): phase (wait, shop,
defence, aim, shot, round's end, game over), round, rounds, host, turn,
seconds left, mode, tanks, wind (signed 16), wall, sky, terrain version,
shot id, epoch, round seq, watchers, result, our seat, the round's dirt
palette, the CATALOG's length and sum, the room's flags (people only),
27 settings, ten seats of 25 bytes (name, colour, kind, bot tier, energy,
shield and its points, angle, power, x and y in our pixels, weapon,
flags, wins, score / 10), then our cash (32-bit), fuel, guidance, target
and 48 item counts. Until the client has played a shot the STATE shows
the tanks as they were before it ("a STATE never gives away a shot").

**The script** is ops in our frames: WAIT n, ARC (a track: 12.12 fixed
point, X += VX, VX += AX each frame, the server running the same
integers), PATH (rollers and diggers, a step a frame), STOP, EXPLODE
(fire, nuke, clear, plasma, puff, death), DIRT, BEAM, FLOW (fire or mud
cells), SETTLE (columns that are the field's truth), TALK, SOUND, SHIELD,
DAMAGE, FALL, DEATH, TANK, WIND, SHAKE, FLASH, FIRE. Each frame every
moving thing steps, then the ops due run up to a WAIT or END. A segment
is at most the client's buffer; the next is sent only after its `D`.

**Veranda's HELLO.** Field **320 x 200**, pixel aspect **64** (square:
the X16's 320 x 240 on a 4:3 screen, the world's 16:10 exactly), **60**
frames a second, tank 12 x 6, script buffer **4,096** bytes (in a RAM
bank; the PC client's size: most shots fit one segment), colours a band 0
(any), capabilities **0** (no CAP_HOLD: the link stays up while a segment
plays; no CAP_EXACT: a D or R sets the server's count again, which mends
bytes lost on a serial line), platform id **0x58**.

**An unknown platform id.** The server's platform ids run 0-20 (test,
Atari, Intellivision ... ZX Spectrum); none is the X16. `ParseHello` takes
any byte: the id is used only by `PlatSlots`, which gives the Arcadia, the
Studio II and the ColecoVision 6 shell tracks and the 2600 2, every other
id all 16. It is not logged and not checked, and the lobby's client list
(`clients`) is a separate registration by name. So 0x58 is served as any
full client (16 tracks, our shape); asking the operator for an id of the
X16's own is theirs to decide (no one was contacted).

**The program** (`apps/fujinet/barrage`, FujiBarrage.cvt, 320 x 240):
the kernel's canvas (a byte a pixel) for the field, the HUD's band and
the screens; the tanks VERA sprites (ours: 16 x 16, 13 barrel angles and
a shield, a palette row a seat); the field's bits kept in a RAM bank so
it can be drawn again after a box; no vrhttp and no sysui. Main RAM: the C
runtime, vrnet (with resend and read-ahead), fjtcp.c, the canvas's
drawing (`draw.c`), the STATE twice; overlay 1 the frames, keys and HUD;
2 the palette, tank pictures and TERRAIN; 3 the screens (rooms, waiting
room, shop, game's end) and the settings file; 4 the script player. Two
RAM banks of data: the script buffer and the CATALOG, the field's bits.
`barrage=` in GAMES.CFG names another server (the gates' stand-in).

**The stream over the modem** (developer note: measured in the emulator,
not on the card). x16emu without `-warp` (real time), its Zimodem
back-end at 57,600 baud, the stand-in on the same PC; `--delay-ms` holding
every byte both ways. Ordinary shots (110-210 bytes, one segment): the D
came 0.5-1.7 s after the segment was queued, on top of the shot's own
1-2 s, with 60 ms each way (9 shots). Long scripts
(`--pad 3600`: 3.7 KB, one segment of the 4 KB buffer): with no delay the
transfer took about 1.9 s (some 2 KB/s); with 60 ms each way about 5.8 s
(some 640 bytes a second); with 150 ms each way about 11.5 s (some 330).
Past 60 ms the server's next turn came first: it
waits for a shot's D only the script's length plus 4 s, then the X16
skips to the shot's end (`SKIPPED` in the stand-in's log; the field and
the STATE come after it). The window of 192 bytes is the limit: about
192 bytes a round trip, and the modem's command mode adds some 0.2 s to
each (the credit is an ATT command, taking turns with the pulls). So on
an internet path of 100 ms or more a script over about 2 KB will often be
cut short on the X16. The real server's scripts at 320 x 200 were
smaller than that in the short look below (102 segments: a median of
222 bytes, 90 % under 495, the largest 554; none over 1 KB), so at those
sizes a shot arrives in well under a second more than its own length;
the weapons that make the largest scripts were not all seen.

**The public server, briefly** (developer note, 2026-12-19): not the X16
build but `tests/check_barrage.py real`, the same protocol client the
gate's host step uses, from a PC: the room list (six rooms, nobody in
any), then room1 (OPEN RANGE, empty and waiting) as "VERA X16" with
platform 1 (atari) at 320 x 200, 60 Hz, buffer 4,096; the game started
with the room's bots (8 tanks), one Missile bundle bought, one round each time, then B; twice
(one shot of ours: the first time our turn did not come). What matched: the room records,
the HELLO accepted, the CATALOG (1,612 bytes, its length and sum in the
STATE as read; the stand-in's is the same length), the STATE's 378 bytes,
every TERRAIN entry within 200 rows, every script segment read op by op
to its OP_END (ops 01, 10, 20, 24, 25, 30, 31, 32, 33, 34, 35, 39, 3A
seen), the credit (no stall). The X16 build itself has not been at the
public server.

**The stand-in** (`tests/barrage_fake.py`): rooms room1, room2, room5
(people only); the framing, the 192-byte window, patches and commits,
the CATALOG with the 48 items' names, prices and bundles, TERRAIN with
spans (a cave), scripts at 320 x 200 for every weapon's kind (blasts,
nukes, MIRVs splitting at the top, rollers, drills and moles, dirt, mud
and fire flows, plasma, laser beams, quakes), damage, falls, deaths,
shields, bots that aim by tracing the same integers and shop, rounds and
the game's end; `--delay-ms` holds every byte both ways (an internet's
round trip). Its own physics, not the server's: only the protocol is the
same. `tests/check_barrage.py host` plays it with a client written from
the protocol (every frame, entry and op read); the gate's session plays it
from the Lobby with the X16's test build.

## How often Veranda asks

FujiNet's own clients poll the state about once a second and back off
on errors. Veranda's: a game's state every 90 frames (1.5 s) while at a
table, and right after each move; the lobby every 30 s (and on Refresh).
After a failure: 2 s, then 4 s, then 8 s between tries. One keep-alive
connection is reused (one TLS handshake, not one a poll). Leaving a table
or quitting sends `/leave`, so the seat frees at once rather than after
the server's 5-minute timeout. The User-Agent is `VerandaGames/1.0
(Commander X16)`.

## Real servers

What the public lobby and game servers did on 2026-12-13, compared with
this page (read from their sources) and with the stand-in. Developer
note: the test builds were run in the emulator with `tests/zimreal.py
--realtls` (the modem stand-in making real TCP and TLS connections from
the PC, `--vtls stock` and `--vtls 1.1`), seated only at the AI Room
tables with bots and nobody else (checked before each join), as "Vera
X16": Five Card Stud twice (2 hands each, then /leave), Fujitzee three
times (2-3 rounds, then /leave), the lobby with its 30-second refresh.
The programs' own polling throughout; a few read-only requests from the
PC (`/games`, `/tables`, `/view` of 5 Card Stud's ai2) to see the
records and the players first.

**What matched.** Every binary layout on this page, byte for byte: the
lobby's 3 + 19-byte games (288 bytes for 15), 3 + 36-byte tables, 65 +
65-byte addresses; 5 Card Stud's 1 + 36-byte tables and 154 + 33-byte
state (253 bytes with us and 2 bots); Fujitzee's 95 + 42-byte state (221).
The platform fall-back (x16: 404 `{"message":"No games available",
"success":false}`; atari: the list). The join address
(`https://5card.carr-designs.com/?table=ai2`). Seating by name, the
moves (BB, BL, BH, CA, CH, FO as offered), /ready, /roll/KKKKK,
/score/I, /leave freeing the seat at once (the next /view lists only the
bots). The rules' numbers: 5 Card Stud's seconds 35 less the moment's
(39 less the 4-second grace), the purses from 200.

**What differed, and what was done:**

| Where | The real servers | Before | Now |
|---|---|---|---|
| Lobby `/games` | 15 games for atari (Folo, FujiBlast, 5 Card Stud, Ali Baba, Battleship, Blackjack, FujiBarrage, FujiRealm Demo, Fujirkle, Fujitzee, M.U.L.E., Maze War, Royal Game of Ur, Syn-Ack Wire, Texas Hold'em): people first, then by name | The Lobby read the first 12 ("12 games"), so a playable game past the 12th would have been lost; the stand-in had 4 | The Lobby reads them all, the two it plays first, up to 16 rows (V1016); the stand-in lists the same 15 in the same order (V1018) |
| Lobby `/games/K` ids | the servers' registration order: 5 Card Stud's "AI Room - 2 bots" is id 5, ai4 2, ai6 1, den 3, basement 4; Fujitzee's ai4 1, ai2 2 | the stand-in numbered them in list order | the stand-in uses the real ids, so the gate checks the Lobby joins by id, not by place (V1018) |
| Lobby counts | `cur` counts people only (0 at an AI room with its bots playing); `max` is the seats for people (5 Card Stud 8 less the bots: ai2 6, ai6 2; Fujitzee 6) | as the stand-in | unchanged (the Lobby shows "0 / 6 players") |
| Lobby keep-alive | Apache/2.4.54 closes a kept connection idle 5 s; the Lobby's refresh (30 s) finds it closed and dials again (one TLS handshake a refresh) | the stand-in kept it for ever | the stand-in closes it after 5 s (`--lobby-idle`, V1018); the Lobby already coped |
| Lobby 404 | the x16 404 has a body (48 bytes, Content-Length) and keeps the connection | | vrhttp ends a non-200 answer without reading its body and closes the connection, so the fall-back to atari costs a second TLS connection (0.2-3 s). Left as it is (SDK behaviour, once a start) |
| `/leave?...&bin=1` | an empty 200 (Content-Length: 0): the servers serialise the string "bye", which the binary form drops | the stand-in sent `"bye"` | the stand-in answers as the real ones; the programs never read it (V1018) |
| Fujitzee `/view` | 500, no body (without a player) | the stand-in answered a state | the stand-in answers 500; nothing in Veranda asks for it |
| Fujitzee seconds | 250 on our turn at an AI table: one person against bots gets 255 s, less the grace | the stand-in already did (255 for one person) | unchanged; the program counts down from it |
| Strings | lower-cased: "ai room - 2 bots", "1ai clyd", "clyd bot won with pair, sixes", "ai clyd's turn" | shown as "Ai Room", "Clyd bot won", "Ai clyd's turn"; Fujitzee's 32-pixel name column cut "Vera " in bold over the next name and showed "1ai c" for a bot | "AI" and "BOT" in capitals (fj_cap), Fujitzee's bots by their names ("Clyd", "Meg": the prompt says "AI Clyd's turn"), the names fitted to the column (V1017) |
| An empty table | the state stands still while no person asks for it (the last hand's end, r=5, still there minutes later) | the same (the stand-in moves only on a request) | unchanged |
| Game servers over `http://` | 302 to https (Google Frontend); the lobby answers on http too | not modelled | unchanged: the programs use https; vrhttp follows a 302 |

**HTTP.** Every answer had a Content-Length; nothing was chunked; no
redirect on https. The game servers (Google Frontend, HTTP/1.1 by ALPN
to curl, plain HTTP/1.1 to the modem's TLS) kept one connection for a
whole sitting (about 80 s of polls 1.5 s apart, one TLS handshake), with
lower-case header names (`content-type`) beside `Content-Length`; the
lobby (Apache) Title-Case. The bots moved about every 1.5 s as seen
(BOT_TIME_LIMIT 3 s, our polls between).

**TLS.** TLS 1.3 to the PC, TLS 1.2 offered too (ECDHE-RSA AES-GCM or
ChaCha20). The certificates: lobby.fujinet.online Let's Encrypt (YR1,
Root YR cross-signed by ISRG Root X1), 5card and fujitzee.carr-designs.com
Google Trust Services (WR3, GTS Root R1, GlobalSign Root CA). With
`--vtls 1.1` the PC's own roots accepted all three; ISRG Root X1, GTS
Root R1 and GlobalSign Root CA are in Veranda Zimodem 1.1's list by name,
but its own check of these chains (mbedTLS, the cross-signed Root YR) was
not part of this.

**Texas Hold'em, Blackjack and Fujirkle (2026-12-19).** A short
read of the three public game servers from the PC (a Python script with
the programs' requests and User-Agent, not the X16 and not through the
modem), at each one's "AI Room - 2 bots" with nobody else there (checked
first with `/tables`), as "Vera X16": Texas Hold'em one hand (call and
check to the river, a showdown), Blackjack one hand (bet 10, stand, the
dealer's draw), Fujirkle ready, one throw and one bank; each ended with
`/leave`, and `/tables` showed the seat free after. What matched: the
`/tables` orders (Texas Hold'em and Fujirkle the newest first: ai6,
ai4, ai2, den, basement and ai4, ai2, kit, bar; Blackjack basement, den,
ai2, ai4) and their `m` (people's seats: Texas Hold'em 8 less the bots,
Blackjack 5, Fujirkle 6); every state 165 + 33, 136 + 65 and 99 + 13 a
player, at the offsets above (Fujirkle's status byte at 68 is there);
the moves' names cut at a word ("call 5", "raise 15", "all-in"); the
hidden hole card ("3s??", the up card's total); 34 seconds to move (39
less the 4 s grace and the second started) and Fujirkle's 250 for one
person with bots; `/leave` an empty 200. Seen, and the stand-in does the
same: a hand can end before our first poll when the bots fold at once
("vera x16 won by default"); a Fujirkle bank answers with the next
player's first throw.

## Licences

| Source | Licence | Used how |
|---|---|---|
| fujinet-lobby (server and its clients) | GPL-3.0 | read for the protocol only |
| FujiNetWIFI/servers (5 Card Stud, Fujitzee servers) | no licence file (all rights reserved) | read for the protocol only; the stand-in is written independently |
| fujinet-apps (5 Card Stud clients), fujinet-fujitzee (clients) | GPL-3.0 | read for the polling behaviour only |
| FujiNetWIFI/servers (Texas Hold'em, Blackjack, Fujirkle servers and their test clients) | no licence file | read for the protocol only (V1200) |
| syn-ack-wire (server, clients, docs/protocol.md, theme) | GPL-3.0 | read for the protocol and the game's names only (V1269) |
| FujiNetWIFI/servers `fujinet-game-system/battleship` (Sea Battle's server), fujinet-battleship (its clients) | no licence file (all rights reserved) | read for the protocol (and the clients' v=2) only; nothing copied |
| fujinet-fujibarrage (server and clients) | no licence file (all rights reserved) | read for the protocol only (`docs/PROTOCOL.md`, `server/internal/proto`, `project`, `server`, `game`); the program, its tank sprites, colours and icon, the stand-in and fjtcp.c are written independently; the item names and prices in the stand-in's CATALOG are the game's data, as the server sends it |

Veranda's programs, their card and dice pictures (`common/art.txt`), the
seas and ships (`sea/art.txt`), the icons, `tests/fujinet_fake.py` and
`tests/seabattle_fake.py` are original and MIT-licensed like the
rest of Veranda. A protocol is not covered by the servers' copyright;
nothing of their code, text or art is copied.

## Testing without the public servers

`tools/gate_fujinet.sh` runs the test builds against
`tests/fujinet_fake.py`: a lobby, a 5 Card Stud server and a Fujitzee
server on 127.0.0.1, with the same requests, binary layouts, rules, bots
and timers (shortened for the gate). Its part for Texas Hold'em,
Blackjack and Fujirkle (`tools/gate_fujinet_x.sh`) runs theirs against
`tests/fujinet_fake_x.py`, the three servers written the same way
(Fujirkle's target lowered so a gate plays a whole game), checked by
`tests/check_fujinet_x.py`. `tests/check_fujinet.py host` reads
the stand-in's answers with the layouts above, and since V1018 what the
public servers did differently ("Real servers"). Syn-Ack Wire's table is
`tests/synack_fake.py` (V1266): the frames, the lobby and its host, the
rules of the game as its theme names them, bots, the shot clock, late
and illegal answers; `tests/check_synack.py host` plays it from the PC
with the protocol page's lengths, and the Lobby's stand-in points the
four regions at it with `--synack PORT`. The gate never asks the
public servers; they are where real players sit. Trying the programs
against them by hand: `tests/zimreal.py <folder> --realtls [--vtls 1.1]
[--rxlog]` and the emulator's `-uart 9FE0 tcp:127.0.0.1:<its port>`
without `-warp`, at an AI Room table with nobody else, briefly.

## Open questions (for the project to decide)

- **Listing the X16.** Asking the FujiNet maintainers and the game
  servers' operator (carr-designs) whether they would add `x16` to the
  servers' client lists. Until then the Lobby's fall-back to `atari`
  shows the same tables. No one has been contacted.
- **The real servers through the Wi-Fi modem itself**: "Real servers"
  above was the modem stand-in on a PC; the ESP32's TLS with these
  certificate chains, and its timing, are still to be seen.
- **Names.** A seat is a name; a Veranda player using a name already at
  the table shares that seat. The Lobby asks for a name before the first
  join; the programs do not check for a clash.
