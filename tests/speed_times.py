#!/usr/bin/env python3
"""The speed bench's times (tools/speed_bench.sh, DECISIONS V560): the
console of a run with the bench kernel and the bench shell.

usage: speed_times.py <console.txt> [--stages]

Marks "@<c> <the emulator's cycle counter, 4 bytes in hex, low byte first>": E EnterDeskTop, L a
program's start (StartAppl: loaded, the state reset), M the shell's main,
a-l its stages (V570: m the menu bar, before k; t and u the picture's
settings and file, before g), U the desktop drawn. The switcher's "TASK ASIDE" and "TASK
BACK" lines carry the cycles since it began (it sets the counter to 0).
8 MHz: 8,000 cycles a millisecond.
--stages: the shell's start by stage, for each start.
"""
import re
import sys

STAGE = {'a': 'the path, the mode', 'b': 'the overlays', 'c': 'the banks, the test hook, the menus',
         'd': 'the desk file', 'e': 'the windows', 'f': 'the look', 'g': 'the wallpaper', 'h': "the pins' icons",
         'i': "the windows' folders", 'j': 'the front window', 'k': 'the redraw', 'l': 'the dock',
         'm': 'the menu bar', 't': "the picture's settings", 'u': "the picture's file",
         'U': 'a start request'}

STEP = {'2': 'a desk accessory and back:', '3': 'a desk accessory and back, again:',
        '4': "window 0 shows the programs' folder:", '5': 'one of its folders (8 programs):',
        '6': 'the documents again:'}


def le(h):
    """(V920) a mark's counter: 4 bytes in hex, low byte first"""
    return int.from_bytes(bytes.fromhex(h), 'little')


def ms(c):
    return '%5d ms' % round(c / 8000)


def main():
    t = open(sys.argv[1], 'rb').read().decode('latin-1').replace('\r', '')
    stages = '--stages' in sys.argv
    ev = re.findall(r'@([A-Za-z0-9]) ?([0-9A-F]{8})|TASK (ASIDE|BACK) (\S+) ([0-9A-F]{8})|(APP 1 RAN|SW 1 QUIT)', t)
    # (V920) BENCHLAUNCH: "@S" the shell starts a program, "@L" it starts, "@I" its own start done
    s = [(m, le(c)) for m, c, _, _, _, _ in ev if m in 'SLI' and m]
    for i in range(len(s) - 2):
        if [x[0] for x in s[i:i + 3]] == ['S', 'L', 'I']:
            print("a program starts: its first idle pass in    %s  (the load %s, its own start %s)" % (
                ms(s[i + 2][1] - s[i][1]), ms(s[i + 1][1] - s[i][1]), ms(s[i + 2][1] - s[i + 1][1])))
            return
    last, kind, prev, st = {}, '', 0, []
    for m, c, task, name, tc, ran in ev:
        if ran:
            kind, last = 'exit', {}
        elif task == 'BACK':
            print('Alt+Tab back: the program again            %s' % ms(int(tc, 16)))
        elif task:
            kind, last = 'aside', {'A': int(tc, 16)}
        elif m.isdigit():
            c = le(c)
            if m != '1':
                print('%-42s %s' % (STEP[m], ms(c - prev)))
            prev = c
        elif kind:
            c = le(c)
            if m == 'M':
                st = []
            elif m.islower() or m == 'U':
                st.append('%s %d' % (STAGE.get(m, m), round((c - prev) / 8000)))
            prev = c
            last[m] = c
            if m != 'U':
                continue
            if kind == 'exit':
                print("a program quits: the desktop in            %s  (the load %s, the desktop's start %s)" % (
                    ms(c - last['E']), ms(last['L'] - last['E']), ms(c - last['L'])))
            else:
                print("Alt+Tab: the desktop in                    %s  (put aside %s, the load %s, the desktop's start %s)" % (
                    ms(c), ms(last['A']), ms(last['L'] - last['E']), ms(c - last['L'])))
            if stages:
                print('    ' + ', '.join(st))
            kind = ''


main()
