; Veranda bank GF (DECISIONS V1030): a fill's, a recover's and an
; imprint's rows, the fast way
;
; Bank GF is bank G's rectangles and rows (kernel/g/draw.s, fb.s, clip.s,
; xfx.s assembled with -D FASTG: tools/kbuild.py) with this row loop; the
; loader puts it in the top RAM bank and points those entries' stubs at
; it only at 1 MB or more (loader/loader.s), else bank G draws them.
;
; FillRows: RectRows' rows yy .. yb of a fill (fbOp FBOP_FILL, no clip,
; not a whole-row block), fbOff the first row's, fbCol, fbCnt (1-80) and
; the keep masks from XSpan, fbSel the screens. The same bytes as
; fb_span_off's row by row (kernel/g/fb.s): each edge byte merged with
; the source's (the back screen if it is written, else the foreground),
; the middle the row's pattern byte (fb_fillx: through the FX cache when
; long), both screens the same bytes; without fb_span_off's choices made
; again each row, its two ports set for each screen, and its byte calls.

.include "kernel.inc"

.import fb_seek, fb_fillx, fbOff, fbCnt, fbKeepL, fbKeepR, fbPat, fbSel, fbE0, fbE1, fbTmp, fbB, fbOp
.importzp FBOP_RECOVER
.import yy, yb, kStride
.export FillRows, CopyRows

BUF_FG  = 0                     ; as kernel/g/fb.s
BUF_BG  = 1

.segment "BSS"

src:	.res 1                  ; the source's buffer
dst:	.res 1                  ; CopyRows: the destination's
last:	.res 1                  ; fbCnt - 1: the last byte's index

.segment "CODE"

FillRows:
	ldx #BUF_FG
	bit fbSel
	bvc @s
	ldx #BUF_BG
@s:	stx src
	ldx fbCnt
	dex
	stx last
@row:	lda yy                  ; the row's pattern byte
	and #7
	tay
	lda (curPattern),y
	sta fbPat
	lda fbKeepL             ; the first byte (with the last's mask too
	ldy last                ; when it is the only one)
	bne @k
	ora fbKeepR
@k:	ldy #0
	jsr Edge
	sta fbE0
	ldy last
	beq @w
	lda fbKeepR
	jsr Edge
	sta fbE1
@w:	bit fbSel
	bpl @b
	lda #BUF_FG
	jsr Put
@b:	bit fbSel
	bvc @n
	lda #BUF_BG
	jsr Put
@n:	jsr Next
	bcc @row
	rts

; the next row: yy and fbOff on; c set after the last (yb)
Next:	lda yy
	cmp yb
	bne @i
	lda yy+1
	cmp yb+1
	beq @r                  ; (c set)
@i:	inc yy
	bne @o
	inc yy+1
@o:	lda fbOff
	clc
	adc kStride
	sta fbOff
	bcc @r
	inc fbOff+1
	clc
@r:	rts

; byte y of the row with keep mask a: the pattern byte, its kept bits the
; source's (port 1 there); a = the byte
Edge:	cmp #0
	beq @p
	sta fbTmp
	ldx #1
	lda src
	jsr fb_seek
	lda VERA_DATA1          ; new = pat XOR ((pat XOR source) AND keep)
	eor fbPat
	and fbTmp
	eor fbPat
	rts
@p:	lda fbPat
	rts

; the row into buffer a (port 0): the first byte, the middle, the last
Put:	ldx #0
	ldy #0
	jsr fb_seek
	lda fbE0
	sta VERA_DATA0
	ldx last
	beq @r
	dex
	lda fbPat
	jsr fb_fillx
	lda fbE1
	sta VERA_DATA0
@r:	rts

; CopyRows: RectRows' rows yy .. yb of a recover (the back screen to the
; foreground) or an imprint (the foreground to the back screen), as
; fb_span_off's: an edge byte keeps the destination's bits of its mask
; (read in place), the middle is copied; the two ports set once a row
CopyRows:
	ldx #BUF_BG
	ldy #BUF_FG
	lda fbOp
	cmp #FBOP_RECOVER
	beq @s
	ldx #BUF_FG
	ldy #BUF_BG
@s:	stx src
	sty dst
	ldx fbCnt
	dex
	stx last
@row:	ldx #1                  ; port 1 at the source, port 0 at the
	lda src                 ; destination
	ldy #0
	jsr fb_seek
	ldx #0
	lda dst
	jsr fb_seek
	lda fbKeepL
	ldy last
	bne @k
	ora fbKeepR
@k:	jsr CByte
	ldx last
	beq @n
	dex
	beq @l
	txa                     ; the middle: groups of 8, then the rest
	and #7
	sta fbTmp
	txa
	lsr
	lsr
	lsr
	tax
	beq @t
@g:
.repeat 8
	lda VERA_DATA1
	sta VERA_DATA0
.endrepeat
	dex
	bne @g
@t:	ldx fbTmp
	beq @l
@1:	lda VERA_DATA1
	sta VERA_DATA0
	dex
	bne @1
@l:	lda fbKeepR
	jsr CByte
@n:	jsr Next
	bcs @r
	jmp @row
@r:	rts

; one byte with keep mask a: the source's, its kept bits the old
; destination's (port 0 read in place: increment 0 for the read)
CByte:	cmp #0
	bne @m
	lda VERA_DATA1
	sta VERA_DATA0
	rts
@m:	sta fbTmp
	lda VERA_DATA1
	sta fbB
	ldx VERA_ADDR_H
	txa
	and #1
	sta VERA_ADDR_H
	lda VERA_DATA0
	stx VERA_ADDR_H
	eor fbB
	and fbTmp
	eor fbB
	sta VERA_DATA0
	rts
