# FujiNet games: the Lobby and the games it starts

Four programs in `/VERANDA/APPS/Games` let your X16 play at the
**FujiNet Game System**'s tables, the FujiNet community's servers, where
people on Atari 8-bit computers, Apple II, CoCo, Coleco Adam, MS-DOS PCs
and other machines play together:

- **Veranda Games Lobby** (`Veranda Games Lobby.cvt`): the games and
  their tables, how many people sit at each, and Join.
- **Five Card Stud** (`Five Card Stud.cvt`): the poker game.
- **Fujitzee** (`Fujitzee.cvt`): the dice game, five dice and a score
  card of thirteen rows.
- **Sea Battle** (`Sea Battle.cvt`): the naval game for up to four
  players, five ships each on a 10 x 10 sea.
- **Texas Hold'em** (`Texas Holdem.cvt`), **Blackjack**
  (`Blackjack.cvt`) and **Fujirkle** (`Fujirkle.cvt`, six dice to
  10,000): more of the FujiNet community's games.
- **FujiBarrage** (`FujiBarrage.cvt`): the artillery game, up to ten
  tanks taking turns over hills, bots in the empty seats.
- **Syn-Ack Wire** (`Syn-Ack Wire.cvt`): the cyberpunk strategy game on
  a grid of 12 by 9 nodes.

They need the Wi-Fi modem card and a network (see
[Network setup](Network-setup.md)). Version 1.0, MIT licence.

**These games are in beta.** They are new in Veranda 1.1.0 and still
being finished: some screens may look rough, and a game may now and
then lose its table. Leave the table and join again if it does.

They come with Veranda, and [Veranda Shop](Shop.md) lists them
together as **FujiNet games** (under Games): remove them there, or
install them again.

![The lobby with Five Card Stud's tables](img/games-lobby.png)

## Your name

The first time you join a table you are asked for **your name at the
tables**: 1 to 8 letters, digits and spaces. Everyone at the table sees
it, on whatever machine they play. It is kept in
`/VERANDA/.SYSTEM/GAMES.CFG`; change it with **Your name...** in the
toolbar or the menu (N). Your name is your seat: if someone already at a
table uses the same name, pick another.

## The lobby

The left column lists the games. The ones in bold (Five Card Stud,
Fujitzee, Sea Battle, Texas Hold'em, Blackjack, Fujirkle, FujiBarrage, Syn-Ack Wire) can be played from the X16; the others are FujiNet games that have no
Veranda program yet. Click a game (or use the arrow keys) to see its
tables at the right, with the people sitting there and the seats. Click a
table, then **Join this table** (or Return): the lobby starts the game's
program, which sits you down.

The list refreshes itself every 30 seconds; **Refresh** (F5 or R) asks
at once. Ctrl+Q quits.

The status line says which list is shown. FujiNet's lobby lists a game
server for the machines it has programs for; the X16 is not among them
yet, so the lobby shows the list the Atari sees, which has the same
tables (it says so: "the tables every machine sees").

## Five Card Stud

![A hand of Five Card Stud](img/games-stud.png)

Started from the lobby you sit at the table you picked; started from the
desktop, pick a table from the list. You sit at the bottom; the others
round the green table with their chips, their last move and their cards
(face-down cards shown as backs). The middle shows the pot, which card
of five is being dealt, and the last hand's result.

When it is your turn your name turns yellow and the moves appear under
your cards, with the seconds left: **Fold**, **Check**, **Call**,
**Post** (the bring-in), **Bet 5** or **Bet 10**, **Raise**. Click one,
or press F, C (check or call), P, B, R, or 1-5 for the buttons in order.
If time runs out the server moves for you.

The server's rules: an ante of 1 chip, a bring-in of 2, bets of 5 and
10, a purse of 200 chips. A hand ends after the fifth card; the next one
starts a few seconds later. **Leave the table** (toolbar) frees your
seat and goes back to the list; quitting (Ctrl+Q) leaves too.

## Fujitzee

![A turn of Fujitzee](img/games-fujitzee.png)

Before a game, click **Ready** (or Return); the game starts when the
players at the table are ready (the AI rooms' bots always are). Each
turn the server rolls the five dice for you. Click a die (or press 1-5)
to keep it (yellow), then **Roll** (R or Space) to throw the others; you
have two more rolls. Then click a green number on your column of the
score card to put the dice there. The card shows everyone's columns; the
green numbers are what the dice would score.

The rows: ones to sixes (with a bonus when they add up to 63 or more),
three and four of a kind, full house, small straight (30), large
straight (40), chance and Fujitzee (five of a kind, 50). Thirteen rounds;
the highest total wins.

## Sea Battle

![Sea Battle at a table with three bots](img/games-seabattle.png)

Each player hides five ships on a sea of 10 x 10 cells: a flagship of
5 cells, a cruiser of 4, a frigate and a corvette of 3 and a patrol boat
of 2. The **AI - 1 on 1**, **AI - 2 Bots** and **AI - 3 Bots** tables
fill the empty seats with bots; up to four players sit at a table.

Before a game, click **I'm ready** (or Return); the game starts a few
seconds after every person at the table is ready.

**Placing your ships.** Your sea is at the top left and your fleet is
listed beside it, the ship in hand in yellow. Point at your sea: the
ship follows the pointer, green where it fits and red where it does not
(off the sea or on another ship). Click to put it there; the next ship
comes into your hand. **R** (or Space, or **Turn**) turns the ship
between across and down. Click a ship on your sea, or in the list, to
pick it up again; **Random** (A) places the whole fleet for you and
**Clear** takes it off. The arrow keys move the ship and Return puts it
down where it is pointed; with no place pointed at, Return only says
which ship is still in hand. When all five are on the sea, **Send the
fleet** (Return).

**Firing.** Your sea shows your ships and the shots that fell on them;
each rival has a sea of their own, with their name above it (yellow when
it is their turn) and their ships still afloat as five small bars. On
your turn click a cell of any rival's sea, or move the aim with the
arrow keys and press Return: the shot falls on every rival's sea at that
place. A hit shows in red, a miss as a ring; the last shot is marked.
The Shots list at the right says who fired where and what it did. If
time runs out your turn is skipped. A ship sinks when all its cells are
hit, and the last player with a ship afloat wins; at the game's end the
winner's ships are shown. The next game starts at the table after a few
seconds, and you are asked to be ready again.
## Texas Hold'em

![A hand of Texas Hold'em](img/games-holdem.png)

The table looks like Five Card Stud's: you at the bottom, the others
round the table with their chips, their last move and their two cards.
The five shared cards lie in the middle under the pot and the street
(before the flop, the flop, the turn, the river).

On your turn the moves appear under your cards: **Fold**, **Check**,
**Call**, **Bet 10** or **Bet 20**, **Raise**, **All-in**, each with
its amount. Click one, or press F, C (check or call), B (the smaller
bet), H (the bigger bet), R (the smaller raise), A (all-in), or 1-5. If
time runs out you fold.

The server's rules: blinds of 5 and 10 chips, 1000 chips to start, the
dealer's place moving round the table each hand, side pots when someone
is all-in. The best five of your two cards and the five shared ones win;
the hand's result stays a few seconds, then the next starts.

## Blackjack

![A hand of Blackjack](img/games-blackjack.png)

Up to five players, each playing against the dealer at the top. Each
hand starts with the bets: **Bet 10**, **20**, **50** or **100**, or
**Same** for your last bet (B). Then, on your turn: **Hit** (H) for
another card, **Stand** (S), **Double** (D: twice the bet, one more
card), **Split** (P: two hands of a pair, played one after the other),
**Surrender** (U: half the bet back); or 1-5 for the buttons. The hand
being played is marked yellow under its cards, with its total.

The dealer stands on soft 17 and pays 3 to 2 for a blackjack. You start
with 1000 chips (filled again when you run out). If you do not bet in
time you sit the hand out; if you do not move in time you stand. At a
full table you watch, and sit down at the next hand in a bot's place.

## Fujirkle

![A turn of Fujirkle](img/games-fujirkle.png)

Before a game, click **I'm ready** (or Return), as in Fujitzee. On your
turn the server throws six dice. Click the dice that score to set them
aside (or press 1-6; A picks all that score): each 1 is 100 points,
each 5 is 50, three of a kind the face x 100 (three 1s: 1000), four of
a kind twice that, five four times, six eight times; a straight 1-6 or
three pairs 1500. Grey dice cannot score. Then **Roll the rest** (R or
Space) to throw the others and go on, or **Bank** (B) to add the turn's
points to your score and end the turn. Setting all six aside gives you
six new dice. A throw where nothing scores is a **Fujirkle**: the
turn's points are lost (the dice show red).

The first to reach 10,000 points starts the last round: everyone else
has one more turn, and the highest score wins. The players and their
scores are listed at the right.

## Syn-Ack Wire

Two to six netrunners take turns to run an exploit on a node of the
**Grid** (columns A-L, rows 0-8). Spikes that touch become the **hive**
of one of seven crime syndicates, and the bigger a hive grows, the dearer
its **crypto**. When two hives meet, the larger one **hivejacks** the
other, and the biggest holders of the one taken over are paid. When the
region is **null-routed** the game ends: the most **new yen** wins. Syn-Ack Wire's own servers run the game: four
regions, each one table, from a relaxed pace to a fast one. Started from
the lobby you sit at the region you picked; started from the desktop,
click a region. The first to sit down hosts the table and picks how
many seats (2-6) to start with; bots take the empty ones.

![Syn-Ack Wire: a hivejack question, with the Grid on the left](img/games-synack.png)

The Grid is on the left: a syndicate's mark on its colour for a hive, a
spark for a lone spike, and your exploit kit's nodes lit with their
numbers 1-6 (dim ones can't be run now). On the right, the syndicates
(the hive's nodes, the crypto's price, what the Darkpool has left) and
the netrunners with their new yen and crypto; under them the log and,
when the server asks you something, the question with its buttons:

- **Your turn**: click a lit node, or press 1-6.
- **Infiltration**: broker the new hive to a syndicate (click it, or its
  letter).
- **Hivejack**: how much of the absorbed syndicate's crypto to cash out
  and to swap, two for one of the bigger hive's; the rest you HODL. +
  and - change them, Return is Done.
- **Buy**: up to three crypto (click a syndicate, or its letter;
  Backspace clears), then **Buy** (Return), or **Pass**. When the game
  can end, **Null-route** (N) ends it after your buy.

Each question has the server's **shot clock**, counted down at the
panel's top right (red from 10 seconds): when it runs out, the server's
bot answers for you. **Leave the table** gives your seat to a bot for the
rest of the game. Your name at the tables is shown in capitals; if
someone at the table already has it, pick another with Your name...
Money is shown as Y6,000 (new yen).

## FujiBarrage

FujiBarrage fills the screen (320 x 240): the field under a band that
says the round, the wind, whose turn it is and the seconds left, your
angle, power, weapon and money. Joined from the lobby you sit in the room
you picked; started from the desktop, pick a room from the server's list
(Up, Down, Return; N changes your name). The game is played with the
keys; the pointer is hidden on the field and shows on the other screens,
where a click works too.

![FujiBarrage: a shot in the air](img/games-barrage.png)

- **The waiting room** lists the tanks. The first person in a room is
  its host: Return starts the game, and bots take the empty seats (not
  in the rooms for people only, which need two people).
- **The shop** opens before each round: 33 weapons on two pages and 15
  items on the third (Tab, or the arrows left and right, turns the
  page). Up and Down pick, **B** buys a bundle, **S** sells one back,
  **Return** says you are done. Items the room's rules do not sell say
  so. The Mini Missile never runs out.
- **Your turn**: Left and Right turn the barrel, Up and Down set the
  power (hold a key to go faster), **Space** fires. **W** (or Tab) picks
  the next weapon you have; **I** picks an item (a battery, a shield, the
  parachute, the impact fuse) and **U** uses it; **G** picks guidance you
  have bought and **T** its target; **Z** and **X** drive with fuel.
- **The shot**: the server works out every shot and sends it to each
  machine already in its own pixels, so every screen shows the same
  hits. A large shot may arrive in pieces, with a short pause between
  them.

![The shop, before a round](img/games-barrage-shop.png)

The last tank standing wins the round; money comes from damage and
hits. After the last round the scores are shown, and the room goes back
to its waiting room. Esc leaves the room (a bot takes your tank) and
quits.

## When something goes wrong

The status line says what failed: no modem card, no network, the server
not answering. The programs try again by themselves, waiting a little
longer each time; nothing you have done at the table is lost while the
server keeps your seat (5 minutes).

## Credits

The FujiNet Game System, its lobby and its game servers are the
**FujiNet project**'s ([fujinet.online](https://fujinet.online),
[github.com/FujiNetWIFI](https://github.com/FujiNetWIFI)): the lobby by
the FujiNet team, 5 Card Stud's and Fujitzee's servers by Eric Carr,
and Sea Battle's, Texas Hold'em's, Blackjack's and Fujirkle's from the same FujiNet
servers repository, run for the community at carr-designs.com; FujiBarrage by
Thomas Cherryhomes. Syn-Ack Wire, its rules, names and servers are
Michael Sternberg's ([github.com/michaelsternberg/syn-ack-wire](https://github.com/michaelsternberg/syn-ack-wire)).
Veranda's programs talk to them with their published
protocol; the programs, the card, dice, sea and ship pictures, the tanks, the field's
colours and the icons were
made for Veranda. The details are in `docs/FUJINET.md` in Veranda's
source. Be kind at the tables: the other players are real people.
