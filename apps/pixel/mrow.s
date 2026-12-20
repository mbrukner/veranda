; Pixel Editor (DECISIONS V841): a screen row of the tile map, overlay 8.
;   mrow_out(o)   the cells mc0..mc1 to o, mcw bytes each: cell c's pixels
;                 are mcpix + mkoff[midx[c]] (map.c makes each kind once)
; MIT licence (see LICENSE).
.importzp ptr1, tmp1, tmp2
.import _mc0, _mc1, _mcw, _midx, _mkoff, _mcpix
.export _mrow_out

.segment "OVERLAY8"

; (a cell is 8, 16 or 32 pixels wide: copied 8 at a time, y running on
; across the row from o)
_mrow_out:
	sta ptr1
	stx ptr1+1
	ldy #0
	ldx _mc0
@cell:	stx tmp1
	lda _mcw
	lsr a
	lsr a
	lsr a
	sta tmp2                ; (eights)
	lda _midx,x
	tax
	lda _mkoff,x
	tax                     ; (the kind's pixels: below 192)
@b:	.repeat 8
	lda _mcpix,x
	sta (ptr1),y
	inx
	iny
	.endrepeat
	dec tmp2
	bne @b
	ldx tmp1
	cpx _mc1
	inx
	bcc @cell
	rts
