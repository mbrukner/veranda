; VeraBASIC, the editor's builds only (not VeraBASIC Run's, not the
; console's): Make application's icons and tile rows (DECISIONS V730). No
; bank of the editor's has room for it, nor does any one overlay: it runs
; in a RAM bank of its own taken only while Make application works (ide/
; mk.c: BankAlloc, given back after), its code at $A000 and its data
; after it. Its code is kept in four pieces, assembled for that place
; (.org) and stored in the spare room of overlays 9, 2, 4 and 6 (V840:
; not 8, whose room is the windows' order, vbwz.s); _ic_load
; (overlay 9: tools/vbceq.py --ide gives the editor its address,
; __VBICON__) copies them into the bank r3H. The editor's bank B10 then
; calls _ic_go ($A000) through xcall, the arguments in the kernel's r
; registers:
;
;   r2L  the request:
;        0 IC_INIT  nothing given yet
;        1 IC_LINE  a TILE DATA (r2H 0) or ICON DATA (r2H 1) line: r0 the
;                   line, r1L where its items start (after DATA), r1H its
;                   length; strings of rows separated by commas, a comment
;                   (' or REM) may end it. TILE DATA: 32 rows of 32 "#" and
;                   "."; ICON DATA: rows of 32 (the colour icon, 32 rows)
;                   or 16 (the small icon, 16 rows) of ".", "K" and "a"-"o"
;        2 IC_NAME  APP ICON (r2H 0) or APP ICON16 (r2H 1) file$: r0 the
;                   name, r1L its length
;        3 IC_END   the checks, the icon files read (from the current
;                   folder: the program's), the icons packed: r3H bit 0 an
;                   icon (the colour icon and the small one), bit 1 TILE
;                   DATA's rows
;        4 IC_GET   to r0 (main RAM): r1L $FF the tile's 128 bytes, else
;                   256 bytes from byte r1L * 256 of the icons (823: the
;                   small icon's 165, the colour icon's 658)
;        5 IC_MSG   message r1L as an error's (8-10: ide/mk.c's texts)
;   r4   512 bytes of main RAM: a file's name for FOpen at 0; an error's
;        message at 64
;   r3L  0, or 1 and the message at r4 + 64
;
; The icons as tools/vbapp.py makes them (tools/mkicons3.py's pack and
; reduce, byte for byte): the map card by card, equal tiles (flipped or
; not) once, cards of only "." and "K" none; the small one, without ICON
; DATA rows of 16 or APP ICON16, the colour icon reduced (each 2 x 2
; block's ink when two are, none when three are, else its commonest
; colour, the first of a tie; then a colour on the silhouette's edge the
; ink).
;
; MIT licence (LICENSE).

.importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4
.export _ic_load

; its data, after its code
IC_TILEB = ic_endc              ; 128: TILE DATA's rows
IC_G4	= IC_TILEB + 128        ; 512: the colour icon, 4 bits a pixel ("K" 0)
IC_SG	= IC_G4 + 512           ; 256: the reduced icon, a byte a pixel (16 "K")
IC_S4	= IC_SG + 256           ; 128: the small icon, 4 bits a pixel
IC_OUT	= IC_S4 + 128           ; 823: the small icon, then the colour icon
IC_OUTS	= IC_OUT
IC_OUTB	= IC_OUT + 165
IC_NAMEB = IC_OUT + 824         ; 64: APP ICON's file (0: none)
IC_NAMES = IC_NAMEB + 64        ; 64: APP ICON16's
IC_LBUF	= IC_NAMES + 64         ; 40: a line of a file
IC_TT	= IC_LBUF + 40          ; 32: a card's tile
IC_VV	= IC_TT + 32            ; 32: it flipped
IC_FB	= IC_VV + 32            ; 64: the file's bytes read ahead
IC_V	= IC_FB + 64            ; the variables:
IC_NT	= IC_V                  ; rows: TILE DATA's
IC_NB	= IC_V + 1              ; the colour icon's
IC_NS	= IC_V + 2              ; the small icon's
IC_SCR	= IC_V + 3              ; (2) r4
IC_LL	= IC_V + 5              ; the line's length
IC_LOV	= IC_V + 6              ; 1: it was longer than IC_LBUF
IC_EC	= IC_V + 7              ; a bad pixel's message
IC_FH	= IC_V + 8              ; the file's handle
IC_FOP	= IC_V + 9              ; 1: the file is open
IC_SP	= IC_V + 10             ; the stack at the call
IC_K	= IC_V + 11             ; the row's kind (ic_row)
IC_CW	= IC_V + 12             ; pack: cards a side (4, 2)
IC_RB	= IC_V + 13             ; its grid's bytes a row (16, 8)
IC_NTL	= IC_V + 14             ; its tiles
IC_CARD	= IC_V + 15             ; the card
IC_MASK	= IC_V + 16             ; the variant's flips (EOR mask of the index)
IC_FL	= IC_V + 17             ; its map bits
IC_I	= IC_V + 18
IC_P	= IC_V + 19             ; reduce: 4 pixels
IC_X	= IC_V + 23
IC_Y	= IC_V + 24
IC_BEST	= IC_V + 25
IC_BC	= IC_V + 26
IC_FN	= IC_V + 27             ; the file's bytes read ahead, the next
IC_FP	= IC_V + 28
IC_END_	= IC_V + 29

; the messages (tools/vbapp.py: the same)
M_TILE	= 0
M_ICON	= 1
M_IROWS	= 2
M_IBOTH	= 3
M_IFILE	= 4
M_I16F	= 5
M_I16	= 6
M_IREAD	= 7

.segment "OVERLAY9"
; the code's three pieces into the bank r3H (from the editor's B10)
_ic_load:
	LoadW r0, ic_img9
	LoadW r1, $A000
	LoadW r2, ic_enda - $A000
	lda _vx_ovl9
	sta r3L
	jsr BankCopy
	LoadW r0, ic_img8
	LoadW r1, ic_enda
	LoadW r2, ic_endp - ic_enda
	lda _vt_ovl2
	sta r3L
	jsr BankCopy
	LoadW r0, ic_img8b
	LoadW r1, ic_endp
	LoadW r2, ic_endb - ic_endp
	lda _vt_ovl4
	sta r3L
	jsr BankCopy
	LoadW r0, ic_img6
	LoadW r1, ic_endb
	LoadW r2, ic_endc - ic_endb
	lda _vx_ovl6
	sta r3L
	jmp BankCopy

; the first piece (overlay 9's room)
ic_img9:
.org $A000
_ic_go:	tsx
	stx IC_SP
	lda r4L
	sta IC_SCR
	lda r4H
	sta IC_SCR+1
	stz r3L
	lda r2L
	asl a
	tax
	jmp (ic_tab,x)
ic_tab:	.addr ic_init, ic_line, ic_name, ic_end, ic_get, ic_msg

ic_init:
	stz IC_NT
	stz IC_NB
	stz IC_NS
	stz IC_NAMEB
	stz IC_NAMES
	stz IC_FOP
	rts

; an error: message a (to r4 + 64; M_IREAD with the file's name in
; IC_SCR), r3L 1, back to the caller
ic_err:	pha
	lda IC_FOP
	beq @c
	stz IC_FOP
	lda IC_FH
	jsr FClose
@c:	pla
	asl a
	tax
	lda ic_msgs,x
	sta ptr1
	lda ic_msgs+1,x
	sta ptr1+1
	lda IC_SCR
	sta ptr3                ; (the name)
	clc
	adc #64
	sta ptr2
	lda IC_SCR+1
	sta ptr3+1
	adc #0
	sta ptr2+1
	ldy #0
@m:	lda (ptr1),y
	beq @n
	sta (ptr2),y
	iny
	bra @m
@n:	cpx #M_IREAD * 2
	bne @z
	tya                     ; the name after it, 63 characters in all
	clc
	adc ptr2
	sta ptr2
	bcc @nm
	inc ptr2+1
@nm:	tya
	eor #$FF
	sec
	adc #63
	tax                     ; room
	ldy #0
@k:	lda (ptr3),y
	beq @z
	sta (ptr2),y
	iny
	dex
	bne @k
@z:	lda #0
	sta (ptr2),y
	lda #1
	sta r3L
	ldx IC_SP
	txs
	rts

;---------------------------------------------------------------
; IC_LINE
;---------------------------------------------------------------
ic_line:
	lda r2H
	sta IC_K                ; 0 TILE, 1 ICON
	ldy r1L
@it:	jsr ic_bl
	bcs @bad                ; (a row expected)
	cmp #'"'
	bne @bad
	iny
	sty tmp1
@s:	cpy r1H
	bcs @bad
	lda (r0),y
	cmp #'"'
	beq @e
	iny
	bra @s
@e:	tya
	sec
	sbc tmp1
	sta tmp2                ; its length
	iny
	phy
	lda r0L
	clc
	adc tmp1
	sta ptr1
	lda r0H
	adc #0
	sta ptr1+1
	jsr ic_row
	ply
	jsr ic_bl
	bcs @r                  ; the line's end
	cmp #','
	bne @cm
	iny
	bra @it
@cm:	cmp #$27                ; ' a comment
	beq @r
	and #$DF
	cmp #'R'                ; REM (not a longer word)
	bne @bad
	iny
	lda (r0),y
	and #$DF
	cmp #'E'
	bne @bad
	iny
	lda (r0),y
	and #$DF
	cmp #'M'
	bne @bad
	iny
	cpy r1H
	bcs @r
	lda (r0),y
	jsr ic_wordc
	bcc @r
@bad:	lda IC_K
	beq @t
	lda #M_ICON
	jmp ic_err
@t:	lda #M_TILE
	jmp ic_err
@r:	rts

; y past the blanks of the line (r0, r1H long): a its character, carry
; set at its end
ic_bl:	cpy r1H
	bcs @r
	lda (r0),y
	cmp #' '
	beq @n
	cmp #9
	bne @c
@n:	iny
	bra ic_bl
@c:	clc
@r:	rts

; a a word's character (a letter, a digit, "_")? carry set
ic_wordc:
	cmp #'_'
	beq @y
	cmp #'0'
	bcc @no
	cmp #'9' + 1
	bcc @y
	and #$DF
	cmp #'A'
	bcc @no
	cmp #'Z' + 1
	bcc @y
@no:	clc
	rts
@y:	sec
	rts

;---------------------------------------------------------------
; IC_NAME
;---------------------------------------------------------------
ic_name:
	LoadW ptr2, IC_NAMEB
	lda r2H
	beq @b
	LoadW ptr2, IC_NAMES
@b:	ldy #0
@c:	cpy r1L
	beq @e
	cpy #63
	beq @e
	lda (r0),y
	sta (ptr2),y
	iny
	bra @c
@e:	lda #0
	sta (ptr2),y
	rts

;---------------------------------------------------------------
; IC_END
;---------------------------------------------------------------
ic_end:	lda IC_NT
	beq @1
	cmp #32
	beq @1
	lda #M_TILE
	jmp ic_err
@1:	lda IC_NB
	beq @2
	cmp #32
	bne @rows
@2:	lda IC_NS
	beq @3
	cmp #16
	beq @3
@rows:	lda #M_IROWS
	jmp ic_err
@3:	lda IC_NB
	beq @4
	lda IC_NAMEB
	bne @both
@4:	lda IC_NS
	beq @5
	lda IC_NAMES
	beq @5
@both:	lda #M_IBOTH
	jmp ic_err
@5:	lda IC_NAMEB
	beq @6
	lda #0
	jsr ic_file
@6:	lda IC_NAMES
	beq @7
	lda #1
	jsr ic_file
@7:	stz r3H
	lda IC_NT
	beq @8
	lda #2
	sta r3H
@8:	lda IC_NB
	bne @ic
	lda IC_NS
	beq @r
	lda #M_I16
	jmp ic_err
@ic:	lda #1
	tsb r3H
	; the colour icon
	LoadW ptr1, IC_G4
	LoadW ptr2, IC_OUTB + 146       ; its tiles
	LoadW ptr3, IC_OUTB + 2         ; its map
	lda #16
	sta IC_RB
	lda #4
	sta IC_CW
	jsr ic_pack
	sta IC_OUTB
	lda #3
	sta IC_OUTB + 1
	lda IC_NS
	bne @s
	jsr ic_reduce
@s:	LoadW ptr1, IC_S4
	LoadW ptr2, IC_OUTS + 37
	LoadW ptr3, IC_OUTS + 1
	lda #8
	sta IC_RB
	lda #2
	sta IC_CW
	jsr ic_pack
	sta IC_OUTS
@r:	rts

;---------------------------------------------------------------
; IC_GET
;---------------------------------------------------------------
ic_get:	lda r1L
	cmp #$FF
	bne @o
	LoadW ptr1, IC_TILEB
	ldx #128
	bra @c
@o:	clc
	adc #>IC_OUT
	sta ptr1+1
	lda #<IC_OUT
	sta ptr1
	ldx #0
@c:	stx tmp1
	ldy #0
@b:	lda (ptr1),y
	sta (r0),y
	iny
	cpy tmp1
	bne @b
	rts

; the next byte of the file: a, carry set at its end (64 bytes read ahead)
ic_getc:
	ldx IC_FP
	cpx IC_FN
	bne @b
	LoadW r0, IC_FB
	LoadW r1, 64
	lda IC_FH
	jsr FRead
	lda r1L
	sta IC_FN
	stz IC_FP
	bne ic_getc
	sec
	rts
@b:	lda IC_FB,x
	inc IC_FP
	clc
	rts
ic_enda:
.reloc

; the second piece (overlay 2's room; V840: was overlay 8's)
.segment "OVERLAY2"
ic_img8:
.org ic_enda
;---------------------------------------------------------------
; a row: ptr1 its characters, tmp2 its length, IC_K its kind: 0 TILE
; DATA, 1 ICON DATA, 2 the colour icon's file, 3 the small icon's, 4 the
; small icon (reduced)
;---------------------------------------------------------------
ic_row:	lda IC_K
	bne @i
	lda tmp2                ; TILE DATA: 32 of "#" and "."
	cmp #32
	bne @tb
	lda IC_NT
	cmp #32
	bcs @tb
	asl a
	asl a
	tax
	inc IC_NT
	ldy #0
@tp:	lda (ptr1),y
	cmp #'#'
	beq @t0                 ; (carry set)
	cmp #'.'
	bne @tb
	clc
@t0:	rol IC_TILEB,x          ; (carry: "#")
	iny
	tya
	and #7
	bne @tn
	inx
@tn:	cpy #32
	bne @tp
	rts
@tb:	lda #M_TILE
	jmp ic_err
@i:	cmp #2
	bcc @k1
	beq @k2
	ldx #M_I16F             ; 3 (the file), 4 (reduced): 16
	bra @w1
@k2:	ldx #M_IFILE            ; 2: 32
	bra @w2
@k1:	ldx #M_ICON             ; ICON DATA: by its length
	lda tmp2
	cmp #32
	beq @w2
	bra @w1
@bad:	txa
	jmp ic_err
@w1:	lda tmp2                ; 16: the small icon
	cmp #16
	bne @bad
	lda IC_NS
	cmp #16
	bcs @bad
	inc IC_NS
	asl a                   ; its ink: OUTS + 5 + 2 row
	adc #<(IC_OUTS + 5)
	sta ptr3
	lda #>(IC_OUTS + 5)
	adc #0
	sta ptr3+1
	lda IC_NS
	dec a
	asl a
	asl a
	asl a                   ; its pixels: S4 + 8 row
	adc #<IC_S4
	sta ptr2
	lda #>IC_S4
	adc #0
	sta ptr2+1
	bra @px
@w2:	lda tmp2                ; 32: the colour icon
	cmp #32
	bne @bad
	lda IC_NB
	cmp #32
	bcs @bad
	inc IC_NB
	asl a
	asl a                   ; its ink: OUTB + 18 + 4 row
	adc #<(IC_OUTB + 18)
	sta ptr3
	lda #>(IC_OUTB + 18)
	adc #0
	sta ptr3+1
	lda IC_NB
	dec a
	stz ptr2+1              ; its pixels: G4 + 16 row
	asl a
	asl a
	asl a
	asl a
	rol ptr2+1
	adc #<IC_G4
	sta ptr2
	lda ptr2+1
	adc #>IC_G4
	sta ptr2+1
@px:	stx IC_EC
	ldy #0
	ldx #0
@p:	lda (ptr1),y
	jsr ic_pix
	rol tmp3                ; the ink, a bit a pixel
	asl a
	asl a
	asl a
	asl a
	sta tmp4
	iny
	lda (ptr1),y
	jsr ic_pix
	rol tmp3
	ora tmp4
	sta (ptr2)
	inc ptr2
	bne @p1
	inc ptr2+1
@p1:	iny
	tya
	and #7
	bne @p2
	lda tmp3
	sta (ptr3)
	inc ptr3
	bne @p2
	inc ptr3+1
@p2:	cpy tmp2
	bne @p
	rts

; a pixel's character -> a its colour (0-15), carry: the ink ("K")
ic_pix:	cmp #'.'
	bne @k
	lda #0
	clc
	rts
@k:	cmp #'K'
	bne @c
	lda #0
	sec
	rts
@c:	sec
	sbc #'a'
	cmp #15
	bcs @bad
	adc #1
	rts
@bad:	lda IC_EC
	jmp ic_err

;---------------------------------------------------------------
; an icon file: a 0 the colour icon's (IC_NAMEB, 32 rows), 1 the small
; icon's (IC_NAMES, 16): its lines without the blanks around them; empty
; ones, comments ("#") and "icon ...", "for ..." left out; the rest rows
;---------------------------------------------------------------
ic_file:
	ldx #<IC_NAMEB
	ldy #>IC_NAMEB
	pha
	clc
	adc #2
	sta IC_K
	pla
	beq @n
	ldx #<IC_NAMES
	ldy #>IC_NAMES
@n:	stx ptr1
	sty ptr1+1
	lda IC_SCR
	sta ptr2
	sta r0L
	lda IC_SCR+1
	sta ptr2+1
	sta r0H
	ldy #0
@c:	lda (ptr1),y            ; the name to main RAM, for FOpen
	sta (ptr2),y
	beq @o
	iny
	bra @c
@o:	lda #'r'
	jsr FOpen
	cpx #0
	beq @op
	lda #M_IREAD
	jmp ic_err
@op:	sta IC_FH
	lda #1
	sta IC_FOP
	stz IC_FN
	stz IC_FP
	stz IC_LL
	stz IC_LOV
@l:	jsr ic_getc
	bcs @eof
	cmp #10
	beq @eol
	cmp #13
	beq @eol
	ldx IC_LL
	bne @add
	cmp #' '                ; (the blanks before it)
	beq @l
	cmp #9
	beq @l
@add:	cpx #40
	bcs @ov
	sta IC_LBUF,x
	inc IC_LL
	bra @l
@ov:	lda #1
	sta IC_LOV
	bra @l
@eol:	jsr ic_fline
	bra @l
@eof:	jsr ic_fline
	stz IC_FOP
	lda IC_FH
	jsr FClose
	lda IC_K                ; all its rows?
	cmp #2
	bne @s
	lda IC_NB
	cmp #32
	beq @r
	lda #M_IFILE
	jmp ic_err
@s:	lda IC_NS
	cmp #16
	beq @r
	lda #M_I16F
	jmp ic_err
@r:	rts

; the line in IC_LBUF (IC_LL, IC_LOV): a row, or left out
ic_fline:
	ldx IC_LL
	beq @clr
	lda IC_LOV
	bne @hd
@t:	lda IC_LBUF-1,x         ; the blanks after it
	cmp #' '
	beq @d
	cmp #9
	bne @tt
@d:	dex
	bne @t
@tt:	stx IC_LL
@hd:	lda IC_LBUF
	cmp #'#'
	beq @clr
	ldy #0                  ; "icon " (5), "for " (4)
	lda #5
	jsr @pre
	beq @clr
	ldy #5
	lda #4
	jsr @pre
	beq @clr
	lda IC_LOV
	bne @long
	LoadW ptr1, IC_LBUF
	lda IC_LL
	sta tmp2
	jsr ic_row
@clr:	stz IC_LL
	stz IC_LOV
	rts
@long:	lda IC_K
	cmp #2
	beq @l3
	lda #M_I16F
	jmp ic_err
@l3:	lda #M_IFILE
	jmp ic_err
; does the line start with the a characters of ic_hdrs from y? zero flag
@pre:	cmp IC_LL
	beq @p0
	bcs @no                 ; (shorter)
@p0:	sta tmp1
	ldx #0
@pc:	lda ic_hdrs,y
	cmp IC_LBUF,x
	bne @r
	iny
	inx
	cpx tmp1
	bne @pc
@r:	rts
@no:	lda #1                  ; (not zero)
	rts
ic_hdrs:	.byte "icon for "

ic_endp:
.reloc
; the third piece (overlay 4's room)
.segment "OVERLAY4"
ic_img8b:
.org ic_endp
;---------------------------------------------------------------
; the tiles of an icon (tools/mkicons3.py pack): ptr1 its pixels (IC_RB
; bytes a row), ptr2 its tiles, ptr3 its map; IC_CW cards a side.
; a: its tiles' count
;---------------------------------------------------------------
ic_pack:
	stz IC_NTL
	stz IC_CARD
@card:	; the card's tile into IC_TT: row (card / CW) * 8, column (card % CW) * 4 bytes
	lda IC_CARD
	ldx IC_CW
	cpx #4
	beq @c4
	lsr a                   ; (CW 2)
	sta tmp1                ; its card row
	lda IC_CARD
	and #1
	bra @cc
@c4:	lsr a
	lsr a
	sta tmp1
	lda IC_CARD
	and #3
@cc:	asl a
	asl a
	sta tmp2                ; its byte in the row
	; ptr4 = ptr1 + card row * 8 * RB + tmp2
	lda tmp1
	asl a
	asl a
	asl a                   ; card row * 8 (0-24)
	tax
	lda ptr1
	sta ptr4
	lda ptr1+1
	sta ptr4+1
@rm:	cpx #0
	beq @rd
	lda ptr4
	clc
	adc IC_RB
	sta ptr4
	bcc @rm1
	inc ptr4+1
@rm1:	dex
	bra @rm
@rd:	lda ptr4
	clc
	adc tmp2
	sta ptr4
	bcc @rd1
	inc ptr4+1
@rd1:	ldx #0                  ; 8 rows of 4 bytes
	stz tmp3                ; any pixel?
@tr:	ldy #0
@tb:	lda (ptr4),y
	sta IC_TT,x
	tsb tmp3
	inx
	iny
	cpy #4
	bne @tb
	lda ptr4
	clc
	adc IC_RB
	sta ptr4
	bcc @tr1
	inc ptr4+1
@tr1:	cpx #32
	bne @tr
	; the map's entry
	lda tmp3
	bne @var
	lda #$80                ; only the paper and the ink: no tile
	jmp @put
@var:	stz IC_FL               ; the variants: as it is, h flip, v flip, both
@vl:	lda IC_FL
	lsr a
	lsr a
	lsr a
	lsr a
	tax
	lda ic_masks,x
	sta IC_MASK
	ldx #0
@vb:	txa
	eor IC_MASK
	tay
	lda IC_TT,y
	pha
	lda IC_FL
	and #$10
	beq @nh
	pla
	asl a                   ; the two pixels swapped
	adc #$80
	rol a
	asl a
	adc #$80
	rol a
	bra @st
@nh:	pla
@st:	sta IC_VV,x
	inx
	cpx #32
	bne @vb
	; the tiles so far: an equal one?
	stz IC_I
	lda ptr2
	sta ptr4
	lda ptr2+1
	sta ptr4+1
@tl:	lda IC_I
	cmp IC_NTL
	beq @nv
	ldy #31
@cmp:	lda (ptr4),y
	cmp IC_VV,y
	bne @ne
	dey
	bpl @cmp
	lda IC_I                ; equal
	ora IC_FL
	bra @put
@ne:	lda ptr4
	clc
	adc #32
	sta ptr4
	bcc @ne1
	inc ptr4+1
@ne1:	inc IC_I
	bra @tl
@nv:	lda IC_FL               ; the next variant
	clc
	adc #$10
	sta IC_FL
	cmp #$40
	bne @vl
	ldy #31                 ; a new tile (ptr4: after the last)
@nt:	lda IC_TT,y
	sta (ptr4),y
	dey
	bpl @nt
	lda IC_NTL
	inc IC_NTL
@put:	ldy IC_CARD
	sta (ptr3),y
	inc IC_CARD
	lda IC_CW
	asl a
	asl a                   ; (4: 16 cards; 2: 8 -> 4)
	cmp #16
	beq @n16
	lda #4
@n16:	cmp IC_CARD
	beq @fin
	jmp @card
@fin:	; the unused tiles 0 (IC_CARD: as many as cards)
	lda IC_NTL
	sta IC_I
@z:	lda IC_I
	cmp IC_CARD
	beq @r
	ldy IC_I                ; ptr4 = ptr2 + 32 i
	lda #0
	sta ptr4+1
	tya
	asl a
	asl a
	asl a
	asl a
	rol ptr4+1
	asl a
	rol ptr4+1
	adc ptr2
	sta ptr4
	lda ptr4+1
	adc ptr2+1
	sta ptr4+1
	ldy #31
	lda #0
@zb:	sta (ptr4),y
	dey
	bpl @zb
	inc IC_I
	bra @z
@r:	lda IC_NTL
	rts
ic_masks: .byte $00, $03, $1C, $1F      ; the index's EOR: h flip (b 3 - b), v flip (y 7 - y)

;---------------------------------------------------------------
; the colour icon reduced to the small one (tools/mkicons3.py reduce):
; into IC_SG, then its rows (as text) through ic_row
;---------------------------------------------------------------
ic_reduce:
	stz IC_Y
@y:	; ptr1: the pixels' rows 2y, ptr2: the ink's (OUTB + 18 + 8 y)
	lda IC_Y
	stz ptr1+1
	asl a
	asl a
	asl a
	asl a
	asl a
	rol ptr1+1              ; 32 y
	adc #<IC_G4
	sta ptr1
	lda ptr1+1
	adc #>IC_G4
	sta ptr1+1
	lda IC_Y
	asl a
	asl a
	asl a
	adc #<(IC_OUTB + 18)
	sta ptr2
	lda #>(IC_OUTB + 18)
	adc #0
	sta ptr2+1
	stz IC_X
@x:	; the 4 pixels: (2x, 2y), (2x + 1, 2y), (2x, 2y + 1), (2x + 1, 2y + 1)
	lda IC_X
	and #3
	tax
	lda ic_inkm,x
	sta tmp1                ; the ink's bit of 2x
	lda IC_X
	lsr a
	lsr a
	sta tmp2                ; its byte
	ldy IC_X
	lda (ptr1),y
	ldx #0
	jsr @two
	lda tmp2
	clc
	adc #4
	sta tmp2
	lda IC_X
	clc
	adc #16
	tay
	lda (ptr1),y
	ldx #2
	jsr @two
	; the pixel
	ldx #0                  ; "K"s
	ldy #0                  ; none
	lda #3
	sta tmp3
@cnt:	phx
	ldx tmp3
	lda IC_P,x
	plx
	cmp #16
	bne @c1
	inx
@c1:	cmp #0
	bne @c2
	iny
@c2:	dec tmp3
	bpl @cnt
	lda #16
	cpx #2
	bcs @set
	lda #0
	cpy #3
	bcs @set
	stz IC_BEST             ; the commonest colour, the first of a tie
	ldx #0
@bc:	lda IC_P,x
	beq @bn
	cmp #16
	beq @bn
	ldy #0                  ; its count
	phx
	ldx #3
@bk:	cmp IC_P,x
	bne @bk1
	iny
@bk1:	dex
	bpl @bk
	plx
	cpy IC_BEST
	beq @bn
	bcc @bn
	sty IC_BEST
	sta IC_BC
@bn:	inx
	cpx #4
	bne @bc
	lda IC_BC
@set:	pha
	lda IC_Y
	asl a
	asl a
	asl a
	asl a
	ora IC_X
	tax
	pla
	sta IC_SG,x
	inc IC_X
	lda IC_X
	cmp #16
	beq @nx
	jmp @x
@nx:	inc IC_Y
	lda IC_Y
	cmp #16
	beq @edge
	jmp @y
	; a colour with none (or the border) beside it: the ink
@edge:	ldx #0
@e:	lda IC_SG,x
	beq @en
	cmp #16
	beq @en
	txa
	and #15
	cmp #15                 ; the right: the border, or x + 1
	beq @ek
	lda IC_SG+1,x
	beq @ek
	txa
	and #15                 ; the left
	beq @ek
	lda IC_SG-1,x
	beq @ek
	cpx #16                 ; above
	bcc @ek
	lda IC_SG-16,x
	beq @ek
	cpx #240                ; below
	bcs @ek
	lda IC_SG+16,x
	bne @en
@ek:	lda #$80                ; (marked: the pass reads the zeros only)
	ora IC_SG,x
	sta IC_SG,x
@en:	inx
	bne @e
	; the rows as text, through ic_row (the small icon's)
	stz IC_NS
	lda #4
	sta IC_K
	ldx #0
@rw:	ldy #0
@rc:	lda IC_SG,x
	bmi @rk
	cmp #16
	beq @rk
	cmp #0
	beq @rn
	clc
	adc #'a' - 1
	bra @rp
@rk:	lda #'K'
	bra @rp
@rn:	lda #'.'
@rp:	sta IC_LBUF,y
	inx
	iny
	cpy #16
	bne @rc
	phx
	LoadW ptr1, IC_LBUF
	lda #16
	sta tmp2
	jsr ic_row
	plx
	cpx #0
	bne @rw
	rts
; the two pixels of a (the byte of the pixels 2x, 2x + 1) into IC_P + x,
; "K" (16) where the ink's byte tmp2 (of ptr2) has bit tmp1, tmp1 >> 1
@two:	pha
	lsr a
	lsr a
	lsr a
	lsr a
	sta IC_P,x
	pla
	and #15
	sta IC_P+1,x
	ldy tmp2
	lda (ptr2),y
	pha
	and tmp1
	beq @t1
	lda #16
	sta IC_P,x
@t1:	lda tmp1
	lsr a
	sta tmp4
	pla
	and tmp4
	beq @t2
	lda #16
	sta IC_P+1,x
@t2:	rts
ic_inkm: .byte $80, $20, $08, $02

ic_endb:
.reloc

; the fourth piece (overlay 6's room): the messages
.segment "OVERLAY6"
ic_img6:
.org ic_endb
ic_msgs: .addr icm0, icm1, icm2, icm3, icm4, icm5, icm6, icm7, icm8, icm9, icm10
icm0:	.byte "TILE DATA: 32 rows of 32 ", '"', "#", '"', " and ", '"', ".", '"', 0
icm1:	.byte "ICON DATA: rows of 32 or 16 of . K a-o", 0
icm2:	.byte "ICON DATA: 32 rows of 32, 16 rows of 16", 0
icm3:	.byte "ICON DATA or APP ICON, not both", 0
icm4:	.byte "APP ICON: the file has not 32 rows of 32", 0
icm5:	.byte "APP ICON16: the file has not 16 rows of 16", 0
icm6:	.byte "The small icon needs the icon too", 0
icm7:	.byte "APP ICON: cannot read ", 0
; (ide/mk.c's own, for its bank's room)
icm8:	.byte "APP: NAME ", '"', "...", '"', ", CLASS ", '"', "...", '"', ", TILE SKY ...", 0
icm9:	.byte "APP DOCUMENTS: up to 4 of 1-4 letters", 0
icm10:	.byte "The name: 1-63 characters, no / : * ? = ", '"', 0

; IC_MSG: message r1L (8-10: ide/mk.c's)
ic_msg:	lda r1L
	jmp ic_err

ic_endc:
.reloc
.assert IC_END_ <= $C000, error, "vbicon.s: its code and data are more than a bank"
