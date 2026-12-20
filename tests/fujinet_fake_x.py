#!/usr/bin/env python3
"""Gate fujinet (DECISIONS V1200-V1219): stand-ins for three more FujiNet
Game System servers, for Veranda's Texas Hold'em, Blackjack and Fujirkle.
No real server is contacted: the public ones (th.carr-designs.com,
blackjack.carr-designs.com, fujirkle.carr-designs.com) are where real
people play, and the gates never go there.

    fujinet_fake_x.py <dir> [--bot-ms N] [--move-s N] [--end-s N]
                            [--fk-target N] [--down holdem|blackjack|fujirkle]

Three HTTP/1.1 servers on 127.0.0.1 (tests/fujinet_fake.py's: keep-alive,
Content-Length on every answer, GET and POST, <dir>/requests.log with H,
B and K for the servers), their ports written to <dir>/ready as
"<holdem> <blackjack> <fujirkle>":

  Texas Hold'em   /tables, /state, /move/<code>, /leave, /view
  Blackjack       /tables, /state, /move/<code>, /leave, /view
  Fujirkle        /tables, /state, /ready, /roll/<mask>, /bank/<mask>,
                  /leave, /view

Written from the servers' published API and wire layouts (docs/FUJINET.md:
their readmes and serialisers in github.com/FujiNetWIFI/servers): tables
picked by ?table=, the player by ?player= (case insensitive, the seat
taken by a first request), a client-centred state (the caller first),
bin=1 the fixed little-endian records (strings lower case, NUL padded),
bots after --bot-ms, a player's move made for them after --move-s, moves
refused unless it is the caller's turn. The rules as those servers play
them (blinds 5 and 10, purses of 1000; Blackjack's 6-deck shoe, 3:2,
the dealer standing on soft 17, bets of 10-100; Fujirkle's scoring, hot
dice, the final round), with --fk-target lowering Fujirkle's 10,000 so a
gate plays a whole game. A stand-in, not the servers' code (that
repository carries no licence: nothing of it is copied here). MIT licence
(see LICENSE).
"""
import importlib.util
import itertools
import json
import os
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('fujinet_fake', os.path.join(HERE, 'fujinet_fake.py'))
F = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(F)
fixstr, u16, now, hand_rank, card_text = F.fixstr, F.u16, F.now, F.hand_rank, F.card_text

OPT = F.OPT
OPT.update({'fk_target': 10000})
RNG = random.Random(1203)
WAITING, PLAYING, FOLDED, LEFT, ALLIN = 0, 1, 2, 3, 4


def tables_bin(lst):
    return F.tables_bin(lst)


# ====================================================================== Texas Hold'em
TH_SB, TH_BB, TH_PURSE = 5, 10, 1000
TH_BOTS = ['Clyd BOT', 'Jim BOT', 'Kirk BOT', 'Hulk BOT', 'Fry BOT', 'Meg BOT', 'Grif BOT', 'GPT BOT']
TH_WORD = {'FO': 'FOLD', 'CH': 'CHECK', 'BL': 'BET', 'BH': 'BET', 'CA': 'CALL', 'RL': 'RAISE', 'RH': 'RAISE',
           'AI': 'ALLIN'}


def best7(cards):
    """the best 5 of up to 7 cards: (category, tie-break, words)"""
    best = None
    for five in itertools.combinations(cards, 5):
        r = hand_rank(list(five))
        if best is None or (r[0], r[1]) > (best[0], best[1]):
            best = r
    return best


class ThPlayer:
    def __init__(self, name, bot):
        self.name, self.bot = name, bot
        self.status, self.bet, self.total, self.move, self.purse = WAITING, 0, 0, '', TH_PURSE
        self.cards = []
        self.acted = False
        self.ping = now()


class ThTable:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [ThPlayer(TH_BOTS[i], True) for i in range(bots)]
        self.round, self.pot, self.active, self.button = 0, 0, -1, -1
        self.cur_bet = self.last_raise = 0
        self.board, self.deck = [], []
        self.over, self.by_folds = False, False
        self.expires = now()
        self.result = 'Waiting for more players'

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
        self.players.append(ThPlayer(name, False))
        return len(self.players) - 1

    def humans(self):
        slots, count = 8, 0
        for p in self.players:
            if p.bot:
                slots -= 1
            elif p.status != LEFT and p.ping > now() - 300:
                count += 1
        return slots, count

    def seat_after(self, i, statuses):
        n = len(self.players)
        for k in range(1, n + 1):
            j = (i + k) % n
            if self.players[j].status in statuses:
                return j
        return -1

    def timer(self, extra=0):
        # (extra: the server's second more for a street's first player, no
        # more than the bots' time here, so the gate's shortened bots keep it short)
        p = self.players[self.active]
        self.expires = now() + (OPT['bot'] if p.bot else OPT['move']) + min(extra, OPT['bot'])

    def post(self, i, amount):
        p = self.players[i]
        amount = min(amount, p.purse)
        p.purse -= amount
        p.bet += amount
        p.total += amount
        self.pot += amount
        p.move = 'POST'
        if not p.purse:
            p.status = ALLIN

    def new_hand(self):
        self.players = [p for p in self.players if p.status != LEFT and (p.bot or p.ping > now() - 300)]
        if len(self.players) < 2:
            self.round, self.active = 0, -1
            self.result = 'Waiting for more players'
            return
        self.round, self.pot, self.over, self.by_folds = 1, 0, False, False
        self.board, self.cur_bet, self.last_raise = [], 0, 0
        live = 0
        for p in self.players:
            if p.bot and p.purse < 25:
                p.purse = TH_PURSE
            p.cards, p.bet, p.total, p.move, p.acted = [], 0, 0, '', False
            p.status = PLAYING if p.purse > 0 else WAITING
            live += p.status == PLAYING
        if live < 2:
            self.round, self.active = 0, -1
            self.result = 'Waiting for more players'
            return
        if self.result == 'Waiting for more players':
            self.result = ''
        self.deck = [(v, s) for s in range(4) for v in range(2, 15)]
        RNG.shuffle(self.deck)
        for _ in range(2):
            for p in self.players:
                if p.status == PLAYING:
                    p.cards.append(self.deck.pop())
        self.button = self.seat_after(self.button, (PLAYING,))
        if live == 2:
            sb = self.button
            bb = self.seat_after(sb, (PLAYING,))
            first = sb
        else:
            sb = self.seat_after(self.button, (PLAYING,))
            bb = self.seat_after(sb, (PLAYING,))
            first = self.seat_after(bb, (PLAYING,))
        self.post(sb, TH_SB)
        self.post(bb, TH_BB)
        self.cur_bet = self.last_raise = TH_BB
        if self.players[first].status != PLAYING:
            first = self.seat_after(first, (PLAYING,))
        self.active = first
        if first < 0:
            self.run_out()
            return
        self.timer(1)

    def chips(self, code):
        p = self.players[self.active]
        call = self.cur_bet - p.bet
        inc = max(self.last_raise, TH_BB)
        return {'CA': call, 'BL': TH_BB, 'BH': 2 * TH_BB, 'RL': call + inc, 'RH': call + 2 * inc,
                'AI': p.purse}.get(code, -1)

    def valid_moves(self):
        p = self.players[self.active]
        moves = [('FO', 'Fold')]
        call = self.cur_bet - p.bet
        if call <= 0:
            moves.append(('CH', 'Check'))
        elif p.purse >= call:
            moves.append(('CA', 'Call %d' % call))
        if self.cur_bet == 0:
            for c in ('BL', 'BH'):
                if p.purse >= self.chips(c):
                    moves.append((c, 'Bet %d' % self.chips(c)))
        else:
            for c in ('RL', 'RH'):
                if p.purse >= self.chips(c):
                    moves.append((c, 'Raise %d' % self.chips(c)))
        if p.purse > 0:
            moves.append(('AI', 'All-in %d' % p.purse))
        return moves

    def perform(self, code):
        p = self.players[self.active]
        if p.status != PLAYING or code not in [m[0] for m in self.valid_moves()]:
            return False
        if code == 'FO':
            p.status = FOLDED
        elif code != 'CH':
            amt = min(self.chips(code), p.purse)
            p.purse -= amt
            self.pot += amt
            p.bet += amt
            p.total += amt
            if p.bet > self.cur_bet:
                self.last_raise = p.bet - self.cur_bet
                self.cur_bet = p.bet
                for i, q in enumerate(self.players):
                    if i != self.active and q.status == PLAYING:
                        q.acted = False
            if not p.purse:
                p.status = ALLIN
        p.acted = True
        p.move = TH_WORD[code]
        self.active = self.seat_after(self.active, (PLAYING,))
        if self.active >= 0:
            self.timer()
        return True

    def round_done(self):
        if self.over or not 1 <= self.round <= 4:
            return False
        return all(p.acted and p.bet >= self.cur_bet for p in self.players if p.status == PLAYING)

    def in_hand(self):
        return [i for i, p in enumerate(self.players) if p.status in (PLAYING, ALLIN)]

    def run_out(self):
        while len(self.board) < 5:
            self.board.append(self.deck.pop())
        self.round = 4
        self.end(False)

    def advance(self):
        if len(self.in_hand()) < 2:
            self.end(False)
            return
        if self.round < 4 and sum(1 for p in self.players if p.status == PLAYING) < 2:
            self.run_out()
            return
        if self.round == 4:
            self.end(False)
            return
        self.board += [self.deck.pop() for _ in range(3 if self.round == 1 else 1)]
        self.round += 1
        self.cur_bet = self.last_raise = 0
        for p in self.players:
            p.bet, p.acted = 0, False
            if p.status == PLAYING:
                p.move = ''
        self.active = self.seat_after(self.button, (PLAYING,))
        if self.active < 0:
            self.run_out()
            return
        self.timer(1)

    def end(self, abort):
        self.over, self.active, self.round = True, -1, 5
        for p in self.players:
            p.bet = 0
        live = self.in_hand()
        if abort or not live:
            self.result = 'Game ended. Ready for new hand.'
        elif len(live) == 1:
            w = self.players[live[0]]
            w.purse += self.pot
            self.by_folds = True
            self.result = '%s won by default' % w.name
        else:
            self.by_folds = False
            ranks = {i: best7(self.players[i].cards + self.board) for i in live}
            top = max((r[0], r[1]) for r in ranks.values())
            winners = [i for i in live if (ranks[i][0], ranks[i][1]) == top]
            share = self.pot // len(winners)
            for k, i in enumerate(winners):
                self.players[i].purse += share + (self.pot % len(winners) if k == 0 else 0)
            self.result = '%s won with %s' % (' and '.join(self.players[i].name for i in winners),
                                              ranks[winners[0]][2])
        self.expires = now() + OPT['end']

    def bot_move(self):
        moves = self.valid_moves()
        codes = [m[0] for m in moves]
        p = self.players[self.active]
        cards = p.cards + self.board
        strong = (best7(cards)[0] >= 1) if len(cards) >= 5 else (p.cards[0][0] == p.cards[1][0] or
                                                                   max(c[0] for c in p.cards) >= 12)
        if 'CH' in codes:
            return 'BL' if strong and 'BL' in codes and RNG.random() < 0.3 else 'CH'
        if 'CA' in codes and (strong or RNG.random() < 0.7):
            return 'CA'
        return 'FO'

    def step(self, who):
        self.players[who].ping = now()
        if not any(not p.bot and p.status != LEFT for p in self.players):
            return
        if len(self.players) < 2:
            self.round, self.pot, self.active = 0, 0, -1
            return
        if self.round == 0:
            self.new_hand()
            return
        if self.over:
            if now() > self.expires:
                self.round, self.pot = 0, 0
                self.new_hand()
            return
        if len(self.in_hand()) == 1:
            self.end(False)
            return
        if self.round_done():
            self.advance()
            return
        if self.active < 0 or now() < self.expires:
            return
        if self.players[self.active].status != PLAYING:
            self.active = self.seat_after(self.active, (PLAYING,))
            return
        self.perform(self.bot_move() if self.players[self.active].bot else 'FO')
        if self.round_done():
            self.advance()

    def leave(self, who):
        p = self.players[who]
        p.status, p.move = LEFT, 'LEFT'
        if not any(q.status == PLAYING and not q.bot for q in self.players) and not self.over:
            self.end(True)

    def client(self, who):
        n = len(self.players)
        active = self.active
        if self.over or n < 2 or self.round_done():
            active = -1
        start, viewing = (who, 0) if who >= 0 else (0, 1)
        showdown = self.round == 5 and not self.by_folds
        out, rel = [], -1
        for k in range(n):
            i = (start + k) % n
            p = self.players[i]
            if active == i:
                rel = k
            hand = ''
            if p.status in (PLAYING, ALLIN):
                hand = ''.join(card_text(c) for c in p.cards) if (i == who or showdown) else '??' * len(p.cards)
            elif p.status == FOLDED:
                hand = '??'
            out.append({'n': p.name, 's': p.status, 'b': p.bet, 'm': p.move, 'p': p.purse, 'h': hand})
        moves = self.valid_moves() if rel == 0 and not viewing else []
        mt = int(self.expires - now()) - 4 if rel == 0 else 0
        mt = max(0, min(mt, 255))
        comm = ''.join(card_text(c) for c in self.board)
        st = {'l': self.result, 'r': self.round, 'p': self.pot, 'a': rel, 'm': mt, 'v': viewing, 'c': comm,
              'vm': [{'m': m, 'n': t} for m, t in moves], 'pl': out}
        b = fixstr(self.result, 80) + bytes([self.round]) + u16(self.pot) + bytes([rel & 255, mt, viewing])
        b += fixstr(comm, 10) + bytes([min(len(moves), 5)])
        for i in range(5):
            b += fixstr(moves[i][0], 2) + fixstr(trim_word(moves[i][1], 9), 9) if i < len(moves) else bytes(13)
        b += bytes([len(out)])
        for p in out:
            b += fixstr(p['n'], 8) + bytes([PLAYING if p['s'] == ALLIN else p['s']]) + u16(p['b'])
            b += fixstr(p['m'], 7) + u16(p['p']) + fixstr(p['h'], 10)
        return st, b


def trim_word(s, n):
    """(the server's trimToWord) whole words dropped from the end to fit n"""
    while len(s) > n:
        if ' ' not in s:
            return s[:n]
        s = s[:s.rindex(' ')]
    return s


# ====================================================================== Blackjack
BJ_PURSE, BJ_MIN, BJ_MAX_PL = 1000, 10, 5
BJ_BETS = [10, 20, 50, 100]
BJ_BOTS = ['Clyd BOT', 'Meg BOT', 'Kirk BOT', 'Jim BOT']
R_NONE, R_WIN, R_LOSE, R_PUSH, R_BJ, R_SURR = range(6)


def bj_value(cards):
    total = sum(11 if v == 14 else 10 if v > 10 else v for v, s in cards)
    aces = sum(1 for v, s in cards if v == 14)
    soft = False
    while total > 21 and aces:
        total -= 10
        aces -= 1
    if aces and total <= 21:
        soft = True
    return total, soft


def is_bj(cards, split=False):
    return not split and len(cards) == 2 and bj_value(cards)[0] == 21


class BjHand:
    def __init__(self, bet):
        self.cards, self.bet, self.result = [], bet, R_NONE
        self.split = self.doubled = self.surr = self.done = False

    def flags(self):
        t, soft = bj_value(self.cards)
        return ((1 if soft else 0) | (2 if is_bj(self.cards, self.split) else 0) | (4 if t > 21 else 0) |
                (8 if self.doubled else 0) | (16 if self.surr else 0) | (32 if self.done else 0))


class BjPlayer:
    def __init__(self, name, bot):
        self.name, self.bot = name, bot
        self.status, self.purse, self.move, self.hands, self.last = WAITING, BJ_PURSE, '', [], 0
        self.ping = now()


class BjTable:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [BjPlayer(BJ_BOTS[i], True) for i in range(bots)]
        self.queue = []
        self.round, self.active, self.ahand = 0, -1, 0
        self.dealer, self.hole = [], False
        self.shoe = []
        self.expires = now()
        self.result = 'Waiting for players'

    def find(self, name):
        for i, p in enumerate(self.players):
            if p.name.lower() == name.lower():
                return i
        return -1

    def seat(self, name):
        if not name:
            return -1
        i = self.find(name)
        if i >= 0:
            p = self.players[i]
            if p.status == LEFT:
                p.status = PLAYING if p.hands and self.round != 5 else WAITING
            return i
        if any(q.name.lower() == name.lower() for q in self.queue):
            return -1
        if len(self.players) < BJ_MAX_PL:
            self.players.append(BjPlayer(name, False))
            return len(self.players) - 1
        self.queue.append(BjPlayer(name, False))
        return -1

    def humans(self):
        return BJ_MAX_PL, sum(1 for p in self.players + self.queue if not p.bot and p.status != LEFT and
                              p.ping > now() - 300)

    def draw(self):
        if not self.shoe or len(self.shoe) < 6 * 52 // 4:
            self.shoe = [(v, s) for _ in range(6) for s in range(4) for v in range(2, 15)]
            RNG.shuffle(self.shoe)
        return self.shoe.pop()

    def timer(self):
        p = self.players[self.active]
        humans = sum(1 for q in self.players + self.queue if not q.bot and q.status != LEFT)
        self.expires = now() + (OPT['bot'] if p.bot else (OPT['move'] if humans > 1 else 255))

    def refresh(self):
        self.players = [p for p in self.players if p.status != LEFT and (p.bot or p.ping > now() - 300)]
        while self.queue:
            if len(self.players) >= BJ_MAX_PL:
                b = next((k for k, p in enumerate(self.players) if p.bot), -1)
                if b < 0:
                    break
                del self.players[b]
            self.players.append(self.queue.pop(0))
        self.players.sort(key=lambda p: p.bot)

    def start_bets(self):
        self.refresh()
        self.dealer, self.hole, self.active, self.ahand = [], False, -1, 0
        if not self.players:
            self.round, self.result = 0, 'Waiting for players'
            return
        for p in self.players:
            p.hands, p.move = [], ''
            if p.purse < BJ_MIN:
                p.purse = BJ_PURSE
            if p.status != LEFT:
                p.status = WAITING
        self.round, self.result = 1, 'Place your bets'
        self.next_bettor()
        self.run_bets()

    def next_bettor(self):
        for i in range(self.active + 1, len(self.players)):
            if self.players[i].status == WAITING:
                self.active = i
                self.timer()
                return
        self.active = -1

    def place(self, amount):
        p = self.players[self.active]
        p.purse -= amount
        p.last = amount
        p.hands = [BjHand(amount)]
        p.status = PLAYING
        p.move = 'bet %d' % amount

    def run_bets(self):
        while self.active >= 0:
            p = self.players[self.active]
            if p.bot and p.status != LEFT:
                self.place(BJ_BETS[RNG.randrange(3)] if p.purse >= 50 else BJ_MIN)
            elif p.status != LEFT:
                if now() < self.expires:
                    return
                p.move = 'sit out'
            self.next_bettor()
        self.deal()

    def deal(self):
        bettors = [p for p in self.players if p.status == PLAYING]
        if not bettors:
            self.round, self.result = 5, 'No bets this hand'
            self.expires = now() + OPT['end']
            return
        for _ in range(2):
            for p in bettors:
                p.hands[0].cards.append(self.draw())
            self.dealer.append(self.draw())
        for p in bettors:
            if is_bj(p.hands[0].cards):
                p.hands[0].done = True
                p.move = 'bj'
        if bj_value(self.dealer[:1])[0] >= 10 and is_bj(self.dealer):
            self.hole = True
            self.settle()
            return
        self.round, self.result, self.active, self.ahand = 2, '', 0, 0
        self.advance()

    def advance(self):
        for i in range(max(self.active, 0), len(self.players)):
            p = self.players[i]
            if p.status != PLAYING:
                continue
            for h, hand in enumerate(p.hands):
                if not hand.done:
                    self.active, self.ahand = i, h
                    self.timer()
                    return
        self.active, self.ahand, self.round = -1, 0, 3
        self.expires = now() + OPT['bot']

    def valid_moves(self):
        if self.active < 0:
            return []
        p = self.players[self.active]
        if self.round == 1:
            m = [('RB', 'Same %d' % p.last)] if 0 < p.last <= p.purse else []
            return m + [('B%d' % (i + 1), 'Bet %d' % b) for i, b in enumerate(BJ_BETS) if b <= p.purse]
        if self.round != 2 or self.ahand >= len(p.hands) or p.hands[self.ahand].done:
            return []
        h = p.hands[self.ahand]
        two = len(h.cards) == 2
        m = [('HI', 'Hit'), ('ST', 'Stand')]
        if two and p.purse >= h.bet:
            m.append(('DD', 'Double'))
        val = lambda c: 10 if c[0] in (10, 11, 12, 13) else c[0]
        if two and len(p.hands) == 1 and p.purse >= h.bet and val(h.cards[0]) == val(h.cards[1]):
            m.append(('SP', 'Split'))
        if two and len(p.hands) == 1:
            m.append(('SU', 'Surrender'))
        return m

    def perform(self, code):
        if code not in [m[0] for m in self.valid_moves()]:
            return False
        p = self.players[self.active]
        if self.round == 1:
            self.place(p.last if code == 'RB' else BJ_BETS[int(code[1]) - 1])
            self.next_bettor()
            self.run_bets()
            return True
        h = p.hands[self.ahand]
        if code == 'HI':
            h.cards.append(self.draw())
            p.move = 'hit'
        elif code == 'ST':
            h.done, p.move = True, 'stand'
        elif code == 'DD':
            p.purse -= h.bet
            h.bet *= 2
            h.doubled = h.done = True
            h.cards.append(self.draw())
            p.move = 'double'
        elif code == 'SP':
            p.purse -= h.bet
            second = BjHand(h.bet)
            second.cards, second.split = [h.cards[1], self.draw()], True
            h.cards, h.split = [h.cards[0], self.draw()], True
            p.hands.append(second)
            if h.cards[0][0] == 14:
                h.done = second.done = True
            p.move = 'split'
        elif code == 'SU':
            h.surr = h.done = True
            p.move = 'surr'
        for k, hh in enumerate(p.hands):
            t = bj_value(hh.cards)[0]
            if t > 21:
                hh.done = True
                if k == self.ahand:
                    p.move = 'bust'
            elif t == 21 or len(hh.cards) >= 8:
                hh.done = True
        if p.hands[self.ahand].done:
            self.advance()
        else:
            self.timer()
        return True

    def bot_move(self):
        p = self.players[self.active]
        t, soft = bj_value(p.hands[self.ahand].cards)
        up = bj_value(self.dealer[:1])[0]
        codes = [m[0] for m in self.valid_moves()]
        if t in (10, 11) and 'DD' in codes and up < 10:
            return 'DD'
        if t < 12 or (t < 17 and up >= 7) or (soft and t < 18):
            return 'HI'
        return 'ST'

    def dealer_step(self):
        t = bj_value(self.dealer)[0]
        live = any(bj_value(h.cards)[0] <= 21 and not h.surr and not is_bj(h.cards, h.split)
                   for p in self.players for h in p.hands)
        if not self.hole:
            self.hole = True
        elif t < 17 and live:
            self.dealer.append(self.draw())
        else:
            self.settle()
            return
        self.result = 'Dealer has %d' % bj_value(self.dealer)[0]
        self.expires = now() + OPT['bot']

    def settle(self):
        dt = bj_value(self.dealer)[0]
        dbj = is_bj(self.dealer)
        for p in self.players:
            if not p.hands:
                continue
            net = 0
            for h in p.hands:
                t = bj_value(h.cards)[0]
                bj = is_bj(h.cards, h.split)
                if h.surr:
                    ret, h.result = h.bet // 2, R_SURR
                elif t > 21:
                    ret, h.result = 0, R_LOSE
                elif bj and dbj:
                    ret, h.result = h.bet, R_PUSH
                elif bj:
                    ret, h.result = h.bet + h.bet * 3 // 2, R_BJ
                elif dbj:
                    ret, h.result = 0, R_LOSE
                elif dt > 21 or t > dt:
                    ret, h.result = 2 * h.bet, R_WIN
                elif t == dt:
                    ret, h.result = h.bet, R_PUSH
                else:
                    ret, h.result = 0, R_LOSE
                h.done = True
                p.purse += ret
                net += ret - h.bet
            p.move = '+%d' % net if net > 0 else ('%d' % net if net < 0 else 'push')
        self.result = ('Dealer has blackjack' if dbj else 'Dealer busts with %d' % dt if dt > 21 else
                       'Dealer has %d' % dt)
        self.round, self.active, self.ahand = 5, -1, 0
        self.expires = now() + OPT['end']

    def step(self, who):
        if who >= 0:
            self.players[who].ping = now()
        if not any(not p.bot and p.status != LEFT for p in self.players + self.queue):
            return
        if self.round == 0:
            self.start_bets()
        elif self.round == 1:
            self.run_bets()
        elif self.round == 2:
            if self.active < 0:
                self.advance()
                return
            p = self.players[self.active]
            if p.status != PLAYING:
                self.advance()
                return
            if now() < self.expires:
                return
            self.perform(self.bot_move() if p.bot else 'ST')
        elif self.round == 3:
            if now() >= self.expires:
                self.dealer_step()
        elif self.round == 5:
            if now() >= self.expires:
                self.start_bets()

    def leave(self, who):
        p = self.players[who]
        p.status, p.move = LEFT, 'left'
        if not any(not q.bot and q.status != LEFT for q in self.players + self.queue) and self.round != 0:
            for q in self.players:
                if self.round != 5:
                    q.purse += sum(h.bet for h in q.hands)
                q.hands, q.move = [], ''
                if q.status == PLAYING:
                    q.status = WAITING
            self.dealer, self.hole, self.round, self.active, self.ahand = [], False, 0, -1, 0
            self.result = 'Waiting for players'
            self.refresh()

    def client(self, who):
        dealer = self.dealer
        if not self.hole and len(dealer) > 1:
            dtext = card_text(dealer[0]) + '??'
            dealer = dealer[:1]
        else:
            dtext = ''.join(card_text(c) for c in dealer[:10])
        dtotal, dflags = 0, 0
        if dealer:
            dh = BjHand(0)
            dh.cards = dealer
            dtotal, dflags = bj_value(dealer)[0], dh.flags() & ~32
        start, viewing = (who, 0) if who >= 0 else (0, 1)
        n = len(self.players)
        out, rel = [], -1
        for k in range(n):
            i = (start + k) % n
            if i == self.active:
                rel = k
            p = self.players[i]
            out.append({'n': p.name, 's': p.status, 'p': p.purse, 'm': p.move,
                        'hs': [{'b': h.bet, 't': bj_value(h.cards)[0], 'f': h.flags(), 'r': h.result,
                                'c': ''.join(card_text(c) for c in h.cards[:8])} for h in p.hands]})
        moves, mt = [], 0
        if rel == 0 and not viewing:
            moves = self.valid_moves()
            mt = max(0, min(int(self.expires - now()) - 4, 255))
        st = {'l': self.result, 'r': self.round, 'a': rel, 'ah': self.ahand, 'm': mt, 'v': viewing, 'd': dtext,
              'dt': dtotal, 'df': dflags, 'vm': [{'m': m, 'n': t} for m, t in moves], 'pl': out}
        b = fixstr(self.result, 40) + bytes([self.round, rel & 255, self.ahand, mt, viewing])
        b += fixstr(dtext, 20) + bytes([dtotal, dflags, min(len(moves), 5)])
        for i in range(5):
            b += fixstr(moves[i][0], 2) + fixstr(moves[i][1], 9) if i < len(moves) else bytes(13)
        b += bytes([len(out)])
        for p in out:
            b += fixstr(p['n'], 8) + bytes([p['s']]) + u16(min(p['p'], 0xFFFF)) + fixstr(p['m'], 7)
            b += bytes([len(p['hs'])])
            for i in range(2):
                h = p['hs'][i] if i < len(p['hs']) else {'b': 0, 't': 0, 'f': 0, 'r': 0, 'c': ''}
                b += u16(h['b']) + bytes([h['t'], h['f'], h['r']]) + fixstr(h['c'], 16)
        return st, b


# ====================================================================== Fujirkle
FK_BOTS = ['AI Clyd', 'AI Meg', 'AI Kirk', 'AI Jim']
FK_MAX = 6


def fk_counts(dice):
    c = [0] * 7
    for d in dice:
        c[d] += 1
    return c


def fk_kind(face, n):
    base = 1000 if face == 1 else face * 100
    return base * (1, 2, 4, 8)[n - 3] if n >= 3 else 0


def fk_score_all(dice):
    """the best score using every die (the server's rule for a set-aside); -1: one does not score"""
    if not dice:
        return -1
    c = fk_counts(dice)
    best = -1
    if len(dice) == 6:
        if all(c[f] == 1 for f in range(1, 7)):
            return 1500
        if sum(1 for f in range(1, 7) if c[f] == 2) == 3:
            best = 1500

    def rec(c, left):
        if left == 0:
            return 0
        b = -1
        for f in range(1, 7):
            for n in range(3, c[f] + 1):
                c[f] -= n
                s = rec(c, left - n)
                if s >= 0:
                    b = max(b, fk_kind(f, n) + s)
                c[f] += n
        for f, v in ((1, 100), (5, 50)):
            if c[f]:
                c[f] -= 1
                s = rec(c, left - 1)
                if s >= 0:
                    b = max(b, v + s)
                c[f] += 1
        return b
    return max(best, rec(c, len(dice)))


def fk_subsets(dice):
    for m in range(1, 1 << len(dice)):
        yield m, [dice[i] for i in range(len(dice)) if m & (1 << i)]


def fk_best(dice):
    best, used, mask = 0, 0, 0
    for m, sub in fk_subsets(dice):
        s = fk_score_all(sub)
        if s > best or (s == best and s > 0 and len(sub) < used):
            best, used, mask = s, len(sub), m
    return ''.join('1' if mask & (1 << i) else '0' for i in range(len(dice))), best


def fk_selectable(dice):
    sel = [False] * len(dice)
    for m, sub in fk_subsets(dice):
        if fk_score_all(sub) >= 0:
            for i in range(len(dice)):
                if m & (1 << i):
                    sel[i] = True
    return ''.join('1' if x else '0' for x in sel)


def fk_has_score(dice):
    c = fk_counts(dice)
    return c[1] > 0 or c[5] > 0 or max(c) >= 3 or (len(dice) == 6 and sum(1 for f in range(1, 7) if c[f] == 2) == 3)


class FkPlayer:
    def __init__(self, pid, bot):
        self.id = self.name = pid
        self.bot = bot
        self.alias, self.score, self.ready = 0, 0, 1 if bot else 0
        self.ping = now()
        self.leaving = self.viewing = False


class FkTable:
    def __init__(self, tid, name, bots, public):
        self.tid, self.name, self.public = tid, name, public
        self.players = [FkPlayer('%d%s' % (i + 1, FK_BOTS[i]), True) for i in range(bots)]
        self.counting = False
        self.reset()

    def reset(self):
        self.round, self.active, self.expires = 0, -1, now()
        self.over = self.final = self.fk = False
        self.trigger = ''
        self.turn, self.dice, self.kept, self.mask = 0, '', '', ''
        self.counting = False
        self.players = [p for p in self.players if not p.leaving]
        for p in self.players:
            p.score, p.ready, p.viewing = 0, 1 if p.bot else 0, False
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
            if self.round == 0 and p.viewing:
                p.viewing = False
                p.ready = 0
            return i
        p = FkPlayer(pid, False)
        src = (pid + 'ZYXWUV').upper()
        for k, ch in enumerate(src):
            if ch != ' ' and not any(q.name.upper()[q.alias] == ch for q in self.players):
                p.alias = k
                break
        if p.alias >= len(pid):
            p.name = pid[:6] + ' ' + src[p.alias]
            p.alias = len(p.name) - 1
        if self.round != 0:
            p.viewing, p.ready = True, -2
            self.players.append(p)
        else:
            at = next((k for k, q in enumerate(self.players) if q.bot), len(self.players))
            self.players.insert(at, p)
            while len(self.players) > FK_MAX and any(q.bot for q in self.players):
                k = max(k for k, q in enumerate(self.players) if q.bot)
                del self.players[k]
        return self.find(pid)

    def humans(self):
        count = sum(1 for p in self.players if not p.bot and not p.leaving and p.ping > now() - 300)
        return (FK_MAX if self.round in (0, 99) else count), count

    def timer(self):
        p = self.players[self.active]
        _, h = self.humans()
        self.expires = now() + (OPT['bot'] if p.bot else (255 if h == 1 else OPT['move']))

    def bot_name(self, p):
        return p.name[1:] if p.bot else p.name

    def start_turn(self):
        self.turn, self.kept, self.fk = 0, '', False
        self.prompt = "%s's turn" % self.bot_name(self.players[self.active])
        self.roll_pool(6)

    def roll_pool(self, n):
        dice = [RNG.randint(1, 6) for _ in range(n)]
        self.dice = ''.join(str(d) for d in dice)
        if not fk_has_score(dice):
            self.fk, self.turn = True, 0
            self.prompt = 'FUJIRKLE! No score'
            self.expires = now() + min(3, OPT['end'])
            return
        self.timer()

    def commit(self, mask):
        dice = [int(c) for c in self.dice]
        if self.fk or not dice or len(mask) != len(dice) or set(mask) - set('01'):
            return False
        kept = [d for d, m in zip(dice, mask) if m == '1']
        s = fk_score_all(kept)
        if s < 0:
            return False
        self.turn += s
        self.kept += ''.join(str(d) for d in kept)
        self.mask = mask
        self.dice = ''.join(str(d) for d, m in zip(dice, mask) if m == '0')
        return True

    def roll(self, mask):
        if not self.commit(mask):
            return False
        n = len(self.dice)
        if n == 0:
            n, self.kept = 6, ''
            self.prompt = 'HOT DICE! Roll all six again'
        else:
            self.prompt = "%s's turn" % self.bot_name(self.players[self.active])
        self.roll_pool(n)
        return True

    def bank(self, mask):
        if not self.commit(mask):
            return False
        p = self.players[self.active]
        p.score += self.turn
        if p.score >= OPT['fk_target'] and not self.final:
            self.final, self.trigger = True, p.id
        self.next_player()
        return True

    def next_player(self):
        if self.final and self.active >= 0:
            n = len(self.players)
            for k in range(1, n + 1):
                j = (self.active + k) % n
                if not self.players[j].viewing:
                    if self.players[j].id == self.trigger:
                        self.end(False)
                        return
                    break
        self.active += 1
        while self.active < len(self.players) and self.players[self.active].viewing:
            self.active += 1
        if self.active >= len(self.players):
            self.active = 0
            self.round += 1
            while self.players[self.active].viewing:
                self.active += 1
        self.start_turn()

    def end(self, abort):
        self.over, self.active, self.round, self.fk, self.turn = True, -1, 99, False, 0
        live = [p for p in self.players if not p.viewing and not p.leaving]
        top = max((p.score for p in live), default=0)
        win = [self.bot_name(p) for p in live if p.score == top and top > 0]
        if abort or not win:
            self.prompt = 'The game was aborted early'
        elif len(win) == 1:
            self.prompt = '%s won with a score of %d' % (win[0], top)
        elif len(win) == 2:
            self.prompt = '%s and %s tied for %d!' % (win[0], win[1], top)
        else:
            self.prompt = '%d players tied for %d! what luck!' % (len(win), top)
        self.expires = now() + OPT['end']

    def bot_move(self):
        dice = [int(c) for c in self.dice]
        mask, s = fk_best(dice)
        if s == 0:
            self.next_player()
            return
        left = len(dice) - mask.count('1')
        p = self.players[self.active]
        if p.score + self.turn + s >= OPT['fk_target'] or (left and self.turn + s >= 300):
            self.bank(mask)
        else:
            self.roll(mask)

    def step(self, who):
        if who >= 0:
            self.players[who].ping = now()
        if self.round == 0:
            ready = sum(1 for p in self.players if not p.bot and not p.leaving and p.ready == 1)
            notready = sum(1 for p in self.players if not p.bot and not p.leaving and p.ready != 1)
            bots = sum(1 for p in self.players if p.bot)
            if ready > 1 or (ready and bots):
                if not self.counting:
                    self.counting = True
                    self.expires = now() + (min(3, OPT['end']) if notready == 0 else 31)
                left = int(self.expires - now())
                if left < 1:
                    self.round, self.active = 1, -1
                    for p in self.players:
                        if not (p.ready == 1 or p.bot):
                            p.viewing, p.ready = True, -2
                    self.players = [p for p in self.players if not p.viewing] + [p for p in self.players if p.viewing]
                    self.next_player()
                else:
                    self.prompt = 'Starting in %d' % left
            else:
                self.counting = False
                self.prompt = 'Waiting for players' if len(self.players) < 2 else 'Waiting for everyone to ready up'
            return
        if self.over:
            if now() > self.expires:
                self.players = [p for p in self.players if not p.leaving and (p.bot or p.ping > now() - 300)]
                self.reset()
            return
        if self.active < 0 or now() < self.expires:
            return
        if self.fk:
            self.mask = ''
            self.next_player()
            return
        if self.players[self.active].bot:
            self.bot_move()
        else:
            mask, s = fk_best([int(c) for c in self.dice])
            if s:
                self.bank(mask)
            else:
                self.next_player()

    def ready_toggle(self, who):
        if self.round == 0 and len(self.players) > 1:
            p = self.players[who]
            p.ready = 0 if p.ready == 1 else 1

    def leave(self, who):
        p = self.players[who]
        p.leaving = True
        live = [q for q in self.players if not q.leaving and not q.viewing]
        if self.round not in (0, 99) and (len(live) < 2 or not any(not q.bot for q in live)):
            self.end(True)
        if self.round == 0:
            self.players = [q for q in self.players if not q.leaving]

    def client(self, who):
        viewing = 1 if who < 0 or self.players[who].viewing else 0
        start = 0 if viewing else who
        n = len(self.players)
        order = [(start + k) % n for k in range(n)]
        order = [i for i in order if not self.players[i].viewing] + [i for i in order if self.players[i].viewing]
        out = [self.players[i] for i in order]
        rel = order.index(self.active) if self.active >= 0 else -1
        mt = int(self.expires - now())
        moves, prompt = 0, self.prompt
        if self.active >= 0:
            if not viewing and self.active == who and not self.fk:
                moves, prompt = 3, 'Your turn'
            mt -= 4
        mt = max(0, min(mt, 255))
        sel = fk_selectable([int(c) for c in self.dice]) if self.dice else ''
        st = {'n': self.name, 'p': prompt, 'r': self.round, 'a': rel, 'm': mt, 'v': viewing, 'd': self.dice,
              'k': self.mask, 't': self.turn, 'e': self.kept, 'x': sel, 'c': moves, 's': 1 if self.fk else 0,
              'pl': [{'n': p.name, 'a': p.alias, 's': p.score, 'y': p.ready} for p in out]}
        b = bytes([len(out)]) + fixstr(self.name, 20) + fixstr(prompt, 40)
        b += bytes([self.round, rel & 255, mt, viewing, moves, 1 if self.fk else 0]) + u16(self.turn)
        b += fixstr(self.dice, 6) + fixstr(self.kept, 6) + fixstr(sel, 6) + fixstr(self.mask, 6)
        for p in out:
            b += fixstr(p.name, 8) + bytes([p.alias, p.ready & 255]) + u16(p.score)
        return st, b


# ====================================================================== the servers
TH, BJ, FK = {}, {}, {}


def init():
    for name, tid, bots, public in (('The Basement', 'basement', 0, True), ('The Den', 'den', 0, True),
                                    ('AI Room - 2 bots', 'ai2', 2, True), ('AI Room - 4 bots', 'ai4', 4, True),
                                    ('AI Room - 6 bots', 'ai6', 6, True)):
        TH[tid] = ThTable(tid, name, bots, public)
    for i in range(1, 8):
        TH['dev%d' % i] = ThTable('dev%d' % i, 'Dev Room - %d bots' % i, i, False)
    for name, tid, bots, public in (('The Basement', 'basement', 0, True), ('The Den', 'den', 0, True),
                                    ('AI Room - 2 bots', 'ai2', 2, True), ('AI Room - 4 bots', 'ai4', 4, True)):
        BJ[tid] = BjTable(tid, name, bots, public)
    for i in range(1, 5):
        BJ['dev%d' % i] = BjTable('dev%d' % i, 'Dev Room - %d bots' % i, i, False)
    for name, tid, bots, public in (('The Bar', 'bar', 0, True), ('Kitchen Table', 'kit', 0, True),
                                    ('AI Room - 2 bots', 'ai2', 2, True), ('AI Room - 4 bots', 'ai4', 4, True)):
        FK[tid] = FkTable(tid, name, bots, public)
    for i in range(1, 4):
        FK['dev%d' % i] = FkTable('dev%d' % i, 'Dev Room - %d bots' % i, i, False)


class Handler(F.Handler):
    def get_tables(self, q, tabs, order):
        dev = q.get('dev') == '1'
        lst = []
        for t in order(list(tabs.values())):
            if t.public != dev:
                slots, cur = t.humans()
                lst.append((t.tid, t.name, min(cur, slots), slots))
        self.answer([{'t': a, 'n': b, 'p': c, 'm': d} for a, b, c, d in lst], tables_bin(lst), q)

    def game(self, path, q, tabs, kind, order):
        if path == '/tables':
            self.get_tables(q, tabs, order)
            return
        if path == '/version':
            self.send(200, '"%s-standin"' % kind)
            return
        t = tabs.get((q.get('table') or 'default').lower())
        player = q.get('player', '')
        if t is None:
            self.send(200, 'null')
            return
        who = t.seat(player)
        if path == '/leave':
            if who >= 0:
                t.leave(who)
            elif kind == 'blackjack':
                t.queue = [p for p in t.queue if p.name.lower() != player.lower()]
            # (the servers serialise the string "bye": with bin=1 an empty answer)
            if q.get('bin') == '1':
                self.send(200, b'', 'application/octet-stream')
            else:
                self.send(200, '"bye"')
            return
        if path == '/view':
            st, b = t.client(-1)
            self.answer(st, b, q)
            return
        if path == '/state':
            if who >= 0 or kind == 'blackjack':
                t.step(who)
                who = t.find(player) if kind in ('fujirkle', 'blackjack') and player else who
        elif kind in ('holdem', 'blackjack') and path.startswith('/move/'):
            if who >= 0 and who == t.active:
                t.players[who].ping = now()
                t.perform(path[6:].upper())
        elif kind == 'fujirkle' and path == '/ready':
            if who >= 0:
                t.ready_toggle(who)
        elif kind == 'fujirkle' and (path.startswith('/roll/') or path.startswith('/bank/')):
            if who >= 0 and who == t.active:
                t.players[who].ping = now()
                (t.roll if path.startswith('/roll/') else t.bank)(path[6:])
        else:
            self.send(404, '404 page not found', 'text/plain')
            return
        st, b = t.client(who)
        self.answer(st, b, q)

    def get_holdem(self, path, q):
        self.game(path, q, TH, 'holdem', lambda l: list(reversed(l)))

    def get_blackjack(self, path, q):
        self.game(path, q, BJ, 'blackjack', lambda l: l)

    def get_fujirkle(self, path, q):
        self.game(path, q, FK, 'fujirkle', lambda l: list(reversed(l)))


def serve(name, tag):
    h = type('H_' + name, (Handler,), {'which': tag, 'which_name': name})
    s = F.Quiet(('127.0.0.1', 0), h)
    F.PORTS[name] = s.server_address[1]
    import threading
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def main(argv):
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
        elif k == '--fk-target':
            OPT['fk_target'] = int(a.pop(0))
        elif k == '--down':
            OPT['down'] = a.pop(0)
        else:
            sys.exit('fujinet_fake_x.py: what is %s?' % k)
    os.makedirs(d, exist_ok=True)
    F.LOG = open(os.path.join(d, 'requests.log'), 'w')
    init()
    serve('holdem', 'H')
    serve('blackjack', 'B')
    serve('fujirkle', 'K')
    with open(os.path.join(d, 'ready.tmp'), 'w') as f:
        f.write('%d %d %d\n' % (F.PORTS['holdem'], F.PORTS['blackjack'], F.PORTS['fujirkle']))
    os.rename(os.path.join(d, 'ready.tmp'), os.path.join(d, 'ready'))
    try:
        while True:
            time.sleep(3600)
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
