#!/usr/bin/env python3
"""Gate fujinet (DECISIONS V1000-V1019): the FujiNet Game System played on
localhost, for Veranda Games Lobby, Five Card Stud and Fujitzee. No real
server is contacted: the public lobby (lobby.fujinet.online) and the game
servers (5card.carr-designs.com, fujitzee.carr-designs.com) are where
real people play, and the gates never go there.

    fujinet_fake.py <dir> [--bot-ms N] [--move-s N] [--end-s N] [--start-s N]
                          [--x16] [--down lobby|stud|fujitzee] [--lobby-idle S]
                          [--synack PORT]

Three HTTP/1.1 servers on 127.0.0.1 (keep-alive, Content-Length on every
answer, GET and POST), their ports written to <dir>/ready as
"<lobby> <stud> <fujitzee>":

  (V1018: what the public servers did differently, docs/FUJINET.md "Real
  servers": the lobby's 15 games and its server ids, its kept connection
  closed after --lobby-idle s (5, Apache's), /leave?bin=1 an empty answer,
  Fujitzee's /view a 500)

  the lobby       GET /games, /games/<appkey>, /games/<appkey>/<id>
                  (platform= required; bin=1 the fixed records), /viewFull,
                  /version; its servers are the two stand-ins' public
                  tables (their player counts live) and two games with no
                  X16 client (Battleship, Texas Hold'em: nothing behind
                  their addresses). A platform matches a server when one
                  of its clients is that platform (atari, apple2, c64 ...);
                  "x16" matches only with --x16 (no real game server lists
                  the X16 today: docs/FUJINET.md)
  Five Card Stud  /tables, /state, /move/<code>, /leave, /view
  Fujitzee        /tables, /state, /ready, /roll/<keep>, /score/<index>,
                  /leave, /view
  Sea Battle      (V1220) tests/seabattle_fake.py: /tables, /state,
                  /ready/<1|0>, /place/<5 ships>, /attack/<cell>, /leave,
                  /view; its port in <dir>/port.seabattle

The game servers behave as their published API says (docs/FUJINET.md,
from github.com/FujiNetWIFI/servers' readme and protocol): tables picked
by ?table=, the player by ?player= (case insensitive, the seat taken by a
first /state), a client-centred state (the caller first), bin=1 the
fixed-size little-endian records (strings lower case, NUL padded),
bots that move after --bot-ms, a player's move made for them after
--move-s (the real servers: 39 s and 45 s), moves refused unless it is
the caller's turn. This is a stand-in written for the gate, not the
FujiNet servers' code (that repository carries no licence: nothing of
it is copied here).

<dir>/requests.log: one line a request: seconds since the start, the
server (L, S, F), the client's address and port, the path with its query.
MIT licence (see LICENSE).
"""
import http.server
import json
import os
import random
import socketserver
import sys
import threading
import time
import urllib.parse
import importlib.util

# (V1220) Sea Battle's stand-in, a file of its own beside this one
_spec = importlib.util.spec_from_file_location('seabattle_fake', os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                                          'seabattle_fake.py'))
SEA = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(SEA)

LOCK = threading.RLock()
T0 = time.time()
OPT = {'bot': 0.6, 'move': 39.0, 'end': 4.0, 'start': 3.0, 'x16': False, 'down': '', 'lobby_idle': 5.0,
       'synack': 0}
LOG = None
RNG = random.Random(1716)


def now():
    return time.time()


def fixstr(s, n, lower=True):
    """a string in n + 1 bytes, NUL padded (the servers' appendFixedLengthString)"""
    b = s.encode('latin-1', 'replace')[:n]
    if lower:
        b = b.lower()
    return b + bytes(n + 1 - len(b))


def u16(v):
    return (v & 0xFFFF).to_bytes(2, 'little')


# ====================================================================== Five Card Stud
STUD_ANTE, STUD_BRING, STUD_LOW, STUD_HIGH, STUD_PURSE = 1, 2, 5, 10, 200
WAITING, PLAYING, FOLDED, LEFT = 0, 1, 2, 3
SUITS = 'CDHS'
VALUES = {2: '2', 3: '3', 4: '4', 5: '5', 6: '6', 7: '7', 8: '8', 9: '9', 10: 'T', 11: 'J', 12: 'Q', 13: 'K', 14: 'A'}
NAMES = {2: 'Twos', 3: 'Threes', 4: 'Fours', 5: 'Fives', 6: 'Sixes', 7: 'Sevens', 8: 'Eights', 9: 'Nines',
         10: 'Tens', 11: 'Jacks', 12: 'Queens', 13: 'Kings', 14: 'Aces'}
MOVE_WORD = {'FO': 'FOLD', 'CH': 'CHECK', 'BB': 'POST', 'BL': 'BET', 'BH': 'BET', 'CA': 'CALL', 'RA': 'RAISE'}
STUD_BOTS = ['Clyd BOT', 'Jim BOT', 'Kirk BOT', 'Hulk BOT', 'Fry BOT', 'Meg BOT', 'Grif BOT', 'GPT BOT']


def card_text(c):
    return VALUES[c[0]] + SUITS[c[1]]


def hand_rank(cards):
    """(category, tie-break values, words) of up to 5 cards; higher is better"""
    vals = sorted((c[0] for c in cards), reverse=True)
    counts = {}
    for v in vals:
        counts[v] = counts.get(v, 0) + 1
    groups = sorted(counts.items(), key=lambda kv: (kv[1], kv[0]), reverse=True)
    flush = len(cards) == 5 and len({c[1] for c in cards}) == 1
    uniq = sorted(counts, reverse=True)
    straight = len(cards) == 5 and len(uniq) == 5 and (uniq[0] - uniq[4] == 4 or uniq == [14, 5, 4, 3, 2])
    top = 5 if uniq == [14, 5, 4, 3, 2] else uniq[0]
    order = [g[0] for g in groups]
    if straight and flush:
        return 8, [top], 'Straight Flush, %s high' % NAMES[top][:-1]
    if groups[0][1] == 4:
        return 7, order, 'Four of a Kind, %s' % NAMES[order[0]]
    if groups[0][1] == 3 and len(groups) > 1 and groups[1][1] == 2:
        return 6, order, 'Full House, %s full of %s' % (NAMES[order[0]], NAMES[order[1]])
    if flush:
        return 5, vals, 'Flush, %s high' % NAMES[vals[0]][:-1]
    if straight:
        return 4, [top], 'Straight, %s high' % NAMES[top][:-1]
    if groups[0][1] == 3:
        return 3, order, 'Three of a Kind, %s' % NAMES[order[0]]
    if groups[0][1] == 2 and len(groups) > 1 and groups[1][1] == 2:
        return 2, order, 'Two Pair, %s and %s' % (NAMES[order[0]], NAMES[order[1]])
    if groups[0][1] == 2:
        return 1, order, 'Pair, %s' % NAMES[order[0]]
    return 0, vals, 'High Card, %s' % NAMES[vals[0]][:-1]


class StudPlayer:
    def __init__(self, name, bot):
        self.name, self.bot = name, bot
        self.status, self.bet, self.move, self.purse = WAITING, 0, '', STUD_PURSE
        self.cards = []
        self.ping = now()


class StudTable:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [StudPlayer(STUD_BOTS[i], True) for i in range(bots)]
        self.round, self.pot, self.active = 0, 0, -1
        self.cur_bet = self.raises = self.raise_amt = 0
        self.over = False
        self.expires = now()
        self.result = 'Waiting for more players' if bots < 2 else ''
        self.by_folds = False
        self.deck, self.deck_at = [], 0

    # --- seats
    def seat(self, name):
        if not name:
            return -1
        for i, p in enumerate(self.players):
            if p.name.lower() == name.lower():
                if p.status == LEFT:
                    p.status = WAITING
                return i
        cutoff = now() - 300
        self.players = [p for p in self.players if p.status != LEFT and (p.bot or p.ping > cutoff)]
        if len(self.players) >= 8:
            return -1
        self.players.append(StudPlayer(name, False))
        return len(self.players) - 1

    def humans(self):
        slots, count = 8, 0
        for p in self.players:
            if p.bot:
                slots -= 1
            elif p.status != LEFT and p.ping > now() - 300:
                count += 1
        return slots, count

    # --- the game
    def playing(self):
        return [p for p in self.players if p.status == PLAYING]

    def timer(self, new_round=False):
        t = OPT['bot'] if self.players[self.active].bot else OPT['move']
        self.expires = now() + t + (1 if new_round else 0)

    def next_player(self):
        n = len(self.players)
        self.active = (self.active + 1) % n
        while self.players[self.active].status != PLAYING:
            self.active = (self.active + 1) % n
        self.timer()

    def first_to_act(self, high):
        best = None
        for i, p in enumerate(self.players):
            if p.status != PLAYING:
                continue
            vis = p.cards[1:]
            cat, tie, _ = hand_rank(vis)
            key = (cat, tie, max(c[0] * 4 + c[1] for c in vis))
            if best is None or (key > best[0] if high else key < best[0]):
                best = (key, i)
        return best[1] if best else 0

    def new_round(self):
        self.players = [p for p in self.players if p.status != LEFT] or self.players
        if self.round > 0:
            if len(self.playing()) < 2:
                self.end_game(False)
                return
        elif len(self.players) < 2:
            return
        self.round += 1
        if self.round == 1:
            self.pot = 0
            self.over = False
        for p in self.players:
            if self.round > 1:
                self.pot += p.bet
            else:
                if p.bot and p.purse < 25:
                    p.purse = STUD_PURSE
                if p.purse > 2:
                    p.status = PLAYING
                    p.purse -= STUD_ANTE
                    self.pot += STUD_ANTE
                else:
                    p.status = WAITING
                p.cards = []
            p.move, p.bet = '', 0
        self.cur_bet = self.raises = self.raise_amt = 0
        if self.round == 1:
            self.deck = [(v, s) for s in range(4) for v in range(2, 15)]
            RNG.shuffle(self.deck)
            self.deck_at = 0
            self.deal()
            if self.result == 'Waiting for more players':
                self.result = ''
        self.deal()
        self.active = self.first_to_act(self.round > 1)
        self.timer(True)

    def deal(self):
        for p in self.players:
            if p.status == PLAYING:
                p.cards.append(self.deck[self.deck_at])
                self.deck_at += 1

    def valid_moves(self):
        moves = []
        p = self.players[self.active]
        if self.cur_bet > 0 or self.round > 1:
            moves.append(('FO', 'Fold'))
        if self.cur_bet < STUD_LOW:
            if self.cur_bet == 0:
                moves.append(('BB', 'Post %d' % STUD_BRING) if self.round == 1 else ('CH', 'Check'))
            elif p.purse >= self.cur_bet - p.bet:
                moves.append(('CA', 'Call'))
            if p.purse >= STUD_LOW and self.round < 3:
                moves.append(('BL', 'Bet %d' % STUD_LOW))
            pair_up = any(q.status == PLAYING and len(q.cards) > 2 and q.cards[1][0] == q.cards[2][0]
                          for q in self.players)
            if p.purse >= STUD_HIGH and (self.round >= 3 or (self.round == 2 and pair_up)):
                moves.append(('BH', 'Bet %d' % STUD_HIGH))
        else:
            if p.purse >= self.cur_bet - p.bet:
                moves.append(('CA', 'Call'))
            if p.purse >= self.cur_bet - p.bet + self.raise_amt and self.raises < 3:
                moves.append(('RA', 'Raise %d' % self.raise_amt))
        return moves

    def perform(self, code):
        p = self.players[self.active]
        if p.status != PLAYING or code not in [m[0] for m in self.valid_moves()]:
            return False
        if code == 'FO':
            p.status = FOLDED
        elif code != 'CH':
            raise_ = 0
            if code == 'RA':
                raise_ = self.raise_amt
                self.raises += 1
            elif code == 'BH':
                raise_ = self.raise_amt = STUD_HIGH
            elif code == 'BL':
                raise_ = self.raise_amt = STUD_LOW
                if self.cur_bet == STUD_BRING:
                    raise_ -= STUD_BRING
            elif code == 'BB':
                raise_ = STUD_BRING
            delta = self.cur_bet + raise_ - p.bet
            self.cur_bet += raise_
            p.bet += delta
            p.purse -= delta
        p.move = MOVE_WORD[code]
        self.next_player()
        return True

    def round_done(self):
        if self.active < 0:
            return False
        a = self.players[self.active]
        return (self.cur_bet > 0 and a.bet == self.cur_bet) or (self.cur_bet == 0 and a.move != '')

    def end_game(self, abort):
        self.over, self.active, self.round = True, -1, 5
        live = []
        for i, p in enumerate(self.players):
            self.pot += p.bet
            if not abort and p.status == PLAYING:
                live.append(i)
        if not live:
            slots, _ = self.humans()
            if slots == 8:
                self.result = 'Waiting for more players'
                self.expires = now() + OPT['end']
            else:
                self.expires = now()
            return
        ranks = {i: hand_rank(self.players[i].cards) for i in live}
        best = max((r[0], r[1]) for r in ranks.values())
        winners = [i for i in live if (ranks[i][0], ranks[i][1]) == best]
        share = self.pot // len(winners)
        for i in winners:
            self.players[i].purse += share
        names = ' and '.join(self.players[i].name for i in winners)
        if len(live) > 1:
            self.by_folds = False
            self.result = '%s won with %s' % (names, ranks[winners[0]][2])
        else:
            self.by_folds = True
            self.result = names + ' won by default'
        self.expires = now() + OPT['end']

    def bot_choice(self, moves):
        p = self.players[self.active]
        choice = 1 if len(moves) > 1 and moves[1][0] == 'CH' else 0
        if p.bot:
            cat, _, _ = hand_rank(p.cards)
            if len(moves) > 1 and (cat >= 1 or any(c[0] > 10 for c in p.cards) or RNG.random() < 0.6):
                choice = 1
            if len(moves) > 2 and cat >= 2 and self.cur_bet < STUD_LOW:
                choice = 2
        return min(choice, len(moves) - 1)

    def drop_idle(self):
        cutoff = now() - 300
        self.players = [p for p in self.players if p.status != LEFT and (p.bot or p.ping > cutoff)]
        if len(self.players) < 2:
            self.result = 'Waiting for more players'

    def step(self, who):
        self.players[who].ping = now()
        if len(self.players) < 2:
            self.round, self.pot, self.active = 0, 0, -1
            return
        if self.round == 0:
            self.new_round()
            return
        if self.over:
            if now() > self.expires:
                self.drop_idle()
                self.round, self.pot, self.over = 0, 0, False
                self.new_round()
            return
        if len(self.playing()) == 1:
            self.end_game(False)
            return
        if self.round_done():
            if self.round == 4:
                self.end_game(False)
            else:
                self.new_round()
            return
        if self.active == -1 or self.players[self.active].status != LEFT:
            if now() < self.expires:
                return
        if self.active < 0:
            return
        if self.players[self.active].status in (LEFT, WAITING):
            self.next_player()
            return
        moves = self.valid_moves()
        self.perform(moves[self.bot_choice(moves)][0])

    def leave(self, who):
        p = self.players[who]
        p.status, p.move = LEFT, 'LEFT'
        if not any(q.status == PLAYING and not q.bot for q in self.players):
            self.end_game(True)
            self.drop_idle()

    def client(self, who):
        """the state as the caller sees it: (dict for JSON, bin bytes)"""
        n = len(self.players)
        active = self.active
        if self.over or n < 2 or self.round_done():
            active = -1
        start, viewing = (who, 0) if who >= 0 else (0, 1)
        out = []
        rel = -1
        for k in range(n):
            i = (start + k) % n
            p = self.players[i]
            if active == i:
                rel = k
            hand = ''
            if p.status == PLAYING:
                for j, c in enumerate(p.cards):
                    hand += card_text(c) if (j > 0 or i == who or (self.round == 5 and not self.by_folds)) else '??'
            elif p.status == FOLDED:
                hand = '??'
            out.append({'n': p.name, 's': p.status, 'b': p.bet, 'm': p.move, 'p': p.purse, 'h': hand})
        moves = self.valid_moves() if rel == 0 else []
        mt = int(self.expires - now())
        if rel > -1:
            mt -= 4
        if mt < 0 or rel != 0:
            mt = 0
        st = {'l': self.result, 'r': self.round, 'p': self.pot, 'a': rel, 'm': mt, 'v': viewing,
              'vm': [{'m': m, 'n': t} for m, t in moves], 'pl': out}
        b = fixstr(self.result, 80) + bytes([self.round]) + u16(self.pot) + bytes([rel & 255, mt & 255, viewing])
        b += bytes([len(moves)])
        for i in range(5):
            b += fixstr(moves[i][0], 2) + fixstr(moves[i][1], 9) if i < len(moves) else bytes(13)
        b += bytes([len(out)])
        for p in out:
            b += fixstr(p['n'], 8) + bytes([p['s']]) + u16(p['b']) + fixstr(p['m'], 7) + u16(p['p']) + fixstr(p['h'], 10)
        return st, b


# ====================================================================== Fujitzee
FJ_LOBBY, FJ_FINAL, FJ_OVER = 0, 13, 99
FJ_BOTS = ['AI Clyd', 'AI Meg', 'AI Kirk', 'AI Jim']
UNSET, VIEWING = -1, -2


class FjPlayer:
    def __init__(self, pid, bot):
        self.id = self.name = pid
        self.bot = bot
        self.alias = 0
        self.scores = [1 if bot else 0]
        self.ping = now()
        self.leaving = self.viewing = False


def fj_valid(scores, dice):
    """the 15 scores this roll could take (-1: not open)"""
    out = [0] * 15
    for i in range(15):
        if scores[i] >= 0 or i in (6, 7):
            out[i] = UNSET
    d = sorted(int(c) for c in dice)
    counts = {v: d.count(v) for v in set(d)}
    total = sum(d)
    for v in range(1, 7):
        if scores[v - 1] < 0 and v in counts:
            out[v - 1] = v * counts[v]
    for need, idx in ((3, 8), (4, 9)):
        if scores[idx] < 0 and max(counts.values()) >= need:
            out[idx] = total
    if scores[10] < 0 and len(counts) == 2 and min(counts.values()) >= 2:
        out[10] = 25
    run = ''.join(str(v) for v in sorted(counts))
    if scores[11] < 0 and any(r in run for r in ('1234', '2345', '3456')):
        out[11] = 30
    if scores[12] < 0 and run in ('12345', '23456'):
        out[12] = 40
    if scores[13] < 0:
        out[13] = total
    if scores[14] < 0 and len(counts) == 1:
        out[14] = 50
    return out


class FjTable:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [FjPlayer('%d%s' % (i + 1, FJ_BOTS[i]), True) for i in range(bots)]
        self.round, self.active, self.rolls = FJ_LOBBY, -1, 0
        self.dice, self.keep = '', ''
        self.over = False
        self.counting = False
        self.expires = now()
        self.prompt = 'Waiting for players' if len(self.players) < 2 else 'Waiting for everyone to ready up'

    def find(self, pid):
        for i, p in enumerate(self.players):
            if p.id.lower() == pid.lower():
                return i
        return -1

    def seat(self, pid):
        if not pid:
            return -1
        i = self.find(pid)
        if i >= 0:
            p = self.players[i]
            if self.round == FJ_LOBBY and p.viewing:
                p.viewing = False
            return i
        cutoff = now() - 300
        self.players = [p for p in self.players if not p.leaving and (p.bot or p.ping > cutoff)]
        p = FjPlayer(pid, False)
        taken = {q.name[q.alias].upper() for q in self.players if q.name}
        src = (pid + 'ZYXWUV').upper()
        for k, ch in enumerate(src):
            if ch != ' ' and ch not in taken:
                p.alias = k
                break
        if p.alias >= len(pid):
            ch = src[p.alias]
            p.name = pid[:6] + ' ' + ch
            p.alias = len(p.name) - 1
        if self.round != FJ_LOBBY:
            p.viewing = True
            p.scores = [VIEWING]
            self.players.append(p)
        else:
            at = next((k for k, q in enumerate(self.players) if q.bot), len(self.players))
            self.players.insert(at, p)
            while len(self.players) > 6 and any(q.bot for q in self.players):
                for k in range(len(self.players) - 1, -1, -1):
                    if self.players[k].bot:
                        del self.players[k]
                        break
        return self.find(pid)

    def humans(self):
        count = sum(1 for p in self.players if not p.bot and not p.leaving and p.ping > now() - 300)
        slots = 6 if self.round in (FJ_LOBBY, FJ_OVER) else count
        return slots, min(count, slots)

    def counts(self):
        ready = sum(1 for p in self.players if not p.bot and not p.leaving and p.scores[0] == 1)
        notready = sum(1 for p in self.players if not p.bot and not p.leaving and p.scores[0] != 1)
        bots = sum(1 for p in self.players if p.bot)
        return (ready > 1 or (ready > 0 and bots > 0)), ready, notready

    def reset(self):
        self.round, self.active, self.expires, self.counting = FJ_LOBBY, -1, now(), False
        self.dice = self.keep = ''
        self.rolls = 0
        for p in self.players:
            p.scores = [1 if p.bot else 0]
            p.viewing = False
        self.prompt = 'Waiting for players' if len(self.players) < 2 else 'Waiting for everyone to ready up'

    def roll(self, keep):
        if self.rolls == 0 or len(keep) != 5:
            return
        self.keep = keep
        d = self.dice or '11111'
        self.dice = ''.join(str(RNG.randint(1, 6)) if keep[i] == '1' else d[i] for i in range(5))
        self.rolls -= 1
        p = self.players[self.active]
        _, h = self.humans()
        self.expires = now() + (OPT['bot'] if p.bot else (OPT['move'] if h > 1 else 255))

    def next_player(self):
        self.active += 1
        while self.active < len(self.players) and self.players[self.active].viewing:
            self.active += 1
        if self.active >= len(self.players):
            self.active = 0
            if self.round == FJ_FINAL:
                self.end_game(False)
                return
            self.new_round()
            if self.round == FJ_OVER or self.active < 0:
                return
        p = self.players[self.active]
        self.prompt = (p.name[1:] if p.bot else p.name) + "'s turn"
        self.dice = ''
        self.rolls = 3
        self.roll('11111')

    def new_round(self):
        if len([p for p in self.players if not p.viewing]) < 2:
            if self.round > FJ_LOBBY:
                self.end_game(True)
            return
        self.round += 1
        if self.round == 1:
            self.over = False
            play = []
            for p in self.players:
                if len(play) < 6 and (p.bot or p.scores[0] == 1):
                    p.scores = [UNSET] * 16
                    p.viewing = False
                    play.append(p)
                else:
                    p.viewing = True
                    p.scores = [VIEWING]
            self.players = play + [p for p in self.players if p.viewing]
        self.active = -1
        self.next_player()

    def score(self, idx):
        p = self.players[self.active]
        valid = fj_valid(p.scores, self.dice)
        if not (0 <= idx < 15 and valid[idx] > UNSET):
            return False
        p.scores[idx] = valid[idx]
        if idx < 6:
            filled = [s for s in p.scores[:6] if s > UNSET]
            p.scores[6] = sum(filled)
            if p.scores[6] >= 63:
                p.scores[7] = 35
            elif len(filled) == 6:
                p.scores[7] = 0
        self.next_player()
        return True

    def end_game(self, abort):
        if self.round == FJ_LOBBY:
            return
        self.over, self.active, self.round, self.rolls = True, -1, FJ_OVER, 0
        best, who = 0, -1
        if not abort:
            for i, p in enumerate(self.players):
                if not p.viewing and len(p.scores) > 15:
                    total = max(p.scores[6], 0) + max(p.scores[7], 0) + sum(max(s, 0) for s in p.scores[8:15])
                    p.scores[15] = total
                    if not p.leaving and total > best:
                        best, who = total, i
        if who >= 0:
            win = [p for p in self.players if not p.leaving and not p.viewing and p.scores[15] == best]
            nm = [p.name[1:] if p.bot else p.name for p in win]
            if len(nm) == 1:
                self.prompt = '%s won with a score of %d' % (nm[0], best)
            elif len(nm) == 2:
                self.prompt = '%s and %s tied for %d!' % (nm[0], nm[1], best)
            else:
                self.prompt = '%d players tied for %d! what luck!' % (len(nm), best)
            self.expires = now() + OPT['end']
        elif any(not p.leaving and not p.viewing and not p.bot for p in self.players):
            self.prompt = 'The game was aborted early'
            self.expires = now() + OPT['end']
        else:
            self.reset()

    def bot_move(self):
        p = self.players[self.active]
        valid = fj_valid(p.scores, self.dice)
        if self.rolls > 0 and max(valid) < 25:
            d = self.dice
            best = max('123456', key=lambda v: (d.count(v), v))
            self.roll(''.join('0' if c == best else '1' for c in d))
            return
        order = [14, 12, 11, 10, 9, 8] + list(range(5, -1, -1)) + [13]
        pick = next((i for i in order if valid[i] > 0), -1)
        if pick < 0:
            pick = next(i for i in range(15) if valid[i] >= 0)
        self.score(pick)

    def step(self, who):
        if who >= 0:
            self.players[who].ping = now()
        if self.round == FJ_LOBBY:
            can, ready, notready = self.counts()
            if can:
                if not self.counting:
                    self.counting = True
                    self.expires = now() + OPT['start']
                left = int(self.expires - now())
                if left < 1:
                    self.new_round()
                else:
                    self.prompt = 'Starting in %d' % left
            else:
                self.counting = False
                self.prompt = 'Waiting for everyone to ready up' if len(self.players) > 1 else 'Waiting for players'
            return
        if self.over:
            if now() > self.expires:
                cutoff = now() - 300
                self.players = [p for p in self.players if not p.leaving and (p.bot or p.ping > cutoff)]
                self.reset()
            return
        if self.active < 0 or now() < self.expires:
            return
        p = self.players[self.active]
        if p.bot:
            self.bot_move()
        else:
            valid = fj_valid(p.scores, self.dice)
            self.score(next(i for i in range(15) if valid[i] > UNSET))

    def ready(self, who):
        if self.round == FJ_LOBBY and len(self.players) > 1:
            p = self.players[who]
            p.scores[0] = 0 if p.scores[0] == 1 else 1

    def leave(self, who):
        self.players[who].leaving = True
        left = [p for p in self.players if not p.leaving and not p.viewing]
        if len(left) < 2 or not any(not p.bot for p in left):
            self.end_game(True)
        act = self.players[self.active].id if self.active >= 0 else None
        self.players = [p for p in self.players if not p.leaving]
        if act is not None:
            self.active = self.find(act)
            if self.active < 0 and not self.over and self.round > 0:
                self.active = max(-1, min(self.active, len(self.players)) - 1)
                self.next_player()
        if len(self.players) < 2 and self.round < FJ_OVER:
            self.prompt = 'Waiting for players'

    def client(self, who):
        viewing = 1 if who < 0 or self.players[who].viewing else 0
        start = 0 if viewing else who
        n = len(self.players)
        order = [(start + k) % n for k in range(n)]
        order = [i for i in order if not self.players[i].viewing] + [i for i in order if self.players[i].viewing]
        out = [self.players[i] for i in order]
        rel = order.index(self.active) if self.active >= 0 else -1
        valid = []
        prompt = self.prompt
        mt = int(self.expires - now())
        if self.active >= 0:
            if not viewing:
                valid = fj_valid(self.players[self.active].scores, self.dice)
                if self.active == who:
                    prompt = 'Your turn'
            mt -= 4
        mt = max(mt, 0)
        st = {'n': self.name, 'p': prompt, 'r': self.round, 'l': self.rolls, 'a': rel, 'm': mt, 'v': viewing,
              'd': self.dice, 'k': self.keep, 'c': valid,
              'pl': [{'n': p.name, 'a': p.alias, 's': p.scores} for p in out]}
        b = bytes([len(out)]) + fixstr(self.name, 20) + fixstr(prompt, 40)
        b += bytes([self.round, self.rolls, rel & 255, min(mt, 255), viewing])
        b += fixstr(self.dice, 5) + fixstr(self.keep, 5)
        b += bytes((valid[i] if i < len(valid) else 0) & 255 for i in range(15))
        for p in out:
            b += fixstr(p.name, 8) + bytes([p.alias])
            b += b''.join(u16(p.scores[j] if j < len(p.scores) else 0) for j in range(16))
        return st, b


# ====================================================================== the servers
STUD = {}
FJ = {}
PORTS = {}


def tables_bin(lst):
    b = bytes([len(lst)])
    for t, n, p, m in lst:
        b += fixstr(t, 8) + fixstr(n, 20) + fixstr('%d / %d' % (p, m), 5)
    return b


def stud_init():
    for name, tid, bots, public in (('The Basement', 'basement', 0, True), ('The Den', 'den', 0, True),
                                    ('AI Room - 2 bots', 'ai2', 2, True), ('AI Room - 4 bots', 'ai4', 4, True),
                                    ('AI Room - 6 bots', 'ai6', 6, True)):
        STUD[tid] = StudTable(tid, name, bots, public)
    for i in range(1, 8):
        STUD['dev%d' % i] = StudTable('dev%d' % i, 'Dev Room - %d bots' % i, i, False)


def fj_init():
    for name, tid, bots, public in (('The Bar', 'bar', 0, True), ('Kitchen Table', 'kit', 0, True),
                                    ('AI Room - 2 bots', 'ai2', 2, True), ('AI Room - 4 bots', 'ai4', 4, True)):
        FJ[tid] = FjTable(tid, name, bots, public)
    for i in range(1, 4):
        FJ['dev%d' % i] = FjTable('dev%d' % i, 'Dev Room - %d bots' % i, i, False)


GAMES = [  # (appkey, game, server key, clients)
    (1, '5 Card Stud', 'stud', ['atari', 'apple2', 'adam', 'msdos', 'coco', 'c64']),
    (3, 'Fujitzee', 'fujitzee', ['atari', 'apple2', 'coco', 'msdos', 'adam']),
    (5, 'Battleship', 'seabattle', ['atari', 'apple2', 'coco', 'msdos', 'c64']),     # (V1220: Sea Battle)
]
OTHERS = [  # games with no X16 client: shown in the list, nothing behind them
    # (V1018) the public lobby's 15 games for atari (2026-12-13), people at
    # two of them: the list sorted as the real one (people first, then by
    # name), 5 Card Stud third and Fujitzee tenth
    (18, 'Folo', [('Folo', 'https://folo.invalid/', 8, 1)], ['atari']),
    (16, 'FujiBlast', [('FujiBlast', 'https://fujiblast.invalid/', 8, 6)], ['atari']),
    (10, 'Ali Baba', [('Ali Baba', 'https://alibaba.invalid/', 8, 0)], ['atari']),
    (12, 'Blackjack', [('Blackjack', 'https://blackjack.invalid/', 8, 0)], ['atari']),
    # (V1240) FujiBarrage's rooms as the public lobby lists them (tcp://, 10
    # seats); --barrage PORT points them at tests/barrage_fake.py
    (19, 'FujiBarrage', [(n, 'tcp://fujinet.online:9913/?table=' + t, 10, 0) for n, t in (
        ('OPEN RANGE', 'room1'), ('BOUNCE HOUSE', 'room2'), ('WRAPAROUND', 'room3'), ('MAYHEM', 'room4'),
        ('PEOPLE ONLY', 'room5'), ('PEOPLE MAYHEM', 'room6'))], ['atari', 'apple2', 'msdos']),
    (14, 'FujiRealm Demo', [('FujiRealm', 'https://fujirealm.invalid/', 8, 0)], ['atari']),
    (9, 'Fujirkle', [('Fujirkle', 'https://fujirkle.invalid/', 6, 0)], ['atari']),
    (17, 'M.U.L.E.', [('M.U.L.E.', 'https://mule.invalid/', 4, 0)], ['atari']),
    (15, 'Maze War', [('Maze War', 'https://mazewar.invalid/', 8, 0)], ['atari']),
    (6, 'Royal Game of Ur', [('Ur', 'https://ur.invalid/', 2, 0)], ['atari']),
    # (V1265) Syn-Ack Wire's four regions as the public lobby lists them (ids
    # its registration order); --synack PORT points them at tests/synack_fake.py
    (11, 'Syn-Ack Wire', [('SEOUL-NODE-2 - fast pace', 'TCP://syn-ack-wire.invalid:6505/', 6, 0),
                          ('CHIBA-GRID-7 - relaxed pace', 'TCP://syn-ack-wire.invalid:6502/', 6, 0),
                          ('NEO-KANSAI-1 - relaxed pace', 'TCP://syn-ack-wire.invalid:6503/', 6, 0),
                          ('OSAKA-SPRAWL - quicker pace', 'TCP://syn-ack-wire.invalid:6504/', 6, 0)],
     ['atari', 'apple2', 'msdos', 'coco']),
    (8, "Texas Hold'em", [('The Basement', 'https://th.invalid/?table=basement', 8, 0),
                          ('AI Room - 2 bots', 'https://th.invalid/?table=ai2', 6, 0)], ['atari', 'apple2']),
]
# (V1018) the lobby's server ids as the public lobby's (its registration
# order, not the list's: 5 Card Stud's "AI Room - 2 bots" is 5)
LOBBY_IDS = {'stud': {'ai6': 1, 'ai4': 2, 'den': 3, 'basement': 4, 'ai2': 5},
             'fujitzee': {'ai4': 1, 'ai2': 2, 'kit': 3, 'bar': 4},
             'seabattle': SEA.LOBBY_IDS}


def lobby_servers(platform):
    """[(appkey, game, id, server, serverurl, max, cur, client url)] a platform sees"""
    out = []
    plat = platform.lower()
    for key, game, srv, clients in GAMES:
        if plat not in clients and not (plat == 'x16' and OPT['x16']):
            continue
        tabs = {'stud': STUD, 'fujitzee': FJ, 'seabattle': SEA.TABLES}[srv]
        for t in sorted(tabs.values(), key=lambda t: t.tid):
            if not t.public:
                continue
            sid = LOBBY_IDS[srv][t.tid]
            slots, cur = t.humans()
            url = 'http://127.0.0.1:%d/?table=%s' % (PORTS[srv], t.tid)
            out.append((key, game, sid, t.name, url, slots, cur, 'tnfs://ec.tnfs.io/%s/game' % plat))
    for key, game, rows, clients in OTHERS:
        if plat not in clients:
            continue
        for sid, (name, url, m, c) in enumerate(rows, 1):
            if key == 11 and OPT['synack']:
                url = 'TCP://127.0.0.1:%d/' % OPT['synack']
            if OPT.get('barrage') and url.startswith('tcp://fujinet.online:9913/'):
                url = url.replace('fujinet.online:9913', '127.0.0.1:%d' % OPT['barrage'])
            out.append((key, game, sid, name, url, m, c, 'tnfs://ec.tnfs.io/%s/game' % plat))
    return out


class Quiet(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    which = '?'

    def log_message(self, *a):
        pass

    def send(self, code, body, ctype='application/json; charset=utf-8'):
        if isinstance(body, str):
            body = body.encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def answer(self, obj, binary, q):
        if binary is not None and q.get('bin') == '1':
            self.send(200, binary, 'application/octet-stream')
        else:
            self.send(200, json.dumps(obj, separators=(',', ':')))

    def do_POST(self):
        n = int(self.headers.get('Content-Length') or 0)
        if n:
            self.rfile.read(n)
        self.do_GET()

    def do_GET(self):
        u = urllib.parse.urlsplit(self.path)
        q = {k: v[-1] for k, v in urllib.parse.parse_qs(u.query, keep_blank_values=True).items()}
        with LOCK:
            LOG.write('%.3f %s %s:%d %s\n' % (now() - T0, self.which, self.client_address[0], self.client_address[1],
                                               self.path))
            LOG.flush()
            if OPT['down'] == self.which_name:
                self.send(503, '{"error":"down"}')
                return
            try:
                getattr(self, 'get_' + self.which_name)(u.path, q)
            except Exception as e:      # (a stand-in's own fault: said, not hidden)
                import traceback
                traceback.print_exc()
                self.send(500, json.dumps({'error': str(e)}))

    # --- the lobby
    def get_lobby(self, path, q):
        parts = [p for p in path.split('/') if p]
        if path == '/version':
            self.send(200, json.dumps({'version': '5.5.7-standin'}))
            return
        if path == '/viewFull':
            seen = {}
            for plat in ('atari', 'apple2', 'adam', 'msdos', 'coco', 'c64'):
                for key, game, sid, name, url, m, c, cl in lobby_servers(plat):
                    s = seen.setdefault(url, {'game': game, 'appkey': key, 'server': name, 'region': 'us',
                                              'serverurl': url, 'status': 'online', 'maxplayers': m,
                                              'curplayers': c, 'clients': [], 'id': sid})
                    s['clients'].append({'platform': plat, 'url': cl})
            self.send(200, json.dumps(list(seen.values())))
            return
        if not parts or parts[0] != 'games':
            self.send(404, '{"success":false,"message":"no such page"}')
            return
        plat = q.get('platform', '')
        if not plat:
            self.send(400, '{"success":false,"message":"you need to submit a platform"}')
            return
        rows = lobby_servers(plat)
        binary = q.get('bin') in ('1', '2')
        if len(parts) == 1:
            games = {}
            for key, game, sid, name, url, m, c, cl in rows:
                g = games.setdefault(key, [game, 0])
                g[1] += c
            lst = sorted(games.items(), key=lambda kv: (kv[1][1] == 0, kv[1][0].lower()))
            if not lst:
                self.send(404, '{"success":false,"message":"No games available"}')
                return
            if binary:
                b = bytes([len(lst), 0, 0])
                for key, (game, p) in lst:
                    b += bytes([key]) + fixstr(game, 16, False) + bytes([min(p, 255)])
                self.send(200, b, 'application/octet-stream')
            else:
                self.send(200, json.dumps([{'t': k, 'g': g, 'p': p} for k, (g, p) in lst]))
            return
        try:
            key = int(parts[1])
        except ValueError:
            key = 0
        if not 1 <= key <= 255:
            self.send(400, '{"success":false,"message":"game must be a number from 1 to 255"}')
            return
        mine = [r for r in rows if r[0] == key]
        if len(parts) == 2:
            mine.sort(key=lambda r: (-r[6], r[3]))
            if not mine:
                self.send(404, '{"success":false,"message":"No servers available for game %d"}' % key)
                return
            if binary:
                b = bytes([len(mine), 0, 0])
                for r in mine:
                    b += bytes([r[2]]) + fixstr(r[3], 32, False) + bytes([r[5], r[6]])
                self.send(200, b, 'application/octet-stream')
            else:
                self.send(200, json.dumps([{'i': r[2], 's': r[3], 'm': r[5], 'p': r[6]} for r in mine]))
            return
        try:
            sid = int(parts[2])
        except ValueError:
            sid = 0
        hit = [r for r in mine if r[2] == sid]
        if not hit:
            self.send(404, '{"success":false,"message":"No instance available for server %d on %s"}' % (sid, plat))
            return
        r = hit[0]
        if binary:
            self.send(200, fixstr(r[4], 64, False) + fixstr(r[7], 64, False), 'application/octet-stream')
        else:
            self.send(200, json.dumps({'u': r[4], 'c': r[7]}))

    # --- the game servers
    def get_game(self, path, q, tabs, kind):
        if path == '/tables':
            dev = q.get('dev') == '1'
            lst = []
            for t in reversed(list(tabs.values())):
                if t.public != dev:
                    slots, cur = t.humans()
                    lst.append((t.tid, t.name, min(cur, slots), slots))
            self.answer([{'t': a, 'n': b, 'p': c, 'm': d} for a, b, c, d in lst], tables_bin(lst), q)
            return
        tid = (q.get('table') or 'default').lower()
        t = tabs.get(tid)
        player = q.get('player', '')
        if t is None:
            self.send(200, 'null')
            return
        who = t.seat(player)
        if path == '/leave':
            if who >= 0:
                t.leave(who)
            # (V1018) the real servers serialise the string "bye": with bin=1
            # nothing (an empty 200), as 5card and fujitzee.carr-designs.com answer
            if q.get('bin') == '1':
                self.send(200, b'', 'application/octet-stream')
            else:
                self.send(200, '"bye"')
            return
        if path == '/view' and kind == 'fujitzee':
            # (V1018) the public Fujitzee server answers /view with a 500 and
            # no body (2026-12-13); the clients never ask for it
            self.send(500, b'', 'text/html')
            return
        if path == '/view':
            st, b = t.client(who)
            self.answer(st, b, q)
            return
        if path == '/state':
            if who >= 0 or kind == 'fujitzee':
                t.step(who)
                who = t.find(player) if kind == 'fujitzee' and player else who
        elif kind == 'stud' and path.startswith('/move/'):
            if who >= 0 and who == t.active:
                t.players[who].ping = now()
                t.perform(path[6:].upper())
        elif kind == 'fujitzee' and path == '/ready':
            if who >= 0:
                t.ready(who)
        elif kind == 'fujitzee' and path.startswith('/roll/'):
            if who >= 0 and who == t.active:
                t.players[who].ping = now()
                t.roll(path[6:])
        elif kind == 'fujitzee' and path.startswith('/score/'):
            if who >= 0 and who == t.active:
                t.players[who].ping = now()
                try:
                    t.score(int(path[7:]))
                except ValueError:
                    pass
        else:
            self.send(404, '404 page not found', 'text/plain')
            return
        st, b = t.client(who)
        self.answer(st, b, q)

    def get_stud(self, path, q):
        self.get_game(path, q, STUD, 'stud')

    def get_fujitzee(self, path, q):
        self.get_game(path, q, FJ, 'fujitzee')

    def get_seabattle(self, path, q):
        SEA.get(self, path, q)


def serve(name, tag):
    h = type('H_' + name, (Handler,), {'which': tag, 'which_name': name})
    if name == 'lobby':
        # (V1018) the public lobby (Apache) closes a kept connection idle for
        # 5 s: the Lobby's next refresh, 30 s on, finds it closed
        h.timeout = OPT['lobby_idle']
    s = Quiet(('127.0.0.1', 0), h)
    PORTS[name] = s.server_address[1]
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def main(argv):
    global LOG
    if not argv:
        sys.exit(__doc__)
    d = argv[0]
    a = argv[1:]
    while a:
        k = a.pop(0)
        if k == '--bot-ms':
            OPT['bot'] = int(a.pop(0)) / 1000.0
        elif k == '--move-s':
            OPT['move'] = float(a.pop(0))
        elif k == '--end-s':
            OPT['end'] = float(a.pop(0))
        elif k == '--start-s':
            OPT['start'] = float(a.pop(0))
        elif k == '--lobby-idle':
            OPT['lobby_idle'] = float(a.pop(0))
        elif k == '--synack':
            OPT['synack'] = int(a.pop(0))
        elif k == '--x16':
            OPT['x16'] = True
        elif k == '--down':
            OPT['down'] = a.pop(0)
        elif k == '--barrage':
            OPT['barrage'] = int(a.pop(0))
        else:
            sys.exit('fujinet_fake.py: what is %s?' % k)
    os.makedirs(d, exist_ok=True)
    LOG = open(os.path.join(d, 'requests.log'), 'w')
    stud_init()
    fj_init()
    serve('lobby', 'L')
    serve('stud', 'S')
    serve('fujitzee', 'F')
    SEA.OPT.update((k, OPT[k]) for k in ('bot', 'move', 'end', 'start'))     # (V1220: Sea Battle, its port in a file of its own)
    SEA.init()
    serve('seabattle', 'B')
    with open(os.path.join(d, 'port.seabattle'), 'w') as f:
        f.write('%d\n' % PORTS['seabattle'])
    with open(os.path.join(d, 'ready.tmp'), 'w') as f:
        f.write('%d %d %d\n' % (PORTS['lobby'], PORTS['stud'], PORTS['fujitzee']))
    os.rename(os.path.join(d, 'ready.tmp'), os.path.join(d, 'ready'))
    try:
        while True:
            time.sleep(3600)
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
