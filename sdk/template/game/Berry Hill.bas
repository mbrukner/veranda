' Berry Hill in VeraBASIC (DECISIONS V864): the game template's game,
' the fox and the hillside of Pixel Editor's files in this folder, on
' VERA's tile layer and a hardware sprite. VeraBASIC has no words for
' VERA's layers: POKE and PEEK reach its registers ($9F20-$9F3F), and a
' few bytes of machine code read the joystick (the X16 ROM's
' joystick_get). The C template (main.c) is the same game at full speed;
' this one is slower (BASIC), and simpler: 8 x 8 tiles of 16 colours, a
' hero of 16 x 16 in 16 colours, maps up to 64 x 64.
'
' Keys: the arrows move, Up or Z jumps (on a ladder Up and Down climb),
' P pauses, Esc ends. Joystick 1 too.
' MIT licence (see LICENSE).
OPTION INTEGER
APP NAME "Berry Hill BASIC", CLASS "BerryHillBas", VERSION "1.0", AUTHOR "You"
APP DESCRIPTION "The game template's fox and hillside in VeraBASIC."
APP TILE ORANGE

lv$ = "level"
hero$ = "hero"
WINDOW #1, 24, 24, 32, 6, "Berry Hill"
WINDOW USE #1
PRINT "Loading the hillside..."

' ---------------------------------------------------------- the files
' the map's size (.mhd), the hero's palette row, hitbox, animations (.ani)
mw = 64: mh = 32
OPEN #1, lv$ + ".mhd", "r"
WHILE NOT EOF(1)
  LINE INPUT #1, l$
  IF Word$(l$, 1) = "map" THEN mw = VAL(Word$(l$, 2)): mh = VAL(Word$(l$, 3))
WEND
CLOSE #1
IF mw * mh > 4096 THEN MSGBOX "The BASIC starter takes maps up to 64 x 64.", "": END
srow = 1: hx = 0: hy = 0: hw = 16: hh = 16
idle0 = 0: idle1 = 0: walk0 = 0: walk1 = 0: jump0 = -1
OPEN #1, hero$ + ".ani", "r"
WHILE NOT EOF(1)
  LINE INPUT #1, l$
  w$ = Word$(l$, 1)
  IF w$ = "sprite" THEN srow = VAL(Word$(l$, 5))
  IF w$ = "hitbox" THEN hx = VAL(Word$(l$, 2)): hy = VAL(Word$(l$, 3)): hw = VAL(Word$(l$, 4)): hh = VAL(Word$(l$, 5))
  IF w$ = "anim" THEN
    a$ = Word$(l$, 2)
    IF a$ = "idle" THEN idle0 = VAL(Word$(l$, 3)): idle1 = VAL(Word$(l$, 4))
    IF a$ = "walk" THEN walk0 = VAL(Word$(l$, 3)): walk1 = VAL(Word$(l$, 4))
    IF a$ = "jump" THEN jump0 = VAL(Word$(l$, 3))
  END IF
WEND
CLOSE #1

' VRAM (the 640 x 480 screen's own room, not shown while the game runs:
' clear of the menu bar's clock in its first 1,280 bytes): the tiles at
' $02800, the map at $03000, the hero's frames at $04000 (128 bytes each)
DIM att(mw * mh - 1)
DIM oldpal(511), oldreg(17)
' what the game changes, kept: the palette, the layers, the pointer
VAt 1, $FA, 0
FOR i = 0 TO 511: oldpal(i) = PEEK($9F23): NEXT
POKE $9F25, 0
oldreg(0) = PEEK($9F29): oldreg(1) = PEEK($9F2A): oldreg(2) = PEEK($9F2B)
FOR i = 0 TO 13: oldreg(3 + i) = PEEK($9F2D + i): NEXT
oldreg(17) = PEEK($30)                  ' the kernel's mouseOn (bit 7: the pointer shown)
LoadV lv$ + ".til", 0, $28, 32
LoadV lv$ + ".map", 0, $30, mw * mh * 2
LoadV hero$ + ".spr", 0, $40, 128
' the attributes: a byte a cell
OPEN #1, lv$ + ".att", "r"
n = 0: skip = LOF(1) - mw * mh
DO
  GET #1, b$, 128
  FOR i = 1 TO LEN(b$)
    IF skip > 0 THEN skip = skip - 1 ELSE att(n) = ASC(MID$(b$, i, 1)): n = n + 1
  NEXT
LOOP UNTIL LEN(b$) = 0 OR n >= mw * mh
CLOSE #1
total = 0
FOR i = 0 TO mw * mh - 1
  IF att(i) = 5 THEN total = total + 1
  IF att(i) = 7 THEN sx = (i MOD mw) * 8 + 4 - 8: sy = (i \ mw + 1) * 8 - hy - hh
NEXT

' machine code at $7F00: the joystick (LDA #n, JSR joystick_get ($FF56),
' its bytes to $7F20-$7F22, RTS); at $7F10 the clock's frames (JSR RDTIM
' ($FFDE), the low byte to $7F23, RTS). TI is the program's time, past
' an integer's range after 9 minutes; the clock's byte goes round.
FOR i = 0 TO 14: READ b: POKE $7F00 + i, b: NEXT
FOR i = 0 TO 6: READ b: POKE $7F10 + i, b: NEXT
DATA 169, 0, 32, 86, 255, 141, 32, 127, 142, 33, 127, 140, 34, 127, 96
DATA 32, 222, 255, 141, 35, 127, 96

' ---------------------------------------------------------- the screen
LoadPal lv$ + ".pal", 0, 512
LoadPal hero$ + ".pal", srow * 32, 32
POKE $30, oldreg(17) AND 127             ' the pointer hidden (MouseOff) before the scale changes
POKE $9F29, oldreg(0) AND $8F            ' the layers off while they change
POKE $9F2D, Lg(mh) * 64 + Lg(mw) * 16 + 2  ' layer 0: the map, 4 bpp tiles
POKE $9F2E, $30 \ 2                      ' its map at $03000
POKE $9F2F, ($28 \ 8) * 4                ' its tiles at $02800, 8 x 8
POKE $9F2A, 64: POKE $9F2B, 64           ' 320 x 240
POKE $9F29, (oldreg(0) AND $0F) OR $50   ' layer 0 and the sprites

' ---------------------------------------------------------- the game
x = sx: y = sy: vy = 0: sb = 0: facing = 0: score = 0: berries = 0
frames = 0: paused = 0: f = idle0: fc = 0
SYS $7F10: t = PEEK($7F23)
DO
  ' the next frame; n: the frames (1/60 s) since the last, up to 4. BASIC
  ' does not make all 60 a second: the fox moves n frames' worth at once.
  DO
    SYS $7F10: n = (PEEK($7F23) - t) AND 255
  LOOP UNTIL n
  t = (t + n) AND 255
  IF n > 4 THEN n = 4
  frames = frames + 1
  k$ = INKEY$
  IF k$ = CHR$(27) THEN EXIT DO
  IF k$ = "p" OR k$ = "P" THEN paused = NOT paused
  IF NOT paused THEN
    POKE $7F01, 0: SYS $7F00: j = PEEK($7F20): j1 = PEEK($7F21)
    IF PEEK($7F22) <> 0 THEN j = 255: j1 = 255
    POKE $7F01, 1: SYS $7F00
    IF PEEK($7F22) = 0 THEN j = j AND PEEK($7F20): j1 = j1 AND PEEK($7F21)
    MoveFox
    ShowFox
  END IF
LOOP

' ---------------------------------------------------------- the end
VOICE 0, 0, 0: POKE $9F25, 0
POKE $9F29, oldreg(0) AND $8F
VAt 1, $FC, 16: FOR i = 0 TO 7: POKE $9F23, 0: NEXT
POKE $30, oldreg(17)
VAt 1, $FA, 0
FOR i = 0 TO 511: POKE $9F23, oldpal(i): NEXT
POKE $9F2A, oldreg(1): POKE $9F2B, oldreg(2)
FOR i = 0 TO 13: POKE $9F2D + i, oldreg(3 + i): NEXT
POKE $9F29, oldreg(0)
PRINT "Berries:"; berries; " of"; total; ", score"; score
END

' n frames of the fox: j, j1 the joystick's bytes (a bit 0: pressed).
' The rules are main.c's: 2 pixels a frame across, a jump of -72, gravity
' 5, falling at most 64 (16 in water), in 16ths of a pixel.
SUB MoveFox
  LOCAL dx, dy, here, i, cap, d
  dx = 0: dy = 0
  IF (j AND 2) = 0 THEN dx = -1: facing = 1
  IF (j AND 1) = 0 THEN dx = 1: facing = 0
  IF (j AND 8) = 0 THEN dy = -1
  IF (j AND 4) = 0 THEN dy = 1
  here = AttAt(x + hx + hw \ 2, y + hy + hh \ 2)
  IF here = 2 THEN
    ' a ladder: up, down and across, no gravity
    StepX dx * 2 * n
    StepY dy * 2 * n
    vy = 0: sb = 0
  ELSE
    StepX dx * 2 * n
    IF dy = -1 OR (j AND 128) = 0 OR (j1 AND 128) = 0 THEN
      IF Hits(x, y + 1, 1) THEN vy = -72: VOICE 0, 500, 40, PULSE, 32
    END IF
    cap = 64
    IF here = 4 THEN cap = 16
    FOR i = 1 TO n
      vy = vy + 5
      IF vy > cap THEN vy = cap
      sb = sb + vy
    NEXT
    d = sb \ 16: sb = sb - d * 16
    StepY d
    IF bumped THEN vy = 0: sb = 0
    IF vy > 20 OR vy = 0 THEN VOICE 0, 0, 0
  END IF
  ' a berry: picked up, its cell the sky (tile 0) again
  IF Hits(x, y, 5) THEN
    c = hitcell
    att(c) = 0
    VAt 0, $30 + (c * 2) \ 256, (c * 2) MOD 256: POKE $9F23, 0: POKE $9F23, 0
    berries = berries + 1: score = score + 10
    PLAY 1, "T240 O6 B16 E8"
  END IF
  IF Hits(x, y, 3) THEN x = sx: y = sy: vy = 0: sb = 0: PLAY 1, "T200 O3 C8 O2 G8"
  IF AttAt(x + hx + hw \ 2, y + hy + hh \ 2) = 6 THEN
    score = score + 100
    PLAY 1, "T180 O5 C8 E8 G8 O6 C4"
    x = sx: y = sy
  END IF
  ' the animation: walk while moving, idle standing, jump in the air
  fc = fc + n
  IF Hits(x, y + 1, 1) = 0 AND here <> 2 AND jump0 >= 0 THEN
    f = jump0
  ELSEIF dx <> 0 OR (here = 2 AND dy <> 0) THEN
    IF fc >= 5 THEN fc = 0: f = f + 1
    IF f < walk0 OR f > walk1 THEN f = walk0
  ELSE
    IF fc >= 20 THEN fc = 0: f = f + 1
    IF f < idle0 OR f > idle1 THEN f = idle0
  END IF
END SUB

' the camera and the fox's sprite (VERA's sprite 2), in the blank
SUB ShowFox
  LOCAL cx, cy, a
  cx = x + 8 - 160: cy = y + 8 - 120
  IF cx > mw * 8 - 320 THEN cx = mw * 8 - 320
  IF cy > mh * 8 - 240 THEN cy = mh * 8 - 240
  IF cx < 0 THEN cx = 0
  IF cy < 0 THEN cy = 0
  a = 512 + f * 4                         ' ($04000 + f * 128) / 32
  VAt 1, $FC, 16
  POKE $9F23, a AND 255: POKE $9F23, a SHR 8
  POKE $9F23, (x - cx) AND 255: POKE $9F23, ((x - cx) SHR 8) AND 3
  POKE $9F23, (y - cy) AND 255: POKE $9F23, ((y - cy) SHR 8) AND 3
  POKE $9F23, 12 + facing                 ' in front of the layer; flipped across
  POKE $9F23, $50 + srow                  ' 16 x 16, its palette row
  POKE $9F30, cx AND 255: POKE $9F31, cx SHR 8
  POKE $9F32, cy AND 255: POKE $9F33, cy SHR 8
END SUB

' d pixels across, as far as the walls let the fox
SUB StepX(d)
  LOCAL s
  IF d = 0 THEN EXIT SUB
  IF Hits(x + d, y, 1) = 0 THEN x = x + d: EXIT SUB
  s = 1
  IF d < 0 THEN s = -1
  WHILE Hits(x + s, y, 1) = 0: x = x + s: WEND
END SUB

' d pixels up or down, to the ground or a ceiling (bumped: 1 if it stopped there)
SUB StepY(d)
  LOCAL s
  bumped = 0
  IF d = 0 THEN EXIT SUB
  IF Hits(x, y + d, 1) = 0 THEN y = y + d: EXIT SUB
  s = 1
  IF d < 0 THEN s = -1
  WHILE Hits(x, y + s, 1) = 0: y = y + s: WEND
  bumped = 1
END SUB

' the attribute at map pixel px, py (outside the map: solid)
FUNCTION AttAt(px, py)
  IF px < 0 OR py < 0 OR px >= mw * 8 OR py >= mh * 8 THEN RETURN 1
  hitcell = (py SHR 3) * mw + (px SHR 3)
  RETURN att(hitcell)
END FUNCTION

' 1 if the hitbox at px, py touches a cell of attribute v (its cell:
' hitcell); outside the map counts as solid
FUNCTION Hits(px, py, v)
  LOCAL c0, c1, r, r1, c, e, found
  IF px + hx < 0 OR py + hy < 0 THEN RETURN v = 1 AND 1
  c0 = (px + hx) SHR 3: c1 = (px + hx + hw - 1) SHR 3
  r = (py + hy) SHR 3: r1 = (py + hy + hh - 1) SHR 3
  IF c1 >= mw OR r1 >= mh THEN RETURN v = 1 AND 1
  found = 0
  DO
    c = r * mw + c0: e = r * mw + c1
    DO
      IF att(c) = v THEN found = 1: hitcell = c: EXIT DO
      IF c = e THEN EXIT DO
      c = c + 1
    LOOP
    IF found OR r = r1 THEN EXIT DO
    r = r + 1
  LOOP
  RETURN found
END FUNCTION

' VERA's address: hi (bit 16), page (bits 8-15), lo; a step of 1 after each byte
SUB VAt(hi, page, lo)
  POKE $9F25, 0
  POKE $9F20, lo: POKE $9F21, page: POKE $9F22, hi OR $10
END SUB

' a file's bytes into VRAM at hi, page (the 2-byte header skipped when its
' size is two more than whole units of unit bytes)
SUB LoadV(f$, hi, page, unit)
  LOCAL i, b$
  OPEN #1, f$, "r"
  IF LOF(1) MOD unit = 2 THEN GET #1, b$, 2
  VAt hi, page, 0
  DO
    GET #1, b$, 128
    FOR i = 1 TO LEN(b$): POKE $9F23, ASC(MID$(b$, i, 1)): NEXT
  LOOP UNTIL LEN(b$) = 0
  CLOSE #1
END SUB

' a .pal's bytes from offset ofs (n of them) into VERA's palette at the same place
SUB LoadPal(f$, ofs, n)
  LOCAL i, b$
  OPEN #1, f$, "r"
  IF LOF(1) MOD 32 = 2 THEN GET #1, b$, 2
  IF LOF(1) > 34 AND ofs > 0 THEN SEEK #1, LOC(1) + ofs
  VAt 1, $FA + ofs \ 256, ofs MOD 256
  DO
    GET #1, b$, 128
    IF LEN(b$) > n THEN b$ = LEFT$(b$, n)
    FOR i = 1 TO LEN(b$): POKE $9F23, ASC(MID$(b$, i, 1)): NEXT
    n = n - LEN(b$)
  LOOP UNTIL LEN(b$) = 0 OR n <= 0
  CLOSE #1
END SUB

' VERA's map size code: 32 0, 64 1, 128 2, 256 3
FUNCTION Lg(v)
  IF v = 32 THEN RETURN 0
  IF v = 64 THEN RETURN 1
  IF v = 128 THEN RETURN 2
  RETURN 3
END FUNCTION

' the n-th word of a line (words between spaces)
FUNCTION Word$(s$, n)
  LOCAL i, k, w$
  k = 0: w$ = ""
  FOR i = 1 TO LEN(s$)
    IF MID$(s$, i, 1) = " " THEN
      IF w$ <> "" THEN k = k + 1: IF k = n THEN RETURN w$
      w$ = ""
    ELSE
      w$ = w$ + MID$(s$, i, 1)
    END IF
  NEXT
  IF w$ <> "" AND k + 1 = n THEN RETURN w$
  RETURN ""
END FUNCTION
